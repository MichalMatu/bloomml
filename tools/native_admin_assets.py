"""Offline packaging of the isolated native admin build; no firmware deployment."""

from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import re
import subprocess
from pathlib import Path

# Provisional software budget, not an ESP32 RAM or linker measurement.
MAX_PACKED_BYTES = 256 * 1024
MAX_RAW_BYTES = 1024 * 1024
MAX_FILES = 32
ASSET = re.compile(r"assets/[A-Za-z0-9_-]+\.(js|css|woff2)")
MIME = {
    ".html": "text/html; charset=utf-8",
    ".js": "text/javascript; charset=utf-8",
    ".css": "text/css; charset=utf-8",
    ".woff2": "font/woff2",
}


SOURCE_META = re.compile(rb'<meta name="bloomml-frontend-source" content="([0-9a-f]{64})"\s*/?>')


def source_fingerprint(web: Path) -> str:
    """Same source fingerprint as Vite, including non-ignored local edits."""
    names = (
        subprocess.check_output(
            ["git", "ls-files", "-z", "--cached", "--others", "--exclude-standard", "--", "."],
            cwd=web,
        )
        .decode()
        .split("\0")
    )
    result = hashlib.sha256()
    for name in sorted(set(names) - {""}):
        try:
            data = (web / name).read_bytes()
        except FileNotFoundError:
            continue
        result.update((name + "\0" + hashlib.sha256(data).hexdigest() + "\n").encode())
    return result.hexdigest()


def package(source: Path, destination: Path, *, expected_source: str | None = None) -> dict:
    if source.is_symlink() or not source.is_dir():
        raise ValueError("missing or symlinked source directory")
    if destination.exists() or destination.is_symlink():
        raise ValueError("destination must not exist")
    if destination.resolve().is_relative_to(source.resolve()):
        raise ValueError("destination must be outside source")
    payloads = []
    raw_total = packed_total = 0
    names = set()
    fingerprint = None
    for path in sorted(source.rglob("*")):
        name = path.relative_to(source).as_posix()
        if path.is_symlink():
            raise ValueError(f"symlink: {name}")
        if path.is_dir() and name == "assets":
            continue
        if not path.is_file() or (name != "native-admin.html" and not ASSET.fullmatch(name)):
            raise ValueError(f"unexpected asset: {name}")
        if len(payloads) >= MAX_FILES or path.stat().st_size > MAX_RAW_BYTES - raw_total:
            raise ValueError("raw asset budget exceeded")
        raw = path.read_bytes()
        if not raw or len(raw) > MAX_RAW_BYTES - raw_total:
            raise ValueError("empty or oversized asset")
        if name == "native-admin.html":
            matches = SOURCE_META.findall(raw)
            if len(matches) > 1:
                raise ValueError("ambiguous frontend source")
            fingerprint = matches[0].decode() if matches else None
        encoding = "identity" if path.suffix == ".woff2" else "gzip"
        packed = raw if encoding == "identity" else gzip.compress(raw, mtime=0)
        raw_total += len(raw)
        packed_total += len(packed)
        if packed_total > MAX_PACKED_BYTES:
            raise ValueError("packed asset budget exceeded")
        names.add(path.suffix)
        payloads.append(
            (
                {
                    "path": name,
                    "content_type": MIME[path.suffix],
                    "content_encoding": encoding,
                    "raw_bytes": len(raw),
                    "packed_bytes": len(packed),
                    "sha256": hashlib.sha256(packed).hexdigest(),
                },
                packed,
            )
        )
    if not {".html", ".js", ".css"}.issubset(names):
        raise ValueError("incomplete admin build")
    manifest = {
        "format": 1,
        "raw_bytes": raw_total,
        "packed_bytes": packed_total,
        "assets": [metadata for metadata, _ in payloads],
    }
    if expected_source is not None and fingerprint != expected_source:
        raise ValueError("frontend source mismatch: rebuild native admin from current source")
    if fingerprint is not None:
        manifest["frontend_source_sha256"] = fingerprint
    # Validate all inputs before creating any output. Never overwrite an
    # existing package; the caller owns its generated build directory.
    destination.mkdir(parents=False, exist_ok=False)
    for metadata, packed in payloads:
        target = destination / metadata["path"]
        target.parent.mkdir(exist_ok=True)
        target.write_bytes(packed)
    (destination / "manifest.json").write_text(
        json.dumps(manifest, indent=2, sort_keys=True) + "\n", encoding="utf-8"
    )
    return manifest


def emit_cpp(package_dir: Path, manifest: dict, destination: Path) -> None:
    """Emit immutable C++ asset data from the just-validated package."""
    if destination.exists() or destination.is_symlink():
        raise ValueError("C++ destination must not exist")
    manifest_bytes = (package_dir / "manifest.json").read_bytes()
    if json.loads(manifest_bytes) != manifest:
        raise ValueError("embedded manifest mismatch")
    fingerprint = manifest.get("frontend_source_sha256", "unavailable")
    if fingerprint != "unavailable" and not re.fullmatch(r"[0-9a-f]{64}", fingerprint):
        raise ValueError("invalid frontend source")
    package_id = hashlib.sha256(manifest_bytes).hexdigest()
    lines = [
        '#include "climate/runtime/admin/NativeAdminAssets.h"',
        "",
        "namespace growbox::app::climate_io::runtime::admin {",
        "namespace {",
    ]
    rows = []
    total = 0
    for index, item in enumerate(manifest["assets"]):
        name = item["path"]
        if name != "native-admin.html" and not ASSET.fullmatch(name):
            raise ValueError("unexpected embedded asset")
        path = package_dir / name
        if path.is_symlink() or path.stat().st_size != item["packed_bytes"]:
            raise ValueError("packed asset changed")
        total += item["packed_bytes"]
        if index >= MAX_FILES or total > MAX_PACKED_BYTES:
            raise ValueError("embedded asset budget exceeded")
        data = path.read_bytes()
        if hashlib.sha256(data).hexdigest() != item["sha256"]:
            raise ValueError("packed asset changed")
        symbol = f"asset_{index}"
        lines.append(f"constexpr char {symbol}[] =")
        for offset in range(0, len(data), 32):
            escaped = "".join(f"\\x{byte:02x}" for byte in data[offset : offset + 32])
            lines.append(f'    "{escaped}"')
        lines[-1] += ";"
        mime = MIME[Path(name).suffix]
        encoding = "nullptr" if Path(name).suffix == ".woff2" else '"gzip"'
        rows.append(f'    {{"/{name}", "{mime}", {encoding}, {symbol}, sizeof({symbol}) - 1U}},')
    if not rows or total != manifest["packed_bytes"]:
        raise ValueError("embedded package mismatch")
    lines += [
        "",
        "constexpr NativeAdminAsset assets[] = {",
        *rows,
        "};",
        "} // namespace",
        "",
        'extern "C" const NativeAdminAsset*',
        "bloomml_native_admin_assets(std::size_t& count) noexcept {",
        "  count = sizeof(assets) / sizeof(assets[0]);",
        "  return assets;",
        "}",
        "",
        f'extern "C" const char* bloomml_native_admin_source_sha256() noexcept {{ return "{fingerprint}"; }}',
        f'extern "C" const char* bloomml_native_admin_package_sha256() noexcept {{ return "{package_id}"; }}',
        "} // namespace growbox::app::climate_io::runtime::admin",
        "",
    ]
    destination.write_text("\n".join(lines), encoding="ascii")


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    parser.add_argument("--cpp", type=Path)
    parser.add_argument(
        "--verify-source",
        action="store_true",
        help="Require the current frontend source fingerprint",
    )
    args = parser.parse_args()
    expected = (
        source_fingerprint(Path(__file__).resolve().parents[1] / "web")
        if args.verify_source
        else None
    )
    manifest = package(args.source, args.destination, expected_source=expected)
    if args.cpp is not None:
        emit_cpp(args.destination, manifest, args.cpp)
    print(json.dumps(manifest, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()

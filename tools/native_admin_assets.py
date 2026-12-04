"""Offline packaging of the isolated native admin build; no firmware deployment."""

from __future__ import annotations

import argparse
import gzip
import hashlib
import json
import re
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


def package(source: Path, destination: Path) -> dict:
    if source.is_symlink() or not source.is_dir():
        raise ValueError("missing or symlinked source directory")
    if destination.exists() or destination.is_symlink():
        raise ValueError("destination must not exist")
    if destination.resolve().is_relative_to(source.resolve()):
        raise ValueError("destination must be outside source")
    payloads = []
    raw_total = packed_total = 0
    names = set()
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
        encoding = "identity" if path.suffix == ".woff2" else "gzip"
        packed = raw if encoding == "identity" else gzip.compress(raw, mtime=0)
        raw_total += len(raw)
        packed_total += len(packed)
        if packed_total > MAX_PACKED_BYTES:
            raise ValueError("packed asset budget exceeded")
        names.add(path.suffix)
        payloads.append((
            {
                "path": name,
                "content_type": MIME[path.suffix],
                "content_encoding": encoding,
                "raw_bytes": len(raw),
                "packed_bytes": len(packed),
                "sha256": hashlib.sha256(packed).hexdigest(),
            },
            packed,
        ))
    if not {".html", ".js", ".css"}.issubset(names):
        raise ValueError("incomplete admin build")
    manifest = {
        "format": 1,
        "raw_bytes": raw_total,
        "packed_bytes": packed_total,
        "assets": [metadata for metadata, _ in payloads],
    }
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


def main() -> None:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("source", type=Path)
    parser.add_argument("destination", type=Path)
    args = parser.parse_args()
    manifest = package(args.source, args.destination)
    print(json.dumps(manifest, indent=2, sort_keys=True))


if __name__ == "__main__":
    main()

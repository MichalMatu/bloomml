"""Offline asset packaging contract, independent of browser and ESP32."""

import gzip
import hashlib
import json

import pytest

from tools import native_admin_assets as assets


@pytest.fixture
def source(tmp_path):
    root = tmp_path / "dist"
    root.mkdir()
    (root / "assets").mkdir()
    (root / "native-admin.html").write_bytes(b"<html>preview</html>")
    (root / "assets/app-abc.js").write_bytes(b"const preview = true;")
    (root / "assets/app-abc.css").write_bytes(b"body { margin: 0; }")
    (root / "assets/geist-abc.woff2").write_bytes(b"synthetic-font")
    return root


def test_deterministic_manifest_and_payloads(source, tmp_path):
    first, second = tmp_path / "first", tmp_path / "second"
    manifest = assets.package(source, first)
    assert assets.package(source, second) == manifest
    assert (first / "manifest.json").read_bytes() == (second / "manifest.json").read_bytes()
    assert json.loads((first / "manifest.json").read_text()) == manifest
    for item in manifest["assets"]:
        raw = (source / item["path"]).read_bytes()
        packed = (first / item["path"]).read_bytes()
        assert packed == (second / item["path"]).read_bytes()
        assert hashlib.sha256(packed).hexdigest() == item["sha256"]
        assert len(packed) == item["packed_bytes"]
        assert len(raw) == item["raw_bytes"]
        assert (gzip.decompress(packed) if item["content_encoding"] == "gzip" else packed) == raw
    assert manifest["packed_bytes"] == sum(x["packed_bytes"] for x in manifest["assets"])


@pytest.mark.parametrize("name", ["404.html", "texture.jpg", "assets/secret.txt"])
def test_rejects_unexpected_assets(source, tmp_path, name):
    (source / name).write_bytes(b"unexpected")
    target = tmp_path / "packed"
    with pytest.raises(ValueError, match="unexpected"):
        assets.package(source, target)
    assert not target.exists()


def test_rejects_symlink(source, tmp_path):
    (source / "assets/link.js").symlink_to(source / "assets/app-abc.js")
    with pytest.raises(ValueError, match="symlink"):
        assets.package(source, tmp_path / "packed")


def test_rejects_over_budget_and_incomplete(source, tmp_path, monkeypatch):
    monkeypatch.setattr(assets, "MAX_PACKED_BYTES", 1)
    with pytest.raises(ValueError, match="packed asset budget"):
        assets.package(source, tmp_path / "packed")
    monkeypatch.setattr(assets, "MAX_PACKED_BYTES", 256 * 1024)
    (source / "assets/app-abc.js").unlink()
    with pytest.raises(ValueError, match="incomplete"):
        assets.package(source, tmp_path / "packed")


def test_refuses_existing_or_nested_destination(source, tmp_path):
    with pytest.raises(ValueError, match="outside source"):
        assets.package(source, source / "packed")
    with pytest.raises(ValueError, match="must not exist"):
        assets.package(source, tmp_path)


def test_embed_exact_deterministic_payloads(source, tmp_path):
    packed = tmp_path / "packed"
    manifest = assets.package(source, packed)
    first, second = tmp_path / "first.cpp", tmp_path / "second.cpp"
    assets.emit_cpp(packed, manifest, first)
    assets.emit_cpp(packed, manifest, second)
    assert first.read_bytes() == second.read_bytes()
    text = first.read_text()
    for index, item in enumerate(manifest["assets"]):
        data = (packed / item["path"]).read_bytes()
        literals = text.split(f"constexpr char asset_{index}[] =", 1)[1].split(";", 1)[0]
        escaped = "".join(line.strip().strip('"') for line in literals.splitlines())
        assert bytes.fromhex(escaped.replace("\\x", "")) == data
        assert f'"/{item["path"]}"' in text
    assert "bloomml_native_admin_assets" in text
    with pytest.raises(ValueError, match="must not exist"):
        assets.emit_cpp(packed, manifest, first)
    (packed / manifest["assets"][0]["path"]).write_bytes(b"tampered")
    with pytest.raises(ValueError, match="changed"):
        assets.emit_cpp(packed, manifest, tmp_path / "bad.cpp")


def test_source_provenance_and_stale_bundle_rejection(source, tmp_path):
    fingerprint = "b" * 64
    (source / "native-admin.html").write_text(
        f'<meta name="bloomml-frontend-source" content="{fingerprint}">'
    )
    with pytest.raises(ValueError, match="frontend source mismatch"):
        assets.package(source, tmp_path / "stale", expected_source="a" * 64)
    assert not (tmp_path / "stale").exists()
    packed = tmp_path / "packed"
    manifest = assets.package(source, packed, expected_source=fingerprint)
    assert manifest["frontend_source_sha256"] == fingerprint
    cpp = tmp_path / "bundle.cpp"
    assets.emit_cpp(packed, manifest, cpp)
    assert fingerprint in cpp.read_text()
    assert hashlib.sha256((packed / "manifest.json").read_bytes()).hexdigest() in cpp.read_text()

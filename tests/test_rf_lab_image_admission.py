import json
import struct

import pytest

from tools.rf_lab_image_admission import (
    APP_CAPACITY,
    APP_OFFSET,
    admit,
    digest,
    verify_factory_partition,
)


def fixture(root, source, rollback_sha, *, automatic=False):
    root.mkdir()
    img = b"synthetic " + source.encode()
    part = struct.pack("<HBBII16sI", 0x50AA, 0, 0, APP_OFFSET, APP_CAPACITY, b"factory", 0)
    part += b"\xff" * 32
    m = {
        "source_sha": source,
        "image_sha256": digest(img),
        "partition_sha256": digest(part),
        "size": len(img),
        "automatic_outputs": automatic,
        "rf_maintenance_only": True,
        "ml_mode": "shadow",
        "shelly_read_only": True,
        "rollback_sha256": rollback_sha,
        "model_sha256": "a" * 64,
        "model_header_sha256": "b" * 64,
    }
    (root / "growbox_ml_controller.bin").write_bytes(img)
    (root / "partition-table.bin").write_bytes(part)
    (root / "manifest.json").write_text(json.dumps(m))
    return m


@pytest.fixture
def pair(tmp_path):
    old = tmp_path / "old"
    new = tmp_path / "new"
    o = fixture(old, "1" * 40, "0" * 64)
    n = fixture(new, "2" * 40, o["image_sha256"])
    return new, old, "2" * 40, n["image_sha256"], "1" * 40, o["image_sha256"], n["partition_sha256"]


def test_admission(pair):
    assert admit(*pair)["offline_only"] is True


@pytest.mark.parametrize("index", [2, 3, 4, 5, 6])
def test_wrong_expected_identity(pair, index):
    values = list(pair)
    values[index] = "f" * len(values[index])
    with pytest.raises(ValueError):
        admit(*values)


@pytest.mark.parametrize(
    "field,value",
    [
        ("automatic_outputs", True),
        ("rf_maintenance_only", False),
        ("ml_mode", "active"),
        ("shelly_read_only", False),
        ("rollback_sha256", "0" * 64),
        ("model_sha256", "0" * 64),
        ("size", 1),
    ],
)
def test_bad_manifest(pair, field, value):
    path = pair[0] / "manifest.json"
    manifest = json.loads(path.read_text())
    manifest[field] = value
    path.write_text(json.dumps(manifest))
    with pytest.raises(ValueError):
        admit(*pair)


def test_tampered_image(pair):
    path = pair[0] / "growbox_ml_controller.bin"
    path.write_bytes(path.read_bytes() + b"bad")
    with pytest.raises(ValueError):
        admit(*pair)


def test_wrong_factory_offset():
    data = struct.pack("<HBBII16sI", 0x50AA, 0, 0, APP_OFFSET + 4096, APP_CAPACITY, b"factory", 0)
    with pytest.raises(ValueError):
        verify_factory_partition(data)


def test_candidate_cannot_be_rollback(pair):
    _, old, _, _, old_source, old_sha, part_sha = pair
    with pytest.raises(ValueError, match="candidate and rollback must be distinct"):
        admit(old, old, old_source, old_sha, old_source, old_sha, part_sha)

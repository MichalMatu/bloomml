"""Offline artifact admission for the isolated local RF lab profile.

This validates files only. It never opens a serial port, installs an image,
grants maintenance, or changes the existing build-only deployment guard.
"""

import argparse
import hashlib
import json
import re
import struct
from pathlib import Path

APP_OFFSET = 0x10000
APP_CAPACITY = 0x400000


def digest(data):
    return hashlib.sha256(data).hexdigest()


def require(condition, message):
    if not condition:
        raise ValueError(message)


def valid_sha(value, length):
    return isinstance(value, str) and re.fullmatch(rf"[0-9a-f]{{{length}}}", value) is not None


def verify_factory_partition(data):
    require(len(data) <= 4096 and len(data) >= 32, "invalid partition table length")
    factory = []
    for pos in range(0, len(data) - 31, 32):
        entry = data[pos : pos + 32]
        magic = struct.unpack_from("<H", entry)[0]
        if magic in (0xFFFF, 0xEBEB):
            break
        require(magic == 0x50AA, "invalid partition table entry")
        _, kind, subtype, offset, size, label, _ = struct.unpack("<HBBII16sI", entry)
        if kind == 0 and subtype == 0:
            factory.append((offset, size, label.split(b"\0", 1)[0]))
    require(factory == [(APP_OFFSET, APP_CAPACITY, b"factory")], "unexpected factory partition")


def verify_image(root, source, expected_image, expected_partition):
    require(valid_sha(source, 40), "invalid source SHA")
    require(valid_sha(expected_image, 64) and valid_sha(expected_partition, 64), "invalid digest")
    manifest = json.loads((root / "manifest.json").read_text())
    image = (root / "growbox_ml_controller.bin").read_bytes()
    partition = (root / "partition-table.bin").read_bytes()
    require(manifest["source_sha"] == source and source.encode() in image, "source mismatch")
    require(digest(image) == manifest["image_sha256"] == expected_image, "image digest mismatch")
    require(
        digest(partition) == manifest["partition_sha256"] == expected_partition,
        "partition digest mismatch",
    )
    require(
        len(image) == manifest["size"] and 0 < len(image) <= APP_CAPACITY, "image size mismatch"
    )
    require(
        manifest["automatic_outputs"] is False
        and manifest["rf_maintenance_only"] is True
        and manifest["ml_mode"] == "shadow"
        and manifest["shelly_read_only"] is True,
        "unexpected profile",
    )
    verify_factory_partition(partition)
    return manifest


def admit(candidate, rollback, source, image_sha, rollback_source, rollback_sha, partition_sha):
    new = verify_image(candidate, source, image_sha, partition_sha)
    old = verify_image(rollback, rollback_source, rollback_sha, partition_sha)
    require(
        candidate.resolve() != rollback.resolve() and image_sha != rollback_sha,
        "candidate and rollback must be distinct",
    )
    require(new["rollback_sha256"] == rollback_sha, "rollback binding mismatch")
    require(
        new["model_sha256"] == old["model_sha256"]
        and new["model_header_sha256"] == old["model_header_sha256"],
        "model mismatch",
    )
    require(
        (candidate / "partition-table.bin").read_bytes()
        == (rollback / "partition-table.bin").read_bytes(),
        "partition mismatch",
    )
    return {
        "source_sha": source,
        "image_sha256": image_sha,
        "rollback_source_sha": rollback_source,
        "rollback_sha256": rollback_sha,
        "partition_sha256": partition_sha,
        "app_offset": APP_OFFSET,
        "app_capacity": APP_CAPACITY,
        "offline_only": True,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--candidate", required=True, type=Path)
    parser.add_argument("--rollback", required=True, type=Path)
    parser.add_argument("--source", required=True)
    parser.add_argument("--image-sha", required=True)
    parser.add_argument("--rollback-source", required=True)
    parser.add_argument("--rollback-sha", required=True)
    parser.add_argument("--partition-sha", required=True)
    args = parser.parse_args()
    print(
        json.dumps(
            admit(
                args.candidate,
                args.rollback,
                args.source,
                args.image_sha,
                args.rollback_source,
                args.rollback_sha,
                args.partition_sha,
            ),
            sort_keys=True,
        )
    )


if __name__ == "__main__":
    main()

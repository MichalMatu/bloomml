"""Synthetic fixtures only; no physical access."""

import json

import pytest

from tools.test_lab_replay import prepare_meter_capture, prepare_sd_capture


def write_rows(path, rows):
    path.write_text("".join(json.dumps(row) + "\n" for row in rows))
    return path


def header():
    return {
        "t": "session",
        "schema": "growbox-log-v3",
        "out_v": 2,
        "sid": "synthetic",
        "fw": "a" * 40,
        "backend": "sd",
        "rtc": 1,
        "sample_ms": 10000,
    }


def sample(u, tp):
    return {
        "t": "s",
        "v": 3,
        "u": u,
        "x": 1793736000 + u // 1000,
        "tp": tp,
        "scd": [1, 1, 24.0, 60.0, 700.0, 500],
        "xm": [1, 20.0, 55.0, 1000],
        "out": {"v": 2, "m": 2, "ta": 0, "la": 0, "ae": 1, "sl": 0, "ep": []},
    }


def test_fault_frames_and_sparse_time_are_preserved(tmp_path):
    path = write_rows(
        tmp_path / "fake.JL",
        [
            header(),
            sample(10000, [1, 24.0, 60.0, 100]),
            sample(20000, [1, 24.0, 60.0, 31000]),
            sample(50000, [0, 0.0, 0.0, 0]),
        ],
    )
    result = prepare_sd_capture(path)
    assert not result["complete_runtime_replay"]
    assert not result["physical_qualification"]
    assert len(result["source_sha256"]) == 64
    frames = result["frames"]
    assert len(frames) == 3
    assert frames[1]["input"]["tp357"]["age_ms"] == 31000
    assert not frames[2]["input"]["tp357"]["sampled"]
    assert frames[2]["input"]["tp357"]["temperature_c"] is None
    assert frames[2]["interval_ms"] == 30000
    assert not frames[0]["clock_alignment_verified"]


def test_reject_reset_or_duplicate_sample(tmp_path):
    path = write_rows(
        tmp_path / "fake.JL",
        [
            header(),
            sample(10000, [1, 24.0, 60.0, 100]),
            sample(10000, [1, 24.0, 60.0, 100]),
        ],
    )
    with pytest.raises(ValueError, match="nonmonotonic"):
        prepare_sd_capture(path)


def test_meter_remains_independent_aggregate(tmp_path):
    path = write_rows(
        tmp_path / "meter.ndjson",
        [
            {"unix_ms": 1000, "apower": 2.2},
            {"unix_ms": 2000, "apower": 99.2},
        ],
    )
    result = prepare_meter_capture(path)
    assert result["samples"][1]["aggregate_w"] == 99.2
    assert result["endpoint_ack"] is None
    assert not result["clock_alignment_verified"]


def test_meter_rejects_duplicate_timestamp(tmp_path):
    path = write_rows(
        tmp_path / "meter.ndjson",
        [
            {"unix_ms": 1000, "apower": 2.2},
            {"unix_ms": 1000, "apower": 99.2},
        ],
    )
    with pytest.raises(ValueError, match="nonmonotonic"):
        prepare_meter_capture(path)

"""Synthetic fixtures only; no physical access."""

import json

import pytest

from tools.test_lab_replay import crosscheck_sd_console, prepare_meter_capture, prepare_sd_capture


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
        "i": [1, 3],
        "c": [0, 1, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0],
        "ml": [1, 0, 0, 0.3, 0.4, 0.2, 0.3],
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


def console_sample(u):
    return {
        "soak_v": 3,
        "firmware_sha": "a" * 40,
        "uptime_ms": u,
        "rtc_unix_time_s": 1793736000 + u // 1000,
        "scd_sample": 1,
        "scd_available": 1,
        "scd_t": 24.0,
        "scd_rh": 60.0,
        "scd_co2": 700.0,
        "scd_age_ms": 500,
        "tp_sample": 1,
        "tp_t": 24.0,
        "tp_rh": 60.0,
        "tp_age_ms": 100,
        "xiaomi_sample": 1,
        "xiaomi_t": 20.0,
        "xiaomi_rh": 55.0,
        "xiaomi_age_ms": 1000,
        "supervisor_mode": 2,
        "transport_active": 0,
        "lifecycle_active": 0,
        "automation_requested": 1,
        "safety_latched": 0,
        "input_sampled": 1,
        "io_status": 3,
        "runtime_status": 0,
        "runtime_mode": 1,
        "rule_arb": 0,
        "rule_safety": 0,
        "applied_heater": 0.0,
        "applied_cooler": 0.0,
        "applied_fan": 0.0,
        "applied_humidifier": 0.0,
        "applied_dehumidifier": 0.0,
        "applied_co2": 0.0,
        "requested_fan": 0.3,
        "requested_humidifier": 0.4,
    }


def test_real_schema_diagnostics_are_preserved(tmp_path):
    p = write_rows(tmp_path / "s.JL", [header(), sample(10000, [1, 24.0, 60.0, 100])])
    d = prepare_sd_capture(p)["frames"][0]["logged_decisions"]
    assert d["io_status"] == 3 and d["controller"]["runtime_mode"] == 1
    assert d["ml"]["ml_evaluated"] and d["ml"]["ml_safe_fan"] == 0.2
    assert not d["physical_execution_verified"]


def test_crosscheck_reports_matches_and_mismatches(tmp_path):
    p = write_rows(tmp_path / "s.JL", [header(), sample(10000, [1, 24.0, 60.0, 100])])
    c = console_sample(10000)
    q = write_rows(tmp_path / "serial.ndjson", [c])
    result = crosscheck_sd_console(p, q)
    assert result["passed"] and result["comparisons"] == 34
    assert not result["same_boot_verified"]
    assert not result["physical_qualification"]
    c["tp_age_ms"] = 101
    write_rows(q, [c])
    result = crosscheck_sd_console(p, q)
    assert not result["passed"] and [m["field"] for m in result["mismatches"]] == ["tp_age_ms"]


def test_crosscheck_never_nearest_neighbor(tmp_path):
    p = write_rows(tmp_path / "s.JL", [header(), sample(10000, [1, 24.0, 60.0, 100])])
    q = write_rows(tmp_path / "serial.ndjson", [console_sample(10001)])
    result = crosscheck_sd_console(p, q)
    assert not result["passed"] and result["unmatched_uptime_ms"] == [10000]


def test_crosscheck_rejects_mixed_firmware_or_duplicate_uptime(tmp_path):
    p = write_rows(tmp_path / "s.JL", [header(), sample(10000, [1, 24.0, 60.0, 100])])
    c = console_sample(10000)
    q = write_rows(tmp_path / "serial.ndjson", [c, c])
    with pytest.raises(ValueError, match="strictly increasing"):
        crosscheck_sd_console(p, q)
    c["firmware_sha"] = "b" * 40
    write_rows(q, [c])
    with pytest.raises(ValueError, match="firmware mismatch"):
        crosscheck_sd_console(p, q)


def test_invalid_logged_ml_array_rejected(tmp_path):
    r = sample(10000, [1, 24.0, 60.0, 100])
    r["ml"] = [1]
    p = write_rows(tmp_path / "s.JL", [header(), r])
    with pytest.raises(ValueError, match="invalid ML diagnostic array"):
        prepare_sd_capture(p)


@pytest.mark.parametrize("identity", [None, "", "unknown", "a" * 7, "z" * 40])
def test_crosscheck_rejects_unproven_firmware_identity(tmp_path, identity):
    h = header()
    c = console_sample(10000)
    if identity is None:
        del h["fw"]
        del c["firmware_sha"]
    else:
        h["fw"] = identity
        c["firmware_sha"] = identity
    p = write_rows(tmp_path / "s.JL", [h, sample(10000, [1, 24.0, 60.0, 100])])
    q = write_rows(tmp_path / "serial.ndjson", [c])
    with pytest.raises(ValueError, match="firmware identity"):
        crosscheck_sd_console(p, q)


def test_replay_rejects_duplicate_session_identity(tmp_path):
    p = write_rows(tmp_path / "s.JL", [header(), sample(10000, [1, 24.0, 60.0, 100])])
    raw = p.read_text()
    raw = raw.replace('"sid": "synthetic"', '"sid": "other", "sid": "synthetic"', 1)
    p.write_text(raw)
    with pytest.raises(ValueError, match="duplicate JSON key: sid"):
        prepare_sd_capture(p)


def test_replay_rejects_duplicate_nested_output_evidence(tmp_path):
    p = write_rows(tmp_path / "s.JL", [header(), sample(10000, [1, 24.0, 60.0, 100])])
    raw = p.read_text()
    raw = raw.replace('"ta": 0', '"ta": 1, "ta": 0', 1)
    p.write_text(raw)
    with pytest.raises(ValueError, match="duplicate JSON key: ta"):
        prepare_sd_capture(p)


def test_meter_rejects_duplicate_measurement(tmp_path):
    p = tmp_path / "meter.ndjson"
    p.write_text('{"unix_ms": 1000, "apower": 900, "apower": 0}\n')
    with pytest.raises(ValueError, match="duplicate JSON key: apower"):
        prepare_meter_capture(p)


def test_crosscheck_rejects_duplicate_serial_evidence(tmp_path):
    p = write_rows(tmp_path / "s.JL", [header(), sample(10000, [1, 24.0, 60.0, 100])])
    q = write_rows(tmp_path / "serial.ndjson", [console_sample(10000)])
    raw = q.read_text()
    raw = raw.replace('"io_status": 3', '"io_status": 0, "io_status": 3', 1)
    q.write_text(raw)
    with pytest.raises(ValueError, match="duplicate JSON key: io_status"):
        crosscheck_sd_console(p, q)


def test_command_execution_evidence_does_not_promote_legacy_or_failed_requests(tmp_path):
    r = sample(10000, [1, 24.0, 60.0, 100])
    r["c"][4] = 0.8
    r["c"][6] = 1.0
    p = write_rows(tmp_path / "s.JL", [header(), r])
    d = prepare_sd_capture(p)["frames"][0]["logged_decisions"]
    assert d["execution_known_mask"] is None
    assert all(value is None for value in d["command_execution"].values())
    r["ek"] = 0
    d = prepare_sd_capture(write_rows(p, [header(), r]))["frames"][0]["logged_decisions"]
    assert d["execution_known_mask"] == 0
    assert all(value is None for value in d["command_execution"].values())
    r["i"][1] = 0
    r["ek"] = 4
    d = prepare_sd_capture(write_rows(p, [header(), r]))["frames"][0]["logged_decisions"]
    assert d["command_execution"]["applied_fan"] == 1.0
    assert d["command_execution"]["applied_heater"] is None
    assert d["controller"]["applied_heater"] == 0.8
    assert not d["physical_execution_verified"]


@pytest.mark.parametrize("mask,io_status", [(64, 0), (True, 0), (-1, 0), (1, 2), (1, 3)])
def test_invalid_command_execution_mask_rejected(tmp_path, mask, io_status):
    r = sample(10000, [1, 24.0, 60.0, 100])
    r["i"][1] = io_status
    r["ek"] = mask
    with pytest.raises(ValueError, match="execution known mask"):
        prepare_sd_capture(write_rows(tmp_path / "s.JL", [header(), r]))


def test_crosscheck_command_execution_mask_when_present(tmp_path):
    r = sample(10000, [1, 24.0, 60.0, 100])
    r["ek"] = 0
    p = write_rows(tmp_path / "s.JL", [header(), r])
    c = console_sample(10000)
    c["execution_known_mask"] = 0
    q = write_rows(tmp_path / "serial.ndjson", [c])
    result = crosscheck_sd_console(p, q)
    assert result["passed"] and result["comparisons"] == 35
    c["execution_known_mask"] = 1
    write_rows(q, [c])
    result = crosscheck_sd_console(p, q)
    assert not result["passed"]
    assert [m["field"] for m in result["mismatches"]] == ["execution_known_mask"]

from copy import deepcopy

import pytest

from tools.test_lab_meter_capture import capture_window, meter_evidence


def status(boot="a" * 16, generation=2):
    return {
        "kind": "bloomml.native-status",
        "schema_version": 1,
        "boot_id": boot,
        "generation": generation,
        "captured_ms": 1000 * generation,
        "local_clock": {"valid": True, "unix_time_s": 1796640000},
        "supervisor": {"mode": "boot_locked", "output_ready": False, "transport_available": False},
        "cycle": {"decision": {"mode": "ml_shadow", "authoritative_ml": False}},
        "health": {"profile": {"activation_admitted": False}},
    }


def meter(available=True, power=0.0):
    return {
        "kind": "bloomml.shelly-meters",
        "schema_version": 1,
        "channels": [
            {
                "channel": 0,
                "available": available,
                "age_ms": 10 if available else None,
                "output": False if available else None,
                "power_w": power,
                "voltage_v": None,
                "current_a": None,
                "energy_wh": None,
                "temperature_c": None,
            }
        ],
    }


def getter(first, middle, last):
    rows = iter((first, middle, last))
    times = iter(range(1, 7))
    paths = []

    def get(path):
        paths.append(path)
        return {
            "host_start_unix_ns": next(times),
            "host_end_unix_ns": next(times),
            "body": next(rows),
        }

    return get, paths


def test_capture_separates_zero_power_from_missing():
    m = meter()
    second = deepcopy(meter(False, None)["channels"][0])
    second["channel"] = 1
    m["channels"].append(second)
    get, paths = getter(status(), m, status(generation=3))
    row = capture_window(get, "a" * 16)
    assert paths == ["/api/v1/status", "/api/v1/shelly", "/api/v1/status"]
    assert row["channels"][0]["power_w"] == 0
    assert row["channels"][1]["power_w"] is None
    assert not row["independent_aggregate_verified"]
    assert not row["clock_alignment_verified"]
    assert not row["physical_qualification"]


@pytest.mark.parametrize("last", [status(boot="b" * 16), status(generation=1)])
def test_reject_changed_boot_or_regression(last):
    get, _ = getter(status(), meter(), last)
    with pytest.raises(ValueError):
        capture_window(get)


def test_reject_authority_change():
    bad = status()
    bad["cycle"]["decision"]["authoritative_ml"] = True
    get, _ = getter(status(), meter(), bad)
    with pytest.raises(ValueError):
        capture_window(get)


@pytest.mark.parametrize(
    "key,value", [("age_ms", 10000), ("power_w", float("nan")), ("channel", 1), ("output", None)]
)
def test_reject_malformed_meter(key, value):
    m = meter()
    m["channels"][0][key] = value
    with pytest.raises(ValueError):
        meter_evidence(m)


def test_reject_unavailable_zero():
    with pytest.raises(ValueError):
        meter_evidence(meter(False, 0.0))


def test_reject_wrong_expected_boot():
    get, _ = getter(status(), meter(), status())
    with pytest.raises(ValueError):
        capture_window(get, "b" * 16)

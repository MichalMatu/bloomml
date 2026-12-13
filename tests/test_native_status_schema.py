"""Read-only native status wire contract tests (draft A1)."""

import json
from pathlib import Path

import pytest
from jsonschema import Draft202012Validator

SCHEMA = json.loads(
    (Path(__file__).resolve().parents[1] / "schemas/native-status.v1.draft.schema.json").read_text()
)
VALIDATOR = Draft202012Validator(SCHEMA)
ROLES = ("heater", "cooler", "exhaust_fan", "humidifier", "dehumidifier", "co2_doser")


def frame():
    return {
        "kind": "bloomml.native-status",
        "schema_version": 1,
        "boot_id": "0000000000000001",
        "generation": 1,
        "captured_ms": 1000,
        "cycle": {
            "input_sampled": False,
            "process_ran": False,
            "input": None,
            "decision": None,
            "io_status": "actuator_fault_latched",
            "fail_safe_attempted": True,
            "fail_safe_applied": False,
        },
        "supervisor": {
            "mode": "fault_locked",
            "transport_available": False,
            "output_ready": False,
        },
        "outputs": None,
        "health": {
            "wifi": {"state": "unknown", "captured_ms": 1000},
            "storage": None,
            "profile": None,
        },
    }


def fallback_step():
    data = frame()
    data["cycle"].update(
        process_ran=True,
        io_status="input_unavailable",
        fail_safe_attempted=False,
        input={
            "sensor_timeout_ms": 30000,
            "measurements": {
                key: {"status": "unavailable", "value": None, "age_ms": None}
                for key in (
                    "air_temperature_c",
                    "relative_humidity_pct",
                    "co2_ppm",
                    "outside_temperature_c",
                    "outside_humidity_pct",
                )
            },
            "humidity_mode": "rh",
            "targets": {
                "air_temperature_c": 24,
                "relative_humidity_pct": 60,
                "air_vpd_kpa": 1,
                "co2_enabled": False,
                "co2_ppm": 420,
            },
            "light_level": 0,
            "capabilities": dict.fromkeys(ROLES, False),
            "previous": dict.fromkeys(ROLES, 0),
        },
        decision={
            "mode": "rule",
            "authoritative_ml": False,
            "rule_safe": dict.fromkeys(ROLES, 0),
            "ml_safe": None,
            "execution": dict.fromkeys(ROLES, None),
            "arbitration_interventions": 0,
            "safety_interventions": 0,
            "runtime_status": "ok",
        },
    )
    return data


def test_partial_goals_and_unsupported_legacy_ml_status():
    data = fallback_step()
    data["cycle"]["input"]["targets"].update(temperature_enabled=True, humidity_enabled=False)
    data["cycle"]["decision"].update(mode="ml_shadow", runtime_status="ml_unsupported_goals")
    VALIDATOR.validate(data)
    data["cycle"]["input"]["targets"]["humidity_enabled"] = "false"
    assert not VALIDATOR.is_valid(data)


def test_schema_is_valid():
    Draft202012Validator.check_schema(SCHEMA)


def test_latched_fault_without_process():
    VALIDATOR.validate(frame())


def test_fallback_is_distinct_from_no_process():
    data = fallback_step()
    VALIDATOR.validate(data)
    data["cycle"]["input"] = None
    assert not VALIDATOR.is_valid(data)


@pytest.mark.parametrize("value", [0, 420])
def test_unavailable_measurement_cannot_claim_numeric_value(value):
    data = fallback_step()
    data["cycle"]["input"]["measurements"]["co2_ppm"]["value"] = value
    assert not VALIDATOR.is_valid(data)


def test_local_clock_optional_and_explicit_validity():
    data = frame()
    VALIDATOR.validate(data)
    data["local_clock"] = {
        "valid": True,
        "unix_time_s": 1796588733,
        "last_ntp_sync_unix_s": 1796588730,
    }
    VALIDATOR.validate(data)
    data["local_clock"]["valid"] = False
    assert not VALIDATOR.is_valid(data)
    data["local_clock"]["unix_time_s"] = None
    VALIDATOR.validate(data)
    data["local_clock"]["last_ntp_sync_unix_s"] = None
    VALIDATOR.validate(data)
    data["local_clock"]["last_ntp_sync_unix_s"] = 1
    assert not VALIDATOR.is_valid(data)


def test_unavailable_transport_cannot_be_ready():
    data = frame()
    data["supervisor"]["output_ready"] = True
    assert not VALIDATOR.is_valid(data)


def test_restored_command_has_no_current_boot_timestamp():
    data = frame()
    command = {"state": "on", "source": None, "at_ms": None, "provenance": "restored"}
    data["outputs"] = {
        "captured_ms": 1000,
        "endpoints": [
            {
                "endpoint_id": 1,
                "requested": None,
                "resolved": None,
                "attempt": None,
                "last_successful_command": command,
                "physical_observation": None,
            }
        ],
    }
    VALIDATOR.validate(data)
    command["at_ms"] = 0
    assert not VALIDATOR.is_valid(data)


def test_failure_cannot_claim_unattempted_failsafe_success():
    data = frame()
    data["cycle"].update(fail_safe_attempted=False, fail_safe_applied=True)
    assert not VALIDATOR.is_valid(data)


def test_optional_goal_diagnostics_preserve_old_frames_and_reject_unknown_bits():
    data = fallback_step()
    VALIDATOR.validate(data)
    decision = data["cycle"]["decision"]
    goals = dict.fromkeys(
        (
            "unmet",
            "measurement_unusable",
            "target_invalid",
            "no_equipment",
            "no_usable_route",
            "constrained",
            "conditional_ventilation",
            "disabled",
            "ventilation_uncertain",
        ),
        0,
    )
    goals.update(unmet=3, measurement_unusable=1, no_equipment=2)
    decision.update(rule_goals=goals, ml_goals=None)
    VALIDATOR.validate(data)
    decision["rule_goals"]["unmet"] = 8
    assert not VALIDATOR.is_valid(data)
    decision["rule_goals"]["unmet"] = 3
    decision["rule_goals"]["unmet"] = True
    assert not VALIDATOR.is_valid(data)
    decision["rule_goals"]["unmet"] = 3
    decision["ml_goals"] = dict(goals)
    assert not VALIDATOR.is_valid(data)
    decision.update(mode="ml_shadow", ml_safe=dict.fromkeys(ROLES, 0))
    VALIDATOR.validate(data)
    del decision["ml_goals"]["disabled"]
    assert not VALIDATOR.is_valid(data)


def test_owner_mode_is_optional_and_not_physical_truth():
    data = frame()
    entry = {
        "endpoint_id": 1,
        "requested": None,
        "resolved": None,
        "attempt": None,
        "last_successful_command": None,
        "physical_observation": None,
    }
    data["outputs"] = {"captured_ms": 1000, "endpoints": [entry]}
    VALIDATOR.validate(data)
    for mode, requested in (("locked", None), ("auto", None), ("manual", "on"), ("manual", "off")):
        entry["owner_mode"] = {"mode": mode, "manual_requested": requested}
        VALIDATOR.validate(data)
    for mode, requested in (("locked", "on"), ("auto", "off"), ("manual", None), ("unknown", None)):
        entry["owner_mode"] = {"mode": mode, "manual_requested": requested}
        assert not VALIDATOR.is_valid(data)

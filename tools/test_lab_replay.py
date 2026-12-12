"""Offline Test Lab input preparation, not calibration or physical qualification.

Keep stale/missing sensor frames that the calibration importer intentionally drops.
The SD sample is not a full climate-runtime-trace: targets, exact tick cadence and
model identity are absent. Do not invent them or treat sparse capture as continuous.
"""

from __future__ import annotations

import argparse
import hashlib
import json
import math
import re
from dataclasses import asdict
from pathlib import Path
from typing import Any

from tools.output_supervisor_h import LOG_SCHEMA, parse_output_snapshot


def _integer(value: object) -> int:
    if type(value) is not int or value < 0:
        raise ValueError("expected nonnegative integer")
    return value


def _flag(value: object) -> bool:
    if type(value) is not int or value not in (0, 1):
        raise ValueError("expected binary flag")
    return bool(value)


def _finite(value: object) -> float | None:
    if type(value) not in (int, float):
        return None
    return float(value) if math.isfinite(value) else None


def _sensor(values: object, *, scd: bool = False) -> dict[str, Any]:
    if not isinstance(values, list) or len(values) != (6 if scd else 4):
        raise ValueError("unexpected sensor array")
    sampled = _flag(values[0])
    available = _flag(values[1]) if scd else None
    offset = 2 if scd else 1
    temperature = _finite(values[offset])
    humidity = _finite(values[offset + 1])
    age = _integer(values[-1])
    result = {
        "sampled": sampled,
        "available": available,
        "age_ms": age,
        "temperature_c": temperature if sampled else None,
        "humidity_pct": humidity if sampled else None,
    }
    if scd:
        result["co2_ppm"] = _finite(values[4]) if sampled else None
    return result


def _decode(raw: bytes) -> dict[str, Any]:
    def reject_constant(token: str) -> None:
        raise ValueError(f"invalid JSON constant {token}")

    def unique_object(pairs: list[tuple[str, Any]]) -> dict[str, Any]:
        result: dict[str, Any] = {}
        for key, value in pairs:
            if key in result:
                raise ValueError(f"duplicate JSON key: {key}")
            result[key] = value
        return result

    # A capture is evidence, not a last-key-wins configuration file.
    row = json.loads(raw, parse_constant=reject_constant, object_pairs_hook=unique_object)
    if not isinstance(row, dict):
        raise ValueError("record must be an object")
    return row


_CONTROLLER_FIELDS = (
    "runtime_status",
    "runtime_mode",
    "rule_arb",
    "rule_safety",
    "applied_heater",
    "applied_cooler",
    "applied_fan",
    "applied_humidifier",
    "applied_dehumidifier",
    "applied_co2",
)
_ML_FIELDS = (
    "ml_evaluated",
    "ml_arbitration_interventions",
    "ml_safety_interventions",
    "requested_fan",
    "requested_humidifier",
    "ml_safe_fan",
    "ml_safe_humidifier",
)


def _logged_number(value: object) -> float:
    number = _finite(value)
    if number is None:
        raise ValueError("invalid logged numeric value")
    return number


def _logged_decisions(row: dict[str, Any]) -> dict[str, Any]:
    i, c, ml = row["i"], row["c"], row["ml"]
    if not isinstance(i, list) or len(i) != 2:
        raise ValueError("invalid input status array")
    if not isinstance(c, list) or len(c) != len(_CONTROLLER_FIELDS):
        raise ValueError("invalid controller array")
    if not isinstance(ml, list) or len(ml) != len(_ML_FIELDS):
        raise ValueError("invalid ML diagnostic array")
    io_status = _integer(i[1])
    controller = {
        name: _integer(v) if n < 4 else _logged_number(v)
        for n, (name, v) in enumerate(zip(_CONTROLLER_FIELDS, c, strict=True))
    }
    # Legacy records cannot establish per-role command truth. Do not infer
    # execution from a zero request or even successful transport elsewhere.
    mask = None
    if "ek" in row:
        mask = row["ek"]
        if type(mask) is not int or not 0 <= mask <= 63 or (io_status not in (0, 1) and mask):
            raise ValueError("invalid execution known mask")
    return {
        "input_sampled": _flag(i[0]),
        "io_status": io_status,
        "controller": controller,
        "execution_known_mask": mask,
        "command_execution": {
            name: controller[name] if mask is not None and mask & (1 << bit) else None
            for bit, name in enumerate(_CONTROLLER_FIELDS[4:])
        },
        "ml": {
            name: (_flag(v) if n == 0 else _integer(v) if n < 3 else _logged_number(v))
            for n, (name, v) in enumerate(zip(_ML_FIELDS, ml, strict=True))
        },
        # Logged applied values are not a physical state observation.
        "physical_execution_verified": False,
    }


def prepare_sd_capture(path: Path) -> dict[str, Any]:
    """Normalize one copied SD .JL file; reject malformed capture as a unit."""
    raw = path.read_bytes()
    digest = hashlib.sha256(raw).hexdigest()
    session = None
    frames = []
    previous = None
    for line_no, line in enumerate(raw.decode("utf-8-sig").splitlines(), 1):
        if not line.strip():
            continue
        row = _decode(line.encode())
        kind = row.get("t")
        if kind == "session":
            if session is not None or row.get("schema") != LOG_SCHEMA or row.get("out_v") != 2:
                raise ValueError("unexpected session header")
            if not isinstance(row.get("sid"), str) or not row["sid"]:
                raise ValueError("missing session ID")
            session = {
                "id": row["sid"],
                "firmware_sha": row.get("fw"),
                "backend": row.get("backend"),
                "rtc_trusted_at_start": _flag(row["rtc"]),
                "sample_interval_ms": _integer(row["sample_ms"]),
            }
            continue
        if session is None or row.get("v") != 3:
            raise ValueError("missing session or unsupported record version")
        if kind == "h":
            continue
        if kind != "s":
            raise ValueError("unexpected record type")
        uptime = _integer(row["u"])
        if previous is not None and uptime <= previous:
            raise ValueError("nonmonotonic sample time")
        interval = None if previous is None else uptime - previous
        previous = uptime
        snapshot = parse_output_snapshot(row)
        endpoint_ids = [endpoint.endpoint for endpoint in snapshot.endpoints]
        if len(set(endpoint_ids)) != len(endpoint_ids):
            raise ValueError("duplicate endpoint")
        frames.append(
            {
                "source_line": line_no,
                "uptime_ms": uptime,
                "interval_ms": interval,
                # Session-start RTC is not a fresh per-sample synchronization proof.
                "recorded_unix_s": _integer(row["x"]),
                "clock_alignment_verified": False,
                "input": {
                    "tp357": _sensor(row["tp"]),
                    "scd41": _sensor(row["scd"], scd=True),
                    "xiaomi": _sensor(row["xm"]),
                },
                "output_observation": asdict(snapshot),
                "logged_decisions": _logged_decisions(row),
            }
        )
    if session is None or not frames:
        raise ValueError("no sample frames")
    return {
        "schema": "bloomml-lab-sd-input-v1",
        "source_sha256": digest,
        "session": session,
        "frames": frames,
        "complete_runtime_replay": False,
        "physical_qualification": False,
        "missing_context": [
            "exact profile",
            "per-tick inputs",
            "model identity",
            "clock alignment",
        ],
    }


def prepare_meter_capture(path: Path) -> dict[str, Any]:
    """Accept an explicit offline meter NDJSON stream, never infer endpoint ACK."""
    raw = path.read_bytes()
    samples = []
    previous = None
    for line in raw.splitlines():
        if not line.strip():
            continue
        row = _decode(line)
        timestamp = _integer(row["unix_ms"])
        watts = _finite(row["apower"])
        if watts is None or (previous is not None and timestamp <= previous):
            raise ValueError("invalid or nonmonotonic meter sample")
        previous = timestamp
        samples.append({"unix_ms": timestamp, "aggregate_w": watts})
    if not samples:
        raise ValueError("no meter samples")
    return {
        "schema": "bloomml-lab-meter-v1",
        "source_sha256": hashlib.sha256(raw).hexdigest(),
        "samples": samples,
        "endpoint_ack": None,
        "clock_alignment_verified": False,
    }


def crosscheck_sd_console(sd_path: Path, serial_path: Path) -> dict[str, Any]:
    """Compare sparse logger snapshots, not replayed controller computations.

    Caller must supply the matching serial capture; firmware identity, exact
    uptime and recorded RTC fields are checked. No nearest-neighbor matching,
    and no inference about synchronization with an external meter.
    """
    return _crosscheck_sd_console(prepare_sd_capture(sd_path), serial_path)


def _crosscheck_sd_console(sd: dict[str, Any], serial_path: Path) -> dict[str, Any]:
    firmware = sd["session"]["firmware_sha"]
    if not isinstance(firmware, str) or re.fullmatch(r"[0-9a-f]{40}", firmware) is None:
        raise ValueError("unproven SD firmware identity")
    raw = serial_path.read_bytes()
    serial_by_time = {}
    previous = None
    for line in raw.splitlines():
        if not line.strip():
            continue
        row = _decode(line)
        if row.get("soak_v") != 3 or row.get("firmware_sha") != firmware:
            raise ValueError("serial capture schema or firmware mismatch")
        uptime = _integer(row["uptime_ms"])
        if previous is not None and uptime <= previous:
            raise ValueError("serial uptime not strictly increasing")
        previous = uptime
        serial_by_time[uptime] = row
    if not serial_by_time:
        raise ValueError("empty serial capture")
    counts: dict[str, int] = {}
    mismatches = []
    unmatched = []

    def compare(uptime, key, left, right, tolerance=0.0):
        counts[key] = counts.get(key, 0) + 1
        # Both serialized formats round the same logged values. Never coerce
        # strings to numbers or accept bool as an arbitrary numeric value.
        if type(left) in (float, int) and type(right) in (float, int):
            ok = math.isfinite(left) and math.isfinite(right) and abs(left - right) <= tolerance
        else:
            ok = type(left) is type(right) and left == right
        if not ok:
            mismatches.append({"uptime_ms": uptime, "field": key, "sd": left, "serial": right})

    for f in sd["frames"]:
        u = f["uptime_ms"]
        r = serial_by_time.get(u)
        if r is None:
            unmatched.append(u)
            continue
        compare(u, "rtc_unix_time_s", f["recorded_unix_s"], r["rtc_unix_time_s"])
        for sensor, key in (("scd41", "scd"), ("tp357", "tp"), ("xiaomi", "xiaomi")):
            d = f["input"][sensor]
            compare(u, key + "_sample", int(d["sampled"]), r[key + "_sample"])
            if sensor == "scd41":
                compare(u, "scd_available", int(d["available"]), r["scd_available"])
            if d["sampled"]:
                compare(u, key + "_t", d["temperature_c"], r[key + "_t"], 0.011)
                compare(u, key + "_rh", d["humidity_pct"], r[key + "_rh"], 0.011)
                compare(u, key + "_age_ms", d["age_ms"], r[key + "_age_ms"])
                if sensor == "scd41":
                    compare(u, "scd_co2", d["co2_ppm"], r["scd_co2"], 0.51)
        for k, sk in (
            ("mode", "supervisor_mode"),
            ("transport_active", "transport_active"),
            ("lifecycle_active", "lifecycle_active"),
            ("automation_requested", "automation_requested"),
            ("safety_latched", "safety_latched"),
        ):
            compare(u, "out." + k, int(f["output_observation"][k]), r[sk])
        decision = f["logged_decisions"]
        compare(u, "input_sampled", int(decision["input_sampled"]), r["input_sampled"])
        compare(u, "io_status", decision["io_status"], r["io_status"])
        if decision["execution_known_mask"] is not None or "execution_known_mask" in r:
            compare(
                u,
                "execution_known_mask",
                decision["execution_known_mask"],
                r.get("execution_known_mask"),
            )
        for n, k in enumerate(_CONTROLLER_FIELDS):
            compare(u, k, decision["controller"][k], r[k], 0.0011 if n >= 4 else 0)
        # Only these two ML diagnostic fields appear in serial soak v3.
        for k in ("requested_fan", "requested_humidifier"):
            compare(u, k, decision["ml"][k], r[k], 0.0011)
    return {
        "sd_source_sha256": sd["source_sha256"],
        "serial_sha256": hashlib.sha256(raw).hexdigest(),
        "firmware_sha": sd["session"]["firmware_sha"],
        "sd_session_id": sd["session"]["id"],
        "sd_frames": len(sd["frames"]),
        "serial_frames": len(serial_by_time),
        "exact_uptime_matches": len(sd["frames"]) - len(unmatched),
        "unmatched_uptime_ms": unmatched,
        "fields_compared": counts,
        "comparisons": sum(counts.values()),
        "mismatches": mismatches,
        "passed": not unmatched and not mismatches,
        "complete_runtime_replay": False,
        "physical_qualification": False,
        "external_clock_alignment_verified": False,
        "same_boot_verified": False,
    }


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sd", type=Path, required=True)
    parser.add_argument("--meter", type=Path)
    parser.add_argument("--serial", type=Path, help="matching offline soak v3 NDJSON")
    args = parser.parse_args()
    result = {"sd": prepare_sd_capture(args.sd)}
    if args.meter:
        result["meter"] = prepare_meter_capture(args.meter)
    if args.serial:
        result["crosscheck"] = _crosscheck_sd_console(result["sd"], args.serial)
    print(json.dumps(result, allow_nan=False, separators=(",", ":")))
    return 1 if args.serial and not result["crosscheck"]["passed"] else 0


if __name__ == "__main__":
    raise SystemExit(main())

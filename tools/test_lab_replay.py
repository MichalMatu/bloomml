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

    row = json.loads(raw, parse_constant=reject_constant)
    if not isinstance(row, dict):
        raise ValueError("record must be an object")
    return row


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


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--sd", type=Path, required=True)
    parser.add_argument("--meter", type=Path)
    args = parser.parse_args()
    result = {"sd": prepare_sd_capture(args.sd)}
    if args.meter:
        result["meter"] = prepare_meter_capture(args.meter)
    print(json.dumps(result, allow_nan=False, separators=(",", ":")))
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

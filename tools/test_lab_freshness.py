"""Offline analysis of bounded H1 API and USB freshness evidence.

Input is the existing H1_* JSON-line evidence emitted by the read-only lab.
Never infer continuity between samples, exact loss duration or causality from
the independently timed USB and API streams. No device or network access.
"""

from __future__ import annotations

import argparse
import json
import math
from collections import Counter
from pathlib import Path

SIGNALS = (
    "air_temperature_c",
    "relative_humidity_pct",
    "co2_ppm",
    "outside_temperature_c",
    "outside_humidity_pct",
)
TIMEOUT_MS = 30_000
API_MARKERS = ("H1_SENSOR_SAMPLE", "H1_GAP_API")
USB_MARKER = "H1_GAP_USB"


def integer(value: object) -> int:
    if type(value) is not int or value < 0:
        raise ValueError("expected nonnegative integer")
    return value


def split_evidence(lines):
    api, usb = [], []
    for line in lines:
        marker, _, payload = line.partition(" ")
        if marker not in (*API_MARKERS, USB_MARKER):
            continue
        row = json.loads(payload)
        if not isinstance(row, dict):
            raise ValueError("expected evidence object")
        (usb if marker == USB_MARKER else api).append(row)
    return api, usb


def api_report(rows, *, max_capture_gap_ms):
    if not rows:
        raise ValueError("no API evidence")
    counts = {key: Counter() for key in SIGNALS}
    max_ages = dict.fromkeys(SIGNALS, None)
    previous = None
    capture_gaps = 0
    max_gap = 0
    for row in rows:
        stamp, generation = integer(row["captured_ms"]), integer(row["generation"])
        if integer(row.get("timeout_ms", TIMEOUT_MS)) != TIMEOUT_MS:
            raise ValueError("unexpected sensor freshness timeout")
        if previous is not None:
            old_stamp, old_generation = previous
            if stamp <= old_stamp or generation <= old_generation:
                raise ValueError("API capture/generation regression or duplicate")
            gap = stamp - old_stamp
            max_gap = max(max_gap, gap)
            capture_gaps += gap > max_capture_gap_ms
        previous = stamp, generation
        measurements = row["measurements"]
        if set(measurements) != set(SIGNALS):
            raise ValueError("unexpected measurement inventory")
        for key in SIGNALS:
            reading = measurements[key]
            status, age = reading["status"], reading["age_ms"]
            if status not in ("fresh", "stale", "invalid", "unavailable"):
                raise ValueError("unexpected measurement status")
            if status == "unavailable":
                if age is not None:
                    raise ValueError("unavailable measurement carries age")
            else:
                age = integer(age)
                if age > stamp:
                    raise ValueError("measurement predates boot")
                if (status == "fresh" and age > TIMEOUT_MS) or (
                    status == "stale" and age <= TIMEOUT_MS
                ):
                    raise ValueError("age/status disagreement")
                max_ages[key] = max(age, max_ages[key] or 0)
            counts[key][status] += 1
    nonfresh = sum(len(rows) - counts[key]["fresh"] for key in SIGNALS)
    return {
        "samples": len(rows),
        "status_counts": {key: dict(count) for key, count in counts.items()},
        "max_observed_age_ms": max_ages,
        "max_capture_gap_ms": max_gap,
        "capture_gaps": capture_gaps,
        "observed_nonfresh": nonfresh,
        "result": (
            "FAIL_OBSERVED_NONFRESH"
            if nonfresh
            else "INSUFFICIENT_COVERAGE"
            if capture_gaps or len(rows) < 2
            else "PASS_OBSERVED_SAMPLES_ONLY"
        ),
    }


def usb_report(rows):
    reports = {}
    for sensor in ("tp357", "xiaomi"):
        selected = [row for row in rows if row["sensor"] == sensor]
        if not selected:
            continue
        previous = None
        max_age = None
        missing = stale = no_progress = accepted_added = rejected_added = 0
        for row in selected:
            elapsed = row["elapsed_s"]
            if type(elapsed) not in (int, float) or not math.isfinite(elapsed) or elapsed < 0:
                raise ValueError("invalid USB observation time")
            packets, accepted, rejected = (
                integer(row[key]) for key in ("packets", "accepted", "rejected")
            )
            if accepted + rejected > packets:
                raise ValueError("impossible BLE counters")
            age = row["age_ms"]
            if age is None:
                missing += 1
            else:
                age = integer(age)
                max_age = max(age, max_age or 0)
                stale += age > TIMEOUT_MS
            if previous is not None:
                old_elapsed, old_packets, old_accepted, old_rejected = previous
                if (
                    elapsed <= old_elapsed
                    or packets < old_packets
                    or accepted < old_accepted
                    or rejected < old_rejected
                ):
                    raise ValueError("USB time/counter regression")
                accepted_added += accepted - old_accepted
                rejected_added += rejected - old_rejected
                no_progress += accepted == old_accepted
            previous = elapsed, packets, accepted, rejected
        reports[sensor] = {
            "observations": len(selected),
            "accepted_added": accepted_added,
            "rejected_added": rejected_added,
            "intervals_without_accepted_progress": no_progress,
            "observed_missing": missing,
            "observed_stale": stale,
            "max_observed_age_ms": max_age,
        }
    if any(row["sensor"] not in ("tp357", "xiaomi") for row in rows):
        raise ValueError("unexpected USB sensor")
    return reports


def analyze(lines, *, max_capture_gap_ms=10_000):
    if integer(max_capture_gap_ms) == 0:
        raise ValueError("capture gap must be positive")
    api, usb = split_evidence(lines)
    return {
        "api": api_report(api, max_capture_gap_ms=max_capture_gap_ms),
        "usb": usb_report(usb),
        "sensor_timeout_ms": TIMEOUT_MS,
        "continuous_coverage_proven": False,
        "cross_stream_causality_proven": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("evidence", type=Path)
    parser.add_argument("--max-capture-gap-ms", type=int, default=10_000)
    args = parser.parse_args()
    with args.evidence.open(encoding="utf-8") as source:
        report = analyze(source, max_capture_gap_ms=args.max_capture_gap_ms)
    print(json.dumps(report, indent=2, sort_keys=True))
    return (
        0
        if report["api"]["result"] == "PASS_OBSERVED_SAMPLES_ONLY"
        and not any(
            item["observed_missing"] or item["observed_stale"] for item in report["usb"].values()
        )
        else 1
    )


if __name__ == "__main__":
    raise SystemExit(main())

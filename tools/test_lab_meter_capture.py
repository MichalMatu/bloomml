"""Bounded read-only TL06 capture of local status and Shelly observations.

A host receipt time is not a meter observation timestamp. Bracketing the
meter read with status checks verifies a same-boot observation window, not
clock synchronization. Logical channels are not known aggregate load roles.
"""

import argparse
import http.client
import json
import math
import re
import time
from pathlib import Path

from tools.test_lab_wifi import ipv4

PATHS = ("/api/v1/status", "/api/v1/shelly")
MAX_RESPONSE = 262144
FIELDS = ("power_w", "voltage_v", "current_a", "energy_wh", "temperature_c")


def require(ok, message):
    if not ok:
        raise ValueError(message)


def status_evidence(row):
    require(
        row["kind"] == "bloomml.native-status" and row["schema_version"] == 1,
        "unexpected status contract",
    )
    boot = row["boot_id"]
    require(isinstance(boot, str) and re.fullmatch(r"[0-9a-f]{16}", boot), "invalid boot")
    supervisor = row["supervisor"]
    decision = row["cycle"]["decision"]
    require(
        supervisor["mode"] == "boot_locked"
        and supervisor["output_ready"] is False
        and supervisor["transport_available"] is False,
        "outputs not locked",
    )
    require(
        decision["mode"] == "ml_shadow"
        and decision["authoritative_ml"] is False
        and row["health"]["profile"]["activation_admitted"] is False,
        "authority changed",
    )
    for key in ("generation", "captured_ms"):
        require(type(row[key]) is int and row[key] >= 0, "invalid status timestamp")
    return {
        key: row[key] for key in ("boot_id", "generation", "captured_ms", "local_clock", "cycle")
    }


def meter_evidence(row):
    require(
        row["kind"] == "bloomml.shelly-meters" and row["schema_version"] == 1,
        "unexpected meter contract",
    )
    channels = row["channels"]
    require(isinstance(channels, list) and len(channels) <= 2, "unexpected channel count")
    result = []
    for index, channel in enumerate(channels):
        require(
            type(channel["channel"]) is int and channel["channel"] == index,
            "unexpected channel identity",
        )
        available, age, output = (channel[key] for key in ("available", "age_ms", "output"))
        require(type(available) is bool, "invalid availability")
        if available:
            require(
                type(age) is int and 0 <= age < 10_000 and type(output) is bool,
                "invalid fresh observation",
            )
        else:
            require(age is None and output is None, "unavailable channel carries observation")
        for key in FIELDS:
            value = channel[key]
            require(
                value is None
                or (available and type(value) in (int, float) and math.isfinite(value)),
                "invalid meter value",
            )
        result.append(
            {key: channel[key] for key in ("channel", "available", "age_ms", "output", *FIELDS)}
        )
    return result


def direct_get(address, path):
    require(path in PATHS, "request outside capture scope")
    connection = http.client.HTTPConnection(address, 80, timeout=4)
    start = time.time_ns()
    try:
        connection.request(
            "GET", path, headers={"Cache-Control": "no-cache", "Connection": "close"}
        )
        response = connection.getresponse()
        data = response.read(MAX_RESPONSE + 1)
        require(
            response.status == 200
            and len(data) <= MAX_RESPONSE
            and "application/json" in response.getheader("Content-Type", ""),
            "unexpected HTTP response",
        )
        return {
            "host_start_unix_ns": start,
            "host_end_unix_ns": time.time_ns(),
            "body": json.loads(data),
        }
    finally:
        connection.close()


def capture_window(get, expected_boot=None):
    before, meter, after = (get(path) for path in (PATHS[0], PATHS[1], PATHS[0]))
    first, last = status_evidence(before["body"]), status_evidence(after["body"])
    require(
        first["boot_id"] == last["boot_id"]
        and (expected_boot is None or last["boot_id"] == expected_boot),
        "boot changed",
    )
    require(
        last["generation"] >= first["generation"] and last["captured_ms"] >= first["captured_ms"],
        "status regression",
    )
    times = [
        entry[key]
        for entry in (before, meter, after)
        for key in ("host_start_unix_ns", "host_end_unix_ns")
    ]
    require(
        all(type(t) is int and t > 0 for t in times)
        and all(b >= a for a, b in zip(times, times[1:])),
        "host clock regression",
    )
    return {
        "schema_version": 1,
        "kind": "bloomml.tl06-passive-capture",
        "before": first,
        "after": last,
        "host_request_windows_unix_ns": times,
        "channels": meter_evidence(meter["body"]),
        "independent_aggregate_verified": False,
        "clock_alignment_verified": False,
        "physical_qualification": False,
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--address", required=True)
    parser.add_argument("--expected-boot", required=True)
    parser.add_argument("--output", required=True, type=Path)
    parser.add_argument("--samples", type=int, default=3)
    parser.add_argument("--interval-s", type=int, default=10)
    args = parser.parse_args()
    address = ipv4(args.address)
    require(address is not None, "missing address")
    require(re.fullmatch(r"[0-9a-f]{16}", args.expected_boot), "invalid expected boot")
    require(2 <= args.samples <= 120 and 5 <= args.interval_s <= 60, "invalid capture bounds")
    with args.output.open("x", encoding="utf-8") as output:
        for index in range(args.samples):
            row = capture_window(lambda path: direct_get(address, path), args.expected_boot)
            output.write(json.dumps(row, allow_nan=False, separators=(",", ":")) + "\n")
            output.flush()
            if index + 1 < args.samples:
                time.sleep(args.interval_s)
    return 0


if __name__ == "__main__":
    raise SystemExit(main())

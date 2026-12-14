"""Offline-only evidence triage and matched six-role Digital Twin diagnostics."""

from __future__ import annotations

import json
import math
from collections import Counter
from dataclasses import replace
from pathlib import Path

from .climate_simulator import (
    CLIMATE_OUTPUT_NAMES,
    ClimateAction,
    ClimateActuatorCapabilities,
    ClimateScenario,
    ClimateSimulator,
)
from .physics.growbox_dynamics import (
    GrowboxEquipment,
    GrowboxForcing,
    GrowboxGeometry,
    GrowboxPhysics,
    GrowboxState,
    GrowboxThermodynamics,
)


def triage_inventory(root: Path, inventory: dict):
    """Count actual recorded snapshots; independent observation != a request."""
    sources = []
    for item in inventory["items"]:
        path = item["path"]
        if (
            not path.startswith("build/")
            or not path.endswith(".ndjson")
            or "/source/" in path
            or "/tests/" in path
        ):
            continue
        p = root / path
        if not p.is_file():
            continue
        counts = Counter()
        seen = {
            k: set()
            for k in (
                "air_temperature_c",
                "relative_humidity_pct",
                "co2_ppm",
                "outside_temperature_c",
                "outside_humidity_pct",
            )
        }
        shapes = set()
        for line in p.open():
            try:
                row = json.loads(line)
            except ValueError:
                counts["parse_failure"] += 1
                continue
            counts["rows"] += 1
            if row.get("kind") and "clock_alignment_verified" in row:
                counts["passive_capture_rows"] += 1
                counts["aligned_capture"] += int(row.get("clock_alignment_verified") is True)
                counts["independent_aggregate_verified"] += int(
                    row.get("independent_aggregate_verified") is True
                )
            # Direct only: bridge and direct are duplicate views.
            status = row.get("direct_status", row.get("status"))
            if isinstance(status, dict) and isinstance(status.get("data"), dict):
                status = status["data"]
            if not isinstance(status, dict):
                continue
            shapes.update(status.keys())
            if not isinstance(status.get("cycle"), dict):
                continue
            counts["native_status"] += 1
            boot = status.get("boot_id")
            captured = status.get("captured_ms")
            cycle = status["cycle"]
            inp = cycle.get("input") or {}
            for key, signal in (inp.get("measurements") or {}).items():
                if key not in seen or not isinstance(signal, dict):
                    continue
                v = signal.get("value")
                age = signal.get("age_ms")
                if (
                    signal.get("status") == "fresh"
                    and isinstance(v, int | float)
                    and math.isfinite(v)
                ):
                    counts["fresh:" + key] += 1
                    # Derived identity is only a candidate, not independently
                    # verified sensor packet ID; no fitting on these keys.
                    if isinstance(captured, int) and isinstance(age, int) and boot:
                        seen[key].add((boot, captured - age))
            mode = (status.get("supervisor") or {}).get("mode")
            counts["mode:" + str(mode)] += 1
            for endpoint in (status.get("outputs") or {}).get("endpoints", []):
                obs = endpoint.get("physical_observation")
                if obs and obs.get("independent") is True:
                    counts["independent_endpoint_observations"] += 1
                if endpoint.get("requested") is not None:
                    counts["requested_endpoint_observations"] += 1
        if counts["rows"]:
            sources.append(
                {
                    "path": path,
                    "sha256": item.get("sha256"),
                    "counts": dict(counts),
                    "candidate_distinct_timestamps": {k: len(v) for k, v in seen.items()},
                    "status_shape": sorted(shapes),
                    "admission": "not_admitted_for_effect_fitting",
                }
            )
    return {
        "sources": sources,
        "rows": sum(x["counts"]["rows"] for x in sources),
        "native_status": sum(x["counts"].get("native_status", 0) for x in sources),
        "independent_endpoint_observations": sum(
            x["counts"].get("independent_endpoint_observations", 0) for x in sources
        ),
        "admitted_calibration_bundles": 0,
        "reason": "No admitted synchronized calibrated effective action / power and sensor source identity bundle; observation-only snapshots are not equipment-effect labels.",
    }


def triage_sd_export(path: Path) -> dict:
    """Inspect an exported SD NDJSON stream, never admit command projections as labels."""
    counts = Counter()
    sessions = set()
    active = False
    last_uptime = -1

    def uint(value, maximum):
        return type(value) is int and 0 <= value <= maximum

    def numeric(value, low, high):
        return type(value) in (int, float) and math.isfinite(value) and low <= value <= high

    with path.open("rb") as stream:
        while line := stream.readline(4097):
            if len(line) > 4096 or not line.endswith(b"\n"):
                raise ValueError("Oversized or incomplete SD record")
            try:
                row = json.loads(line)
            except ValueError:
                counts["parse_failure"] += 1
                continue
            if not isinstance(row, dict):
                counts["parse_failure"] += 1
                continue
            if row.get("t") == "session":
                sid, fw = row.get("sid"), row.get("fw")
                active = (
                    row.get("schema") == "growbox-log-v3"
                    and row.get("backend") == "sd"
                    and row.get("out_v") == 2
                    and isinstance(sid, str)
                    and len(sid) == 8
                    and all(c in "0123456789abcdef" for c in sid.lower())
                    and isinstance(fw, str)
                    and len(fw) == 40
                    and all(c in "0123456789abcdef" for c in fw.lower())
                    and sid.lower() not in sessions
                )
                if active:
                    sessions.add(sid.lower())
                else:
                    counts["invalid_or_duplicate_header"] += 1
                last_uptime = -1
                continue
            if row.get("t") != "s":
                continue
            counts["samples"] += 1
            u = row.get("u")
            if not active or row.get("v") != 3 or not uint(u, 2**64 - 1) or u <= last_uptime:
                counts["unbound_or_nonmonotonic_sample"] += 1
                continue
            last_uptime = u
            counts["bound_samples"] += 1
            cl, cg = row.get("cl"), row.get("cg")
            if not isinstance(cl, list) or len(cl) != 6:
                counts["missing_cycle"] += 1
                continue
            if cl[0] == 1 and numeric(cl[1], -20, 70):
                counts["fresh:temperature"] += 1
            if not isinstance(cg, list) or len(cg) != 8 or not uint(cg[0], 127):
                counts["missing_or_invalid_joint_input"] += 1
                continue
            counts["joint_input_samples"] += 1
            for index, name, low, high in (
                (1, "humidity", 0, 100),
                (2, "co2", 250, 5000),
                (3, "outside_temperature", -20, 70),
                (4, "outside_humidity", 0, 100),
            ):
                if cg[0] & (1 << (index - 1)) and numeric(cg[index], low, high):
                    counts["fresh:" + name] += 1
            if cg[0] & 48 == 48:
                counts["conflicting_humidity_targets"] += 1
            mask, commands = row.get("ek"), row.get("c")
            if uint(mask, 63) and isinstance(commands, list) and len(commands) == 10:
                for index, value in enumerate(commands[4:]):
                    if mask & (1 << index) and numeric(value, 0, 1):
                        counts["known_command_projections"] += 1
            out = row.get("out")
            if isinstance(out, dict) and out.get("v") == 2:
                endpoints = out.get("ep")
                if isinstance(endpoints, list) and len(endpoints) <= 7:
                    counts["independent_observation_flags"] += sum(
                        isinstance(ep, list) and len(ep) == 32 and ep[31] == 1 for ep in endpoints
                    )
    return {
        "sessions": len(sessions),
        "counts": dict(counts),
        "admitted_calibration_bundles": 0,
        "reason": (
            "SD evidence alone lacks verified sensor and endpoint provenance, "
            "synchronized effective-action or power labels and calibration context."
        ),
    }


def full_scenario():
    base = ClimateScenario()
    caps = ClimateActuatorCapabilities()
    caps = replace(
        caps, **{r: replace(getattr(caps, r), available=True) for r in CLIMATE_OUTPUT_NAMES}
    )
    return replace(base, actuators=caps)


def rich_parameters(scenario):
    """Map named v6 units to rich nominal physics, not a calibration."""
    env, caps = scenario.environment, scenario.actuators
    geo = GrowboxGeometry(
        air_volume_m3=env.growbox_volume_m3,
        air_heat_capacity_multiplier=max(
            1.0, env.thermal_mass_j_per_k / (1200 * env.growbox_volume_m3)
        ),
        wall_outside_conductance_w_k=env.heat_loss_w_per_k,
    )
    eq = GrowboxEquipment(
        heater_power_w=caps.heater.max_power_w * caps.heater.efficiency,
        cooler_capacity_w=caps.cooler.max_cooling_w,
        exhaust_max_m3_h=caps.exhaust_fan.max_airflow_m3_h,
        infiltration_ach=env.air_leak_rate_ach,
        humidifier_output_g_h=caps.humidifier.max_output_g_h * caps.humidifier.delivery_efficiency,
        dehumidifier_removal_g_h=caps.dehumidifier.max_removal_g_h
        * caps.dehumidifier.delivery_efficiency,
        co2_injection_g_h=caps.co2_doser.max_injection_ppm_s
        * env.growbox_volume_m3
        * 0.0018
        * 3600,
    )
    return GrowboxPhysics(geometry=geo, equipment=eq)


def direction_probe():
    sc = full_scenario()
    initial = sc.initial_state
    p = rich_parameters(sc)

    def run(role):
        sim = ClimateSimulator(sc)
        rich = GrowboxThermodynamics(
            p,
            GrowboxState.initial(
                air_temperature_c=initial.air_temperature_c,
                rh_pct=initial.relative_humidity_pct,
                co2_ppm=initial.co2_ppm,
                volume_m3=p.geometry.air_volume_m3,
            ),
        )
        action = ClimateAction.from_mapping({role: 0.5} if role else {})
        for _ in range(30):
            state = sim.step(action, 10, light_level=0)
            forcing = GrowboxForcing(
                outside_temperature_c=initial.outside_temperature_c,
                outside_relative_humidity_pct=initial.outside_humidity_pct,
                outside_co2_ppm=sc.environment.outside_co2_ppm,
                **sim.effective_action.as_dict(),
            )
            rich.step(forcing, 10)
        obs = rich.observe(forcing)
        return [
            [state.air_temperature_c, state.relative_humidity_pct, state.co2_ppm],
            [rich.state.air_temperature_c, obs.rh_pct, rich.state.co2_ppm],
        ], rich.water_balance_residual_kg()

    base, _ = run(None)
    rows = []
    for role, axis, sign in (
        ("heater", 0, 1),
        ("cooler", 0, -1),
        ("exhaust_fan", 0, -1),
        ("humidifier", 1, 1),
        ("dehumidifier", 1, -1),
        ("co2_doser", 2, 1),
    ):
        vals, residual = run(role)
        delta = [
            [v - b for v, b in zip(a, z, strict=True)] for a, z in zip(vals, base, strict=True)
        ]
        rows.append(
            {
                "role": role,
                "v6_delta": delta[0],
                "rich_delta": delta[1],
                "expected_axis": axis,
                "direction_agrees": all(sign * d[axis] > 0 for d in delta),
                "water_balance_residual_kg": residual,
            }
        )
    return rows

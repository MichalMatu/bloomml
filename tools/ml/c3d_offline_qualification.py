"""C3d: 24-hour DEV-only qualification and portable FP32 parity.
Does not read final rows/seeds, train a model, access hardware or publish.
"""

from __future__ import annotations

import hashlib
import json
import subprocess
import time
from dataclasses import replace
from pathlib import Path
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np

from . import c3c_cpu_pilot as pilot
from . import c3c_joint_search as search
from .adaptive_predictive import FEATURES, OUTPUT_SCALE, caps_mask, encode_state, features

ROOT = Path("build/c3b-offline-20261211")
OUT = Path("build/c3d-offline-20261211")
MINUTES = 1440
WEATHER = ("mild_day_night", "hot_humid", "cold_dry")


def sha(path):
    return hashlib.sha256(Path(path).read_bytes()).hexdigest()


def ux_fingerprints():
    raw = subprocess.check_output(
        ["git", "status", "--porcelain=v1", "-z", "--untracked-files=all"]
    )
    paths = [Path(v[3:].decode()) for v in raw.split(b"\0") if v]
    selected = {}
    for p in paths:
        s = str(p)
        if p.is_file() and (
            s.startswith("web/")
            or s == "tools/check_native_admin_browser.py"
            or s == "docs/checkpoints/2026-12-10-ux-autonomous-work.md"
        ):
            selected[s] = sha(p)
    return selected


def install_24h_plan(condition):
    original = pilot.plan

    def plan24(group, minutes):
        scenario, _, noise = original(group, minutes)
        base_t = float(scenario.initial_state.outside_temperature_c)
        base_rh = float(scenario.initial_state.outside_humidity_pct)
        result = []
        for minute in range(minutes):
            hour = (minute % 1440) / 60.0
            phase = 2.0 * np.pi * (hour - 15.0) / 24.0
            daylight = 7.0 <= hour < 19.0
            if condition == "mild_day_night":
                temp = base_t + 2.5 * np.sin(phase)
                rh = base_rh - 8.0 * np.sin(phase)
                light = 0.20 if daylight else 0.025
            elif condition == "hot_humid":
                temp = base_t + 3.0 + 4.0 * np.sin(phase)
                rh = base_rh + 8.0 - 10.0 * np.sin(phase)
                light = 0.24 if daylight else 0.04
            else:
                temp = base_t - 2.5 + 4.5 * np.sin(phase)
                rh = base_rh - 10.0 - 7.0 * np.sin(phase)
                light = 0.16 if daylight else 0.015
            # Explicit deterministic weather perturbation; same group noise per paired policy.
            weather_wave = 0.35 * np.sin(2.0 * np.pi * minute / 173.0)
            result.append((temp + weather_wave, float(np.clip(rh, 8.0, 94.0)), light))
        return scenario, result, noise

    pilot.plan = plan24
    return original


def run_portable_parity(models, out):
    weights64 = np.asarray(models["full_1"], dtype=np.float64)
    weights32 = weights64.astype(np.float32)
    scales32 = np.asarray(OUTPUT_SCALE, dtype=np.float32)
    assert scales32.shape == (3,), scales32.shape
    raw = np.array([25.2, 57.5, 720.0, 18.0, 48.0, 0.2], dtype=np.float64)
    previous = np.zeros(6, dtype=np.float64)
    actions = [
        np.array([0.20, 0.0, 0.20, 0.18, 0.0, 0.0]),
        np.array([0.0, 0.16, 0.0, 0.0, 0.20, 0.0]),
        np.array([0.12, 0.0, 0.12, 0.0, 0.14, 0.0]),
        np.array([0.0, 0.12, 0.0, 0.18, 0.0, 0.015]),
        np.array([0.08, 0.08, 0.08, 0.08, 0.08, 0.01]),
    ]
    mask = caps_mask("full")
    feature_rows, expected = [], []
    base64 = np.asarray(encode_state(raw), dtype=np.float64)[:3]
    for action in actions:
        x = np.asarray(features(raw, action, previous, mask), dtype=np.float64)
        feature_rows.append(x.astype(np.float32))
        expected.append(base64 + (x @ weights64) * np.asarray(OUTPUT_SCALE, dtype=np.float64))
    generated = out / "portable_ridge_exact_parity.cpp"

    def arr(values):
        return "{" + ",".join(f"{float(v):.9e}F" for v in values) + "}"

    lines = [
        "#include <array>",
        "#include <iomanip>",
        "#include <iostream>",
        '#include "PortableRidgePredictor.h"',
        "int main(){",
        f"constexpr std::size_t F={FEATURES}; constexpr std::size_t O=3;",
        "std::array<float,F*O> w{" + ",".join(f"{float(v):.9e}F" for v in weights32.ravel()) + "};",
        "std::array<float,O> base{"
        + ",".join(f"{float(v):.9e}F" for v in base64.astype(np.float32))
        + "};",
        "std::array<float,O> scale{" + ",".join(f"{float(v):.9e}F" for v in scales32) + "};",
        "std::array<float,O> y{};",
        "std::cout<<std::setprecision(9);",
    ]
    for i, x in enumerate(feature_rows):
        lines += [
            f"std::array<float,F> x{i}{{" + ",".join(f"{float(v):.9e}F" for v in x) + "};",
            f"if(!growbox::climate::portableRidgePredict(x{i},w,base,scale,y)) return 3;",
            "std::cout<<y[0]<<' '<<y[1]<<' '<<y[2]<<'\\n';",
        ]
    lines += ["}"]
    generated.write_text("\n".join(lines) + "\n")
    binary = out / "portable_ridge_exact_parity"
    compile_cmd = [
        "c++",
        "-std=c++17",
        "-O2",
        "-Wall",
        "-Wextra",
        "-Werror",
        "-pedantic",
        "-ffp-contract=off",
        "-Ilib/environment_control/src/climate",
        str(generated),
        "-o",
        str(binary),
    ]
    started = time.perf_counter()
    subprocess.run(compile_cmd, check=True)
    compile_seconds = time.perf_counter() - started
    execution = subprocess.run([str(binary)], check=True, capture_output=True, text=True)
    actual = np.asarray(
        [[float(v) for v in line.split()] for line in execution.stdout.splitlines()]
    )
    expected = np.asarray(expected, dtype=np.float64)
    error = np.abs(actual - expected)
    assert actual.shape == expected.shape
    assert np.isfinite(actual).all()
    assert float(error.max()) <= 2e-4, float(error.max())
    smoke = out / "portable_ridge_smoke"
    subprocess.run(
        [
            "c++",
            "-std=c++17",
            "-O2",
            "-Wall",
            "-Wextra",
            "-Werror",
            "-pedantic",
            "-ffp-contract=off",
            "-Ilib/environment_control/src/climate",
            "tests/test_c3d_offline/portable_ridge_smoke.cpp",
            "-o",
            str(smoke),
        ],
        check=True,
    )
    subprocess.run([str(smoke)], check=True)
    return {
        "compiler": subprocess.check_output(["c++", "--version"], text=True).splitlines()[0],
        "compile_seconds_host_measured": compile_seconds,
        "parity_vectors": len(actions),
        "features": FEATURES,
        "outputs": 3,
        "max_absolute_error": float(error.max()),
        "tolerance": 2e-4,
        "host_weights_bytes_fp32_per_inventory": int(weights32.nbytes),
        "host_scratch_features_bytes_fp32": int(FEATURES * 4),
        "host_output_bytes_fp32": 12,
        "method": "portable scalar FP32 C++17; compiler contraction disabled for reproducible oracle",
        "esp32_s3_timing": "NOT MEASURED",
    }


def main():
    OUT.mkdir(parents=True, exist_ok=False)
    manifest = json.loads((ROOT / "frozen_manifest.json").read_text())
    assert manifest["final"]["run"] is False
    assert manifest["final"]["seeds"] is None
    dev_groups = [g for g in manifest["groups"] if g["split"] == "dev"]
    assert len(dev_groups) == 18, len(dev_groups)
    model_path = ROOT / "fixed_models.npz"
    design_path = ROOT / "b3_design_freeze.json"
    design = json.loads(design_path.read_text())
    assert sha(model_path) == design["models_sha256"]
    models = dict(np.load(model_path, allow_pickle=False))
    ux_before = ux_fingerprints()
    assert len(ux_before) == 78, len(ux_before)

    original_plan = pilot.plan
    original_choose = pilot.choose
    # Fixed model is unchanged; only the declared DEV objective coefficients vary.
    objective_configs = (
        ("balanced_energy_switch", 0.20, 0.25),
        ("strong_energy_switch", 0.55, 0.50),
        ("strong_switch_energy", 0.20, 0.85),
    )
    rows = []

    def checkpoint():
        with (OUT / "episodes_progress.ndjson").open("a") as f:
            f.write(json.dumps(rows[-1], allow_nan=False) + "\n")

    multi_device = {}
    plant_advance = pilot.Plant.advance

    def instrumented_advance(self, applied, callback):
        count = int(np.count_nonzero(np.asarray(applied) > 1e-6))
        multi_device["minutes"] = multi_device.get("minutes", 0) + 1
        if count >= 2:
            multi_device["simultaneous_minutes"] = multi_device.get("simultaneous_minutes", 0) + 1
        return plant_advance(self, applied, callback)

    pilot.Plant.advance = instrumented_advance

    # Paired Rule baseline and all three frozen-model objective variants over every DEV
    # group and three complete 24h ambient/light regimes.
    total = len(dev_groups) * len(WEATHER) * (1 + len(objective_configs))
    completed = 0
    for condition_name in WEATHER:
        pilot.plan = original_plan
        install_24h_plan(condition_name)
        for group in dev_groups:
            scoped = dict(group)
            scoped["group"] = f"{group['group']}/c3d/{condition_name}"
            # Rule measured first and paired to the exact same group/seed/weather stream.
            multi_device.clear()
            rule = pilot.run(scoped, "rule", models, None, minutes=MINUTES)
            completed += 1
            rows.append(
                {
                    **rule,
                    "condition": condition_name,
                    "config": "rule",
                    "simultaneous_minutes": multi_device.get("simultaneous_minutes", 0),
                }
            )
            checkpoint()
            print("C3D_PROGRESS", completed, "/", total, scoped["group"], "rule", flush=True)
            for name, energy_weight, switching_weight in objective_configs:

                def choose_weight(*args, _e=energy_weight, _s=switching_weight, **kwargs):
                    cfg = replace(search.CONFIG, energy_weight=_e, switching_weight=_s)
                    return original_choose(*args, **kwargs, cfg=cfg)

                pilot.choose = choose_weight
                multi_device.clear()
                ridge = pilot.run(scoped, "ridge", models, None, minutes=MINUTES)
                completed += 1
                rows.append(
                    {
                        **ridge,
                        "condition": condition_name,
                        "config": name,
                        "energy_weight": energy_weight,
                        "switching_weight": switching_weight,
                        "simultaneous_minutes": multi_device.get("simultaneous_minutes", 0),
                    }
                )
                checkpoint()
                print("C3D_PROGRESS", completed, "/", total, scoped["group"], name, flush=True)
    pilot.choose = original_choose
    pilot.Plant.advance = plant_advance
    pilot.plan = original_plan
    assert ux_fingerprints() == ux_before

    rule_rows = {(r["group"], r["condition"]): r for r in rows if r["config"] == "rule"}
    candidates = {}
    for name, energy_weight, switching_weight in objective_configs:
        rr = [r for r in rows if r["config"] == name]
        checks = []
        for r in rr:
            b = rule_rows[(r["group"], r["condition"])]
            edges = []
            for role, actual, baseline in zip(
                ("heater", "cooler", "exhaust_fan", "humidifier", "dehumidifier", "co2_doser"),
                r["edges_per_hour"],
                b["edges_per_hour"],
                strict=True,
            ):
                cap = baseline * 1.10 if baseline > 10 else baseline + 1.0
                if actual > cap + 1e-8:
                    edges.append({"role": role, "actual": actual, "rule": baseline, "cap": cap})
            hard = sum(r.get("hard_limit_substeps", {}).values())
            dwell = int(r.get("dwell_violations", 0))
            unsafe = int(r.get("unsafe_applied_steps", 0))
            energy_ok = r["proxy_wh"] <= b["proxy_wh"] * 1.001
            tracking_ok = (
                r["tracking"] is None
                or b["tracking"] is None
                or r["tracking"] <= b["tracking"] * 1.05 + 1e-8
            )
            checks.append(
                {
                    "group": r["group"],
                    "condition": r["condition"],
                    "energy_proxy_ok_vs_rule": energy_ok,
                    "tracking_not_over_5pct_worse": tracking_ok,
                    "switching_failures": edges,
                    "hard_limit_substeps": hard,
                    "dwell_violations": dwell,
                    "unsafe_applied_steps": unsafe,
                    "host_decision_p99_ms": r["decision_ms"]["p99"],
                    "host_decision_max_ms": r["decision_ms"]["max"],
                }
            )
        passed = all(
            q["energy_proxy_ok_vs_rule"]
            and q["tracking_not_over_5pct_worse"]
            and not q["switching_failures"]
            and q["hard_limit_substeps"] == 0
            and q["dwell_violations"] == 0
            and q["unsafe_applied_steps"] == 0
            for q in checks
        )
        candidates[name] = {
            "energy_weight": energy_weight,
            "switching_weight": switching_weight,
            "episodes": len(rr),
            "all_predeclared_dev_gates_pass": passed,
            "energy_proxy_regression_episodes": sum(
                not q["energy_proxy_ok_vs_rule"] for q in checks
            ),
            "tracking_gate_failures": sum(not q["tracking_not_over_5pct_worse"] for q in checks),
            "switching_gate_failure_episodes": sum(bool(q["switching_failures"]) for q in checks),
            "switching_failure_details": [q for q in checks if q["switching_failures"]],
            "safety_or_dwell_failure_episodes": sum(
                bool(q["hard_limit_substeps"] or q["dwell_violations"] or q["unsafe_applied_steps"])
                for q in checks
            ),
            "mean_tracking": float(
                np.mean([r["tracking"] for r in rr if r["tracking"] is not None])
            ),
            "mean_proxy_wh": float(np.mean([r["proxy_wh"] for r in rr])),
            "mean_rule_proxy_wh": float(
                np.mean([rule_rows[(r["group"], r["condition"])]["proxy_wh"] for r in rr])
            ),
            "worst_host_p99_ms": max(r["decision_ms"]["p99"] for r in rr),
            "worst_host_max_ms": max(r["decision_ms"]["max"] for r in rr),
            "simultaneous_device_minutes": sum(r["simultaneous_minutes"] for r in rr),
        }

    # Freeze the best admissible configuration; if none qualifies, freeze the best
    # DEV diagnostic candidate with explicit HOLD, never label it final-ready.
    eligible = [name for name, c in candidates.items() if c["all_predeclared_dev_gates_pass"]]
    if eligible:
        chosen_name = min(eligible, key=lambda n: candidates[n]["mean_tracking"])
        freeze_status = "FROZEN_FOR_INDEPENDENT_FINAL_VALIDATION"
    else:
        chosen_name = min(
            candidates,
            key=lambda n: (
                candidates[n]["safety_or_dwell_failure_episodes"],
                candidates[n]["energy_proxy_regression_episodes"]
                + candidates[n]["switching_gate_failure_episodes"]
                + candidates[n]["tracking_gate_failures"],
                candidates[n]["mean_tracking"],
            ),
        )
        freeze_status = "FROZEN_DEV_DIAGNOSTIC_ONLY_QUALIFICATION_HOLD"
    selected = candidates[chosen_name]

    # Eight deterministic failure probes through the same bounded search API.
    from .adaptive_contract import Goal
    from .c3c_joint_search import HORIZONS
    from .mpc.devices import DeviceState

    raw = np.array([25.0, 60.0, 700.0, 20.0, 50.0, 0.2])
    goals = {"temperature_c": Goal(24.0, feasible=True), "rh_pct": Goal(60.0, feasible=True)}

    def safe_forecast(*args):
        return {h: np.array([24.0, 60.0, 700.0, 1.0]) for h in HORIZONS}

    fault_probes = []
    for label, mutate in (
        ("temperature_missing", lambda x: x.__setitem__(0, np.nan)),
        ("humidity_missing", lambda x: x.__setitem__(1, np.nan)),
        ("temperature_nonfinite", lambda x: x.__setitem__(0, np.inf)),
    ):
        x = raw.copy()
        mutate(x)
        d = search.choose(x, goals, "full", DeviceState(), np.zeros(6), safe_forecast, lambda a: a)
        fault_probes.append({"case": label, "result": d.status})
    no_goals = search.choose(
        raw, {}, "full", DeviceState(), np.zeros(6), safe_forecast, lambda a: a
    )
    fault_probes.append({"case": "no_feasible_goal", "result": no_goals.status})

    def invalid_pred(*args):
        return {h: np.array([90.0, 60.0, 700.0, 1.0]) for h in HORIZONS}

    d = search.choose(raw, goals, "full", DeviceState(), np.zeros(6), invalid_pred, lambda a: a)
    fault_probes.append({"case": "forecast_out_of_bounds", "result": d.status})
    d = search.choose(
        raw, goals, "full", DeviceState(), np.zeros(6), safe_forecast, lambda a: np.zeros(5)
    )
    fault_probes.append({"case": "invalid_projection_shape", "result": d.status})
    ticks = iter((0.0, search.CONFIG.time_limit_s + 1.0))
    clock = SimpleNamespace(perf_counter=lambda: next(ticks, search.CONFIG.time_limit_s + 1.0))
    with patch.object(search, "time", clock):
        d = search.choose(
            raw, goals, "full", DeviceState(), np.zeros(6), safe_forecast, lambda a: a
        )
    assert d.status == "timeout_fallback" and d.evaluations == 0
    assert tuple(d.request) == (0.0,) * 6
    fault_probes.append({"case": "search_deadline", "result": d.status})
    d = search.choose(raw, goals, "partial", DeviceState(), np.zeros(6), safe_forecast, lambda a: a)
    fault_probes.append(
        {
            "case": "co2_unavailable_partial_inventory",
            "result": d.status,
            "co2_request": d.request[5],
        }
    )
    assert len(fault_probes) == 8

    # A focused full-inventory RH-missing injection confirms fail-closed behavior
    # within an actual 60-minute paired simulator episode. This is not a full restart test.
    pilot.choose = original_choose
    fault_group = next(g for g in dev_groups if g["inventory"] == "full")
    install_24h_plan("mild_day_night")
    scoped_fault = dict(fault_group)
    scoped_fault["group"] = f"{fault_group['group']}/c3d/fault-rh"
    fault_row = pilot.run(scoped_fault, "ridge", models, None, minutes=60, fault=True)
    pilot.choose = original_choose
    pilot.plan = original_plan
    assert int(fault_row.get("fault_nonzero", 0)) == 0
    assert int(fault_row.get("unsafe_applied_steps", 0)) == 0

    portable = run_portable_parity(models, OUT)
    assert ux_fingerprints() == ux_before
    source_files = [
        Path("lib/environment_control/src/climate/PortableRidgePredictor.h"),
        Path("tests/test_c3d_offline/portable_ridge_smoke.cpp"),
        Path("tests/test_c3d_offline_qualification.py"),
        Path(__file__),
        Path(pilot.__file__),
        Path(search.__file__),
    ]
    report = {
        "status": freeze_status,
        "main_sha": subprocess.check_output(["git", "rev-parse", "HEAD"], text=True).strip(),
        "final_used": False,
        "final_seeds_read": False,
        "ux_files_byte_identical": len(ux_before),
        "dev_groups": len(dev_groups),
        "weather_regimes": list(WEATHER),
        "minutes_per_episode": MINUTES,
        "episode_count": len(rows),
        "selected_config": chosen_name,
        "candidate_results": candidates,
        "fault_probes": fault_probes,
        "rh_missing_60m_episode": {
            "fault_minutes": fault_row.get("fault_minutes"),
            "fault_nonzero": fault_row.get("fault_nonzero"),
            "unsafe_applied_steps": fault_row.get("unsafe_applied_steps"),
            "hard_limit_substeps": fault_row.get("hard_limit_substeps"),
        },
        "portable_numeric_parity": portable,
        "resource_estimates_not_device_measurements": {
            "ridge_weights_bytes_fp32_one_inventory": int(FEATURES * 3 * 3 * 4),
            "ridge_weights_bytes_fp32_all_three_inventories": int(FEATURES * 3 * 3 * 4 * 3),
            "feature_scratch_bytes_fp32": int(FEATURES * 4),
            "output_scratch_bytes_fp32": 12,
            "macs_per_forecast": int(FEATURES * 3),
            "macs_upper_per_search_at_68_candidates": int(FEATURES * 3 * len(search.HORIZONS) * 68),
            "host_timing": "Measured in local agent host task; compiler and CPU specified in receipt.",
            "esp32_s3_timing": "NOT MEASURED; no physical device used.",
            "esp32_ram_flash_cpu": "Static FP32 array size and scalar MAC count are estimates only; stack, flash placement, compiler, PSRAM, scheduler and native contention require separate device measurement.",
        },
        "source_sha256": {str(p): sha(p) for p in source_files},
        "model_sha256": sha(model_path),
        "frozen_manifest_sha256": sha(ROOT / "frozen_manifest.json"),
        "b3_design_sha256": sha(design_path),
        "limits": [
            "All simulations are synthetic DEV only; no real installation calibration.",
            "Proxy Wh is not measured energy; unknown real equipment wattage remains unknown.",
            "The 24h weather and day/night cycles are deterministic synthetic scenarios.",
            "Fault coverage uses focused controller fault probes and one RH-missing 60m integrated simulation; not full restart/persistence fault qualification.",
            "Portable numeric test compiles on host C++17 and is not an ESP32-S3 build or timing measurement.",
            "No independent final split, final seeds or final evaluation accessed.",
        ],
    }
    freeze = {
        "status": freeze_status,
        "candidate": chosen_name,
        "predictor": "fixed Ridge; exact trained weights unchanged",
        "objective": {k: selected[k] for k in ("energy_weight", "switching_weight")},
        "model_sha256": report["model_sha256"],
        "source_sha256": report["source_sha256"],
        "dev_manifest_sha256": report["frozen_manifest_sha256"],
        "dev_group_count": len(dev_groups),
        "weather_regimes": list(WEATHER),
        "final_used": False,
        "permission_for_final": False,
        "note": "Hash freeze of the best C3d DEV configuration. If status is HOLD, this is diagnostic provenance only, not a pass or deployment candidate.",
    }
    (OUT / "candidate_freeze.json").write_text(json.dumps(freeze, indent=2, allow_nan=False))
    (OUT / "report.json").write_text(json.dumps(report, indent=2, allow_nan=False))
    (OUT / "episodes.json").write_text(json.dumps(rows, indent=2, allow_nan=False))
    print(
        "C3D_FINAL_REPORT",
        json.dumps(
            {
                "status": freeze_status,
                "selected_config": chosen_name,
                "candidate_results": candidates,
                "fault_probes": fault_probes,
                "portable_numeric_parity": portable,
                "final_used": False,
                "ux_files_byte_identical": len(ux_before),
            },
            allow_nan=False,
        ),
        flush=True,
    )


if __name__ == "__main__":
    main()

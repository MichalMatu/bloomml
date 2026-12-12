"""Frozen, offline C3b forecast pilot on the two existing physics engines."""

from __future__ import annotations

import hashlib
import json
from dataclasses import replace
from pathlib import Path

import numpy as np

from .adaptive_evidence import full_scenario, rich_parameters
from .climate_simulator import CLIMATE_OUTPUT_NAMES, ClimateAction, ClimateSimulator
from .physics.growbox_dynamics import GrowboxForcing, GrowboxState, GrowboxThermodynamics
from .physics.psychrometrics import sat_absolute_humidity_g_m3, sat_vapour_pressure_pa

HORIZONS = (1, 5, 15, 60)
OUTPUT_SCALE = np.array([1.0, 2.0, 100.0])
TOLERANCE = np.array([1.0, 5.0, 100.0, 0.15])
INVENTORIES = ("t_only", "partial", "full")
FEATURES = 34


def caps_mask(inventory):
    return np.array(
        {"t_only": [0, 0, 1, 0, 0, 0], "partial": [1, 0, 1, 1, 0, 0], "full": [1, 1, 1, 1, 1, 1]}[
            inventory
        ],
        dtype=bool,
    )


def encode_state(raw):
    t, rh, c = raw[:3]
    return np.array([t, rh * sat_absolute_humidity_g_m3(t) / 100 if np.isfinite(rh) else np.nan, c])


def decode_state(y):
    t = float(np.clip(y[0], -30, 70))
    rh = float(np.clip(y[1] * 100 / sat_absolute_humidity_g_m3(t), 0, 100))
    c = float(np.clip(y[2], 0, 10000))
    return np.array([t, rh, c, sat_vapour_pressure_pa(t) * (1 - rh / 100) / 1000])


def features(raw, action, previous, mask):
    t, rh, c, ot, orh, light = raw
    y = encode_state(raw)
    outside_ah = (
        orh * sat_absolute_humidity_g_m3(ot) / 100
        if np.isfinite(ot) and np.isfinite(orh)
        else np.nan
    )
    values = np.array(
        [
            (t - 24) / 10,
            (y[1] - 12) / 10,
            (c - 700) / 500,
            (ot - t) / 10,
            (outside_ah - y[1]) / 10,
            light,
        ]
    )
    present = np.isfinite(values)
    values = np.where(present, values, 0.0)
    a = np.asarray(action) * mask
    prev = np.asarray(previous) * mask
    x = np.r_[
        1.0,
        values,
        present.astype(float),
        a,
        prev,
        mask.astype(float),
        a[2] * values[3],
        a[2] * values[4],
        a[2] * values[2],
    ]
    assert x.size == FEATURES
    return x


def scenario_for(group):
    rng = np.random.default_rng(group["seed"])
    sc = full_scenario()
    env = sc.environment
    env = replace(
        env,
        growbox_volume_m3=env.growbox_volume_m3 * rng.uniform(0.75, 1.35),
        thermal_mass_j_per_k=env.thermal_mass_j_per_k * rng.uniform(0.55, 1.65),
        heat_loss_w_per_k=env.heat_loss_w_per_k * rng.uniform(0.65, 1.6),
        air_leak_rate_ach=env.air_leak_rate_ach * rng.uniform(0.6, 1.5),
        lights_max_heat_w=env.lights_max_heat_w * rng.uniform(0.7, 1.3),
    )
    mask = caps_mask(group["inventory"])
    caps = sc.actuators
    names = (
        "max_power_w",
        "max_cooling_w",
        "max_airflow_m3_h",
        "max_output_g_h",
        "max_removal_g_h",
        "max_injection_ppm_s",
    )
    caps = replace(
        caps,
        **{
            role: replace(
                getattr(caps, role),
                available=bool(m),
                **{field: getattr(getattr(caps, role), field) * rng.uniform(0.6, 1.5)},
            )
            for role, field, m in zip(CLIMATE_OUTPUT_NAMES, names, mask, strict=True)
        },
    )
    initial = replace(
        sc.initial_state,
        air_temperature_c=float(rng.uniform(21, 27)),
        relative_humidity_pct=float(rng.uniform(45, 70)),
        co2_ppm=float(rng.uniform(550, 850)),
        outside_temperature_c=float(rng.uniform(17, 25)),
        outside_humidity_pct=float(rng.uniform(40, 70)),
    )
    lag = replace(
        sc.response_lag, **{k: v * rng.uniform(0.65, 1.5) for k, v in vars(sc.response_lag).items()}
    )
    return replace(
        sc,
        scenario_id=group["group"],
        seed=group["seed"],
        initial_state=initial,
        environment=env,
        actuators=caps,
        response_lag=lag,
    ), rng


def generate(group, config):
    sc, rng = scenario_for(group)
    mask = caps_mask(group["inventory"])
    sim = ClimateSimulator(sc)
    rich = group["plant"] == "rich"
    if rich:
        p = rich_parameters(sc)
        twin = GrowboxThermodynamics(
            p,
            GrowboxState.initial(
                air_temperature_c=sc.initial_state.air_temperature_c,
                rh_pct=sc.initial_state.relative_humidity_pct,
                co2_ppm=sc.initial_state.co2_ppm,
                volume_m3=p.geometry.air_volume_m3,
            ),
        )
    duration = config["duration_minutes"]
    hold = config["action_hold_minutes"]
    dt = config["physical_substep_s"]
    command = np.zeros(6)
    previous = np.zeros(6)
    observations = []
    actions = []
    previous_actions = []
    light = 0.0
    outside_t = sc.initial_state.outside_temperature_c
    outside_rh = sc.initial_state.outside_humidity_pct
    lag_values = np.array([getattr(sc.response_lag, k + "_s") for k in CLIMATE_OUTPUT_NAMES])
    effective = np.zeros(6)
    for minute in range(duration + 1):
        # Exogenous boundary and scheduled input fixed in each block. No physical
        # operation; this is a bounded open-loop identification trajectory.
        if minute < duration and minute % hold == 0:
            previous = command.copy()
            command = np.zeros(6)
            roles = np.flatnonzero(mask)
            role = int(rng.choice(np.r_[-1, roles]))
            if role >= 0:
                command[role] = float(
                    rng.uniform(0.05, 0.24) if role != 5 else rng.uniform(0.005, 0.025)
                )
            light = float(rng.uniform(0, 0.35))
            if minute:
                outside_t = float(np.clip(outside_t + rng.uniform(-2, 2), 15, 29))
                outside_rh = float(np.clip(outside_rh + rng.uniform(-5, 5), 25, 80))
        if minute == config["drift_minute"]:
            # Modelled changing equipment, not sensor corruption; retain state.
            factor = 0.65
            if rich:
                old = twin.parameters.equipment
                twin.parameters = replace(
                    twin.parameters,
                    equipment=replace(
                        old,
                        heater_power_w=old.heater_power_w * factor,
                        exhaust_max_m3_h=old.exhaust_max_m3_h * factor,
                        humidifier_output_g_h=old.humidifier_output_g_h * factor,
                    ),
                )
            else:
                old = sim.scenario.actuators
                sim.scenario = replace(
                    sim.scenario,
                    actuators=replace(
                        old,
                        heater=replace(old.heater, max_power_w=old.heater.max_power_w * factor),
                        exhaust_fan=replace(
                            old.exhaust_fan,
                            max_airflow_m3_h=old.exhaust_fan.max_airflow_m3_h * factor,
                        ),
                        humidifier=replace(
                            old.humidifier, max_output_g_h=old.humidifier.max_output_g_h * factor
                        ),
                    ),
                )
        if rich:
            forcing = GrowboxForcing(
                outside_temperature_c=outside_t,
                outside_relative_humidity_pct=outside_rh,
                lamp_dimmer=light,
                **dict(zip(CLIMATE_OUTPUT_NAMES, effective, strict=True)),
            )
            obs = twin.observe(forcing)
            values = np.array(
                [
                    twin.state.air_temperature_c,
                    obs.rh_pct,
                    twin.state.co2_ppm,
                    outside_t,
                    outside_rh,
                    light,
                ]
            )
        else:
            sim.state.outside_temperature_c = outside_t
            sim.state.outside_humidity_pct = outside_rh
            s = sim.state
            values = np.array(
                [
                    s.air_temperature_c,
                    s.relative_humidity_pct,
                    s.co2_ppm,
                    outside_t,
                    outside_rh,
                    light,
                ]
            )
        values[:3] += rng.normal(0, [0.08, 0.25, 4.0])
        values[1] = np.clip(values[1], 0, 100)
        values[2] = np.clip(values[2], 0, 10000)
        if group["inventory"] == "t_only":
            values[[1, 2, 3, 4]] = np.nan
        elif group["inventory"] == "partial":
            values[2] = np.nan
        observations.append(values)
        actions.append(command.copy())
        previous_actions.append(previous.copy())
        if minute == duration:
            break
        for _ in range(60 // dt):
            if rich:
                alpha = 1 - np.exp(-dt / np.maximum(lag_values, 1e-6))
                effective += alpha * (command - effective)
                forcing = GrowboxForcing(
                    outside_temperature_c=outside_t,
                    outside_relative_humidity_pct=outside_rh,
                    lamp_dimmer=light,
                    **dict(zip(CLIMATE_OUTPUT_NAMES, effective, strict=True)),
                )
                twin.step(forcing, dt)
            else:
                sim.step(ClimateAction(*command), dt, light_level=light)
    return np.array(observations), np.array(actions), np.array(previous_actions)


def examples(data, group, hold, horizon, stride):
    raw, actions, prev = data
    mask = caps_mask(group["inventory"])
    for t in range(0, len(raw) - horizon, stride):
        # Future command schedule is known only within the current block.
        if t % hold + horizon > hold:
            continue
        x = features(raw[t], actions[t], prev[t], mask)
        y0 = encode_state(raw[t])
        y1 = encode_state(raw[t + horizon])
        yield t, x, (y1 - y0) / OUTPUT_SCALE, y0


def fit_fixed(groups, datasets, config):
    models = {}
    for inv in INVENTORIES:
        for h in HORIZONS:
            rows = [
                (x, y)
                for g in groups
                if g["inventory"] == inv and g["split"] == "train"
                for _, x, y, _ in examples(
                    datasets[g["group"]], g, config["action_hold_minutes"], h, 5
                )
            ]
            X = np.array([x for x, _ in rows])
            Y = np.array([y for _, y in rows])
            W = np.zeros((FEATURES, 3))
            for j in range(3):
                valid = np.isfinite(Y[:, j])
                if valid.any():
                    xx = X[valid]
                    W[:, j] = np.clip(
                        np.linalg.solve(
                            xx.T @ xx + config["ridge"] * np.eye(FEATURES), xx.T @ Y[valid, j]
                        ),
                        -config["coefficient_bound"],
                        config["coefficient_bound"],
                    )
            models[inv, h] = W
    return models


def nominal_predictions(raw, action, previous, inventory, horizons):
    if not np.isfinite(raw[:5]).all():
        # Missing ambient/humidity cannot be silently filled with physics truth.
        # Partial CO2 is unneeded for T/RH but nominal physics still requires it.
        return {}
    sc = full_scenario()
    caps = replace(
        sc.actuators,
        **{
            r: replace(getattr(sc.actuators, r), available=bool(m))
            for r, m in zip(CLIMATE_OUTPUT_NAMES, caps_mask(inventory), strict=True)
        },
    )
    state = replace(
        sc.initial_state,
        air_temperature_c=float(raw[0]),
        relative_humidity_pct=float(raw[1]),
        co2_ppm=float(raw[2]),
        outside_temperature_c=float(raw[3]),
        outside_humidity_pct=float(raw[4]),
        light_level=float(raw[5]),
    )
    sim = ClimateSimulator(replace(sc, initial_state=state, actuators=caps))
    # Previous known command is a nominal starting estimate, not hidden twin state.
    sim.effective_action = ClimateAction(*previous)
    values = {}
    for minute in range(1, max(horizons) + 1):
        for _ in range(6):
            s = sim.step(ClimateAction(*action), 10, light_level=float(raw[5]))
        if minute in horizons:
            values[minute] = decode_state(
                encode_state([s.air_temperature_c, s.relative_humidity_pct, s.co2_ppm])
            )
    return values


def metrics(errors):
    result = []
    for col in np.array(errors).T:
        valid = col[np.isfinite(col)]
        result.append(
            {
                "n": int(len(valid)),
                "mae": float(np.mean(abs(valid))) if len(valid) else None,
                "rmse": float(np.sqrt(np.mean(valid**2))) if len(valid) else None,
                "bias": float(np.mean(valid)) if len(valid) else None,
                "p95": float(np.quantile(abs(valid), 0.95)) if len(valid) else None,
            }
        )
    return result


def run(root):
    root = Path(root)
    manifest = json.loads((root / "frozen_manifest.json").read_text())
    cfg = manifest["pilot"]
    groups = manifest["groups"]
    assert {g["split"] for g in groups} == {"train", "dev"} and manifest["final"]["run"] is False
    datasets = {}
    for index, g in enumerate(groups):
        datasets[g["group"]] = generate(g, cfg)
        if index % 10 == 0:
            print("GENERATED", index + 1, len(groups), flush=True)
    np.savez_compressed(
        root / "pilot_data.npz",
        **{
            str(i): np.stack([raw, np.pad(a, ((0, 0), (0, 0))), p])
            for i, (raw, a, p) in enumerate(datasets.values())
        },
    )
    models = fit_fixed(groups, datasets, cfg)
    np.savez_compressed(
        root / "fixed_models.npz", **{f"{inv}_{h}": w for (inv, h), w in models.items()}
    )
    records = []
    for g in groups:
        if g["split"] != "dev":
            continue
        raw, actions, prev = datasets[g["group"]]
        for t in range(0, len(raw) - 1, 15):
            hs = [
                h
                for h in HORIZONS
                if t + h < len(raw)
                and t % cfg["action_hold_minutes"] + h <= cfg["action_hold_minutes"]
            ]
            if not hs:
                continue
            nominal = nominal_predictions(raw[t], actions[t], prev[t], g["inventory"], hs)
            y0 = encode_state(raw[t])
            x = features(raw[t], actions[t], prev[t], caps_mask(g["inventory"]))
            for h in hs:
                truth = decode_state(encode_state(raw[t + h]))
                for model, pred in (
                    ("persistence", decode_state(y0)),
                    (
                        "fixed_ridge",
                        decode_state(y0 + (x @ models[g["inventory"], h]) * OUTPUT_SCALE),
                    ),
                    ("nominal_physics", nominal.get(h)),
                ):
                    if pred is None:
                        continue
                    e = pred - truth
                    records.append(
                        {
                            "group": g["group"],
                            "plant": g["plant"],
                            "inventory": g["inventory"],
                            "minute": t,
                            "horizon": h,
                            "model": model,
                            "error": [float(v) if np.isfinite(v) else None for v in e],
                        }
                    )
    with (root / "dev_predictions.json").open("w") as f:
        json.dump(records, f, allow_nan=False)
    summary = {}
    for h in HORIZONS:
        for inv in INVENTORIES:
            for model in ("persistence", "fixed_ridge", "nominal_physics"):
                rows = [
                    r["error"]
                    for r in records
                    if r["horizon"] == h and r["model"] == model and r["inventory"] == inv
                ]
                if rows:
                    summary[f"{inv}/{h}/{model}"] = metrics(np.array(rows, dtype=float))
    (root / "b2_metrics.json").write_text(json.dumps(summary, indent=2, allow_nan=False))
    print("B2_METRICS", json.dumps(summary, allow_nan=False), flush=True)
    print(
        "B2_DATA_SHA",
        hashlib.sha256((root / "pilot_data.npz").read_bytes()).hexdigest(),
        flush=True,
    )

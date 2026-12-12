"""Frozen synthetic train/DEV only. No final seed, hardware, cloud or control authority."""

from __future__ import annotations

import hashlib
import json
from dataclasses import replace
from pathlib import Path

import numpy as np

from .adaptive_contract import Observation, Reading, Transition
from .adaptive_evidence import full_scenario, rich_parameters
from .adaptive_predictor import HORIZONS, Learner, N, features, physical, predict, state
from .climate_simulator import CLIMATE_OUTPUT_NAMES, ClimateAction, ClimateSimulator
from .physics.growbox_dynamics import GrowboxForcing, GrowboxState, GrowboxThermodynamics

ROOT = Path("build/c3b-offline-20261211")
MANIFEST_HASH = "8866e1b9f49d5f102c4fef3da33027df120beb26b3a64ec973f8887a90524465"
TOL = np.array([1.0, 5.0, 100.0, 0.15])


def generate(group, quick=False):
    rng = np.random.default_rng(group["seed"])
    sc = full_scenario()
    env = replace(
        sc.environment,
        thermal_mass_j_per_k=float(rng.uniform(18000, 65000)),
        growbox_volume_m3=float(rng.uniform(0.55, 1.4)),
        heat_loss_w_per_k=float(rng.uniform(4, 12)),
    )
    initial = replace(
        sc.initial_state,
        air_temperature_c=float(rng.uniform(20, 27)),
        relative_humidity_pct=float(rng.uniform(45, 70)),
        outside_temperature_c=float(rng.uniform(17, 23)),
        outside_humidity_pct=float(rng.uniform(40, 65)),
    )
    avail = {
        "t_only": (0, 0, 0, 0, 0, 0),
        "partial": (1, 0, 1, 1, 0, 0),
        "full": (1, 1, 1, 1, 1, 1),
    }[group["inventory"]]
    caps = replace(
        sc.actuators,
        **{
            r: replace(getattr(sc.actuators, r), available=bool(a))
            for r, a in zip(CLIMATE_OUTPUT_NAMES, avail)
        },
    )
    sc = replace(sc, environment=env, initial_state=initial, actuators=caps, seed=group["seed"])
    sim = ClimateSimulator(sc)
    p = rich_parameters(sc)
    rich = (
        GrowboxThermodynamics(
            p,
            GrowboxState.initial(
                air_temperature_c=initial.air_temperature_c,
                rh_pct=initial.relative_humidity_pct,
                co2_ppm=initial.co2_ppm,
                volume_m3=env.growbox_volume_m3,
            ),
        )
        if group["plant"] == "rich"
        else None
    )
    # Matched planned role totals; quick order concentrates diversity early.
    plans = np.array(
        [
            [0.12, 0, 0, 0, 0, 0],
            [0, 0, 0.15, 0, 0, 0],
            [0, 0, 0, 0.035, 0, 0],
            [0, 0.12, 0, 0, 0, 0],
            [0, 0, 0.10, 0, 0.10, 0],
            [0, 0, 0, 0, 0, 0.008],
        ]
    )
    plans *= np.array(avail)
    if quick:
        plans = plans[[0, 2, 1, 4, 3, 5]].copy()
        plans[:, 5] = 0
    else:
        plans = plans.copy()
    # Fixed schedule known at forecast origin; no realized future input supplied.
    endpoints = tuple(r if a else None for r, a in zip(CLIMATE_OUTPUT_NAMES, avail))

    def obs(i, s):
        vals = [
            s.air_temperature_c,
            s.relative_humidity_pct,
            s.co2_ppm,
            initial.outside_temperature_c,
            initial.outside_humidity_pct,
        ]
        if group["inventory"] == "t_only":
            vals[1:] = [None] * 4
        elif group["inventory"] == "partial":
            vals[2] = None
        return Observation(
            group["group"],
            group["inventory"],
            "synthetic-run",
            i * 60000,
            "synthetic_uncalibrated",
            tuple(Reading(v, str(j), i * 60000, str(i)) for j, v in enumerate(vals)),
            endpoints,
            0.0,
        )

    def rich_obs(forcing):
        return replace(
            initial,
            air_temperature_c=rich.state.air_temperature_c,
            relative_humidity_pct=rich.observe(forcing).rh_pct,
            co2_ppm=rich.state.co2_ppm,
        )

    before = obs(0, initial)
    observations = [before]
    actions = []
    prevs = []
    actual = []
    previous = np.zeros(6)
    for i in range(360):
        if i == 180:
            # Unknown plant drift: actuator capacity reduction, not a feature.
            new = replace(
                sim.scenario.actuators,
                heater=replace(
                    sim.scenario.actuators.heater,
                    max_power_w=sim.scenario.actuators.heater.max_power_w * 0.55,
                ),
                exhaust_fan=replace(
                    sim.scenario.actuators.exhaust_fan,
                    max_airflow_m3_h=sim.scenario.actuators.exhaust_fan.max_airflow_m3_h * 0.55,
                ),
            )
            sim.scenario = replace(sim.scenario, actuators=new)
            if rich is not None:
                rich.parameters = replace(
                    rich.parameters,
                    equipment=replace(
                        rich.parameters.equipment,
                        heater_power_w=rich.parameters.equipment.heater_power_w * 0.55,
                        exhaust_max_m3_h=rich.parameters.equipment.exhaust_max_m3_h * 0.55,
                    ),
                )
        a = plans[i // 60].copy()
        # Research forcing only; conservative cutoff, not a safety qualification.
        t, r, c, *_ = before.values()
        if (
            t < 15
            or t > 32
            or (r is not None and (r < 25 or r > 85))
            or (c is not None and c > 1200)
        ):
            a[:] = 0
        req = ClimateAction(*a)
        effects = []
        for _ in range(6):
            s = sim.step(req, 10, light_level=0)
            effects.append(sim.effective_action.as_tuple())
            if rich is not None:
                forcing = GrowboxForcing(
                    outside_temperature_c=initial.outside_temperature_c,
                    outside_relative_humidity_pct=initial.outside_humidity_pct,
                    outside_co2_ppm=env.outside_co2_ppm,
                    **sim.effective_action.as_dict(),
                )
                rich.step(forcing, 10)
        if rich is not None:
            s = rich_obs(forcing)
        after = obs(i + 1, s)
        observations.append(after)
        actions.append(a)
        prevs.append(previous)
        actual.append(np.mean(effects, axis=0))
        previous = a
        before = after
    return observations, np.array(actions), np.array(prevs), np.array(actual)


def fit(episodes):
    # Separate direct predictors for each horizon and observable channel.
    result = {}
    for inv in ("t_only", "partial", "full"):
        for h in HORIZONS:
            xs = []
            ys = []
            for g, (o, a, p, e) in episodes:
                if g["inventory"] != inv:
                    continue
                for i in range(0, 360 - h + 1, h):
                    if i // 60 != (i + h - 1) // 60 or not np.all(a[i : i + h] == a[i]):
                        continue
                    z = state(o[i].values())
                    target = state(o[i + h].values()) - z
                    xs.append(features(o[i].values(), a[i], p[i], 0))
                    ys.append(target)
            x = np.array(xs)
            y = np.array(ys)
            theta = np.zeros((N, 3))
            for j in range(3):
                ok = np.isfinite(y[:, j])
                xx = x[ok]
                yy = y[ok, j]
                if len(xx):
                    theta[:, j] = np.clip(np.linalg.solve(xx.T @ xx + np.eye(N), xx.T @ yy), -4, 4)
            result[(inv, h)] = theta
    return result


def errors(p, truth):
    return np.where(np.isfinite(truth), np.abs(p - truth), np.nan)


def mean(a):
    a = np.asarray(a, float)
    valid = np.isfinite(a)
    return np.divide(
        np.nansum(a, axis=0),
        valid.sum(axis=0),
        out=np.full(a.shape[1:], np.nan),
        where=valid.sum(axis=0) > 0,
    )


def nominal(o, a, h):
    v = o.values()
    t, r, c, ot, orr = v
    s = full_scenario()
    init = replace(
        s.initial_state,
        air_temperature_c=t,
        relative_humidity_pct=r if r is not None else 60.0,
        co2_ppm=c if c is not None else 700.0,
        outside_temperature_c=ot if ot is not None else 20.0,
        outside_humidity_pct=orr if orr is not None else 50.0,
    )
    sim = ClimateSimulator(replace(s, initial_state=init))
    for _ in range(h * 6):
        obs = sim.step(ClimateAction(*a), 10, light_level=0)
    return physical(
        state((obs.air_temperature_c, obs.relative_humidity_pct, obs.co2_ppm, None, None))
    )


def evaluate(group, episode, models, quick=False):
    o, a, p, e = episode
    learners = {h: Learner(models[(group["inventory"], h)], o[0].identity()) for h in HORIZONS}
    records = []
    pending = []
    curves = []
    for i in range(361):
        # Receive only labels that have arrived; candidate is never used as LKG.
        keep = []
        for due, start, h, x, z, preds in pending:
            if due != i:
                keep.append((due, start, h, x, z, preds))
                continue
            truth = physical(state(o[i].values()))
            stable = np.all(a[start:i] == a[start])
            if not stable:
                continue
            es = {k: errors(v, truth) for k, v in preds.items()}
            records.append((h, start, es))
            y = state(o[i].values()) - z
            learner_instance = learners[h]
            if h == 1:
                tr = Transition(o[start], o[i], tuple(a[start]), tuple(e[start]), "simulation")
                learner_instance.ingest(tr, x, y, i - 1, (i - 1) // 60)
            else:
                # Horizon labels not independent one-minute transitions: update
                # only non-overlapping intervals, never claim confidence from them.
                learner_instance.update(
                    x, y, np.isfinite(y), i - 1, (i - 1) // 60, o[start].identity()
                )
        pending = keep
        if i and i % 60 == 0:
            ee = [v[2]["rls"] / TOL for v in records if v[0] == 15 and i - 60 <= v[1] < i]
            curves.append(float(np.nanmean(ee)) if ee else None)
        if i == 360:
            break
        for h in HORIZONS:
            if i % h or i + h > 360 or i // 60 != (i + h - 1) // 60:
                continue
            z = state(o[i].values())
            x = features(o[i].values(), a[i], p[i], 0)
            learner_instance = learners[h]
            preds = {
                "persistence": physical(z),
                "fixed": predict(learner_instance.prior, x, z),
                "rls": predict(learner_instance.theta, x, z),
            }
            # Nominal physics baseline on fully observed stratum only; missing
            # ambient/CO2 is not replaced by assumed physical evidence.
            if group["inventory"] == "full":
                preds["physics"] = nominal(o[i], a[i], h)
            pending.append((i + h, i, h, x, z, preds))
    out = {}
    for h in HORIZONS:
        rows = [r[2] for r in records if r[0] == h]
        out[str(h)] = {
            k: mean([r[k] for r in rows if k in r]).tolist()
            for k in ("persistence", "fixed", "rls", "physics")
            if any(k in r for r in rows)
        }
    return {
        "group": group["group"],
        "inventory": group["inventory"],
        "plant": group["plant"],
        "metrics": out,
        "curve": curves,
        "confidence_1m": learners[1].score.tolist(),
        "eligible_1m_fit": learners[1].count.tolist(),
        "drift_events_1m": learners[1].drift_events,
        "promotions": learners[1].promotions,
        "duty_minutes": a.sum(axis=0).tolist(),
        "edges": int(np.sum(np.abs(np.diff(a, axis=0)) > 1e-8)),
        "final_used": False,
    }


def clean(x):
    if isinstance(x, dict):
        return {k: clean(v) for k, v in x.items()}
    if isinstance(x, tuple | list):
        return [clean(v) for v in x]
    if isinstance(x, float | np.floating) and not np.isfinite(x):
        return None
    return x


def main():
    raw = (ROOT / "frozen_manifest.json").read_bytes()
    assert hashlib.sha256(raw).hexdigest() == MANIFEST_HASH
    m = json.loads(raw)
    assert m["final"]["seeds"] is None and not m["final"]["run"]
    train = [g for g in m["groups"] if g["split"] == "train"]
    dev = [g for g in m["groups"] if g["split"] == "dev"]
    assert (
        len(train) == 84
        and len(dev) == 18
        and not ({g["seed"] for g in train} & {g["seed"] for g in dev})
    )
    print("PILOT frozen train/dev", len(train), len(dev), flush=True)
    data = [(g, generate(g)) for g in train]
    models = fit(data)
    del data
    print("FIXED FIT COMPLETE", flush=True)
    results = []
    quick = []
    for g in dev:
        results.append(evaluate(g, generate(g), models))
        quick.append(evaluate(g, generate(g, True), models, True))
        print("DEV", g["group"], flush=True)
    aggregate = {}
    for h in HORIZONS:
        aggregate[str(h)] = {}
        for model in ("persistence", "fixed", "rls", "physics"):
            rows = [g["metrics"][str(h)][model] for g in results if model in g["metrics"][str(h)]]
            if rows:
                aggregate[str(h)][model] = mean(rows).tolist()

    def norm(row, model):
        return float(np.nanmean(np.array(row["metrics"]["15"][model]) / TOL))

    paired = np.array([[norm(g, "persistence"), norm(g, "fixed"), norm(g, "rls")] for g in results])
    delta = paired[:, 2] - np.minimum(paired[:, 0], paired[:, 1])
    rng = np.random.default_rng(m["metrics"]["bootstrap_seed"])
    ci = np.quantile(
        delta[rng.integers(0, len(delta), (1000, len(delta)))].mean(axis=1), [0.025, 0.975]
    )
    report = {
        "origin": "synthetic_uncalibrated",
        "final_used": False,
        "train": len(train),
        "dev": len(dev),
        "aggregate": aggregate,
        "paired_normalized_mae15": paired.mean(0).tolist(),
        "rls_minus_strongest_paired_baseline_ci": ci.tolist(),
        "curves": {
            "passive": mean([g["curve"] for g in results]).tolist(),
            "quick": mean([g["curve"] for g in quick]).tolist(),
        },
        "results": results,
        "quick": quick,
        "qualification": "HOLD: no measured calibration, no independent interval qualification, no matched energy/safety proof; quick comparison exploratory",
    }
    (ROOT / "pilot.json").write_text(json.dumps(clean(report), indent=2, allow_nan=False))
    print(
        "PILOT_SUMMARY",
        json.dumps(clean({k: v for k, v in report.items() if k not in ("results", "quick")})),
        flush=True,
    )
    print(
        "LEARNING",
        json.dumps(
            {
                "max_confidence": max(max(g["confidence_1m"]) for g in results),
                "drift_events": sum(len(g["drift_events_1m"]) for g in results),
                "promotions": sum(g["promotions"] for g in results),
                "quick_edges": sum(g["edges"] for g in quick),
                "passive_edges": sum(g["edges"] for g in results),
            }
        ),
        flush=True,
    )


if __name__ == "__main__":
    main()

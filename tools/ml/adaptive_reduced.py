"""One C3b.1 offline iteration: physically structured observable feature basis."""

from __future__ import annotations

import hashlib
import json
from dataclasses import replace
from pathlib import Path

import numpy as np

from .adaptive_evidence import full_scenario
from .adaptive_predictive import (
    HORIZONS,
    OUTPUT_SCALE,
    caps_mask,
    decode_state,
    encode_state,
    metrics,
)
from .climate_simulator import ClimateAction, ClimateSimulator
from .physics.psychrometrics import sat_absolute_humidity_g_m3

LAGS = np.array([35.0, 45.0, 8.0, 20.0, 20.0, 0.0])
NAMES = {
    0: ("bias", "ambient_T", "light", "heater", "cooler", "fan_T"),
    1: ("bias", "ambient_AH", "humidifier", "dehumidifier", "fan_AH"),
    2: ("bias", "light", "fan_CO2", "doser"),
}


def basis(inv, j):
    if inv == "t_only" and j != 0 or inv == "partial" and j == 2:
        return ()
    mask = caps_mask(inv)
    roles = {
        "heater": 0,
        "cooler": 1,
        "fan_T": 2,
        "fan_AH": 2,
        "fan_CO2": 2,
        "humidifier": 3,
        "dehumidifier": 4,
        "doser": 5,
    }
    return tuple(
        n
        for n in NAMES[j]
        if not (inv == "t_only" and n == "ambient_T") and (n not in roles or mask[roles[n]])
    )


def lag_history(actions):
    a = np.asarray(actions, float)
    e = np.zeros_like(a)
    alpha = 1 - np.exp(-60 / np.maximum(LAGS, 1e-6))
    for t in range(1, len(a)):
        e[t] = e[t - 1] + alpha * (a[t - 1] - e[t - 1])
    return e


def held_mean(a, e, h):
    dt = 10.0
    alpha = 1 - np.exp(-dt / np.maximum(LAGS, 1e-6))
    cur = e.copy()
    total = np.zeros(6)
    for _ in range(h * 6):
        cur += alpha * (a - cur)
        total += cur
    return total / (h * 6)


def channel_x(raw, a, e, h, inv, j):
    ns = basis(inv, j)
    if not ns:
        return np.empty(0)
    t, rh, c, ot, orr, light = raw
    z = encode_state(raw)
    if not np.isfinite(z[j]):
        return None
    dT = (ot - t) / 10
    dAH = (
        (orr * sat_absolute_humidity_g_m3(ot) / 100 - z[1]) / 10
        if np.isfinite(ot) and np.isfinite(orr) and np.isfinite(z[1])
        else np.nan
    )
    a = held_mean(a, e, h)
    f = {
        "bias": 1.0,
        "ambient_T": dT,
        "ambient_AH": dAH,
        "light": light,
        "heater": a[0],
        "cooler": -a[1],
        "fan_T": a[2] * (dT if inv != "t_only" else 1.0),
        "fan_AH": a[2] * dAH,
        "humidifier": a[3],
        "dehumidifier": -a[4],
        "fan_CO2": a[2] * (420 - c) / 500,
        "doser": a[5],
    }
    x = np.array([f[n] for n in ns])
    return x if np.isfinite(x).all() else None


def gram_condition(gram):
    d = np.diag(gram)
    if not len(d) or np.any(d <= 1e-12):
        return None, 0
    z = gram / np.sqrt(np.outer(d, d))
    s = np.linalg.svd(z, compute_uv=False)
    rank = int(np.sum(s > max(z.shape) * np.finfo(float).eps * s[0]))
    return (float(s[0] / s[-1]) if rank == len(d) else None), rank


class Reduced:
    def __init__(self, prior, identity, inv, h):
        self.identity = tuple(identity)
        self.inv = inv
        self.h = h
        self.prior = [np.asarray(w, float).copy() for w in prior]
        if len(self.prior) != 3 or any(
            w.shape != (len(basis(inv, j)),) or not np.isfinite(w).all() or np.any(abs(w) > 4)
            for j, w in enumerate(self.prior)
        ):
            raise ValueError("invalid prior")
        self.w = [w.copy() for w in self.prior]
        self.p = [np.eye(len(w)) for w in self.w]
        self.gram = [np.zeros_like(p) for p in self.p]
        self.count = np.zeros(3, int)
        self.blocks = [set() for _ in range(3)]
        self.last = -1

    def update(self, xs, y, start, due, block):
        if due <= self.last or due - start != self.h:
            return False
        self.last = due
        for j, x in enumerate(xs):
            if x is None or not len(x) or not np.isfinite(y[j]):
                continue
            p = self.p[j]
            q = p @ x
            k = q / (0.995 + x @ q)
            self.w[j] = np.clip(self.w[j] + k * (y[j] - x @ self.w[j]), -4, 4)
            pp = (p - np.outer(k, q)) / 0.995
            self.p[j] = (pp + pp.T) / 2
            self.gram[j] += np.outer(x, x)
            self.count[j] += 1
            self.blocks[j].add(block)
        return True

    def prediction(self, z, xs, prior=False):
        y = z.copy()
        for j, x in enumerate(xs):
            if x is not None and len(x):
                y[j] += x @ (self.prior[j] if prior else self.w[j]) * OUTPUT_SCALE[j]
            elif len(self.w[j]):
                y[j] = np.nan
        return decode_state(y)

    def evidence(self):
        rows = []
        for j, g in enumerate(self.gram):
            cond, rank = gram_condition(g)
            rows.append(
                {
                    "basis": basis(self.inv, j),
                    "rank": rank,
                    "condition": cond,
                    "samples": int(self.count[j]),
                    "windows": len(self.blocks[j]),
                    "excitation_gate": bool(
                        cond is not None
                        and cond <= 1e4
                        and self.count[j] >= 100
                        and len(self.blocks[j]) >= 3
                    ),
                    "confidence_status": "unqualified; no independent intervals",
                }
            )
        return rows


def fit(groups, data):
    model = {}
    for inv in ("t_only", "partial", "full"):
        for h in HORIZONS:
            xs = [[] for _ in range(3)]
            ys = [[] for _ in range(3)]
            for i, g in enumerate(groups):
                if g["split"] != "train" or g["inventory"] != inv:
                    continue
                raw, a, p = data[str(i)]
                e = lag_history(a)
                for t in range(0, len(raw) - h, 5):
                    if t % 60 + h > 60:
                        continue
                    y = (encode_state(raw[t + h]) - encode_state(raw[t])) / OUTPUT_SCALE
                    for j in range(3):
                        x = channel_x(raw[t], a[t], e[t], h, inv, j)
                        if x is not None and len(x) and np.isfinite(y[j]):
                            xs[j].append(x)
                            ys[j].append(y[j])
            ws = []
            for j in range(3):
                n = len(basis(inv, j))
                X = np.array(xs[j])
                ws.append(
                    np.clip(np.linalg.solve(X.T @ X + np.eye(n), X.T @ np.array(ys[j])), -4, 4)
                    if len(X)
                    else np.zeros(n)
                )
            model[f"{inv}/{h}"] = [w.tolist() for w in ws]
    return model


def physics(raw, a, e, h):
    if not np.isfinite(raw).all():
        return None
    sc = full_scenario()
    s = replace(
        sc.initial_state,
        air_temperature_c=float(raw[0]),
        relative_humidity_pct=float(raw[1]),
        co2_ppm=float(raw[2]),
        outside_temperature_c=float(raw[3]),
        outside_humidity_pct=float(raw[4]),
        light_level=float(raw[5]),
    )
    sim = ClimateSimulator(replace(sc, initial_state=s))
    sim.effective_action = ClimateAction(*e)
    for _ in range(h * 6):
        v = sim.step(ClimateAction(*a), 10, light_level=float(raw[5]))
    return decode_state(encode_state([v.air_temperature_c, v.relative_humidity_pct, v.co2_ppm]))


def evaluate(g, data, priors):
    raw, a, p = data
    e = lag_history(a)
    inv = g["inventory"]
    rows = []
    evidence = {}
    for h in HORIZONS:
        learner_instance = Reduced(priors[f"{inv}/{h}"], (g["group"], "synthetic"), inv, h)
        pending = {}
        for t in range(len(raw)):
            if t in pending:
                start, x, z = pending.pop(t)
                learner_instance.update(
                    x, (encode_state(raw[t]) - z) / OUTPUT_SCALE, start, t, start // 60
                )
            if t + h >= len(raw) or t % 60 + h > 60:
                continue
            fit = t % h == 0 and t % 60 + h <= 30
            score = t % 15 == 0
            if not (fit or score):
                continue
            x = [channel_x(raw[t], a[t], e[t], h, inv, j) for j in range(3)]
            z = encode_state(raw[t])
            if score:
                truth = decode_state(encode_state(raw[t + h]))
                preds = {
                    "reduced_ridge": learner_instance.prediction(z, x, True),
                    "reduced_rls": learner_instance.prediction(z, x),
                }
                if inv == "full":
                    preds["causal_physics"] = physics(raw[t], a[t], e[t], h)
                for model, v in preds.items():
                    err = v - truth
                    rows.append(
                        {
                            "group": g["group"],
                            "inventory": inv,
                            "plant": g["plant"],
                            "minute": t,
                            "horizon": h,
                            "model": model,
                            "error": [float(q) if np.isfinite(q) else None for q in err],
                        }
                    )
            if fit:
                pending[t + h] = (t, x, z)
        evidence[str(h)] = learner_instance.evidence()
    return rows, evidence


def main():
    root = Path("build/c3b-offline-20261211")
    out = root / "c3b1"
    m = json.loads((root / "frozen_manifest.json").read_text())
    d = json.loads((out / "design.json").read_text())
    assert m["final"]["seeds"] is None and not m["final"]["run"]
    assert hashlib.sha256((root / "pilot_data.npz").read_bytes()).hexdigest() == d["data_sha"]
    data = np.load(root / "pilot_data.npz")
    priors = fit(m["groups"], data)
    (out / "reduced_priors.json").write_text(json.dumps(priors, indent=2, allow_nan=False))
    base = json.loads((root / "dev_predictions.json").read_text())
    rows = []
    ev = {}
    for i, g in enumerate(m["groups"]):
        if g["split"] != "dev":
            continue
        rr, ee = evaluate(g, data[str(i)], priors)
        rows += rr
        ev[g["group"]] = ee

    def key(r):
        return (r["group"], r["minute"], r["horizon"])

    origins = {key(r) for r in base if r["model"] == "persistence"}
    for model in ("reduced_ridge", "reduced_rls"):
        assert {key(r) for r in rows if r["model"] == model} == origins
    assert {key(r) for r in rows if r["model"] == "causal_physics"} == {
        key(r) for r in base if r["model"] == "nominal_physics"
    }
    allrows = base + rows
    models = (
        "persistence",
        "fixed_ridge",
        "nominal_physics",
        "causal_physics",
        "reduced_ridge",
        "reduced_rls",
    )
    paired = []
    metric = {}
    for g in ev:
        scores = {}
        for model in models:
            v = [
                r["error"][:3]
                for r in allrows
                if r["group"] == g and r["model"] == model and r["horizon"] == 15
            ]
            if v:
                scores[model] = float(np.nanmean(np.abs(np.array(v, float)) / [1, 5, 100]))
        paired.append({"group": g, "scores": scores})
    for inv in ("t_only", "partial", "full"):
        for h in HORIZONS:
            for model in models:
                v = [
                    r["error"]
                    for r in allrows
                    if r["inventory"] == inv and r["horizon"] == h and r["model"] == model
                ]
                if v:
                    metric[f"{inv}/{h}/{model}"] = metrics(np.array(v, float))
    summary = {}
    for inv in ("t_only", "partial", "full"):
        p = [g["scores"] for g in paired if "/" + inv + "/" in g["group"]]
        summary[inv] = {
            k: float(np.mean([g[k] for g in p])) for k in models if all(k in g for g in p)
        }
    # Common-origin group paired CI; also compare RLS to its own reduced Ridge.
    rng = np.random.default_rng(m["metrics"]["bootstrap_seed"])
    delta = np.array(
        [
            p["scores"]["reduced_rls"]
            - min(v for k, v in p["scores"].items() if k != "reduced_rls")
            for p in paired
        ]
    )
    own = np.array([p["scores"]["reduced_rls"] - p["scores"]["reduced_ridge"] for p in paired])

    def ci(a):
        return np.quantile(
            a[rng.integers(0, len(a), (1000, len(a)))].mean(axis=1), [0.025, 0.975]
        ).tolist()

    active = [c for g in ev.values() for c in g["1"] if c["basis"]]
    report = {
        "origin": "synthetic_uncalibrated",
        "final_used": False,
        "scores_15": summary,
        "metrics": metric,
        "paired": paired,
        "CI95_rls_minus_oracle": ci(delta),
        "CI95_rls_minus_reduced_ridge": ci(own),
        "evidence": ev,
        "identifiability_1m": {
            "active_channels": len(active),
            "full_rank": sum(c["rank"] == len(c["basis"]) for c in active),
            "condition_pass": sum(
                c["condition"] is not None and c["condition"] <= 1e4 for c in active
            ),
            "excitation_gate_pass": sum(c["excitation_gate"] for c in active),
        },
        "qualification": "HOLD until all original gates met",
    }
    (out / "reduced_eval.json").write_text(json.dumps(report, indent=2, allow_nan=False))
    print(
        "REDUCED_SUMMARY",
        json.dumps({k: v for k, v in report.items() if k not in ("metrics", "paired", "evidence")}),
    )


if __name__ == "__main__":
    main()

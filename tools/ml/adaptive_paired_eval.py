"""Offline delayed-label RLS diagnostic on the frozen B2 episodes; no control."""

import hashlib
import json
from pathlib import Path

import numpy as np

from .adaptive_predictive import (
    FEATURES,
    HORIZONS,
    OUTPUT_SCALE,
    caps_mask,
    decode_state,
    encode_state,
    features,
    metrics,
)


class Candidate:
    def __init__(self, prior, forgetting=0.995, bound=4.0):
        self.prior = np.asarray(prior, float).copy()
        if self.prior.shape != (FEATURES, 3) or not np.isfinite(self.prior).all():
            raise ValueError("prior")
        self.w = self.prior.copy()
        self.p = np.tile(np.eye(FEATURES), (3, 1, 1))
        self.gram = np.zeros_like(self.p)
        self.count = np.zeros(3, int)
        self.blocks = [set() for _ in range(3)]
        self.last = -1
        self.f = forgetting
        self.bound = bound
        self.ref = None
        self.bad = 0
        self.events = []

    def learn(self, x, y, start, due, block):
        if due <= self.last or start >= due or not np.isfinite(x).all():
            return False
        self.last = due
        for j in np.flatnonzero(np.isfinite(y)):
            p = self.p[j]
            q = p @ x
            k = q / (self.f + x @ q)
            w = np.clip(self.w[:, j] + k * (y[j] - x @ self.w[:, j]), -self.bound, self.bound)
            p = (p - np.outer(k, q)) / self.f
            p = (p + p.T) / 2
            if not np.isfinite(w).all() or not np.isfinite(p).all():
                raise FloatingPointError("RLS")
            self.w[:, j] = w
            self.p[j] = p
            self.gram[j] += np.outer(x, x)
            self.count[j] += 1
            self.blocks[j].add(block)
        return True

    def validate(self, errors, minute):
        if len(errors) < 30:
            return
        v = float(np.mean(errors))
        if self.ref is None:
            self.ref = v
        elif v > 1.3 * max(self.ref, 1e-8):
            self.bad += 1
            if self.bad >= 3:
                self.events.append(minute)
                self.w = self.prior.copy()
                self.p = np.tile(np.eye(FEATURES), (3, 1, 1))
                self.gram[:] = 0
                self.count[:] = 0
                self.blocks = [set() for _ in range(3)]
                self.ref = None
                self.bad = 0
        else:
            self.bad = 0

    def evidence(self):
        out = []
        for j in range(3):
            g = self.gram[j]
            active = np.diag(g) > 1e-10
            if active.any():
                z = g[np.ix_(active, active)]
                s = np.sqrt(np.diag(z))
                cond = float(np.linalg.cond(z / np.outer(s, s)))
            else:
                cond = float("inf")
            out.append(
                {
                    "count": int(self.count[j]),
                    "blocks": len(self.blocks[j]),
                    "condition": cond if np.isfinite(cond) else None,
                    "confidence_upper_bound": min(
                        0.79, self.count[j] / 100, len(self.blocks[j]) / 3, 1e4 / max(cond, 1.0)
                    ),
                    "promoted": False,
                }
            )
        return out


def allowed_fit(t, h):
    return t % h == 0 and t % 60 < 30 and t % 60 + h <= 30


def evaluate(g, data, priors, design):
    raw, a, p = data
    rows = []
    ev = {}
    curves = {}
    for h in HORIZONS:
        learner_instance = Candidate(
            priors[f"{g['inventory']}_{h}"], design["forgetting"], design["bound"]
        )
        pending = []
        window = []
        curve = []
        for t in range(len(raw)):
            # Score predictions before processing their labels; only matured training labels update.
            for start, x, z, pred, fit in pending:
                if start + h != t:
                    continue
                target = encode_state(raw[t])
                truth = decode_state(target)
                if start % 15 == 0:
                    for model, v in pred.items():
                        e = v - truth
                        rows.append(
                            {
                                "group": g["group"],
                                "inventory": g["inventory"],
                                "plant": g["plant"],
                                "minute": start,
                                "horizon": h,
                                "model": model,
                                "error": [float(q) if np.isfinite(q) else None for q in e],
                            }
                        )
                if start % 60 >= 30 and t <= start // 60 * 60 + 60:
                    err = np.abs(pred["fixed_ridge"][:3] - truth[:3]) / [1, 5, 100]
                    if np.isfinite(err).any():
                        window.append(float(np.nanmean(err)))
                if fit:
                    learner_instance.learn(x, (target - z) / OUTPUT_SCALE, start, t, start // 60)
            pending = [q for q in pending if q[0] + h > t]
            if t and t % 60 == 0:
                learner_instance.validate(window, t)
                window = []
                rr = [
                    r["error"][:3]
                    for r in rows
                    if r["model"] == "rls" and t - 60 <= r["minute"] < t
                ]
                if rr:
                    arr = np.asarray(rr, float) / [1, 5, 100]
                    curve.append(float(np.nanmean(np.abs(arr))))
                else:
                    curve.append(None)
            if t + h >= len(raw) or t % 60 + h > 60:
                continue
            fit = allowed_fit(t, h)
            if not (fit or t % 15 == 0 or t % 60 >= 30):
                continue
            z = encode_state(raw[t])
            x = features(raw[t], a[t], p[t], caps_mask(g["inventory"]))
            pred = {
                "persistence": decode_state(z),
                "fixed_ridge": decode_state(z + x @ learner_instance.prior * OUTPUT_SCALE),
                "rls": decode_state(z + x @ learner_instance.w * OUTPUT_SCALE),
            }
            pending.append((t, x, z, pred, fit))
        ev[str(h)] = {
            "channels": learner_instance.evidence(),
            "drift_events": learner_instance.events,
            "promotions": 0,
        }
        curves[str(h)] = curve
    return rows, ev, curves


def main():
    root = Path("build/c3b-offline-20261211")
    m = json.loads((root / "frozen_manifest.json").read_text())
    d = json.loads((root / "b3_design_freeze.json").read_text())
    assert m["final"]["seeds"] is None and not m["final"]["run"]
    for file, key in [("pilot_data.npz", "data_sha256"), ("fixed_models.npz", "models_sha256")]:
        assert hashlib.sha256((root / file).read_bytes()).hexdigest() == d[key]
    base = json.loads((root / "dev_predictions.json").read_text())
    data = np.load(root / "pilot_data.npz")
    priors = np.load(root / "fixed_models.npz")
    rows = []
    evidence = {}
    curves = {}
    for i, g in enumerate(m["groups"]):
        if g["split"] != "dev":
            continue
        rr, ee, cc = evaluate(g, data[str(i)], priors, d)
        rows += rr
        evidence[g["group"]] = ee
        curves[g["group"]] = cc

    def key(r):
        return (r["group"], r["minute"], r["horizon"], r["model"])

    b = {key(r): r for r in base}
    for r in rows:
        if r["model"] != "rls":
            assert key(r) in b and np.allclose(
                np.array(r["error"], float), np.array(b[key(r)]["error"], float), equal_nan=True
            )
    assert len([r for r in rows if r["model"] != "rls"]) == len(
        [r for r in base if r["model"] != "nominal_physics"]
    )
    allrows = base + [r for r in rows if r["model"] == "rls"]
    summary = {}
    paired = []
    for inv in ("t_only", "partial", "full"):
        for h in HORIZONS:
            for model in ("persistence", "fixed_ridge", "nominal_physics", "rls"):
                v = [
                    r["error"]
                    for r in allrows
                    if r["inventory"] == inv and r["horizon"] == h and r["model"] == model
                ]
                if v:
                    summary[f"{inv}/{h}/{model}"] = metrics(np.array(v, float))
    for group in evidence:
        vv = {}
        for model in ("persistence", "fixed_ridge", "nominal_physics", "rls"):
            v = [
                r["error"][:3]
                for r in allrows
                if r["group"] == group and r["horizon"] == 15 and r["model"] == model
            ]
            if v:
                vv[model] = float(np.nanmean(np.abs(np.array(v, float)) / [1, 5, 100]))
        delta = vv["rls"] - min(v for k, v in vv.items() if k != "rls")
        paired.append({"group": group, "scores": vv, "delta": delta})
    delta = np.array([r["delta"] for r in paired])
    rng = np.random.default_rng(m["metrics"]["bootstrap_seed"])
    ci = np.quantile(
        delta[rng.integers(0, len(delta), (1000, len(delta)))].mean(axis=1), [0.025, 0.975]
    )
    report = {
        "origin": "synthetic_uncalibrated",
        "final_used": False,
        "metrics": summary,
        "paired": paired,
        "RLS_minus_best_CI95": ci.tolist(),
        "evidence": evidence,
        "curves": curves,
        "qualification": "HOLD; no independent intervals or actual execution labels; no promotion; short horizon validation not sufficient for drift recovery",
    }
    (root / "b3_paired.json").write_text(json.dumps(report, indent=2, allow_nan=False))
    print(
        "B3_SUMMARY",
        json.dumps(
            {
                "groups": len(paired),
                "RLS_minus_best_CI95": ci.tolist(),
                "metrics_15": {k: [x["mae"] for x in v] for k, v in summary.items() if "/15/" in k},
                "max_confidence_upper_bound": max(
                    c["confidence_upper_bound"]
                    for e in evidence.values()
                    for h in e.values()
                    for c in h["channels"]
                ),
                "drift_events": sum(
                    len(h["drift_events"]) for e in evidence.values() for h in e.values()
                ),
                "promotions": 0,
            }
        ),
    )


if __name__ == "__main__":
    main()

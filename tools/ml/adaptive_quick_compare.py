"""Matched synthetic pulse order comparison; no control or final qualification."""

import json
from pathlib import Path

import numpy as np

from .adaptive_evidence import rich_parameters
from .adaptive_predictive import OUTPUT_SCALE, caps_mask, decode_state, encode_state, scenario_for
from .adaptive_reduced import Reduced, channel_x, lag_history
from .climate_simulator import CLIMATE_OUTPUT_NAMES, ClimateAction, ClimateSimulator
from .physics.growbox_dynamics import GrowboxForcing, GrowboxState, GrowboxThermodynamics

AMP = np.array([0.05, 0.05, 0.06, 0.03, 0.03, 0.0])


def schedule(inv, kind):
    roles = [int(i) for i in np.flatnonzero(caps_mask(inv)) if i != 5]
    if kind == "clustered":
        order = [i for i in roles for _ in range(3)]
    elif kind == "interleaved":
        order = roles * 3
    elif kind == "probe":
        order = roles[::-1]
    else:
        raise ValueError(kind)
    a = np.zeros((20 * len(order), 6))
    for k, i in enumerate(order):
        a[k * 20 : k * 20 + 10, i] = AMP[i] * (0.8 if kind == "probe" else 1.0)
    return a


def simulate(g, a):
    sc, rng = scenario_for(g)
    sim = ClimateSimulator(sc)
    rich = g["plant"] == "rich"
    p = rich_parameters(sc)
    initial = sc.initial_state
    if rich:
        twin = GrowboxThermodynamics(
            p,
            GrowboxState.initial(
                air_temperature_c=initial.air_temperature_c,
                rh_pct=initial.relative_humidity_pct,
                co2_ppm=initial.co2_ppm,
                volume_m3=p.geometry.air_volume_m3,
            ),
        )
    ot = initial.outside_temperature_c
    orr = initial.outside_humidity_pct
    lag = np.array([getattr(sc.response_lag, k + "_s") for k in CLIMATE_OUTPUT_NAMES])
    e = np.zeros(6)
    raw = []
    effective = []
    violations = 0
    for t in range(len(a) + 1):
        # Same exogenous time sequence across arms, no hidden state supplied to learner.
        light = 0.08 + 0.04 * np.sin(2 * np.pi * t / 60)
        if rich:
            f = GrowboxForcing(
                outside_temperature_c=ot,
                outside_relative_humidity_pct=orr,
                lamp_dimmer=float(light),
                **dict(zip(CLIMATE_OUTPUT_NAMES, e, strict=True)),
            )
            o = twin.observe(f)
            v = np.array(
                [twin.state.air_temperature_c, o.rh_pct, twin.state.co2_ppm, ot, orr, light]
            )
        else:
            o = sim.state
            v = np.array([o.air_temperature_c, o.relative_humidity_pct, o.co2_ppm, ot, orr, light])
        violations += int(not (15 <= v[0] <= 32 and 25 <= v[1] <= 85 and v[2] <= 1200))
        v[:3] += rng.normal(0, [0.08, 0.25, 4.0])
        v[1] = np.clip(v[1], 0, 100)
        v[2] = np.clip(v[2], 0, 10000)
        if g["inventory"] == "t_only":
            v[1:5] = np.nan
        elif g["inventory"] == "partial":
            v[2] = np.nan
        raw.append(v)
        if t == len(a):
            break
        es = []
        for _ in range(6):
            if rich:
                e += (1 - np.exp(-10 / np.maximum(lag, 1e-6))) * (a[t] - e)
                f = GrowboxForcing(
                    outside_temperature_c=ot,
                    outside_relative_humidity_pct=orr,
                    lamp_dimmer=float(light),
                    **dict(zip(CLIMATE_OUTPUT_NAMES, e, strict=True)),
                )
                twin.step(f, 10)
                es.append(e.copy())
            else:
                sim.step(ClimateAction(*a[t]), 10, light_level=float(light))
                es.append(sim.effective_action.as_tuple())
        effective.append(np.mean(es, axis=0))
    return np.array(raw), np.array(effective), violations


def xs(raw, a, e, inv, t):
    return [channel_x(raw[t], a[t], e[t], 1, inv, j) for j in range(3)]


def probe_score(m, raw, a, e, prior=False):
    er = []
    for t in range(len(a)):
        z = encode_state(raw[t])
        pred = m.prediction(z, xs(raw, a, e, m.inv, t), prior)
        err = np.abs(pred[:3] - decode_state(encode_state(raw[t + 1]))[:3]) / [1, 5, 100]
        er.append(err)
    return float(np.nanmean(er))


def arm(g, a, probe, prior):
    raw, effective, violations = simulate(g, a)
    e = lag_history(a)
    inv = g["inventory"]
    pr, pa, pe = probe
    m = Reduced(prior, (g["group"], "quick"), inv, 1)
    baseline = probe_score(m, pr, pa, pe, True)
    curve = []
    hit = None
    for t in range(len(a)):
        z = encode_state(raw[t])
        y = (encode_state(raw[t + 1]) - z) / OUTPUT_SCALE
        m.update(xs(raw, a, e, inv, t), y, t, t + 1, t // 20)
        if (t + 1) % 20 == 0:
            score = probe_score(m, pr, pa, pe)
            ev = [x for x in m.evidence() if x["basis"]]
            gate = all(x["excitation_gate"] for x in ev)
            curve.append({"minute": t + 1, "score": score, "excitation_gate": gate})
            if hit is None and gate and score <= 0.9 * baseline:
                hit = t + 1
    padded = np.vstack([np.zeros((1, 6)), a, np.zeros((1, 6))])
    return {
        "prior_score": baseline,
        "diagnostic_hit_minute": hit,
        "curve": curve,
        "duty_minutes": a.sum(0).tolist(),
        "effective_duty_minutes": effective.sum(0).tolist(),
        "edges": int(np.sum(np.abs(np.diff(padded, axis=0)) > 1e-8)),
        "safety_violations": violations,
        "evidence": m.evidence(),
    }


def main():
    r = Path("build/c3b-offline-20261211")
    o = r / "c3b1"
    m = json.loads((r / "frozen_manifest.json").read_text())
    priors = json.loads((o / "reduced_priors.json").read_text())
    assert m["final"]["seeds"] is None and not m["final"]["run"]
    rows = []
    for g in m["groups"]:
        if g["split"] != "dev":
            continue
        inv = g["inventory"]
        a = schedule(inv, "clustered")
        b = schedule(inv, "interleaved")
        pa = schedule(inv, "probe")
        pr, _, pv = simulate(g, pa)
        probe = (pr, pa, lag_history(pa))
        x = arm(g, a, probe, priors[f"{inv}/1"])
        y = arm(g, b, probe, priors[f"{inv}/1"])
        assert (
            np.allclose(x["duty_minutes"], y["duty_minutes"])
            and x["edges"] == y["edges"]
            and len(a) == len(b)
        )
        assert not np.any(a[:, 5]) and not np.any(b[:, 5])
        assert x["prior_score"] == y["prior_score"]
        xh = x["diagnostic_hit_minute"]
        yh = y["diagnostic_hit_minute"]
        rows.append(
            {
                "group": g["group"],
                "inventory": inv,
                "duration": len(a),
                "clustered": x,
                "interleaved": y,
                "probe_violations": pv,
                "diagnostic_reduction": (xh - yh) / xh
                if xh is not None and yh is not None
                else None,
                "qualified": False,
            }
        )
        print("QUICK", g["group"], xh, yh, flush=True)
    summary = {
        "groups": len(rows),
        "matched_planned_duty_and_edges": len(rows),
        "identical_schedule_groups": sum(
            np.array_equal(
                schedule(g["inventory"], "clustered"), schedule(g["inventory"], "interleaved")
            )
            for g in rows
        ),
        "both_diagnostic_hits": sum(g["diagnostic_reduction"] is not None for g in rows),
        "diagnostic_30pct": sum(
            g["diagnostic_reduction"] is not None and g["diagnostic_reduction"] >= 0.3 for g in rows
        ),
        "safety_violation_groups": sum(
            g["clustered"]["safety_violations"]
            + g["interleaved"]["safety_violations"]
            + g["probe_violations"]
            > 0
            for g in rows
        ),
        "qualified": 0,
        "final_used": False,
        "limitation": "Matched planned command effort and edges; effective duty reported, not actual energy. Common reset probe is synthetic DEV diagnostic, no independent interval qualification; no promotion or Quick acceptance.",
    }
    (o / "quick_eval.json").write_text(
        json.dumps({"summary": summary, "groups": rows}, indent=2, allow_nan=False)
    )
    print("QUICK_SUMMARY", json.dumps(summary))


if __name__ == "__main__":
    main()

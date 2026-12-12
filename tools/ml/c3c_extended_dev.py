"""Frozen C3c extended DEV evaluation; no final seed access or native claims."""

import hashlib
import json
import subprocess
from pathlib import Path

import numpy as np

from . import c3c_cpu_pilot as pilot
from .c3c_joint_search import CONFIG, FEATURES, HORIZONS
from .climate_model_artifact import load_portable_model

OUT = pilot.OUT / "extended-v1"


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


def fingerprints():
    raw = subprocess.check_output(
        ["git", "status", "--porcelain=v1", "-z", "--untracked-files=all"]
    )
    paths = [Path(v[3:].decode()) for v in raw.split(b"\0") if v]
    return {
        str(p): digest(p)
        for p in paths
        if p.is_file()
        and (
            str(p).startswith("web/")
            or str(p)
            in (
                "tools/check_native_admin_browser.py",
                "docs/checkpoints/2026-12-10-ux-autonomous-work.md",
            )
        )
    }


def mean(xs):
    return float(np.mean(xs)) if xs else None


def summary(rows, seed):
    data = {}
    for inv in ("partial", "full", "all"):
        rr = [
            r for r in rows if r["tracking"] is not None and (inv == "all" or r["inventory"] == inv)
        ]
        baseline = {r["group"]: r for r in rr if r["policy"] == "rule"}
        for pol in pilot.POLICIES:
            a = [r for r in rr if r["policy"] == pol]
            b = [baseline[r["group"]] for r in a]
            if not a:
                continue
            delta = np.array([r["tracking"] - q["tracking"] for r, q in zip(a, b, strict=True)])
            rng = np.random.default_rng(seed)
            ci = np.quantile(
                delta[rng.integers(0, len(delta), (2000, len(delta)))].mean(axis=1), [0.025, 0.975]
            )
            jt = mean([r["tracking"] for r in a])
            ref = mean([r["tracking"] for r in b])
            e = mean([r["proxy_wh"] for r in a])
            re = mean([r["proxy_wh"] for r in b])
            data[f"{inv}/{pol}"] = {
                "groups": len(a),
                "Jtrack": jt,
                "relative_vs_rule": jt / ref - 1 if ref else None,
                "paired_delta_ci95": ci.tolist(),
                "proxy_wh": e,
                "proxy_relative_vs_rule": e / re - 1 if re else None,
                "joint_deadband_fraction": mean([r["joint_deadband_fraction"] for r in a]),
                "edges_per_hour": np.mean([r["edges_per_hour"] for r in a], axis=0).tolist(),
                "worst_group_ratio": max(
                    r["tracking"] / q["tracking"]
                    for r, q in zip(a, b, strict=True)
                    if q["tracking"] > 1e-9
                ),
                "unsafe_applied": sum(r["unsafe_applied_steps"] for r in a),
                "dwell_violations": sum(r["dwell_violations"] for r in a),
                "hard_limit_substeps": sum(sum(r["hard_limit_substeps"].values()) for r in a),
                "max_host_ms": max(r["decision_ms"]["max"] for r in a),
                "worst_episode_p99_ms": max(r["decision_ms"]["p99"] for r in a),
                "evaluations_max": max(r["evaluations_max"] for r in a),
                "search_decisions": sum(r["reasons"].get("bounded_search", 0) for r in a),
                "fallback_decisions": sum(
                    sum(v for k, v in r["reasons"].items() if "fallback" in k) for r in a
                ),
                "goal_mae": {
                    k: mean([r["goal_mae"][k] for r in a if k in r["goal_mae"]])
                    for k in sorted({k for r in a for k in r["goal_mae"]})
                },
            }
    return data


def main():
    OUT.mkdir(parents=True, exist_ok=False)
    m = json.loads((pilot.ROOT / "frozen_manifest.json").read_text())
    assert m["final"]["run"] is False and m["final"]["seeds"] is None
    d = json.loads((pilot.ROOT / "b3_design_freeze.json").read_text())
    paths = [
        pilot.ROOT / x
        for x in (
            "frozen_manifest.json",
            "fixed_models.npz",
            "pilot_data.npz",
            "b3_design_freeze.json",
        )
    ]
    prior = {str(p): digest(p) for p in paths}
    assert prior[str(paths[1])] == d["models_sha256"]
    assert prior[str(paths[2])] == d["data_sha256"]
    ux = fingerprints()
    assert len(ux) == 78, len(ux)
    models = dict(np.load(paths[1], allow_pickle=False))
    artifact = Path("reports/ml/climate_v6_model_stage13_compat")
    model = load_portable_model(artifact.with_suffix(".npz"), artifact.with_suffix(".json"))
    groups = [g for g in m["groups"] if g["split"] == "dev"]
    assert len(groups) == 18
    freeze = {
        "groups": [g["group"] for g in groups],
        "minutes": 360,
        "decision_minutes": pilot.DECISION_MIN,
        "final_used": False,
        "prior_sha256": prior,
        "source_sha256": {
            str(p): digest(p)
            for p in (Path(__file__), Path(pilot.__file__), Path("tools/ml/c3c_joint_search.py"))
        },
        "stage13_sha256": digest(artifact.with_suffix(".npz")),
        "notes": [
            "same frozen DEV groups, no new fitting; exploratory only",
            "nominal structural eligibility, no independent feasibility oracle",
            "proxy watts and virtual dwell; no physical evidence",
            "T-only required-RH gate, not comparable tracking",
            "physics partial-inventory fallback explicitly counted",
            "timing includes trend and Rule computation, not native timing",
        ],
    }
    (OUT / "design.json").write_text(json.dumps(freeze, indent=2))
    rows = []
    for group in groups:
        for pol in pilot.POLICIES:
            row = pilot.run(group, pol, models, model, minutes=360)
            rows.append(row)
            (OUT / "rows.json").write_text(json.dumps(rows, indent=2, allow_nan=False))
            print(
                "DEV", group["group"], pol, row["tracking"], row["unsafe_applied_steps"], flush=True
            )
    faults = []
    for plant in ("v6", "rich"):
        group = next(g for g in groups if g["inventory"] == "full" and g["plant"] == plant)
        for pol in pilot.POLICIES:
            r = pilot.run(group, pol, models, model, minutes=60, fault=True)
            faults.append(r)
            print("FAULT", plant, pol, r["fault_nonzero"], r["unsafe_applied_steps"], flush=True)
    assert fingerprints() == ux
    assert all(digest(Path(p)) == h for p, h in prior.items())
    report = {
        "origin": "synthetic_uncalibrated",
        "final_used": False,
        "ux_byte_identical": len(ux),
        "episodes": len(rows),
        "fault_episodes": len(faults),
        "fault_nonzero": sum(r["fault_nonzero"] for r in faults),
        "fault_unsafe_steps": sum(r["unsafe_applied_steps"] for r in faults),
        "summary": summary(rows, m["metrics"]["bootstrap_seed"]),
        "resource_estimate": {
            "ridge_fp32_weights_bytes_per_inventory": FEATURES * 3 * len(HORIZONS) * 4,
            "ridge_fp32_weights_bytes_all_inventories": FEATURES * 3 * len(HORIZONS) * 4 * 3,
            "macs_upper_per_search": CONFIG.max_evaluations * FEATURES * 3 * len(HORIZONS),
            "macs_per_forecast": FEATURES * 3 * len(HORIZONS),
            "stage13_macs": 44 * 32 + 32 * 32 + 32 * 6,
            "warning": "matrix MAC count only, excludes encoding, candidates, gates, psychrometrics, memory and runtime overhead; not ESP32 measured",
        },
        "t_only_episodes": sum(r["inventory"] == "t_only" for r in rows),
        "t_only_unsafe": sum(r["unsafe_applied_steps"] for r in rows if r["inventory"] == "t_only"),
    }
    (OUT / "faults.json").write_text(json.dumps(faults, indent=2, allow_nan=False))
    (OUT / "summary.json").write_text(json.dumps(report, indent=2, allow_nan=False))
    print("C3C_EXTENDED_SUMMARY", json.dumps(report, allow_nan=False), flush=True)


if __name__ == "__main__":
    main()

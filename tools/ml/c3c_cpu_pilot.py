"""C3c paired DEV-only closed-loop pilot on existing two plants.
No final evaluation, fitting, hardware, runtime authority or cloud.
"""

from __future__ import annotations

import hashlib
import json
import time
from collections import Counter
from dataclasses import replace
from pathlib import Path

import numpy as np

from .adaptive_contract import Goal
from .adaptive_evidence import rich_parameters
from .adaptive_predictive import caps_mask, scenario_for
from .c3c_joint_search import (
    PROXY_W,
    choose,
    command,
    fixed_forecast,
    physics_forecast,
    tracking,
    vector,
)
from .climate_input import (
    SENSOR_NAMES,
    ClimateEffectiveActionEstimator,
    ClimateInputConfig,
    ClimateTargets,
    ClimateTrendEstimator,
    MeasurementStatus,
    encode_climate_input,
)
from .climate_model_artifact import load_portable_model
from .climate_policy import (
    ClimateRulePolicy,
    apply_climate_safety,
    apply_ml_request_deadzone,
    arbitrate_climate_action,
    hard_limit_violations,
)
from .climate_scenarios import ClimateProfile
from .climate_simulator import (
    CLIMATE_OUTPUT_NAMES,
    ClimateAction,
    ClimateSimulator,
    ClimateState,
)
from .mpc.devices import DeviceLimits, DeviceState, transition
from .physics.growbox_dynamics import (
    GrowboxForcing,
    GrowboxState,
    GrowboxThermodynamics,
)
from .physics.psychrometrics import sat_vapour_pressure_pa

ROOT = Path("build/c3b-offline-20261211")
OUT = Path("build/c3c-offline-20261211")
POLICIES = ("rule", "stage13", "ridge", "physics")
MINUTES = 60
DECISION_MIN = 5


def digest(p):
    return hashlib.sha256(p.read_bytes()).hexdigest()


class Plant:
    def __init__(self, group, scenario):
        self.sim = ClimateSimulator(scenario)
        self.rich = group["plant"] == "rich"
        self.effective = np.zeros(6)
        self.lag = np.array(
            [getattr(scenario.response_lag, n + "_s") for n in CLIMATE_OUTPUT_NAMES]
        )
        self.twin = None
        if self.rich:
            p = rich_parameters(scenario)
            s = scenario.initial_state
            self.twin = GrowboxThermodynamics(
                p,
                GrowboxState.initial(
                    air_temperature_c=s.air_temperature_c,
                    rh_pct=s.relative_humidity_pct,
                    co2_ppm=s.co2_ppm,
                    volume_m3=p.geometry.air_volume_m3,
                ),
            )
        self.ambient = (
            scenario.initial_state.outside_temperature_c,
            scenario.initial_state.outside_humidity_pct,
            0.0,
        )

    def forcing(self):
        t, rh, light = self.ambient
        return GrowboxForcing(
            outside_temperature_c=t,
            outside_relative_humidity_pct=rh,
            lamp_dimmer=light,
            **dict(zip(CLIMATE_OUTPUT_NAMES, self.effective, strict=True)),
        )

    def observe(self):
        t, rh, light = self.ambient
        if self.rich:
            s = self.twin.state
            obs = self.twin.observe(self.forcing())
            return ClimateState(s.air_temperature_c, obs.rh_pct, s.co2_ppm, t, rh, light)
        s = self.sim.observe()
        return replace(s, outside_temperature_c=t, outside_humidity_pct=rh, light_level=light)

    def advance(self, applied, callback):
        t, rh, light = self.ambient
        self.sim.state.outside_temperature_c = t
        self.sim.state.outside_humidity_pct = rh
        for _ in range(6):
            if self.rich:
                self.effective += (1 - np.exp(-10 / np.maximum(self.lag, 1e-6))) * (
                    applied - self.effective
                )
                self.twin.step(self.forcing(), 10)
            else:
                self.sim.step(ClimateAction(*applied), 10, light_level=light)
                self.effective = np.array(self.sim.effective_action.as_tuple())
            callback(self.observe(), self.effective)


def raw_values(s):
    return np.array(
        [
            s.air_temperature_c,
            s.relative_humidity_pct,
            s.co2_ppm,
            s.outside_temperature_c,
            s.outside_humidity_pct,
            s.light_level,
        ]
    )


def plan(group, minutes):
    # Deterministic paired disturbance stream independent of policy.
    rng = np.random.default_rng(group["seed"])
    sc, _ = scenario_for(group)
    s = sc.initial_state
    boundary = []
    for m in range(minutes):
        phase = (m // 30) % 2
        boundary.append(
            (
                s.outside_temperature_c + phase * 1.5,
                s.outside_humidity_pct + phase * 4.0,
                0.20 if not phase else 0.05,
            )
        )
    return sc, boundary, rng.normal(0, [0.08, 0.25, 4.0], size=(minutes, 3))


def run(group, policy, models, model, minutes=MINUTES, fault=False):
    sc, boundary, noise = plan(group, minutes)
    # Plant sees randomized physical properties. Controller sees nominal equipment
    # with the same availability, never the plant's hidden fitted parameters.
    from .adaptive_evidence import full_scenario

    nominal = full_scenario()
    mask = caps_mask(group["inventory"])
    nominal = replace(
        nominal,
        actuators=replace(
            nominal.actuators,
            **{
                n: replace(getattr(nominal.actuators, n), available=bool(v))
                for n, v in zip(CLIMATE_OUTPUT_NAMES, mask, strict=True)
            },
        ),
    )
    plant = Plant(group, sc)
    devices = DeviceState()
    limits = DeviceLimits(maxima=command(mask.astype(float)))
    trends = ClimateTrendEstimator()
    estimate = ClimateEffectiveActionEstimator()
    rule_policy = ClimateRulePolicy()
    old = np.zeros(6)
    desired = np.zeros(6)
    times = []
    evals = []
    reasons = Counter()
    edges = np.zeros(6, int)
    energy = 0.0
    effort = 0.0
    hard = Counter()
    intervention = 0
    raw_opposition = 0
    unauthorized = 0
    joint = []
    errors = []
    dwell_violations = 0
    fault_nonzero = 0
    within_joint = 0
    fault_minutes = 0
    raw_request_variation = 0.0
    previous_raw = np.zeros(6)
    t_only = group["inventory"] == "t_only"
    full = group["inventory"] == "full"
    for m in range(minutes):
        plant.ambient = boundary[m]
        observed = plant.observe()
        vals = raw_values(observed)
        vals[:3] += noise[m]
        vals[1] = np.clip(vals[1], 0, 100)
        vals[2] = np.clip(vals[2], 0, 10000)
        fault_now = fault and minutes // 3 <= m < minutes // 3 + 10
        if fault_now:
            vals[1] = np.nan
            fault_minutes += 1
        if t_only:
            vals[[1, 2, 3, 4]] = np.nan
        elif not full:
            vals[2] = np.nan
        # Identical missing-sensor semantics; no hidden plant state to controller.
        status = {
            name: MeasurementStatus(valid=bool(np.isfinite(v)))
            for name, v in zip(SENSOR_NAMES, vals[:5], strict=True)
        }
        state = ClimateState(*vals)
        mode = "RH" if m < minutes // 2 else "VPD"
        targets = ClimateTargets(
            air_temperature_c=24.0,
            relative_humidity_pct=60.0,
            air_vpd_kpa=1.2,
            co2_enabled=full,
            co2_ppm=700.0,
            humidity_enabled=not t_only,
        )
        profile = ClimateProfile("c3c_dev", targets, mode, vals[5])
        goals = {"temperature_c": Goal(24.0, feasible=True if not t_only else None)}
        if not t_only:
            goals["rh_pct" if mode == "RH" else "vpd_kpa"] = Goal(
                60.0 if mode == "RH" else 1.2, feasible=True
            )
        if full:
            goals["co2_ppm"] = Goal(700.0, feasible=True)
        decision_start = time.perf_counter()
        tr = trends.update(state, m * 60000, status=status)

        def project(a):
            ar = arbitrate_climate_action(ClimateAction(*a), nominal)
            safe = apply_climate_safety(ar.action, nominal, state, profile, status=status)
            v = np.array(safe.action.as_tuple())
            if v[2] > 0 and v[5] > 0:
                v[5] = 0.0
            return v

        rule = np.array(
            rule_policy.choose(nominal, state, profile, status=status, trends=tr).as_tuple()
        )
        if m % DECISION_MIN == 0:
            start = decision_start
            if policy == "rule":
                desired = rule
            elif policy == "stage13":
                if t_only:
                    desired = rule
                    reasons["unsupported_goals_fallback"] += 1
                else:
                    x = encode_climate_input(
                        nominal,
                        state,
                        previous=ClimateAction(*old),
                        estimated_effective=estimate.state,
                        trends=tr,
                        status=status,
                        config=ClimateInputConfig(targets=targets, humidity_control_mode=mode),
                    )
                    desired = np.array(
                        apply_ml_request_deadzone(
                            ClimateAction(*map(float, model.predict(x)))
                        ).as_tuple()
                    )
            else:
                pred = (
                    (lambda r, a, p, i: fixed_forecast(r, a, p, i, models))
                    if policy == "ridge"
                    else physics_forecast
                )
                d = choose(
                    vals, goals, group["inventory"], devices, rule, pred, project, limits=limits
                )
                desired = np.array(d.request)
                reasons[d.status] += 1
                evals.append(d.evaluations)
            times.append((time.perf_counter() - start) * 1000)
            raw_request_variation += float(np.abs(desired - previous_raw).sum())
            previous_raw = desired.copy()
        raw_opposition += int(
            any(desired[a] > 0 and desired[b] > 0 for a, b in ((0, 1), (3, 4), (2, 5)))
        )
        safe = project(desired)
        intervention += int(not np.allclose(safe, desired))
        # Stops override virtual dwell where required by observed safety.
        stops = set(n for n, v in zip(CLIMATE_OUTPUT_NAMES, mask, strict=True) if not v)
        if not all(status[n].valid for n in SENSOR_NAMES[:2]):
            stops.update(CLIMATE_OUTPUT_NAMES)
        if not full or not status["co2_ppm"].valid:
            stops.add("co2_doser")
        if np.isfinite(vals[0]) and vals[0] >= 42:
            stops.update(("heater", "humidifier", "co2_doser"))
        if np.isfinite(vals[0]) and vals[0] <= 8:
            stops.update(("cooler", "exhaust_fan"))
        if np.isfinite(vals[1]) and vals[1] >= 95:
            stops.update(("humidifier", "co2_doser"))
        if np.isfinite(vals[2]) and vals[2] >= 1800:
            stops.add("co2_doser")
        before = devices
        devices, _ = transition(
            devices, command(safe), 60.0, limits, emergency_stop=frozenset(stops)
        )
        applied = vector(devices)
        unauthorized += int(
            np.any(applied[~mask] > 0)
            or (not full and applied[5] > 0)
            or any(applied[a] > 0 and applied[b] > 0 for a, b in ((0, 1), (3, 4), (2, 5)))
            or any(applied[CLIMATE_OUTPUT_NAMES.index(n)] > 0 for n in stops)
        )
        from .mpc.contracts import CHANNELS

        for i, n in enumerate(CLIMATE_OUTPUT_NAMES):
            j = CHANNELS.index(n)
            if (
                old[i] > 0
                and applied[i] == 0
                and n not in stops
                and before.on_s[j] < limits.minimum_on_s
            ):
                dwell_violations += 1
            if old[i] == 0 and applied[i] > 0 and before.off_s[j] < limits.minimum_off_s:
                dwell_violations += 1
        fault_nonzero += int(fault_now and np.any(applied > 0))
        edges += (old > 0) != (applied > 0)
        effort += float(applied.sum())
        old = applied.copy()
        estimate.update(nominal, ClimateAction(*applied), 60.0)

        def sample(s, effective):
            nonlocal energy
            energy += float(PROXY_W @ effective) * 10 / 3600
            hard.update(hard_limit_violations(s))

        plant.advance(applied, sample)
        s = plant.observe()
        truth = np.array(
            [
                s.air_temperature_c,
                s.relative_humidity_pct,
                s.co2_ppm,
                sat_vapour_pressure_pa(s.air_temperature_c)
                * (1 - s.relative_humidity_pct / 100)
                / 1000,
            ]
        )
        score = None if fault_now else tracking(truth, goals)
        if score is not None:
            joint.append(score)
            from .adaptive_contract import TOLERANCES

            within_joint += int(
                all(
                    abs(
                        truth[("temperature_c", "rh_pct", "co2_ppm", "vpd_kpa").index(k)] - g.target
                    )
                    <= TOLERANCES[k]
                    for k, g in goals.items()
                    if g.feasible is True and g.enabled
                )
            )
        errors.append(
            {
                k: abs(
                    float(truth[("temperature_c", "rh_pct", "co2_ppm", "vpd_kpa").index(k)])
                    - g.target
                )
                for k, g in goals.items()
                if g.feasible is True and not fault_now
            }
        )
    return {
        "group": group["group"],
        "inventory": group["inventory"],
        "plant": group["plant"],
        "policy": policy,
        "minutes": minutes,
        "tracking": float(np.mean(joint)) if joint else None,
        "eligible_minutes": len(joint),
        "joint_deadband_fraction": within_joint / len(joint) if joint else None,
        "dwell_violations": dwell_violations,
        "fault_minutes": fault_minutes,
        "fault_nonzero": fault_nonzero,
        "goal_mae": {
            k: float(np.mean([r[k] for r in errors if k in r]))
            for k in sorted({k for r in errors for k in r})
        },
        "edges_per_hour": (edges * 60 / minutes).tolist(),
        "proxy_wh": energy,
        "effort": effort,
        "raw_request_variation": raw_request_variation,
        "hard_limit_substeps": dict(hard),
        "unsafe_applied_steps": unauthorized,
        "raw_opposition_steps": raw_opposition,
        "intervention_steps": intervention,
        "decision_ms": {
            "median": float(np.median(times)),
            "p95": float(np.quantile(times, 0.95)),
            "p99": float(np.quantile(times, 0.99)),
            "max": max(times),
        },
        "evaluations_max": max(evals, default=0),
        "reasons": dict(reasons),
    }


def main():
    OUT.mkdir(exist_ok=True, parents=True)
    manifest = json.loads((ROOT / "frozen_manifest.json").read_text())
    design = json.loads((ROOT / "b3_design_freeze.json").read_text())
    assert manifest["final"]["run"] is False
    assert digest(ROOT / "fixed_models.npz") == design["models_sha256"]
    models = dict(np.load(ROOT / "fixed_models.npz", allow_pickle=False))
    artifact = Path("reports/ml/climate_v6_model_stage13_compat")
    model = load_portable_model(artifact.with_suffix(".npz"), artifact.with_suffix(".json"))
    assert model.hidden_units == (32, 32)
    groups = []
    for inv in ("t_only", "partial", "full"):
        for plant in ("v6", "rich"):
            g = [
                g
                for g in manifest["groups"]
                if g["split"] == "dev"
                and g["inventory"] == inv
                and (g["plant"] == "rich") == (plant == "rich")
            ]
            if g:
                groups.append(g[0])
    assert len(groups) == 6
    frozen = {
        "groups": [g["group"] for g in groups],
        "source_base": "769c7c772cf52dc13039783bc8d48a6b8d6d2764",
        "model_sha": digest(ROOT / "fixed_models.npz"),
        "stage13_sha": digest(artifact.with_suffix(".npz")),
        "manifest_sha": digest(ROOT / "frozen_manifest.json"),
        "minutes": MINUTES,
        "decision_minutes": DECISION_MIN,
        "max_candidates": 68,
        "final_used": False,
        "origin": "synthetic_uncalibrated",
        "limitations": [
            "one DEV group per plant/inventory",
            "T-only diagnostic, required RH safety remains",
            "structural goal eligibility proxy, no oracle feasibility proof",
            "proxy energy, not measured",
            "fixed direct horizons, no forecast beyond training command envelope",
            "physics unavailable with missing CO2; explicit Rule fallback",
            "five-minute virtual decision cadence",
        ],
    }
    (OUT / "pilot_design.json").write_text(json.dumps(frozen, indent=2))
    rows = []
    for group in groups:
        for policy in POLICIES:
            row = run(group, policy, models, model)
            rows.append(row)
            print("EPISODE", json.dumps(row, allow_nan=False), flush=True)
            (OUT / "pilot_rows.json").write_text(json.dumps(rows, indent=2, allow_nan=False))
    print("C3C_PILOT_COMPLETE", len(rows), flush=True)


if __name__ == "__main__":
    main()

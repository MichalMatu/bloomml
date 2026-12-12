"""C3c offline-only six-role constant-action receding-horizon search.

Reuse frozen C3b forecast and virtual MPC device transition; no runtime I/O.
Historical eight-channel MPC cost is deliberately not reused (different goals).
"""

from __future__ import annotations

import time
from dataclasses import dataclass
from itertools import product

import numpy as np

from .adaptive_contract import TOLERANCES, Goal
from .adaptive_predictive import (
    FEATURES,
    OUTPUT_SCALE,
    caps_mask,
    decode_state,
    encode_state,
    features,
    nominal_predictions,
)
from .climate_simulator import CLIMATE_OUTPUT_NAMES
from .mpc.contracts import Command, MPCConfig
from .mpc.devices import DeviceLimits, DeviceState, transition

HORIZONS = (1, 5, 15)
KEYS = ("temperature_c", "rh_pct", "co2_ppm", "vpd_kpa")
# C3b identification range; no claim of calibrated watts.
PILOT_MAX = np.array([0.24, 0.24, 0.24, 0.24, 0.24, 0.025])
PROXY_W = np.array([150.0, 150.0, 35.0, 40.0, 70.0, 25.0])
CONFIG = MPCConfig(
    step_s=60.0,
    horizon_steps=3,
    beam_width=1,
    max_evaluations=68,
    time_limit_s=2.0,
    energy_weight=0.02,
    switching_weight=0.025,
)


def command(values):
    return Command(**dict(zip(CLIMATE_OUTPUT_NAMES, map(float, values), strict=True)))


def vector(devices):
    return np.array([getattr(devices.applied, n) for n in CLIMATE_OUTPUT_NAMES])


def fixed_forecast(raw, action, previous, inventory, models):
    x = features(raw, action, previous, caps_mask(inventory))
    y = encode_state(raw)
    out = {}
    for h in HORIZONS:
        w = np.asarray(models[f"{inventory}_{h}"])
        if w.shape != (FEATURES, 3) or not np.isfinite(w).all():
            raise ValueError("invalid frozen ridge")
        z = y + x @ w * OUTPUT_SCALE
        out[h] = decode_state(z)
        # Clipping must not hide an out-of-domain candidate.
        if not np.isfinite(z[0]) or not -30 <= z[0] <= 70:
            raise ValueError("invalid forecast temperature")
        if np.isfinite(z[2]) and not 0 <= z[2] <= 10000:
            raise ValueError("invalid forecast co2")
    return out


def tracking(prediction, goals):
    terms, weights = [], []
    if all(k in goals and goals[k].enabled for k in ("rh_pct", "vpd_kpa")):
        raise ValueError("RH xor VPD")
    for key, goal in goals.items():
        if key not in TOLERANCES:
            raise ValueError("unknown goal")
        if not goal.enabled or goal.feasible is not True:
            continue
        v = float(prediction[KEYS.index(key)])
        if not np.isfinite(v):
            return None
        terms.append(((v - goal.target) / TOLERANCES[key]) ** 2)
        weights.append(goal.weight)
    return float(np.average(terms, weights=weights)) if weights else None


def admissible(pred, raw):
    # Reject predicted hard-limit excursions rather than assigning a soft penalty.
    for i, lo, hi in ((0, 8.0, 42.0), (1, 0.0, 95.0), (2, 0.0, 1800.0)):
        if np.isfinite(raw[i]) and (not np.isfinite(pred[i]) or not lo <= pred[i] <= hi):
            return False
    return True


def candidates(previous, rule, mask):
    ceiling = PILOT_MAX * mask
    seen = set()
    for a in (
        np.zeros(6),
        np.clip(previous, 0.0, ceiling),
        np.clip(rule, 0.0, ceiling),
        *(ceiling * bits for bits in product((0.0, 1.0), repeat=6)),
    ):
        k = tuple(map(float, a))
        if k not in seen:
            seen.add(k)
            yield a


@dataclass(frozen=True)
class SearchResult:
    request: tuple[float, ...]
    status: str
    evaluations: int
    score: float | None
    elapsed_ms: float


def choose(
    raw,
    goals: dict[str, Goal],
    inventory,
    devices: DeviceState,
    rule,
    forecast,
    project,
    cfg=CONFIG,
    limits=DeviceLimits(),
):
    """project(a) applies existing v6 gates and returns safe six-role request.

    Device transition adds shared MPC dwell/slew/interlocks; forecast sees only
    measured/masked origin and prior known command. No twin hidden state.
    Fallback is existing Rule (caller applies the same gates).
    """
    start = time.perf_counter()
    old = vector(devices)
    mask = caps_mask(inventory)
    evaluations = 0
    best = None

    def result(a, status, score=None):
        return SearchResult(
            tuple(map(float, a)), status, evaluations, score, (time.perf_counter() - start) * 1000.0
        )

    if not np.isfinite(raw[:2]).all():
        return result(rule, "required_sensor_fallback")
    if tracking(decode_state(encode_state(raw)), goals) is None:
        return result(rule, "no_eligible_goal_fallback")
    for desired in candidates(old, rule, mask):
        if evaluations >= cfg.max_evaluations:
            break
        if time.perf_counter() - start >= cfg.time_limit_s:
            return result(rule, "timeout_fallback")
        safe = np.asarray(project(desired), float)
        if (
            safe.shape != (6,)
            or not np.isfinite(safe).all()
            or np.any(safe < 0)
            or np.any(safe > 1)
        ):
            return result(rule, "projection_fallback")
        if not np.allclose(safe, desired, rtol=0.0, atol=1e-12):
            continue
        nxt, _ = transition(devices, command(safe), cfg.step_s, limits)
        applied = vector(nxt)
        if np.any(applied > PILOT_MAX * mask + 1e-12):
            continue
        # Constant applied action model; do not score a held/rejected proposal as executed.
        if not np.allclose(applied, safe, rtol=0.0, atol=1e-12):
            continue
        evaluations += 1
        try:
            predictions = forecast(raw, applied, old, inventory)
            if set(predictions) != set(HORIZONS):
                continue
            if any(not admissible(p, raw) for p in predictions.values()):
                continue
            terms = [tracking(predictions[h], goals) for h in HORIZONS]
        except (ValueError, FloatingPointError, OverflowError, ZeroDivisionError):
            continue
        if any(t is None or not np.isfinite(t) for t in terms):
            continue
        score = float(
            np.mean(terms)
            + cfg.energy_weight * (PROXY_W @ applied / 100.0)
            + cfg.switching_weight * np.count_nonzero((old > 0) != (applied > 0))
        )
        if best is None or score < best[0]:
            best = (score, desired.copy())
    if time.perf_counter() - start >= cfg.time_limit_s:
        return result(rule, "timeout_fallback")
    if best is None:
        return result(rule, "no_feasible_candidate_fallback")
    return result(best[1], "bounded_search", best[0])


def physics_forecast(raw, action, previous, inventory):
    return nominal_predictions(raw, action, previous, inventory, HORIZONS)

from dataclasses import replace

import numpy as np

from tools.ml.adaptive_contract import Goal
from tools.ml.adaptive_predictive import FEATURES
from tools.ml.c3c_joint_search import (
    CONFIG,
    HORIZONS,
    candidates,
    choose,
    fixed_forecast,
    tracking,
)
from tools.ml.mpc.devices import DeviceState

RAW = np.array([25.0, 60.0, 700.0, 20.0, 50.0, 0.2])
GOALS = {"temperature_c": Goal(24.0, feasible=True), "rh_pct": Goal(55.0, feasible=True)}
ZERO = np.zeros(6)


def forecast(raw, a, p, inv):
    return {h: np.array([25 - 5 * a[2], 60 - 25 * a[2], 700.0, 1.0]) for h in HORIZONS}


def test_joint_search_and_bound():
    d = choose(RAW, GOALS, "full", DeviceState(), ZERO, forecast, lambda a: a)
    assert d.status == "bounded_search" and d.request[2] == 0.24
    assert 0 < d.evaluations <= 68
    assert d.request[5] <= 0.025


def test_missing_required_sensor_fallback():
    raw = RAW.copy()
    raw[1] = np.nan
    d = choose(raw, GOALS, "t_only", DeviceState(), ZERO, forecast, lambda a: a)
    assert d.status == "required_sensor_fallback" and d.evaluations == 0


def test_unsafe_prediction_rejected():
    def bad(*args):
        return {h: np.array([45.0, 60.0, 700.0, 1.0]) for h in HORIZONS}

    d = choose(RAW, GOALS, "full", DeviceState(), ZERO, bad, lambda a: a)
    assert d.status == "no_feasible_candidate_fallback"


def test_no_goal_and_missing_prediction():
    assert tracking(np.array([25.0, 60.0, 700.0, 1.0]), {}) is None
    assert tracking(np.array([25.0, np.nan, 700.0, 1.0]), GOALS) is None
    assert choose(RAW, {}, "full", DeviceState(), ZERO, forecast, lambda a: a).evaluations == 0


def test_frozen_forecast_shape():
    models = {f"full_{h}": np.zeros((FEATURES, 3)) for h in HORIZONS}
    for v in fixed_forecast(RAW, ZERO, ZERO, "full", models).values():
        assert np.allclose(v[:3], RAW[:3])


def test_projected_and_unavailable_candidates():
    assert len(list(candidates(ZERO, ZERO, np.array([0, 0, 1, 0, 0, 0])))) == 2
    d = choose(RAW, GOALS, "partial", DeviceState(), ZERO, forecast, lambda a: np.zeros(6))
    assert d.status == "bounded_search" and not any(d.request)
    d = choose(
        RAW,
        GOALS,
        "full",
        DeviceState(),
        ZERO,
        forecast,
        lambda a: a,
        cfg=replace(CONFIG, max_evaluations=1),
    )
    assert d.evaluations == 1

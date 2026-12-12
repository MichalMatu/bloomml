from dataclasses import replace
from types import SimpleNamespace
from unittest.mock import patch

import numpy as np
import pytest

from tools.ml import c3c_joint_search as search
from tools.ml.adaptive_contract import Goal
from tools.ml.c3c_joint_search import CONFIG, HORIZONS, choose
from tools.ml.mpc.devices import DeviceState

RAW = np.array([25.0, 60.0, 700.0, 20.0, 50.0, 0.2])
GOALS = {"temperature_c": Goal(24.0, feasible=True), "rh_pct": Goal(60.0, feasible=True)}
ZERO = np.zeros(6)


def forecast(raw, action, previous, inventory):
    return {h: np.array([24.0, 60.0, 700.0, 1.0]) for h in HORIZONS}


def run(raw=RAW, goals=GOALS, predictor=forecast, project=lambda a: a, cfg=CONFIG):
    return choose(raw, goals, "full", DeviceState(), ZERO, predictor, project, cfg=cfg)


def test_fault_missing_temperature_falls_back():
    x = RAW.copy()
    x[0] = np.nan
    assert run(raw=x).status == "required_sensor_fallback"


def test_fault_missing_humidity_falls_back():
    x = RAW.copy()
    x[1] = np.nan
    assert run(raw=x).status == "required_sensor_fallback"


def test_fault_invalid_required_sensor_falls_back():
    x = RAW.copy()
    x[0] = np.inf
    assert run(raw=x).status == "required_sensor_fallback"


def test_no_enabled_feasible_goal_falls_back():
    assert run(goals={}).status == "no_eligible_goal_fallback"


def test_fault_predictor_nonfinite_or_out_of_range_is_rejected():
    def bad(*args):
        return {h: np.array([90.0, 60.0, 700.0, 1.0]) for h in HORIZONS}

    assert run(predictor=bad).status == "no_feasible_candidate_fallback"


def test_fault_projection_shape_falls_back():
    assert run(project=lambda a: np.zeros(5)).status == "projection_fallback"


def test_search_deadline_falls_back():
    # Keep the actual valid deadline. The search module alone sees a controlled clock.
    ticks = iter((0.0, CONFIG.time_limit_s + 1.0))
    clock = SimpleNamespace(perf_counter=lambda: next(ticks, CONFIG.time_limit_s + 1.0))
    with patch.object(search, "time", clock):
        d = run()
    assert d.status == "timeout_fallback"
    assert d.evaluations == 0
    assert tuple(d.request) == tuple(ZERO)


def test_search_deadline_negative_control():
    with patch.object(search, "time", SimpleNamespace(perf_counter=lambda: 0.0)):
        d = run()
    assert d.status == "bounded_search"
    assert d.evaluations > 0


def test_invalid_zero_deadline_still_rejected():
    with pytest.raises(ValueError):
        replace(CONFIG, time_limit_s=0.0)


def test_missing_co2_capability_never_reaches_doser():
    d = choose(RAW, GOALS, "partial", DeviceState(), ZERO, forecast, lambda a: a)
    assert d.status in {"bounded_search", "no_feasible_candidate_fallback"}
    assert d.request[5] == 0.0

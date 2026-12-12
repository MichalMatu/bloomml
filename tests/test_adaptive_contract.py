from dataclasses import replace

import pytest

from tools.ml.adaptive_contract import (
    Goal,
    GoalMetrics,
    Observation,
    Reading,
    Transition,
    goal_terms,
)


def obs(t=1000, missing=False):
    return Observation(
        "box",
        "profile",
        "boot",
        t,
        "synthetic_uncalibrated",
        tuple(
            Reading(v if not (missing and i == 1) else None, str(i), t, str(t))
            for i, v in enumerate((24.0, 60.0, 700.0, 20.0, 50.0))
        ),
        ("heater", None, "fan", "humidifier", None, None),
        0.0,
    )


def test_optional_goals():
    terms, cost = goal_terms(
        obs(missing=True),
        {
            "temperature_c": Goal(25, feasible=True),
            "rh_pct": Goal(60, feasible=True),
            "co2_ppm": Goal(900, enabled=False),
        },
    )
    assert cost == 1 and terms["rh_pct"]["status"] == "unknown"
    assert terms["co2_ppm"]["status"] == "disabled"
    assert goal_terms(obs(), {})[1] is None
    with pytest.raises(ValueError):
        goal_terms(obs(), {"rh_pct": Goal(60), "vpd_kpa": Goal(1)})


def test_denominators():
    m = GoalMetrics()
    m.add(obs(), {"temperature_c": Goal(25, feasible=True)}, 10)
    m.add(obs(), {}, 30)
    r = m.report()
    assert r["tracking_cost"] == 1 and r["eligible_seconds"] == 10
    assert r["goals"]["rh_pct"]["mae"] is None
    assert r["goals"]["temperature_c"]["seconds"] == {"eligible": 10, "disabled": 30}


def test_truth_and_duplicate():
    a, b = obs(), obs(2000)
    z = (0.0,) * 6
    assert Transition(a, b, z, z, "simulation").eligible(0)
    assert not Transition(a, b, z, (None,) * 6, "unknown").eligible(0)
    with pytest.raises(ValueError):
        Transition(a, b, z, z, "unknown")
    with pytest.raises(ValueError):
        Transition(a, replace(b, boot_id="new"), z, z, "simulation")
    same = replace(b, readings=a.readings)
    assert not Transition(a, same, z, z, "simulation").eligible(0)
    with pytest.raises(ValueError):
        Transition(a, b, z, (0.0, 1.0, 0.0, 0.0, 0.0, 0.0), "simulation")


def test_stale_and_nonfinite():
    a = obs()
    b = replace(a, time_ms=40_000)
    assert all(v is None for v in b.values())
    readings = list(a.readings)
    readings[0] = replace(readings[0], value=float("nan"))
    assert replace(a, readings=tuple(readings)).values()[0] is None

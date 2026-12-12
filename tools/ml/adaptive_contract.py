"""Research-only v2 observation and goal contract. Never grants output authority."""

from __future__ import annotations

import math
from dataclasses import dataclass
from typing import Literal

from .climate_simulator import CLIMATE_OUTPUT_NAMES
from .physics.psychrometrics import sat_vapour_pressure_pa

SIGNALS = ("temperature_c", "rh_pct", "co2_ppm", "outside_temperature_c", "outside_rh_pct")
TOLERANCES = {"temperature_c": 1.0, "rh_pct": 5.0, "vpd_kpa": 0.15, "co2_ppm": 100.0}
RANGES = ((-30.0, 70.0), (0.0, 100.0), (0.0, 10000.0), (-40.0, 70.0), (0.0, 100.0))
Origin = Literal[
    "own_measured", "external_measured", "synthetic_uncalibrated", "synthetic_calibrated"
]


@dataclass(frozen=True)
class Reading:
    value: float | None
    source_id: str
    observed_ms: int
    sample_id: str
    valid: bool = True

    def usable(self, at_ms: int, max_age_ms: int, bounds: tuple[float, float]) -> bool:
        return (
            self.valid
            and self.value is not None
            and bool(self.source_id)
            and bool(self.sample_id)
            and math.isfinite(self.value)
            and bounds[0] <= self.value <= bounds[1]
            and 0 <= at_ms - self.observed_ms <= max_age_ms
        )


@dataclass(frozen=True)
class Observation:
    installation_id: str
    profile_id: str
    boot_id: str
    time_ms: int
    origin: Origin
    readings: tuple[Reading, ...]
    endpoints: tuple[str | None, ...]
    light: float | None

    def __post_init__(self):
        if not all((self.installation_id, self.profile_id, self.boot_id)):
            raise ValueError("missing observation identity")
        if type(self.time_ms) is not int or self.time_ms < 0:
            raise ValueError("invalid time")
        if self.origin not in (
            "own_measured",
            "external_measured",
            "synthetic_uncalibrated",
            "synthetic_calibrated",
        ):
            raise ValueError("invalid origin")
        if len(self.readings) != len(SIGNALS) or len(self.endpoints) != len(CLIMATE_OUTPUT_NAMES):
            raise ValueError("wrong channel shape")
        if self.light is not None and (not math.isfinite(self.light) or not 0 <= self.light <= 1):
            raise ValueError("invalid light")

    def values(self, max_age_ms=30_000):
        return tuple(
            r.value if r.usable(self.time_ms, max_age_ms, b) else None
            for r, b in zip(self.readings, RANGES, strict=True)
        )

    def identity(self):
        return (
            self.installation_id,
            self.profile_id,
            self.boot_id,
            self.origin,
            self.endpoints,
            tuple(r.source_id for r in self.readings),
        )


@dataclass(frozen=True)
class Transition:
    before: Observation
    after: Observation
    requested: tuple[float | None, ...]
    observed: tuple[float | None, ...]
    execution: Literal["independent", "simulation", "unknown"]
    max_age_ms: int = 30_000

    def __post_init__(self):
        if (
            self.before.identity() != self.after.identity()
            or self.after.time_ms <= self.before.time_ms
        ):
            raise ValueError("identity or time discontinuity")
        if self.execution not in ("independent", "simulation", "unknown"):
            raise ValueError("invalid evidence")
        if self.execution == "simulation" and not self.before.origin.startswith("synthetic"):
            raise ValueError("simulation is not measured execution")
        if self.execution == "independent" and self.before.origin.startswith("synthetic"):
            raise ValueError("synthetic is not independent physical evidence")
        for actions in (self.requested, self.observed):
            if len(actions) != len(CLIMATE_OUTPUT_NAMES):
                raise ValueError("action shape")
            for endpoint, value in zip(self.before.endpoints, actions, strict=True):
                if value is not None and (
                    not math.isfinite(value)
                    or not 0 <= value <= 1
                    or (endpoint is None and value != 0)
                ):
                    raise ValueError("invalid or unavailable action")
        if self.execution == "unknown" and any(v is not None for v in self.observed):
            raise ValueError("unknown execution cannot have observed values")

    @property
    def dt_s(self):
        return (self.after.time_ms - self.before.time_ms) / 1000

    def eligible(self, channel: int):
        a, b = self.before.readings[channel], self.after.readings[channel]
        return (
            self.execution != "unknown"
            and all(v is not None for v in self.observed)
            and a.sample_id != b.sample_id
            and b.observed_ms > a.observed_ms
            and self.before.values(self.max_age_ms)[channel] is not None
            and self.after.values(self.max_age_ms)[channel] is not None
        )


@dataclass(frozen=True)
class Goal:
    target: float
    enabled: bool = True
    feasible: bool | None = None
    weight: float = 1.0

    def __post_init__(self):
        if not math.isfinite(self.target) or not math.isfinite(self.weight) or self.weight <= 0:
            raise ValueError("invalid goal")


def goal_terms(observation: Observation, goals: dict[str, Goal], max_age_ms=30_000):
    if set(goals) - set(TOLERANCES):
        raise ValueError("unknown goal")
    if all(k in goals and goals[k].enabled for k in ("rh_pct", "vpd_kpa")):
        raise ValueError("RH xor VPD")
    t, rh, c, _, _ = observation.values(max_age_ms)
    vpd = None if t is None or rh is None else sat_vapour_pressure_pa(t) * (1 - rh / 100) / 1000
    values = {"temperature_c": t, "rh_pct": rh, "vpd_kpa": vpd, "co2_ppm": c}
    terms = {}
    for name, g in goals.items():
        value = values[name]
        status = (
            "disabled"
            if not g.enabled
            else "unknown"
            if value is None
            else "infeasible"
            if g.feasible is False
            else "conditional"
            if g.feasible is None
            else "eligible"
        )
        error = value - g.target if status == "eligible" else None
        terms[name] = {
            "status": status,
            "error": error,
            "weight": g.weight,
            "tolerance": TOLERANCES[name],
        }
    eligible = [x for x in terms.values() if x["status"] == "eligible"]
    cost = (
        sum(x["weight"] * (x["error"] / x["tolerance"]) ** 2 for x in eligible)
        / sum(x["weight"] for x in eligible)
        if eligible
        else None
    )
    return terms, cost


class GoalMetrics:
    """Elapsed-time weighted, with explicit denominators and missing-goal status."""

    def __init__(self):
        self.rows = []

    def add(self, observation, goals, dt_s):
        if not math.isfinite(dt_s) or dt_s <= 0:
            raise ValueError("invalid dt")
        terms, cost = goal_terms(observation, goals)
        self.rows.append((dt_s, terms, cost))

    def report(self):
        eligible = [(dt, cost) for dt, _, cost in self.rows if cost is not None]
        seconds = sum(dt for dt, _ in eligible)
        result = {
            "tracking_cost": sum(dt * c for dt, c in eligible) / seconds if seconds else None,
            "eligible_seconds": seconds,
            "goals": {},
        }
        for name in TOLERANCES:
            durations = {}
            errors = []
            for dt, terms, _ in self.rows:
                term = terms.get(name, {"status": "disabled", "error": None})
                status = term["status"]
                durations[status] = durations.get(status, 0) + dt
                if term["error"] is not None:
                    errors.append((dt, term["error"]))
            n = sum(dt for dt, _ in errors)
            result["goals"][name] = {
                "seconds": durations,
                "mae": sum(dt * abs(e) for dt, e in errors) / n if n else None,
                "rmse": math.sqrt(sum(dt * e * e for dt, e in errors) / n) if n else None,
                "bias": sum(dt * e for dt, e in errors) / n if n else None,
                "within_deadband": sum(dt for dt, e in errors if abs(e) <= TOLERANCES[name]) / n
                if n
                else None,
            }
        return result

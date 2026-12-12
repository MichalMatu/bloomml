"""Offline bounded direct-horizon dynamics; never a control policy."""

from __future__ import annotations

import hashlib
import json

import numpy as np

from .adaptive_contract import Transition
from .physics.psychrometrics import sat_absolute_humidity_g_m3, sat_vapour_pressure_pa

SCALE = np.array([4.0, 4.0, 400.0])
HORIZONS = (1, 5, 15, 60)
N = 22


def state(values):
    t, r, c, ot, orr = values
    return np.array(
        [
            t / 4 if t is not None else np.nan,
            sat_absolute_humidity_g_m3(t) * r / 400 if t is not None and r is not None else np.nan,
            c / 400 if c is not None else np.nan,
        ]
    )


def features(values, action, previous, light):
    t, r, c, ot, orr = values
    z = state(values)
    outside = state((ot, orr, None, None, None))
    d = np.nan_to_num(outside[:2] - z[:2])
    return np.r_[
        1.0,
        np.nan_to_num(z),
        d,
        float(light or 0),
        np.isfinite(z).astype(float),
        np.isfinite(outside[:2]).astype(float),
        action,
        previous[:4],
    ]


def physical(z):
    t, a, c = z * SCALE
    rh = (
        np.clip(a / max(sat_absolute_humidity_g_m3(t), 1e-6) * 100, 0, 100)
        if np.isfinite(t) and np.isfinite(a)
        else np.nan
    )
    return np.array(
        [t, rh, c, sat_vapour_pressure_pa(t) * (1 - rh / 100) / 1000 if np.isfinite(rh) else np.nan]
    )


def predict(theta, x, z):
    p = z + x @ theta
    p = np.clip(p, [-30 / 4, 0, 0], [70 / 4, 20, 25])
    return physical(p)


class Learner:
    """Candidate RLS with a disjoint chronological validation window and LKG."""

    def __init__(self, prior, identity, forgetting=0.995, bound=4.0):
        self.prior = np.array(prior, float)
        if self.prior.shape != (N, 3) or not np.isfinite(self.prior).all():
            raise ValueError("invalid prior")
        self.theta = self.prior.copy()
        self.lkg = self.prior.copy()
        self.p = np.tile(np.eye(N)[None, :, :], (3, 1, 1))
        self.gram = np.zeros((3, N, N))
        self.count = np.zeros(3, int)
        self.blocks = [set() for _ in range(3)]
        self.last = np.full(3, -1)
        self.identity = identity
        self.forgetting = forgetting
        self.bound = bound
        self.score = np.zeros(3)
        self.validation = []
        self.ref = None
        self.bad = 0
        self.drift_events = []
        self.promotions = 0
        self.last_time = -1
        self.seen = set()

    def update(self, x, y, eligible, minute, block, identity):
        if identity != self.identity or minute <= self.last_time:
            return False
        self.last_time = minute
        eligible = np.asarray(eligible, bool) & np.isfinite(y)
        if not np.isfinite(x).all() or not eligible.any():
            return False
        # First 30 observations in each hour fit candidate; last 30 validate it.
        if minute % 60 < 30:
            for j in np.flatnonzero(eligible):
                p = self.p[j]
                q = p @ x
                k = q / (self.forgetting + x @ q)
                self.theta[:, j] = np.clip(
                    self.theta[:, j] + k * (y[j] - x @ self.theta[:, j]), -self.bound, self.bound
                )
                p = (p - np.outer(k, q)) / self.forgetting
                self.p[j] = (p + p.T) / 2
                self.gram[j] += np.outer(x, x)
                self.count[j] += 1
                self.blocks[j].add(block)
                self.last[j] = minute
        else:
            e = np.where(eligible, np.abs(y - x @ self.theta), np.nan)
            base = np.where(eligible, np.abs(y - x @ self.lkg), np.nan)
            self.validation.append((e, base))
            if minute % 60 == 59:
                self.validate(minute)
        return True

    def validate(self, minute):
        if not self.validation:
            return
        a, b = np.array(self.validation).transpose(1, 0, 2)
        self.validation = []
        if len(a) < 30:
            return
        valid = np.isfinite(a) & np.isfinite(b)
        aa = np.divide(
            np.nansum(a, axis=0), valid.sum(0), out=np.full(3, np.nan), where=valid.sum(0) > 0
        )
        bb = np.divide(
            np.nansum(b, axis=0), valid.sum(0), out=np.full(3, np.nan), where=valid.sum(0) > 0
        )
        for j in range(3):
            if valid[:, j].sum() < 30:
                self.score[j] = 0
                continue
            # Ignore structurally unused columns, not collinearity among active columns.
            g = self.gram[j]
            active = np.diag(g) > 1e-10
            if not active.any():
                continue
            g = g[np.ix_(active, active)]
            scale = np.sqrt(np.diag(g))
            cond = np.linalg.cond(g / np.outer(scale, scale))
            diversity = 0.0 if not np.isfinite(cond) else min(1.0, 1e4 / max(cond, 1.0))
            skill = min(1.0, max(0.0, (bb[j] - aa[j]) / max(bb[j], 1e-9) / 0.1))
            self.score[j] = min(
                1.0,
                self.count[j] / 100,
                len(self.blocks[j]) / 3,
                max(0.0, 1 - (minute - self.last[j]) / 180),
                diversity,
                skill,
            )
            # Interval quality has not been independently calibrated: confidence
            # cannot authorize promotion until that evidence is supplied.
            self.score[j] = min(self.score[j], 0.79)
        residual = float(np.nanmean(bb))
        if self.ref is None:
            self.ref = residual
        elif residual > 1.3 * max(self.ref, 1e-8):
            self.bad += 1
            if self.bad >= 3:
                self.drift_events.append(minute)
                self.p = np.tile(np.eye(N)[None, :, :], (3, 1, 1))
                self.theta = self.lkg.copy()
                self.score[:] = 0
                self.bad = 0
                self.ref = residual
        else:
            self.bad = 0

    def ingest(self, tr: Transition, x, y, minute, block):
        if tr.dt_s != 60:
            return False
        keys = tuple((r.source_id, r.sample_id) for r in tr.after.readings[:3])
        eligibility = np.array([tr.eligible(i) and keys[i] not in self.seen for i in range(3)])
        eligibility[1] &= eligibility[0]
        if tr.before.identity() != self.identity:
            return False
        accepted = self.update(x, y, eligibility, minute, block, tr.before.identity())
        if accepted:
            self.seen.update(k for k, ok in zip(keys, eligibility) if ok)
        return accepted

    def snapshot(self):
        payload = json.dumps(
            {"version": 1, "identity": self.identity, "lkg": self.lkg.tolist()},
            sort_keys=True,
            allow_nan=False,
        )
        return {"payload": payload, "sha256": hashlib.sha256(payload.encode()).hexdigest()}

    @classmethod
    def restore(cls, blob, identity):
        if hashlib.sha256(blob["payload"].encode()).hexdigest() != blob["sha256"]:
            raise ValueError("corrupt state")
        obj = json.loads(blob["payload"])
        if obj["version"] != 1 or json.dumps(obj["identity"]) != json.dumps(identity):
            raise ValueError("identity/version mismatch")
        return cls(obj["lkg"], identity)

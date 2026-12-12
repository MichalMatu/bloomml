"""Atomic research checkpoint for the current channel-specific Reduced learner."""

import hashlib
import json
import os
import tempfile
from pathlib import Path

import numpy as np

from .adaptive_predictive import HORIZONS, INVENTORIES
from .adaptive_reduced import Reduced, basis


def encode(m):
    payload = {
        "version": 1,
        "identity": list(m.identity),
        "inventory": m.inv,
        "horizon": m.h,
        "basis": [list(basis(m.inv, j)) for j in range(3)],
        "prior": [w.tolist() for w in m.prior],
        "candidate": [w.tolist() for w in m.w],
        "p": [w.tolist() for w in m.p],
        "gram": [w.tolist() for w in m.gram],
        "count": m.count.tolist(),
        "blocks": [sorted(b) for b in m.blocks],
        "last": m.last,
    }
    s = json.dumps(payload, sort_keys=True, allow_nan=False, separators=(",", ":"))
    return {"payload": s, "sha256": hashlib.sha256(s.encode()).hexdigest()}


def decode(blob, identity, inv, h, minimum_last=-1):
    if (
        not isinstance(blob, dict)
        or hashlib.sha256(blob["payload"].encode()).hexdigest() != blob["sha256"]
    ):
        raise ValueError("checksum")
    v = json.loads(blob["payload"])
    if (
        v["version"] != 1
        or tuple(v["identity"]) != tuple(identity)
        or v["inventory"] != inv
        or v["horizon"] != h
        or inv not in INVENTORIES
        or h not in HORIZONS
    ):
        raise ValueError("identity/version")
    if v["basis"] != [list(basis(inv, j)) for j in range(3)]:
        raise ValueError("basis")
    if type(v["last"]) is not int or v["last"] < minimum_last or v["last"] < -1:
        raise ValueError("clock rollback")
    m = Reduced(v["prior"], identity, inv, h)
    for field in ("candidate", "p", "gram"):
        if len(v[field]) != 3:
            raise ValueError("shape")
    for j, w in enumerate(m.prior):
        n = len(w)
        c = np.array(v["candidate"][j], float)
        p = np.array(v["p"][j], float).reshape((n, n))
        g = np.array(v["gram"][j], float).reshape((n, n))
        if (
            c.shape != (n,)
            or not all(np.isfinite(a).all() for a in (c, p, g))
            or np.any(abs(c) > 4)
        ):
            raise ValueError("numeric state")
        if n and (
            not np.allclose(p, p.T)
            or not np.allclose(g, g.T)
            or np.linalg.eigvalsh(p).min() <= 0
            or np.linalg.eigvalsh(g).min() < -1e-8
        ):
            raise ValueError("covariance")
        m.w[j] = c
        m.p[j] = p
        m.gram[j] = g
    if len(v["count"]) != 3 or len(v["blocks"]) != 3:
        raise ValueError("evidence shape")
    for j, (count, blocks) in enumerate(zip(v["count"], v["blocks"])):
        if (
            type(count) is not int
            or count < 0
            or count > max(0, v["last"] + 1)
            or len(set(blocks)) != len(blocks)
            or len(blocks) > count
            or any(type(b) is not int or b < 0 for b in blocks)
        ):
            raise ValueError("evidence")
        if not len(m.prior[j]) and count:
            raise ValueError("unobserved channel")
    m.count = np.asarray(v["count"], int)
    m.blocks = [set(b) for b in v["blocks"]]
    m.last = v["last"]
    return m


def save(path, m):
    path = Path(path)
    blob = encode(m)
    decode(blob, m.identity, m.inv, m.h)
    temp = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w", dir=path.parent, delete=False, prefix="." + path.name + "."
        ) as f:
            temp = Path(f.name)
            json.dump(blob, f, allow_nan=False)
            f.flush()
            os.fsync(f.fileno())
        decode(json.loads(temp.read_text()), m.identity, m.inv, m.h)
        os.replace(temp, path)
        temp = None
        fd = os.open(path.parent, os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)
    finally:
        if temp is not None:
            temp.unlink(missing_ok=True)


def load(path, fallback, minimum_last=-1):
    try:
        m = decode(
            json.loads(Path(path).read_text()),
            fallback.identity,
            fallback.inv,
            fallback.h,
            minimum_last,
        )
        if any(not np.array_equal(a, b) for a, b in zip(m.prior, fallback.prior)):
            raise ValueError("LKG mismatch")
        return m, True
    except (
        OSError,
        ValueError,
        TypeError,
        KeyError,
        OverflowError,
        AttributeError,
        np.linalg.LinAlgError,
    ):
        return fallback, False

"""Research-only last-known-good persistence; no live controller integration."""

import json
import os
import tempfile
from pathlib import Path

import numpy as np

from .adaptive_predictor import Learner


def _validate(blob, identity):
    restored = Learner.restore(blob, identity)
    if np.max(np.abs(restored.lkg)) > restored.bound:
        raise ValueError("coefficient outside bound")
    return restored


def save_lkg(path, learner):
    path = Path(path)
    blob = learner.snapshot()
    _validate(blob, learner.identity)
    tmp = None
    try:
        with tempfile.NamedTemporaryFile(
            mode="w", encoding="utf-8", dir=path.parent, prefix="." + path.name + ".", delete=False
        ) as f:
            tmp = Path(f.name)
            json.dump(blob, f, allow_nan=False, sort_keys=True)
            f.flush()
            os.fsync(f.fileno())
        _validate(json.loads(tmp.read_text()), learner.identity)
        os.replace(tmp, path)
        tmp = None
        fd = os.open(path.parent, os.O_RDONLY)
        try:
            os.fsync(fd)
        finally:
            os.close(fd)
    finally:
        if tmp is not None:
            tmp.unlink(missing_ok=True)


def load_lkg(path, identity, fallback):
    """Corruption, version/identity mismatch or missing file retains caller LKG."""
    if json.dumps(fallback.identity) != json.dumps(identity):
        raise ValueError("fallback identity mismatch")
    try:
        return _validate(json.loads(Path(path).read_text()), identity), True
    except (OSError, ValueError, TypeError, KeyError, OverflowError):
        return fallback, False

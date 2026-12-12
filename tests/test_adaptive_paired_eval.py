import numpy as np

from tools.ml.adaptive_paired_eval import Candidate, allowed_fit
from tools.ml.adaptive_predictive import FEATURES


def test_delayed_and_duplicate():
    c = Candidate(np.zeros((FEATURES, 3)))
    x = np.ones(FEATURES)
    assert not c.learn(x, np.ones(3), 1, 1, 0)
    assert c.learn(x, np.array([1.0, np.nan, np.nan]), 0, 1, 0)
    assert not c.learn(x, np.ones(3), 0, 1, 0)
    assert c.count.tolist() == [1, 0, 0]
    assert np.all(c.prior == 0) and np.isfinite(c.w).all()


def test_nonoverlap_and_holdout():
    assert [t for t in range(60) if allowed_fit(t, 15)] == [0, 15]
    assert not any(allowed_fit(t, 60) for t in range(60))


def test_drift_requires_three_windows():
    c = Candidate(np.zeros((FEATURES, 3)))
    c.validate([1.0] * 30, 60)
    c.validate([2.0] * 30, 120)
    c.validate([2.0] * 30, 180)
    assert c.events == []
    c.validate([2.0] * 30, 240)
    assert c.events == [240]
    assert c.evidence()[0]["promoted"] is False

import numpy as np
import pytest

from tools.ml.adaptive_predictor import Learner, N, features


def test_feature_missing_mask():
    x = features((24, None, None, None, None), np.zeros(6), np.zeros(6), 0)
    assert x.shape == (N,) and np.isfinite(x).all()


def test_identity_and_duplicate():
    learner_instance = Learner(np.zeros((N, 3)), ("identity",))
    x = np.ones(N)
    y = np.array([0.1, 0.2, 0.3])
    assert not learner_instance.update(x, y, [True] * 3, 0, 0, ("other",))
    assert learner_instance.update(x, y, [True, False, False], 0, 0, ("identity",))
    assert not learner_instance.update(x, y, [True] * 3, 0, 0, ("identity",))
    assert learner_instance.count.tolist() == [1, 0, 0]


def test_candidate_and_recovery():
    learner_instance = Learner(np.zeros((N, 3)), ("id",))
    for i in range(180):
        learner_instance.update(
            np.ones(N), np.array([0.2, 0.1, 0.3]), [True] * 3, i, i // 60, ("id",)
        )
    assert np.isfinite(learner_instance.theta).all()
    assert np.abs(learner_instance.theta).max() <= 4
    assert np.all(learner_instance.lkg == 0) and learner_instance.promotions == 0
    assert np.all(learner_instance.score < 0.8)
    blob = learner_instance.snapshot()
    assert np.array_equal(Learner.restore(blob, ("id",)).lkg, learner_instance.lkg)
    with pytest.raises(ValueError):
        Learner.restore(blob, ("other",))
    with pytest.raises(ValueError):
        Learner.restore(dict(blob, sha256="bad"), ("id",))

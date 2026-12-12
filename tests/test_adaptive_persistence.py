import numpy as np
import pytest

from tools.ml.adaptive_persistence import load_lkg, save_lkg
from tools.ml.adaptive_predictor import Learner, N


def learner(identity=("box", "profile", "boot")):
    return Learner(np.zeros((N, 3)), identity)


def test_only_lkg_and_identity(tmp_path):
    p = tmp_path / "model.json"
    learner_instance = learner()
    learner_instance.theta[:] = 1.0
    save_lkg(p, learner_instance)
    loaded, ok = load_lkg(p, learner_instance.identity, learner_instance)
    assert ok and np.array_equal(loaded.lkg, learner_instance.lkg)
    assert np.all(loaded.theta == 0)
    other = learner(("other",))
    assert load_lkg(p, other.identity, other) == (other, False)


def test_bad_file_and_missing(tmp_path):
    learner_instance = learner()
    p = tmp_path / "model.json"
    assert load_lkg(p, learner_instance.identity, learner_instance) == (learner_instance, False)
    p.write_text("{}")
    assert load_lkg(p, learner_instance.identity, learner_instance) == (learner_instance, False)
    with pytest.raises(ValueError):
        load_lkg(p, ("other",), learner_instance)


def test_atomic_replace_failure_preserves_previous(tmp_path, monkeypatch):
    learner_instance = learner()
    p = tmp_path / "model.json"
    save_lkg(p, learner_instance)
    before = p.read_bytes()
    learner_instance.lkg[:] = 0.5

    def fail(*args):
        raise OSError("injected replace failure")

    monkeypatch.setattr("tools.ml.adaptive_persistence.os.replace", fail)
    with pytest.raises(OSError):
        save_lkg(p, learner_instance)
    assert p.read_bytes() == before
    assert list(tmp_path.iterdir()) == [p]


def test_invalid_candidate_does_not_replace(tmp_path):
    learner_instance = learner()
    p = tmp_path / "model.json"
    save_lkg(p, learner_instance)
    before = p.read_bytes()
    learner_instance.lkg[:] = 5.0
    with pytest.raises(ValueError):
        save_lkg(p, learner_instance)
    assert p.read_bytes() == before

import json

import numpy as np
import pytest

from tools.ml.adaptive_quick_compare import schedule
from tools.ml.adaptive_reduced import Reduced, basis
from tools.ml.adaptive_reduced_store import encode, load, save


def make(inv="full"):
    return Reduced(
        [np.zeros(len(basis(inv, j))) for j in range(3)], ("box", "profile", "boot"), inv, 1
    )


@pytest.mark.parametrize("inv", ["full", "partial", "t_only"])
def test_resume_same_learning(tmp_path, inv):
    m = make(inv)
    x = [np.ones(len(w)) for w in m.w]
    for t in range(3):
        m.update(x, np.ones(3), t, t + 1, 0)
    p = tmp_path / "current.json"
    save(p, m)
    resumed, ok = load(p, make(inv), 3)
    assert ok
    assert encode(resumed) == encode(m)
    for obj in (m, resumed):
        assert obj.update(x, np.ones(3) * 0.2, 3, 4, 0)
    assert encode(resumed) == encode(m)
    assert not resumed.update(x, np.ones(3), 3, 4, 0)
    assert load(p, make(inv), 4)[1] is False


def test_corrupt_mismatch_atomic(tmp_path, monkeypatch):
    m = make()
    p = tmp_path / "current.json"
    save(p, m)
    before = p.read_bytes()

    def fail(*a):
        raise OSError("injected replace failure")

    monkeypatch.setattr("tools.ml.adaptive_reduced_store.os.replace", fail)
    with pytest.raises(OSError):
        save(p, m)
    assert p.read_bytes() == before
    assert load(p, make("partial"))[1] is False
    b = json.loads(p.read_text())
    b["sha256"] = "bad"
    p.write_text(json.dumps(b))
    assert load(p, make())[1] is False


@pytest.mark.parametrize("inv", ["full", "partial", "t_only"])
def test_schedule_matches(inv):
    a = schedule(inv, "clustered")
    b = schedule(inv, "interleaved")
    assert a.shape == b.shape and np.allclose(a.sum(0), b.sum(0))
    assert not np.any(a[:, 5]) and not np.any(b[:, 5])
    assert np.count_nonzero(np.diff(a, axis=0)) == np.count_nonzero(np.diff(b, axis=0))

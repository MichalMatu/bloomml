import numpy as np

from tools.ml.adaptive_reduced import Reduced, basis, channel_x, gram_condition, lag_history


def test_observable_basis():
    assert basis("t_only", 1) == () and basis("partial", 2) == ()
    raw = np.array([24, np.nan, np.nan, np.nan, np.nan, 0.2])
    assert np.isfinite(channel_x(raw, np.zeros(6), np.zeros(6), 15, "t_only", 0)).all()
    assert "ambient_T" not in basis("t_only", 0)
    assert "doser" not in basis("partial", 0)


def test_causal_lag_and_rank():
    a = np.zeros((4, 6))
    a[1, 0] = 1
    e = lag_history(a)
    assert e[1, 0] == 0 and 0 < e[2, 0] < 1
    assert gram_condition(np.ones((2, 2)))[0] is None
    assert gram_condition(np.eye(2)) == (1.0, 2)
    assert gram_condition(np.diag([1.0, 0.0]))[0] is None


def test_delayed_update_and_immutable_prior():
    inv = "full"
    prior = [np.zeros(len(basis(inv, j))) for j in range(3)]
    m = Reduced(prior, ("test",), inv, 15)
    xs = [np.ones(len(w)) for w in prior]
    assert not m.update(xs, np.ones(3), 0, 1, 0)
    assert m.update(xs, np.ones(3), 0, 15, 0)
    assert not m.update(xs, np.ones(3), 0, 15, 0)
    assert all(np.all(w == 0) for w in m.prior)
    assert all(np.isfinite(w).all() for w in m.w)

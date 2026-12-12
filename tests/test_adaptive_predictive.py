import numpy as np

from tools.ml.adaptive_predictive import (
    FEATURES,
    caps_mask,
    decode_state,
    encode_state,
    examples,
    features,
)


def test_missing_masks_and_round_trip():
    raw = np.array([24.0, 60.0, 700.0, 20.0, 50.0, 0.0])
    assert np.allclose(decode_state(encode_state(raw))[:3], raw[:3])
    raw[1:5] = np.nan
    x = features(raw, np.zeros(6), np.zeros(6), caps_mask("t_only"))
    assert x.shape == (FEATURES,) and np.all(np.isfinite(x))
    assert np.isnan(decode_state(encode_state(raw))[1:]).all()


def test_block_boundary():
    raw = np.tile([24.0, 60.0, 700.0, 20.0, 50.0, 0.0], (121, 1))
    a = np.zeros((121, 6))
    g = {"inventory": "full"}
    assert [t for t, *_ in examples((raw, a, a), g, 60, 60, 15)] == [0, 60]

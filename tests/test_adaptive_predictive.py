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


def test_sd_export_triage_is_not_calibration_admission(tmp_path):
    import json

    from tools.ml.adaptive_evidence import triage_sd_export

    header = {
        "t": "session",
        "schema": "growbox-log-v3",
        "backend": "sd",
        "out_v": 2,
        "sid": "00000001",
        "fw": "a" * 40,
    }
    sample = {
        "t": "s",
        "v": 3,
        "u": 100,
        "cl": [1, 23, 1, 24, 0, 0],
        "cg": [31, 57, 700, 20, 49, 60, 0, 0],
        "ek": 1,
        "c": [0, 0, 0, 0, 1, 0, 0, 0, 0, 0],
        "out": {"v": 2, "ep": [[0] * 31 + [1]]},
    }
    path = tmp_path / "export.ndjson"
    rows = [
        sample,
        header,
        sample,
        sample,
        {**sample, "u": 200, "cg": [0, 57, 700, 20, 49, 60, 0, 0]},
        {**sample, "u": 300, "cg": None},
        {**header, "sid": "00000002"},
        sample,
        header,
        {**sample, "u": 400},
    ]
    path.write_text("".join(json.dumps(row) + "\n" for row in rows))
    result = triage_sd_export(path)
    assert result["sessions"] == 2
    assert result["counts"]["joint_input_samples"] == 3
    assert result["counts"]["fresh:humidity"] == 2
    assert result["counts"]["known_command_projections"] == 3
    assert result["counts"]["independent_observation_flags"] == 3
    assert result["counts"]["unbound_or_nonmonotonic_sample"] == 3
    assert result["admitted_calibration_bundles"] == 0


def test_sd_export_rejects_truncated_record(tmp_path):
    import pytest

    from tools.ml.adaptive_evidence import triage_sd_export

    path = tmp_path / "truncated.ndjson"
    path.write_text('{"t":"s"}')
    with pytest.raises(ValueError, match="incomplete"):
        triage_sd_export(path)

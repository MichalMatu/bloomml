import json

import pytest

from tools.test_lab_freshness import SIGNALS, analyze


def api(stamp=100_000, generation=1, **overrides):
    readings = {key: {"status": "fresh", "age_ms": 1000} for key in SIGNALS}
    readings.update(overrides)
    return "H1_GAP_API " + json.dumps(
        {
            "captured_ms": stamp,
            "generation": generation,
            "timeout_ms": 30_000,
            "measurements": readings,
        }
    )


def usb(elapsed, accepted, rejected=0, age=1000):
    return "H1_GAP_USB " + json.dumps(
        {
            "sensor": "tp357",
            "elapsed_s": elapsed,
            "accepted": accepted,
            "rejected": rejected,
            "packets": accepted + rejected,
            "age_ms": age,
        }
    )


def test_nominal_is_only_observed_pass():
    report = analyze([api(), api(105_000, 2), usb(3, 10), usb(8, 11)])
    assert report["api"]["result"] == "PASS_OBSERVED_SAMPLES_ONLY"
    assert report["usb"]["tp357"]["accepted_added"] == 1
    assert not report["continuous_coverage_proven"]
    assert not report["cross_stream_causality_proven"]


def test_recovery_does_not_erase_missing_measurement():
    report = analyze(
        [
            api(),
            api(105_000, 2, air_temperature_c={"status": "unavailable", "age_ms": None}),
            api(110_000, 3),
        ]
    )
    assert report["api"]["result"] == "FAIL_OBSERVED_NONFRESH"
    assert report["api"]["status_counts"]["air_temperature_c"] == {"fresh": 2, "unavailable": 1}


def test_capture_gap_not_confused_with_sensor_loss():
    report = analyze([api(), api(125_000, 2)])
    assert report["api"]["capture_gaps"] == 1
    assert report["api"]["observed_nonfresh"] == 0
    assert report["api"]["result"] == "INSUFFICIENT_COVERAGE"


def test_single_capture_is_insufficient():
    assert analyze([api()])["api"]["result"] == "INSUFFICIENT_COVERAGE"


def test_usb_counter_and_age_evidence_independent():
    report = analyze(
        [
            api(),
            api(105_000, 2),
            usb(3, 10, age=30_000),
            usb(8, 10, 1, age=35_000),
            usb(13, 11, 1, age=0),
        ]
    )
    tp = report["usb"]["tp357"]
    assert tp["observed_stale"] == 1
    assert tp["intervals_without_accepted_progress"] == 1
    assert tp["accepted_added"] == tp["rejected_added"] == 1


@pytest.mark.parametrize(
    "line",
    [
        api(105_000, 2, air_temperature_c={"status": "fresh", "age_ms": 30_001}),
        api(105_000, 2, air_temperature_c={"status": "stale", "age_ms": 30_000}),
        api(105_000, 2, air_temperature_c={"status": "unavailable", "age_ms": 0}),
        api(105_000, 2, air_temperature_c={"status": "stale", "age_ms": 105_001}),
        api(100_000, 2),
        api(105_000, 1),
    ],
)
def test_reject_inconsistent_api_evidence(line):
    with pytest.raises(ValueError):
        analyze([api(), line])


def test_reject_counter_regression():
    with pytest.raises(ValueError):
        analyze([api(), usb(3, 10), usb(8, 9)])


def test_empty_api_is_not_pass():
    with pytest.raises(ValueError):
        analyze([usb(3, 10)])

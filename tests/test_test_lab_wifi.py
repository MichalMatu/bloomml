from dataclasses import replace

import pytest

from tools.test_lab_wifi import AP, Http, LabError, Snapshot, preflight, rollback

BOOT = "0000000099458889"
BASE = Snapshot(BOOT, "ap_sta", "ap_sta", "192.168.0.19", AP, True, True, True, "idle", True)
LAN = replace(BASE, setup=False, available=False)
PENDING = replace(BASE, operation="pending", available=False, sta=None)
FAILED = replace(BASE, operation="failed")
LAN_FAILED = replace(LAN, operation="failed")


class Fake:
    def __init__(self, address, samples):
        self.address = address
        self.samples = iter(samples)
        self.writes = []

    def snapshot(self):
        return next(self.samples)

    def request(self, method, path, body):
        self.writes.append((method, path, body))


def run(ap, lan):
    events = []
    clock = [0]

    def sleep(seconds):
        clock[0] += seconds

    rollback(
        ap, lan, BOOT, lambda event, data: events.append(event), now=lambda: clock[0], sleep=sleep
    )
    return events


def test_recovery_requires_pending_loss_failure_and_three_stable_dual_path_samples():
    ap = Fake(AP, [BASE, PENDING, FAILED, FAILED, FAILED])
    lan = Fake(LAN.sta, [LAN, LAN_FAILED, LAN_FAILED, LAN_FAILED])
    assert run(ap, lan)[-1] == "ROLLBACK_SCOPED_PASS"
    assert len(ap.writes) == 1
    assert ap.writes[0][:2] == ("POST", "/api/v1/network/config")
    mode, name, password = ap.writes[0][2].decode().split()
    assert mode == "ap_sta" and bytes.fromhex(name).startswith(b"BloomML-Lab-Missing-")
    assert len(bytes.fromhex(password)) == 24
    assert not lan.writes


@pytest.mark.parametrize(
    "invalid",
    [
        replace(BASE, boot="0000000000000000"),
        replace(BASE, protected=False),
        replace(BASE, setup=False, available=False),
        replace(BASE, operation="pending"),
    ],
)
def test_preflight_denies_invalid_baseline_without_write(invalid):
    ap, lan = Fake(AP, [invalid]), Fake(LAN.sta, [LAN])
    with pytest.raises(LabError):
        preflight(ap, lan, BOOT)
    assert not ap.writes


@pytest.mark.parametrize(
    "invalid",
    [
        replace(PENDING, boot="0000000000000000"),
        replace(PENDING, configured="ap"),
        replace(PENDING, protected=False),
        replace(PENDING, internet_time=False),
        replace(FAILED, operation="saved"),
    ],
)
def test_rollback_stops_on_contradictory_evidence_without_retry(invalid):
    ap, lan = Fake(AP, [BASE, PENDING, invalid]), Fake(LAN.sta, [LAN])
    with pytest.raises(LabError):
        run(ap, lan)
    assert len(ap.writes) == 1


def test_transport_refuses_lan_write_and_unbound_ap():
    with pytest.raises(LabError):
        Http(AP)
    with pytest.raises(LabError):
        Http(AP, "192.168.0.12")
    with pytest.raises(LabError):
        Http(LAN.sta).request("POST", "/api/v1/network/config", b"ap")


def test_repeated_baseline_saved_after_pending_is_not_a_valid_terminal_state():
    saved = replace(BASE, operation="saved")
    ap = Fake(AP, [saved, PENDING, saved])
    lan = Fake(LAN.sta, [replace(LAN, operation="saved")])
    with pytest.raises(LabError, match="unexpectedly saved"):
        run(ap, lan)
    assert len(ap.writes) == 1


def test_unexpected_station_ip_fails_without_retry():
    ap = Fake(AP, [BASE, replace(PENDING, sta="192.168.0.24")])
    lan = Fake(LAN.sta, [LAN])
    with pytest.raises(LabError, match="unexpected station address"):
        run(ap, lan)
    assert len(ap.writes) == 1


def test_contradictory_lan_recovery_fails_without_retry():
    ap = Fake(AP, [BASE, PENDING, FAILED])
    lan = Fake(LAN.sta, [LAN, replace(LAN_FAILED, protected=False)])
    with pytest.raises(LabError, match="LAN recovery inconsistent"):
        run(ap, lan)
    assert len(ap.writes) == 1


@pytest.mark.parametrize(
    "samples",
    [
        [BASE] + [FAILED] * 100,
        [BASE] + [replace(PENDING, sta=BASE.sta)] + [FAILED] * 100,
        [BASE] + [PENDING] * 100,
    ],
)
def test_timeout_without_all_required_transitions(samples):
    ap = Fake(AP, samples)
    lan = Fake(LAN.sta, [LAN])
    with pytest.raises(LabError, match="not fully observed"):
        run(ap, lan)
    assert len(ap.writes) == 1


def test_transport_gap_resets_stability():
    class GapFake(Fake):
        def snapshot(self):
            sample = super().snapshot()
            if isinstance(sample, Exception):
                raise sample
            return sample

    ap = GapFake(AP, [BASE, PENDING, FAILED, FAILED, OSError(), FAILED, FAILED, FAILED])
    lan = Fake(LAN.sta, [LAN] + [LAN_FAILED] * 5)
    assert run(ap, lan)[-1] == "ROLLBACK_SCOPED_PASS"
    assert len(ap.writes) == 1


def test_no_mutation_when_only_lan_is_available():
    import sys

    from tools.test_lab_wifi import main

    old = sys.argv
    try:
        sys.argv = [
            "test_lab_wifi",
            "--scenario",
            "rollback",
            "--sta-address",
            LAN.sta,
            "--expected-boot",
            BOOT,
            "--isolated-fixture-approved",
        ]
        with pytest.raises(SystemExit, match="did not qualify"):
            main()
    finally:
        sys.argv = old

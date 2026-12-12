import copy
from types import SimpleNamespace

import pytest

from tools.rf_lab_deploy import guarded_environment, verify_runtime


def frames():
    return (
        {
            "configured_mode": "ap_sta",
            "active_mode": "ap_sta",
            "sta_ip": "192.168.0.19",
            "internet_time_enabled": False,
        },
        {
            "kind": "bloomml.native-status",
            "schema_version": 1,
            "boot_id": "1" * 16,
            "supervisor": {"mode": "boot_locked", "output_ready": False},
            "cycle": {"decision": {"mode": "ml_shadow", "authoritative_ml": False}},
        },
    )


def test_locked_runtime():
    n, s = frames()
    assert verify_runtime(n, s, candidate=True) == "1" * 16


@pytest.mark.parametrize("change", ["mode", "ready", "authority", "network", "boot", "time"])
def test_contradictory_evidence_fails(change):
    n, s = copy.deepcopy(frames())
    if change == "mode":
        s["supervisor"]["mode"] = "maintenance"
    elif change == "ready":
        s["supervisor"]["output_ready"] = True
    elif change == "authority":
        s["cycle"]["decision"]["authoritative_ml"] = True
    elif change == "network":
        n["active_mode"] = "sta"
    elif change == "boot":
        s["boot_id"] = ""
    else:
        n["internet_time_enabled"] = "false"
    with pytest.raises(ValueError):
        verify_runtime(n, s, candidate=True)


def test_missing_explicit_approval(monkeypatch):
    monkeypatch.delenv("BLOOMML_LOCAL_HTTP", raising=False)
    with pytest.raises(ValueError):
        guarded_environment(
            SimpleNamespace(target_mac="00:00:00:00:00:00", idf_python="/usr/bin/python3")
        )


def test_registered_target_is_not_arbitrary(monkeypatch):
    from tools.rf_lab_deploy import PORT, REGISTERED_MAC

    for key, value in {
        "BLOOMML_LOCAL_HTTP": "1",
        "BLOOMML_LOCAL_RF_MAINTENANCE": "1",
        "BLOOMML_LAB_RF_SERVICE": "1",
        "GROWBOX_RF433_LOOPBACK_ENABLED": "1",
        "BLOOMML_LOCAL_HTTP_HARDWARE_ACCEPTANCE": "1",
        "BLOOMML_RF_LAB_INSTALL_APPROVED": "1",
        "PORT": PORT,
        "GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED": "0",
        "GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED": "0",
        "GROWBOX_RF433_REMOTE_CAPTURE_ENABLED": "0",
        "GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED": "1",
        "GROWBOX_EINK_DISPLAY_ENABLED": "1",
        "BLOOMML_LAB_SHELLY_READONLY": "0",
        "BLOOMML_LAB_NATIVE_HTTP_COMPILE": "0",
        "BLOOMML_LAB_NATIVE_HTTPS_COMPILE": "0",
        "BLOOMML_LAB_NATIVE_COMMISSIONING": "0",
    }.items():
        monkeypatch.setenv(key, value)
    args = SimpleNamespace(target_mac=REGISTERED_MAC, idf_python="/usr/bin/python3")
    guarded_environment(args)
    assert PORT == "/dev/cu.usbserial-110"
    monkeypatch.setenv("PORT", "/dev/cu.usbserial-130")
    with pytest.raises(ValueError, match="invalid lab environment: PORT"):
        guarded_environment(args)
    monkeypatch.setenv("PORT", PORT)
    args.target_mac = "00:00:00:00:00:00"
    with pytest.raises(ValueError, match="registered target MAC"):
        guarded_environment(args)
    args.target_mac = REGISTERED_MAC
    monkeypatch.setenv("GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED", "1")
    with pytest.raises(ValueError, match="invalid lab environment"):
        guarded_environment(args)

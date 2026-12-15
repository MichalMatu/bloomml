"""Test actual shell admission in a disposable copy with no device tools."""

import os
import shutil
import subprocess
from pathlib import Path

import pytest

SCRIPT = Path(__file__).resolve().parents[1] / "scripts" / "stage27c_crowpanel.sh"


@pytest.fixture
def lab(tmp_path):
    scripts = tmp_path / "scripts"
    scripts.mkdir()
    target = scripts / SCRIPT.name
    shutil.copyfile(SCRIPT, target)
    # This fixture has no real toolchain or serial operations. Any attempt
    # to reach an external command before admission is a test failure.
    (scripts / "source_idf.sh").write_text(
        "git() { if [[ $1 == rev-parse ]]; then printf '%s\\n' aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa; "
        "elif [[ $1 == status ]]; then :; else return 99; fi; }\n"
        "idf.py() { echo UNEXPECTED_IDF; exit 99; }\n"
        "esptool.py() { echo UNEXPECTED_SERIAL; exit 99; }\n"
    )
    env = {
        "PATH": os.environ["PATH"],
        "BLOOMML_LOCAL_HTTP": "1",
        "BLOOMML_LOCAL_RF_MAINTENANCE": "1",
        "BLOOMML_LAB_RF_SERVICE": "1",
        "GROWBOX_RF433_LOOPBACK_ENABLED": "1",
        "BLOOMML_LOCAL_HTTP_HARDWARE_ACCEPTANCE": "1",
        "BLOOMML_LOCAL_HTTP_IMAGE_SHA256": "b" * 64,
        "PORT": "/dev/cu.usbserial-110",
        "STAGE27C_BUILD_DIR": "build/isolated",
    }
    return target, env


@pytest.mark.parametrize(
    "command,override,expected",
    [
        ("flash", {}, "ordinary flash remains prohibited"),
        ("rf-lab-install", {"PORT": "/dev/invalid"}, "requires explicit isolated acceptance"),
        (
            "rf-lab-install",
            {"PORT": "/dev/cu.usbserial-130"},
            "requires explicit isolated acceptance",
        ),
        (
            "rf-lab-install",
            {"BLOOMML_LOCAL_HTTP_HARDWARE_ACCEPTANCE": "0"},
            "requires explicit isolated acceptance",
        ),
        (
            "rf-lab-install",
            {"BLOOMML_LOCAL_HTTP_IMAGE_SHA256": "invalid"},
            "requires a clean source revision",
        ),
        (
            "rf-lab-install",
            {"GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED": "1"},
            "without legacy output or commissioning modes",
        ),
        (
            "rf-lab-install",
            {"GROWBOX_EINK_DISPLAY_ENABLED": "0"},
            "RF maintenance display approval requires e-ink",
        ),
        ("rf-lab-install", {}, "requires explicit isolated approval"),
        ("rf-lab-install", {"BLOOMML_LOCAL_HTTP": "0"}, "requires explicit isolated approval"),
    ],
)
def test_shell_denial_before_any_device_operation(lab, command, override, expected):
    target, env = lab
    result = subprocess.run(
        ["bash", str(target), command],
        env=env | override,
        capture_output=True,
        text=True,
        timeout=5,
    )
    assert result.returncode == 2, result.stdout + result.stderr
    assert expected in result.stderr
    assert "UNEXPECTED_" not in result.stdout + result.stderr

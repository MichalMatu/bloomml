import json
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]


def test_default_monitor_is_no_reset_and_reset_mode_is_explicit() -> None:
    makefile = (ROOT / "Makefile").read_text()
    assert (
        'monitor: ensure-monitor-inputs ensure-idf\n\tESP_IDF_MONITOR_NO_RESET=1 $(RUN_IDF) -B $(PRODUCT_BUILD_DIR) -p "$(BOARD_TEST_PORT)" monitor'
        in makefile
    )
    assert (
        'monitor-reset: ensure-monitor-inputs ensure-idf\n\tESP_IDF_MONITOR_NO_RESET=0 $(RUN_IDF) -B $(PRODUCT_BUILD_DIR) -p "$(BOARD_TEST_PORT)" monitor'
        in makefile
    )
    assert "PRODUCT_BUILD_DIR := build/idf-gate-production-http" in makefile
    assert 'test -n "$(BOARD_TEST_PORT)"' in makefile
    assert 'test -f "$(PRODUCT_BUILD_DIR)/growbox_ml_controller.elf"' in makefile
    assert "flash-monitor:" not in makefile
    assert "board-e2e: test-board" in makefile
    assert not (ROOT / "scripts/flash_product.sh").exists()
    installer = makefile.split("flash:\n", 1)[1].split("# Manual observation only.", 1)[0]
    assert "verify-product" in installer
    assert "chip_id" in installer
    assert "verify_flash 0x8000" in installer
    assert "verify_flash 0x10000" in installer
    assert "erase_flash" not in installer
    assert "flash: build" not in makefile
    assert "curl" not in installer and "/api/v1/" not in installer


def test_vscode_monitor_defaults_to_no_reset() -> None:
    settings = json.loads((ROOT / ".vscode/settings.json").read_text())
    assert settings["idf.monitorNoReset"] is True

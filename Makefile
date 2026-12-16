PYTHON ?= python3
VENV ?= .venv
PY := $(VENV)/bin/python
RUN_IDF := bash scripts/run_idf.sh
IDF_CCACHE_ENABLE ?= 1
export IDF_CCACHE_ENABLE

PRODUCT_BUILD_DIR := build/idf-gate-production-http
HOST_BUILD_DIR ?= build/host-tests
HOST_BUILD_JOBS ?= 4
LAB_BUILD_DIR ?= build/host-lab
LAB_CJSON_SOURCE_DIR ?= $(if $(IDF_PATH),$(IDF_PATH)/components/json/cJSON)
LAB_HOST_TARGETS := climate_virtual_hil_tests climate_deterministic_fake_runtime_tests climate_fault_soak_tests climate_runtime_parity_tests stage28d_lamp_safety_tests ipo_activation_tests ipo_json_decode_tests ipo_product_integration_tests scd41_recovery_tests ble_climate_state_tests
LAB_STAGE13_TARGETS := ipo_json_decode_tests stage13_inference_tests
LAB_NATIVE_TARGETS := output_maintenance_control_tests native_socket_api_tests shelly_rpc_codec_tests shelly_http_readonly_tests shelly_channel_contract_tests shelly_diagnostic_pass_tests wifi_readiness_state_tests native_admin_cycle_tests native_admin_output_history_tests native_admin_health_tests native_admin_json_writer_tests native_admin_cycle_json_tests native_admin_status_json_tests native_admin_server_lifecycle_tests native_admin_health_request_gate_tests native_admin_server_owner_tests native_admin_status_read_tests
empty :=
space := $(empty) $(empty)
LAB_HOST_REGEX := ^($(subst $(space),|,$(strip $(LAB_HOST_TARGETS))))$$
LAB_STAGE13_REGEX := ^($(subst $(space),|,$(strip $(LAB_STAGE13_TARGETS))))$$
LAB_NATIVE_REGEX := ^($(subst $(space),|,$(strip $(LAB_NATIVE_TARGETS))))$$
BOARD_TEST_PORT = $(strip $(or $(GROWBOX_BOARD_PORT),$(PORT)))


.DEFAULT_GOAL := help

.PHONY: test-ipo test-lab test-lab-stage13 test-lab-native-admin
.PHONY: help setup setup-dev install-hooks ensure-venv ensure-idf \
        check check-fast check-push fmt lint clang-tidy-host schema schema-check \
        train-quick train-full probe-sim \
        test-board test-board-exhaustive test-board-validity-matrix board-e2e \
        test test-python test-host test-panel test-layout test-visual panel-screenshots \
        panel ports build clean-idf \
        flash monitor monitor-reset menuconfig clean

help: ## Lista komend make (domyślny cel)
	@printf '\nBloomML — make targets\n\n'
	@printf '  Firmware (wymaga ESP-IDF — scripts/source_idf.sh):\n'
	@printf '    make build          — produkcja CrowPanel HTTP + panel, bez konsoli\n'
	@printf '    make flash PORT=... REPORT=... — instalacja zweryfikowanego obrazu\n'
	@printf '    make monitor PORT=... — monitor serial bez żądanego resetu\n'
	@printf '    make monitor-reset PORT=... — jawny reset przy podłączeniu\n'
	@printf '                         W otwartym monitorze Ctrl+R = jawny restart płytki\n'
	@printf '    Historyczne firmware: archive/pre-skeleton-cleanup\n\n'
	@printf '  Historyczny panel v4 (nie sterownik produkcyjny):\n'
	@printf '    make panel          — serwer panelu http://127.0.0.1:8765\n'
	@printf '    make ports          — lista portów USB (do Połącz w panelu)\n\n'
	@printf '  Testy i jakość:\n'
	@printf '    make test           — pytest + testy host C++\n'
	@printf '    make test-lab       — host Test Lab + parser/replay regression (bez sprzętu)\n'
	@printf '    make test-lab-stage13 — testy prawdziwego modelu Stage13 na hoście\n'
	@printf '    make test-lab-native-admin — native HTTP/Shelly host + Python (bez sprzętu)\n'
	@printf '    make test-panel     — testy panelu (API + E2E)\n'
	@printf '    make test-layout    — regresja układu UI panelu\n'
	@printf '    make test-visual    — screenshot diff panelu (wymaga setup-dev)\n'
	@printf '    make panel-screenshots — odśwież baseline zrzutów panelu\n'
	@printf '    make check-fast     — lint/format + schema check\n'
	@printf '    make check-push     — pełny quality gate (jak pre-push)\n\n'
	@printf '  Python / ML:\n'
	@printf '    make setup          — venv + requirements-lock.txt\n'
	@printf '    make setup-dev      — setup + dev deps + pre-commit\n'
	@printf '    make train-quick    — smoke treningu (CI; nie produkcja)\n'
	@printf '    make train-full     — pełny trening (po symulatorze)\n'
	@printf '    make probe-sim      — open-loop walidacja fizyki (przed ML)\n'
	@printf '    make schema-check   — zgodność schema z EnvironmentSchema.h\n'
	@printf '    make test-board     — test E2E na płytce (GROWBOX_BOARD_PORT)\n'
	@printf '    make test-board-validity-matrix — 2^15 masek validity na płytce (~3–5 h)\n\n'
	@printf '  Sprzątanie:\n'
	@printf '    make clean-idf      — wyłączone; zachowaj obrazy kwalifikowane\n'
	@printf '    make clean          — usuń build/, sdkconfig, managed_components\n\n'

ensure-venv:
	@test -x '$(PY)' || { printf 'Brak .venv — uruchom: make setup\n' >&2; exit 1; }

ensure-idf:
	@bash -c 'source scripts/source_idf.sh' 2>/dev/null || { \
		printf 'ESP-IDF niedostępne — uruchom: source ~/esp/esp-idf/export.sh\n' >&2; \
		printf 'albo: source scripts/source_idf.sh\n' >&2; \
		exit 1; \
	}

setup:
	$(PYTHON) -m venv $(VENV)
	$(PY) -m pip install --upgrade pip
	$(PY) -m pip install -r requirements-lock.txt

setup-dev: setup
	$(PY) -m pip install -r requirements-dev.txt
	$(MAKE) install-hooks

install-hooks: ensure-venv
	$(VENV)/bin/pre-commit install
	$(VENV)/bin/pre-commit install --hook-type pre-push

.PHONY: check-docs doctor
check-docs: ensure-venv
	$(PY) scripts/check_docs.py

doctor:
	$(PYTHON) scripts/repo_doctor.py

check-fast: ensure-venv
	$(VENV)/bin/pre-commit run --all-files
	bash scripts/check_architecture.sh
	$(PY) scripts/check_docs.py

.PHONY: check-scoped
check-scoped:
	bash scripts/check_scoped.sh "$(SCOPE)"

check: check-fast
	bash scripts/quality_gate_push.sh

check-push:
	bash scripts/quality_gate_push.sh

clang-tidy-host:
	bash scripts/run_clang_tidy_host.sh

fmt: ensure-venv
	$(VENV)/bin/pre-commit run --all-files ruff ruff-format clang-format

lint: check-fast

schema-check: ensure-venv
	bash scripts/check_schema.sh

schema: schema-check

train-quick: ensure-venv
	$(PY) -m tools.ml.pipeline --quick

train-full: ensure-venv
	$(PY) -m tools.ml.pipeline --full

probe-sim: ensure-venv
	$(PY) -m tools.ml.probe_simulator --save-series --out-dir build/sim-probe

test-board: ensure-venv
	$(PY) -m pytest tests/test_board_e2e.py -q

test-board-exhaustive: ensure-venv
	@test -n '$(BOARD_TEST_PORT)' || { printf 'Brak portu — ustaw GROWBOX_BOARD_PORT albo PORT; test sprzętowy nie zgaduje urządzenia.\n' >&2; exit 2; }
	@curl -sf -X POST http://127.0.0.1:8765/api/disconnect -H 'Content-Type: application/json' -d '{}' >/dev/null 2>&1 || true
	@sleep 0.5
	$(PY) -m tools.ml.exhaustive_board_audit --port '$(BOARD_TEST_PORT)'

test-board-validity-matrix: ensure-venv
	@test -n '$(BOARD_TEST_PORT)' || { printf 'Brak portu — ustaw GROWBOX_BOARD_PORT albo PORT; test sprzętowy nie zgaduje urządzenia.\n' >&2; exit 2; }
	@curl -sf -X POST http://127.0.0.1:8765/api/disconnect -H 'Content-Type: application/json' -d '{}' >/dev/null 2>&1 || true
	@sleep 0.5
	$(PY) -m tools.ml.validity_matrix_audit --port '$(BOARD_TEST_PORT)'

board-e2e: test-board

test: test-python test-host

test-python: ensure-venv
	$(PY) -m pytest

test-host:
	cmake -S test/host -B $(HOST_BUILD_DIR)
	cmake --build $(HOST_BUILD_DIR) --parallel $(HOST_BUILD_JOBS)
	ctest --test-dir $(HOST_BUILD_DIR) --no-tests=error --output-on-failure
	bash scripts/test_display_host.sh

# Check the actual CTest inventory, including subprocess failure, before executing it.
LAB_VERIFY_REGISTRATION = $(PYTHON) scripts/test_lab_index.py ctest "$(LAB_BUILD_DIR)"

# Lab variants share a dedicated cache, never the ordinary host-test cache.
# Real cJSON is mandatory; optional bindings are explicitly reset by each variant.
.PHONY: test-lab-index
.PHONY: repo-metrics
repo-metrics:
	$(PY) scripts/repo_metrics.py

test-lab-index:
	$(PYTHON) scripts/test_lab_index.py index

test-lab:
	@test -n "$(LAB_CJSON_SOURCE_DIR)" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.c" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.h" || { echo 'Set LAB_CJSON_SOURCE_DIR to existing cJSON source (or source ESP-IDF).' >&2; exit 2; }
	cmake -S test/host -B "$(LAB_BUILD_DIR)" -DCMAKE_BUILD_TYPE=Debug -DBLOOMML_LAB_STAGE13_DIR="" -DBLOOMML_CJSON_SOURCE_DIR="$(LAB_CJSON_SOURCE_DIR)"
	cmake --build "$(LAB_BUILD_DIR)" --target $(LAB_HOST_TARGETS) --parallel $(HOST_BUILD_JOBS)
	$(LAB_VERIFY_REGISTRATION) '$(LAB_HOST_REGEX)' $(LAB_HOST_TARGETS)
	ctest --test-dir "$(LAB_BUILD_DIR)" --no-tests=error -R '$(LAB_HOST_REGEX)' --output-on-failure
	$(PY) scripts/test_lab_index.py pytest tests/test_test_lab_replay.py
	$(PY) -m pytest tests/test_test_lab_replay.py -q
# Optional real-model lab: generated weights stay outside version control.
test-lab-stage13:
	@test -n "$(LAB_CJSON_SOURCE_DIR)" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.c" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.h" || { echo 'Set LAB_CJSON_SOURCE_DIR to existing cJSON source (or source ESP-IDF).' >&2; exit 2; }
	$(PYTHON) -m tools.ml.generate_stage13_lab_fixture --out "$(LAB_BUILD_DIR)/lab-stage13/Stage13Weights.h"
	cmake -S test/host -B "$(LAB_BUILD_DIR)" -DCMAKE_BUILD_TYPE=Debug -DBLOOMML_CJSON_SOURCE_DIR="$(LAB_CJSON_SOURCE_DIR)" -DBLOOMML_LAB_STAGE13_DIR="$(abspath $(LAB_BUILD_DIR)/lab-stage13)"
	cmake --build "$(LAB_BUILD_DIR)" --target $(LAB_STAGE13_TARGETS) --parallel $(HOST_BUILD_JOBS)
	$(LAB_VERIFY_REGISTRATION) '$(LAB_STAGE13_REGEX)' $(LAB_STAGE13_TARGETS)
	ctest --test-dir "$(LAB_BUILD_DIR)" --no-tests=error -R '$(LAB_STAGE13_REGEX)' --output-on-failure -V


# Native admin portable boundary, with explicit real cJSON.
# No SDK listener, hardware access, credentials, or firmware upload.
test-lab-native-admin:
	@test -n "$(LAB_CJSON_SOURCE_DIR)" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.c" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.h" || { echo 'Set LAB_CJSON_SOURCE_DIR to existing cJSON source (or source ESP-IDF).' >&2; exit 2; }
	cmake -S test/host -B "$(LAB_BUILD_DIR)" -DCMAKE_BUILD_TYPE=Debug -DBLOOMML_LAB_STAGE13_DIR="" -DBLOOMML_CJSON_SOURCE_DIR="$(LAB_CJSON_SOURCE_DIR)"
	cmake --build "$(LAB_BUILD_DIR)" --target $(LAB_NATIVE_TARGETS) --parallel $(HOST_BUILD_JOBS)
	$(LAB_VERIFY_REGISTRATION) '$(LAB_NATIVE_REGEX)' $(LAB_NATIVE_TARGETS)
	ctest --test-dir "$(LAB_BUILD_DIR)" --no-tests=error -R '$(LAB_NATIVE_REGEX)' --output-on-failure
	$(PY) scripts/test_lab_index.py pytest tests/test_native_admin_assets.py tests/test_native_status_schema.py
	$(PY) -m pytest tests/test_native_admin_assets.py tests/test_native_status_schema.py -q


# New IPO v2 narrow gate: transaction and production NVS adapter (mocked NVS API).
test-ipo:
	cmake -S test/host -B $(HOST_BUILD_DIR)
	cmake --build $(HOST_BUILD_DIR) --target ipo_profile_tests ipo_activation_tests ipo_nvs_journal_tests --parallel 2
	ctest --test-dir $(HOST_BUILD_DIR) --no-tests=error -R '^(ipo_profile_tests|ipo_activation_tests|ipo_nvs_journal_tests)$$' --output-on-failure

test-panel: ensure-venv
	$(PY) -m pytest tests/test_panel.py tests/test_panel_e2e.py tests/test_panel_fixtures.py -q

test-layout: ensure-venv
	$(PY) -m pytest tests/test_panel_layout.py tests/test_panel_tokens.py -q

test-visual: ensure-venv
	$(PY) -m pytest tests/test_panel_visual.py -q

panel-screenshots: ensure-venv
	UPDATE_PANEL_SCREENSHOTS=1 $(PY) -m pytest tests/test_panel_visual.py -q

panel: ensure-venv
	$(PY) -m tools.panel --host 127.0.0.1 --port 8765

ports: ensure-venv
	$(PY) -m serial.tools.list_ports

build: ensure-idf
	bash scripts/build_product.sh

clean-idf:
	@echo "Historical clean target retired; preserve qualified images and use a deliberate cache-maintenance procedure." >&2
	@exit 2

flash: SHELL := /bin/bash
flash:
	@set -euo pipefail; \
	port="$(BOARD_TEST_PORT)"; receipt="$(REPORT)"; \
	[[ "$$port" == /dev/cu.usbserial-110 && -n "$$receipt" ]] || { echo "Specify registered PORT and current PASS REPORT." >&2; exit 2; }; \
	sha="$$(python3 scripts/quality_report.py verify-product "$$receipt")"; \
	[[ "$$(git ls-remote origin refs/heads/main | cut -f1)" == "$$sha" && -c "$$port" ]]; \
	source scripts/source_idf.sh; \
	serial() { \
	  local rc=0 opened; \
	  opened="$$(lsof "$$port" /dev/tty.usbserial-110 2>&1)" || rc=$$?; \
	  [[ "$$rc" == 1 && -z "$$opened" ]] || { echo "Serial port busy or unavailable." >&2; return 1; }; \
	  python -m esptool --chip esp32s3 --port "$$port" "$$@"; \
	}; \
	identity="$$(serial --baud 115200 chip_id)"; printf '%s\n' "$$identity"; \
	grep -Fq 'MAC: a0:85:e3:f9:fc:14' <<<"$$identity"; \
	image="$(PRODUCT_BUILD_DIR)/growbox_ml_controller.bin"; \
	partition="$(PRODUCT_BUILD_DIR)/partition_table/partition-table.bin"; \
	serial --baud 460800 verify_flash 0x8000 "$$partition"; \
	[[ "$$(python3 scripts/quality_report.py verify-product "$$receipt")" == "$$sha" ]]; \
	serial --baud 460800 write_flash --flash_mode dio --flash_freq 80m --flash_size 8MB 0x10000 "$$image"; \
	serial --baud 460800 verify_flash 0x10000 "$$image" 0x8000 "$$partition"; \
	echo "Installed $$sha; live qualification is separate."

# Manual observation only. Never infer a serial port or build/flash implicitly.
.PHONY: ensure-monitor-inputs
ensure-monitor-inputs:
	@test -n "$(BOARD_TEST_PORT)" || { echo 'Specify the authorized PORT or GROWBOX_BOARD_PORT.' >&2; exit 2; }
	@test -f "$(PRODUCT_BUILD_DIR)/growbox_ml_controller.elf" || { echo 'Missing product ELF; build explicitly first.' >&2; exit 2; }

monitor: ensure-monitor-inputs ensure-idf
	ESP_IDF_MONITOR_NO_RESET=1 $(RUN_IDF) -B $(PRODUCT_BUILD_DIR) -p "$(BOARD_TEST_PORT)" monitor

monitor-reset: ensure-monitor-inputs ensure-idf
	ESP_IDF_MONITOR_NO_RESET=0 $(RUN_IDF) -B $(PRODUCT_BUILD_DIR) -p "$(BOARD_TEST_PORT)" monitor

menuconfig:
	@echo "Edit versioned config/idf defaults; use make build to verify the production profile." >&2
	@exit 2

clean:
	rm -rf build sdkconfig sdkconfig.old managed_components dependencies.lock

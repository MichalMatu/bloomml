PYTHON ?= python3
VENV ?= .venv
PY := $(VENV)/bin/python
RUN_IDF := bash scripts/run_idf.sh
IDF_CCACHE_ENABLE ?= 1
export IDF_CCACHE_ENABLE

IDF_BUILD_DIR ?= build/idf
IDF_GATE_BUILD_DIR ?= build/idf-gate
HOST_BUILD_DIR ?= build/host-tests
HOST_BUILD_JOBS ?= 4
LAB_BUILD_DIR ?= build/host-lab
LAB_MBEDTLS_INCLUDE ?=
LAB_MBEDCRYPTO_LIBRARY ?=
LAB_CJSON_SOURCE_DIR ?= $(if $(IDF_PATH),$(IDF_PATH)/components/json/cJSON)
LAB_HOST_TARGETS := climate_virtual_hil_tests climate_deterministic_fake_runtime_tests climate_fault_soak_tests climate_runtime_parity_tests stage28d_lamp_safety_tests ipo_activation_tests ipo_json_decode_tests ipo_product_integration_tests scd41_recovery_tests ble_climate_state_tests
LAB_STAGE13_TARGETS := ipo_json_decode_tests stage13_inference_tests
LAB_NATIVE_TARGETS := output_maintenance_control_tests native_socket_api_tests shelly_rpc_codec_tests shelly_http_readonly_tests shelly_channel_contract_tests shelly_diagnostic_pass_tests wifi_readiness_state_tests native_admin_cycle_tests native_admin_output_history_tests native_admin_health_tests native_admin_json_writer_tests native_admin_cycle_json_tests native_admin_status_json_tests native_admin_server_lifecycle_tests native_admin_health_request_gate_tests native_admin_server_owner_tests native_admin_status_read_tests native_admin_clock_trust_tests native_admin_clock_evidence_tests native_admin_local_login_tests native_admin_local_password_tests native_admin_local_session_tests native_admin_protected_routes_tests native_private_material_tests
empty :=
space := $(empty) $(empty)
LAB_HOST_REGEX := ^($(subst $(space),|,$(strip $(LAB_HOST_TARGETS))))$$
LAB_STAGE13_REGEX := ^($(subst $(space),|,$(strip $(LAB_STAGE13_TARGETS))))$$
LAB_NATIVE_REGEX := ^($(subst $(space),|,$(strip $(LAB_NATIVE_TARGETS))))$$
N8_BUILD_DIR ?= build/idf-n8
N32R16V_BUILD_DIR ?= build/idf-n32r16v
CROWPANEL_BUILD_DIR ?= build/idf-stage27c-crowpanel
# ESP-IDF defaults live under config/idf/ (local sdkconfig stays at repo root).
SDKCONFIG_DEFAULTS ?= config/idf/sdkconfig.defaults;config/idf/sdkconfig.defaults.n16r8
IDF_BUILD_ARGS := -D "SDKCONFIG_DEFAULTS=$(SDKCONFIG_DEFAULTS)" -D GROWBOX_BOARD_PROFILE=esp32s3-devkitc1-n16r8
BOARD_TEST_PORT = $(strip $(or $(GROWBOX_BOARD_PORT),$(PORT)))

ifdef PORT
IDF_PORT_ARGS := -p $(PORT)
endif

.DEFAULT_GOAL := help

.PHONY: test-ipo test-lab test-lab-stage13 test-lab-native-admin
.PHONY: help setup setup-dev install-hooks ensure-venv ensure-idf \
        check check-fast check-push fmt lint clang-tidy-host schema schema-check \
        train-quick train-full probe-sim \
        test-board test-board-exhaustive test-board-validity-matrix board-e2e \
        test test-python test-host test-panel test-layout test-visual panel-screenshots \
        panel ports idf-gate-build build build-n8 build-n32r16v build-crowpanel rebuild clean-idf \
        flash monitor monitor-reset flash-monitor menuconfig clean

help: ## Lista komend make (domyślny cel)
	@printf '\nBloomML — make targets\n\n'
	@printf '  Firmware (wymaga ESP-IDF — scripts/source_idf.sh):\n'
	@printf '    make build          — kompilacja domyślnego profilu N16R8\n'
	@printf '    make flash          — build + wgranie na płytkę\n'
	@printf '    make flash-monitor  — build + flash + monitor bez dodatkowego resetu\n'
	@printf '    make monitor        — monitor serial bez resetu przy podłączeniu\n'
	@printf '    make monitor-reset  — monitor serial z jawnym resetem przy podłączeniu\n'
	@printf '                         W otwartym monitorze Ctrl+R = jawny restart płytki\n'
	@printf '    PORT=/dev/cu.X make flash   — wybór portu USB\n\n'
	@printf '  Panel i serial:\n'
	@printf '    make panel          — serwer panelu http://127.0.0.1:8765\n'
	@printf '    make ports          — lista portów USB (do Połącz w panelu)\n\n'
	@printf '  Testy i jakość:\n'
	@printf '    make test           — pytest + testy host C++\n'
	@printf '    make test-lab       — host Test Lab + parser/replay regression (bez sprzętu)\n'
	@printf '    make test-lab-stage13 — testy prawdziwego modelu Stage13 na hoście\n'
	@printf '    make test-lab-native-admin — native HTTPS/Shelly host + Python (bez sprzętu)\n'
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
	@printf '  Inne profile firmware:\n'
	@printf '    make build-n8       — build bez PSRAM (DevKitC N8)\n'
	@printf '    make build-n32r16v  — moduł N32R16V (32 MB flash + PSRAM)\n'
	@printf '    make build-crowpanel — CrowPanel N8R8 real-input + e-ink production build\n'
	@printf '    make idf-gate-build — szybki build gate CI (N8)\n\n'
	@printf '  Sprzątanie:\n'
	@printf '    make clean-idf      — usuń tylko build/idf\n'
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

idf-gate-build:
	bash scripts/idf_gate_build.sh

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

board-e2e: flash test-board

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
	cmake -S test/host -B "$(LAB_BUILD_DIR)" -DCMAKE_BUILD_TYPE=Debug -DBLOOMML_HOST_MBEDTLS_INCLUDE="" -DBLOOMML_HOST_MBEDCRYPTO_LIBRARY="" -DBLOOMML_LAB_STAGE13_DIR="" -DBLOOMML_CJSON_SOURCE_DIR="$(LAB_CJSON_SOURCE_DIR)"
	cmake --build "$(LAB_BUILD_DIR)" --target $(LAB_HOST_TARGETS) --parallel $(HOST_BUILD_JOBS)
	$(LAB_VERIFY_REGISTRATION) '$(LAB_HOST_REGEX)' $(LAB_HOST_TARGETS)
	ctest --test-dir "$(LAB_BUILD_DIR)" --no-tests=error -R '$(LAB_HOST_REGEX)' --output-on-failure
	$(PY) scripts/test_lab_index.py pytest tests/test_test_lab_replay.py
	$(PY) -m pytest tests/test_test_lab_replay.py -q
# Optional real-model lab: generated weights stay outside version control.
test-lab-stage13:
	@test -n "$(LAB_CJSON_SOURCE_DIR)" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.c" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.h" || { echo 'Set LAB_CJSON_SOURCE_DIR to existing cJSON source (or source ESP-IDF).' >&2; exit 2; }
	$(PYTHON) -m tools.ml.generate_stage13_lab_fixture --out "$(LAB_BUILD_DIR)/lab-stage13/Stage13Weights.h"
	cmake -S test/host -B "$(LAB_BUILD_DIR)" -DCMAKE_BUILD_TYPE=Debug -DBLOOMML_HOST_MBEDTLS_INCLUDE="" -DBLOOMML_HOST_MBEDCRYPTO_LIBRARY="" -DBLOOMML_CJSON_SOURCE_DIR="$(LAB_CJSON_SOURCE_DIR)" -DBLOOMML_LAB_STAGE13_DIR="$(abspath $(LAB_BUILD_DIR)/lab-stage13)"
	cmake --build "$(LAB_BUILD_DIR)" --target $(LAB_STAGE13_TARGETS) --parallel $(HOST_BUILD_JOBS)
	$(LAB_VERIFY_REGISTRATION) '$(LAB_STAGE13_REGEX)' $(LAB_STAGE13_TARGETS)
	ctest --test-dir "$(LAB_BUILD_DIR)" --no-tests=error -R '$(LAB_STAGE13_REGEX)' --output-on-failure -V


# Native admin portable boundary, with explicit real cJSON and host crypto dependencies.
# No SDK listener, hardware access, credentials, or firmware upload.
test-lab-native-admin:
	@test -n "$(LAB_CJSON_SOURCE_DIR)" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.c" && test -f "$(LAB_CJSON_SOURCE_DIR)/cJSON.h" || { echo 'Set LAB_CJSON_SOURCE_DIR to existing cJSON source (or source ESP-IDF).' >&2; exit 2; }
	@test -f "$(LAB_MBEDTLS_INCLUDE)/mbedtls/pkcs5.h" && test -f "$(LAB_MBEDCRYPTO_LIBRARY)" || { echo 'Set LAB_MBEDTLS_INCLUDE and LAB_MBEDCRYPTO_LIBRARY to existing host mbedTLS artifacts.' >&2; exit 2; }
	cmake -S test/host -B "$(LAB_BUILD_DIR)" -DCMAKE_BUILD_TYPE=Debug -DBLOOMML_LAB_STAGE13_DIR="" -DBLOOMML_CJSON_SOURCE_DIR="$(LAB_CJSON_SOURCE_DIR)" -DBLOOMML_HOST_MBEDTLS_INCLUDE="$(LAB_MBEDTLS_INCLUDE)" -DBLOOMML_HOST_MBEDCRYPTO_LIBRARY="$(LAB_MBEDCRYPTO_LIBRARY)"
	cmake --build "$(LAB_BUILD_DIR)" --target $(LAB_NATIVE_TARGETS) --parallel $(HOST_BUILD_JOBS)
	$(LAB_VERIFY_REGISTRATION) '$(LAB_NATIVE_REGEX)' $(LAB_NATIVE_TARGETS)
	ctest --test-dir "$(LAB_BUILD_DIR)" --no-tests=error -R '$(LAB_NATIVE_REGEX)' --output-on-failure
	$(PY) scripts/test_lab_index.py pytest tests/test_native_admin_assets.py tests/test_native_bootstrap.py tests/test_native_status_schema.py
	$(PY) -m pytest tests/test_native_admin_assets.py tests/test_native_bootstrap.py tests/test_native_status_schema.py -q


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
	$(RUN_IDF) -B $(IDF_BUILD_DIR) $(IDF_BUILD_ARGS) build

build-n8: ensure-idf
	$(RUN_IDF) -B $(N8_BUILD_DIR) \
		-D "SDKCONFIG_DEFAULTS=config/idf/sdkconfig.defaults" \
		-D GROWBOX_BOARD_PROFILE=esp32s3-devkitc1-n8 build

build-n32r16v: ensure-idf
	$(RUN_IDF) -B $(N32R16V_BUILD_DIR) \
		-D "SDKCONFIG_DEFAULTS=config/idf/sdkconfig.defaults.n32r16v" \
		-D GROWBOX_BOARD_PROFILE=esp32s3-devkitc1-n32r16v build

build-crowpanel: ensure-idf
	GROWBOX_EINK_DISPLAY_ENABLED=1 STAGE27C_BUILD_DIR=$(CROWPANEL_BUILD_DIR) \
		bash scripts/stage27c_crowpanel.sh build

rebuild: clean-idf build

clean-idf:
	rm -rf $(IDF_BUILD_DIR)

flash: build
	$(RUN_IDF) -B $(IDF_BUILD_DIR) $(IDF_PORT_ARGS) flash

monitor: ensure-idf
	ESP_IDF_MONITOR_NO_RESET=1 $(RUN_IDF) -B $(IDF_BUILD_DIR) $(IDF_PORT_ARGS) monitor

monitor-reset: ensure-idf
	$(RUN_IDF) -B $(IDF_BUILD_DIR) $(IDF_PORT_ARGS) monitor

flash-monitor: build
	ESP_IDF_MONITOR_NO_RESET=1 $(RUN_IDF) -B $(IDF_BUILD_DIR) $(IDF_PORT_ARGS) flash monitor

menuconfig: ensure-idf
	$(RUN_IDF) -B $(IDF_BUILD_DIR) menuconfig

clean:
	rm -rf build sdkconfig sdkconfig.old managed_components dependencies.lock

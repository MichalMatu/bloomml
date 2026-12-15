#!/usr/bin/env bash
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT"

PY="${ROOT}/.venv/bin/python"
if [[ ! -x "$PY" ]]; then
  PY="$(command -v python3)"
fi

HOST_BUILD_JOBS="${HOST_BUILD_JOBS:-2}"
if [[ ! "${HOST_BUILD_JOBS}" =~ ^[1-9][0-9]*$ ]]; then
  echo "HOST_BUILD_JOBS must be a positive integer, got: ${HOST_BUILD_JOBS}" >&2
  exit 2
fi
export HOST_BUILD_JOBS

# Publication is fail-closed. Use explicitly scoped developer checks instead.
if [[ "${SKIP_CLANG_TIDY:-}" == "1" || "${SKIP_IDF_BUILD:-}" == "1" ]]; then
  echo "publication gate refuses SKIP_CLANG_TIDY or SKIP_IDF_BUILD; use scoped checks" >&2
  exit 2
fi

REPORT_DIR="$("$PY" "$ROOT/scripts/quality_report.py" begin)"
finish_gate() {
  local rc=$?
  trap - EXIT
  "$PY" "$ROOT/scripts/quality_report.py" finish "$REPORT_DIR" "$rc" || rc=1
  exit "$rc"
}
trap finish_gate EXIT
run_stage() {
  "$PY" "$ROOT/scripts/quality_report.py" step "$REPORT_DIR" "$@"
}
run_stage architecture bash "$ROOT/scripts/check_architecture.sh"
run_stage documentation "$PY" "$ROOT/scripts/check_docs.py"

echo "==> frontend gate"
run_stage frontend pnpm --dir web gate

echo "==> pytest"
# Hardware board E2E needs a matching flashed firmware; exclude from pre-push.
run_stage pytest "$PY" -m pytest -q -m "not hardware"

echo "==> host C++ tests (jobs=${HOST_BUILD_JOBS})"
run_stage host_configure cmake -S test/host -B build/host-tests -DCMAKE_EXPORT_COMPILE_COMMANDS=ON
run_stage host_build cmake --build build/host-tests --parallel "${HOST_BUILD_JOBS}"
run_stage host_ctest ctest --test-dir build/host-tests --no-tests=error --output-on-failure

run_stage display bash "$ROOT/scripts/test_display_host.sh"

echo "==> Stage28D bounded-output regression tests"
HOST_CXX="${CXX:-c++}"
run_stage stage28d_rf_build "$HOST_CXX" -std=c++17 -Wall -Wextra -Wpedantic \
  -Isrc -Ilib/environment_control/src \
  test/test_stage28d_rf_output_endpoint/test_main.cpp \
  src/climate/compatibility/stage28d/Stage28dRfOutputEndpoint.cpp \
  src/climate/output/OutputBindings.cpp \
  src/climate/application/ClimateSemanticOutput.cpp \
  src/climate/output/policy/OutputPolicyConfig.cpp \
  src/climate/output/OutputStateStore.cpp \
  src/climate/rf433/ClimateRf433EndpointRegistry.cpp \
  -o /tmp/stage28d_rf_output_endpoint_tests
run_stage stage28d_rf /tmp/stage28d_rf_output_endpoint_tests
run_stage stage28d_binary_build "$HOST_CXX" -std=c++17 -Wall -Wextra -Wpedantic \
  -Isrc -Ilib/environment_control/src \
  test/test_stage28d_binary_role_arbiter/test_main.cpp \
  src/climate/compatibility/stage28d/Stage28dBinaryRoleArbiter.cpp \
  src/climate/output/policy/BinaryActuatorPolicy.cpp \
  -o /tmp/stage28d_binary_role_arbiter_tests
run_stage stage28d_binary /tmp/stage28d_binary_role_arbiter_tests

run_stage clang_tidy bash "$ROOT/scripts/run_clang_tidy_host.sh"

  while IFS= read -r name; do
    case "$name" in
      BLOOMML_*|GROWBOX_*|STAGE27C_*|IDF_GATE_*) unset "$name" ;;
    esac
  done < <(compgen -e)

  run_stage idf_legacy bash "$ROOT/scripts/idf_gate_build.sh"
  IDF_GATE_BUILD_DIR="build/idf-gate-v6-fake" IDF_GATE_APP_MODE="climate-v6-fake" \
    run_stage idf_fake bash "$ROOT/scripts/idf_gate_build.sh"
  # The real-input runtime requires the Stage27C BLE/NimBLE sdkconfig and actual
  # CrowPanel board profile. A generic legacy sdkconfig does not expose NimBLE headers.
  STAGE27C_BUILD_DIR="build/idf-gate-real-inputs-crowpanel" \
    GROWBOX_RF433_LOOPBACK_ENABLED=0 \
    GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED=0 \
    GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED=0 \
    run_stage idf_crowpanel bash "$ROOT/scripts/stage27c_crowpanel.sh" build

  # Qualify the actual standalone product, not only the historical lab images.
  run_stage native_admin_build pnpm --dir web build:native-admin
  ASSET_ROOT="$(mktemp -d "$ROOT/build/native-admin-gate.XXXXXX")"
  run_stage native_admin_package "$PY" -m tools.native_admin_assets web/dist-native-admin \
    "$ASSET_ROOT/assets" --cpp "$ASSET_ROOT/NativeAdminAssets.cpp" --verify-source
  BLOOMML_LOCAL_HTTP=1 BLOOMML_NATIVE_ADMIN_ASSET_CPP="$ASSET_ROOT/NativeAdminAssets.cpp" \
    STAGE27C_BUILD_DIR="build/idf-gate-production-http" \
    GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED=0 \
    run_stage idf_production_http bash "$ROOT/scripts/stage27c_crowpanel.sh" build
  run_stage production_console_boundary "$PY" -c 'import json; from pathlib import Path; b=Path("build/idf-gate-production-http"); files=[x["file"] for x in json.loads((b/"compile_commands.json").read_text())]; assert any(p.endswith("/EspLocalHttpPanel.cpp") for p in files); assert any(p.endswith("/ClimateV6RealInputRuntime.cpp") for p in files); assert not any("/src/climate/runtime/console/" in p for p in files); assert (b/"growbox_ml_controller.bin").is_file(); print("PRODUCTION_HTTP_NO_CONSOLE_COMPILE_PASS", len(files), "translation units")'
trap - EXIT
"$PY" "$ROOT/scripts/quality_report.py" finish "$REPORT_DIR" 0
echo "quality gate (pre-push): OK"

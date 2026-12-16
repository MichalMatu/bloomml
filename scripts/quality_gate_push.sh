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

run_stage clang_tidy bash "$ROOT/scripts/run_clang_tidy_host.sh"

# The canonical product build sanitizes its own environment.
run_stage idf_production_http bash "$ROOT/scripts/build_product.sh"
trap - EXIT
"$PY" "$ROOT/scripts/quality_report.py" finish "$REPORT_DIR" 0
echo "quality gate (pre-push): OK"

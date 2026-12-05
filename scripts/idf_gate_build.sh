#!/usr/bin/env bash
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT"

# shellcheck disable=SC1091
source "${ROOT}/scripts/source_idf.sh"

BUILD_DIR="${IDF_GATE_BUILD_DIR:-build/idf-gate}"
SDKCONFIG_DEFAULTS="${IDF_GATE_SDKCONFIG:-config/idf/sdkconfig.defaults}"
SDKCONFIG_PATH="${IDF_GATE_SDKCONFIG_PATH:-${BUILD_DIR}/sdkconfig}"
PROFILE="${IDF_GATE_PROFILE:-}"
APP_MODE="${IDF_GATE_APP_MODE:-}"

exec python3 "$ROOT/scripts/idf_gate_cache.py" "$BUILD_DIR" "$SDKCONFIG_DEFAULTS" "$SDKCONFIG_PATH" "$PROFILE" "$APP_MODE"

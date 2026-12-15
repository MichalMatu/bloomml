#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

COMMAND="${1:-build}"
case "$COMMAND" in
  configure|build) ;;
  *)
    echo "Usage: $0 {configure|build}; hardware operations are not supported here" >&2
    exit 2
    ;;
esac

# shellcheck disable=SC1091
source "$ROOT/scripts/source_idf.sh"

BUILD_DIR="${STAGE27C_BUILD_DIR:-build/idf-stage27c-crowpanel}"
SDKCONFIG_PATH="${STAGE27C_SDKCONFIG:-${BUILD_DIR}/sdkconfig}"
RUNTIME_PROFILE="${GROWBOX_RUNTIME_PROFILE:-stage27c-crowpanel}"
FIRMWARE_GIT_SHA="${GROWBOX_FIRMWARE_GIT_SHA:-$(git rev-parse HEAD)}"

SDKCONFIG_DEFAULTS="config/idf/sdkconfig.defaults;config/idf/sdkconfig.defaults.n8r8;config/idf/sdkconfig.defaults.stage27;config/idf/sdkconfig.defaults.stage27c"
if [[ "${GROWBOX_RF433_LOOPBACK_ENABLED:-0}" == "1" ]]; then
  SDKCONFIG_DEFAULTS+=";config/idf/sdkconfig.defaults.stage28rf"
fi

# Local panel build using runtime-configured outputs and the existing supervisor.
if [[ "${BLOOMML_LOCAL_HTTP:-0}" == "1" ]]; then
  if [[ "${BLOOMML_LOCAL_RF_MAINTENANCE:-0}" == "1" ]]; then
    if [[ "${BLOOMML_LAB_RF_SERVICE:-0}" != "1" ||
          "${GROWBOX_RF433_LOOPBACK_ENABLED:-0}" != "1" ]]; then
      echo "Local RF maintenance requires explicit service profile; ordinary flash remains prohibited" >&2
      exit 2
    fi
  elif [[ "${BLOOMML_LAB_RF_SERVICE:-0}" != "0" || "${GROWBOX_RF433_LOOPBACK_ENABLED:-0}" != "0" ]]; then
    echo "Ordinary local HTTP must remain RF locked" >&2
    exit 2
  fi
  if [[ -z "${STAGE27C_BUILD_DIR:-}" || "$BUILD_DIR" == "build/idf-stage27c-crowpanel" ||
        "${BLOOMML_LAB_SHELLY_READONLY:-0}" != "0" ||
        "${BLOOMML_LAB_NATIVE_HTTP_COMPILE:-0}" != "0" ||
        "${GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED:-0}" != "0" ||
        "${GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED:-0}" != "0" ||
        "${GROWBOX_RF433_REMOTE_CAPTURE_ENABLED:-0}" != "0" ]]; then
    echo "Use a dedicated local HTTP build directory without legacy output or commissioning modes" >&2
    exit 2
  fi
  # The production panel defaults to e-ink. Lab display approval needs it.
  if [[ "${BLOOMML_LOCAL_RF_MAINTENANCE:-0}" == "1" &&
        "${GROWBOX_EINK_DISPLAY_ENABLED:-1}" != "1" ]]; then
    echo "RF maintenance display approval requires e-ink" >&2
    exit 2
  fi
  export GROWBOX_EINK_DISPLAY_ENABLED="${GROWBOX_EINK_DISPLAY_ENABLED:-1}"
  export GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED=0
  export GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED=0
  if [[ "${BLOOMML_LOCAL_RF_MAINTENANCE:-0}" != "1" ]]; then
    export GROWBOX_RF433_LOOPBACK_ENABLED=0
  fi
  export GROWBOX_RF433_REMOTE_CAPTURE_ENABLED=0
  if [[ "${BLOOMML_LOCAL_RF_MAINTENANCE:-0}" == "1" ]]; then
    export GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED="${GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED:-1}"
  else
    export GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED="${GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED:-0}"
  fi
  SDKCONFIG_DEFAULTS+=";config/idf/sdkconfig.defaults.shelly_readonly;config/idf/sdkconfig.defaults.local_http_psram"
fi

if [[ "${BLOOMML_LAB_SHELLY_READONLY:-0}" == "1" ]]; then
  SDKCONFIG_DEFAULTS+=";config/idf/sdkconfig.defaults.shelly_readonly"
fi

idf_args=(
  -B "$BUILD_DIR"
  -D "SDKCONFIG=$SDKCONFIG_PATH"
  -D "SDKCONFIG_DEFAULTS=$SDKCONFIG_DEFAULTS"
  -D "GROWBOX_BOARD_PROFILE=crowpanel-esp32s3-2_9-n8r8"
  -D "GROWBOX_RUNTIME_PROFILE=$RUNTIME_PROFILE"
  -D "GROWBOX_APP_MODE=climate-v6-real-inputs"
  -D "GROWBOX_FIRMWARE_GIT_SHA=$FIRMWARE_GIT_SHA"
)

append_env_override() {
  local name="$1"
  if printenv "$name" >/dev/null 2>&1; then
    idf_args+=(-D "${name}=${!name}")
  fi
}

for name in   GROWBOX_BLE_TP357_MAC   GROWBOX_BLE_XIAOMI_MAC   GROWBOX_STAGE27_SD_ENABLED   GROWBOX_STAGE27_FLASH_FALLBACK_ENABLED   GROWBOX_SD_CMD0_PRECONDITION   GROWBOX_RF433_LOOPBACK_ENABLED   GROWBOX_RF433_REMOTE_CAPTURE_ENABLED   GROWBOX_RF433_TX_GPIO   GROWBOX_RF433_RX_GPIO   GROWBOX_EINK_DISPLAY_ENABLED   GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED   GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED   GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED   GROWBOX_STAGE28E_BREADCRUMB_RESTART_SELFTEST; do
  append_env_override "$name"
done

verify_local_http_memory_policy() {
  if [[ "${BLOOMML_LOCAL_HTTP:-0}" != "1" ]]; then
    return 0
  fi
  local setting
  while IFS= read -r setting; do
    case "$setting" in
      CONFIG_*)
        if ! grep -Fxq "$setting" "$SDKCONFIG_PATH"; then
          echo "Local HTTP sdkconfig memory policy mismatch: $setting" >&2
          return 2
        fi
        ;;
    esac
  done < config/idf/sdkconfig.defaults.local_http_psram
}

case "$COMMAND" in
  configure)
    idf.py "${idf_args[@]}" reconfigure
    verify_local_http_memory_policy
    ;;
  build)
    idf.py "${idf_args[@]}" build
    verify_local_http_memory_policy
    ;;
esac

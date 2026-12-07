#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

# shellcheck disable=SC1091
source "$ROOT/scripts/source_idf.sh"

COMMAND="${1:-build}"
BUILD_DIR="${STAGE27C_BUILD_DIR:-build/idf-stage27c-crowpanel}"
SDKCONFIG_PATH="${STAGE27C_SDKCONFIG:-${BUILD_DIR}/sdkconfig}"
RUNTIME_PROFILE="${GROWBOX_RUNTIME_PROFILE:-stage27c-crowpanel}"
FIRMWARE_GIT_SHA="${GROWBOX_FIRMWARE_GIT_SHA:-$(git rev-parse HEAD)}"

STAGE27C_PYTHON="${STAGE27C_PYTHON:-$ROOT/.venv/bin/python}"
if [[ ! -x "$STAGE27C_PYTHON" ]]; then
  STAGE27C_PYTHON="$(command -v python3)"
fi

SDKCONFIG_DEFAULTS="config/idf/sdkconfig.defaults;config/idf/sdkconfig.defaults.n8r8;config/idf/sdkconfig.defaults.stage27;config/idf/sdkconfig.defaults.stage27c"
if [[ "${GROWBOX_RF433_LOOPBACK_ENABLED:-0}" == "1" ]]; then
  SDKCONFIG_DEFAULTS+=";config/idf/sdkconfig.defaults.stage28rf"
fi

# Independent local HTTP candidate: protected network setup, no physical output authority.
if [[ "${BLOOMML_LOCAL_HTTP:-0}" == "1" ]]; then
  if [[ "$COMMAND" != "build" && "$COMMAND" != "configure" ]]; then
    if [[ ( "$COMMAND" != "flash" && "$COMMAND" != "rf-lab-install" ) ||
          "${BLOOMML_LOCAL_HTTP_HARDWARE_ACCEPTANCE:-0}" != "1" ||
          "${PORT:-}" != "/dev/cu.usbserial-130" ]]; then
      echo "Local HTTP flash requires explicit isolated acceptance and port /dev/cu.usbserial-130" >&2
      exit 2
    fi
    if [[ ! "${BLOOMML_LOCAL_HTTP_IMAGE_SHA256:-}" =~ ^[0-9a-f]{64}$ ||
          "$FIRMWARE_GIT_SHA" != "$(git rev-parse HEAD)" ||
          -n "$(git status --porcelain)" ]]; then
      echo "Local HTTP flash requires a clean source revision and qualified image SHA256" >&2
      exit 2
    fi
  fi
  if [[ "${BLOOMML_LOCAL_RF_MAINTENANCE:-0}" == "1" ]]; then
    if [[ ( "$COMMAND" != "build" && "$COMMAND" != "configure" && "$COMMAND" != "rf-lab-install" ) ||
          "${BLOOMML_LAB_RF_SERVICE:-0}" != "1" ||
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
        "${BLOOMML_LAB_NATIVE_HTTPS_COMPILE:-0}" != "0" ||
        "${BLOOMML_LAB_NATIVE_COMMISSIONING:-0}" != "0" ||
        "${GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED:-0}" != "0" ||
        "${GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED:-0}" != "0" ||
        "${GROWBOX_RF433_REMOTE_CAPTURE_ENABLED:-0}" != "0" ||
        "${GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED:-1}" != "1" ]]; then
    echo "Local HTTP candidate requires an isolated locked build directory" >&2
    exit 2
  fi
  # First boot exposes a unique AP key only on the physical display.
  # Explicitly set this profile's values instead of inheriting stale cache.
  if [[ "${GROWBOX_EINK_DISPLAY_ENABLED:-1}" != "1" ]]; then
    echo "Local HTTP network setup requires the physical e-ink display" >&2
    exit 2
  fi
  export GROWBOX_EINK_DISPLAY_ENABLED=1
  export GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED=0
  export GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED=0
  if [[ "${BLOOMML_LOCAL_RF_MAINTENANCE:-0}" != "1" ]]; then
    export GROWBOX_RF433_LOOPBACK_ENABLED=0
  fi
  export GROWBOX_RF433_REMOTE_CAPTURE_ENABLED=0
  export GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED=1
  SDKCONFIG_DEFAULTS+=";config/idf/sdkconfig.defaults.shelly_readonly;config/idf/sdkconfig.defaults.local_http_psram"
fi

if [[ "${BLOOMML_LAB_SHELLY_READONLY:-0}" == "1" ]]; then
  if [[ "$COMMAND" != "build" && "$COMMAND" != "configure" ]]; then
    echo "Shelly read-only integration is not approved for hardware installation" >&2
    exit 2
  fi
  SDKCONFIG_DEFAULTS+=";config/idf/sdkconfig.defaults.shelly_readonly"
fi

if [[ "${BLOOMML_LAB_NATIVE_HTTPS_COMPILE:-0}" == "1" ]]; then
  if [[ "${BLOOMML_LAB_SHELLY_READONLY:-0}" != "1" || ( "$COMMAND" != "build" && "$COMMAND" != "configure" ) ]]; then
    echo "Native HTTPS profile is compile-only and requires locked networking" >&2
    exit 2
  fi
  if [[ -z "${STAGE27C_BUILD_DIR:-}" || "$BUILD_DIR" == "build/idf-stage27c-crowpanel" ]]; then
    echo "Native HTTPS profile requires a dedicated build directory" >&2
    exit 2
  fi
  SDKCONFIG_DEFAULTS+=";config/idf/sdkconfig.defaults.native_https_compile"
fi

if [[ "${BLOOMML_LAB_NATIVE_COMMISSIONING:-0}" == "1" ]]; then
  if [[ "${BLOOMML_LAB_NATIVE_HTTPS_COMPILE:-0}" != "1" ||
        "${BLOOMML_LAB_SHELLY_READONLY:-0}" != "1" ||
        "${BLOOMML_LAB_RF_SERVICE:-0}" == "1" ||
        ( "$COMMAND" != "build" && "$COMMAND" != "configure" ) ]]; then
    echo "Native commissioning is compile-only and requires isolated HTTPS" >&2
    exit 2
  fi
  if [[ "${GROWBOX_STAGE28_REAL_OUTPUTS_ENABLED:-0}" != "0" ||
        "${GROWBOX_STAGE28_THERMAL_TEST_SEQUENCE_ENABLED:-0}" != "0" ||
        "${GROWBOX_RF433_LOOPBACK_ENABLED:-0}" != "0" ||
        "${GROWBOX_RF433_REMOTE_CAPTURE_ENABLED:-0}" != "0" ||
        "${GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED:-1}" != "1" ]]; then
    echo "Native commissioning requires RF and automatic outputs disabled" >&2
    exit 2
  fi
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

resolved_port=""
resolve_crowpanel_port() {
  if [[ -n "${PORT:-}" ]]; then
    resolved_port="$PORT"
  else
    resolved_port="$($STAGE27C_PYTHON -c 'from tools.stage27c_soak import detect_ch340_port; print(detect_ch340_port())')"
  fi
  if [[ -z "$resolved_port" ]]; then
    echo "Unable to resolve CrowPanel serial port" >&2
    exit 2
  fi
  echo "CrowPanel serial port: $resolved_port" >&2
}

verify_esp32s3_port() {
  local probe
  if ! probe="$(esptool.py --port "$resolved_port" chip_id 2>&1)"; then
    echo "$probe" >&2
    echo "Unable to identify chip on $resolved_port; refusing to flash" >&2
    exit 2
  fi
  echo "$probe" >&2
  if ! grep -q "ESP32-S3" <<<"$probe"; then
    echo "Port $resolved_port is not ESP32-S3; refusing to flash" >&2
    exit 2
  fi
}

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
  rf-lab-install)
    if [[ "${BLOOMML_LOCAL_HTTP:-0}" != "1" ||
          "${BLOOMML_LOCAL_RF_MAINTENANCE:-0}" != "1" ||
          "${BLOOMML_RF_LAB_INSTALL_APPROVED:-0}" != "1" ]]; then
      echo "RF lab installation requires explicit isolated approval and the local RF profile" >&2
      exit 2
    fi
    verify_local_http_memory_policy
    "$STAGE27C_PYTHON" -m tools.rf_lab_deploy \
      --candidate "${BLOOMML_RF_LAB_CANDIDATE:?}" \
      --rollback "${BLOOMML_RF_LAB_ROLLBACK:?}" \
      --source "$FIRMWARE_GIT_SHA" \
      --image-sha "$BLOOMML_LOCAL_HTTP_IMAGE_SHA256" \
      --rollback-source "${BLOOMML_RF_LAB_ROLLBACK_SOURCE:?}" \
      --rollback-sha "${BLOOMML_RF_LAB_ROLLBACK_SHA256:?}" \
      --partition-sha "${BLOOMML_RF_LAB_PARTITION_SHA256:?}" \
      --target-mac "${BLOOMML_RF_LAB_TARGET_MAC:?}" \
      --idf-python "$(command -v python)"
    ;;
  configure)
    idf.py "${idf_args[@]}" reconfigure
    verify_local_http_memory_policy
    ;;
  build)
    idf.py "${idf_args[@]}" build
    verify_local_http_memory_policy
    ;;
  flash)
    resolve_crowpanel_port
    if [[ "${BLOOMML_LOCAL_HTTP:-0}" == "1" ]]; then
      test -c "$resolved_port"
      if lsof "$resolved_port" /dev/tty.usbserial-130; then
        echo "Authorized serial device is busy" >&2
        exit 2
      fi
      verify_local_http_memory_policy
      idf.py "${idf_args[@]}" build
      verify_local_http_memory_policy
      actual_sha="$("$STAGE27C_PYTHON" -c 'import hashlib,sys; print(hashlib.sha256(open(sys.argv[1],"rb").read()).hexdigest())' "$BUILD_DIR/growbox_ml_controller.bin")"
      if [[ "$actual_sha" != "$BLOOMML_LOCAL_HTTP_IMAGE_SHA256" ]]; then
        echo "Qualified local HTTP image changed; refusing to flash" >&2
        exit 2
      fi
      verify_esp32s3_port
      idf.py "${idf_args[@]}" -p "$resolved_port" flash
    else
      verify_esp32s3_port
      idf.py "${idf_args[@]}" -p "$resolved_port" build flash
    fi
    ;;
  monitor)
    resolve_crowpanel_port
    idf.py -B "$BUILD_DIR" -p "$resolved_port" monitor
    ;;
  flash-monitor)
    resolve_crowpanel_port
    verify_esp32s3_port
    idf.py "${idf_args[@]}" -p "$resolved_port" build flash monitor
    ;;
  clean)
    rm -rf "$BUILD_DIR"
    ;;
  *)
    echo "Usage: $0 {configure|build|flash|rf-lab-install|monitor|flash-monitor|clean}" >&2
    exit 2
    ;;
esac

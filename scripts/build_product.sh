#!/usr/bin/env bash
# Canonical build-only entrypoint. No USB access or device installation.
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT"
PY="$ROOT/.venv/bin/python"
if [[ ! -x "$PY" ]]; then
  PY="$(command -v python3)"
fi
# Do not inherit lab feature selections or a stale firmware identity.
while IFS= read -r name; do
  case "$name" in
    BLOOMML_*|GROWBOX_*|STAGE27C_*|IDF_GATE_*) unset "$name" ;;
  esac
done < <(compgen -e)
mkdir -p build
pnpm --dir web build:native-admin
ASSET_ROOT="$(mktemp -d "$ROOT/build/native-admin-product.XXXXXX")"
"$PY" -m tools.native_admin_assets web/dist-native-admin \
  "$ASSET_ROOT/assets" --cpp "$ASSET_ROOT/NativeAdminAssets.cpp" --verify-source
BLOOMML_LOCAL_HTTP=1 BLOOMML_NATIVE_ADMIN_ASSET_CPP="$ASSET_ROOT/NativeAdminAssets.cpp" \
  STAGE27C_BUILD_DIR=build/idf-gate-production-http \
  GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED=0 \
  bash "$ROOT/scripts/stage27c_crowpanel.sh" build
"$PY" - <<'CHECK'
import json
from pathlib import Path
b = Path("build/idf-gate-production-http")
files = [x["file"] for x in json.loads((b / "compile_commands.json").read_text())]
assert any(p.endswith("/EspLocalHttpPanel.cpp") for p in files)
assert any(p.endswith("/ClimateV6RealInputRuntime.cpp") for p in files)
assert not any("/src/climate/runtime/console/" in p for p in files)
assert (b / "growbox_ml_controller.bin").is_file()
print("PRODUCTION_HTTP_NO_CONSOLE_COMPILE_PASS", len(files), "translation units")
CHECK

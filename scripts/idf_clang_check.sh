#!/usr/bin/env bash
# Analysis-only configuration; production firmware remains GCC-built.
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT"
source "$ROOT/scripts/source_idf.sh"

PRODUCTION_DIR="build/idf-gate-production-http"
if [[ ! -f "$PRODUCTION_DIR/compile_commands.json" ]]; then
  echo "Production compile database missing — run make build first" >&2
  exit 1
fi
if [[ -e "$ROOT/warnings.txt" ]]; then
  echo "Preserve or relocate existing warnings.txt before running analysis" >&2
  exit 1
fi
if ! python "$IDF_PATH/tools/idf_tools.py" list 2>/dev/null | grep 'esp-clang.*installed' >/dev/null; then
  python "$IDF_PATH/tools/idf_tools.py" install esp-clang
fi
eval "$(python "$IDF_PATH/tools/idf_tools.py" export)"
command -v clang-tidy >/dev/null

# Same product feature selection and generated assets, separate CMake cache.
while IFS= read -r name; do
  case "$name" in BLOOMML_*|GROWBOX_*|STAGE27C_*|IDF_GATE_*) unset "$name";; esac
done < <(compgen -e)
ASSET_CPP="$(python - <<'PY'
import json
from pathlib import Path

db = json.loads(Path("build/idf-gate-production-http/compile_commands.json").read_text())
paths = [Path(x["file"]) for x in db if x["file"].endswith("/NativeAdminAssets.cpp")]
assert len(paths) == 1 and paths[0].is_file(), paths
print(paths[0].resolve())
PY
)"
ANALYSIS_DIR="$(mktemp -d "$ROOT/build/idf-clang-analysis.XXXXXX")"
export ANALYSIS_DIR
GCC_DIGEST="$(python - <<'PY'
import hashlib
from pathlib import Path
print(hashlib.sha256(Path("build/idf-gate-production-http/compile_commands.json").read_bytes()).hexdigest())
PY
)"
echo "==> Configure ESP Clang analysis: $ANALYSIS_DIR"
IDF_TOOLCHAIN=clang BLOOMML_LOCAL_HTTP=1 BLOOMML_NATIVE_ADMIN_ASSET_CPP="$ASSET_CPP" \
  STAGE27C_BUILD_DIR="$ANALYSIS_DIR" GROWBOX_STAGE28_SERVICE_CONSOLE_ENABLED=0 \
  bash "$ROOT/scripts/stage27c_crowpanel.sh" configure
python - <<'PY'
import json
import os
import shlex
from pathlib import Path

root = Path.cwd() / "src"
def load(path):
    entries = json.loads(path.read_text())
    return {
        str(Path(e["file"]).resolve()): e
        for e in entries
        if Path(e["file"]).resolve().is_relative_to(root)
    }
gcc = load(Path("build/idf-gate-production-http/compile_commands.json"))
clang = load(Path(os.environ["ANALYSIS_DIR"]) / "compile_commands.json")
assert gcc and gcc.keys() == clang.keys(), (sorted(gcc.keys() - clang.keys()), sorted(clang.keys() - gcc.keys()))
for entry in clang.values():
    args = entry.get("arguments") or shlex.split(entry["command"])
    assert "clang" in Path(args[0]).name, args[0]
print("ESP_CLANG_SOURCE_PARITY", len(clang))
PY
# ESP-IDF writes warnings.txt in the project root. Retain the report alongside
# the analysis database, including on failure; never overwrite existing reports.
rc=0
IDF_TOOLCHAIN=clang idf.py -B "$ANALYSIS_DIR" clang-check --exit-code src \
  > "$ANALYSIS_DIR/clang-check.log" 2>&1 || rc=$?
if [[ -f "$ROOT/warnings.txt" ]]; then
  mv "$ROOT/warnings.txt" "$ANALYSIS_DIR/warnings.txt"
fi
python - <<'PY'
import os
from pathlib import Path
p = Path(os.environ["ANALYSIS_DIR"]) / "clang-check.log"
lines = p.read_text(errors="replace").splitlines()
errors = [l for l in lines if "error:" in l or "Error while processing" in l]
print("ESP_CLANG_LOG", p, "diagnostic_error_lines", len(errors), "warning_lines", sum("warning:" in l for l in lines))
for line in errors[:40]:
    print(line)
PY
test "$GCC_DIGEST" = "$(python - <<'PY'
import hashlib
from pathlib import Path
print(hashlib.sha256(Path("build/idf-gate-production-http/compile_commands.json").read_bytes()).hexdigest())
PY
)"
echo "PRODUCTION_DATABASE_UNCHANGED"
exit "$rc"

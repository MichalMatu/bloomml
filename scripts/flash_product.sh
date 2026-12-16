#!/usr/bin/env bash
# Follow AGENTS.md: registered board, qualified image, exclusive access,
# standing unloaded-bench scope and applicable safe-start behavior.
# Physical output qualification is separate. No raw output commands.
set -euo pipefail
cd "$(git rev-parse --show-toplevel)"
port="${1:-}"
receipt="${2:-}"
[[ "$port" == /dev/cu.usbserial-110 && -n "$receipt" ]] || {
  echo "Specify registered PORT and current quality gate REPORT directory." >&2
  exit 2
}
sha="$(python3 scripts/quality_report.py verify-product "$receipt")"
[[ "$(git ls-remote origin refs/heads/main | cut -f1)" == "$sha" ]]
source scripts/source_idf.sh
image=build/idf-gate-production-http/growbox_ml_controller.bin
partition=build/idf-gate-production-http/partition_table/partition-table.bin
[[ -c "$port" ]]
serial() {
  local open_rc=0 opened
  opened="$(lsof "$port" /dev/tty.usbserial-110 2>&1)" || open_rc=$?
  [[ "$open_rc" == 1 && -z "$opened" ]] || {
    echo "Exclusive serial access not established." >&2
    return 1
  }
  python -m esptool --chip esp32s3 --port "$port" "$@"
}
identity="$(serial --baud 115200 chip_id)"
printf '%s\n' "$identity"
grep -Fq 'MAC: a0:85:e3:f9:fc:14' <<<"$identity"
# No partition or NVS writes. Refuse an unexpected installed layout.
serial --baud 460800 verify_flash 0x8000 "$partition"
[[ "$(python3 scripts/quality_report.py verify-product "$receipt")" == "$sha" ]]
serial --baud 460800 write_flash --flash_mode dio --flash_freq 80m --flash_size 8MB 0x10000 "$image"
serial --baud 460800 verify_flash 0x10000 "$image" 0x8000 "$partition"
echo "Installed $sha; live qualification is separate."

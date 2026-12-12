#!/usr/bin/env bash
# Explicit developer verification; never a publication receipt.
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"
cd "$ROOT"
PY="$ROOT/.venv/bin/python"
scope="${1:-}"
case "$scope" in
  docs) make check-docs ;;
  tooling) "$PY" -m pytest -q tests/test_q1_foundation.py tests/test_q1_gates.py
           bash scripts/check_architecture.sh; make check-docs ;;
  backend) make test-host ;;
  frontend) pnpm --dir web gate ;;
  firmware) make build-crowpanel ;;
  research) shift
            [[ $# -gt 0 ]] || exit 2
            for p in "$@"; do [[ "$p" == tests/test_*.py && -f "$p" ]] || exit 2; done
            "$PY" -m pytest -q -m "not hardware" "$@" ;;
  lab) make test-lab ;;
  *) echo "usage: make check-scoped SCOPE=docs|tooling|backend|frontend|firmware|lab; research: bash scripts/check_scoped.sh research tests/test_*.py" >&2; exit 2 ;;
esac
echo "SCOPED PASS: $scope (not publication qualification)"

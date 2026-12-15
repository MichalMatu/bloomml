#!/usr/bin/env bash
# Compatibility entrypoint; production has one build path.
set -euo pipefail
ROOT="$(git rev-parse --show-toplevel)"
exec bash "$ROOT/scripts/build_product.sh"

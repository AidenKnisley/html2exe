#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
if [[ ! -x "$ROOT/build/html2exe" ]]; then
  echo "C++ tool is missing. Run ./scripts/setup.sh first." >&2
  exit 1
fi
exec "$ROOT/build/html2exe" "$@"

#!/usr/bin/env bash
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"

cmake -S "$ROOT" -B "$ROOT/build" -DCMAKE_BUILD_TYPE=Release >/dev/null
cmake --build "$ROOT/build" --parallel
"$ROOT/build/html2exe" version
"$ROOT/build/html2exe" help >/dev/null
node --check "$ROOT/electron/main.js"
node --check "$ROOT/electron/preload.js"
node --check "$ROOT/electron/renderer.js"
python3 -m json.tool "$ROOT/package.json" >/dev/null

echo "Static checks passed. An actual Electron package build needs npm dependencies installed and internet access on the first run."

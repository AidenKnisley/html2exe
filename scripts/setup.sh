#!/usr/bin/env bash
set -euo pipefail

ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
cd "$ROOT"

command -v g++ >/dev/null 2>&1 || {
  echo "Missing g++. On Linux Mint run: sudo apt install build-essential" >&2
  exit 1
}
command -v cmake >/dev/null 2>&1 || {
  echo "Missing CMake. On Linux Mint run: sudo apt install cmake" >&2
  exit 1
}
command -v node >/dev/null 2>&1 || {
  echo "Missing Node.js. Install Node.js 26 LTS, then rerun this script." >&2
  exit 1
}
command -v npm >/dev/null 2>&1 || {
  echo "Missing npm. Install it with Node.js, then rerun this script." >&2
  exit 1
}

NODE_VERSION="$(node -p 'process.versions.node')"
NODE_MAJOR="${NODE_VERSION%%.*}"
NODE_REST="${NODE_VERSION#*.}"
NODE_MINOR="${NODE_REST%%.*}"
if (( NODE_MAJOR < 22 || (NODE_MAJOR == 22 && NODE_MINOR < 12) )); then
  echo "Node.js $NODE_VERSION is too old for this Electron version." >&2
  echo "Install Node.js 26 LTS (the project uses .nvmrc), then rerun ./scripts/setup.sh." >&2
  exit 1
fi

echo "[1/2] Building the C++ command-line tool..."
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --parallel

echo
echo "[2/2] Installing Electron GUI dependencies..."
npm install --no-audit --no-fund

chmod +x build/html2exe

echo
echo "Setup complete. Try:"
echo "  ./build/html2exe help"
echo "  ./build/html2exe check"
echo "  ./build/html2exe gui"
echo "  npm run gui"

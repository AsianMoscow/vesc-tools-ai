#!/usr/bin/env bash
# Run build + automated tests (Linux development verification).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-linux}"
QT_HOST_PATH="${QT_HOST_PATH:-/home/opencode/toolchain/qt-host/6.12.0/gcc_64}"
BUILD_DIR="$BUILD_DIR" "$ROOT/scripts/build.sh"
export LD_LIBRARY_PATH="$QT_HOST_PATH/lib${LD_LIBRARY_PATH:+:$LD_LIBRARY_PATH}"
"$BUILD_DIR/motor-cli-tests"

#!/usr/bin/env bash
# Cross-build Windows x64 motor-cli.exe from Linux with clang + lld + xwin.
# Linux is used only as a build host; the produced artifact targets Windows x64.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-win}"
TOOLCHAIN_ROOT="${TOOLCHAIN_ROOT:-/home/opencode/toolchain}"
QT_WIN_PATH="${QT_WIN_PATH:-$TOOLCHAIN_ROOT/qt-win-tmp}"
QT_HOST_PATH="${QT_HOST_PATH:-$TOOLCHAIN_ROOT/qt-host/6.12.0/gcc_64}"
CMAKE_BIN="${CMAKE_BIN:-$TOOLCHAIN_ROOT/cmake/bin/cmake}"
NINJA_BIN="${NINJA_BIN:-$TOOLCHAIN_ROOT/tools/ninja}"
export PATH="$TOOLCHAIN_ROOT/llvm20/root/usr/lib/llvm-20/bin:$TOOLCHAIN_ROOT/llvm/usr/bin:$PATH"
"$CMAKE_BIN" -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_TOOLCHAIN_FILE="$ROOT/cmake/toolchain-windows-x64.cmake" \
  -DCMAKE_BUILD_TYPE=Release \
  -DCMAKE_TRY_COMPILE_CONFIGURATION=Release \
  -DMOTOR_CLI_BUILD_TESTS=OFF \
  -DCMAKE_PREFIX_PATH="$QT_WIN_PATH" \
  -DQT_HOST_PATH="$QT_HOST_PATH" \
  -DCMAKE_MAKE_PROGRAM="$NINJA_BIN" \
  -DTOOLCHAIN_ROOT="$TOOLCHAIN_ROOT"
"$CMAKE_BIN" --build "$BUILD_DIR" -j2
echo "Built: $BUILD_DIR/bin/motor-cli.exe"

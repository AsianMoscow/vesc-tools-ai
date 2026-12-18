#!/usr/bin/env bash
# Build motor-cli on Linux (development verification build; MVP target is Windows x64).
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-linux}"
BUILD_TYPE="${BUILD_TYPE:-Release}"
QT_HOST_PATH="${QT_HOST_PATH:-/home/opencode/toolchain/qt-host/6.12.0/gcc_64}"
TOOLCHAIN_ROOT="${TOOLCHAIN_ROOT:-/home/opencode/toolchain}"
CC_BIN="${CC_BIN:-$TOOLCHAIN_ROOT/llvm/usr/bin/clang-18}"
CXX_BIN="${CXX_BIN:-$TOOLCHAIN_ROOT/llvm/usr/bin/clang++-18}"
GCC_INSTALL_DIR="${GCC_INSTALL_DIR:-$TOOLCHAIN_ROOT/sysroot/usr/lib/gcc/x86_64-linux-gnu/13}"
CMAKE_BIN="${CMAKE_BIN:-$TOOLCHAIN_ROOT/cmake/bin/cmake}"
NINJA_BIN="${NINJA_BIN:-$TOOLCHAIN_ROOT/tools/ninja}"
export PATH="$TOOLCHAIN_ROOT/llvm/usr/bin:$PATH"
"$CMAKE_BIN" -S "$ROOT" -B "$BUILD_DIR" -G Ninja \
  -DCMAKE_BUILD_TYPE="$BUILD_TYPE" \
  -DCMAKE_C_COMPILER="$CC_BIN" \
  -DCMAKE_CXX_COMPILER="$CXX_BIN" \
  -DCMAKE_CXX_FLAGS="--gcc-install-dir=$GCC_INSTALL_DIR" \
  -DCMAKE_PREFIX_PATH="$QT_HOST_PATH" \
  -DCMAKE_MAKE_PROGRAM="$NINJA_BIN" \
  -DMOTOR_CLI_BUILD_TESTS=ON
"$CMAKE_BIN" --build "$BUILD_DIR" -j2
echo "Built: $BUILD_DIR/bin/motor-cli"

#!/usr/bin/env bash
# Assemble a Windows x64 portable directory from cross-build output.
# Runtime DLLs must be supplied in QT_WIN_PATH/bin or EXTRA_DLL_DIR; missing ones are reported.
set -euo pipefail
ROOT="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
BUILD_DIR="${BUILD_DIR:-$ROOT/build-win}"
QT_WIN_PATH="${QT_WIN_PATH:-/home/opencode/toolchain/qt-win-tmp}"
OUT_DIR="${OUT_DIR:-$ROOT/dist/motor-cli-win64}"
EXTRA_DLL_DIR="${EXTRA_DLL_DIR:-}"
mkdir -p "$OUT_DIR"
cp "$BUILD_DIR/bin/motor-cli.exe" "$OUT_DIR/"
cp "$ROOT/LICENSE" "$OUT_DIR/LICENSE"
cat > "$OUT_DIR/NOTICES.md" <<'NOTE'
# NOTICES

motor-cli (vesc-tools-ai) is a CLI wrapper around components of VESC Tool.

VESC Tool is Copyright Benjamin Vedder and licensed under GPL-3.0-or-later.
This is not an official VESC Tool build and is not endorsed by the VESC project.
Source: https://github.com/AsianMoscow/vesc-tools-ai (submodule upstream/vesc_tool pinned).

Bundled runtime components:
- Qt runtime DLLs (Qt6Core.dll, Qt6Network.dll, Qt6SerialPort.dll) are subject to the
  Qt license (LGPL-3.0/GPL-3.0/commercial).
- Microsoft Visual C++ runtime DLLs (VCRUNTIME140.dll, VCRUNTIME140_1.dll,
  MSVCP140.dll, MSVCP140_1.dll) come from the Visual C++ Redistributable.
- icuuc.dll is the ICU common library provided with Windows.
NOTE
MISSING=""
for dll in Qt6Core.dll Qt6Network.dll Qt6SerialPort.dll VCRUNTIME140.dll VCRUNTIME140_1.dll MSVCP140.dll MSVCP140_1.dll icuuc.dll; do
  if [ -f "$QT_WIN_PATH/bin/$dll" ]; then
    cp "$QT_WIN_PATH/bin/$dll" "$OUT_DIR/"
  elif [ -n "$EXTRA_DLL_DIR" ] && [ -f "$EXTRA_DLL_DIR/$dll" ]; then
    cp "$EXTRA_DLL_DIR/$dll" "$OUT_DIR/"
  else
    MISSING="$MISSING $dll"
  fi
done
if [ -n "$MISSING" ]; then
  echo "Package incomplete, missing runtime DLLs:$MISSING" >&2
  printf 'Missing runtime DLLs:%s\n' "$MISSING" > "$OUT_DIR/MISSING_RUNTIME.txt"
  exit 1
fi
rm -f "$OUT_DIR/MISSING_RUNTIME.txt"
echo "Packaged: $OUT_DIR"

#!/bin/sh
# Optional Linux/macOS-to-Windows x64 build. The normal Windows build is build.cmd.
set -eu
cd "$(dirname "$0")/.."
ZIG=${ZIG:-zig}
OUT=${1:-release/CursorTrail.exe}
TMP_DIR=$(mktemp -d)
trap 'rm -rf "$TMP_DIR"' EXIT HUP INT TERM
mkdir -p "$(dirname "$OUT")"
"$ZIG" rc /nologo /I. /fo "$TMP_DIR/app.res" app.rc
"$ZIG" c++ -target x86_64-windows-gnu -std=c++20 -O2 -s -Wall -Wextra -municode \
  -DUNICODE -D_UNICODE -DNOMINMAX -DWIN32_LEAN_AND_MEAN -I src \
  src/main.cpp src/config.cpp src/input.cpp src/overlay.cpp src/renderer.cpp \
  src/settings.cpp src/startup.cpp src/startup_template.cpp src/trail.cpp src/tray.cpp "$TMP_DIR/app.res" \
  -ld3d11 -ldxgi -ldwmapi -ldcomp -ld3dcompiler_47 -luser32 -lgdi32 -lshell32 -lole32 -loleaut32 -ladvapi32 \
  -Wl,--subsystem,windows -o "$TMP_DIR/CursorTrail.exe"
cp "$TMP_DIR/CursorTrail.exe" "$OUT"
printf 'Built %s\n' "$OUT"

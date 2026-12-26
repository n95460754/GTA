#!/usr/bin/env bash
# Builds the Windows x64/x86 versions (cross-compiled) and zips them for distribution.
set -euo pipefail
cd "$(dirname "$0")/.."
./Build/build_windows_cross.sh
VER="${VER:-0.5.0}"
mkdir -p Build/package
for A in x64 x86; do
  D="Build/package/NextGenOpenWorld-$VER-windows-$A"
  rm -rf "$D"; mkdir -p "$D"
  cp "Build/windows-$A/NextGenOpenWorld.exe" "Build/windows-$A/SDL2.dll" "$D/"
  cp README.md "$D/README.md"
  mkdir -p "$D/Assets" && cp -r Assets/Textures Assets/Models "$D/Assets/"
  printf '@echo off\r\nstart "" "%%~dp0NextGenOpenWorld.exe" --legacy\r\n' > "$D/Play (old PC - legacy graphics).bat"
  printf '@echo off\r\ncd /d "%%~dp0"\r\nNextGenOpenWorld.exe --selftest > selftest_result.txt 2>&1\r\ntype selftest_result.txt\r\npause\r\n' > "$D/Run self-test.bat"
  cat > "$D/HOW_TO_PLAY.txt" <<'TXT'
NEXT GEN OPEN WORLD - Solmar Bay (Windows build)

1. Keep NextGenOpenWorld.exe and SDL2.dll in the same folder.
2. Double-click NextGenOpenWorld.exe and press ENTER on the title screen.
3. Old or weak PC / black window?  Use "Play (old PC - legacy graphics).bat".

Controls: WASD move/drive, mouse look, F enter/exit vehicle, E interact,
LMB shoot, RMB aim, Space jump/handbrake, Shift sprint, V camera, R radio,
M map, Esc pause menu (quality settings, save, load), F5 quick save, F9 load.
Gamepads (XInput / SDL compatible) are supported.

Saves and settings: %APPDATA%\NextGenOpenWorld\SolmarBay\
Requires a GPU driver with OpenGL 3.3 (or OpenGL 1.1 for legacy mode).
TXT
  (cd Build/package && rm -f "$(basename "$D").zip" && python3 -c "import shutil,sys; shutil.make_archive(sys.argv[1], 'zip', '.', sys.argv[1])" "$(basename "$D")")
  echo "Packaged: $D.zip"
done

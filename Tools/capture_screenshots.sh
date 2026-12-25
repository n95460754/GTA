#!/usr/bin/env bash
# Render every scene preset to PNG through Xvfb (works without a GPU via Mesa llvmpipe).
set -euo pipefail
cd "$(dirname "$0")/.."
OUT=Build/screenshots; mkdir -p "$OUT"
BIN=./Build/linux/NextGenOpenWorld
run() { xvfb-run -a -s "-screen 0 1280x720x24" "$BIN" --no-audio --screenshot="$OUT/$1.png" --scene="$2" --time="$3" --weather="$4" --frames="${5:-90}" "${@:6}"; }
run street      street    11   clear
run night_drive drive     21.5 clear
run storm       drive     22   storm
run chase       chase     23   clear 700
run penthouse   penthouse 17.6 clear 40
run heli        heli      20.5 cloudy 60
run beach       beach     7.2  clear 40
run legacy      drive     12   clear 60 --legacy
echo "Screenshots in $OUT/"

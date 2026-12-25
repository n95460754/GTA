#!/usr/bin/env bash
# Rough per-profile frame cost using the screenshot path (includes simulation; software GL if no GPU).
set -euo pipefail
cd "$(dirname "$0")/.."
BIN=./Build/linux/NextGenOpenWorld
FRAMES=120
for p in ultra high medium low legacy; do
  s=$(date +%s.%N)
  xvfb-run -a -s "-screen 0 1280x720x24" "$BIN" --no-audio --profile=$p --screenshot=/tmp/ngow_bench_$p.png \
    --frames=$FRAMES --scene=drive --time=21 --weather=rain > /tmp/ngow_bench.log 2>&1
  e=$(date +%s.%N)
  printf "%-7s %7.1f ms/frame  %s\n" "$p" "$(echo "($e-$s)*1000/$FRAMES" | bc -l)" "$(grep -o '[0-9]* draw calls, [0-9]* instances' /tmp/ngow_bench.log)"
done

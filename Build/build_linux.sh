#!/usr/bin/env bash
# Native Linux release build + tests. Usage: ./Build/build_linux.sh [Debug|Release]
set -euo pipefail
cd "$(dirname "$0")/.."
TYPE="${1:-Release}"
GEN=""
command -v ninja >/dev/null && GEN="-G Ninja"
cmake -S . -B Build/linux $GEN -DCMAKE_BUILD_TYPE="$TYPE"
cmake --build Build/linux -j"$(nproc 2>/dev/null || echo 4)"
echo "Built: Build/linux/NextGenOpenWorld"

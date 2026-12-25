#!/usr/bin/env bash
# Build, then run unit tests and the headless gameplay self-test.
set -euo pipefail
cd "$(dirname "$0")/.."
./Build/build_linux.sh
./Build/linux/ngow_tests
./Build/linux/NextGenOpenWorld --selftest=150

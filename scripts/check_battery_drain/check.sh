#!/bin/bash
# Host check of the battery drain-rate estimator.
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; W="$D/../../worktrees/core-build"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
PATH="$D/../../build/sysroot/usr/bin:$PATH" LD_LIBRARY_PATH="$D/../../build/sysroot/usr/lib/x86_64-linux-gnu:$D/../../build/sysroot/usr/lib/llvm-18/lib" clang -std=c23 -O2 -Wall -DCONFIG_SERVICE_BATTERY_LOW_POWER_PERCENT=5 -DCONFIG_SERVICE_BATTERY_CAPACITY_HOURS=72 -I"$W/include" -I"$W/pebble/include" -o "$T/t" "$D/check.c" "$W/pebble/apps/common/services/battery/voltage/battery_drain.c" && "$T/t"

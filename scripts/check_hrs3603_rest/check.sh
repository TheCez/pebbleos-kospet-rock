#!/bin/bash
# Off-wrist rest of the HRS3603 driver, on a simulated sensor.
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; W="$D/../../worktrees/core-build"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
mkdir -p "$T/pbl/drivers/sensor/ppg"; cp "$W/include/pbl/drivers/sensor/ppg/hrs3603_alg.h" "$T/pbl/drivers/sensor/ppg/"
strip() { sed -E '/^#include [<"](pbl\/(d|k|u)|pebble|PBL)/{/hrs3603_alg\.h/!d}; /^#include PBL_DT/d; /^#pragma once/d' "$1"; }
strip "$W/include/pbl/drivers/sensor/ppg/hrs3603.h" > "$T/hrs3603.h.inc"
strip "$W/drivers/sensor/ppg/hrs3603.c" > "$T/hrs3603.c.inc"
strip "$W/drivers/sensor/ppg/hrs3603_alg.c" > "$T/hrs3603_alg.c.inc"
gcc -O1 -g -fsanitize=address,undefined -w -I"$T" -I"$D/../check_hrs3603/stub" -I"$D/../check_hrs3603" -o "$T/test" "$D/test.c" -lm
ASAN_OPTIONS=detect_leaks=0 "$T/test"

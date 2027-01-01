#!/bin/bash
# HRS3603 heart-rate benchmark: old (autocorrelation) vs new (spectral) estimator on synthetic
# PPG/accelerometer streams; `bench.sh rec.csv` replays a recording instead.
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
W="$D/../../worktrees/core-build"
mkdir -p "$T/pbl/drivers/sensor/ppg"
cp "$W/include/pbl/drivers/sensor/ppg/hrs3603_alg.h" "$T/pbl/drivers/sensor/ppg/"
cp "$W/drivers/sensor/ppg/hrs3603_alg.c" "$T/hrs3603_alg_src.inc"
gcc -O2 -Wall -Wextra -Wno-unused-parameter -Wno-missing-field-initializers -I"$T" -I"$D" -I"$D/stub" -o "$T/bench" "$D/bench.c" -lm
"$T/bench" "$@"

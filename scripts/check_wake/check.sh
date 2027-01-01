#!/bin/bash
# Host check of the stock-style "look at the watch" wake (scripted wrist poses).
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
sed -n '/^#define LOOK_LEVEL_MG/,/^}/p' "$D/../../worktrees/core-build/drivers/sensor/accel/sc7a20.c" > "$T/look.inc"
gcc -O2 -Wall -Wno-unused-function -I"$T" -o "$T/t" "$D/check.c" && "$T/t"

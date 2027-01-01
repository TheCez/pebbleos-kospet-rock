#!/bin/bash
# Host check of the Rock button scheme (drivers/input/gpio_keys_hold.c: tap/hold codes, both
# buttons = held Select). The upstream debouncer in gpio_keys.c only feeds it the pressed level.
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
cp "$D/../../worktrees/core-build/drivers/input/gpio_keys_hold.c" "$T/gpio_keys_src.c"
gcc -std=c2x -Wall -Wno-unused-function -I"$D/stub" -I"$T" -o "$T/t" "$D/check.c" && "$T/t"

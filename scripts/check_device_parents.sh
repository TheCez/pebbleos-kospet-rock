#!/bin/bash
# Every device on a bus must name the bus as its parent, or it initialises before the bus and is
# "not present" (blank screen, 2027-01-01). Usage: check_device_parents.sh <elf>
set -euo pipefail
P="$(cd "$(dirname "$0")/.." && pwd)"; GDB="$(find -L "$P"/.sdk* -name arm-none-eabi-gdb | head -1)"
args=()
for d in display:spi3 touchscreen:i2c1 sc7a20:i2c1 ppg:i2c1 flash0:qspi; do
  args+=(-ex "printf \"${d%%:*} %d\\n\", (unsigned)((struct pbl_device *)&dt_${d%%:*})->parent == (unsigned)&dt_${d##*:}")
done
out="$("$GDB" -batch -nx "${args[@]}" "$1" 2>&1 | grep -v 'No symbol "dt_ppg"')" # pt2_color has no heart rate
echo "$out" | tr '\n' ' '; echo
if echo "$out" | grep -q "^display 1" && ! echo "$out" | grep -qE " 0$"; then echo "DEVICE_PARENTS_OK"; else echo "DEVICE_PARENTS_FAILED"; exit 1; fi

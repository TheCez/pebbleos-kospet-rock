#!/bin/bash
# Host check of CONFIG_DISPLAY_SITRONIX_ST7789_CRISP: the driver's row code vs a per-pixel
# reference (both rotations), and every 1-px vertical line becomes exactly 2 px.
set -euo pipefail
P="$(cd "$(dirname "$0")/.." && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
sed -n '/^static inline uint8_t prv_crisp_mid/,/^#endif/p' \
  "$P/worktrees/core-build/drivers/display/sitronix_st7789/sitronix_st7789.c" | sed '$d' > "$T/crisp_body.inc"
gcc -O2 -Wall -I"$T" -o "$T/t" "$P/scripts/check_crisp_row.c" && "$T/t"

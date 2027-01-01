#!/bin/bash
# Builds the asset installer DFU zip for a resource pack. Usage: build.sh <pack.pbpack> <out.zip>
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; P="$(cd "$D/.." && pwd)"
PACK="$(realpath "$1")"; OUT="$(realpath -m "$2")"; W="$(mktemp -d)"; trap 'rm -rf "$W"' EXIT
T="$P/.sdk/arm-none-eabi/bin/arm-none-eabi"
gcc -O1 -g -fsanitize=address,undefined -Wall -Wextra -Wno-unused-value -o "$W/test" "$D/test.c"
ASAN_OPTIONS=detect_leaks=0 "$W/test" "$PACK"
sed "s|PACK_FILE|\\\\\"$PACK\\\\\"|" "$D/main.c" > "$W/main.c"
"$T-gcc" -mcpu=cortex-m4 -mthumb -mfloat-abi=soft -Os -ffreestanding -fno-tree-loop-distribute-patterns -nostdlib \
  -Wall -Wextra -Werror -Wno-override-init -I"$D" -T "$D/link.ld" -Wl,--gc-sections "$W/main.c" -o "$W/a.elf"
"$T-objcopy" -O ihex "$W/a.elf" "$W/a.hex"; "$T-objcopy" -O binary "$W/a.elf" "$W/a.bin"
grep -qF "" "$PACK" && python3 - "$W/a.bin" "$PACK" <<'PY'
import sys
b,p=(open(f,'rb').read() for f in sys.argv[1:]); assert p in b, "pack not in the image"
print("image %d bytes, code %d" % (len(b), len(b)-len(p)))
PY
rm -f "$OUT"; mkdir -p "$(dirname "$OUT")"
"$HOME/.nrfutil/bin/nrfutil" nrf5sdk-tools pkg generate "$OUT" --application "$W/a.hex" --application-version 0xff \
  --hw-version 52 --sd-req 0xa9,0xb6,0xae --key-file "$P/keys/espruino_dfu_private_key.pem" >/dev/null
python3 "$P/scripts/rock_dfu_check.py" "$OUT" "$W/a.elf" "$P/keys/espruino_dfu_private_key.pem"
cp "$W/a.elf" "${OUT%.zip}.elf"; ( cd "$(dirname "$OUT")" && sha256sum "$(basename "$OUT")" )

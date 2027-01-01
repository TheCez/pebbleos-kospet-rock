#!/bin/bash
# Package the Rock PebbleOS build: app-only Nordic DFU zip (same contract as the Rock Espruino
# package) + an Espruino Web IDE script that writes the system resource pack into external flash.
set -euo pipefail
P="$(cd "$(dirname "$0")/.." && pwd)"; B="${ROCK_BUILD:-$P/worktrees/core-build/build/rock}"; O="${ROCK_OUT:-$P/build/rock_release}"
T="$P/.sdk-0.1.21/arm-pebbleos-eabi/bin/arm-pebbleos-eabi"; mkdir -p "$O"
# Flash image only (the ELF's .retained RAM section must not reach the package).
"$T-objcopy" -I binary -O ihex --change-addresses=0x26000 "$B/pebbleos.bin" "$O/pebbleos_rock_app.hex"
cp "$B/pebbleos.elf" "$O/pebbleos_rock.elf"; cp "$B/pebbleos.bin" "$O/pebbleos_rock.bin"
cp "$B/system_resources.pbpack" "$O/system_resources.pbpack"
rm -f "$O/pebbleos_rock_dfu.zip"
"$HOME/.nrfutil/bin/nrfutil" nrf5sdk-tools pkg generate "$O/pebbleos_rock_dfu.zip" --application "$O/pebbleos_rock_app.hex" \
  --application-version 0xff --hw-version 52 --sd-req 0xa9,0xb6,0xae --key-file "$P/keys/espruino_dfu_private_key.pem"
python3 "$P/scripts/check_rock_ram_layout.py" "$B" "$T-nm"
python3 "$P/scripts/rock_dfu_check.py" "$O/pebbleos_rock_dfu.zip" "$O/pebbleos_rock.elf" "$P/keys/espruino_dfu_private_key.pem"
python3 "$P/scripts/make_resource_provisioner.py" "$O/system_resources.pbpack" "$O/provision_resources_espruino.js"
( cd "$O" && sha256sum pebbleos_rock_dfu.zip system_resources.pbpack provision_resources_espruino.js > SHA256SUMS )
cat "$O/SHA256SUMS"

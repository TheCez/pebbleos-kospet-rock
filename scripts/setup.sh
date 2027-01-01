#!/bin/bash
# Gets what the build needs besides PebbleOS and its SDK: the signing key, Nordic's packaging tool, Python modules.
set -euo pipefail
. "$(dirname "$0")/env.sh"
command -v arm-pebbleos-eabi-gcc >/dev/null || { echo "PebbleOS SDK missing: https://github.com/coredevices/PebbleOS-SDK (version: SDK_VERSION in PebbleOS)"; exit 1; }
# Espruino's development key, public on purpose: the Rock's bootloader only takes packages signed with it
if [ ! -f "$ROCK_KEY" ]; then
  mkdir -p "$(dirname "$ROCK_KEY")"
  curl -sSfL -o "$ROCK_KEY" https://raw.githubusercontent.com/espruino/Espruino/1bc4ba13848e45c010261e36b713dac5d20d0b9c/targets/nrf5x_dfu/dfu_private_key.pem
fi
echo "9ff2a21ce9e8aaaf952e373f90566f65cc0608774ad4a6224468f24886d9cc0e  $ROCK_KEY" | sha256sum -c --quiet
if [ ! -x "$ROCK_NRFUTIL" ]; then
  mkdir -p "$(dirname "$ROCK_NRFUTIL")"
  curl -sSfL -o "$ROCK_NRFUTIL" https://files.nordicsemi.com/artifactory/swtools/external/nrfutil/executables/x86_64-unknown-linux-gnu/nrfutil
  chmod +x "$ROCK_NRFUTIL"
fi
# Its first run sometimes answers "Resource temporarily unavailable"
for i in 1 2 3; do
  "$ROCK_NRFUTIL" nrf5sdk-tools --version >/dev/null 2>&1 && break
  "$ROCK_NRFUTIL" install nrf5sdk-tools >/dev/null || sleep 5
done
"$ROCK_NRFUTIL" nrf5sdk-tools --version >/dev/null || { echo "nrfutil nrf5sdk-tools can't be installed"; exit 1; }
"$ROCK_PY" -c 'import cryptography, unicorn' 2>/dev/null || "$ROCK_PY" -m pip install -q cryptography unicorn
[ -x "$UPDATER/switcher/build.sh" ] || { echo "Rock Updater missing: clone it next to this folder, as $UPDATER"; exit 1; }
echo SETUP_OK

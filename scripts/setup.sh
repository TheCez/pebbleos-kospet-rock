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
# What Nordic offers is a starter, which puts the real tool into NRFUTIL_HOME/bin. Keep it out of there: in the real one's place it starts itself, endlessly
if ! "$ROCK_NRFUTIL" nrf5sdk-tools --version >/dev/null 2>&1; then
  T="$(mktemp -d)"
  curl -sSfL -o "$T/nrfutil" https://files.nordicsemi.com/artifactory/swtools/external/nrfutil/executables/x86_64-unknown-linux-gnu/nrfutil
  chmod +x "$T/nrfutil"; "$T/nrfutil" install nrf5sdk-tools >/dev/null; rm -rf "$T"
  "$ROCK_NRFUTIL" nrf5sdk-tools --version >/dev/null
fi
"$ROCK_PY" -c 'import cryptography, unicorn' 2>/dev/null || "$ROCK_PY" -m pip install -q cryptography unicorn
[ -x "$UPDATER/switcher/build.sh" ] || { echo "Rock Updater missing: clone it next to this folder, as $UPDATER"; exit 1; }
echo SETUP_OK

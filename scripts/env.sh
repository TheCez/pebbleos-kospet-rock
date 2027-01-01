# Sourced by the other scripts: where everything is.
P="$(cd "$(dirname "${BASH_SOURCE[0]}")/.." && pwd)"
. "$P/upstream.env"
W="${ROCK_TREE:-$P/worktrees/core-build}"          # PebbleOS with our patches
UPDATER="${ROCK_UPDATER:-$P/../rock-updater}"      # the Rock Updater repository: switcher and update file format
REAL_HOME="${REAL_HOME:-$HOME}"
[ -d "$P/.venv/bin" ] && PATH="$P/.venv/bin:$PATH"
if [ -d "$P/build/sysroot" ]; then # host tools without root, optional
  S="$P/build/sysroot"; PATH="$S/usr/bin:$S/usr/lib/llvm-18/bin:$PATH"
  export LD_LIBRARY_PATH="$S/usr/lib/x86_64-linux-gnu:$S/usr/lib/llvm-18/lib:${LD_LIBRARY_PATH:-}"
fi
# PebbleOS SDK: the version upstream asks for
if ! command -v arm-pebbleos-eabi-gcc >/dev/null; then
  for d in "$P"/.sdk-* /opt/pebbleos-sdk "$REAL_HOME"/pebbleos-sdk-*; do [ -f "$d/env.sh" ] && { . "$d/env.sh"; break; }; done
fi
export PATH
# For switcher/build.sh of Rock Updater too
export ROCK_ARM="${ROCK_ARM:-arm-pebbleos-eabi}" ROCK_PY="${ROCK_PY:-python3}" ROCK_KEY="${ROCK_KEY:-$P/keys/espruino_dfu_private_key.pem}"
export ROCK_NRFUTIL="${ROCK_NRFUTIL:-$REAL_HOME/.nrfutil/bin/nrfutil}" NRFUTIL_HOME="${NRFUTIL_HOME:-$REAL_HOME/.nrfutil}"

#!/bin/bash
# Puts the Rock's changes into a PebbleOS checkout. Usage: apply.sh [folder]   (default worktrees/core-build, cloned if missing)
set -euo pipefail
D="$(cd "$(dirname "$0")" && pwd)"; T="${1:-$D/worktrees/core-build}"
[ -d "$T" ] || git clone https://github.com/coredevices/PebbleOS.git "$T"
cd "$T"; git checkout -q -b rock-port e38adf1f9a22af70791050fa76a882456b6510f7
git apply --index "$D"/patches/*.patch
# Four emoji files that later PebbleOS versions dropped, from its own history
for n in 14 18 24 28; do f=EMOJI_${n}_LEGACY.pbf
  git show 8d44f7c71a5e3ea703c94b08293f62c0175d4ee1^:resources/normal/snowy/pbf/$f > pebble/apps/normal/resources/snowy/pbf/$f; done
git add -A pebble/apps/normal/resources; git submodule update --init --recursive
echo "Ready. Commit before building: the version comes from git."

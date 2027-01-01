#!/bin/bash
# The version of this firmware, as v4.48.0-001: PebbleOS's own version (upstream.env), and our maintenance number. That one starts at
# 001 with each new PebbleOS version, and only goes up when what's on the watch changes. Rock Updater shows 4.48.0.001.
set -euo pipefail
cd "$(dirname "${BASH_SOURCE[0]}")/.."; . ./upstream.env
[ "$(git rev-parse --is-shallow-repository)" = false ] || { echo "the version number needs the full history: git fetch --unshallow" >&2; exit 1; }
since="$(git log -1 --format=%H -G'^UPSTREAM_VERSION=' -- upstream.env)"
printf '%s-%03d\n' "$UPSTREAM_VERSION" $(($(git rev-list --count "${since:-HEAD}..HEAD" -- patches upstream.env asset_installer) + 1))

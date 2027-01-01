#!/bin/bash
# Moves the port to a newer PebbleOS: apply.sh, then `git rebase`. Usage: rebase.sh [revision]   (default: newest upstream)
# Exit 0: moved, patches/ and upstream.env rewritten. Exit 10: conflicts, left in the working folder: fix the files there,
# `git add` them, `git -c core.editor=true rebase --continue`, then scripts/refresh_patches.sh.
set -euo pipefail
. "$(dirname "$0")/env.sh"
bash "$P/apply.sh" --no-submodules
cd "$W"; git fetch -q --tags "$UPSTREAM_REPO" "$UPSTREAM_BRANCH"; new="$(git rev-parse "${1:-FETCH_HEAD}^{commit}")"
echo "REBASE ${UPSTREAM_REV:0:9} -> ${new:0:9}: $(git rev-list --count "$UPSTREAM_REV..$new") commits"
if ! git -c user.name="Rock port" -c user.email=rock-port@localhost rebase -q --onto "$new" "$UPSTREAM_REV" rock-port; then
  echo "CONFLICT in:"; git diff --name-only --diff-filter=U; exit 10
fi
bash "$P/scripts/refresh_patches.sh"

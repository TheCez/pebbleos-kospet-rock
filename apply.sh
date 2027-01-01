#!/bin/bash
# Gets PebbleOS at the revision of upstream.env and applies patches/ as one commit on the branch rock-port.
# The working folder is worktrees/core-build; a changed one is refused. Usage: apply.sh
set -euo pipefail
. "$(dirname "$0")/scripts/env.sh"
[ -e "$W/.git" ] || git clone -q --filter=blob:none "$UPSTREAM_REPO" "$W"
cd "$W"
[ -z "$(git status --porcelain --ignore-submodules=all)" ] || { echo "$W has changes: save them with scripts/refresh_patches.sh, or remove them"; exit 1; }
git cat-file -e "$UPSTREAM_REV^{commit}" 2>/dev/null || git fetch -q --tags "$UPSTREAM_REPO" "$UPSTREAM_BRANCH"
git checkout -q -B rock-port "$UPSTREAM_REV"
git apply --index --whitespace=nowarn "$P"/patches/*.patch
# Four emoji files that later PebbleOS versions dropped, from its own history
for n in 14 18 24 28; do f=EMOJI_${n}_LEGACY.pbf
  git show 8d44f7c71a5e3ea703c94b08293f62c0175d4ee1^:resources/normal/snowy/pbf/$f > pebble/apps/normal/resources/snowy/pbf/$f; done
git add pebble/apps/normal/resources
# Same content, same commit: the version on the watch says which patches it has
D="$(git log -1 --format=%cI)"
GIT_AUTHOR_DATE="$D" GIT_COMMITTER_DATE="$D" git -c user.name="Rock port" -c user.email=rock-port@localhost commit -q --no-verify -m "Kospet Rock port"
# The version on the watch
git tag -l "$UPSTREAM_VERSION-[0-9][0-9][0-9]*" 'v*-rock*' | xargs -r git tag -d >/dev/null
GIT_COMMITTER_DATE="$D" git -c user.name="Rock port" -c user.email=rock-port@localhost tag -a -m "Kospet Rock port" "$(bash "$P/scripts/version.sh")"
[ "${1:-}" = --no-submodules ] || git submodule update -q --init --recursive --depth 1 --jobs 8
echo "APPLIED $(git describe --always) on ${UPSTREAM_REV:0:9}"

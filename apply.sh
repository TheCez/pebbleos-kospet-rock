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
# The version on the watch, as v4.48.0-rock16: upstream's, and a number that only goes up, and only when what's
# on the watch changes (commits to the patches), so that Rock Updater never offers the same thing twice
[ "$(git -C "$P" rev-parse --is-shallow-repository)" = false ] || { echo "the version number needs the full history: git fetch --unshallow"; exit 1; }
base="$(git describe --tags --abbrev=0 --match 'v[0-9]*' --exclude '*-*' "$UPSTREAM_REV")"
git tag -l 'v*-rock*' | xargs -r git tag -d >/dev/null
GIT_COMMITTER_DATE="$D" git -c user.name="Rock port" -c user.email=rock-port@localhost tag -a -m "Kospet Rock port" "$base-rock$(git -C "$P" rev-list --count HEAD -- patches upstream.env asset_installer)"
[ "${1:-}" = --no-submodules ] || git submodule update -q --init --recursive --depth 1 --jobs 8
echo "APPLIED $(git describe --always) on ${UPSTREAM_REV:0:9}"

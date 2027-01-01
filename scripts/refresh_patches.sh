#!/bin/bash
# Writes the changes in the working folder back into patches/ and upstream.env. Commit there or not: both count.
set -euo pipefail
. "$(dirname "$0")/env.sh"
cd "$W"
[ ! -d "$(git rev-parse --git-path rebase-merge)" ] || { echo "a rebase is still open: git rebase --continue"; exit 1; }
git grep -nE '^(<<<<<<<|>>>>>>>) ' -- . ':!*.md' ':!*.rst' && { echo "conflict markers left"; exit 1; }
base="$(git merge-base HEAD "$(git log --format=%H -1 --author='^Rock port' 2>/dev/null)^" )"   # the commit below ours
git add -A
d() { git diff --cached --full-index "$base" -- "${@:2}" ':!*.pbf' > "$P/patches/$1.patch"; }
d 0001-board-and-soc boards soc tools third_party cmake
d 0002-drivers drivers include kernel lib subsys
d 0003-system pebble
rest="$(git diff --cached --name-only "$base" -- . ':!boards' ':!soc' ':!tools' ':!third_party' ':!cmake' ':!drivers' ':!include' ':!kernel' ':!lib' ':!subsys' ':!pebble')"
[ -z "$rest" ] || { echo "these changes belong to no patch: $rest"; exit 1; }
v="$(git describe --tags --abbrev=0 --match 'v[0-9]*' --exclude '*-*' "$base")"
sed -i "s/^UPSTREAM_REV=.*/UPSTREAM_REV=$base/; s/^UPSTREAM_VERSION=.*/UPSTREAM_VERSION=$v/" "$P/upstream.env"
echo "PATCHES_OK on ${base:0:9}"

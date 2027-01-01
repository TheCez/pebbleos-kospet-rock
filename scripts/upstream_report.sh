#!/bin/bash
# What changed upstream between two revisions, as far as it concerns this port. Usage: upstream_report.sh <old> <new>
set -euo pipefail
. "$(dirname "$0")/env.sh"
cd "$W"; o=$1 n=$2
echo "PebbleOS ${o:0:9} → ${n:0:9}: $(git rev-list --count "$o..$n") commits."
files="$(grep -h '^diff --git' "$P"/patches/*.patch | sed 's|.* b/||' | sort -u)"
boot="$(git diff --stat=120 "$o" "$n" -- kernel subsys/fs soc/nordic drivers/base drivers/clk drivers/watchdog drivers/spi drivers/flash pebble/apps/normal/main.c pebble/apps/common/system SDK_VERSION requirements.txt ':!*.md')"
echo; echo "Files that we patch and upstream changed:"; echo '```'; echo "$files" | xargs git diff --stat=120 "$o" "$n" -- ; echo '```'
echo "Start-up, kernel, file system, clock, flash and tools:"; echo '```'; echo "${boot:-none}"; echo '```'

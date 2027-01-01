#!/bin/bash
# PebbleOS's own unit and fuzz tests, with ours among them. Large: meant for GitHub Actions, where check_all.sh runs it too.
# Usage: unit_tests.sh [ctest options, such as -R test_hrm]. Without options every test must be there and pass.
set -euo pipefail
. "$(dirname "$0")/env.sh"
mkdir -p "$P/build"; log="$P/build/unit.log"; cd "$W"
r=0; pbl test -b "$P/build/unit" --output-on-failure "$@" > "$log" 2>&1 || r=$?
if [ $r != 0 ]; then grep -aE 'error:|FAILED:|\*\*\*|assert' "$log" | sort -u | head -60 | cut -c1-300; tail -n 25 "$log" | cut -c1-300; echo UNIT_TESTS_FAILED; exit 1; fi
grep -a 'tests passed' "$log"; n="$(grep -aoE 'out of [0-9]+' "$log" | tail -1 | grep -oE '[0-9]+')"
[ $# != 0 ] || [ "$n" -ge 600 ] || { echo "only $n tests ran: some went missing"; exit 1; }
echo UNIT_TESTS_OK

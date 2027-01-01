#!/bin/bash
# The unit tests that our patches add or change; PebbleOS's developers run their own. Runs on GitHub, as part of check_all.sh.
# Usage: unit_tests.sh [ctest options]. With options: any of PebbleOS's tests, such as -R test_alarm, or all of them: -R . (large: 38,000 files)
set -euo pipefail
. "$(dirname "$0")/env.sh"
mkdir -p "$P/build"; log="$P/build/unit.log"; b="$P/build/unit"; cd "$W"; r=0
if [ $# != 0 ]; then pbl test -b "$b" --output-on-failure "$@" > "$log" 2>&1 || r=$?
else
  # Test files in the patches, and tests they declare
  mapfile -t ours < <({ sed -nE 's|^diff --git a/.*tests/unit/.*/(test_[a-z0-9_]+)\.c b/.*|\1|p' "$P"/patches/*.patch; sed -nE 's/^\+(pebble|pbl)_unit_test\((test_[a-z0-9_]+).*/\2/p' "$P"/patches/*.patch; } | sort -u)
  [ ${#ours[@]} -ge 5 ] || { echo "only ${#ours[@]} tests found in the patches: some went missing"; exit 1; }
  echo "Our unit tests: ${ours[*]}"
  { cmake -B "$b" -S tests/unit -G Ninja -DPBL_TEST_IMAGES=OFF -DPBL_TEST_ROOTS="tests/unit;pebble/tests/unit" && cmake --build "$b" --target "${ours[@]}" &&
    ctest --test-dir "$b" --output-on-failure --no-tests=error -R "^($(IFS='|'; echo "${ours[*]}"))\$"; } > "$log" 2>&1 || r=$?
  [ $r != 0 ] || grep -q "out of ${#ours[@]}\$" "$log" || { echo "not all of them ran"; r=1; }
fi
if [ $r != 0 ]; then grep -aE 'error:|FAILED:|\*\*\*|assert' "$log" | sort -u | head -60 | cut -c1-300; tail -n 25 "$log" | cut -c1-300; echo UNIT_TESTS_FAILED; exit 1; fi
grep -a 'tests passed' "$log"; echo UNIT_TESTS_OK

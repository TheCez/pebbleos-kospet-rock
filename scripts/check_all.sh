#!/bin/bash
# Everything that must pass before a build may be released: tests, build, start-up, RAM and size checks, signature.
set -euo pipefail
. "$(dirname "$0")/env.sh"
mkdir -p "$P/build"
bash "$P/scripts/host_checks.sh"
[ -z "${ROCK_UNIT_TESTS:-}" ] || bash "$P/scripts/unit_tests.sh" # automatic updates; build.yml has a job of its own for them
if ! bash "$P/scripts/rock_release_all.sh" pt_crisp > "$P/build/release.log" 2>&1 || ! grep -q BUNDLE_OK "$P/build/release.log"; then
  grep -vE '^: &&' "$P/build/release.log" | tail -40 | cut -c1-400
  grep -hE 'error:|undefined reference|overflowed|BAD' "$P/build/logs/build_pt_crisp.log" "$P"/build/release_pt_crisp.*.log 2>/dev/null | sort -u | head -40 | cut -c1-400
  echo CHECK_FAILED; exit 1
fi
grep -E '^(RAM_LAYOUT|DFU_OK|BOOT_OK|BUNDLE_OK|New devices)' "$P/build/release.log"
bash "$P/scripts/ci_sizes.sh"
echo CHECK_OK

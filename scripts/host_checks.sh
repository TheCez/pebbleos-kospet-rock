#!/bin/bash
# The port's own tests, on the computer.
cd "$(dirname "$0")"; r=0; pids=()
for c in check_battery_drain/check.sh check_wake/check.sh check_gpio_keys/check.sh check_hrs3603/check.sh check_hrs3603_rest/check.sh check_crisp_row.sh; do
  (l="$(bash $c 2>&1)" && echo "ok $c" || { echo "FAILED $c"; echo "$l" | tail -15; exit 1; }) & pids+=($!)
done
for p in "${pids[@]}"; do wait $p || r=1; done
[ $r = 0 ] && echo HOST_CHECKS_OK; exit $r

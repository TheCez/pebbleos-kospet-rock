#!/bin/bash
# Host check of the HRS3603 heart-rate estimator: the synthetic benchmark with pass limits.
exec bash "$(dirname "$0")/bench.sh" "$@"

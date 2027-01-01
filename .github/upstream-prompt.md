Read AGENTS.md completely, then docs/BOOT.md. PebbleOS has moved on, and moving our patches to it didn't work by itself.

build/problem.log shows the conflict or the failed check; build/report.md shows what upstream changed in files we patch. The working
folder worktrees/core-build is in the state the failure left: possibly in the middle of a rebase.

Repair it with the smallest change, following "Upstream update, step by step" in AGENTS.md. You are done when scripts/check_all.sh ends with
CHECK_OK and `python3 scripts/guard.py HEAD` with GUARD_OK, and the repair has the tests it needs, or when only a human can decide. In both cases write build/agent-report.md.
Don't commit in this repository and don't push. Nobody can answer questions.

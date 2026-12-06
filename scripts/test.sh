#!/usr/bin/env bash
# Runs automation tests headless in -game mode.
# Usage: scripts/test.sh [Filter]   (default filter: Ascendant)
set -euo pipefail
source "$(dirname "$0")/ue-env.sh"
FILTER="${1:-Ascendant}"
LOG="$PROJECT_ROOT/Saved/Logs/test-run.log"
mkdir -p "$(dirname "$LOG")"

set +e
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" "$UPROJECT" /Engine/Maps/Entry?NoBattle -game \
	-ExecCmds="Automation RunTests $FILTER; Quit" \
	-unattended -nullrhi -nosplash -nosound -stdout -FullStdOutLogOutput > "$LOG" 2>&1
CODE=$?
set -e

grep -E "LogAutomationController: (Display|Error): Test Completed|LogAutomationController: Error" "$LOG" \
	| sed -E 's/^\[[^]]*\]\[[^]]*\]//' || true

if ! grep -qE "Found [1-9][0-9]* automation tests" "$LOG"; then
	echo "FAIL: no tests matched '$FILTER'. Full log: $LOG"
	exit 1
fi
if [[ $CODE -ne 0 ]] || ! grep -q "TEST COMPLETE. EXIT CODE: 0" "$LOG"; then
	echo "FAIL (exit $CODE). Full log: $LOG"
	exit 1
fi
echo "PASS: all '$FILTER' tests passed"

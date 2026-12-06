#!/usr/bin/env bash
# Generates all binary battle assets (.uasset / .umap) headlessly from Python.
set -euo pipefail
source "$(dirname "$0")/ue-env.sh"
LOG="$PROJECT_ROOT/Saved/Logs/seed-content.log"
mkdir -p "$(dirname "$LOG")"

# Preserve Config/DefaultEngine.ini against editor startup plugins (e.g. AndroidFileServerEditor) writing tokens.
ENGINE_INI="$PROJECT_ROOT/Config/DefaultEngine.ini"
ENGINE_INI_BAK="$(mktemp)"
cp "$ENGINE_INI" "$ENGINE_INI_BAK"
trap 'cp "$ENGINE_INI_BAK" "$ENGINE_INI" && rm -f "$ENGINE_INI_BAK"' EXIT

set +e
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor-Cmd" "$UPROJECT" \
	-run=pythonscript -script="$PROJECT_ROOT/Content/Python/seed_battle_content.py" \
	-unattended -nullrhi -nosplash -nosound -stdout -FullStdOutLogOutput > "$LOG" 2>&1
CODE=$?
set -e

if [[ $CODE -ne 0 ]] || ! grep -q "SEED OK" "$LOG"; then
	grep -E "LogPython: (Error|Warning)|Error:" "$LOG" | tail -n 40 || true
	echo "FAIL: content seed failed (exit $CODE). Full log: $LOG"
	exit 1
fi
echo "SEED OK"

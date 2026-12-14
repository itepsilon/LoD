#!/usr/bin/env bash
# Captures 8 fixed-camera Metal RHI Lumen screenshots of /Game/Maps/L_SelesVillage offscreen.
set -euo pipefail
source "$(dirname "$0")/ue-env.sh"

LOG="$PROJECT_ROOT/Saved/Logs/capture-seles-shots.log"
OUT_DIR="$PROJECT_ROOT/Content/SourceArt/Seles/Previews/UE5_Shots"
mkdir -p "$(dirname "$LOG")" "$OUT_DIR"

# Preserve Config/DefaultEngine.ini against editor startup plugins writing tokens.
ENGINE_INI="$PROJECT_ROOT/Config/DefaultEngine.ini"
ENGINE_INI_BAK="$(mktemp)"
cp "$ENGINE_INI" "$ENGINE_INI_BAK"
trap 'cp "$ENGINE_INI_BAK" "$ENGINE_INI" && rm -f "$ENGINE_INI_BAK"' EXIT

set +e
"$UE_ROOT/Engine/Binaries/Mac/UnrealEditor" "$UPROJECT" \
	/Game/Maps/L_SelesVillage \
	-RenderOffScreen -Unattended -NoSplash -NoSound -ResX=1600 -ResY=900 \
	-ExecutePythonScript="$PROJECT_ROOT/Content/Python/capture_seles_shots.py" \
	-stdout -FullStdOutLogOutput > "$LOG" 2>&1
CODE=$?
set -e

if [[ $CODE -ne 0 ]] || grep -q "CAPTURE FAIL" "$LOG" || ! grep -q "CAPTURE OK" "$LOG"; then
	grep -E "LogPython:|SelesCapture|CAPTURE FAIL|Error:" "$LOG" | tail -n 50 || true
	echo "FAIL: Seles capture failed (exit $CODE). Full log: $LOG"
	exit 1
fi

python3 "$PROJECT_ROOT/Content/Python/capture_seles_shots.py" --validate-only --output-dir "$OUT_DIR"
echo "CAPTURE OK"

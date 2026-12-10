#!/usr/bin/env bash
# Rebuilds Dart's authored mesh/textures with headless Blender (not needed for seeding or tests).
#   scripts/build-dart-blender.sh                 # full build -> Content/SourceArt/Dart/{Dart.blend,Dart_Authored.glb,Textures,Previews}
#   scripts/build-dart-blender.sh --stage preview # fast sculpt-only turnaround previews
set -euo pipefail
PROJECT_ROOT="$(cd "$(dirname "$0")/.." && pwd)"
BLENDER="${BLENDER:-/Applications/Blender.app/Contents/MacOS/Blender}"
if [[ ! -x "$BLENDER" ]]; then
	echo "FAIL: Blender not found at $BLENDER (set BLENDER=/path/to/blender)"
	exit 1
fi
STAGE_ARGS=("$@")
if [[ ${#STAGE_ARGS[@]} -eq 0 ]]; then
	STAGE_ARGS=(--stage full)
fi
LOG="$PROJECT_ROOT/Saved/Logs/build-dart-blender.log"
mkdir -p "$(dirname "$LOG")"
set +e
"$BLENDER" -b --factory-startup --python-exit-code 1 \
	--python "$PROJECT_ROOT/Content/SourceArt/Dart/build_dart.py" -- "${STAGE_ARGS[@]}" >"$LOG" 2>&1
CODE=$?
set -e
grep "\[build_dart\]" "$LOG" || true
if [[ $CODE -ne 0 ]]; then
	grep -E "Error|Traceback|File \"" "$LOG" | tail -n 30 || true
	echo "FAIL: Blender build failed (exit $CODE). Full log: $LOG"
	exit 1
fi
echo "DART BLENDER BUILD OK"

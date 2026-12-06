#!/usr/bin/env bash
# Builds the editor target (used by both the editor and headless test runs).
set -euo pipefail
source "$(dirname "$0")/ue-env.sh"
"$UE_ROOT/Engine/Build/BatchFiles/Mac/Build.sh" AscendantEditor Mac Development -project="$UPROJECT" -waitmutex

#!/usr/bin/env bash
# trunk_passages_smoke.sh — EP-070 S2 (SP-305, T-0943–T-0946): passages, scenes and chapters to the Trunk while writing, offscreen.
# Usage: trunk_passages_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_passages_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'passages-ok' || { echo "FAIL: harness did not report passages-ok"; exit 1; }
echo "PASS: passages, scenes and chapters go to the Trunk, and follow undo and redo."

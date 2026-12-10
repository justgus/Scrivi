#!/usr/bin/env bash
# hall_smoke.sh — EP-068 S1 (SP-276, T-0836–T-0839): the Hall, offscreen.
# Usage: hall_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: hall_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'hall-ok' || { echo "FAIL: harness did not report hall-ok"; exit 1; }
echo "PASS: the Hall works on Linux."

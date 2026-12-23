#!/usr/bin/env bash
# trunk_smoke.sh — EP-070 S1 (SP-304, T-0940–T-0942): Set Aside and the Trunk, offscreen.
# Usage: trunk_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'trunk-ok' || { echo "FAIL: harness did not report trunk-ok"; exit 1; }
echo "PASS: the Trunk works on Linux."

#!/usr/bin/env bash
# trunk_follow_smoke.sh — EP-070 S6 (SP-310, T-0964–T-0967): following, World objects, tags and To Dos, offscreen.
# Usage: trunk_follow_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_follow_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export XDG_CONFIG_HOME="$WORKDIR/config"   # the open tab and the views are kept there
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'follow-ok' || { echo "FAIL: harness did not report follow-ok"; exit 1; }
echo "PASS: a Mosaic follows its works and Worlds on Linux."

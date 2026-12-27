#!/usr/bin/env bash
# trunk_begin_smoke.sh — EP-070 S7 (SP-311, T-0968–T-0970): a story begun from a Mosaic, offscreen.
# Usage: trunk_begin_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_begin_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export XDG_CONFIG_HOME="$WORKDIR/config"   # the open tab and the views are kept there
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'begin-ok' || { echo "FAIL: harness did not report begin-ok"; exit 1; }
echo "PASS: a story begins from a Mosaic on Linux."

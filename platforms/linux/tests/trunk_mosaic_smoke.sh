#!/usr/bin/env bash
# trunk_mosaic_smoke.sh — EP-070 S5 (SP-309, T-0959–T-0963): the writer’s Mosaics, offscreen.
# Usage: trunk_mosaic_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_mosaic_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export XDG_CONFIG_HOME="$WORKDIR/config"   # the open tab and the views are kept there
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'mosaic-ok' || { echo "FAIL: harness did not report mosaic-ok"; exit 1; }
echo "PASS: what is found is gathered into Mosaics on Linux."

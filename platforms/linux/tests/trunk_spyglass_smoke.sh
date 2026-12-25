#!/usr/bin/env bash
# trunk_spyglass_smoke.sh — EP-070 S4 (SP-308, T-0956–T-0958): the Spyglass, offscreen.
# Usage: trunk_spyglass_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_spyglass_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'spyglass-ok' || { echo "FAIL: harness did not report spyglass-ok"; exit 1; }
echo "PASS: a work is read as it stood on Linux."

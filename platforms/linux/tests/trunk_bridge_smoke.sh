#!/usr/bin/env bash
# trunk_bridge_smoke.sh — EP-070 S1 (SP-304, T-0939): the 27 Trunk and Mosaic endpoints through ScriviBridge. Offscreen.
# Usage: trunk_bridge_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_bridge_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
mkdir -p "$WORKDIR/projects"
"$BIN" "$WORKDIR/projects/trunk.inkwyn" | grep -qx 'trunk-bridge-ok'
echo "PASS: every Trunk and Mosaic endpoint reached through ScriviBridge."

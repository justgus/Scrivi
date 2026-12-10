#!/usr/bin/env bash
# hall_bridge_smoke.sh — EP-068 S1 (SP-276, T-0835): the 14 Hall and Bibliography endpoints through ScriviBridge. Offscreen.
# Usage: hall_bridge_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: hall_bridge_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
mkdir -p "$WORKDIR/projects"
"$BIN" "$WORKDIR/projects/hall.inkwyn" | grep -qx 'hall-bridge-ok'
echo "PASS: every Hall and Bibliography endpoint reached through ScriviBridge."

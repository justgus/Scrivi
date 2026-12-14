#!/usr/bin/env bash
# arcade_bridge_smoke.sh — EP-069 S1 (SP-284, T-0860): the 26 Arcade endpoints through ScriviBridge. Offscreen.
# Usage: arcade_bridge_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: arcade_bridge_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
"$BIN" "$WORKDIR/scratch" | grep -qx 'arcade-bridge-ok'
echo "PASS: every Arcade endpoint reached through ScriviBridge."

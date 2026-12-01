#!/usr/bin/env bash
# keep_bridge_smoke.sh — EP-066 S1 (SP-254, T-0741): the 14 Keep endpoints through ScriviBridge (SP-255 adds keep_rummage). Offscreen; no window.
# Usage: keep_bridge_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: keep_bridge_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
"$BIN" "$WORKDIR/projects/keep.inkwyn" >/dev/null
echo "PASS: every Keep endpoint reached through ScriviBridge."

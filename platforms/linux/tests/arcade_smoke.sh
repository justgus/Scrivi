#!/usr/bin/env bash
# arcade_smoke.sh — EP-069 S1 (SP-284, T-0861–T-0863): the Arcade, offscreen.
# Usage: arcade_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: arcade_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'arcade-ok' || { echo "FAIL: harness did not report arcade-ok"; exit 1; }
echo "PASS: the Arcade works on Linux."

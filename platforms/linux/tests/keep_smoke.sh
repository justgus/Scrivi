#!/usr/bin/env bash
# keep_smoke.sh — EP-066 S1 (SP-254, T-0742–T-0745): the Keep window, offscreen.
# Usage: keep_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: keep_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'keep-ok' || { echo "FAIL: harness did not report keep-ok"; exit 1; }
echo "PASS: the Keep works on Linux."

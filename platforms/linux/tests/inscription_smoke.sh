#!/usr/bin/env bash
# inscription_smoke.sh — EP-070 S8 (SP-313, T-0974–T-0976): each place's invitation cut into its Ground, offscreen.
# Usage: inscription_smoke.sh <path-to-harness-binary> [pictures-dir]
set -euo pipefail
BIN="${1:?usage: inscription_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export XDG_CONFIG_HOME="$WORKDIR/config"   # the open tab and the views are kept there
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects" ${2:+"$2"})" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'inscription-ok' || { echo "FAIL: harness did not report inscription-ok"; exit 1; }
echo "PASS: the inscriptions stand in all four places on Linux."

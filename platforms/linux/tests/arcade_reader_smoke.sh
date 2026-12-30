#!/usr/bin/env bash
# arcade_reader_smoke.sh — EP-069 S5 (SP-288, T-0875): the EPUB Reader on Qt WebEngine, offscreen.
# Usage: arcade_reader_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: arcade_reader_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export XDG_CONFIG_HOME="$WORKDIR/config"   # I-0451: the text size is kept there; runs at the same time changed each other's
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'reader-ok' || { echo "FAIL: harness did not report reader-ok"; exit 1; }
echo "PASS: the EPUB Reader works on Linux."

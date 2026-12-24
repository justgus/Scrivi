#!/usr/bin/env bash
# trunk_search_smoke.sh — EP-070 S3 (SP-307, T-0952–T-0955): the Trunk's search, Discovery and World criteria, offscreen.
# Usage: trunk_search_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_search_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'search-ok' || { echo "FAIL: harness did not report search-ok"; exit 1; }
echo "PASS: the Trunk finds and arranges on Linux."

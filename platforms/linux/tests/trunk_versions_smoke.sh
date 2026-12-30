#!/usr/bin/env bash
# trunk_versions_smoke.sh — SP-314 (T-0978, T-0980): several versions of one work, and the destination menu, offscreen.
# Usage: trunk_versions_smoke.sh <path-to-harness-binary>
set -euo pipefail
BIN="${1:?usage: trunk_versions_smoke.sh <harness-binary>}"
WORKDIR="$(mktemp -d)"
trap 'rm -rf "$WORKDIR"' EXIT
export XDG_DATA_HOME="$WORKDIR/xdg"
export QT_QPA_PLATFORM=offscreen
OUT="$("$BIN" "$WORKDIR/projects")" || { echo "$OUT"; exit 1; }
echo "$OUT"
echo "$OUT" | grep -qx 'versions-ok' || { echo "FAIL: harness did not report versions-ok"; exit 1; }
echo "PASS: the Keep holds one version of a work and the Trunk the others on Linux."

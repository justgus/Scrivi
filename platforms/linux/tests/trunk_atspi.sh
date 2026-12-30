#!/usr/bin/env bash
# trunk_atspi.sh — EP-070 S8 (SP-313, T-0976, LT10): the Trunk and a Mosaic over a REAL AT-SPI bus, as Orca reads them: what rests
# there, the tabs, a Mosaic's tiles, and the invitations.
#
# Its own D-Bus session, runtime folder, accessibility bus, Xvfb display and app-support folder: nothing reaches the desktop.
# Needs what keep_atspi.sh needs (the rig and scrivi-vm; not the CI image).
#
# Usage: trunk_atspi.sh <path-to-scrivi_linux> <path-to-scrivi_linux_trunk_mosaic_smoke>
set -euo pipefail

APP="${1:?usage: trunk_atspi.sh <scrivi_linux> <scrivi_linux_trunk_mosaic_smoke>}"
SEED="${2:?usage: trunk_atspi.sh <scrivi_linux> <scrivi_linux_trunk_mosaic_smoke>}"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
export APP HERE XDG_DATA_HOME="$WORK/xdg"
XDG_CONFIG_HOME="$WORK/seed" QT_QPA_PLATFORM=offscreen "$SEED" "$WORK/projects" >/dev/null 2>&1   # a work, a passage and a Mosaic of tiles
grep -rlE '"destination": *"' "$WORK/xdg" --include='*.json' | xargs sed -i -E 's/"destination": *"[a-z]+"/"destination":"trunk"/'   # where the app opens

echo "== The Trunk over AT-SPI =="
dbus-run-session -- bash -c '
    export XDG_RUNTIME_DIR="$(mktemp -d)"
    Xvfb :95 -screen 0 1280x800x24 -nolisten tcp >/dev/null 2>&1 & X=$!
    export DISPLAY=:95
    sleep 1
    /usr/libexec/at-spi-bus-launcher --launch-immediately >/dev/null 2>&1 & B=$!
    sleep 1
    QT_QPA_PLATFORM=xcb QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1 SCRIVI_NO_RESTORE=1 XDG_STATE_HOME="$(mktemp -d)" "$APP" >/dev/null 2>&1 & A=$!
    sleep 5
    python3 -I "$HERE/trunk_atspi.py"; R=$?
    kill $A $B $X 2>/dev/null
    wait 2>/dev/null
    rm -rf "$XDG_RUNTIME_DIR"
    exit $R
' | tee /dev/stderr | grep -qx 'trunk-atspi-ok' || { echo "FAIL: AT-SPI did not report trunk-atspi-ok"; exit 1; }
echo "PASS: over AT-SPI, the Trunk, its tabs, a Mosaic and its tiles are read."

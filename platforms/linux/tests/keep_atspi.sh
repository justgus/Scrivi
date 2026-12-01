#!/usr/bin/env bash
# keep_atspi.sh — EP-066 SP-255 (live pass, user 2026-12-01): the Keep over a REAL AT-SPI bus — focus coming back to the
# Keep lands on the selected Folio (Orca's next Orca+Shift+A then offers its actions, not "Set the focus").
#
# Its own D-Bus session, runtime folder, accessibility bus, Xvfb display and app-support folder: nothing reaches the desktop.
# Needs Xvfb, at-spi2-core and python3-gi + gir1.2-atspi-2.0 (the rig and scrivi-vm; not the CI image), as accessibility_atspi.sh.
#
# Usage: keep_atspi.sh <path-to-scrivi_linux> <path-to-scrivi_linux_persistence_smoke>
set -euo pipefail

APP="${1:?usage: keep_atspi.sh <scrivi_linux> <scrivi_linux_persistence_smoke>}"
SEED="${2:?usage: keep_atspi.sh <scrivi_linux> <scrivi_linux_persistence_smoke>}"
HERE="$(cd "$(dirname "$0")" && pwd)"
WORK="$(mktemp -d)"
trap 'rm -rf "$WORK"' EXIT
export APP HERE XDG_DATA_HOME="$WORK/xdg"
QT_QPA_PLATFORM=offscreen "$SEED" 1 >/dev/null 2>&1   # a Keep with one work on it (dimmed: its path is not there)

echo "== The Keep over AT-SPI (focus returning to the Keep) =="
dbus-run-session -- bash -c '
    export XDG_RUNTIME_DIR="$(mktemp -d)"
    Xvfb :94 -screen 0 1280x800x24 -nolisten tcp >/dev/null 2>&1 & X=$!
    export DISPLAY=:94
    sleep 1
    /usr/libexec/at-spi-bus-launcher --launch-immediately >/dev/null 2>&1 & B=$!
    sleep 1
    QT_QPA_PLATFORM=xcb QT_LINUX_ACCESSIBILITY_ALWAYS_ON=1 SCRIVI_NO_RESTORE=1 XDG_STATE_HOME="$(mktemp -d)" "$APP" >/dev/null 2>&1 & A=$!
    sleep 5
    python3 -I "$HERE/keep_atspi.py"; R=$?
    kill $A $B $X 2>/dev/null
    wait 2>/dev/null
    rm -rf "$XDG_RUNTIME_DIR"
    exit $R
' | tee /dev/stderr | grep -qx 'keep-atspi-ok' || { echo "FAIL: AT-SPI did not report keep-atspi-ok"; exit 1; }
echo "PASS: over AT-SPI, focus coming back to the Keep lands on the selected Folio."

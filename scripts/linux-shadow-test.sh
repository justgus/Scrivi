#!/bin/sh
# SP-289: which launch gives Inkwyn windows a drop shadow on GNOME.
#   scripts/linux-shadow-test.sh 1   Wayland with Qt's GNOME-style frame (QT_WAYLAND_DECORATION=adwaita)
#   scripts/linux-shadow-test.sh 2   X11, so GNOME itself draws the frame and the shadow (QT_QPA_PLATFORM=xcb)
# Quit Inkwyn first. Each run is your normal build and your normal data; nothing is changed.
APP=$HOME/Dev/Scrivi/build-native/platforms/linux/scrivi_linux
if pgrep -x scrivi_linux >/dev/null; then echo "Inkwyn is already running - quit it first."; exit 1; fi
case "$1" in
  1) echo "Wayland, Qt GNOME-style frame"; QT_WAYLAND_DECORATION=adwaita exec "$APP" ;;
  2) echo "X11, GNOME frame"; QT_QPA_PLATFORM=xcb exec "$APP" ;;
  *) echo "Run:  scripts/linux-shadow-test.sh 1   or   scripts/linux-shadow-test.sh 2"; exit 1 ;;
esac

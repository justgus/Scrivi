#!/bin/bash
# archive-testflight.sh — [SP-228] archive the Mac and iOS apps for TestFlight, from a clean clone of the pushed HEAD, into the
# folder Xcode's Organizer lists. ⛔ It uploads nothing: Validate App and Distribute App are the user's, in the Organizer (Q1).
#   scripts/archive-testflight.sh
# XCODE: the RELEASED Xcode, whatever xcode-select names (a beta may be selected). ARCHIVES: where the archives go.
set -euo pipefail
cd "$(dirname "$0")/.."
XCODE="${XCODE:-/Applications/Xcode.app}"
ARCHIVES="${ARCHIVES:-$HOME/Library/Developer/Xcode/Archives/$(date +%Y-%m-%d)}"
export DEVELOPER_DIR="$XCODE/Contents/Developer"
XBUILD="$(defaults read "$XCODE/Contents/version.plist" ProductBuildVersion)"
case "$XBUILD" in *[a-z]) echo "error: $XCODE is a beta ($XBUILD); name the released Xcode in XCODE."; exit 1;; esac
git fetch -q
[ -n "$(git branch -r --contains HEAD)" ] || { echo "error: $(git rev-parse --short HEAD) is not pushed; a tester's build must name a pushed commit."; exit 1; }
N="$(git rev-list --count HEAD)"; V="$(tr -d '[:space:]' < VERSION).$N"
WORK="$(mktemp -d)"; trap 'rm -rf "$WORK"' EXIT
git clone -q . "$WORK/src"; git -C "$WORK/src" checkout -q "$(git rev-parse HEAD)"
mkdir -p "$ARCHIVES"
echo "Inkwyn $V ($(git rev-parse --short=7 HEAD)), Xcode $XBUILD → $ARCHIVES"
archive() {   # scheme, platform
    local log="$ARCHIVES/Inkwyn $2 $V.log"
    # dSYMs: a Debug build has none, and a tester's crash report would name no lines.
    if (cd "$WORK/src" && xcodebuild -workspace Scrivi.xcworkspace -scheme "$1" -destination "generic/platform=$2" \
        -derivedDataPath "$WORK/dd-$2" -archivePath "$ARCHIVES/Inkwyn $2 $V.xcarchive" \
        DEBUG_INFORMATION_FORMAT=dwarf-with-dsym archive) > "$log" 2>&1
    then rm -f "$log"; echo "$2: archived"
    else echo "$2: FAILED → $log"; grep -E "error:" "$log" | sort -u | head; return 1; fi
}
archive InkwynApp macOS & MAC=$!
archive InkwynApp-iOS iOS & IOS=$!
R=0; wait $MAC || R=1; wait $IOS || R=1; exit $R

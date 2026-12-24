# Verified Issues — I-0441 – I-0450

*Last Updated: 2026-12-24 — batch opened: I-0441 archived with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).*

---

## I-0441: `[iOS]` The Keep, Hall and Trunk lie on black or white, not on the forest green or parchment

**Found:** 2026-12-24, the user, on the iPhone and iPad: *"the background in Dark mode appears black instead of dark green. Also, the empty Keep should have a ground and a weave (any will do)."* And: *"I had thought Light
Mode on the iPad and iPhone would show the background more "parchment like" like it does on Linux. But instead all I'm seeing is an off white."*
**Cause:** VIS-01 asks for parchment and forest green, and the inks were chosen for them, but no background was ever set: the places lay on the system's white and black.
**Fix:** one named colour, `DestinationGround` (`Inkwyn/Assets.xcassets/Launch/`), behind all four places through `Destination.surface` (`Inkwyn/Views/KeepGround.swift`): light is the top colour of the Linux Keep's backdrop
(`#ece7e0`), dark the green of the render studies (0.12, 0.23, 0.17). The lettering's halo, the Trunk's cards and the Mosaic's tiles take it too. The Scriptorium sets it inside its `.inspector`, which iOS gives an opaque background.
The launch screen uses the same colour and now draws the empty Keep's own Ground and Weave (`LaunchGroundSmall`, `LaunchGroundLarge`), with its lettering and Shelf redone for the new colours.
**Checked** in the simulators, light and dark: launches on the iPhone, iPad and folded Duo; the Hall on the iPhone, the Trunk on the iPad. The Arcade keeps its sky.
⚠️ **Limits:** in the simulator iOS shows the launch screen's colours slightly stronger than the app's (green `143c2a` for `1f3b2b`). After an update without a restart, iOS can draw the launch screen without its new pictures until
the device is restarted (seen in the simulator). The launch screen's Ground and Weave are the empty Keep's: with works, the Keep's own differ, and they still vanish and draw themselves in as the Keep appears. iOS only: the Mac keeps its
window's background, and Linux's dark backdrop is a warm grey-brown, not green.
**Ruled:** the manuscript views keep the system's plain background; parchment and forest green are for the Keep, Hall and Trunk only (user, 2026-12-24: *"Leave it plain"*).
**Severity:** Medium.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

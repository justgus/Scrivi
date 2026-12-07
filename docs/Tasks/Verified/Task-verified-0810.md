# Verified Task — T-0810

**Sprint:** [SP-269] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0810 — `[Apple]` The two-finger swipe between destinations wipes sideways; the destination menu still fades

**Epic:** [EP-064] · **Sprint:** [SP-269] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-07 (user, 2026-12-07: *"…I would prefer if the transition from Arcade to Hall, Hall, to Arcade, Hall to Keep, and Keep to Hall when transitioning via two fingered swipe, be a sideways wipe transition in the appropriate direction instead of a fade out/in as it does currently.  Keep fade out/in when selecting the target from the target menu."*)

**What:** A swipe forward (fingers left) brings the next destination in from the trailing edge while the one shown leaves by the
leading edge; back, the reverse. Choosing from the destination menu keeps the fade (S03). Reduce Motion: neither animates.

**Where:** `Inkwyn/App/KeepModel.swift` (`arrival`, `goToDestination`, `choose`, `go(to:arrival:)` — the arrival is set a turn before
the destination, because SwiftUI takes a removed view's transition from its last drawing), `Inkwyn/Views/KeepView.swift`
(`DestinationShell.arrivalTransition`, `.clipped()`, the menu's toggle calls `choose`).

**Built (2026-12-07):** as above; Mac, iOS and visionOS build. ⚠️ Not seen: the swipe cannot be driven from here.

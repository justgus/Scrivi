# Verified Task — T-0778

**Sprint:** [SP-262] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–14; step 13 removed by ruling; steps 5 and 7 repeated after the long-work fix); core 944 test cases, the Mac interop suite 415/415, iOS 41/41; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0778 — `[Apple]` A two-finger swipe moves between the Keep and the Hall

**Sprint:** [SP-262] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-262.md`](../../Sprints/Closed/Sprint-SP-262.md) (user, 2026-12-03: *"Plan S3.  Include the two finger swipe (T-0778) and paginated reader (T-0775)."*).

**Status:** ✅ **Verified** 2026-12-03 (user, 2026-12-03: *"Verify and close"*); implemented 2026-12-03 (user, 2026-12-03: *"Implement SP-262"*). Ruled by SP-262 Q5, Q6.

**Implementation:** `Destination.isBuilt` / `neighbour(_:)` and `KeepModel.goToDestination(_:)` (`Inkwyn/App/KeepModel.swift:33`, `:86`)
— Keep ↔ Hall, no wrap. The Mac: `DestinationSwipe` (`Inkwyn/Views/KeepView.swift:112`), a local scroll-wheel monitor that only
watches the Keep window's trackpad gestures (fingers left = forward, whatever the scrolling direction; ignored with ⌥ or while a
Folio is dragged). iPad and iPhone: a two-finger `UIPanGestureRecognizer` (`KeepView.swift:151`), simultaneous with the rest, past
80 pt and mostly horizontal. Its command is the destination list in every destination menu: Next / Previous Destination
(and ⌃⌘→ / ⌃⌘←) were built, then removed as redundant (live pass step 13, user 2026-12-03).
The 0.2 s transition is off under Reduce Motion. Test: `destinationOrder`.

**From:** SP-261 live pass, step 6 (user, 2026-12-03): *"I find myself wanting to use a 2 fingered swipe to move between the
Keep and the Hall."* The order among all four destinations: ruled by SP-262 Q5.

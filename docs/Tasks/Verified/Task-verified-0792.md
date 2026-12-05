# Verified Task — T-0792

**Sprint:** [SP-265] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-05** (the live pass complete on Mac, iPad and iPhone (steps 1–16); the render study signed off (round 3) and round 5 accepted; core 964 test cases, the Mac interop suite 422/422, iOS 41/41, no compiler warnings; ⚠️ CI not checked at the close (the live pass is committed as `2d504b6`; the close is not)) (user, 2026-12-05: *"Verify and close only"*)
**Archived:** 2026-12-05.

---

## ✅ T-0792 — `[Apple]` EP-063 S5a: Settings ▸ Hall

**Epic:** [EP-063] · **Sprint:** [SP-265] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-265.md`](../../Sprints/Closed/Sprint-SP-265.md) · **Date Requested:** 2026-12-04 (user, 2026-12-04: *"Plan S5"*)

**Status:** ✅ **Verified** 2026-12-05 (user, 2026-12-05: *"Verify and close only"*); was 🟠 Implemented - Not Verified 2026-12-05. Built: `HallSettingsView` in `Inkwyn/Views/HallTree.swift`, a Hall tab (Mac) / row (iPad, iPhone) in `AppSettingsView`. ✅ **Responsiveness is left out until S5b** (user, 2026-12-05: *"Yes, until S5b"*): the Weave answers the hand only in S5b (Q9), and Q10 itself says *no control that does nothing*.

**What:** A Hall section beside Keep: Tree Prominence, Botanical Detail (the device's default), Hemisphere (Northern by default); the Weave's Activity, Density, Responsiveness (its own values); Rest (the calendar continues through it); Restore Hall Defaults, resetting only these. Each change shows at once (H13; Sprint Q4, Q7, Q10, AC-H12).

**Where:** App: `Inkwyn/Views/AuthorshipViews.swift` (`AppSettingsView`), a `HallSettingsView` beside `KeepSettingsView`.

# Verified Task — T-0793

**Sprint:** [SP-266] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-05** (the live pass complete on Mac, iPad and iPhone (steps 1–16), the pen-name switch crash fixed and confirmed; the Mac interop suite 427/427 at the build and `KeepShellTests` 55/55 after the fix, iOS 41/41, no compiler warnings; ⚠️ CI not checked, nothing committed at the close) (user, 2026-12-05: *"Verify and close"*)
**Archived:** 2026-12-05.

---

## ✅ T-0793 — `[Apple]` EP-063 S5b: the breeze — hierarchical sway, flutter, winter shiver, stillness; Ambient Activity

**Epic:** [EP-063] · **Sprint:** [SP-266] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-266.md`](../../Sprints/Closed/Sprint-SP-266.md) · **Status:** ✅ **Verified** 2026-12-05 (user, 2026-12-05: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-05 — built (user, 2026-12-05: *"Implement SP-266"*); live pass complete (user, 2026-12-05: *"No crash now when switching pen names..  All Live Pass Steps pass."*) · **Date Requested:** 2026-12-05 (user, 2026-12-05: *"Plan S5b"*)

**What:** Measure the tree's per-frame cost first and record it in the Sprint (Q5). Then: each limb's turn deflected by its `flex` × a
travelling gust, carrying its children, leaves and blossoms; roots and trunk still; leaves flutter on their own; winter's rare sway
and shiver; stillness between gusts with nothing redrawn; gusts from elapsed visible time, nothing simulated while hidden; Settings ▸
Hall ▸ Ambient Activity (Still / Calm / Lively); Rest stills it; under pressure the moving tree drops a detail level (roots, trunk,
main branches unchanged); `SCRIVI_HALL_BREEZE=often` for testing (H12, H13.5–H13.8, H13.15; Q1–Q3, Q5, Q8, Q10, Q12; AC-H10, AC-H12).

**Where:** `Inkwyn/Views/HallTree.swift` (`TreeRenderer.frames`/`draw`, `HallGroundLayer`, `TreeCanvas`, `HallSettingsView`),
`Inkwyn/App/HallModel.swift` (the key). No core change.

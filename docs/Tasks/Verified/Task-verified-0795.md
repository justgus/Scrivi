# Verified Task — T-0795

**Sprint:** [SP-266] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-05** (the live pass complete on Mac, iPad and iPhone (steps 1–16), the pen-name switch crash fixed and confirmed; the Mac interop suite 427/427 at the build and `KeepShellTests` 55/55 after the fix, iOS 41/41, no compiler warnings; ⚠️ CI not checked, nothing committed at the close) (user, 2026-12-05: *"Verify and close"*)
**Archived:** 2026-12-05.

---

## ✅ T-0795 — `[Apple]` EP-063 S5b: a Tell awakens the tree

**Epic:** [EP-063] · **Sprint:** [SP-266] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-266.md`](../../Sprints/Closed/Sprint-SP-266.md) · **Status:** ✅ **Verified** 2026-12-05 (user, 2026-12-05: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-05 — built (user, 2026-12-05: *"Implement SP-266"*); live pass complete (user, 2026-12-05: *"No crash now when switching pen names..  All Live Pass Steps pass."*) · **Date Requested:** 2026-12-05 (user, 2026-12-05: *"Plan S5b"*)

**What:** A Tell that makes a new edition awakens the tree of each tab holding it: roots → trunk → branches by level → sites, ≈ 2.4 s,
answered by season (spring petals loosen, summer flutter, autumn leaves let go, winter a shiver); then rest; nothing about the tree
changes. Told while the Hall is hidden: it plays the next time that tree is seen, once. Plays at Rest; none under Reduce Motion
(Q6–Q8; AC-H11, TU-18).

**Where:** `Inkwyn/App/HallModel.swift` (`tell` records it), `Inkwyn/Views/HallTree.swift` (plays it).

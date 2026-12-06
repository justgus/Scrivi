# Verified Task — T-0796

**Sprint:** [SP-266] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-05** (the live pass complete on Mac, iPad and iPhone (steps 1–16), the pen-name switch crash fixed and confirmed; the Mac interop suite 427/427 at the build and `KeepShellTests` 55/55 after the fix, iOS 41/41, no compiler warnings; ⚠️ CI not checked, nothing committed at the close) (user, 2026-12-05: *"Verify and close"*)
**Archived:** 2026-12-05.

---

## ✅ T-0796 — `[Apple]` EP-063 S5b: the Hall's Weave answers the hand; Responsiveness

**Epic:** [EP-063] · **Sprint:** [SP-266] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-266.md`](../../Sprints/Closed/Sprint-SP-266.md) · **Status:** ✅ **Verified** 2026-12-05 (user, 2026-12-05: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-05 — built (user, 2026-12-05: *"Implement SP-266"*); live pass complete (user, 2026-12-05: *"No crash now when switching pen names..  All Live Pass Steps pass."*) · **Date Requested:** 2026-12-05 (user, 2026-12-05: *"Plan S5b"*)

**What:** A selection stirs the Weave at the cover; a drag holds a disturbance under the cover it is over, moving with it, relaxing
on drop or cancel; a Tell pulses at the new cover. Reuses `KeepModel.WeaveTouch` and `WeaveRenderer`'s touches, with the Hall's own
list — the Keep's code unchanged. Settings ▸ Hall ▸ Weave ▸ Responsiveness (Off / Gentle / Lively); plays at Rest; none under Reduce
Motion; never moves a cover or takes a click (Q8–Q10; §3.3).

**Where:** `Inkwyn/App/HallModel.swift`, `Inkwyn/Views/HallView.swift` (`HallSurface`, `HallDrop`), `Inkwyn/Views/HallTree.swift`
(`HallWeaveLayer`, `HallSettingsView`).

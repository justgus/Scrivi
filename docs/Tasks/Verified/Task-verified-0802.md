# Verified Task — T-0802

**Sprint:** [SP-268] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 980/980 (16 `[arcade]` cases), Mac interop 432/432, iOS 41/41; D1–D3 accepted and the live pass steps 1–15 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ visionOS fails on pre-existing errors outside the Arcade, Linux not built and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0802 — `[Apple]` EP-064 S2: the Arcade drawn — arches, covers, the Weave, Add a Work…, Get Info…

**Epic:** [EP-064] · **Sprint:** [SP-268] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-268.md`](../../Sprints/Closed/Sprint-SP-268.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-06 (active 2026-12-06, user: *"Implement SP-268"*) · **Date Requested:** 2026-12-06 (user, 2026-12-06: *"Plan S2"*)

**What:** The Arcade becomes a built destination. Arches drawn in the study's form (piers, round head, keystone, the name on the baseline), their width following their members up to TU-20's maximum, covers overlapping past it; rows wrap to the width and scroll over a fixed plain Ground and the Weave, seeded by the shown works. Add a Story / Add a Work… (with `ArcadePDF` for a PDF) shows S1's preview and admits; Get Info… edits the twelve metadata fields, changes the cover, and lists the History (Sprint Q6, Q10, Q11, Q14; A2, A3).

**Where:** App: `Inkwyn/Engine/ScriviEngine.swift` (the three new bindings), new `Inkwyn/App/ArcadeModel.swift` and `Inkwyn/Views/ArcadeView.swift` (in `project.pbxproj`), `Inkwyn/App/KeepModel.swift` (`isBuilt`), `Inkwyn/Views/KeepView.swift` (the surface and the menu); interop tests.

**Built (2026-12-06):** the three bindings in `ScriviEngine.swift`; `ArcadeModel.swift` (load, admit queue, Get Info…, covers); `ArcadeView.swift` (the `ArchRows` layout, `ArchShape`, covers, Add a Work… and Get Info… sheets); the Weave through a shared `WeaveSource` / `DestinationWeaveLayer` (`HallTree.swift`, the Hall now uses it too); `Destination.isBuilt` includes the Arcade (`KeepModel.swift`). Interop: `archesRoundTrip` (a Collection made through the arches, undone by its inverse; Find).

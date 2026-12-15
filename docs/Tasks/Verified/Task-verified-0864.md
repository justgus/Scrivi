# Verified Task — T-0864

**Sprint:** [SP-285] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-285 Live Pass passes all Steps (1-10)."*); Linux App CI green at `c4dc9a2a` (run 49371257226, both jobs); closed (user, 2026-12-14: *"Close when CI is green"*)).
**Archived:** 2026-12-14, with [SP-285]'s close (user, 2026-12-14: *"Close when CI is green"*).

---

## ✅ T-0864 — `[Linux]` EP-069 S2: The Arcade's own Undo and its arranging commands

**Epic:** [EP-069] · **Sprint:** [SP-285] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-285.md`](../../Sprints/Closed/Sprint-SP-285.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*); was 🟠 Implemented - Not Verified 2026-12-14 (activated 2026-12-14, user: *"Activate and implement"*) · **Date Requested:** 2026-12-14 (user, 2026-12-14: *"Plan S2"*)

**Scope:** Undo / Redo, the cover's and the plate's commands, each one Undo on every selected work; Remove from the Arcade and Delete Collection with the notice's Undo; the bulk add's placement undoable (Q1, Q2; LA4).

**Implementation (2026-12-14):** `platforms/linux/src/ArcadeArrange.cpp` (new): the Arcade's own `QUndoStack` (`LandingWindow::shownUndoStack`, so Edit ▸ Undo and Ctrl+Z reach it); writes one at a time off the UI thread, an entry a LIST of steps filled with the core's inverses (`arcade_remove` undone by `arcade_restore` and the arches before). Every Mac command in the cover's and plate's menus (`addArrangeCommands`), each on every chosen work, one Undo; Move Earlier / Later on Ctrl+Shift+Left / Right; Remove from the Arcade and Delete Collection ask nothing and show the six-second notice with Undo. The destination menu: Undo / Redo named, New Collection…, Organize…, Find…. `ArcadeAdd::BulkDialog` keeps its placement's inverse; `LandingWindow::addToArcade` records it (`ArcadeSurface::recorded`).

**Reference:** the finished Mac Arcade as EP-064 left it (`ArcadeModel.swift`, `ArcadeView.swift`), [SP-268] / [SP-269]; the Linux Hall's [SP-281] (`HallArrange.cpp`).

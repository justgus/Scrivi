# Verified Task — T-0851

**Sprint:** [SP-281] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-12** (live pass steps 1–10 on Linux, Mac, iPad and iPhone) (user, 2026-12-12: *"Steps 7 and Step 9 now pass on Linux, Mac, iPad and iPhone.  All Steps pass on all platforms."*).
**Archived:** 2026-12-12, with [SP-281]'s close (user, 2026-12-12: *"Close it"*).

---

## ✅ T-0851 — `[Linux]` EP-068 S3: The Hall's Undo: its own stack, and Edit ▸ Undo by destination

**Epic:** [EP-068] · **Sprint:** [SP-281] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-281.md`](../../Sprints/Closed/Sprint-SP-281.md) · **Status:** ✅ **Verified** 2026-12-12 (user, 2026-12-12: *"Steps 7 and Step 9 now pass on Linux, Mac, iPad and iPhone.  All Steps pass on all platforms."*); was 🟠 Implemented - Not Verified 2026-12-12 (🟡 Active 2026-12-12) · **Date Requested:** 2026-12-12 (user, 2026-12-12: *"plan S3"*)

**Scope:** The Hall's own `QUndoStack` (as `KeepModel`'s): each arrangement change one command that calls `hallApply` and holds the core's inverse; never saved. Edit ▸ Undo / Redo (`ScriviWindow.cpp:567`, today always the Keep's) and the destination menu act on the destination shown, named from its stack (SP-281 Q2).

**Implemented:** `HallSurface::undoStack()` — a `QUndoStack` of `HallCommand`s, each filled with the core's inverse when its write lands; the writes run one at a time off the UI thread (`HallArrange.cpp`, the Keep's queue). `LandingWindow::shownUndoStack()` (the Keep's, the Hall's, or none); Edit ▸ Undo / Redo route through it and take its names (`ScriviWindow.cpp`); the destination menu's Undo / Redo (`addDestinationArrangeCommands`). A Hall read that started before a write landed is read again, so it never puts an arrangement back (`HallSurface::load`, `writesLanded_`).

**Reference:** the Mac's Hall as [SP-264] left it (LH10, LH11).

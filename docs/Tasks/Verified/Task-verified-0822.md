# Verified Task — T-0822

**Sprint:** [SP-272] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-08** (ctest 993/993, Mac interop 452/452, iOS 41/41, visionOS builds, no warnings; the live pass on Mac, iPad and iPhone (every step), with I-0401–I-0404 verified) (user, 2026-12-08: *"Close SP-272"*).
**Archived:** 2026-12-08.

---

## ✅ T-0822 — `[Apple]` EP-064 S6: the marks in the Reader — commands, the popover, side tabs, the Marks list, Undo

**Epic:** [EP-064] · **Sprint:** [SP-272] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-272.md`](../../Sprints/Closed/Sprint-SP-272.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-272"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"Please plan S6"*)

**Scope:** The Marks menu and toolbar (Q8, Q14), the mark's popover with its History (Q9), the Reader's undo stack (Q10), the side-tab strip on `scrivi_cluster_positions` (Q11), the Marks list (Q12), a mark shown in every open window of its work, VoiceOver. Mac, iPad and iPhone. AC3.

**Implemented:** `Inkwyn/Views/ArcadeMarks.swift` (new; in the project for all three app targets): kinds' colours and symbols, the session's commands (`perform` with its inverse on the Reader's `UndoManager`, `make`, `update`, `delete`, `stepMark`), `ArcadeMarkPopover` (kind, excerpt, label, note, Copy Excerpt, Delete, History), `ArcadeSideTabs` on `scrivi_cluster_positions` (28 pt Mac / 44 pt iOS, the page shown marked), `ArcadeMarksList` with its kind filter, `ArcadeReaderFocus` and the Mac's **Marks** menu (`ArcadeMarksCommands`). `ArcadeReaderView.swift`: the popover anchored at the passage, the tabs, the toolbar's Marks menu, iOS shortcuts and Undo / Redo, VoiceOver actions; the Mac window's delegate hands Edit ▸ Undo the Reader's stack. `ArcadeModel.marks` / `applyMark` / `clusters`; `.arcadeMarksChanged` reloads every window of the work. Interop: `ArcadeMarksInteropTests.session`.

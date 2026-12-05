# Verified Task — T-0786

**Sprint:** [SP-264] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-04** (the live pass complete on Mac, iPad and iPhone (steps 1–14); core 955 test cases, the Mac interop suite 419/419, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-04: *"Verify and close"*)
**Archived:** 2026-12-04.

---

## ✅ T-0786 — `[Apple]` EP-063 S4: arranging the Hall — drag, Groups, Undo

**Epic:** [EP-063] · **Sprint:** [SP-264] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-264.md`](../../Sprints/Closed/Sprint-SP-264.md) · **Date Requested:** 2026-12-04 (user, 2026-12-04: *"Plan S4"*)

**Status:** ✅ **Verified** 2026-12-04 (user, 2026-12-04: *"Verify and close"*); implemented 2026-12-04 (user, 2026-12-04: *"Please complete the implementation of SP-264"*). Built: `HallModel` (`Inkwyn/App/HallModel.swift`): the ops and the Hall's own `undoManager`. `Inkwyn/Views/HallView.swift`: `HallCell`, the Group cell (`GroupCover`), `HallDrop` (before / onto / after by the drop's x), `HallActions.arrange` (context menu, destination menu, `accessibilityActions`), `HallGroupSheet`, `HallRenameSheet`, `HallUndoResponder`; the destination menu's Hall Undo / Redo in `KeepView.swift`. Interop `hallModelUndo`. Ruled by SP-264 Q1–Q14 (as recommended).

**What:** The Hall's own undo stack. Drag reorders a tab; a drop onto a cover or Group asks for a name and groups; a member dragged out
of an open Group leaves it; a cancelled drag changes nothing. A Group is one cell of overlapping covers that opens in place.
Commands for every gesture — Group with…, Remove from Group, Move Earlier / Later, Open / Close Group, Rename Group…, Ungroup —
and VoiceOver actions. Mac, iPad and iPhone (H10; Sprint Q5–Q8, Q11).

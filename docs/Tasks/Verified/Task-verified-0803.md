# Verified Task — T-0803

**Sprint:** [SP-268] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 980/980 (16 `[arcade]` cases), Mac interop 432/432, iOS 41/41; D1–D3 accepted and the live pass steps 1–15 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ visionOS fails on pre-existing errors outside the Arcade, Linux not built and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0803 — `[Apple]` EP-064 S2: arranging the Arcade — drag Move / Copy / Cancel, convergence, New Collection…, Undo

**Epic:** [EP-064] · **Sprint:** [SP-268] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-268.md`](../../Sprints/Closed/Sprint-SP-268.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-06 (active 2026-12-06, user: *"Implement SP-268"*) · **Date Requested:** 2026-12-06 (user, 2026-12-06: *"Plan S2"*)

**What:** Drag within an arch reorders; to another arch asks Move / Copy / Cancel; onto empty space makes a standalone arch (from a Collection, Move / Copy / Cancel); an arch by its name plate reorders the arches; a standalone work onto another asks for a Collection's name. New Collection… from the selection. Every gesture has a command and a VoiceOver action; Remove from the Arcade and Delete Collection are one Undo each; the Arcade's own undo stack (Sprint Q7–Q9, Q12, Q14; A4).

**Where:** App: `ArcadeModel.swift`, `ArcadeView.swift`, `KeepView.swift` (the menu's commands).

**Built (2026-12-06):** `ArchDrop` / `SpaceDrop` with the Move / Copy / Cancel menu and the convergence sheet; New Collection… from the selection (⌘/⇧-click; Select Works on iPad and iPhone); `ArcadeActions` as context menus, VoiceOver actions and the destination menu (`KeepView.swift`); Remove and Delete with the *Undo* notice; the Arcade's own `UndoManager` through the shared `DestinationUndoResponder` (`HallView.swift`).

# Verified Task — T-0725

**Sprint:** [SP-249] · **Epic:** [EP-061] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"Steps 1-14 pass on the Mac, iPad and iPhone."*)
**Archived:** 2026-11-30.

---

## ✅ T-0725 — `[Apple]` EP-061 S4: the Shelf

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-249] (✅ Closed) →
[`../Sprints/Closed/Sprint-SP-249.md`](../Sprints/Closed/Sprint-SP-249.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"Plan S4"*)

**What:** the Shelf as a bookshelf of spines, never hidden — the most recent 4 across collapsed, 10 across expanded; Expand / Collapse, Left / Right; Place on Shelf / Return to the Keep / Open Manuscript; Arrange by… (with Date Shelved — a core addition) and title search; growth held while shelved and reconciled on return (Sprint Q1–Q5, Q9–Q13). Findings, questions and ACs: the Sprint.

**Built:** core `shelvedAt`; `KeepModel` `placeOnShelf` / `returnToKeep` / `reorderShelf` / `arrangeShelf` / `setShelfSide`; growth held while shelved; `ShelfView`, `SpineView`, the Shelf submenu (`KeepView.swift`). **Tests:** `KeepCApiTests.cpp` ("shelve stamps shelvedAt…"), `ScriviInteropTests.swift` ("T-0725…" ×3), `ScriviManuscriptTests-iOS.swift`. ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).

---

# Verified Task — T-0723

**Sprint:** [SP-248] · **Epic:** [EP-061] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"Steps 1-12 pass on the Mac, iPad and iPhone as implemented."*)
**Archived:** 2026-11-30.

---

## ✅ T-0723 — `[Apple]` EP-061 S3: spatial undo

**Epic:** [EP-061] · **Status:** ✅ Verified (user, 2026-11-30: *"Steps 1-12 pass on the Mac, iPad and iPhone as implemented."*) · **Sprint:** [SP-248] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-248.md`](../../Sprints/Closed/Sprint-SP-248.md) · **Date Requested:** 2026-11-29 (user, 2026-11-29: *"yes.  please mark T-0707 to T-0711 as verified.  Start planning S3"*)

**Built:** `ScriviEngine.keepApplyUndoable` (the inverse kept opaque, `KeepOp.inverse`); `KeepModel`'s undo entries on the window's `UndoManager` (Q11), a drag as ONE write (`beginDrag` + `move`, Q1), Q2's *"That can no longer be undone."*; Undo / Redo in the Keep's menu and the Ground's (Q4); Remove and Organize as entries, Organize's question gone. **Tests:** `ScriviInteropTests.swift` ("T-0723: the binding…", "T-0723 (Q1, Q11)…", "T-0723: Remove from the Keep and Organize undo; Q2…"), `ScriviManuscriptTests-iOS.swift`. ✅ Live passes on Mac, iPad and iPhone.

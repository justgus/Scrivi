# Verified Task — T-0717

**Sprint:** [SP-246] · **Epic:** [EP-061] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-11-29** (live passes, Mac, iPad, iPhone); closed (user, 2026-11-29: *"We should not hold the tasking as dependent on the CI pass.   I don't want to stop moving forward because the CI step hasn't completed yet."*)
**Archived:** 2026-11-29.

---

## ✅ T-0717 — `[Apple]` EP-061 S2: dragging a work on the Keep

**Epic:** [EP-061] · **Status:** ✅ Verified (user, 2026-11-29: *"All of these pass."*; *"It's fine.  and this live pass is complete."*) · **Sprint:** [SP-246] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-246.md`](../../Sprints/Closed/Sprint-SP-246.md) · **Date Requested:** 2026-11-29

**Why:** the writer must be able to place works by hand (user, 2026-11-29: *"is there a Task that will provide me with the capability to manually place items in the Keep?  That will also be necessary."*). Brought forward from S3 (Epic AC6); its spatial undo stays S3 (AC9).
**Built:** `WorkCard`'s drag (`KeepView.swift`) and `KeepModel.move` — shown at once, written off the main thread, soft bounds (a quarter stays on the surface); Move Left/Right/Up/Down accessibility actions. **Tests:** `ScriviInteropTests.swift` ("T-0717: a drag moves a work…"). ⏳ Live passes.

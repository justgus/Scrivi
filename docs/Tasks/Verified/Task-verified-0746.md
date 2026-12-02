# Verified Task — T-0746

**Sprint:** [SP-255] · **Epic:** [EP-066] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-01** (live passes, `scrivi-vm` steps 1–8 and 5.6b; the Mac, step 2) (user, 2026-12-01: *"committed pulled and built. 5.6b passes."*)
**Archived:** 2026-12-01.

---

## ✅ T-0746 — `[Linux]` EP-066 S2: spatial undo

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-255] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-255.md`](../../Sprints/Closed/Sprint-SP-255.md) · **Date Requested:** 2026-12-01 (user, 2026-12-01: *"Plan S2"*)

**What:** a `QUndoStack` of the core's inverses; Edit ▸ Undo / Redo and the Keep's menu, named (AC1, Q5). Findings, questions and ACs: the Sprint.

**Built:** `KeepModel`: one serial write queue; gestures committed as one op; a `QUndoStack` of the core's inverses (`KeepCommand`); Edit ▸ Undo / Redo in the Keep window and the Keep's menu, named. **Tests:** `keep_smoke` §7. ✅ Live pass on `scrivi-vm` (steps 1–8, 5.6b) and the Mac (step 2) (user, 2026-12-01: *"committed pulled and built. 5.6b passes."*).

---

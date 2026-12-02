# Verified Task — T-0753

**Sprint:** [SP-256] · **Epic:** [EP-066] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-02** (interop test `undoDuringScrollRun`, Mac interop 400/400; with [SP-256]'s live pass and close) (user, 2026-12-02: *"committed pulled and built. live pass passes all 11 steps."*)
**Archived:** 2026-12-02.

---

## ✅ T-0753 — `[Apple]` EP-066 S3: the Mac's Keep undo race

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-256] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-256.md`](../../Sprints/Closed/Sprint-SP-256.md) · **Date Requested:** 2026-12-01 (user, 2026-12-01: *"Plan S3"*)

**What:** test whether an undo landing during an ⌥-scroll run drops the unsaved size; fix it if so (AC4, Q7). Findings, questions and ACs: the Sprint.

**Built:** The race reproduced (`undoDuringScrollRun`, both expectations failed); `KeepModel.apply` keeps a work's change in hand. Interop 400/400, iOS 41/41. ✅ Verified with [SP-256]'s live pass (user, 2026-12-02: *"committed pulled and built. live pass passes all 11 steps."*).

---

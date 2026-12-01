# Verified Task — T-0741

**Sprint:** [SP-254] · **Epic:** [EP-066] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-01** (live pass, `scrivi-vm`, steps 1–10) (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*)
**Archived:** 2026-12-01.

---

## ✅ T-0741 — `[Linux]` EP-066 S1: the Keep binding

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-254] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-254.md`](../../Sprints/Closed/Sprint-SP-254.md) · **Date Requested:** 2026-12-01 (user, 2026-12-01: activate EP-066 and plan S1)

**What:** the Keep binding — every Keep endpoint on `ScriviBridge`, each with a binding test (AC1, SP-254 Q1).

**Built:** `ScriviBridge` binds all 13 Keep endpoints (`keepGet` … `artworkRestore`; no identity needed). **Tests:** `tests/keep_bridge_smoke.cpp` (every endpoint through the bridge, writes read back, a refused op reported), in CI. ctest 933/933 and the Linux smokes green in Docker (Ubuntu 24.04, Qt 6.4); ✅ Live pass on `scrivi-vm`, steps 1–10 (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*).

---

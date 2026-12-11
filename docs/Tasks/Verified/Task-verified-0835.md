# Verified Task — T-0835

**Sprint:** [SP-276] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-10** (live pass steps 1–11 on `scrivi-vm` (user, 2026-12-10: *"Live Pass Steps 1-8 pass."*, *"Step 9 passes"*, *"Step 10 passes"*); smokes on `scrivi-vm`; Mac ctest 1006/1006; CI green on `aac113b`) (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*).
**Archived:** 2026-12-10.

---

## ✅ T-0835 — `[Linux]` EP-068 S1: the Hall binding

**Epic:** [EP-068] · **Sprint:** [SP-276] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-276.md`](../../Sprints/Closed/Sprint-SP-276.md) · **Status:** ✅ **Verified** 2026-12-10 (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*); was 🟠 **Implemented - Not Verified** 2026-12-10 (user, 2026-12-10: *"Implement SP-276"*) · **Date Requested:** 2026-12-10 (user, 2026-12-10: *"Activate and plan S1"*)

**Scope:** Every Hall and Bibliography endpoint (14) bound in `ScriviBridge`, each reached by `hall_bridge_smoke` (wrapped, offscreen); a refused call returns its error, never a crash; the Bibliography World made on first use (Q1). AC1, LH1.

**Implemented:** `platforms/linux/src/ScriviBridge.cpp:2329` (14 methods); `tests/hall_bridge_smoke.cpp`.

---

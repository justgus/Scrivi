# Verified Task — T-0836

**Sprint:** [SP-276] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-10** (live pass steps 1–11 on `scrivi-vm` (user, 2026-12-10: *"Live Pass Steps 1-8 pass."*, *"Step 9 passes"*, *"Step 10 passes"*); smokes on `scrivi-vm`; Mac ctest 1006/1006; CI green on `aac113b`) (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*).
**Archived:** 2026-12-10.

---

## ✅ T-0836 — `[Linux]` EP-068 S1: the Hall surface: tabs and a read-only grid

**Epic:** [EP-068] · **Sprint:** [SP-276] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-276.md`](../../Sprints/Closed/Sprint-SP-276.md) · **Status:** ✅ **Verified** 2026-12-10 (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*); was 🟠 **Implemented - Not Verified** 2026-12-10 (user, 2026-12-10: *"Implement SP-276"*) · **Date Requested:** 2026-12-10 (user, 2026-12-10: *"Activate and plan S1"*)

**Scope:** The Hall destination replaces the placeholder in the Keep's window: tabs from `scrivi_hall_get` (Q2), the grid in the core's order, read-only, a Group's members as ordinary covers (Q3), read off the UI thread on each showing; the empty Hall; Tell a Story at the bottom. AC2, LH2, LH5.

**Implemented:** `src/HallSurface.cpp` (load :137, the grid, AT-SPI names); `src/LandingWindow.cpp:247` (the page); `tests/hall_smoke.cpp` §1, §3.

---

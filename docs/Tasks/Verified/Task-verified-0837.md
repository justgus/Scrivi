# Verified Task — T-0837

**Sprint:** [SP-276] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-10** (live pass steps 1–11 on `scrivi-vm` (user, 2026-12-10: *"Live Pass Steps 1-8 pass."*, *"Step 9 passes"*, *"Step 10 passes"*); smokes on `scrivi-vm`; Mac ctest 1006/1006; CI green on `aac113b`) (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*).
**Archived:** 2026-12-10.

---

## ✅ T-0837 — `[Linux]` EP-068 S1: Tell this story…

**Epic:** [EP-068] · **Sprint:** [SP-276] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-276.md`](../../Sprints/Closed/Sprint-SP-276.md) · **Status:** ✅ **Verified** 2026-12-10 (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*); was 🟠 **Implemented - Not Verified** 2026-12-10 (user, 2026-12-10: *"Implement SP-276"*) · **Date Requested:** 2026-12-10 (user, 2026-12-10: *"Activate and plan S1"*)

**Scope:** From the Folio's and the Shelf spine's menus, File after Export, and the Hall's Tell a Story (a list of the Keep's works); one confirmation (title, subtitle, words, authors, the tabs it joins), quiet afterwards; *unchanged* reported; off the UI thread (Q5). AC3, LH3, LH4.

**Implemented:** `src/HallTell.cpp:33` (TellDialog), `:148` (KeepWorkChooser); `src/LandingWindow.cpp:492`; `src/KeepSurface.cpp:992`, `src/KeepShelf.cpp:602`, `src/ScriviWindow.cpp:607`; `hall_smoke` §2, §7.

---

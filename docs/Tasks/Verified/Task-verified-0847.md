# Verified Task — T-0847

**Sprint:** [SP-278] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-11** (live pass steps 1–14 on `scrivi-vm` (user, 2026-12-11: *"Live Pass Steps 1-13 pass."*; step 14: *"The additions show and are generated in the Hall."*); Linux smokes on `scrivi-vm`; CI green — Linux on `4de86fd` and `fcf106d`) (user, 2026-12-11: *"Close and plan"*).
**Archived:** 2026-12-11.

---

## ✅ T-0847 — `[Linux]` EP-068 S2: The Hall's commands in its menus, AT-SPI, the smoke and CI

**Epic:** [EP-068] · **Sprint:** [SP-278] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-278.md`](../../Sprints/Closed/Sprint-SP-278.md) · **Status:** ✅ **Verified** 2026-12-11 (user, 2026-12-11: *"Close and plan"*); was 🟠 Implemented - Not Verified 2026-12-11 (activated 2026-12-11; user: *"activate and implement SP-278"*) · **Date Requested:** 2026-12-11 (user, 2026-12-11: *"Plan S2"*)

**Scope:** Q4: the cover's context menu and the Hall's destination menu (Add a Completed Work…, Export Bibliography ▸, the chosen cover's commands); every dialog keyboard-reachable and named to AT-SPI; `hall_smoke` for admit, the working copy, both histories, each export and the original; CI runs it.

**Implemented:** `HallSurface::addEditionCommands` (the cover menu) and `addHallCommands` (the destination menu, `LandingWindow::buildDestinationMenu`); objectNames and accessible names on every dialog field; `hall_smoke` §9 (`platforms/linux/tests/hall_smoke.cpp`). No new `.cpp`, so no CMake target changed.

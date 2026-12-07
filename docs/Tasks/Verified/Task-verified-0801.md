# Verified Task — T-0801

**Sprint:** [SP-268] · **Epic:** [EP-064] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-07** (ctest 980/980 (16 `[arcade]` cases), Mac interop 432/432, iOS 41/41; D1–D3 accepted and the live pass steps 1–15 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ visionOS fails on pre-existing errors outside the Arcade, Linux not built and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0801 — `[ScriviCore]` EP-064 S2: the Arcade's arrangement in the core — `arcade.json`, arches, ops with inverses, Find

**Epic:** [EP-064] · **Sprint:** [SP-268] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-268.md`](../../Sprints/Closed/Sprint-SP-268.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-06 (active 2026-12-06, user: *"Implement SP-268"*) · **Date Requested:** 2026-12-06 (user, 2026-12-06: *"Plan S2"*)

**What:** `<appSupport>/arcade.json` (`scrivi.arcade.v1`, device-local): the arches' order (each a Collection or a standalone work), which works stand alone, the spacing. `scrivi_arcade_arrangement` returns the arches resolved; `scrivi_arcade_arrange(op)` applies `place`, `standAlone`, `unstand`, `organize`, `setSpacing`, `restore`, `collection` (any S1 Collection op) and `batch`, all or nothing, returning one inverse that undoes both stores; `scrivi_arcade_find` matches title, subtitle, contributors and Collection names. Normalized on read: a work never hidden, new arches at the front, gone ones forgotten (Sprint Q2–Q5, Q13; A3, A4, A6).

**Where:** Core: a new `src/arcade/ArcadeArrangement.{hpp,cpp}` (added to `ScriviCore/CMakeLists.txt`), `scrivi_c_api.cpp` (the Arcade section), `scrivi.h`; core tests in `ArcadeCApiTests.cpp`.

**Built (2026-12-06):** `ScriviCore/src/arcade/ArcadeArrangement.{hpp,cpp}` (parse, normalize, every op with its inverse, `arcadeFind` folding as `hallFind`); `scrivi_arcade_arrangement` / `_arrange` / `_find` in `scrivi_c_api.cpp` and `scrivi.h`; six new cases in `ArcadeCApiTests.cpp` (16 `[arcade]` cases, 1026 assertions). ctest 980/980.

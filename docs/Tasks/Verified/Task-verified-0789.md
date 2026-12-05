# Verified Task — T-0789

**Sprint:** [SP-265] · **Epic:** [EP-063] · **Platform:** `[Core]`
✅ **USER-VERIFIED 2026-12-05** (the live pass complete on Mac, iPad and iPhone (steps 1–16); the render study signed off (round 3) and round 5 accepted; core 964 test cases, the Mac interop suite 422/422, iOS 41/41, no compiler warnings; ⚠️ CI not checked at the close (the live pass is committed as `2d504b6`; the close is not)) (user, 2026-12-05: *"Verify and close only"*)
**Archived:** 2026-12-05.

---

## ✅ T-0789 — `[Core]` EP-063 S5a: Yggdrasil in the core — the tree and its season

**Epic:** [EP-063] · **Sprint:** [SP-265] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-265.md`](../../Sprints/Closed/Sprint-SP-265.md) · **Date Requested:** 2026-12-04 (user, 2026-12-04: *"Plan S5"*)

**Status:** ✅ **Verified** 2026-12-05 (user, 2026-12-05: *"Verify and close only"*); was 🟠 Implemented - Not Verified 2026-12-04 (user, 2026-12-04: *"Implement SP-265"*). Built: `ScriviCore/src/hall/HallTree.{hpp,cpp}`; `scrivi_hall_tree` / `scrivi_hall_season`; core `HallTreeCApiTests.cpp` (8 cases); bindings in `ScriviEngine.swift`, interop `hallTreeDecodes`. Moved here with the Sprint's build, 2026-12-05.

**What:** `scrivi_hall_tree {penNameID, detail}` → a pen name's tree in a unit frame whose bounds include the roots: roots with forks, the trunk and branches as a hierarchy in local coordinates (parent, position along it, angle, length, base and tip width, curve, bark marks, flexibility), and its sites — each leaf, bud and blossom with its own size, angle, hue and timing thresholds. Seeded by `seedFor("hall.tree", penNameID)` (`keep/Seed.hpp`); Simple / Balanced / Rich add detail without changing the roots, trunk or major branches. `scrivi_hall_season {date, hemisphere}` → the year's position and the season's channels, continuous and periodic, leap-aware; Southern half a year on. Pure, no I/O. Core tests (golden tree, distinct IDs, equal major structure across details, containment, year-end and leap continuity, hemisphere offset); Swift bindings (H12; Sprint Q2–Q4, Q6, AC-H08, AC-H09).

**Where:** Core: `ScriviCore/src/hall/` (new files in `ScriviCore/CMakeLists.txt`), `scrivi.h`, `scrivi_c_api.cpp`; `Inkwyn/Engine/ScriviEngine.swift`.

**After the close (2026-12-05):** CI found the golden tree differed on x86_64 — five expressions drew random values in an unspecified order. Fixed in `HallTree.cpp` (one draw per statement); the tree and the golden unchanged; proved on x86_64 GCC 13.3. See `Closed/Sprint-SP-265.md` § CI after the close.

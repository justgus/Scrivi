# Verified Tasks — T-0952, T-0953, T-0954, T-0955

**Sprint:** [SP-307] · **Epic:** [EP-070] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-24** (user, 2026-12-24: *"R1 passes, close on green."*): the live pass passes on `scrivi-vm`. CI: Linux App CI ✅ at `2a51ba9f`, both jobs (Qt 6.4); no core or Apple code changed, so no other workflow ran.
**Archived:** 2026-12-24, with [SP-307]'s close.

---

## ✅ T-0952 — `[Linux]` EP-070 S3: search everything written

**Epic:** [EP-070] · **Sprint:** [SP-307] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-307.md`](../../Sprints/Closed/Sprint-SP-307.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"R1 passes, close on green."*) · **Date Requested:** 2026-12-24

**Scope:** The field at the Trunk's top, the core's grammar and its mistakes at their place; every work the Keep knows searched one at a time through one queue, with Cancel; unreachable works named (Q2–Q4).

**Implemented:** 2026-12-24 — `platforms/linux/src/TrunkSearch.cpp` (`search`, `ask`, `runNext`), `TrunkSurface.cpp`, `ScriviWindow.cpp` (Ctrl+F). Test: `platforms/linux/tests/trunk_search_smoke.cpp`.

---

## ✅ T-0953 — `[Linux]` EP-070 S3: a search's results and Retain

**Epic:** [EP-070] · **Sprint:** [SP-307] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-307.md`](../../Sprints/Closed/Sprint-SP-307.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"R1 passes, close on green."*) · **Date Requested:** 2026-12-24

**Scope:** A Folio per work with its count, the matching passages, the panel of a work's passages with their citations; Clear; the Ground seeded by what rests there, not by what is shown; Retain in the Trunk, its words shown (Q3, Q5, Q7).

**Implemented:** 2026-12-24 — `TrunkSearch.cpp` (`foundIn`, `updatePanel`, `retain`, `readWords`), `TrunkSurface.cpp` (`updateGround`). Test: `platforms/linux/tests/trunk_search_smoke.cpp`.

---

## ✅ T-0954 — `[Linux]` EP-070 S3: Discovery and Organization

**Epic:** [EP-070] · **Sprint:** [SP-307] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-307.md`](../../Sprints/Closed/Sprint-SP-307.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"R1 passes, close on green."*) · **Date Requested:** 2026-12-24

**Scope:** Each work's profile; Discovery, Chronological and Literary Origin; Recompose…; Settings ▸ Trunk's three weights (Q6).

**Implemented:** 2026-12-24 — `TrunkSearch.cpp` (`readProfiles`, `discover`, `ordered`), `KeepSettings.cpp` (`trunkPane`). Test: `platforms/linux/tests/trunk_search_smoke.cpp`.

---

## ✅ T-0955 — `[Linux]` EP-070 S3: World criteria and Discover Related Material…

**Epic:** [EP-070] · **Sprint:** [SP-307] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-307.md`](../../Sprints/Closed/Sprint-SP-307.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"R1 passes, close on green."*) · **Date Requested:** 2026-12-24

**Scope:** Criteria chosen by kind and shown as tokens, alone and with a query; what shares World objects with one object, and Show All (Q2, Q6).

**Implemented:** 2026-12-24 — `TrunkSearch.cpp` (`criteriaChoices`, `setCriterion`, `showCriteria`, `showRelated`). Test: `platforms/linux/tests/trunk_search_smoke.cpp`.

---

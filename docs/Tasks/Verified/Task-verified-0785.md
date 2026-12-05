# Verified Task — T-0785

**Sprint:** [SP-264] · **Epic:** [EP-063] · **Platform:** `[Core]`
✅ **USER-VERIFIED 2026-12-04** (the live pass complete on Mac, iPad and iPhone (steps 1–14); core 955 test cases, the Mac interop suite 419/419, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-04: *"Verify and close"*)
**Archived:** 2026-12-04.

---

## ✅ T-0785 — `[Core]` EP-063 S4: the Hall's arrangement — `hall.json`, its ops, Organize and Find

**Epic:** [EP-063] · **Sprint:** [SP-264] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-264.md`](../../Sprints/Closed/Sprint-SP-264.md) · **Date Requested:** 2026-12-04 (user, 2026-12-04: *"Plan S4"*)

**Status:** ✅ **Verified** 2026-12-04 (user, 2026-12-04: *"Verify and close"*); implemented 2026-12-04 (user, 2026-12-04: *"Please complete the implementation of SP-264"*). Built: `ScriviCore/src/hall/HallStore.{hpp,cpp}`; `scrivi_hall_get` / `_apply` / `_find` in `scrivi_c_api.cpp`; the bindings in `Inkwyn/Engine/ScriviEngine.swift`. Tests: the six `"Hall: …"` cases at the end of `ScriviCore/tests/integration/BibliographyCApiTests.cpp` (the tab rules the deleted `hallTabs` interop test held among them); interop `hallArrangement`. Ruled by SP-264 Q1–Q14 (as recommended).

**What:** `<appSupport>/hall.json` (`scrivi.hall.v1`, device-local, as `keep.json`): per tab, the order of its editions and Groups, the
Groups (named, members in order), the spacing, the tab shown. Ops `reorder`, `group`, `addToGroup`, `removeFromGroup`,
`renameGroup`, `ungroup`, `organize` (Told / Title / Form / Length, either direction), `setSpacing`, `showTab`, `batch` — each
returning its inverse. `scrivi_hall_get` returns the tabs (moved from `HallModel.tabs`) with their arranged items; new editions at
the front; missing IDs forgotten, Groups of one dissolved. `scrivi_hall_find`: a tab's matching items. Swift bindings
(H10; Sprint Q2–Q4, Q9, Q10, Q13, Q14).

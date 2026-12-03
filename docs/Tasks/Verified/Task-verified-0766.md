# Verified Task — T-0766

**Sprint:** [SP-260] · **Epic:** [EP-063] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-03** (ctest 946/946 on `scrivi-vm`, the Mac interop suite 406/406, CI green on `e905d4d` (the macOS sanitizer job rerun after GitHub found no runner); the four departures accepted (user, 2026-12-03: *"Accept them"*)) (user, 2026-12-03: *"When the CI is green, mark the Tasks as verified and the Sprint as closed."*)
**Archived:** 2026-12-03.

---

## ✅ T-0766 — `[ScriviCore]` EP-063 S1: the Bibliography World and the `edition` kind

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-260] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-260.md`](../../Sprints/Closed/Sprint-SP-260.md) · **Date Requested:** 2026-12-02 (user, 2026-12-02: *"As recommended, plan S1"*)

**What:** the Bibliography World found or created in the app-support folder with no project; `edition` a storable, world-scoped, bibliography-only kind, every list derived (AC1, AC2, Q1–Q3). Findings, questions and ACs: the Sprint.

**Built:** `ObjectTypes.hpp` (`edition`, `objectKindIsBibliographyOnly`), `ObjectStore.cpp` (`checkKindWritable`), `WorldStore.cpp` (skeleton; no binding without a project), `scrivi_list_object_kinds` `bibliographyOnly`. Tests: `BibliographyCApiTests.cpp` AC1, AC2; `WorldTests.cpp`, `AssetCApiTests.cpp` updated to the rule.

---

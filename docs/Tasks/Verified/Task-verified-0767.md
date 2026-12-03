# Verified Task — T-0767

**Sprint:** [SP-260] · **Epic:** [EP-063] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-03** (ctest 946/946 on `scrivi-vm`, the Mac interop suite 406/406, CI green on `e905d4d` (the macOS sanitizer job rerun after GitHub found no runner); the four departures accepted (user, 2026-12-03: *"Accept them"*)) (user, 2026-12-03: *"When the CI is green, mark the Tasks as verified and the Sprint as closed."*)
**Archived:** 2026-12-03.

---

## ✅ T-0767 — `[ScriviCore]` EP-063 S1: pen-name IDs

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-260] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-260.md`](../../Sprints/Closed/Sprint-SP-260.md) · **Date Requested:** 2026-12-02 (user, 2026-12-02: *"As recommended, plan S1"*)

**What:** a stable ID per pen name in `pen-names.json`, old files upgraded without loss, a rename that keeps the ID, the existing contract unchanged (AC5, Q5). Findings, questions and ACs: the Sprint.

**Built:** `scrivi_c_api.cpp` pen-name section (`entries`, upgrade on read, PUT keeps IDs, `scrivi_rename_pen_name`). Tests: `AuthorshipCApiTests.cpp` "Pen names: stable IDs".

---

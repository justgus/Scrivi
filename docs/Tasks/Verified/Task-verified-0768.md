# Verified Task — T-0768

**Sprint:** [SP-260] · **Epic:** [EP-063] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-03** (ctest 946/946 on `scrivi-vm`, the Mac interop suite 406/406, CI green on `e905d4d` (the macOS sanitizer job rerun after GitHub found no runner); the four departures accepted (user, 2026-12-03: *"Accept them"*)) (user, 2026-12-03: *"When the CI is green, mark the Tasks as verified and the Sprint as closed."*)
**Archived:** 2026-12-03.

---

## ✅ T-0768 — `[ScriviCore]` EP-063 S1: Tell this story — the edition commit

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-260] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-260.md`](../../Sprints/Closed/Sprint-SP-260.md) · **Date Requested:** 2026-12-02 (user, 2026-12-02: *"As recommended, plan S1"*)

**What:** one atomic call preserves an open or closed project's text, title, credited authors, artwork and provenance as a new, immutable edition; list and get editions (AC3, AC4, Q3, Q4, Q6, Q7). Findings, questions and ACs: the Sprint.

**Built:** `scrivi_bibliography_tell` / `_list_editions` / `_get_edition` (`scrivi_c_api.cpp`, EP-063 section; `scrivi.h`). Tests: `BibliographyCApiTests.cpp` AC3, AC4.

---

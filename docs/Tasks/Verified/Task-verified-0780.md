# Verified Task — T-0780

**Sprint:** [SP-263] · **Epic:** [EP-063] · **Platform:** `[Core]`
✅ **USER-VERIFIED 2026-12-04** (the live pass complete on Mac, iPad and iPhone (steps 1–16, with 13b and 16b added for I-0393, found at step 13); core 949 test cases, the Mac interop suite 417/417, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-04: *"Verify and close SP-263"*)
**Archived:** 2026-12-04.

---

## ✅ T-0780 — `[Core]` EP-063 S3: Add a Completed Work… — admitting a work finished elsewhere

**Epic:** [EP-063] · **Sprint:** [SP-263] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-263.md`](../../Sprints/Closed/Sprint-SP-263.md) (user, 2026-12-03: *"Plan S3b"*); ruled by [SP-262] Q10–Q13 → [`../../Sprints/Closed/Sprint-SP-262.md`](../../Sprints/Closed/Sprint-SP-262.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Plan S3.  Include the two finger swipe (T-0778) and paginated reader (T-0775)."*)

**Status:** ✅ **Verified** 2026-12-04 (user, 2026-12-04: *"Verify and close SP-263"*); implemented 2026-12-03 (user, 2026-12-03: *"Implement SP-263"*). Ruled by SP-262 Q10–Q13 and SP-263 Q1–Q9.

**Implementation:** `ScriviCore/src/public_api/scrivi_c_api.cpp` — the scratch project (`Scratch`, `:4241`; removed in its
destructor, so in every outcome) and `importShaped` (`:4269`: import, title, subtitle, authors); `scrivi_bibliography_admit`
(`:4678`): a readable original read through the scratch project to `text.md`, PDF / EPUB kept (≤ 512 MB, else "tooLarge"), the
form guessed with the Keep's thresholds, the same bytes again → `alreadyAdmitted` unless `force`, `preview` writes nothing;
`works.json` (`readWorkLinks`, `:4148`) — `scrivi_bibliography_make_working_copy` (`:4839`) writes the link, a Tell of the linked
project joins the work, `list_editions` carries `workProjectID`. Declared in `scrivi.h:854`. Binding: `Edition.Source.projectID`
optional, `admittedFrom`, `format`, `report`; `Edition.originalPath`, `workProjectID`, `isRead`, `isAdmitted`
(`Inkwyn/Engine/ScriviEngine.swift:2893`); `bibliographyAdmit` (`:1044`), `bibliographyMakeWorkingCopy`. Tests: core
`BibliographyCApiTests.cpp:326`, `:373`, `:394`; interop `admitCompletedWork`, `workingCopyAndExports`.

**What:** `scrivi_bibliography_admit` — the original kept unaltered in the edition; Markdown, text, .docx and Scrivener read to
`text.md` through the existing import and export; PDF and EPUB kept, not read; the import's `report` kept; an `admission_…`
work; `works.json` links a work to a working project, and a Tell of that project joins the work (H8; Sprint Q10, Q11).

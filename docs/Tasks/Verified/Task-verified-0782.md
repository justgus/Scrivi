# Verified Task — T-0782

**Sprint:** [SP-263] · **Epic:** [EP-063] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-04** (the live pass complete on Mac, iPad and iPhone (steps 1–16, with 13b and 16b added for I-0393, found at step 13); core 949 test cases, the Mac interop suite 417/417, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-04: *"Verify and close SP-263"*)
**Archived:** 2026-12-04.

---

## ✅ T-0782 — `[Cross]` EP-063 S3: Export Work… and Export Bibliography…

**Epic:** [EP-063] · **Sprint:** [SP-263] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-263.md`](../../Sprints/Closed/Sprint-SP-263.md) (user, 2026-12-03: *"Plan S3b"*); ruled by [SP-262] Q10–Q13 → [`../../Sprints/Closed/Sprint-SP-262.md`](../../Sprints/Closed/Sprint-SP-262.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Plan S3.  Include the two finger swipe (T-0778) and paginated reader (T-0775)."*)

**Status:** ✅ **Verified** 2026-12-04 (user, 2026-12-04: *"Verify and close SP-263"*); implemented 2026-12-03 (user, 2026-12-03: *"Implement SP-263"*). Ruled by SP-262 Q10–Q13 and SP-263 Q1–Q9.

**Implementation:** core `scrivi_bibliography_export_edition` (`scrivi_c_api.cpp:4885`: the frozen `text.md` through a
scratch project in the edition's shape, every exporter; `original` copies the admitted file; a kept PDF / EPUB refuses anything
else) and `scrivi_bibliography_export` (`:4921`; the Markdown from `bibliographyMarkdown`, `:4361`). The app: File ▸ Export ▸
Manuscript's writing factored into `exportDocument` / `exportFile` (`ProjectArchiveFlow.swift:220`) — save panel and staging on the
Mac, temporary file and share sheet on iOS, PDF through the print page and `ManuscriptPDF` — and used by Export Work ▸ on a cover
(`HallView.swift:145` → `exportWork` `:285`, The Original… → `exportOriginal` `:296`) and Export Bibliography ▸ in the destination
menu (`KeepView.swift:92`: the shown pen name, All Pen Names → `exportBibliography` `:312`). Tests: core
`BibliographyCApiTests.cpp:423`, `:442`; interop `workingCopyAndExports`.

**What:** `scrivi_bibliography_export_edition` (an edition's frozen text through every existing exporter) and
`scrivi_bibliography_export` (a pen name's bibliography as a document); Export Work… on a cover, Export Bibliography… in the
destination menu (H9; Sprint Q12, Q13).

**Found in the live pass:** [I-0393] — an ePub left out the work's cover art (step 13); fixed in the ePub writer, so File ▸ Export ▸ Manuscript ▸ ePub… carries the project's artwork too. Steps 13b and 16b.

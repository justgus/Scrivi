# Verified Task — T-0781

**Sprint:** [SP-263] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-04** (the live pass complete on Mac, iPad and iPhone (steps 1–16, with 13b and 16b added for I-0393, found at step 13); core 949 test cases, the Mac interop suite 417/417, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-04: *"Verify and close SP-263"*)
**Archived:** 2026-12-04.

---

## ✅ T-0781 — `[Apple]` EP-063 S3: Add a Completed Work… and Make a Working Copy — the Hall

**Epic:** [EP-063] · **Sprint:** [SP-263] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-263.md`](../../Sprints/Closed/Sprint-SP-263.md) (user, 2026-12-03: *"Plan S3b"*); ruled by [SP-262] Q10–Q13 → [`../../Sprints/Closed/Sprint-SP-262.md`](../../Sprints/Closed/Sprint-SP-262.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Plan S3.  Include the two finger swipe (T-0778) and paginated reader (T-0775)."*)

**Status:** ✅ **Verified** 2026-12-04 (user, 2026-12-04: *"Verify and close SP-263"*); implemented 2026-12-03 (user, 2026-12-03: *"Implement SP-263"*). Ruled by SP-262 Q10–Q13 and SP-263 Q1–Q9.

**Implementation:** Add a Completed Work… in the Hall's destination menu (and so the Ground's), below Tell a Story…
(`Inkwyn/Views/KeepView.swift:88`) → the file (`presentAddCompletedWork`, `Inkwyn/App/ProjectArchiveFlow.swift:592`: the Mac's
open panel; iOS's picker, `.completedWork`) → `AdmitSheet` (`Inkwyn/Views/HallView.swift:328`): a preview read off the main thread;
title, subtitle, authors (the default pen name first; add / remove), form, Make a working copy (readable files only); "already in
the Hall" → Admit Again; afterwards the notes, in the import's words (`ImportNotes`, `ProjectArchiveFlow.swift:985`, now shared).
Read this Work for a PDF / EPUB (`HallView.swift:161` → `readOriginal`, `ProjectArchiveFlow.swift:664`): a copy opened by the
system on the Mac; Quick Look (PDF) or the share sheet (EPUB) on iOS. Make a Working Copy… on a cover when no project is on this
device (`HallView.swift:142` → `makeWorkingCopy`, `ProjectArchiveFlow.swift:610`: save panel / folder picker, then opened and
admitted to the Keep). Return to Production… through `workProjectID` (`HallModel.canReturn`, `Inkwyn/App/HallModel.swift:146`).
Literary Information…: Admitted, Admitted from, Format, "Not counted", Notes on the Admission (`HallView.swift:255`); Edition
History… likewise. Failures in words (`HallModel.reason`, `:195`).

**What:** the Hall's Add a Completed Work… (choose the file, title, authors; what its reading keeps), Make a Working Copy at
admission or later, Read this Work through the system's viewer for PDF and EPUB, Return to Production… through the work's link
(H8; Sprint Q10, Q11).

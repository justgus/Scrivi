# Verified Task — T-0779

**Sprint:** [SP-262] · **Epic:** [EP-063] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–14; step 13 removed by ruling; steps 5 and 7 repeated after the long-work fix); core 944 test cases, the Mac interop suite 415/415, iOS 41/41; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0779 — `[Cross]` EP-063 S3: Edition History… and Literary Information…

**Epic:** [EP-063] · **Sprint:** [SP-262] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-262.md`](../../Sprints/Closed/Sprint-SP-262.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Plan S3.  Include the two finger swipe (T-0778) and paginated reader (T-0775)."*)

**Status:** ✅ **Verified** 2026-12-03 (user, 2026-12-03: *"Verify and close"*); implemented 2026-12-03 (user, 2026-12-03: *"Implement SP-262"*). Ruled by SP-262 Q7–Q9.

**Implementation:** the Tell writes `literary {form, bar}` (`ScriviCore/src/public_api/scrivi_c_api.cpp:4227`, documented in
`scrivi.h`); not part of a telling's sameness, so a form change alone makes no new edition. `Edition.literary` (Swift). Sheets in
`Inkwyn/Views/HallView.swift`: `LiteraryInformationSheet` (`:204`) — title, subtitle, edition, told date, the authors and the pen
name each is credited under (renamed since: "now …"), form, bar ("Not recorded" before SP-262), words, the project's title at the
Tell, the typography; `EditionHistorySheet` (`:254`) — the work's editions oldest first, choosing one reads it, and whether its
project is on this device. Both from a cover's context menu (so the destination menu, for the chosen cover) and VoiceOver actions.
Tests: core "a Tell records the work's form and bar"; interop `editionLiteraryAndHistory`.

**What:** the Tell records the work's `literary {form, bar}` (additive, optional); two read-only sheets from a cover's context menu
and the destination menu — Literary Information… (the edition's record) and Edition History… (the work's editions in order, each
readable) (H9; Sprint Q7–Q9).

# Verified Task — T-0776

**Sprint:** [SP-261] · **Epic:** [EP-063] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–15; 15 on the Mac only — no duplicate was left to reach elsewhere); core 943 test cases, the Mac interop suite 411/411, the iOS app builds; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Yes, verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0776 — `[Cross]` EP-063 S2: an edition says which edition it is ("2nd Edition")

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-261] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-261.md`](../../Sprints/Closed/Sprint-SP-261.md) · **Date Requested:** 2026-12-03 (live pass: *"Perhaps we could include
a '2nd Edition' in the title or on the cover page somewhere?"*; *"Build in SP-261"*)

**What:** `editionNumber` — an edition's place among its work's editions — counted by the core when listing or telling, never
stored (an edition never changes; a collapse renumbers). `HallModel.editionLabel` gives "2nd Edition" from the second on; it shows
under the cover beside the date, in the reader's title (the Mac window's subtitle), and in the VoiceOver label.
**Where:** `scrivi_bibliography_list_editions` / `_tell` (`scrivi_c_api.cpp`), `Edition.editionNumber` (`ScriviEngine.swift`),
`HallModel.swift`, `HallView.swift`. **Tests:** `BibliographyCApiTests.cpp` "…numbered per work (T-0776, T-0777)";
`ScriviInteropTests` `editionNumbersAndUnchangedTell`.
**Verify:** change a told work and Tell it again: its cover reads "2nd Edition · <date>"; the reader's title too.

---

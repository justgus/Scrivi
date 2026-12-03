# Verified Task — T-0774

**Sprint:** [SP-261] · **Epic:** [EP-063] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–15; 15 on the Mac only — no duplicate was left to reach elsewhere); core 943 test cases, the Mac interop suite 411/411, the iOS app builds; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Yes, verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0774 — `[Cross]` EP-063 S2: an edition records its typography (Q6 (a) ✅)

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-261] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-261.md`](../../Sprints/Closed/Sprint-SP-261.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Then Plan S2"*)

**What:** an additive, optional `typography` field written by the Tell from the project's settings; its core test and binding (Q6). Findings, questions and ACs: the Sprint.

**Built:** `scrivi_bibliography_tell` (`scrivi_c_api.cpp`) copies `typeface`, `textSize`, `paragraphIndent`, `indentEm` — only the keys `project-settings.json` holds; absent when none; `scrivi.h` documents it. `Edition.Typography` (`ScriviEngine.swift`), `ManuscriptTypography.init(_:)` (`HallView.swift`). Tests: `BibliographyCApiTests.cpp` "records the type the writer chose"; `ScriviInteropTests.swift` `editionTypography`.

---

---

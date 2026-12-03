# Verified Task — T-0770

**Sprint:** [SP-261] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–15; 15 on the Mac only — no duplicate was left to reach elsewhere); core 943 test cases, the Mac interop suite 411/411, the iOS app builds; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Yes, verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0770 — `[Apple]` EP-063 S2: the Hall — pen-name tabs, the grid of covers, the empty state

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-261] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-261.md`](../../Sprints/Closed/Sprint-SP-261.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Then Plan S2"*)

**What:** the Hall model and surface replacing the skeleton: a tab per pen name (and "Uncredited" when needed), a grid of covers newest first, a picker at compact width (AC1, AC6; Q1–Q3, Q8–Q10). Findings, questions and ACs: the Sprint.

**Built:** `Inkwyn/App/HallModel.swift` (`HallModel.tabs`, `credits`, `spokenLabel`; owned by `AppEnvironment.hall`), `Inkwyn/Views/HallView.swift` (`HallSurface`, `EditionCover`, `HallActions`), `KeepView.swift` (`DestinationShell` draws the Hall; its menu gets Tell a Story… and, for the chosen cover, Read this Work / Return to Production…). Tests: `ScriviInteropTests.swift` `hallTabs`.

---

---

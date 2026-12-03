# Verified Task — T-0771

**Sprint:** [SP-261] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–15; 15 on the Mac only — no duplicate was left to reach elsewhere); core 943 test cases, the Mac interop suite 411/411, the iOS app builds; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Yes, verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0771 — `[Apple]` EP-063 S2: Tell this Story… in the Keep and the manuscript

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-261] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-261.md`](../../Sprints/Closed/Sprint-SP-261.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Then Plan S2"*)

**What:** the confirmation sheet, from the Folio's and shelf spine's context menus, the File menu, and the Hall's Tell a Story button with its list of the Keep's works; quiet afterwards (AC2, AC3; Q4, Q8). Findings, questions and ACs: the Sprint.

**Built:** `HallView.swift` (`TellSheet`, `KeepWorkChooser`), `HallModel.tell`, `KeepView.swift` (`WorkCard.menu`, `ShelfView.spineMenu`, the shell's two sheets), `ProjectArchiveFlow.swift` (`ImportExportCommands`: File ▸ Tell this Story… after Export, Mac and iPad), `ProjectSession.tellTarget` + `EditorView.swift` sheet. ⚠️ The confirmation is the sheet's own last state ("… was told. It is in the Hall." + Done), so it shows in whichever window asked.

---

---

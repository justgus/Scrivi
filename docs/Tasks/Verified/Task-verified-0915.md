# Verified Tasks — T-0915, T-0916

**Sprint:** [SP-298] · **Epic:** [EP-065] · **Platform:** `[Apple]` + `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-21** (user, 2026-12-21: *"Pushed, close on green"*): live pass steps 1–7 pass on the Mac, iPad and iPhone (user, 2026-12-21: *"Live Pass Step 7 passes, close"*); finding 1 verified. CI green at `3adb5b52`: Scrivi Apple CI (run 50844675492), Scrivi Linux App CI (run 50844675380), ScriviCore CI (run 50844675535).
**Archived:** 2026-12-21, with [SP-298]'s close.

---

## ✅ T-0915 — `[Apple]` EP-065 S4b: Set Aside… and Send a Copy… of whole scenes, several scenes, and chapters

**Epic:** [EP-065] · **Sprint:** [SP-298] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-298.md`](../../Sprints/Closed/Sprint-SP-298.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-21: *"Pushed, close on green"*) · **Date Requested:** 2026-12-20 (user, 2026-12-20: *"File it as a Task, its own Sprint"*); raised by the user, 2026-12-20: *"How Do I select and set aside a Chapter?  Or more than one Scene?"*

**Scope:** `cutAcrossScenes` gains `keeping: .trunk` and a failure path; `sendSelectionToTrunk` admits a cross-scene selection as ONE entry (text = `copiedRange(sel).source`, spans in `scenes`) and Set Aside cuts it as one structural step, followed by `followTrunkCuts` for undo / redo; the iOS `crossesScene` guards lifted; Set Aside… / Send a Copy… on the navigator's scene and chapter rows; `TrunkModel.worldObjects` over every span. Interop tests (Sprint Q1, Q3–Q7, Q9, Q10).

---

## ✅ T-0916 — `[ScriviCore]` EP-065 S4b: a Trunk entry that spans several scenes

**Epic:** [EP-065] · **Sprint:** [SP-298] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-298.md`](../../Sprints/Closed/Sprint-SP-298.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-21: *"Pushed, close on green"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S4b"*)

**Scope:** `scrivi_trunk_admit` entry option `provenance.scenes:[{sceneID, offsetUtf8, length}]` (validated; the first span stays in `sceneID / offsetUtf8 / length`); `trunk_list` / `trunk_get` return it; `scrivi_trunk_search_entries`' `scenes` filter matches any span. Core tests (Sprint Q2, Q9, Q10).

---

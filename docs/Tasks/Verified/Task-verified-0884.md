# Verified Task — T-0884

**Sprint:** [SP-290] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-16** (live pass steps 1–10 on `791f84ad` (user, 2026-12-15: *"SP-290 Live Steps 1-10 pass"*) and 11–12 on `9d5bcb4a` (user, 2026-12-15: *"Live Pass Steps 11-12 pass"*)); CI green: Linux App at `9d5bcb4a` (run 49714516860), Apple at `9d5bcb4a` (run 49714516846), ScriviCore at `aed71e4d` (run 49708471134).
**Archived:** 2026-12-16, with [SP-290]'s close (user, 2026-12-16: *"Verify and close"*).

---

## ✅ T-0884 — `[Linux]` EP-069 S6b: A mark seen from a Linux project — Sources, relations, Open in Reader, a citation's note

**Epic:** [EP-069] · **Sprint:** [SP-290] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-290.md`](../../Sprints/Closed/Sprint-SP-290.md) · **Status:** ✅ Verified 2026-12-16 — was 🟠 Implemented - Not Verified 2026-12-15 (activated: user, 2026-12-15: *"Activate and implement"*)

**Scope:** Q8, Q9: `ObjectDetailDialog`'s Sources (`:1613`) and the scene's Sources card list a citation from a mark; Open in Reader (for reference, at the mark) there and in relations; bind `scrivi_update_edge`; *Edit Note…* on a citation row ([T-0459] on Linux).

**Reference:** [SP-273] (the Mac's S6b) and its code; [SP-290] findings.

**Implementation (2026-12-15):** `ObjectDetailDialog.{hpp,cpp}` — Sources lists a citation from a mark (❝, beside sources), its note under its name and in its spoken name; one click or Return, its menu's *Open in Reader*, or Related's (renamed for a passage) opens it through `activateEdge` → `ArcadeReader::openMark` (new: the work for reference, at the mark, the reading place unmoved). *Edit Note…* on any citation row, through `scrivi_update_edge` (bound). `EditorShell` hands the Detail the app-support root. Tests: `arcade_smoke` §18 (the passage in the source's Sources, a note kept and shown, Open in Reader). ⚠️ **The scene's Sources card lists a cited passage too, on the Mac and Linux** (user, 2026-12-15: *"Mac and Linux both"*): `SourcesCard.swift` (`SourceEntry.kind`,
`isMark`; ❝ before its name; a click or *Open in Reader*), `EditorView.swift` (`openObjectDetail` sends a mark to
`openInReader`); Linux `SceneInspector.{hpp,cpp}` (`SourceRow::kind`; the same) and `EditorShell::onOpenObjectRequested`
(a mark → `ArcadeReader::openMark`). Tests: Mac `sourcesCardListsCitedPassage`; Linux `object_detail_smoke` §11b.

---

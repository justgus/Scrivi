# Verified Task — T-0825

**Sprint:** [SP-273] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-09** (ctest 997/997, iOS 41/41, visionOS builds, `scripts/check-*.sh` clean; the live pass on Mac, iPad and iPhone (every step)) (user, 2026-12-09: *"Close SP-273"*).
**Archived:** 2026-12-09.

---

## ✅ T-0825 — `[Apple]` EP-064 S6b: *Link to…*, a mark's links both ways, Copy as Quotation

**Epic:** [EP-064] · **Sprint:** [SP-273] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-273.md`](../../Sprints/Closed/Sprint-SP-273.md) · **Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-273"*); was 🟠 Implemented - Not Verified 2026-12-09 (the live pass is the user's) · **Date Requested:** 2026-12-09 (user, 2026-12-09: *"Yes, Plan 6b."*)

**Implemented:** `Inkwyn/Views/ArcadeMarks.swift` — `ArcadeLinkPicker` (*Link to…*: an open project, its scenes and objects, a
relation; citation → `cites`, else `quotes`), `ArcadeMarkLinks` (a mark's links in every project with a bookmark; follow; Unlink in
open ones), Copy as Quotation in the popover and the selection menu (it keeps the passage as a quotation), a link glyph in the
Marks list, History reading *Linked into / Unlinked from <project>*; `ArcadeModel` link verbs (same file) and `read(at:)`
(`App/ArcadeModel.swift`). **Q4 amended:** *Link to…* and Unlink reach every project on the Keep, open or not
(`ArcadeModel.withProject`; scenes from `scrivi_list_scenes`). Project side: a cited mark in Sources (`Detail/ObjectSourcesSection.swift`, click or **Open in Reader**),
the relations list via `ObjectDetailSheet.onOpenMark` → `EditorView`; following a link opens the object's Detail Sheet
(`ProjectSession.pendingNavigationObject`) or selects the scene. iOS: the Reader presents over the Detail Sheet.

**Scope:** In the Reader: *Link to…* (an open project → a scene or object → a relation), the mark popover's links followed into the project, Unlink, Copy as Quotation. In the project: a mark shown in Sources, `CitationPopover` and the relations list, with Open in Reader. Mac, iPad, iPhone. Q4–Q7. AC2.

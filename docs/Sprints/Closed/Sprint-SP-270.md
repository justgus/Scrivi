---
sprint: SP-270
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-07
---

# SP-270 — `[Cross]` [EP-064] S4: Export Collection… and Import Collection…

**Status:** ✅ **CLOSED** 2026-12-07 (user, 2026-12-07: *"So let's log this as a backlog Epic and then close this Sprint."*). Active 2026-12-07 (user, 2026-12-07: *"Implement SP-270"*). Planned 2026-12-07 (user, 2026-12-07: *"Please plan S4"*) — ✅ Q1–Q14 ruled as recommended (user, 2026-12-07: *"As recommended"*); ready to activate.
**Epic:** [EP-064] → [`../Epics/Epic-EP-064.md`](../../Epics/Closed/Epic-EP-064.md) — S4 of eight (Epic Q1): **A7** (Export Collection… and
Import Collection…).
**Carries:** [T-0813] the Collection package and Export in the core · [T-0814] Import, provenance, missing documents and Associate a
File… in the core · [T-0815] the Arcade's Export Collection… and Import Collection…, the missing look, the file type · the live-pass
findings [I-0396] (the Export sheet's title), [I-0397] (Remove and the selection), [I-0398] (Associate a File…).
**Authority:** Revision 0.4 — Acceptance AC-A05 / H03 (*"all four combinations of two independent choices"*; *"independently editable
copy, provenance, rights respected, no dependency; missing documents explicit"*); the Shared Interface Architecture's Arcade menu
(*Import Collection…, Export Collection…*) and its two rows (*"Current revision or full History independently of references only or
distributable documents included"*; *"Editable independent copy with provenance; unavailable document explicitly represented"*).
Epic I-Q7 (`.inkwyncollection`, a zip; DRM-protected documents never included and listed with the reason; reading state, marks and
arrangement never exported), I-Q5, I-Q9; inventory Q7 (a ghosted cover and *Associate a File…*; the exact look is P, ruled in the live
pass). R1 (additive `scrivi_*`), R3, R4.
**Size:** M — two additive endpoints and one small one in the core on the existing miniz and Arcade code; one sheet, one preview, one
file type in the app.

## What reading the code found (2026-12-07, `main` at `c280030`)

1. **A zip writer and a safe reader already exist.** `project_package/ProjectArchive.cpp` writes and reads `.inkwynarchive` with
   miniz: ZIP64, a table of contents as the first entry, a partial file renamed into place (a failed export leaves nothing), and an
   `unsafeEntry` refusal for paths that would leave the folder. The Collection package needs the same, not a second zip layer.
2. **A collected work is a JSON object plus one folder.** `collected/<id>.json` and `collected/<id>/` (`original.<ext>` — a folder
   for a `.scriv` — `text.md` when readable, `cover.<ext>`); a Collection is `collections/<id>.json`; each object's History is
   `history/<id>.jsonl` (`scrivi_c_api.cpp:5008–5062`). So *current revision* is the objects and *full History* adds their `.jsonl`
   files, and *documents included* adds `original.*` and `text.md`.
3. **Every work already knows whether it is protected and what its bytes are.** `protected` (an EPUB with `rights.xml` or non-font
   encryption, an encrypted PDF) and `source.originalSHA256` are on every work (SP-267). The rights rule and duplicate detection need
   nothing new.
4. **Nothing represents a work without its document.** `originalPath` is always present; the arch, Get Info… and (in S5) the Reader
   assume the file is there.
5. **A Collection holds identity IDs.** `createdBy` is the identity in use when it was made — meaningless on another device, and not
   something to send to someone else.
6. **A new Collection's arch goes to the front by itself.** `arcade.json` places any unplaced Collection at the front (SP-268), so an
   import needs no arrangement call.
7. **The archive flow is project-centred.** `ProjectArchiveFlow.swift` (File ▸ Import ▸ / Export ▸) asks about clashes and calls the
   core again; `.inkwynarchive` is declared in `Info.plist` and `Info-iOS.plist`, and a double-clicked one starts Import (SP-206 Q3).
   The Arcade's commands live in `ArcadeActions` (`ArcadeView.swift:562`) and the destination menu.

## Questions — ✅ Q1–Q14 as recommended (user, 2026-12-07: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint, how many Tasks.** | **One**, three Tasks: Export in the core (T-0813), Import in the core (T-0814), then the app (T-0815). The core Tasks carry their own bindings and interop tests. |
| **Q2** | **What is exported.** | **One Collection** per package: the Collection and its members' `collected` objects, in its order, with their **covers always** (an arch without covers cannot be shown, and a cover is the work's face, not its text). A work standing alone is not a Collection and has no Export (put it in one first). Several Collections at once: not now. |
| **Q3** | **The package** (finding 1). | `<name>.inkwyncollection`, a zip written as the archive is (ZIP64, a partial file renamed into place). First entry `collection.json` (`scrivi.collection-package.v1`): `{schema, exportedAt, history: bool, documents: bool, collection, works:[{collectedID, hasDocument, notIncluded?}]}`; then `collected/<id>.json`, `collected/<id>/cover.*`, and as chosen `collected/<id>/original.*` + `text.md` and `history/<id>.jsonl`. Documents are **stored, not compressed** (PDFs and EPUBs already are, and hundreds of them would cost minutes). A later schema is refused on import, never guessed at. |
| **Q4** | **The two choices** (AC-A05). | **History:** *Current revision* (no `history/`) or *Full History* (each member's and the Collection's `.jsonl`). **Documents:** *References only* (metadata and covers) or *Include documents* (`original.*` and `text.md`). Independent, so all four combinations exist; the defaults are **Current revision** and **References only** (the smallest, and nothing distributed by accident). |
| **Q5** | **Rights** (I-Q7, finding 3). | With *Include documents*, a **protected** work's document is **never** included: its entry says `notIncluded: "protected"`, and the export's result lists it with its title. The Export sheet says, before saving, how many will be left out and why. Anything else is the writer's to distribute; the sheet says so in one line (*"Include only documents you may share."*). A document missing on this device (Q11) is `notIncluded: "missing"`. |
| **Q6** | **What is never exported** (I-Q7, I-Q9, finding 5). | Reading state, marks, the arrangement (`arcade.json`: arch order, spacing, the featured work), and **`createdBy`** — no person's identity leaves the device. `source.admittedFrom` (the original file's name) stays: it is part of the work's provenance. |
| **Q7** | **Import is an independent copy** (*"no dependency"*). | Every imported object gets a **new ID**: a new Collection, new `collected_…` works, so the package can be imported twice, or by its own writer, without touching what is there. `createdBy` is the importer's identity. The Collection keeps its name (Collections may share a name; S1 allows it). It arrives as a new arch at the front (finding 6). |
| **Q8** | **Provenance.** | Each imported work and the Collection gain `provenance: {package (the file's name), exportedAt, importedAt, originalID}`. Shown in Get Info… under *Imported from*. Editable fields stay editable; `provenance` is not. With *Full History*, the package's lines come first, their IDs rewritten to the new ones, then an `import` line; with *Current revision*, the `import` line is the first. |
| **Q9** | **A work already in the Arcade** (same `originalSHA256`). | **Joined, not copied**, as Add a Work… skips by default (SP-269 Q17): the new Collection holds the existing work, whose metadata is **not** overwritten. The preview lists them as *already in the Arcade*; a switch *Add copies instead* (off) makes independent copies. If the existing work is missing its document and the package carries it, the document **fills it in**. |
| **Q10** | **The import preview.** | Before anything is written: a sheet with the Collection's name and description, the package's choices, each work's title and kind marked *new*, *already in the Arcade* or *document not included* (with why), and **Import** / Cancel. Same shape as the bulk sheet (SP-269 Q16). |
| **Q11** | **A missing document** (finding 4; *"unavailable document explicitly represented"*). | A work imported without its document is a full `collected` work with **`document: "missing"`** and no `originalPath` / `textPath`. Its cover is drawn **ghosted** (dimmed, with a small *missing document* badge; the exact look is P, ruled in the live pass); VoiceOver adds *"document missing"*; Get Info… says so. It can be moved, copied, described and exported (as references, Q5) like any other. Open (S5) is disabled for it. |
| **Q12** | **Associate a File…** (inventory Q7). | On a missing work's menu: choose a file; if its SHA-256 is the work's `originalSHA256` it is kept as the original (text and wordCount made as Add a Work… makes them) and the work is whole; if it differs, ask *"This file is not the one that was exported. Use it anyway?"* (Use it re-reads format, bytes and digest; the metadata stays). Not undoable, as an admission is not (S1). A new core call: `scrivi_arcade_associate(appSupportRoot, collectedID, sourcePath, {force?})`. |
| **Q13** | **Undo.** | **Export** changes nothing. **Import:** one Undo removes the **Collection** (its arch goes); the works it brought stay, standing alone, as SP-269 Q17 and S1 rule for admissions. Remove from the Arcade removes them, as for any work. |
| **Q14** | **Where the commands are.** | **Export Collection…** on a Collection's context menu, and in the destination menu (it asks which Collection when none is selected). **Import Collection…** in the destination menu, and by **opening a `.inkwyncollection`** (double-click in the Finder, *Open in* from Files on iPad / iPhone), which brings the Arcade forward and shows the preview (as SP-206 Q3). The type `com.caposoft.scrivi.collection` (as the archive's `com.caposoft.scrivi.archive`: conforms to `public.zip-archive` and `public.data`) is declared in both `Info.plist`s. Not in File ▸ Import ▸ / Export ▸, which are the project's. |

## Endpoints (additive, R1)

- `scrivi_arcade_export_collection(appSupportRoot, collectionID, destPath, optionsJSON {history: bool, documents: bool})` →
  `{path, works, documents (included), notIncluded:[{collectedID, title, reason: protected | missing}], bytes}`. Refused
  `notFound`; a failure leaves no file at `destPath`.
- `scrivi_arcade_import_collection(appSupportRoot, packagePath, optionsJSON {preview?, copies?})` → preview: `{name,
  description, exportedAt, history, documents, works:[{title, format, hasDocument, notIncluded?, alreadyCollected?}]}`, nothing
  written; else arcade_arrangement's result plus `{collectionID, added:[id], joined:[id], missing:[id], inverse}`. Refused (nothing
  written): `notACollection`, `laterSchema`, `unsafeEntry`.
- `scrivi_arcade_associate(appSupportRoot, collectedID, sourcePath, optionsJSON {force?})` → `{work}`, or `{mismatch: true}` with
  nothing written when the digest differs and not `force`.

## Acceptance criteria

- **AC1** — Export writes a `.inkwyncollection` for each of the **four** combinations; its contents are exactly Q3/Q4's; a protected
  work's document is never in it and is listed; nothing of Q6 is in it; a failed export leaves no file; core tests (T-0813).
- **AC2** — Import of each of the four packages makes an independent copy (new IDs, provenance, History as Q8); an existing work is
  joined (Q9), or copied with *copies*; a work without its document is `missing`; a later schema, a non-package and an escaping entry
  are refused with nothing written; a re-import beside the original changes nothing of the original; the inverse removes the
  Collection only; core tests (T-0814).
- **AC3** — Associate a File…: the same file makes the work whole; a different one asks first; core tests (T-0814).
- **AC4** — The app: Export Collection… (the two choices, the rights line, the count left out, the save panel / exporter), Import
  Collection… (the preview, then the arch at the front, one Undo), the ghosted cover and its VoiceOver, Associate a File…, *Imported
  from* in Get Info…, opening a `.inkwyncollection` from the Finder or Files; interop tests for the three endpoints (T-0815).
- **AC5** — The live pass on the Mac, iPad and iPhone, a round trip of all four combinations including a protected EPUB and a `.scriv`
  original; CI green (A15).

## Not in this Sprint

Exporting several Collections, or a standalone work; reading state, marks and arrangement in any package (I-Q7); the Reader and *Open*
on a work (S5); merging an imported work's metadata into an existing one; a Stop for a long export (the call is one core call; it runs
off the main thread with an indeterminate progress line — if hundreds of documents make that too long, a Stop is a follow-up); the
Linux Arcade (R4).

## Build order

1. [T-0813] `arcade/CollectionPackage.{hpp,cpp}` (in `Inkwyn.xcodeproj` and CMake): the manifest, the export on miniz reusing
   `ProjectArchive`'s writer helpers; `scrivi_arcade_export_collection`; core tests for the four combinations, rights, Q6.
2. [T-0814] Import in the same file: the safe reader, ID rewriting, provenance, Q9's join and fill, `missing`, the inverse;
   `scrivi_arcade_associate`; core tests; then `ScriviEngine` bindings and interop tests for all three.
3. [T-0815] the app: `ArcadeModel` export / import / associate; the Export sheet; the import preview sheet; the ghosted cover;
   Get Info…'s provenance; the UTType and the open-file path on the Mac and iOS. Then the live pass.

## Live pass (Mac, then iPad and iPhone) — to run

1. A Collection of five: an EPUB, a protected EPUB, a PDF, a `.docx`, a `.scriv`. **Export Collection…** from its menu: the sheet
   offers the two choices, defaults *Current revision* and *References only*; with *Include documents* it says *1 will be left out
   (protected)* and *Include only documents you may share.*
2. Export all four combinations. Each saves a `<name>.inkwyncollection`; the result names the protected one as left out.
3. **Import Collection…** the *references only* package: the preview lists five works *already in the Arcade*. Turn on *Add copies
   instead* and import: a new arch at the front with five works, every cover **ghosted**, VoiceOver *"… document missing"*.
4. Get Info… on one: *Imported from <package>, exported <date>*; its fields edit, with History starting at *import*.
5. ⌘Z: the imported Collection's arch goes; its works stand alone. Remove them from the Arcade.
6. **Associate a File…** on a missing work with the very file: it becomes whole (the ghost lifts). With a different file: the question
   first; *Use it* makes it whole.
7. Import the *full History + documents* package with *Add copies instead*: four whole works and the protected one missing; History
   shows the exported lines, then *import*.
8. Import it again without copies: the works are joined, not duplicated; the original Collection is unchanged.
9. Double-click a `.inkwyncollection` in the Finder (Mac) / open it from Files (iPad, iPhone): the Arcade comes forward with the
   preview.
10. A renamed `.zip` that is not a package, and a package from a later version: refused with a message, nothing added.

## Progress

- 2026-12-07 — Planned (user, 2026-12-07: *"Please plan S4"*). IDs from `next-id.py`: SP-270, T-0813–T-0815.
- 2026-12-07 — ✅ Q1–Q14 ruled as recommended (user, 2026-12-07: *"As recommended"*).
- 2026-12-07 — 🟡 Activated (user, 2026-12-07: *"Implement SP-270"*); T-0813–T-0815 in Task-active.
- 2026-12-07 — Built. T-0813–T-0815 → 🟠 Implemented - Not Verified. ctest **987/987** (new: four `[arcade]` cases — the four
  combinations, import / join / fill / History / Undo, the refusals, Associate a File…); Mac interop **441/441** (new:
  `ArcadeCollectionPackageInteropTests` ×2); iOS **41/41**; visionOS builds (three engine stubs); no warnings; `scripts/check-*.sh`
  pass. ⚠️ One of five Mac test runs reported 2 issues and was not captured; the four after it were clean. ⚠️ Nothing seen on
  screen: the sheets, the ghosted cover and opening a file from the Finder / Files are the live pass's.
  - Core: `ScriviCore/src/arcade/CollectionPackage.{hpp,cpp}` (the zip: writer, safe reader); `scrivi_arcade_export_collection`,
    `scrivi_arcade_import_collection`, `scrivi_arcade_associate` in `scrivi_c_api.cpp` (declared in `scrivi.h`). Shared on the way:
    `ProjectArchive::safeEntryName` (was file-private), the readable-text step of Add a Work… (`readOriginalText`), a Collection's
    `provenance`, `workView` leaving out the paths of a missing work.
  - App: `ArcadeModel` (export, preview, import on the change queue with its Undo, associate), `ArcadeExportSheet`,
    `ArcadeImportSheet`, the ghosted cover and *document missing* for VoiceOver, Get Info…'s *Imported from* and Associate a File…,
    the menus (`ArcadeActions`, the destination menu), `AppEnvironment.exportCollection` (the save panel / share sheet, as every
    export), a `.inkwyncollection` opened from the Finder or Files (`openProjectFile`), `com.caposoft.scrivi.collection` in both
    `Info.plist`s. `CollectedWork.originalPath` is now optional.
  - Built as ruled, with these readings to confirm in the live pass: the export runs outside the Arcade's lock (only gathering what
    goes in holds it); a work filled in by a later package gets an `associate` History line; a non-package zip is
    *notACollection*, a package with a stray path *unsafeEntry*.
  - ⚠️ Known limit, not ruled: Add a Work… of the very file a missing work lacks says *already in the Arcade* (it matches by
    SHA-256) and does not fill it in — Associate a File… does.
- 2026-12-07 — Live-pass finding, step 1 (user, 2026-12-07: *"1.  When the Export Collection panel is displayed for a selected Collection, it does not display the Collection Picker.  In that case the name fo the Collection must appear in the title."*) → [I-0396], fixed: the sheet's title names the Collection when there is no
  picker. Mac interop 441/441; iOS and visionOS build; no warnings.
- 2026-12-07 — Live pass, Mac: steps **1–4 pass** (user, 2026-12-07: *"Step 1-4 pass.  Step 5.  I am able to select multiple entries in the Arcade by using Cmd-Click.  Yet, when multiple items are selected and I select Remove from Archive, only the last item selected is removed. … Step 6 did not appear to work.  Tried it twice."*). Two findings, both 🔵 Open:
  [I-0397] (step 5: Remove from the Arcade acts on the clicked work, not the ⌘-click selection) and [I-0398] (step 6: Associate a
  File… does nothing — likely the file importer's Binding clears the work before its closure reads it). Paused there (user,
  2026-12-07: *"We'll leave it there for now."*); steps 6–10 still to run.
- 2026-12-07 — [I-0397] and [I-0398] fixed (user, 2026-12-07: *"Fix I-0398 and I-0397"*) → 🟠 Resolved - Not Verified. Remove from the Arcade on a
  selected work takes the whole selection, one Undo (only Remove follows the selection — the default, not ruled); Associate a
  File…'s picker has its own flag, so dismissing it no longer clears the work first. New test `removeSelection`. iOS **41/41**;
  visionOS builds; no warnings. Mac interop **442/442** (run after the app, open from Xcode, was quit — user, 2026-12-07:
  *"Quit it, run tests"*). Resume the live pass at step 5.
- 2026-12-07 — ✅ **Live pass (Mac): all ten steps pass** (user, 2026-12-07: *"All Live Pass steps pass.  The default is incorrect.  Actions like Copy and Move on Multiple selections should apply to all selected objects."*). The default taken for [I-0397] was wrong:
  Move / Copy to Collection (and New Collection…), Remove from Collection and Stand Alone now follow the selection too, each one
  Undo (`ArcadeModel.actedOn`); Get Info…, Associate a File… and Move Earlier / Later stay on the clicked work. New test
  `menuFollowsSelection`. Mac interop 443/443 (the T-0739 Weave flake once, clean on rerun); iOS 41/41; visionOS builds; no
  warnings. ~~iPad and iPhone are still to run~~ — ⛔ **wrong**: see the correction below.

- 2026-12-07 — ⛔ **Correction:** the entry above wrongly says iPad and iPhone were still to run. The live pass — all ten steps — passed on
  **Mac, iPad and iPhone**, and multiple-selection Copy and Move were tested on all three (user, 2026-12-07: *"When I said the steps pass I meant they pass for both Mac, iPad, and iPhone.  Also now I've tested multiple selection Copy and Move on all three platforms as well."*).
- 2026-12-07 — **Raised, not in scope:** the iPhone Duo's layouts (the menu bar on the right, smaller covers in compact widths with a
  larger one in Get Info…, half-folded reading and a Keep that keeps works out of the fold) → logged as the backlog Epic
  [EP-067] (user, 2026-12-07: *"So let's log this as a backlog Epic and then close this Sprint."*).
- 2026-12-07 — ✅ **Closed** (user, 2026-12-07: *"So let's log this as a backlog Epic and then close this Sprint."*). T-0813–T-0815 and I-0396–I-0398 ✅ Verified. ⚠️ Linux not built (another Epic), CI not
  checked; nothing committed at the close.


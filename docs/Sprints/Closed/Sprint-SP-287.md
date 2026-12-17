---
sprint: SP-287
epic: EP-069
status: Closed
platform: Linux
created: 2026-12-15
---

# SP-287 — `[Linux]` [EP-069] S4: Export Collection… and Import Collection…

**Status:** ✅ **CLOSED** 2026-12-15 (user, 2026-12-15: *"Verify and close"*), after Linux App CI green at `1c3d1d26` (run 49583489551); all 10 live-pass steps ✅ on `scrivi-vm`, step 10 with the Mac (user, 2026-12-15: *"committed, pushed, built, run.  Live Pass Steps 1-10 pass."*). Activated 2026-12-15 (user, 2026-12-15: *"Activate and implement"*). Planned 2026-12-15 (user, 2026-12-15: *"Please begin planning S4."*). ✅ **Q1–Q8 ruled as recommended** (user, 2026-12-15: *"As recommended"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S4 of seven (Epic Q9). Closes **LA7**; feeds LA15.
**Carries:** [T-0871] Export Collection… · [T-0872] Import Collection… and Associate a File….
**Reference:** the finished Mac surface as [SP-270] left it, and its rulings Q1–Q14 and live-pass findings [I-0396] (the sheet's
title names the Collection when there is no picker) and [I-0397] (Copy / Move follow the selection; Get Info… and Associate a
File… stay on the clicked work); the endpoints' contract in `ScriviCore/include/scrivi/scrivi.h:929–951`.
**Size:** S–M — the core and its bindings are done; two dialogs, three commands and a refusal path in the Linux Arcade.

---

## What reading the code found (2026-12-15, `main` at `f777551e`)

1. **The core is finished and Linux already binds it.** `scrivi_arcade_export_collection`, `_import_collection` and `_associate`
   (SP-270) are bound in `ScriviBridge.cpp:2456–2464` and exercised by `arcade_bridge_smoke.cpp:100–107` (S1 bound all 26). **No core
   change, no Mac change.**
2. **The missing look already exists on Linux.** SP-284 drew a missing work ghosted (`ArcadeSurface.cpp:698–744`: 0.45 opacity, the
   cover in greyscale, a question mark), named it *"…, document missing"* to AT-SPI (`:568`), and Get Info… shows *Imported from* and
   *Its document did not come with it.* (`ArcadeInfo.cpp:243–250`). Nothing on Linux has yet produced such a work, so none of it
   has been seen.
3. **An import's Undo needs nothing new.** `ArcadeSurface::recorded(inverse, name)` (`ArcadeArrange.cpp:121`) already pushes a core
   inverse as one Undo, as Add a Work… does (SP-285 Q1); Redo replays the inverse's inverse.
4. **The Linux Arcade has no Export or Import command.** The plate's menu (`ArcadeArrange.cpp:437–447`), the empty-space menu
   (`ArcadeSurface.cpp:860`) and the destination menu (`LandingWindow.cpp:326`) are where they belong.
5. ⚠️ **`AsyncCall`'s default timeout is 5 s** (`AsyncCall.hpp:56`) and discards a late result. An export with documents, or an import
   of one, can take longer than that; these calls need a timeout of 0 and a progress line, as the archive's do.
6. ⚠️ **Linux has no desktop entry or MIME type** for any Inkwyn file, and `main.cpp` reads no file argument: a `.inkwynarchive`
   does not open from the file manager either. That is [EP-056]'s packaging.
7. **Add a Work… on Linux takes `.scriv` folders and marks protected files** (`ArcadeAdd.cpp:122–141`, `:286`), so the Mac's
   live-pass Collection (an EPUB, a protected EPUB, a PDF, a `.docx`, a `.scriv`) can be made on `scrivi-vm`.

## Questions — ✅ ruled as recommended (user, 2026-12-15: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Tasks.** | **Two**, both `[Linux]`: [T-0871] Export Collection… · [T-0872] Import Collection… and Associate a File…. The core's three endpoints are used as they are (finding 1); nothing is added to them. |
| **Q2** | **The Export dialog** (Mac Q4, Q5, [I-0396]). | A `QDialog` as the Mac's sheet: a **Collection picker only when none was chosen**, otherwise the title names the Collection; **History:** *Current revision* / *Full History*; **Documents:** *References only* / *Include documents*; defaults *Current revision* and *References only*. With *Include documents* it says, before saving, *"N will be left out (protected)"* and *"… (missing)"*, counted from the members' `protected` and `document` already loaded, and the line *"Include only documents you may share."* **Export…** then asks where in a save dialog, `<name>.inkwyncollection`. |
| **Q3** | **Running it** (finding 5). | Off the UI thread through `AsyncCall` with **no timeout** and an indeterminate progress line in the dialog; the Arcade stays usable. On success a message names the file and lists each work left out, by title and reason; on failure, the core's reason, and no file is left (the core's guarantee). Export is not on the Undo list. |
| **Q4** | **Where the commands are** (finding 4, Mac Q14). | **Export Collection…** on a Collection's plate menu (that Collection), and in the destination menu (the selected Collection, or the picker). **Import Collection…** in the destination menu and the Arcade's empty-space menu, beside Add a Work…. Never in File ▸ Import / Export, which are the project's. Associate a File… on a missing work's menu only (Q6). |
| **Q5** | **The Import preview and its Undo** (Mac Q7–Q10, Q13; finding 3). | A file dialog for `*.inkwyncollection`, then the core's preview in a dialog shaped as Add a Folder…'s list (`ArcadeAdd`): the name, description, the package's two choices, each work's title and format marked *new*, *already in the Arcade* or *document not included* (with why), *Add copies instead* (off), **Import** / Cancel. The import runs as Q3; its arch arrives at the front; **one Undo, "Import Collection"**, removes the Collection and leaves its works standing alone (`recorded(inverse)`). The core's refusals in plain words: *"This is not an Inkwyn Collection."* (notACollection), *"This Collection was made by a later Inkwyn."* (laterSchema), *"This Collection's contents are not safe to open."* (unsafeEntry); nothing is added. |
| **Q6** | **Associate a File…** (Mac Q12, [I-0398]). | On a missing work's menu (and only there): a file dialog; the same file (by SHA-256) makes the work whole and the ghost lifts; a different one asks *"This file is not the one that was exported. Use it anyway?"*, and *Use It* sends `force`. Not undoable, as an admission is not. It acts on the clicked work, not the selection ([I-0397]'s ruling). |
| **Q7** | **Opening a `.inkwyncollection` from the file manager** (finding 6; Mac Q14). | **Not in this Sprint**: it needs a desktop entry and a MIME type, which `.inkwynarchive` lacks too. I'd add it to [EP-056]'s scope beside the archive, and not add a command-line path the desktop has no way to pass. LA7 does not name it. |
| **Q8** | **Tests and verification.** | `arcade_smoke` §15 in the real Landing window: the dialog's defaults and counts, the four combinations exported, the preview's marks, an import and its one Undo and Redo, Associate a File… matching and mismatching, the three refusals. `arcade_bridge_smoke` stays as is. A **live pass on `scrivi-vm`**, plus **one package each way between the Mac and `scrivi-vm`** (the format is the core's; this checks it). No Mac, iPad or iPhone change, so no pass there beyond that step. CI green. |

## Acceptance criteria

- [x] **AC1** — [T-0871] Export Collection… as Q2–Q4: the dialog, its defaults, the counts and the rights line, the save dialog, the
      four combinations, the result naming what was left out, off the UI thread with no timeout (LA7).
- [x] **AC2** — [T-0872] Import Collection… as Q4, Q5: the preview, *Add copies instead*, the arch at the front, one Undo and its Redo,
      the three refusals with nothing added; the ghosted cover, its AT-SPI name and Get Info…'s *Imported from* seen for the first
      time; Associate a File… as Q6 (LA7).
- [x] **AC3** — Q8's tests; all Linux smokes green on `scrivi-vm`; the live pass on `scrivi-vm`, with a package from the Mac imported
      on Linux and one from Linux imported on the Mac; CI green (LA15).

## Not in this Sprint

Opening a `.inkwyncollection` from the file manager (Q7 → [EP-056]); exporting several Collections or a work standing alone, and
reading state, marks or the arrangement in any package (the Mac's own limits, SP-270); a Stop for a long export (the Mac has none);
the known limit carried from the Mac: Add a Work… of the very file a missing work lacks says *already in the Arcade* and does not fill
it in — Associate a File… does.

## Build order

1. [T-0871] `ArcadeExchange.{hpp,cpp}` (CMake; one file pair for both Tasks, as built): the dialog, the save dialog, the call; the menus (plate, destination).
2. [T-0872] in the same file: the file dialog, the preview, the import and its Undo, the refusals; Associate a File… on a
   missing work's menu; Import Collection… in the destination and empty-space menus.
3. `arcade_smoke` §15; all smokes on `scrivi-vm`; then the live pass after your push.

## Progress log

- **2026-12-15** — 🔵 Planned (user, 2026-12-15: *"Please begin planning S4."*). IDs from `next-id.py`: SP-287, T-0871–T-0872. Q1–Q8 to rule.
- **2026-12-15** — ✅ Q1–Q8 ruled as recommended (user, 2026-12-15: *"As recommended"*). Q7: opening a `.inkwyncollection` from the file manager goes to [EP-056]'s scope. Still 🔵 Planning.
- **2026-12-15** — 🟡 Activated (user, 2026-12-15: *"Activate and implement"*). T-0871 first.
- **2026-12-15** — 🟠 **T-0871, T-0872 Implemented - Not Verified.** Linux only, as planned: `ArcadeExchange.{hpp,cpp}`, the import as
  a step in the Arcade's write queue, the commands in `addCommands`. Green on `scrivi-vm`: ctest 1,019/1,019, all 55 Linux smokes
  (`arcade_smoke` §15 new). **Choices of mine to know:** Import and Export Collection… sit in every Arcade menu (a cover's too, beside
  Add a Work…), because the destination menu is built from the same commands and would otherwise list Export twice; an export that
  left documents out says so in a message rather than the six-second notice, so the titles can be read; the imported Collection is
  not selected, the Arcade scrolls to the top where its arch is; and, as every Linux Collection so far, no `createdBy` is sent (the
  Mac sends the identity). Nothing seen on screen yet: the dialogs, the ghost and AT-SPI's reading are the live pass's. CI has not run.
- **2026-12-15** — ✅ **Live pass: steps 1–10 pass** (user, 2026-12-15: *"committed, pushed, built, run.  Live Pass Steps 1-10 pass."*), step 10 being the package each way between the Mac and
  `scrivi-vm`. CI green on `1c3d1d26` (Scrivi Linux App CI, run 49583489551). Every AC met; T-0871, T-0872 await your verification
  and the Sprint its close.
- **2026-12-15** — ✅ **Closed** (user, 2026-12-15: *"Verify and close"*). T-0871, T-0872 ✅ Verified and archived. LA7 met.

## Live pass — ✅ passed 2026-12-15 on `scrivi-vm`, with step 10 on the Mac (`~/Dev/Scrivi`, `build-native/platforms/linux/scrivi_linux`)

1. Make a Collection of five: an EPUB, a protected EPUB, a PDF, a `.docx`, a `.scriv`. **Export Collection…** from its plate's menu:
   the title names the Collection; the defaults are *Current revision* and *References only*. Choose *Include documents*: it says
   *1 will be left out (protected)* and *Include only documents you may share.*
2. Export all four combinations. Each saves a `<name>.inkwyncollection`; the result names the protected one as left out. Export
   Collection… from the destination menu with nothing selected: it asks which Collection.
3. **Import Collection…** the *References only* package: the preview lists five works *already in the Arcade*. Turn on *Add copies
   instead* and Import: a new arch at the front, five covers **ghosted**; Orca (or Accerciser) reads *"…, document missing"*.
4. Get Info… on one: *Imported from <package>, exported <date>*, and *Its document did not come with it.*; its fields edit.
5. Ctrl+Z: the imported arch goes and its five works stand alone. Ctrl+Shift+Z: it is back. Remove the five from the Arcade.
6. **Associate a File…** on a missing work with its very file: the ghost lifts. With a different file: the question first; *Use It*
   makes it whole.
7. Import the *Full History + Include documents* package with *Add copies instead*: four whole works and the protected one missing;
   Get Info…'s History shows the exported lines, then the import.
8. Import it again without copies: the works are joined, not duplicated; the original Collection is unchanged.
9. A renamed `.zip` that is not a package: refused, nothing added.
10. **Across platforms.** Export a Collection *with documents* on the Mac, copy it to `scrivi-vm` and import it there: the works open
    their Get Info… with the Mac's metadata. Then the reverse: a package exported on `scrivi-vm`, imported on the Mac.

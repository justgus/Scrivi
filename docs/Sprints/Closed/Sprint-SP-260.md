---
sprint: SP-260
epic: EP-063
status: Closed
platform: Cross
created: 2026-12-02
---

# SP-260 — `[Cross]` [EP-063] S1: the Bibliography World, editions, Tell, pen-name IDs — the core

**Status:** ✅ **CLOSED** 2026-12-03 (user, 2026-12-03: *"When the CI is green, mark the Tasks as verified and the Sprint as closed."*) — T-0766–T-0769 ✅ Verified; ctest 946/946 on `scrivi-vm`; the Mac interop suite 406/406; CI green on `e905d4d`; the four departures accepted (user, 2026-12-03: *"Accept them"*). Was 🟡 Active 2026-12-02 (user, 2026-12-02: *"Implement SP-260"*).
**Epic:** [EP-063] → [`../Epics/Closed/Epic-EP-063.md`](../../Epics/Closed/Epic-EP-063.md) — S1 of five (Epic Q1). The core side of **H1–H4**; feeds
H14. No Hall surface yet (S2): this Sprint ends in endpoints, their tests, and the Swift bindings with interop tests.
**Carries:** [T-0766] the Bibliography World and the `edition` kind · [T-0767] pen-name IDs · [T-0768] Tell this story — the edition
commit · [T-0769] the `ScriviEngine` bindings and interop tests.
**Rulings it builds on:** the Stage 0 inventory I-Q1–I-Q4, I-Q6, I-Q8 ([`../Scrivi_Hall_Integration_Inventory_v0_1.md`](../../Scrivi_Hall_Integration_Inventory_v0_1.md));
Epic Q6 (an edition's text is the manuscript as the writer sees it).
**Size:** M–L — all core, plus bindings; no UI.

## What reading the code found (2026-12-02, `main` at `6c5ca90`)

1. **A world is reached only through a project.** `WorldStore::createWorld(projectRoot, …)` writes the package AND the project's
   `binding.json`; every object endpoint takes a `projectRootPath` and finds the world through the binding (`scrivi_save_object`,
   `scrivi_c_api.cpp:1960`, `SCRIVI_PROJECT_WRITE`). Nothing can open a world by its own root — except the authorship endpoints,
   which take `projectRootOrWorldPath`. The Bibliography World (I-Q1) has no project.
2. **A new storable kind shows up everywhere.** `scrivi_list_object_kinds` derives from `kAllStorableKinds` (as it must); the Mac and
   Linux build their kind lists from it. Adding `edition` there puts an Editions section in EVERY world's views — a writer could
   create an "edition" in her fantasy world. `objectKindIsWorldScoped()` is a switch over the kinds (`ObjectTypes.hpp:165`).
3. **An edition is not an ordinary object.** World objects are one JSON file each; an edition also carries the manuscript text, the
   artwork image and, for an admitted work (S3), the original file.
4. **Pen names are bare strings** (`scrivi.penNames.v1`, `{penNames:[…], default}`, `scrivi_c_api.cpp:3840`). PUT replaces the list;
   a rename is indistinguishable from a removal plus an addition.
5. **The pieces a Tell needs exist, for a project:** `scrivi_export_manuscript` format markdown (`SCRIVI_PROJECT_READ` — no open
   needed) gives the text with the title page and byline; `scrivi_get_authors` the credited authors; `scrivi_get_project_summary`
   the title and the committed artwork; `project-settings.json` the subtitle.
6. **The Keep offers a Tell on a CLOSED work** (Epic Q4): the core must read a project that is not open — as the summary and the
   export already do.

## Questions — ✅ Q1–Q8 as recommended (user, 2026-12-02: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **How the core reaches the Bibliography World** (finding 1). | **Dedicated endpoints** that take `appSupportRoot` and find or create `<appSupportRoot>/Bibliography.inkwynworld` themselves: `scrivi_bibliography_tell`, `_list_editions`, `_get_edition`. The general object endpoints are not widened in S1; the Worldbuilder view (H1's browse half) comes in S3, read-only, through a world-root variant of the object list. |
| **Q2** | **`edition` and every other world's views** (finding 2). | `edition` joins `kAllStorableKinds` (the rule) and `scrivi_list_object_kinds` gains a derived flag, `bibliographyOnly`, from a new `objectKindIsBibliographyOnly()` beside `objectKindIsWorldScoped()`. The apps leave such kinds out of an ordinary world's views. Alternative: not an ObjectKind at all — but then the Worldbuilder access (I-Q1) has nothing to show. |
| **Q3** | **Where an edition's contents live** (finding 3). | The object `objects/editions/<editionID>.json` (metadata, authors, provenance, visibility) plus a folder `editions/<editionID>/` holding `text.md` and `artwork.png` (and `original.<ext>` from S3). Written to a temporary folder, then renamed into place; the object last — a failed Tell leaves nothing. |
| **Q4** | **The edition's fields.** | `editionID`, `workID` (the source `projectID`; an admission ID in S3), `title`, `subtitle?`, `authors:[{displayName, penNameID?}]`, `toldAt`, `source:{projectID, projectTitleAtTell, historyEventID?}`, `visible: true` (I-Q8), `literary:{}` (S3), `textFormat: "markdown"`, `wordCount`. Schema `scrivi.edition.v1`. |
| **Q5** | **Pen-name IDs without breaking the contract** (finding 4). | `pen-names.json` gains `entries:[{id, name}]` beside `penNames` (kept, the same order). GET returns both; a file without `entries` gets IDs on its first read-and-write. A new `scrivi_rename_pen_name(appSupportRoot, id, newName)` keeps the ID; PUT still works as today and matches unchanged names to their IDs. |
| **Q6** | **Which pen names an edition credits.** | At the Tell, each named, active author whose display name equals a pen name (exact, trimmed — the byline's rule) records that pen name's ID; others are credited by name only (I-Q4). Unnamed authors are never credited. A Tell with no matching pen name is allowed: the edition is in the Hall under no tab until S2 decides where (⚠️ S2 question). |
| **Q7** | **Tell on an open project.** | The core waits for the project's queued writes first (as `scrivi_export_archive` does), so the edition holds what the writer sees. Closed projects are read directly. |
| **Q8** | **Linux.** | Core only, so Linux gains the endpoints for free; `ScriviBridge` bindings wait for the Linux Hall Epic (R4). The core tests run on CI's Linux job as always. |

## Acceptance criteria

- **AC1** — the Bibliography World is created on first use in the app-support folder, is a valid `.inkwynworld`, and is found again
  on the next call; no project is involved (Q1).
- **AC2** — `edition` is a storable, world-scoped, bibliography-only kind, every list derived; an ordinary world's kinds list marks it
  so; the apps' kind lists still come from `scrivi_list_object_kinds` (Q2; the standing rule).
- **AC3** — Tell this story preserves the text (Markdown with the title page), title, subtitle, credited authors with pen-name IDs,
  the artwork image and provenance; it works on an open and on a closed project; a failure at any step leaves no edition (Q3, Q4,
  Q6, Q7).
- **AC4** — an edition never changes: edit, rename, re-art and re-Tell the project — the first edition's files are byte-identical;
  the second Tell makes a second edition of the same work (H4).
- **AC5** — pen names have stable IDs: old files upgrade without loss; a rename keeps the ID; PUT keeps the IDs of unchanged names;
  the existing GET fields are unchanged (Q5).
- **AC6** — `ScriviEngine` binds every new endpoint; interop tests for Tell, list, get and the pen-name rename; the Mac suite passes.
- **AC7** — core tests for every new endpoint; ctest and CI green.

## Build order

1. [T-0767] pen-name IDs (smallest, and Tell needs them).
2. [T-0766] the World on first use, the `edition` kind and its derived flag.
3. [T-0768] Tell, list, get — the atomic write; the immutability test.
4. [T-0769] the Swift bindings, interop tests.

## What was built (2026-12-02/03)

- **T-0767 pen-name IDs** — `pen-names.json` gains `entries:[{id, name}]` beside `penNames` (`penname_<uuid7>`); a file without IDs
  gains them on its first read (written back); PUT keeps the ID of every name it keeps; new `scrivi_rename_pen_name` keeps the ID and
  moves the default with it (`scrivi_c_api.cpp`, the pen-name section; `scrivi.h`).
- **T-0766 the World and the kind** — `ObjectKind::edition` in `kAllStorableKinds`, world-scoped, and a new
  `objectKindIsBibliographyOnly()` (`ObjectTypes.hpp`); `scrivi_list_object_kinds` reports `bibliographyOnly`. The object endpoints
  refuse the kind (create, save, delete, promote to or from — `ObjectStore.cpp` `checkKindWritable`); an ordinary world's skeleton
  leaves out its directory (`WorldStore.cpp`); `createWorld` with no project writes no binding (Q1).
- **T-0768 Tell, list, get** — `scrivi_bibliography_tell` / `_list_editions` / `_get_edition` (`scrivi_c_api.cpp`, the EP-063 section).
  The World is found or made at `<appSupportRoot>/Bibliography.inkwynworld`; the edition folder is written whole under `.tell-<id>`,
  renamed into `editions/<id>/`, then the object `editions/<id>.json` written; any failure removes what landed; the World's index gets
  the entry.
- **T-0769 bindings** — `ScriviEngine.renamePenName`, `bibliographyTell`, `bibliographyListEditions`, `bibliographyGetEdition`;
  `PenNames.entries` (read-only; PUT sends names); `AppEnvironment.savePenNames` re-reads the menu so it holds the IDs; `ObjectKindInfo.bibliographyOnly`; the
  visionOS stubs; `RelationTypeForm` leaves bibliography-only kinds out.

**Where the build differs from the rulings — ✅ accepted (user, 2026-12-03: *"Accept them"*):**
1. **Q3's paths:** a world keeps its kinds at its root, not under `objects/`, so the object is `editions/<id>.json` and the folder
   `editions/<id>/` beside it (the index scan reads `.json` files only).
2. **Q4's schema name:** `scrivi.object.edition.v1`, not `scrivi.edition.v1` — the generic object reader checks
   `scrivi.object.<kind>.v1`, and H1 needs the World's object views to read editions. The edition's own fields sit beside the generic
   ones. Q4's `literary:{}` is left out until S3 fills it.
3. **Q7:** the Tell waits for the queued writes, then reads through the summary and the Markdown export, each under the project's
   lock — two locked reads, not one (a `shortcut:` comment marks it).
4. **Existing tests changed to the new rule:** `WorldTests.cpp` (a new world has a directory for every world-scoped kind EXCEPT a
   bibliography-only one) and `AssetCApiTests.cpp` (a bibliography-only kind is refused with or without a world).

## Progress log

- **2026-12-02** — planned (user, 2026-12-02: *"As recommended, plan S1"*). Q1–Q8 to rule.
- **2026-12-02** — ✅ Q1–Q8 ruled as recommended (user, 2026-12-02: *"As recommended"*). Ready to activate.
- **2026-12-02** — 🟡 activated (user, 2026-12-02: *"Implement SP-260"*); T-0767 first.
- **2026-12-03** — built: T-0767, T-0766, T-0768, T-0769 → 🟠. ctest **946/946** on `scrivi-vm` (scratch copy); the Mac interop suite **406/406**. No surface to live-pass in S1 (the Hall is S2); ⏳ CI on push.
- **2026-12-03** — ✅ the four departures from Q3, Q4, Q7 and the existing tests accepted (user, 2026-12-03: *"Accept them"*).
- **2026-12-03** — CI green on `e905d4d` (the macOS sanitizer job not given a runner by GitHub, rerun, passed). ✅ **Closed** (user, 2026-12-03: *"When the CI is green, mark the Tasks as verified and the Sprint as closed."*).

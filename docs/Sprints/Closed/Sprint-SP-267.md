---
sprint: SP-267
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-05
---

# SP-267 — `[Cross]` [EP-064] S1: the Arcade World, collected works, Add a Work…, Collections — the core

**Status:** ✅ **CLOSED** 2026-12-06 (user, 2026-12-06: *"Verify and close"*) — T-0797–T-0800 ✅ Verified, T-0783 with T-0798; ctest 974/974 (10 `[arcade]` cases), Mac interop 431/431 (4 `ArcadeInteropTests`), iOS 41/41; the four deviations accepted (user, 2026-12-06: *"Accept all four"*); ⚠️ Linux not built and CI not checked, nothing committed at the close; no UI yet (S2). Was 🟡 **ACTIVE** 2026-12-05 (user, 2026-12-05: *"Implement SP-267"*). Planned 2026-12-05 (user, 2026-12-05: *"As recommended, plan S1"*); ✅ Q1–Q11 ruled as recommended (user, 2026-12-05: *"As recommended"*).
**Epic:** [EP-064] → [`../Epics/Epic-EP-064.md`](../../Epics/Closed/Epic-EP-064.md) — S1 of eight (Epic Q1). It is the core side of **A1, A2
and A4** and feeds A15. There is no Arcade surface yet (S2): this Sprint ends in endpoints, their tests, and the Swift bindings
with interop tests.
**Carries:** [T-0797] the Arcade World, its kinds and their History · [T-0798] Add a Work…: originals, metadata, covers ·
[T-0799] Collections: ops, inverses, History · [T-0800] the `ScriviEngine` bindings, the PDF reading on Apple, interop tests.
**Rulings it builds on:** the Stage 0 inventory I-Q1–I-Q5, I-Q7, I-Q8
([`../Scrivi_Arcade_Integration_Inventory_v0_1.md`](../../Scrivi_Arcade_Integration_Inventory_v0_1.md)); Epic Q1. It absorbs
[T-0783] (I-Q3).
**Size:** L. All core, plus the bindings and one PDF helper on Apple; no UI.

## What reading the code found (2026-12-05, `main` at `292d850`)

1. **The Bibliography World is the pattern, ready to copy.** `bibliographyWorld()` finds or creates
   `<appSupportRoot>/Bibliography.inkwynworld` under a mutex (`scrivi_c_api.cpp:4041`). Its endpoints take `appSupportRoot`, not a
   project (SP-260 Q1).
2. **Home is one bool, and it already leaks on Linux.** `objectKindIsBibliographyOnly()` (`ObjectTypes.hpp:197`) keeps
   `edition` out of:
   - ordinary worlds' skeletons (`WorldStore.cpp:122`);
   - the generic object writes (`ObjectStore.cpp:55`);
   - the Mac's relation-type kinds (`RelationTypeForm.swift:77`).

   ⚠️ **Linux reads only `isWorldScoped`** (`platforms/linux/src/ObjectKindScope.cpp:49`). So since SP-260 its Scene Inspector
   makes an "Editions" card (`SceneInspector.cpp:412`), and its relation types offer `edition` (`RelationTypes.cpp:82`). Three
   Arcade-only kinds would make three more such leaks, and a second bool would have to be added to every filter again.
3. **World objects have no History.** The artwork's History is its own file (`artwork/history.json`), and relationships use an
   append log (`RelationshipStore.hpp:14`, the EP-019 pattern). Nothing records a world object's past values, yet the spec asks
   for metadata History and Collection History (H03, H05).
4. **The admit is most of Add a Work….** `scrivi_bibliography_admit` (`scrivi_c_api.cpp:4695`; contract `scrivi.h:826`):
   - copies the original unaltered (a `.scriv` folder whole);
   - reads Markdown, text, .docx and Scrivener through the import into a scratch project to make `text.md`;
   - keeps PDF and EPUB unread;
   - previews before writing, and catches an original already admitted by its SHA-256.

   It writes an `edition` into the Bibliography World. The Arcade needs the same steps writing a `collected` into its own World.
5. **The core can read EPUB and .docx metadata.** miniz (zip) and pugixml (`ManuscriptScrivener.cpp:10`) are already linked.
   An EPUB's OPF holds Dublin Core metadata and names its cover image. EPUB 3 marks it `properties="cover-image"`; EPUB 2 uses
   `<meta name="cover">`. A .docx keeps `docProps/core.xml`. **Nothing reads either today**, which is [T-0783]'s gap.
6. **PDF has no reader in the core**, and adding one would be a dependency (I-Q3). PDFKit is linked on Apple
   (`ManuscriptPDF.swift`).
7. **A generated cover needs no image.** `scrivi_artwork_generate(seed)` returns the same strokes on every platform (`scrivi.h:886`);
   the Keep draws them. A collected work without a cover can store only its seed.
8. **The Hall's ops are the model for Collections.** In `scrivi_hall_apply`, each op returns its inverse, `batch` is all or nothing,
   and a refused op writes nothing (`scrivi.h:863`). But `hall.json` is presentation; Collections are World objects with History
   (I-Q4, I-Q5).

## Questions — ✅ Q1–Q11 as recommended (user, 2026-12-05: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Kinds and their home** (finding 2). | A derived **`home`**: `objectKindHome()` returns `any`, `bibliography` or `arcade`, an explicit enumeration as the scope switch is. `scrivi_list_object_kinds` reports `home` beside `bibliographyOnly`, which is kept (R1). `objectKindIsBibliographyOnly` becomes `home == bibliography`. Skeletons and generic writes refuse any kind whose home is not `any`. **Every app filter reads `home == "any"`**: the Mac's `RelationTypeForm`, and Linux's Scene Inspector cards and relation types, which **fixes the Linux `edition` leak** (finding 2). |
| **Q2** | **The kinds' names and storage.** | `collected`, `collection`, `mark` (subdirs `collected`, `collections`, `marks`). `objects/<subdir>/<id>.json` holds the fields. A collected work's files go in `collected/<id>/`: `original.<ext>` (a folder for `.scriv`), `text.md` when readable, and `cover.<ext>` when it has an image. `mark` is defined now and gains endpoints in S6. |
| **Q3** | **History** (finding 3). | One append-only log per object, `history/<objectID>.jsonl` in the Arcade World (the relationships' pattern). Each line is `{at, op, changes:{field:{before, after}}}`, written in the same step as the object. `scrivi_arcade_history(id)` returns it oldest first. There is no restore endpoint: restoring a past value is an ordinary edit, which S2's surface offers. |
| **Q4** | **The endpoints** (finding 1). | `scrivi_arcade_*`, each taking `appSupportRoot` and finding or creating `<appSupportRoot>/Arcade.inkwynworld` under its own mutex: `admit`, `list`, `get`, `update` (metadata), `set_cover`, `remove`, `restore`, `collections`, `collection_apply`, `history`. Additive (R1). |
| **Q5** | **A collected work's fields.** | `collectedID`; `title`; `subtitle?`; `contributors:[{name, role: author \| editor \| translator \| illustrator \| other}]`; `publisher?`; `published?` (free text, since dates come partial); `editionStatement?`; `identifiers:[{scheme: isbn \| doi \| uri \| other, value}]`; `language?`; `subjects:[…]`; `sourceURL?`; `acquiredAt?`; `notes?`; `addedAt`; `format`; `bytes`; `wordCount?` (readable only); `protected`; `cover:{kind: image \| generated, path? \| seed?, width?, height?}`; `source:{admittedFrom, originalSHA256, report?}`. **An unknown field is absent, never guessed** (H05). |
| **Q6** | **Metadata extraction** (finding 5). | The core reads the EPUB OPF's `dc:title`, `dc:creator` / `dc:contributor` (with their roles), `dc:publisher`, `dc:date`, `dc:identifier` (ISBN recognised), `dc:language` and `dc:subject`. From a .docx it reads `core.xml`'s title, creator, subject and keywords. **PDF metadata comes from the platform** in the admit's options, `{pdf:{title?, author?, subject?, keywords?, pages, encrypted}}` (finding 6). Markdown and text give the file's name as the title, as the Hall's admit does. |
| **Q7** | **Covers** (findings 5–7). | The EPUB's own cover (EPUB 3 `cover-image`, else EPUB 2 `<meta name="cover">`), copied as `cover.<ext>` with its pixel size. A PDF's first page, rendered by the platform and passed as `{coverPath}`. Otherwise `{kind: generated, seed: collectedID}`. `set_cover` overrides with an image or `generated`, and writes History. Proportions are kept: no cropping. |
| **Q8** | **Protected files** (C-03). | Admitted and kept, flagged `protected: true`, never refused at the admit. The Reader refuses to open them (S5) and export never includes them (S4). An EPUB counts as protected when `META-INF/rights.xml` exists or `encryption.xml` encrypts anything beyond fonts (font obfuscation is not DRM). A PDF counts as protected when the platform reports it encrypted. |
| **Q9** | **Removing a collected work.** | `remove` takes it out of the Arcade and every Collection in one step, with History. Its files move to `removed/<id>/` in the World, and the op returns its inverse; `restore` puts everything back, memberships included. Nothing empties `removed/` in this Epic. |
| **Q10** | **Collection ops** (finding 8). | `collection_apply(op)` returns the result plus `inverse`. The ops: `create {name, description?, members?}`, `rename`, `describe`, `add {collection, work, index?}`, `removeMember {collection, work}`, `reorder {collection, work, index}`, `move {from, to, work, index?}` (both memberships in one write), `copy {to, work, index?}`, `delete {collection}` (members untouched), `restore {state}`, and `batch`. Each writes the Collection's History, and a refused op writes nothing. Ownership is `createdBy` (the identity in use). |
| **Q11** | **[T-0783]'s Hall half, and Linux.** | **Yes to both:** the Hall's admit uses the same EPUB cover extraction for the edition's artwork, which closes T-0783 in this Sprint. Linux gains the endpoints for free, but its `ScriviBridge` bindings wait for the Linux Arcade (R4). Its two kind filters are fixed here (Q1). |

## Acceptance criteria

- **AC1** — The Arcade World is created on first use in the app-support folder, separate from the Bibliography World. It is a valid
  `.inkwynworld`, found again on the next call, with no project involved (I-Q1; Q4).
- **AC2** — `collected`, `collection` and `mark` are storable, world-scoped, Arcade-home kinds, with every list derived. Ordinary worlds
  and the Bibliography World neither make their directories nor accept them through the generic endpoints. `scrivi_list_object_kinds`
  reports `home`. The Mac's and Linux's kind lists show neither `edition` nor the Arcade's kinds (Q1, Q2; the standing rule).
- **AC3** — Add a Work…:
  - each format's original is kept byte-identical;
  - the readable formats get their text;
  - EPUB and .docx metadata are read from fixtures, and PDF metadata from the platform's options;
  - nothing absent is invented;
  - protected EPUBs and PDFs are flagged;
  - a file already collected is previewed as such and written only when forced (Q5, Q6, Q8).
- **AC4** — Covers: EPUB 2 and EPUB 3 fixtures give their own covers at their own sizes; a PDF takes the platform's first page; others
  are generated from their seed; an override writes History. A Hall-admitted EPUB shows its own cover ([T-0783]; Q7, Q11).
- **AC5** — Editing metadata writes History and leaves unknown fields absent; `history` returns every change, oldest first (Q3).
- **AC6** — Collections: every op returns an inverse that restores exactly; `move` changes both Collections in one write; a refused op
  or batch writes nothing; History records each op. Removing a work and restoring it puts back its files and every membership (Q9, Q10).
- **AC7** — `ScriviEngine` binds every new endpoint, and an Apple helper reads a PDF's metadata and first page for the admit. Interop
  tests cover the admit, metadata, covers, Collections and History. Core tests cover every endpoint. ctest, the Mac interop suite and
  CI are green.

## Build order

1. [T-0797] the World on first use, `home` and the three kinds, the History log, the Mac and Linux filters.
2. [T-0798] Add a Work…: the admit into the Arcade, metadata extraction, protected detection, covers (with the Hall's EPUB cover),
   `update`, `set_cover`, `remove` and `restore`.
3. [T-0799] Collections: the ops, their inverses, their History.
4. [T-0800] the Swift bindings, the PDFKit helper, interop tests.

## Progress

- 2026-12-05 — Planned (user, 2026-12-05: *"As recommended, plan S1"*): EP-064's Q1–Q5 ruled as recommended, and the Epic activated.
  IDs from `next-id.py`: SP-267, T-0797–T-0800.
- 2026-12-05 — ✅ Q1–Q11 ruled as recommended (user, 2026-12-05: *"As recommended"*).
- 2026-12-05 — 🟡 Activated (user, 2026-12-05: *"Implement SP-267"*); T-0797–T-0800 → `Task-active.md`.
- 2026-12-05 — 🟠 **Built; T-0797–T-0800 Implemented - Not Verified.** ctest **974/974** (10 new `[arcade]` cases: EPUB 2 and 3, .docx,
  PDF options, protected and font-obfuscated EPUBs, duplicates, metadata and cover History, every Collection op's inverse, remove
  and restore, the Hall's EPUB cover). Mac interop **431/431** (4 new `ArcadeInteropTests`, including a real PDF read by
  `ArcadePDF` and a locked one). iOS **41/41**. ⚠️ Not run: Linux (CI or `scrivi-vm`); the visionOS build fails on its own in
  files this Sprint does not touch (`ManuscriptUITextView`, `ManuscriptStructure`, `KeepView`).
  ✅ **Deviations — all four accepted (user, 2026-12-06: *"Accept all four"*):**
  - **Q7, the seed:** a generated cover's seed is a random value (K24 forbids an object ID), not `collectedID`.
  - **Q2, storage:** the kinds are at `<World>/<subdir>/`, as the Bibliography's editions are, not `objects/<subdir>/`.
  - **Q7, overrides:** an overriding image is kept as `cover-<suffix>.<ext>`, and the cover it replaces stays, so History's `before` still names a file.
  - **T-0800, PDF:** read with Core Graphics (`CGPDFDocument`), not PDFKit — the same on every Apple platform, with no AppKit/UIKit split.
  - **Shortcut:** a Hall edition with a JPEG cover exports its ePub without the cover (the exporter declares `cover.png`).
- 2026-12-06 — ✅ **Closed** (user, 2026-12-06: *"Verify and close"*): T-0797–T-0800 and T-0783 ✅ Verified and archived. ⚠️ Linux not built, CI not checked.

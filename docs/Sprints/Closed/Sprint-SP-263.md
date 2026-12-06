---
sprint: SP-263
epic: EP-063
status: Closed
platform: Cross
created: 2026-12-03
---

# SP-263 — `[Cross]` [EP-063] S3b: Add a Completed Work…, Make a Working Copy, Export Work… and Export Bibliography…

**Status:** ✅ **CLOSED** 2026-12-04 (user, 2026-12-04: *"Verify and close SP-263"*) — T-0780, T-0781, T-0782 and I-0393 ✅ Verified; the live pass complete on Mac, iPad and iPhone (steps 1–16, with 13b and 16b added for I-0393, found at step 13); core 949 test cases, the Mac interop suite 417/417, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close). Was 🟡 **ACTIVE** 2026-12-03 (user, 2026-12-03: *"Implement SP-263"*); planned 2026-12-03 (user, 2026-12-03: *"Plan S3b"*). The shape is already ruled — [SP-262]'s Q10–Q13 (user,
2026-12-03: *"As recommended"*); Q1–Q9 below settle what those rulings left open — ✅ ruled as recommended (user, 2026-12-03: *"As recommended"*). 
**Epic:** [EP-063] → [`../Epics/Closed/Epic-EP-063.md`](../../Epics/Closed/Epic-EP-063.md) — S3b of S3 (Epic Q1, split by [SP-262] Q1): **H8** and
the rest of **H9**. Feeds H14.
**Carries:** [T-0780] Add a Completed Work… — the core · [T-0781] Add a Completed Work… and Make a Working Copy — the Hall ·
[T-0782] Export Work… and Export Bibliography…. Found in its live pass: [I-0393] (an ePub without the cover art).
**Rulings it builds on:** [SP-262] **Q10** (`scrivi_bibliography_admit`: the original kept, readable formats read through the
import into a temporary project whose Markdown export is `text.md`; PDF and EPUB kept, not read; `workID` `admission_…`; `source:
{admittedFrom, format, report?}`; no fidelity claimed), **Q11** (a working copy through the import with `newProject`, admitted to
the Keep; `works.json` `{workID → projectID}` links it; Return to Production… resolves through it; a later Tell of that project
joins the work; offered at admission and from the cover), **Q12** (`scrivi_bibliography_export_edition`: every existing exporter,
through a temporary project made from the frozen `text.md`; an admitted PDF / EPUB exports a copy of its original), **Q13**
(`scrivi_bibliography_export`: a pen name's bibliography as Markdown, through the same exporters). I-Q6; Revision 0.4 R1 (ADDITIVE
`scrivi_*` only), R3; Design Architecture §4.2.
**Size:** L — three new core endpoints, `works.json`, a binding change, an admission sheet, the exports' menus. One Sprint: the three
Tasks share the temporary-project path (finding 3) and are tested together.

## What reading the code found (2026-12-03, `main` + SP-262, uncommitted)

1. **The import makes a project only where it is told** — `scrivi_import_manuscript(source, {newProject:{projectRootPath,
   appSupportRoot, identityID, personaID, displayName}})` (`scrivi.h:130`), refused `"exists"`. Its title comes from the title
   page or the file name; a byline is consumed and reported (`byline`). The admitted edition's title, subtitle and authors must
   therefore be SET on the temporary project before its Markdown export, so `text.md`'s title page says what the edition says.
2. **The import refuses past 64 MB** ("tooLarge") and refuses a `.doc` ("legacyDoc"). PDF and EPUB are not read at all, and
   nothing bounds a kept original's size.
3. **Both new export endpoints and the admission need the same thing: a temporary project from Markdown, in the core** — admission
   (file → project → Markdown), Export Work… (`text.md` → project → any format), Export Bibliography… (generated Markdown → project
   → any format). One internal helper, with the project removed after, in every outcome.
4. **The PDF is made by the app, not the core** — `exportManuscript` asks the core for the HTML print page and `ManuscriptPDF`
   lays it out in WebKit (`ProjectArchiveFlow.swift:226`). Export Work… ▸ PDF… and Export Bibliography… ▸ PDF… follow the same
   path; the core returns the print page.
5. **The Swift `Edition.Source` requires `projectID`** (`ScriviEngine.swift:2731`). An admitted edition has no project: the binding
   must make `projectID` optional and add `admittedFrom`, `format`, `report` — and every caller of `source.projectID`
   (`HallModel.canReturn`, `HallActions.returnToProduction`, Edition History…'s "its project") must go through the work's link.
6. **Edition numbering and "unchanged" are per `workID`** (T-0776, T-0777). A Tell that joins an admitted work through
   `works.json` numbers on from it — and if the working copy's text is still the admitted text, that Tell is "unchanged" and
   makes no edition. That is the rule working, not a defect (live pass step to confirm).
7. **Admitting the same file twice makes two works** — every admission is a new `workID`, so T-0777's duplicate check (which
   compares within a work) never sees them.
8. **The admission's notes already have words** — `tellNotes` (`ProjectArchiveFlow.swift:555`) turns the import's `report`
   into sentences; Literary Information… (SP-262 Q8) needs the same sentences for an admitted work.
9. **The Hall's destination menu and the Ground's context menu share one list** (`DestinationShell.menuItems`), so a command
   added there is in both.

## Questions — ✅ Q1–Q9 as recommended (user, 2026-12-03: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Where Add a Completed Work… is offered.** | The Hall's destination menu (and so the Ground's context menu, finding 9), below Tell a Story…. Not the Keep's Add a Work ▸ — that admits a working project; this admits a finished one. |
| **Q2** | **The admission sheet.** | Choose the file first (Markdown, text, .docx, a Scrivener `.scriv` or its zip, PDF, EPUB). Then a sheet, filled from a read-only import where the file can be read: Title, Subtitle, Authors (the default pen name; add or remove names — a new name joins the pen-name menu, as a Tell's does, I-0392), Form, and **Make a working copy** (off; absent for PDF and EPUB). Admit or Cancel. Afterwards, quietly, the import's notes (the same sentences as Import ▸ Manuscript…), and no navigation — as a Tell. |
| **Q3** | **The form and word count of an admitted work.** | Words: the read text's count; for PDF and EPUB "Not counted". Form: chosen on the sheet, first guessed from the count with the Keep's thresholds (under 17,500 a short story, under 50,000 a novella, else a novel; PDF / EPUB: novel); recorded as `literary {form, bar}` with the form's default bar. |
| **Q4** | **Reading an admitted PDF or EPUB.** | The Mac: the system opens a copy of the original (Preview, Books). iPad and iPhone: Quick Look for a PDF; an EPUB through the share sheet (Open in Books) — Quick Look does not read EPUB. The original in the World is never handed out, only a copy. |
| **Q5** | **The same file admitted twice** (finding 7). | The core compares the original's bytes with every admitted original and returns `{alreadyAdmitted: editionID}` without writing; the sheet says "“X” is already in the Hall" and offers Admit Again or Cancel (`force: true`). |
| **Q6** | **The largest original kept.** | What the import reads, it bounds (64 MB). A PDF or EPUB: up to **512 MB**, else refused "tooLarge" with nothing written. |
| **Q7** | **Make a Working Copy.** | Offered for a readable admitted work with no working project on this device: at admission and from the cover's menu. Where it goes is chosen as Import ▸ Manuscript… chooses (the Mac's save panel; iPad and iPhone's folder picker); it is made from the **original** with the import's `newProject`, admitted to the Keep, and linked in `works.json`. After that the cover offers Return to Production… instead. |
| **Q8** | **Export Work….** | On a cover's menu (and so the destination menu for the chosen cover): **Export Work ▸** Markdown…, HTML…, Word Document…, ePub…, PDF… — File ▸ Export ▸ Manuscript's items and order — written from the edition's frozen text in its recorded typography and byline. An admitted work adds **The Original…** (its file as admitted); an admitted PDF or EPUB has only The Original…. |
| **Q9** | **Export Bibliography… — its shape.** | In the Hall's destination menu: **Export Bibliography ▸** for the shown pen name, or All Pen Names, then the same five formats. A title page ("Bibliography", the pen name); a chapter per work, **oldest first** (by its first edition): title, subtitle, form, words, the coauthors, then each edition — "2nd Edition — told 3 December 2026". All Pen Names: the title page names none, and each pen name heads its part as a chapter title over its works. Withdrawn editions ([EP-065]) will be left out; none exist yet. |

## Acceptance criteria

- **AC1** — `scrivi_bibliography_admit`: the original copied unaltered (a `.scriv` folder whole) into the edition folder; a readable
  file's `text.md` is the Markdown export of a temporary project with the given title, subtitle and authors, which is removed in
  every outcome; PDF and EPUB kept, not read; `workID` `admission_…`; `source {admittedFrom, format, report?}`; `literary`;
  "tooLarge", "legacyDoc", "notText" refused with nothing written; the same original twice → `alreadyAdmitted` unless forced
  (T-0780; Q3, Q5, Q6).
- **AC2** — `works.json` links a work to a working project; a Tell of that project joins the work (numbered on, "unchanged" when the
  text is the same); Return to Production… resolves through it; listing editions carries each work's project when linked (T-0780;
  SP-262 Q11).
- **AC3** — Add a Completed Work… from the Hall's menus: the file, the sheet, the notes; the cover appears in each credited pen name's
  tab; Read this Work reads a readable admission in the paginated reader and opens a PDF / EPUB as Q4 says; Make a Working Copy at
  admission or later, then Return to Production… (T-0781; Q1–Q4, Q7).
- **AC4** — Literary Information… for an admitted work: the original's file name and format, "Not counted" where so, and its notes
  (T-0781; SP-262 Q8).
- **AC5** — `scrivi_bibliography_export_edition` and Export Work ▸: every format from the frozen text in the recorded typography and
  byline, the PDF through `ManuscriptPDF`; The Original… copies the file (T-0782; Q8).
- **AC6** — `scrivi_bibliography_export` and Export Bibliography ▸: the shown pen name or all, oldest work first, every format (T-0782;
  Q9).
- **AC7** — VoiceOver names the sheet's fields and the new commands; nothing new needs a gesture. Core tests for every new endpoint
  and refusal; interop tests for the binding (an admitted edition decodes; `source.projectID` absent), the notes' sentences and the
  bibliography's order; the Mac suite passes; live passes on the Mac, iPad and iPhone; CI green (H14).

## Build order

1. [T-0780] the core's temporary-project helper (finding 3), then `scrivi_bibliography_admit` and `works.json` with the Tell's join,
   then their tests; the binding (`Edition.Source`, finding 5).
2. [T-0781] the admission sheet, the notes shared with the import (finding 8), reading a PDF / EPUB, Make a Working Copy, Return to
   Production… through the link, Literary Information…'s additions.
3. [T-0782] `scrivi_bibliography_export_edition` and `scrivi_bibliography_export`, their tests, then Export Work ▸ and Export
   Bibliography ▸.
4. Live passes: Mac, iPad, iPhone.

## Built (2026-12-03)

- **[T-0780]** `scrivi_bibliography_admit`, `scrivi_bibliography_make_working_copy`, `works.json` and the Tell's join; the scratch
  project every new endpoint goes through (finding 3). The binding: `Edition.Source.projectID` optional; `admittedFrom`, `format`,
  `report`, `originalPath`, `workProjectID` (finding 5).
- **[T-0781]** Add a Completed Work… (Hall menus) → the file → `AdmitSheet`; the notes in Import ▸ Manuscript…'s words
  (`ImportNotes`, shared — finding 8); a PDF / EPUB read through a copy in the system's viewer; Make a Working Copy… at admission
  and on a cover; Return to Production… through `workProjectID`; Literary Information… and Edition History… for an admitted work.
- **[T-0782]** `scrivi_bibliography_export_edition`, `scrivi_bibliography_export`; File ▸ Export ▸ Manuscript's writing factored out
  (`exportDocument` / `exportFile`) and used by Export Work ▸ and Export Bibliography ▸.
- Core 949 test cases pass; the Mac interop suite 417/417 (new: `admitCompletedWork`, `workingCopyAndExports`); iOS 41/41.
  ⚠️ A side effect of the factoring: File ▸ Export ▸ Manuscript ▸ Markdown… / HTML… now write through the staging folder too, and
  the progress reads "Exporting…" — step 16 checks it. ⏳ CI.
- **[I-0393]** (2026-12-04, live pass step 13): an ePub now carries the work's artwork as its cover — Export Work ▸ ePub… and File ▸
  Export ▸ Manuscript ▸ ePub… alike. Steps 13b and 16b.

## Live pass (Mac, iPad, iPhone)

| # | Step | Expected |
|---|---|---|
| 1 | Hall ▸ destination menu (and a right-click / long press on the empty Ground). | **Add a Completed Work…** below Tell a Story…; **Export Bibliography ▸** below it. |
| 2 | Add a Completed Work… ▸ choose a Markdown or Word file. | The sheet: its title (from the file), subtitle, your default pen name as author, a form guessed from its words, the word count, *Make a working copy* (off). |
| 3 | Add a second author, remove it, add it again; change the form; Admit. | "“X” is in the Hall." (with the notes, if its reading kept anything only as text). A cover appears in each credited pen name's tab; a new name gets a tab. No navigation. |
| 4 | Add the **same** file again. | "“X” is already in the Hall."; the button reads **Admit Again**; Cancel writes nothing, Admit Again makes a second cover. |
| 5 | Add a **Scrivener** project (.scriv, or its zip). | Admitted; its notes (left-out research, labels…) shown. |
| 6 | Double-click / tap the admitted cover (step 3). | The paginated reader with its text. |
| 7 | Add a **PDF**, then an **EPUB**. | The sheet says "Not counted" and has no working-copy toggle. Reading them: Mac — Preview / Books opens a copy; iPad / iPhone — Quick Look for the PDF, the share sheet for the EPUB. |
| 8 | Right-click / long press the step-3 cover. | **Make a Working Copy…** (no Return to Production…). |
| 9 | Make a Working Copy…, choose where. | A new project opens with the text, title, subtitle and authors; it is in the Keep. Back in the Hall the cover now offers **Return to Production…**, which opens it. |
| 10 | Admit a readable file with *Make a working copy* on. | After the notes (or at once), the location is asked; then as step 9. |
| 11 | Tell the working copy (step 9) without changing it, then change a word and Tell it again. | First: "Nothing … has changed" (finding 6). Then a **2nd Edition** of the admitted work (Edition History… shows both). |
| 12 | Literary Information… on an admitted cover; on the PDF. | "Admitted" date, *Admitted from* (the file name), *Format*, the notes; the PDF's words "Not counted". No "Project at the Tell". |
| 13 | A cover ▸ **Export Work ▸** each of Markdown…, HTML…, Word Document…, ePub…, PDF…; then **The Original…** on an admitted cover. | Each file in the edition's typography with its title page and byline; the original byte for byte (a .scriv whole). The PDF / EPUB cover offers only The Original…. |
| 14 | Destination menu ▸ **Export Bibliography ▸** *(shown pen name)* ▸ PDF…, and ▸ All Pen Names ▸ Markdown…. | A title page "Bibliography" with the pen name; a chapter per work, oldest first: subtitle, form and words, the coauthors, each edition "1st Edition — told …". All Pen Names: a part per pen name. |
| 15 | VoiceOver: the sheet's fields, the new menu items, a cover's actions. | Each named; *Make a Working Copy* is among the cover's actions. |
| 16 | File ▸ Export ▸ Manuscript ▸ Markdown… and PDF… from a project (the factored path). | As before SP-263. |
| 13b | [I-0393] A cover with artwork ▸ Export Work ▸ ePub…; open it in Books. | The cover art is the book's cover in the library, and the first page. A work without artwork: no cover page, as before. |
| 16b | [I-0393] File ▸ Export ▸ Manuscript ▸ ePub… from a project with artwork. | The same cover. |

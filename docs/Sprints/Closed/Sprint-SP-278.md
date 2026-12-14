---
sprint: SP-278
epic: EP-068
status: Closed
platform: Linux
created: 2026-12-11
---

# SP-278 — `[Linux]` [EP-068] S2: Add a Completed Work…, Edition History…, Literary Information…, the exports

**Status:** ✅ **CLOSED** 2026-12-11 (user, 2026-12-11: *"Close and plan"*). Was 🟡 **ACTIVE** 2026-12-11 (user, 2026-12-11: *"activate and implement SP-278"*). Planned 2026-12-11 (user, 2026-12-11: *"Plan S2"*). ✅ **Q1–Q5 ruled 2026-12-11, every one as recommended** (user, 2026-12-11: *"As recommended"*).
**Epic:** [EP-068] → [`../Epics/Epic-EP-068.md`](../../Epics/Closed/Epic-EP-068.md) — S2 of five (Epic Q8). Closes **LH8, LH9**; LH14 for both.
**Carries:** [T-0844] Add a Completed Work… and the originals · [T-0845] Edition History… and Literary Information… ·
[T-0846] Export Work ▸ and Export Bibliography ▸ · [T-0847] the Hall's commands in its menu, the smoke, CI.
**Reference:** the Mac's Hall as [SP-262] (Q8, Q9) and [SP-263] (Q1–Q9) left it — `Inkwyn/Views/HallView.swift` (`HallActions`,
`AdmitSheet`, `EditionHistorySheet`, `LiteraryInformationSheet`), `Inkwyn/App/ProjectArchiveFlow.swift` (`presentAddCompletedWork`,
`makeWorkingCopy`, `readOriginal`, `exportWork`, `exportOriginal`, `exportBibliography`).
**Size:** M — no core change and no new binding; four dialogs and two submenus on Linux, and one export path shared.

---

## What reading the code found (2026-12-11, `main` at `94fe92b`)

1. **Every call S2 needs is already bound.** S1 bound all 14 Hall and Bibliography endpoints
   (`platforms/linux/src/ScriviBridge.hpp:663–671`): `bibliographyAdmit` (with `preview`), `bibliographyMakeWorkingCopy`,
   `bibliographyExportEdition` (with `original`), `bibliographyExport`. **Nothing in the core changes.**
2. **Linux already exports a manuscript in all five formats** — `EditorShell::exportManuscript` (`EditorShell.cpp:4988`): the save
   dialog, the core's Markdown/HTML text written to the chosen file, `.docx`/`.epub` written by the core to `destPath`, and a PDF
   paginated from the core's print page by `writeManuscriptPdf` (`ManuscriptPdf.hpp`). The Mac's `exportDocument` does the same for
   the manuscript, Export Work and Export Bibliography alike, with only the core call differing → Q2.
3. **The Hall's cover menu on Linux** (`HallSurface.cpp:299–308`) offers Read this Work (Markdown only), Return to Production… and
   Remove Duplicate Editions…. A PDF or ePub admitted work cannot be opened at all yet; the Mac opens a copy in the system's viewer
   (`readOriginal`), as Epic Q4 rules for Linux (`QDesktopServices`).
4. **The Hall's destination menu on Linux** (`LandingWindow.cpp:286`) has only Tell a Story…. The Mac's also has Add a Completed
   Work…, Export Bibliography ▸ and the chosen cover's own commands (SP-262 Q10) → Q4.
5. **A Scrivener project is a folder on Linux**, and Qt's dialogs pick a folder or a file, never both. Import ▸ Scrivener Project…
   already solves this by asking first — *Project Folder…* or *Zipped Backup…* (`ScriviWindow.cpp:197`, [SP-220] Q6) → Q1.
6. **Progress.** The editor shows export progress in its own bar; the Landing window has none. A Tell is quiet and quick; an export
   of a long work to PDF or ePub is not → Q3.
7. **Edition History… and Literary Information… are read-only views of data Linux already holds** (`HallSurface::editions_`): the
   editions of one work oldest first (`HallModel.history`), and one edition's record. Linux has `titleOf`, `toldDate`, `authorNames`
   and `spokenLabel` (`HallSurface.hpp`); the ordinal, "told/admitted", the word count and the format name are small additions.

## Questions — ✅ ruled 2026-12-11, every one as recommended (user, 2026-12-11: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Choosing what to admit** (finding 5): the Mac admits a Markdown, text or Word file, a Scrivener project, a PDF or an ePub from one picker. | **One command, *Add a Completed Work…*, opening a file dialog** for Markdown, text, Word, PDF, ePub and a zipped Scrivener backup — **with a *Scrivener Project Folder…* button in a first question**, exactly as Import ▸ Scrivener Project… asks (SP-220 Q6): *A File…* / *A Scrivener Project Folder…* / Cancel. The alternative is a submenu (*Add a Completed Work ▸ File… / Scrivener Project…*), which differs from the Mac's single item. |
| **Q2** | **The export path** (finding 2): Export Work and Export Bibliography need what the manuscript export already does. | **Move it into one function**, `exportDocument(parent, title, name, format, make)` beside `ManuscriptPdf.hpp`, and have the manuscript export, Export Work and Export Bibliography all call it — as the Mac's `exportDocument` serves all three. The manuscript's own smoke shows it unchanged. The alternative, a second copy for the Hall, leaves two save-dialog-and-PDF paths to drift. |
| **Q3** | **Progress for the Hall's exports and admissions** (finding 6). | **A `QProgressDialog` with no steps**, shown only if the work takes longer than half a second (as the editor's `progressDelay_`), titled *Exporting…* / *Reading the file…*; never blocking the window. |
| **Q4** | **Where the commands live** (finding 4). | **As the Mac**: the cover's context menu gets *Make a Working Copy…* (where Return to Production… is not offered), *Export Work ▸*, *Edition History…*, *Literary Information…*; the Hall's destination menu gets *Add a Completed Work…*, *Export Bibliography ▸* (the shown pen name, and *All Pen Names*), and — after a separator — **the chosen cover's commands**, so every one is reachable without a right-click (LH14). |
| **Q5** | **Reading an admitted PDF or ePub** (finding 3). | **As Epic Q4 and the Mac:** *Read this Work* opens a **copy** in a temporary folder with the desktop's viewer (`QDesktopServices::openUrl`); the World's original is never handed out. If no viewer opens it, say so. |

## Acceptance criteria (as recommended)

- [x] **AC1** — [T-0844] *Add a Completed Work…* (Q1, Q4): the file, then a dialog filled from the core's preview — Title, Subtitle,
      Authors (the default pen name first; add and remove), Form, Words, *Make a working copy* (only for a work that is read); a PDF or
      ePub says it is kept as it is; an already-admitted file says so and offers *Admit Again*. Admitted: the notes, if any; a new
      author's tab appears. Nothing is written on Cancel.
- [x] **AC2** — [T-0844] *Make a Working Copy…* for a readable admitted work with no project here: a new project where the writer
      chooses, opened and admitted to the Keep; the cover then offers Return to Production…. *Read this Work* on a PDF or ePub (Q5).
- [x] **AC3** — [T-0845] *Edition History…*: the work's editions, oldest first, each with its ordinal, told/admitted date, source and
      words; Enter or a double-click reads it; whether its project is on this device. *Literary Information…*: the record, read-only,
      as the Mac's sections (title, edition, date; authors; the work; notes on the admission; typography).
- [x] **AC4** — [T-0846] *Export Work ▸*: Markdown, HTML, Word, ePub, PDF for a read edition, and *The Original…* for an admitted one
      (only that for a PDF or ePub); *Export Bibliography ▸* for the shown pen name or all — through the one shared path (Q2), with Q3's
      progress; the manuscript export unchanged.
- [x] **AC5** — [T-0847] The commands where Q4 puts them; every dialog keyboard-reachable and named to AT-SPI; `hall_smoke` covers
      admit (preview, admit, admit again, cancel), the working copy, both histories, each export format and the original; CI runs it.
- [x] **AC6** — Linux smokes green; CI green; a live pass on `scrivi-vm` beside the Mac: the same file admitted on both reads the same,
      and each export opens.

## Tasks (→ `Task-active.md` at activation)

| Task | Scope |
|---|---|
| [T-0844] | `[Linux]` Add a Completed Work… (the picker, Q1; the admission dialog; the notes), Make a Working Copy…, reading a PDF or ePub original (Q5). |
| [T-0845] | `[Linux]` Edition History… and Literary Information…. |
| [T-0846] | `[Linux]` The shared export path (Q2) and its progress (Q3); Export Work ▸ with The Original…; Export Bibliography ▸. |
| [T-0847] | `[Linux]` The cover's and the destination menu's commands (Q4); AT-SPI names; `hall_smoke`; CI. |

## Live pass (AC6) — `scrivi-vm` (`~/Dev/Scrivi`, built after your push), the Mac beside it

Have ready on `scrivi-vm`: a Markdown or Word file of a finished story, a PDF, and a Scrivener project folder (or its zip).
1. **Linux — the commands.** Show the Hall. The destination menu has *Tell a Story…*, *Add a Completed Work…*, *Export Bibliography ▸*;
   with a cover chosen, that cover's commands follow. Right-click a cover: *Read this Work*, *Return to Production…* (a work the
   Keep knows), *Export Work ▸*, *Edition History…*, *Literary Information…*.
2. **Add a Completed Work… — a file.** It asks *A File…* / *A Scrivener Project Folder…*. Choose **A File…** and the Markdown or
   Word file. The dialog shows its title, your default pen name under Authors, the Form, its word count, and *Make a working copy*.
   Change the title, add a coauthor, **Admit**. Its cover appears; a new author has a tab. If the file had things kept only as text,
   the notes say so.
3. **Admit Again.** Add the same file again: the dialog says it is already in the Hall, and its button reads **Admit Again**. Cancel
   writes nothing.
4. **A PDF.** Add the PDF: no word count, no *Make a working copy*, a line saying it is kept, not read. Admit it. Double-click its
   cover: it opens in the desktop's PDF viewer (a copy — closing it changes nothing in the Hall).
5. **A Scrivener project.** Add it with **A Scrivener Project Folder…**. It is admitted; notes appear if anything was kept as text.
6. **Make a Working Copy….** On the admitted Markdown/Word cover choose *Make a Working Copy…*; name it, pick a folder. It opens as
   a project and is in the Keep; the cover now offers *Return to Production…* instead.
7. **Edition History….** On a story told more than once: its editions, oldest first, *1st Edition* at the top, each with its date,
   source and words, and *Its project is in the Keep.* Enter on a row reads that edition.
8. **Literary Information….** On the PDF: Title, Edition, Admitted; Authors (each *Pen name* or *Not a pen name*); The Work — Form,
   Bar, *Not counted*, Admitted from, Format *PDF*; Typography.
9. **Export Work ▸.** On a told work, export each of Markdown, HTML, Word, ePub, PDF; each opens in its own application. On the PDF,
   *Export Work ▸* has only *The Original…*: it saves the PDF as admitted. A long export shows *Exporting…* after half a second.
10. **Export Bibliography ▸.** With a pen name's tab shown: that pen name's, as PDF; then *All Pen Names*, as Markdown. Each lists
    the right works.
11. **The editor's export, unchanged.** In a project window, File ▸ Export ▸ Manuscript as PDF and as Word: as before.
12. **Beside the Mac.** Admit the same Word file on the Mac: its title, words and form read the same as on Linux.
13. **Orca.** With Orca on, Tab through the admission dialog: every field is spoken by name (Title, Subtitle, Authors, Add an
    author, Form).
14. **I-0410 — which edition.** Change a told project and Tell it again. In the Hall its new cover reads *2nd Edition · <date>*; the
    first still reads only its date. Read this Work on the new one: the window title ends *— 2nd Edition*.

## Progress log

- **2026-12-11** — 🔵 created in Planning (user, 2026-12-11: *"Plan S2"*) from EP-068 Q8's S2 and a read of the Mac's and Linux's
  code at `94fe92b`. Q1–Q5 to rule; T-0844–T-0847 → `Task-backlog.md`.
- **2026-12-11** — Q1–Q5 ruled, every one as recommended (user, 2026-12-11: *"As recommended"*). Still 🔵 Planning — activation waits for your word.
- **2026-12-11** — 🟡 activated (user, 2026-12-11: *"activate and implement SP-278"*); T-0844–T-0847 → `Task-active.md`, 🟡 Active. T-0846 first.
- **2026-12-11** — Implemented; T-0844–T-0847 → 🟠 Implemented - Not Verified. Two new headers, so no CMake target changed:
  `DocumentExport.hpp` (Q2/Q3, the editor's export now through it) and `HallDialogs.hpp`; `ImportNotes.hpp` moved out of
  `ScriviWindow.cpp`. `hall_smoke` §9 covers the commands, admit / admit again / a PDF, the copy read in the viewer, the working copy,
  both records, each export, The Original…, and both bibliographies. On `scrivi-vm`: all 53 Linux smokes pass; ctest #592 and #599
  failed under `-j4` and passed on rerun (core tests, not touched — #599 is new to the flake list). Live pass above is yours.
- **2026-12-11** — Live pass steps 1–13 pass (user, 2026-12-11: *"Live Pass Steps 1-13 pass."*); CI green on `4de86fd`. The user noticed
  later editions are not marked on Linux: **[I-0410]** filed and fixed here (user, 2026-12-11: *"Yes, file it and fix it in SP-278"*) — the caption under a cover and the reader's title now
  say "2nd Edition", as the Mac's have since T-0776. `hall_smoke` passes. Live pass step 14 added for it.
- **2026-12-11** — Live pass step 14 passes (user, 2026-12-11: *"The additions show and are generated in the Hall."*); CI green on
  `fcf106d`. Raised in the pass: after a Tell from the Keep, go to the Hall — **[T-0848]** filed, Q1–Q4 ruled as recommended (user, 2026-12-11: *"As recommended"*),
  for its own Sprint after this one closes (not this Sprint's scope).
- **2026-12-11** — ✅ **Closed** (user, 2026-12-11: *"Close and plan"*): T-0844–T-0847 and I-0410 ✅ Verified and archived. CI green on `4de86fd` and `fcf106d` (Linux).

## Retrospective (2026-12-11)

**Delivered:** T-0844–T-0847 ✅ Verified — the Linux Hall gains Add a Completed Work… (a file or a Scrivener folder, the admission
dialog, Admit Again, a PDF or ePub kept and read as a copy in the desktop's viewer), Make a Working Copy…, Edition History…,
Literary Information…, Export Work ▸ with The Original…, and Export Bibliography ▸, in the cover's and the destination menu.
LH8 and LH9 met. I-0410 (the edition under a cover) found and fixed in the pass. Live pass 1–14 passed first time; CI green.

**Went well:** the Mac's sheets were a complete specification — every dialog was a port, not a design; no core change and no new
binding. Three header-only files kept all ~16 CMake target lists untouched. Moving the editor's export onto the shared path
(Q2) cost nothing in the editor's smokes. Hooks on `HallSurface` let `hall_smoke` drive every command without a dialog.

**Went badly:**
- **The smoke's first assumptions were wrong twice**: the shown tab was Uncredited (so a pen-name export and the grid captions
  were checked against the wrong tab), and an admitted-again file is a NEW work, not a 2nd edition. Both were the test's errors,
  not the code's — but each cost a build round on `scrivi-vm`. Read the data the smoke has made before asserting on it.
- **I-0410 was S1's miss**, found only by the user: SP-276 ported the grid and carried T-0776's "2nd Edition" into the AT-SPI name
  but not the caption or the reader's title. A port should grep the Mac for every use of a label it ports, not only the first.

**Raised, not done here:** [T-0848] — after a Tell from the Keep, go to the Hall (Q1–Q4 ruled) → its own Sprint.
**Flakes seen:** ctest #592 and #599 under `-j4` (passed on rerun).

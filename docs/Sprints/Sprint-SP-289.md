---
sprint: SP-289
epic: EP-069
status: Planning
platform: Cross
created: 2026-12-15
---

# SP-289 — `[Cross]` [EP-069] S6a: marks in the Reader

**Status:** 🔵 **PLANNING** 2026-12-15 (user, 2026-12-15: *"Plan S6"*). ⚠️ Q1–Q10 await your ruling.
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../Epics/Epic-EP-069.md) — S6 of seven (Epic Q9): **LA10**. ⚠️ **Q1 splits S6 in two,
as the Mac's was** ([SP-272] / [SP-273]): **this Sprint makes the marks and shows them** (S6a); **linking them into projects and
*Copy as Quotation* are S6b**, planned once this one closes. That makes EP-069 eight Sprints, not seven.
**Carries:** [T-0877] the readable reader's text in the core, the Mac adopting it · [T-0878] positions and highlights in Linux's
three Reader hosts · [T-0879] the marks in the Linux Reader: commands, the popover with History, Undo, the side tabs, the Marks list ·
[T-0880] Linux's timeline on the core's clustering.
**Reference:** the Mac's [SP-272] (rulings Q1–Q14): `Inkwyn/Views/ArcadeMarks.swift` (727 lines), `ArcadeReaderView.swift:283–345`
(readable), `:480–545` (PDF), `Resources/Reader/inkwyn-reader.js:137–200` (EPUB: `selectionInfo`, `drawMarks`, `marksAt`, the CFIs).
LA10: *"The five kinds at exact positions, with History; side tabs clustered … ⚠️ A mark made on the Mac lands on the same words on
Linux, and the reverse."* [SP-272]'s *Not in this Sprint*: *"Linux's timeline on the core (the Linux Arcade, R4)"*.
**Size:** L — one additive endpoint and a rule moved into the core, which the Mac's readable reader and the Hall's reader adopt; a
selection for Linux's PDF view; marks drawn in three hosts; the Reader's mark commands, popover, Undo, tabs and list.

---

## What reading the code found (2026-12-15, `main` at `4e96dbb1`)

1. **The core is finished for marks, and Linux binds most of it.** `scrivi_arcade_marks`, `_mark_apply`, `_history`, `_mark`, and
   S6b's `_link`, `_mark_links`, `_quotation` are bound (`ScriviBridge.cpp:2476–2492`) and exercised by `arcade_bridge_smoke`.
   **Not bound:** `scrivi_cluster_positions` (this Sprint), `scrivi_update_edge` and `scrivi_list_scenes` (S6b).
2. **EPUB marks are the shared script's.** `inkwyn-reader.js` makes a range CFI from the selection (`selectionInfo`, `:137`),
   resolves one, draws marks (`drawMarks`, `:163`) and hit-tests them (`marksAt`, `:180`), on both platforms since [SP-288]. On
   Linux, `post()` is a no-op: the host asks for `selectionInfo()` when a command needs it, instead of being told.
3. ⚠️ **On Qt 6.4, EPUB marks would be kept but never drawn.** `drawMarks` uses CSS Custom Highlights and does nothing without them
   (`:165`, `if (!window.CSS || !CSS.highlights) return;`). Chromium gained them in 105; **Qt 6.4's WebEngine is Chromium 102**
   (Ubuntu 24.04, CI). `scrivi-vm`'s Qt 6.10 has them. → **Q4.**
4. ⚠️ **A readable work's position is the Mac's drawn text, not `text.md`** ([SP-288] finding 6, confirmed). [SP-272] Q4 says
   *"`{offset, length}` in `text.md`"*, but the Mac stores the offset into `EditionReaderText.attributed(text)` (`HallView.swift:1050`;
   `ArcadeReaderView.swift:323`): blocks (`MarkdownEmphasis.blocks`) joined by one blank line, markers and heading prefixes dropped
   (from the core's `scrivi_analyze_markdown`), link syntax and anchors dropped (`ReaderLinkScan`, `HallView.swift:971`). Linux's view
   holds `text.md` itself (`ArcadeReader.cpp:192`, `setPlainText`), markers hidden but present. **The same words have different
   numbers on the two platforms**; the rule that relates them exists only in Swift. → **Q2.**
5. **PDF: Qt has no text selection to drag.** `QPdfView` (6.4 and 6.10) draws pages but offers no selection; `QPdfDocument::
   getSelection(page, start, end)` returns the text and its bounds between two points. The Mac stores PDFKit's quads, `[minX, minY,
   width, height]` in page space, **origin at the bottom left** (`ArcadeReaderView.swift:486–490`); Qt's bounds are in points from
   the **top left**. → **Q3.**
6. **Linux's timeline restates the clustering rule** (`TimelinePanel.cpp:489`, *"Apple's [I-0208] rule"*), which the Mac moved into
   the core in [SP-272] (T-0823, `scrivi_cluster_positions`). → **Q8.**
7. **The marks never leave the device.** Marks live in the Arcade World and are never exported (EP-064 I-Q7), and each device admits
   its own copy of a work under its own `collectedID`. So nothing a user does today carries a Mac mark to Linux: LA10's *"lands on the
   same words"* can only be proven by giving both platforms the same input and comparing positions. → **Q9.**

---

## Questions — ⚠️ awaiting your ruling

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | **Two, as the Mac.** **S6a (this Sprint):** marks made, kept, drawn and found in the Reader, the tabs, the list, Undo, History, and the timeline on the core. **S6b (next):** *Link to…* into any project on the Keep, a mark seen from the project (Sources, the citation popover, relations, *Open in Reader*), *Copy as Quotation*, the locator on an edge (`scrivi_update_edge`, T-0459 on Linux), and — to rule then — links inside a readable document and a Collection's title on its plate ([SP-273] Q10–Q13, not named in LA10). EP-069 becomes eight Sprints; S7 (the sky) is unchanged. |
| **Q2** | **Whose numbers a readable mark uses** (finding 4). | **The Mac's, with the rule moved into the core.** A new additive **`scrivi_reader_text(markdownUtf8)`** → `{text, segments:[[drawnStart, sourceStart, length]…]}` in UTF-16 units: the Mac's rule exactly (blocks, the blank line between, markers, heading prefixes, link syntax, anchors). **The Mac's `EditionReaderText` builds its string from it** (styles and link attributes stay in Swift), so the Hall's reader and the Arcade's share it; an interop test first proves the core's text equals today's Swift output on fixtures, so **every mark already made on the Mac keeps its words**. Linux maps its `text.md` positions through the segments. [SP-272] Q4's text is corrected to say *"the drawn text"*. *Alternatives:* Linux restates the rule in C++ (rejected: two copies drift, as the timeline's did); marks move to `text.md` offsets (rejected: rewrites every Mac mark). |
| **Q3** | **PDF on Linux** (finding 5). | **A selection added to the PDF view:** drag across text to select (`getSelection` between the two points), drawn as the desktop's selection colour; *Copy* (Ctrl+C). A mark stores **PDFKit's quads**: each line's bounds converted to the bottom-left origin (`y = pageHeight − y − height`), the Mac's `{page, quads}` unchanged. Marks are drawn as translucent rectangles over the page in the kind's colour, never written into the file. ⚠️ Double- and triple-click to select a word or line are **not** offered (Qt has no word lookup at a point); if the live pass misses them, a follow-up. |
| **Q4** | **EPUB marks on older WebEngine** (finding 3). | **A fallback in the shared script:** where `CSS.highlights` is missing, `drawMarks` places absolutely positioned, click-through boxes over each range's `getClientRects()`, in the same colours, redrawn on layout. The book's text is untouched; the Mac (WebKit, which has the API) never takes the fallback. CI (Qt 6.4) tests it; `scrivi-vm` tests the API path. *Alternative:* no marks drawn on Qt < 6.5 (rejected: Ubuntu 24.04 is a supported desktop). |
| **Q5** | **Making a mark** (the Mac's Q8, Q14). | As the Mac: with a selection, **Highlight**, **Add Note…**, **Quotation**, **Citation…**, and Copy; with none, **Add Bookmark** marks the page or place shown; in **Reading and Reference** alike. Offered from the **right-click menu** in all three hosts (the EPUB's own context menu returns, ours) and a **Marks** button in the Reader's toolbar (Linux's Reader has no menu bar). Shortcuts as the Mac with Ctrl: *Add Bookmark* Ctrl+D, *Highlight* Ctrl+Shift+H, *Add Note…* Ctrl+Alt+N, *Next / Previous Mark* Ctrl+Alt+↓ / ↑, *Show Marks* Ctrl+Shift+M. |
| **Q6** | **A mark once made** (the Mac's Q9, Q10). | A click on a marked passage, a tab or a row of the list opens a **popup** beside it: the kind (changeable), the note, the label (citations), *Copy Excerpt*, *Delete*, and its **History** as Get Info… shows a work's. **Undo** per Reader window on the core's inverses, as the Arcade's: each create, change or delete one Undo (Ctrl+Z / Ctrl+Shift+Z); undoing a delete restores the mark and its History. A mark made in one window appears in the work's other open window. |
| **Q7** | **The side tabs and the Marks list** (the Mac's Q11, Q12). | As the Mac: a strip along the **right edge** of the page area, each tab at its mark's `fraction` of the whole work, clustered by **`scrivi_cluster_positions`** (bound now) with as many slices as tabs fit; a cluster opens to its members; colours by kind. **Show Marks** opens a list beside the page: every mark in order, with kind, excerpt, note and where (page, chapter), a kind filter; choosing one goes there. |
| **Q8** | **Linux's timeline** (finding 6). | **It asks the core**, as the Mac's has since [SP-272]: `TimelinePanel.cpp:489`'s partition replaced by `scrivi_cluster_positions`; pitch, zoom, rings and drawing stay. The existing `timeline_cluster_smoke` must pass **unchanged**: no visible change. |
| **Q9** | **Proving *"the same words"*** (finding 7). | **Golden fixtures shared by both platforms:** one `.md` (with emphasis, headings, a list, a link, an anchor), one EPUB, one PDF in `ScriviCore/tests/fixtures/reader/`, and a `marks-golden.json` of words → locators. The **Mac's interop test** selects each word and must write exactly those locators; the **Linux smokes** must too; the core test checks `scrivi_reader_text` against the `.md`. *Plus* one live-pass step: a mark file copied from the Mac's Arcade World onto `scrivi-vm`'s, its `collectedID` set to that device's copy of the same work, to see it land. |
| **Q10** | **Platforms and tests.** | **Mac, iPad and iPhone** for T-0877 (the Hall's and the Arcade's readable reader on the core's text, nothing visibly changed; marks made before still on their words); visionOS builds. **Linux** for the rest. Core tests for `scrivi_reader_text`; Mac interop tests (the equality proof, the golden locators); Linux: `arcade_reader_smoke` §6 (EPUB marks: made, drawn on both paths, clicked, restored), `arcade_smoke` §17 (PDF and readable marks, the menu, popup, Undo, tabs, list, AT-SPI names), `timeline_cluster_smoke` unchanged. The live pass on `scrivi-vm`, the Mac, iPad and iPhone. |

---

## Endpoints (additive, R1)

- `scrivi_reader_text(markdownUtf8)` → `{text, segments:[[drawnStart, sourceStart, length]…]}`, UTF-16 units; no files, no state.
  (Q2; a pure function, as `scrivi_cluster_positions`.)
- Linux binds `scrivi_cluster_positions` (Q7, Q8). Nothing else changes in the core.

## Acceptance criteria

- [ ] **AC1** — [T-0877] `scrivi_reader_text` reproduces the Mac's drawn text exactly (core tests; the interop equality proof on
  fixtures); the Mac's and iOS's Hall reader and Arcade readable reader build their text from it with no visible change; marks made
  before still on their words; `Inkwyn.xcodeproj`, visionOS stubs, bindings.
- [ ] **AC2** — [T-0878] In each Linux host, a selection becomes a mark at the Mac's exact locator (the golden fixtures) and returns to
  it after the Reader is closed and reopened, at another text size, or another window shape; EPUB by CFI, drawn on both script paths;
  PDF by page and quads, with a drag selection; readable by the drawn-text range; the original file unchanged.
- [ ] **AC3** — [T-0879] The commands and shortcuts of Q5, the popup and History of Q6, Undo, a mark shown in the work's other
  window, the side tabs clustering and opening (Q7), the Marks list, Next / Previous Mark, AT-SPI names for tabs and marks.
- [ ] **AC4** — [T-0880] Linux's timeline clusters through the core; `timeline_cluster_smoke` passes unchanged.
- [ ] **AC5** — Q10's tests; all Linux smokes green on `scrivi-vm`; the live pass; CI green (LA15).

## Not in this Sprint

Linking a mark into a project, a mark seen from the project, *Copy as Quotation*, the edge's locator, links inside documents, a
Collection's title (S6b, Q1); writing marks into the original file (never, H06); exporting or importing marks (I-Q7); marks across
devices (O-12); visionOS beyond stubs; the sky (S7).

## Build order

1. [T-0877] The golden fixtures and the Mac interop test that records today's drawn text; `scrivi_reader_text` in the core
   (`ScriviCore/src/markdown/`, `Inkwyn.xcodeproj` and CMake) with core tests; `ScriviEngine` binding, visionOS stub; `EditionReaderText`
   on the core; the equality proof passing before the Swift rule is removed.
2. [T-0880] Linux's timeline on `scrivi_cluster_positions` (bound here), `timeline_cluster_smoke` unchanged.
3. [T-0878] The Linux hosts: readable through the segments; the PDF selection and quads; EPUB through `selectionInfo()` and the
   script's fallback (Q4); each reports `{locator, fraction, excerpt}` and draws a list of marks.
4. [T-0879] The Reader's marks: commands, toolbar button, shortcuts, popup with History, Undo, window-to-window refresh, the tab strip,
   the Marks list, AT-SPI. Then the live pass.

## Live pass — to write once Q1–Q10 are ruled

## Progress log

- **2026-12-15** — 🔵 Planned (user, 2026-12-15: *"Plan S6"*). [SP-288]'s close was waiting on Linux CI (`4e96dbb1`, run
  49626210257) at the time of planning. IDs from `next-id.py`: SP-289, T-0877–T-0880.

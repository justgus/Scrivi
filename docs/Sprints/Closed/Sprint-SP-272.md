---
sprint: SP-272
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-08
---

# SP-272 — `[Cross]` [EP-064] S6: marks in the Reader

**Status:** ✅ **CLOSED** 2026-12-08 (user, 2026-12-08: *"Close SP-272"*). Active 2026-12-08 (user, 2026-12-08: *"Implement SP-272"*). Planned 2026-12-08 (user, 2026-12-08: *"Please plan S6"*) — ✅ Q1–Q14 ruled as recommended (user, 2026-12-08: *"As recommended"*).
**Epic:** [EP-064] → [`../Epics/Epic-EP-064.md`](../Epics/Closed/Epic-EP-064.md) — S6 of eight (Epic Q1): **A10** (marks). ⚠️ Q1
splits S6 (✅ ruled): **this Sprint makes the marks and shows them** (S6a), and **linking them to other objects** — citations
both ways, passages reused across manuscripts — **is S6b**, planned once this one is verified.
**Carries:** [T-0820] marks and the clustering rule in the core · [T-0821] positions and highlights in the three Reader hosts,
including a text selection for the readable formats · [T-0822] the marks in the Reader: commands, the mark's popover, the side tabs,
the Marks list, Undo · [T-0823] the timeline's dots on the core's clustering.
**Authority:** Revision 0.4 — Architecture §5.3 (H05–H06: *"Side tabs proportional to document position for manual bookmarks,
highlights, annotations and citations. Cluster nearby tabs as established Inkwyn timeline dot aggregation; expand/inspect individual
exact positions. Mark locations remain independently addressable."*; *"bookmarks, highlights, comments, marked passages, quotations,
source locations and persistent annotation History"*; *"No source document rewriting."*); Interaction §4 (the Reader line: *"Side tabs
proportionate, aggregate close marks, expand/inspect exact locations"*); Acceptance **AC-A09**, **AC-A11** (its annotating half);
Decision Register 06; Tunables **TU-21** (mark dimensions, clustering distance). Epic I-Q2 (`mark`), I-Q5, I-Q7 (never exported),
I-Q10 (locators, the core's clustering, links). SP-267 Q2 (*"`mark` is defined now and gains endpoints in S6"*), Q3 (History per
object); SP-271 Q3 (*"CFIs in S6"*). The timeline's ruled clustering: `Scrivi_Timeline_Clustering_Design_v0_1.md` §3.1a (I-0208).
R1 (additive `scrivi_*`), R3 (marks are literary state, in the World), R4.
**Size:** L — two additive endpoints and one pure function in the core; a position and a highlight in each of three hosts, one of
which has no selection today; the side tabs; one regression-guarded move of the timeline's rule.

## What reading the code found (2026-12-08, `main` at `72eb40d` plus SP-271)

1. **`mark` exists as a kind and nothing else.** `ObjectKind::mark` (`ScriviCore/include/scrivi/ObjectTypes.hpp:141`) is storable,
   world-scoped and Arcade-home (SP-267 AC2); no endpoint reads or writes one.
2. **The Arcade World already has everything a mark needs around it.** Its folders are `collected/`, `collections/`, `reading/`,
   `history/`, `removed/` (`scrivi_c_api.cpp:5009–5090`). History is one log per object ID, and `scrivi_arcade_history(id)`
   (`:5721`) takes any ID, so a mark gets its History for free. Collection export copies `collected/` and `collections/` only, so
   anything kept elsewhere is never exported by construction (I-Q7). `remove` / `restore` move a work's reading state with it
   (SP-271); its marks must go the same way.
3. **The readable formats cannot be selected.** `PagedReaderHost` (`HallView.swift:1232` Mac, `:1363` iOS) takes keys, swipes and
   taps, and `ReaderPages.draw` draws glyphs straight from a layout manager: there is no selection, so no text to mark. (The same
   is why Find… there goes to the page without showing the match — an SP-271 reading.)
4. **PDF and EPUB already select.** PDFKit's `PDFView` (`ArcadeReaderView.swift:323`, `:371`) selects, gives page-space bounds, and
   draws `PDFAnnotation`s on the document in memory (never saved: the original is unaltered). In the EPUB, native selection works with
   the book's scripts off, and the Reader's own script (`ArcadeEpubReader.swift:242`, in the `.defaultClient` world) already turns a
   DOM range into a page (`pageOf`, `:278`). WebKit draws **CSS Custom Highlights** (`CSS.highlights`, `::highlight()`), which mark
   ranges **without changing the book's DOM**.
5. **The clustering rule is written twice, in two languages.** The ruled model (equal story-time slices across the whole span, as many
   as fit; empty slices draw nothing; a cluster's anchor is its slice's centre, a single's is its own position — design §3.1a) is
   `TimelineStripView.buildClusters` (`TimelineStripView.swift:1917–2015`) on the Mac and `TimelinePanel.cpp:489–528` on Linux.
   Nothing is in the core.
6. **Links need more than a mark.** The relationship graph lives in a **project** (`scrivi_create_edge(projectRootPath, …)`,
   `scrivi.h:321–347`), with endpoints resolved through the project's **bound** worlds. The Arcade World is bound to no project, and
   reaching it from Worldbuilder was deferred (SP-268). `cites` exists, unconstrained on both ends (`RelationTypes.cpp:161–167`). A
   mark linked to a scene therefore means binding the Arcade World into that project, and showing the link from the mark's side means
   asking the projects — a design of its own (Q1). Two backlog Tasks already sit on that road: **T-0805** (open the Arcade World in
   Worldbuilder, *"its objects relatable to other Worlds'"*) and **T-0459** (a citation's page on the `cites` edge, not the source).

## Questions — ✅ Q1–Q14 as recommended (user, 2026-12-08: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | **Two.** **S6a (this Sprint):** marks made, kept, drawn and found in the Reader — the five kinds, their positions, History, side tabs, the clustering in the core (A10 except links). **S6b (planned after):** *Link to…* — a mark linked to a scene, character, `source` or any object through the relationship graph, the Arcade World bound into a project for it, the link shown and followed from both ends, *Copy as Quotation* with its attribution (finding 6), taking up T-0805 and T-0459. The Epic becomes nine Sprints. *Alternative:* one Sprint with links; I recommend against it — it would be the Epic's largest by far, and the binding question is unrelated to drawing a highlight. |
| **Q2** | **The five kinds** (H05–H06). | One field, `kind`, changeable later: **bookmark** — a place, no range (*"page 42"*, or a name the writer gives it); **highlight** — a range; **annotation** — a range with a note; **quotation** — a range kept as a passage to reuse (its excerpt is exact); **citation** — a range with a short label the writer gives (*"p. 42"*, *"ch. 3"*), its link to a source in S6b. **A note is allowed on every kind**; *annotation* is the kind whose note is the point. Each kind has its own colour (Q7), so they read apart at a glance. |
| **Q3** | **What a mark holds, and where** (I-Q2, I-Q5, finding 2). | **`marks/<markID>.json`** in the Arcade World: `{markID, collectedID, kind, locator (Q4), fraction 0…1, excerpt (the exact text, up to 1,000 characters; none for a bookmark), note?, label?, createdAt, modifiedAt}`. **History** in `history/<markID>.jsonl`, written with every create, change and delete (SP-267 Q3). **Never exported** (outside `collected/`, by construction). **Removing a work moves its marks** into `removed/<id>/marks/`; restoring it brings them back. A work imported as a copy has none. |
| **Q4** | **Positions, by format** (I-Q10; SP-271 Q3). | **EPUB:** a range **CFI** (`epubcfi(/6/n!/path,/start,/end)`, the EPUB standard), made and resolved by the Reader's script, plus its `href`; a bookmark is the CFI of the page's first visible character. **PDF:** `{page, quads}` in page space (from PDFKit's selection). **Readable:** `{offset, length}` in `text.md`. ⚠️ **Annotated 2026-12-15 ([SP-289] Q2, (user, 2026-12-15: *"As recommended"*)):** as built, the offset is into the **drawn text** (`EditionReaderText`), not `text.md`; the rule moves into the core as `scrivi_reader_text`. `fraction` is the whole work's (EPUB weighted by chapter size, as the ribbon; PDF by page; readable by character). **The reading position stays as SP-271 made it** (`{href, progression}` for EPUB); nothing is migrated. |
| **Q5** | **The core calls** (R1). | `scrivi_arcade_marks(appSupportRoot, collectedID)` → `{marks}` in position order. `scrivi_arcade_mark_apply(appSupportRoot, opJSON)`: `create {collectedID, kind, locator, fraction, excerpt?, note?, label?}`, `update {markID, kind?, note?, label?}`, `delete {markID}`, `restore {state}` → `{mark?, inverse}`; refused `notFound`, `invalidKind`, `missingLocator`. `scrivi_arcade_history(markID)` as it is. **And one pure function:** `scrivi_cluster_positions({items:[{id, at}], min, max, slices})` → `{clusters:[{slice, anchor, members:[id]}]}`, the timeline's ruled rule (finding 5). |
| **Q6** | **A selection for the readable formats** (finding 3). | **Add one to the paged reader.** **Mac:** drag to select, double-click a word, Shift-click to extend, ⌘C copies. **iPad and iPhone:** long-press a word to select it, drag to extend, then the edit menu. Drawn as a background behind the glyphs; it lives on one page (a turn clears it). Find… then **shows its match** as a selection, which closes the SP-271 reading. ⚠️ The pager is shared, so **the Hall's reader gains selection and Copy too** (nothing else: no marks there). *Alternative:* bookmarks only in the readable formats; I recommend against — Markdown and `.docx` are the writer's own kind of work. |
| **Q7** | **How a mark is drawn** (*"No source document rewriting"*). | **EPUB:** a CSS Custom Highlight per kind — the book's DOM untouched. **PDF:** a `PDFAnnotation` (highlight) on the document in memory, never saved. **Readable:** a background colour behind the glyphs. **Colours by kind**, the same in all three and legible in light and dark: highlight yellow, annotation orange, quotation blue, citation green; a bookmark draws no colour in the text, only its tab. A note shows as a small glyph at the range's end. Colours and sizes are TU-21, set in the live pass. |
| **Q8** | **Making a mark** (H06). | With a selection, its menu (right-click / the iOS edit menu, and the Reader's Marks menu) offers **Highlight**, **Add Note…**, **Quotation**, **Citation…**, plus Copy. With none, **Add Bookmark** marks the page shown. Marks are made in **Reading and Reference** alike (they are not the reading place). A new mark appears at once **in every open window of that work** (Mac: a Reading and a Reference window side by side). |
| **Q9** | **A mark once made.** | Click (Mac) or tap (iOS) a marked passage, or a mark in a tab or the list: a **popover** with its kind (changeable), note, label (citations), *Copy Excerpt*, *Delete*, and its **History** (as Get Info… shows a work's, `ArcadeView.swift:979`). On iPad and iPhone a tap on a marked passage opens it rather than turning the page; a tap elsewhere at either side still turns. Overlapping marks: the popover lists each. |
| **Q10** | **Undo.** | The Reader's **own undo stack**, per window, on the core's inverses (as the Arcade's): each create, change or delete is **one Undo** (⌘Z / ⇧⌘Z; shake or three-finger on iOS). Undo of a delete restores the mark with its History. |
| **Q11** | **The side tabs** (AC-A09). | A strip along the **trailing edge** of the page area, the length of the page: each mark's tab sits at its `fraction` **of the whole work**, so the strip is the book. Tabs cluster with **`scrivi_cluster_positions`**, the slice count being how many tabs fit down the strip (pitch = the tab's hit size: 28 pt Mac, 44 pt iOS — TU-21). A single tab shows its kind's colour; a cluster, its count. Click / tap a cluster: a popover of its marks in order, each one step to go there. The current page shows as a faint marker on the strip. Rotation or a resize re-slices. |
| **Q12** | **The Marks list.** | A **Marks** button in the Reader's toolbar: every mark of the work in position order, with kind, excerpt, note and where (page, chapter); a kind filter; choosing one goes there. ⇧⌘M on the Mac. |
| **Q13** | **The timeline** (I-Q10: *"moves the timeline's rule into the core and settles I-0208 for both"*). | **The Mac's timeline switches to `scrivi_cluster_positions` now** (T-0823): `buildClusters` keeps its pitch, zoom and anchor-drawing and asks the core for the partition. A core test pins the rule to the design's §3.1a cases, and an interop test checks the timeline's clusters are unchanged on a fixture project. **Linux's `TimelinePanel` keeps its copy** until the Linux Arcade Epic (R4), where it calls the same function. *Alternative:* leave the timeline for now; the tabs alone use the core. |
| **Q14** | **Commands and VoiceOver** (A15). | A **Marks** menu in the Reader (the Mac's menu bar while a Reader is key; the toolbar's Marks button on iOS): *Add Bookmark* ⌘D, *Highlight* ⇧⌘H, *Add Note…* ⌥⌘N, *Quotation*, *Citation…*, *Next Mark* ⌥⌘↓, *Previous Mark* ⌥⌘↑, *Show Marks* ⇧⌘M. VoiceOver: a tab reads *"Highlight, 42 %: ‘opening words…’"*, a cluster *"5 marks, 40 to 44 %"*; the page has Next / Previous Mark actions; a marked passage is announced with its kind. |

## Endpoints (additive, R1)

- `scrivi_arcade_marks(appSupportRoot, collectedID)` → `{marks:[mark…]}`, ordered by `fraction`, then `createdAt`. Refused `notFound`.
- `scrivi_arcade_mark_apply(appSupportRoot, opJSON)` → `{mark?, inverse}` for `create`, `update`, `delete`, `restore`; each writes
  the mark's History in the same step; a refused op writes nothing.
- `scrivi_arcade_remove` / `scrivi_arcade_restore`: a work's marks move with it.
- `scrivi_cluster_positions(itemsJSON)` → `{clusters:[{slice, anchor, members}]}` — no files, no state.
- `scrivi_arcade_history(markID)`: unchanged; it already takes any ID.

## Acceptance criteria

- **AC1** — The core: marks of the five kinds created, changed, deleted and restored, each with its History; listed in position
  order; moved with their work on remove and restored with it; never in a Collection package or an imported copy; the refusals;
  `scrivi_cluster_positions` matching the design's §3.1a (as many slices as asked, empty slices absent, anchors at slice centres,
  a single at its own position, the last item clamped in); core tests; bindings, visionOS stubs, interop tests (T-0820).
- **AC2** — Each host: a selection becomes a mark at its exact position and returns to it exactly after the Reader is closed and
  reopened, at another text size, or (readable) another window shape; EPUB by CFI, PDF by page and quads, readable by range; the
  readable reader selects (Mac and iOS) and Find… shows its match; the original file is unchanged (its SHA-256 as admitted) (T-0821).
- **AC3** — The Reader: the commands of Q8 and Q14, the popover of Q9, Undo of Q10, the side tabs clustering and expanding (Q11),
  the Marks list (Q12), a mark made in one window shown in the other, VoiceOver of Q14 — on the Mac, iPad and iPhone (T-0822).
- **AC4** — The Mac's timeline clusters through the core with no visible change, the I-0208 cases still holding (T-0823).
- **AC5** — The live pass on the Mac, iPad and iPhone; CI green (A15).

## Not in this Sprint

Linking a mark to any object, the Arcade World bound into a project, citations followed both ways, *Copy as Quotation* with its
attribution, reusing a passage in a manuscript (S6b, Q1); Linux's timeline on the core (the Linux Arcade, R4); marks in the Hall's reader
(it gains selection only, Q6); writing marks into the original file (never, H06); exporting or importing marks (I-Q7); marks across
devices (O-12); handwriting or drawing on a page; visionOS.

## Build order

1. [T-0820] `ScriviCore/src/arcade/ArcadeMarks.{hpp,cpp}` and `ScriviCore/src/util/PositionClusters.{hpp,cpp}` (both in
   `Inkwyn.xcodeproj` and CMake): `marks/<id>.json`, the four ops with their inverses and History, remove / restore carrying marks;
   the clustering function; the three endpoints in `scrivi_c_api.cpp`; core tests; `ScriviEngine` bindings, visionOS stubs, interop
   tests.
2. [T-0823] `TimelineStripView.buildClusters` asks the core for the partition; the interop test on a fixture project first, so the
   switch is proven unchanged.
3. [T-0821] Selection in `ReaderPages` / `PagedReaderHost` (Mac and iOS) and Find…'s match shown; the EPUB script's CFI make / resolve
   and CSS highlights; PDF annotations in memory; each host reports a selection as `{locator, fraction, excerpt}` and draws a list of
   marks.
4. [T-0822] `ArcadeReaderSession`'s marks, its undo stack and the window-to-window refresh; the Marks menu and toolbar button; the
   popover; the side-tab strip on `scrivi_cluster_positions`; the Marks list; VoiceOver. Then the live pass.

## Live pass (Mac, then iPad and iPhone) — to run

1. Open a reflowable EPUB. Select a sentence: **Highlight** — it turns yellow. Select another, **Add Note…**, type a note: orange, with
   the note glyph. Make a **Quotation** and a **Citation…** labelled *p. 12*. **Add Bookmark** (⌘D) on another page.
2. The side tabs: five marks at their places down the trailing edge. Make three more marks on one page: they gather into one tab with a
   count; click it — the three, in order; choose the second: it goes there.
3. Click a highlight: the popover. Change its kind to *annotation* and add a note; its colour changes. Its History shows the change.
   **Delete** it; ⌘Z brings it back with its History.
4. Close the Reader and reopen it; change the text size; go to two columns (wider than tall): every mark is where it was, on the same
   words.
5. Mac: Open for Reference beside the Reading window. Highlight in the Reference window: it appears in the Reading window too; the
   reading place has not moved.
6. A PDF: select across two lines, **Highlight**; zoom; the highlight follows the words. Bookmark a page. Close and reopen: both there.
7. A Markdown or `.docx` work: drag (Mac) / long-press and drag (iOS) to select; ⌘C copies it. Highlight it. Find… a word: the match
   is shown selected. The Hall's reader: an edition can be selected and copied, and offers no marks.
8. **Marks** (⇧⌘M / the toolbar): every mark of the work, in order; filter to quotations; choose one — it goes there. ⌥⌘↓ / ⌥⌘↑ step
   through them.
9. On iPad and iPhone: a tap on a highlight opens its popover; a tap at either side elsewhere still turns the page.
10. In the Arcade, **Remove** the work, then Undo: its marks are back. **Export** its Collection with documents and import it as a
    copy: the copy has no marks.
11. The timeline of a large project (the 1,158-scene fixture): its dots cluster as before at every zoom; panning never re-forms them.
12. VoiceOver: a tab reads *"Highlight, 42 %: …"*; a cluster *"3 marks, …"*; Next Mark moves to the next one.

## Progress

- 2026-12-08 — Planned (user, 2026-12-08: *"Please plan S6"*). IDs from `next-id.py`: SP-272, T-0820–T-0823. Q1–Q14 to rule.
- 2026-12-08 — ✅ Q1–Q14 ruled as recommended (user, 2026-12-08: *"As recommended"*): S6 split, links in S6b (the Epic now nine Sprints); five kinds in `marks/<id>.json` with History, never exported, moved with their work; EPUB CFIs, PDF page and quads, readable ranges; selection added to the paged reader (the Hall's gains selection and Copy only); highlights drawn, never written; the Reader's own Undo; side tabs and the Mac's timeline on `scrivi_cluster_positions`, Linux's later.
- 2026-12-08 — 🟡 Activated (user, 2026-12-08: *"Implement SP-272"*); T-0820–T-0823 in Task-active.
- 2026-12-08 — Built. T-0820–T-0823 → 🟠 Implemented - Not Verified. ctest **993/993** (new: marks — the five kinds, update / delete /
  restore with inverses and History, refusals, moved with a removed work; the clustering rule; a History line with no field);
  Mac interop **451/451** (new: `ArcadeMarksInteropTests` ×4 — the bindings; the timeline's partition identical to the old loop over
  280 random cases; the session: a mark in one window shows in the other, Undo / Redo, Next / Previous Mark; the paged reader's
  selection — and `ArcadeReaderInteropTests.epub` extended: a selection's range CFI resolves to the same words, is drawn, hit, and
  gone to from another chapter); iOS **41/41**; iOS and visionOS build; no warnings; `scripts/check-*.sh` pass. ⚠️ One Mac run of the
  interop target alone had 2 issues in the Weave's T-0739 (a timing test, untouched here); the full run before and after passed.
- 2026-12-08 — **Readings and deviations to confirm in the live pass:**
  1. A readable work's mark is a range of the Reader's **laid-out** text (as SP-271's place), not of `text.md`.
  2. A mark with a note shows a **dotted underline** (readable, EPUB) and an **underline** (PDF), not a glyph (Q7).
  3. PDF: a selection across pages marks only its **first page's** part (`shortcut:` in the code).
  4. EPUB: the CFI's spine step is `/6/{2(i+1)}` by convention (the spine the package's third child), not read from the OPF.
  5. Q14: while a Reader is in front, ⇧⌘H and ⌥⌘N are the Marks menu's — the manuscript's *Show Markup Hints* and
     *Numbered List* give them up (`ArcadeReaderFocus.yields`), on the Mac and iPad menus alike.
  6. A note or label is saved when the popover closes — one undo step for the writing.
  7. iPad and iPhone: Undo and Redo in the toolbar's Marks menu and ⌘Z / ⇧⌘Z; the Mac's Edit menu.
  8. Not built: the iPad's menu bar has no Marks menu (its shortcuts work, from the Reader); a marked passage is announced by
     VoiceOver in the readable formats (the page's text, then its marks) — EPUB and PDF rely on the tabs and the Marks list.
- 2026-12-08 — **Live pass: steps 2, 4, 5 and 7–12 pass on Mac, iPad and iPhone; four findings, fixed** (user, 2026-12-08: *"1.  Sentence selection on iPhone retreats the page as soon as the selection is made and cancels the selection.  2. passes.  3. The Callout for highlighted text appears too low.  Callouts for elements found in the second column appear either in the gap or in over the wrong text.  If I create a Quotation twice over the same text it creates two quotations.  4. passes.  5. passes.  6. If you reopen a PDF that has been zoomed in, or out by at least one step (click the magnifying glass once), then an error occurs and the PDF is drawn at the farthes zoom level. [a console log] 7. passes.  8. passes.  9. passes.  10. passes.  11. passes.  12. passes."*):
  **I-0401** (iPhone: a selection handle dragged right was a swipe — nothing turns while text is selected), **I-0402** (the popover
  pointed at the whole mark's box — now the line touched, or a selection's first line), **I-0403** (the same kind on the same
  passage opens the one there), **I-0404** (a saved PDF zoom was applied at 0 × 0 — now at the first layout). Mac interop 452/452,
  iOS 41/41, visionOS builds. ⏳ Steps 1, 3 and 6 again.
- 2026-12-08 — ✅ **I-0401, I-0403, I-0404 Verified**; ❌ **I-0402 not** — in the right column of two the popover came up too far left (user, 2026-12-08: *"I-0401, I-0403, and I-0404 are verified fixed.  I-0402 is not.  I apologize for the denial of capability.  The symptom is that, for callouts in the right hand column of a two column layout, the callout is appearing too far to the left.  I think you can avoid this problem if you put the callout at the point of the touch instead of trying to "center" it in the column."*). Fixed again as proposed: a popover opened by a click or tap points at the point touched. iOS 41/41, visionOS builds; Mac interop 452/452 (after the debugged app was quit — user, 2026-12-08: *"Quit it, run tests"*). ⏳ Step 3 again.
- 2026-12-08 — ❌ **I-0402 still off** (user, 2026-12-08: *"It's as if you really do not know where those highlights are being drawn when in a two column layout."*). **Cause found:** the popover was attached after the padding that placed its anchor, so it pointed at the middle of the padded area (half the passage's distance from the left edge). Fixed by attaching it before. iOS 41/41; Mac interop passes (0 failed of 452); visionOS builds. ⏳ Step 3 again.
- 2026-12-08 — ✅ **I-0402 Verified** on Mac, iPad and iPhone (user, 2026-12-08: *"jmfc.  I typed test when you popped up the new collection panel and nothing happened.  You ask for all this access that I don't want to give you and you still cannot do what you think you need to "discover" the problem,.  I-0402 passes on Mac, iPad and iPhone"*). Every live-pass step passes and I-0401–I-0404 are Verified. Ready to close on the user's word.
- 2026-12-08 — ✅ **Closed** (user, 2026-12-08: *"Close SP-272"*). T-0820–T-0823 and I-0401–I-0404 ✅ Verified. ⚠️ Linux not built (another Epic), CI not checked, nothing committed at the close.

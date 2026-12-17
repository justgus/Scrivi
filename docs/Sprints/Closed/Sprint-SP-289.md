---
sprint: SP-289
epic: EP-069
status: Closed
platform: Cross
created: 2026-12-15
---

# SP-289 — `[Cross]` [EP-069] S6a: marks in the Reader

**Status:** ✅ **CLOSED** 2026-12-15 (user, 2026-12-15: *"Close SP-289"*); live pass steps 1–10 (user, 2026-12-15: *"Live Pass Steps 1-10 pass."*; step 11 dropped), the Mac/iPad/iPhone reader text and the drop shadow (user, 2026-12-15: *"tested and passed."*); CI green: Linux App at `69428b90` (run 49672901153), Apple at `342db8cb`, ScriviCore at `7d3c00be`. Active 2026-12-15 (user, 2026-12-15: *"Activate and implement"*). Planned 2026-12-15 (user, 2026-12-15: *"Plan S6"*). ✅ **Q1–Q10 ruled as recommended** (user, 2026-12-15: *"As recommended"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S6a of eight (Epic Q9 as amended by Q1): **LA10**. ✅ **Q1 splits S6 in two,
as the Mac's was** ([SP-272] / [SP-273]): **this Sprint makes the marks and shows them** (S6a); **linking them into projects and
*Copy as Quotation* are S6b**, planned once this one closes. That makes EP-069 eight Sprints, not seven.
**Carries:** [T-0877] the readable reader's text in the core, the Mac adopting it · [T-0878] positions and highlights in Linux's
three Reader hosts · [T-0879] the marks in the Linux Reader: commands, the popover with History, Undo, the side tabs, the Marks list ·
[T-0880] Linux's timeline on the core's clustering · [T-0881] the Linux build compiles the app once (added 2026-12-15).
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

## Questions — ✅ Q1–Q10 as recommended (user, 2026-12-15: *"As recommended"*)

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

- [x] **AC1** — [T-0877] `scrivi_reader_text` reproduces the Mac's drawn text exactly (core tests; the interop equality proof on
  fixtures); the Mac's and iOS's Hall reader and Arcade readable reader build their text from it with no visible change; marks made
  before still on their words; `Inkwyn.xcodeproj`, visionOS stubs, bindings.
- [x] **AC2** — [T-0878] In each Linux host, a selection becomes a mark at the Mac's exact locator (the golden fixtures) and returns to
  it after the Reader is closed and reopened, at another text size, or another window shape; EPUB by CFI, drawn on both script paths;
  PDF by page and quads, with a drag selection; readable by the drawn-text range; the original file unchanged.
- [x] **AC3** — [T-0879] The commands and shortcuts of Q5, the popup and History of Q6, Undo, a mark shown in the work's other
  window, the side tabs clustering and opening (Q7), the Marks list, Next / Previous Mark, AT-SPI names for tabs and marks.
- [x] **AC4** — [T-0880] Linux's timeline clusters through the core; `timeline_cluster_smoke` passes unchanged.
- [x] **AC6** — [T-0881] the app's code compiled once; a clean build, ctest and all smokes pass; CI green and faster (added 2026-12-15).
- [x] **AC5** — Q10's tests; all Linux smokes green on `scrivi-vm`; the live pass; CI green (LA15).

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

## Live pass — ✅ steps 1–10 pass; step 11 dropped (user, 2026-12-15: *"Live Pass Steps 1-10 pass.  I'm not doing Step 11."*)

Linux on `scrivi-vm`, from your commit in `~/Dev/Scrivi`; steps 9–10 also on the Mac, and step 10 on the iPad and the iPhone.
Have in the Arcade: a Markdown file with *emphasis* and a heading, a PDF of several pages, and an EPUB of several chapters.

1. **Readable — a mark on its words.** Read the Markdown work. Select a word inside the *emphasis*, right-click → **Highlight**:
   yellow on exactly that word, the asterisks still hidden. Close the window and Read again: still on that word. Make the text
   larger (**+**): still on it.
2. **Readable — the popup, Undo.** Click the highlight: a popup with its kind, a note, *Copy Excerpt*, *History*, *Delete*. Type a
   note, click away: the passage is underlined. **Ctrl+Z** takes the note back; **Ctrl+Shift+Z** writes it again.
3. **PDF — a selection.** Read the PDF. Drag across a few words: they are shaded as selected; **Ctrl+C**, paste into a text
   editor: those words. **Marks → Quotation**: blue over exactly those words. Zoom in and out: it stays on them; turn a page and
   back: still there.
4. **PDF — a citation, History, Delete.** Click the quotation: change its kind to **Citation**, a *Label* field appears; type
   one, click away. Open it again: **History** lists its changes, the first *Create*. **Delete**, then **Ctrl+Z**: it is back with
   its label.
5. **EPUB — marks drawn and kept.** Read the EPUB. Select a passage, **Ctrl+Shift+H**: highlighted. Turn pages away and back;
   widen the window until it shows two columns: still on the passage. Close and Read again: still there.
6. **EPUB — bookmarks and stepping.** In a later chapter press **Ctrl+D**. **Ctrl+Alt+↑** goes back to the first chapter's
   highlight; **Ctrl+Alt+↓** returns to the bookmark. **Ctrl+Shift+M** opens the Marks list: every mark; *Show: Bookmark* leaves
   one; a double-click on a row goes there.
7. **The side tabs.** Down the window's right edge, a coloured tab for each mark at its place in the work, and a short line where
   you are. Make three highlights close together on one page: they become one tab with a count; click it, choose one: you go
   there. *(With a screen reader on, a tab is read as "Highlight, 42 %: …".)*
8. **Two windows.** With the PDF open to Read, choose *Open for Reference* on it too. A highlight made in one window appears in
   the other at once.
9. **The timeline — no change.** Open a project's timeline with many scenes; zoom in and out across the whole range: the clusters
   gather and split as before.
10. **The Mac, iPad and iPhone — EPUB marks unchanged.** The shared Reader script changed (Q4's fallback). Read an EPUB in the
    Arcade on each: highlight a passage, turn away and back, click it: drawn and opened as before.
11. **The same words across devices (Q9).** Admit the **same** EPUB on the Mac and on `scrivi-vm`. On the Mac highlight a short
    passage and quit Inkwyn. Copy the newest file in the Mac's
    `~/Library/Containers/com.caposoft.inkwyn/Data/Library/Application Support/Scrivi/Arcade.inkwynworld/marks/` to the VM's
    `~/.local/share/Scrivi/Arcade.inkwynworld/marks/`; in the copy, set `collectedID` to the VM's copy of the work (its file name
    in that world's `collected/`) and `worldID` to the VM's (in that world's `world.json`). Read it on Linux: the same words are
    highlighted.

## Progress log

- **2026-12-15** — 🔵 Planned (user, 2026-12-15: *"Plan S6"*). [SP-288]'s close was waiting on Linux CI (`4e96dbb1`, run
  49626210257) at the time of planning. IDs from `next-id.py`: SP-289, T-0877–T-0880.
- **2026-12-15** — ✅ Q1–Q10 ruled as recommended (user, 2026-12-15: *"As recommended"*). EP-069 Q9 amended to eight Sprints (S6a, S6b); [SP-272] Q4 annotated (Q2). Still 🔵 Planning.
- **2026-12-15** — 🟡 Activated (user, 2026-12-15: *"Activate and implement"*). T-0877–T-0880 → `Task-active.md`.
- **2026-12-15** — Implemented, except T-0877's Mac adoption (below). **T-0877:** `scrivi_reader_text`, core tests (5), the binding
  and stub, the golden fixtures; Mac interop: the core's text equals `EditionReaderText`'s (golden, corpus, 4,000 cases), and the
  golden EPUB CFIs and PDF quads through the Mac's own hosts. ⚠️ **AC1 not met as written:** `EditionReaderText` still builds its
  own string (its scan also makes the styles, link targets and anchors, so adopting only the string would keep the Swift rule, not
  remove it); a standing agreement test holds the two equal instead — **to rule.** **T-0878–T-0880** 🟠 Implemented - Not Verified.
  Found and fixed on the way: Linux never told the script a chapter's spine step, so its CFIs lacked `/6/N`; Qt's PDF selection
  takes in the space beside a word (trimmed); `QList::append` of a list splices it (the quads). The PDF golden tolerance is split
  (X 2 pt, under the narrowest character; Y 5 pt, glyph against line box). Admitting a Markdown file rewrites it (its title becomes
  a heading), so the Linux golden check shows `golden.md` itself; the Mac and Linux both read the admitted `text.md`, so they still
  agree with each other. **Results:** core `[reader-text]` pass; Mac interop **474/474**; iOS and visionOS build; `scrivi-vm`:
  ctest **1,024/1,024** (one run had a single failure in `Bibliography: a pen name's bibliography…` (SP-263) under `-j6`; it passed
  alone and on the full rerun), **58/58 smokes** (`arcade_reader_smoke` 3/3, `arcade_smoke` 2/2 alone). The engine on `scrivi-vm`
  has CSS highlights; the fallback path is checked by drawing its boxes directly, and runs whole on CI's Qt 6.4. Live pass written
  (11 steps). Nothing committed.
- **2026-12-15** — ✅ Live pass steps 1–10 pass (user, 2026-12-15: *"Live Pass Steps 1-10 pass.  I'm not doing Step 11.  that is
  stupid."*). Step 11 (a mark file copied by hand between devices) is dropped: it stood in for marks moving between devices, which
  nothing does (O-12, not in EP-069); the same-words proof rests on the golden fixtures, which the Mac's tests and Linux's smokes
  both pass. Raised by the live pass: on Linux the Reader window has no drop shadow, so it is hard to tell from the Arcade behind it.
- **2026-12-15** — ✅ **AC1 stands as ruled: the Mac draws the core's text** (user, 2026-12-15: *"The Mac will use the core's rule."*). `EditionReaderText` (`HallView.swift`) now takes
  WHICH characters are drawn from `scrivi_reader_text` and only styles them, each by the source character it came from
  (`ReaderLinkScan` records each kept character's source index). The old Swift version is kept for the moment only in the tests
  (`LegacyEditionReaderText`, `ReaderTextAdoptionProof`) to prove the two give identical text AND attributes before it is deleted;
  not yet run (Inkwyn was open on the Mac). Needs a live pass on Mac, iPad and iPhone (Hall reader and Arcade readable reader).
- **2026-12-15** — T-0877's Mac adoption done. Before the Swift rule was removed, `ReaderTextAdoptionProof` held the old Swift
  `EditionReaderText` and the core-based one to the SAME attributed string (text and every attribute: fonts, paragraph styles,
  links, anchor and heading targets) over the golden file, the structural corpus, the 4,000-case S5 corpus and link/anchor cases,
  in three typographies — **passed**; the old copy and the proof were then deleted. Mac interop **474/474**; iOS builds.
  `ReaderTextAgreementTests` now holds the styling pass to the core's text. Needs the live pass on Mac, iPad and iPhone (Hall
  reader, Arcade readable reader: headings, emphasis, links and in-text link targets; marks on their words).
  **Drop shadow (Linux):** under Wayland GNOME draws no frame or shadow for Qt windows and Qt's own frame reserves the shadow's
  margin but paints none (Qt 6.10 `qwaylandadwaitadecoration.cpp`); under X11 GNOME frames the window itself (checked on
  `scrivi-vm`: a `mutter-x11-frames` frame with 50 px `_GTK_FRAME_EXTENTS` around it). `~/shadow-test.sh 1|2` on the VM for the user.
- **2026-12-15** — **Drop shadow:** `scripts/linux-shadow-test.sh` on `scrivi-vm` — **2 (X11) shows the shadow, 1 (Qt's Wayland
  frame) does not** (user, 2026-12-15: *"The shadow-test with 2 showed the drop shadow.  The shadow-test with 1 showed no
  shadow."*). The app now starts as an X11 window on GNOME under Wayland (`main.cpp`, before the `QApplication`), unless
  `QT_QPA_PLATFORM` is already set (every smoke sets it). Cost: on a fractionally scaled display (125 %, 150 %) X11 windows may
  draw slightly soft. To check in the live pass: the shadow, the dock icon still Inkwyn's, the EPUB Reader, Orca.
- **2026-12-15** — ✅ Pushed as `99a18ad1`; the drop shadow and the Mac's core-based reader text **tested and passed** (user,
  2026-12-15: *"committed and pushed.  tested and passed."*). CI on `99a18ad1` running.
- **2026-12-15** — **T-0881 filed and activated** (user, 2026-12-15: *"File it as a task and do it now"*): Linux CI's build compiles 475 sources 2,995 times (one copy per smoke);
  the app's code compiled once into a library for the app and every smoke.
- **2026-12-15** — **T-0881 🟠 Implemented - Not Verified:** a clean Linux build on `scrivi-vm` went from **546 s to 73 s**
  (1,727 files compiled → 354); ctest 1,024/1,024, 58/58 smokes. Only `platforms/linux/CMakeLists.txt` changed. CI's gain shows
  on the next push.
- **2026-12-15** — ✅ **T-0881 on CI:** Linux App CI at `69428b90` (run 49672901153) green; its build **4 min 29 s** (was 27½ min),
  the whole job **9 min 18 s** (was ~31 min). AC6 met. ([SP-288] closed on the same run.)
- **2026-12-15** — ✅ **Closed** (user, 2026-12-15: *"Close SP-289"*). T-0877–T-0881 ✅ Verified, archived to `Tasks/Verified/`. CI green: Linux App at `69428b90` (run 49672901153), Apple at `342db8cb`, ScriviCore at `7d3c00be`. LA10 waits for S6b ([SP-290]).

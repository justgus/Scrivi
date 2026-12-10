---
sprint: SP-271
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-08
---

# SP-271 — `[Cross]` [EP-064] S5: the Reader and reading state

**Status:** ✅ **CLOSED** 2026-12-08 (user, 2026-12-08: *"Close SP-271"*). Active 2026-12-08 (user, 2026-12-08: *"Implement SP-271"*). Planned 2026-12-08 (user, 2026-12-08: *"We are working EP-064 and just closed SP-0270.  Next is planning for S5.  Please begin."*) — ✅ Q1–Q14 ruled as recommended (user, 2026-12-08: *"As recommended"*)
**Epic:** [EP-064] → [`../Epics/Epic-EP-064.md`](../Epics/Closed/Epic-EP-064.md) — S5 of eight (Epic Q1): **A8** (the Reader) and **A9**
(reading state).
**Carries:** [T-0816] reading state and *open* in the core · [T-0817] the Reader for PDF and the readable formats, its windows and
its two modes · [T-0818] the EPUB Reader · [T-0819] the Arcade's side: the ribbon, Read / Resume / Restart / Mark as Read, Open for
Reference, *Last Accessed*.
**Authority:** Revision 0.4 — Architecture §5.3 (H05–H06: *"Reading progress primary ribbon at top … unread no ribbon … Clicking ribbon
resumes; double opens saved reading position or beginning if unread; contextual restart"*; *"Reading updates saved reading position;
Reference preserves it; Continue Reading from Here explicitly promotes"*; *"Do not conflate edition-specific positions"*); Interaction §4
(the Reader line); Acceptance AC-A08, AC-A10, AC-A11 (its opening and refusing half; marks are S6); Decision Register 06, O-06 (the
completed ribbon is P); Tunables TU-21 (ribbon dimensions, typography and magnification bounds). Epic I-Q8, I-Q9, I-Q5, I-Q10 (the
locator family), Q2 (iPad and iPhone), Q5 (the Hall's reader unchanged). SP-268 Q13 (*Last Accessed* waits for this Sprint), SP-270
Q11 (Open is disabled for a missing document). R1 (additive `scrivi_*`), R3 (reading state is literary state, in the World;
typography and window frames are presentation, on the device), R4.
**Size:** L — two additive endpoints on the existing EPUB parser; three Reader hosts (one new: WebKit), one ribbon, the windows.
⚠️ The largest of the Epic's Sprints so far; Q1 offers the split.

## What reading the code found (2026-12-08, `main` at `72eb40d`)

1. **A paginated reader already exists, but it is the Hall's.** `EditionReaderView`, `ReaderPages`, `ReaderPager` and `PagedReader`
   (`HallView.swift:980–1440`) lay out an attributed text once and cut it into pages, Mac and iOS, off the main thread. It is tied to
   an `Edition`: its place is kept in `UserDefaults` under `scrivi.hall.readerPlace.v2.<editionID>` (`HallModel.swift:546–554`), on
   the device — right for the Hall (SP-262), wrong for the Arcade (I-Q9: the state is in the World).
2. **The Mac's reader windows are AppKit, one per edition.** `EditionReaderWindows` (`HallView.swift:1298`) keeps a dictionary of
   `NSWindow`s and reuses one when the edition is read again, with a frame autosave name. iOS presents it as a sheet / full-screen
   cover with *Done* (`HallView.swift:84–86`), swipe-to-dismiss off.
3. **The core already opens an EPUB.** `ArcadeDocuments.cpp:196–206` finds the OPF through `container.xml` and reads its metadata and
   manifest with pugixml from the zip, and `packagePath` resolves an `href` safely. It does **not** read the **spine** (the reading
   order), and nothing unpacks a book for display.
4. **Every work already knows what it is.** `format`, `protected`, `textFormat`, `originalPath` / `textPath` (absent when
   `document == "missing"`) are on `CollectedWork` (`ScriviEngine.swift:3345`). A readable format (Markdown, text, `.docx`,
   `.scriv`) already has `text.md`.
5. **There is no reading state anywhere.** No field, file or endpoint in the core; the Arcade's double-click opens Get Info…, with
   *"the Reader is S5"* (`ArcadeView.swift:453`); Get Info… says *"Protected — Inkwyn can keep it but not open it."* (`:759`, `:911`).
6. **WebKit and PDFKit are both linked.** `ManuscriptPDF.swift` uses `WKWebView` (to print) and PDFKit. No `PDFView` is shown anywhere yet.
7. **Organize… left *Last Accessed* out** until reading state exists (SP-268 Q13).

## Questions — ✅ Q1–Q14 as recommended (user, 2026-12-08: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint, how many Tasks.** | **One**, four Tasks: the core (T-0816) with its bindings and interop tests; the Reader shell, PDF and the readable formats (T-0817); EPUB (T-0818); the Arcade's side (T-0819). *Alternative:* split EPUB into its own Sprint (S5a without it, S5b with it), since it is the one new rendering engine and the riskiest part. I recommend one, because T-0818 is the only Task that depends on WebKit and the others do not wait on it. |
| **Q2** | **What reading state is** (I-Q9). | Per `collected` work: `{position (Q3), fraction 0…1, status: unread \| reading \| read, lastOpenedAt}`. **Unread** = never opened in Reading mode, or marked unread. **Read** = marked read, or the last page reached in Reading mode. One state per work, so every appearance of it (each Collection, standing alone) shows the same. Positions are never carried between different works, even of the same book (*"do not conflate edition-specific positions"*). |
| **Q3** | **The position, by format** (I-Q10's family). | A **locator** the reader can return to exactly: **PDF** `{page}` (0-based); **readable** `{offset}` (a character offset in `text.md`, as the Hall's reader keeps); **EPUB** `{href, progression}` (the spine item and the fraction through it, the Readium locator's shape). `fraction` is the whole-book figure the ribbon shows. *Alternative:* an EPUB CFI now; I recommend leaving CFIs to S6, where marks need character-exact positions, and a page-exact resume does not. The locator is a JSON object, so S6 can add `cfi` without changing the contract. |
| **Q4** | **Where it is stored** (I-Q5, R3, I-Q7). | In the Arcade World, **`reading/<collectedID>.json`**, beside `collected/` but not in it, so a page turn never rewrites the work's object, and Collection export (which copies `collected/`) leaves it out by construction. **No History**: a page turn is not an edit; History is for what the writer authors. Removing a work removes its reading state; restoring it (Undo) brings it back. |
| **Q5** | **The core calls** (R1). | `scrivi_arcade_open(appSupportRoot, collectedID)` → what the Reader needs: `{kind: pdf \| readable \| epub \| external, path, reading}`, plus for EPUB `{root (an unpacked folder), spine:[{href, bytes}], layout: reflowable \| fixed}`; refused `protected`, `missing`, `notFound`. `scrivi_arcade_set_reading(appSupportRoot, collectedID, {position?, fraction?, status?})` → the new state. `scrivi_arcade_list` and `scrivi_arcade_get` gain `reading` on each work. |
| **Q6** | **Unpacking an EPUB** (finding 3). | The core unpacks it once to **`<Arcade World>/.scrivi-cache/epub/<collectedID>-<sha256 prefix>/`**, with the archive's safe-entry rule (no path leaves the folder), and reuses it while the digest matches. The original is never altered (H06). The cache is rebuildable and never exported. |
| **Q7** | **What a book may do in the Reader** (a trust boundary). | **Nothing on its own.** EPUB pages are shown with **their scripts off** (`allowsContentJavaScript = false`); only the Reader's own injected script runs (pagination, position, search). **No network**: a content rule blocks every non-`file:` load, so a book cannot call out. Reading access is limited to that book's cache folder. Links inside the book move within it; an external link opens in the browser only when the writer clicks it. |
| **Q8** | **The three hosts** (I-Q8, C-03). | **PDF:** PDFKit's `PDFView`, single page, paged, with its own zoom and find. **Readable:** the existing `ReaderPages` / `PagedReader`, freed from `Edition` (it takes the text and a place to keep, so the Hall's reader is unchanged, Epic Q5). **EPUB reflowable:** `WKWebView`, paginated with CSS columns one viewport wide, the book's own CSS kept. **EPUB fixed layout** (`rendition:layout pre-paginated`): one page at a time at its own size, scaled to fit, **never reflowed** (C-03). **Everything else** (`external`): not opened inside Inkwyn — *Open in <app>* hands it to the system (`NSWorkspace` / Quick Look on iOS). |
| **Q9** | **Search, magnification, typography** (H06 *"where format permits"*). | **Search** (⌘F) in all three: PDFKit's find; a text find in the readable reader; an injected find across the EPUB's spine, returning to the match's page; ⌘G / ⇧⌘G step. **Magnification:** PDF zoom (⌘+ / ⌘− / fit); reflowable text size in five steps (TU-21). **Typography:** for the readable formats and reflowable EPUB only, the text size and the app's light/dark (the book's own fonts kept); none for PDF or fixed layout. Typography is **per device and per format**, not per work (R3: presentation). |
| **Q10** | **Reading and Reference** (AC-A10). | Two modes, shown in the Reader's toolbar. **Reading** (the default from *Read* / double-click) writes the position as pages turn (debounced, and on close). **Reference** (from *Open for Reference*) starts at the saved place, never writes it, and its toolbar offers **Continue Reading from Here**, which writes this place once and turns the window into Reading. A window can switch Reading → Reference at any time; Reference → Reading only through Continue Reading from Here (so the place is never moved by accident). |
| **Q11** | **Windows** (I-Q8, AC-A10's *"two occurrences"*). | **Mac:** one **Reading** window per work, reused when read again (as `EditionReaderWindows`); **Reference** windows are extra, one per *Open for Reference*, so a work can be read in one and consulted in another, side by side. Titled with the work's title, subtitled *Reading* / *Reference*; frames kept on the device. **iPad and iPhone:** a full-screen Reader, one at a time, with *Done* (as the Hall's). *Alternative:* iPad multiple scenes now; I recommend it as a follow-up Task, filed at the close, since the app has no scene-based window plumbing on iOS (finding 2) and the spec asks for windows only *"where platform permits"*. |
| **Q12** | **The ribbon** (AC-A08; O-06 P). | A thin band across the **top** of the cover, filled to `fraction`, in the Weave's accent; **unread: none**; **read: the band full, with a small check** (the completed treatment is P, ruled in the live pass). On every appearance of the work, Arcade and arch alike. Clicking the ribbon **resumes** (opens Reading at the saved place). VoiceOver: *"<title>, 40 % read"* / *"read"* / nothing when unread. Ribbon dimensions are TU-21. |
| **Q13** | **The commands** (H05). | **Double-click / Return:** Read — the saved place, or the beginning if unread. **The work's menu:** *Read* (or *Resume* when started), *Open for Reference*, *Restart* (from the beginning, status *reading*; one confirm-free step, as the place is not authored), *Mark as Read* / *Mark as Unread* (Unread clears the place), *Open in <app>* (for `external` and, as an escape, every format). Multiple selection: Mark as Read / Unread follows it (SP-270's rule), Read opens the clicked work only. A **missing** document disables Read and Reference (SP-270 Q11); a **protected** one opens a sheet: *"<title> is protected by its publisher (DRM). Inkwyn can keep it, but cannot open it."* with **Open in <app>** and OK. Get Info…'s protected line stays. |
| **Q14** | **Last Accessed** (SP-268 Q13). | Added to Organize… now: `lastOpenedAt`, from **any** opening, Reading or Reference (it is *accessed*, not *read*); never opened sorts last ascending. Computed in the core with the other orders. One Undo, as any Organize…. |

## Endpoints (additive, R1)

- `scrivi_arcade_open(appSupportRoot, collectedID)` → `{kind: pdf | readable | epub | external, path, reading, epub?: {root, spine:
  [{href, bytes}], layout: reflowable | fixed}}`; stamps `lastOpenedAt`. Refused `protected`, `missing`, `notFound`; an EPUB that
  will not unpack is `unreadable`, with nothing left in the cache.
- `scrivi_arcade_set_reading(appSupportRoot, collectedID, optionsJSON {position?, fraction?, status?})` → `{reading}`. `status:
  "unread"` clears `position` and `fraction`. Refused `notFound`.
- `scrivi_arcade_list` / `scrivi_arcade_get`: each work gains `reading: {position?, fraction?, status, lastOpenedAt?}` (absent = unread,
  never opened). `scrivi_arcade_arrange`'s Organize… order gains `lastAccessed`.

## Acceptance criteria

- **AC1** — The core: reading state per work in `reading/<id>.json`, shared by every appearance; set, cleared by *unread*, removed
  and restored with its work; never in a Collection package; `open` for each kind, its three refusals and `unreadable`; the EPUB
  spine in reading order, fixed layout recognised, the cache safe (an escaping entry is refused) and reused; Organize… by Last
  Accessed; core tests (T-0816).
- **AC2** — The Reader for PDF and the readable formats on the Mac, iPad and iPhone: it opens at the saved place (or the beginning),
  search, magnification and (readable) typography; Reading writes the place, Reference never does, Continue Reading from Here writes
  it once; the Mac's windows as Q11; the Hall's reader unchanged; interop tests for both endpoints (T-0817).
- **AC3** — The EPUB Reader: reflowable paginated with the book's CSS, fixed layout never reflowed, the place kept as Q3, search across
  the book, text size; the book's scripts never run and nothing loads from the network (T-0818).
- **AC4** — The Arcade: the ribbon (none / partial / read), click to resume, the commands of Q13 including multiple selection, the
  protected sheet, Open disabled for a missing document, Organize… by Last Accessed, VoiceOver for the ribbon and the commands
  (T-0819).
- **AC5** — The live pass on the Mac, iPad and iPhone; CI green (A15).

## Not in this Sprint

Marks of any kind, side tabs, citations and the core's clustering (S6); EPUB CFIs (S6, Q3); iPad multiple scenes (Q11, a follow-up);
the Hall's reader adopting this one (Epic Q5, a Task filed when this is verified); reading state across devices (O-12); audio or
media overlays in an EPUB; annotating the PDF itself (the original is never altered); a Reader for Google Docs or DRM (C-03); the Linux
Arcade (R4); visionOS.

## Build order

1. [T-0816] `arcade/ArcadeReading.{hpp,cpp}` (in `Inkwyn.xcodeproj` and CMake): `reading/<id>.json`, the spine and layout read beside
   `ArcadeDocuments`' OPF parsing, the cache unpack on `ProjectArchive::safeEntryName`; `scrivi_arcade_open`,
   `scrivi_arcade_set_reading`, `reading` on list / get, *lastAccessed* in arrange; core tests; `ScriviEngine` bindings, visionOS
   stubs, interop tests.
2. [T-0817] `ArcadeReaderView` (new file): the toolbar (mode, search, size), the PDF host, the readable host on `ReaderPages` (its
   place made a closure so the Hall keeps its `UserDefaults` key); `ArcadeReaderWindows` on the Mac; the full-screen cover on iOS.
3. [T-0818] the EPUB host (new file): `WKWebView` with content scripts off, the content rule, CSS columns, the injected pager, the
   locator, search, text size; fixed layout.
4. [T-0819] `ArcadeView`: the ribbon, double-click / Return, the menu, the protected sheet, Organize…'s Last Accessed; `ArcadeModel`
   reading calls. Then the live pass.

## Live pass (Mac, then iPad and iPhone) — to run

1. A Collection with an unread EPUB (reflowable), a fixed-layout EPUB, a PDF, a `.docx`, a protected EPUB, an image, and a work whose
   document is missing. No cover shows a ribbon.
2. Double-click the EPUB: it opens at its first page in a window titled with the work, *Reading*. Turn twenty pages. Close it: the
   cover's ribbon shows its progress, in every arch the work appears in.
3. Click the ribbon: it opens where it was left. ⌘F a word known to be later in the book: it goes there; ⌘G steps on. Text size up
   and down: the page reflows, the place is kept.
4. **Open for Reference** on the same work while its Reading window is open (Mac): a second window, *Reference*. Turn far ahead in it
   and close it: the ribbon has not moved. Open for Reference again, turn ahead, **Continue Reading from Here**: the ribbon moves to
   there and the window says *Reading*.
5. The fixed-layout EPUB: pages at their own proportions, scaled to fit, never reflowed; text size is not offered.
6. The PDF: opens, pages, zooms, finds; its ribbon after closing. Read it to the last page: the ribbon shows *read*.
7. The `.docx`: opens in the paged reader at the saved place; text size works. The Hall's reader on an edition still keeps its own place.
8. **Mark as Unread** on the read PDF: the ribbon goes; Read opens at the beginning. **Restart** on the EPUB: it opens at the start and
   the ribbon follows from there. ⌘-click three works, **Mark as Read**: all three show *read*.
9. The protected EPUB: Read shows the protected sheet; *Open in <app>* hands it to the system. The image: Read opens it in the
   system's viewer. The missing work: Read and Open for Reference are disabled.
10. Organize… by **Last Accessed**, descending: the works just opened come first; never opened last. ⌘Z restores the order.
11. Export the Collection with *Include documents* and import it as copies: the copies show **no** ribbon.
12. VoiceOver on a cover: *"<title>, 40 % read"*; on a read one, *"read"*; on an unread one, the title alone.

## Progress

- 2026-12-08 — Planned (user, 2026-12-08: *"We are working EP-064 and just closed SP-0270.  Next is planning for S5.  Please begin."*). IDs from `next-id.py`:
  SP-271, T-0816–T-0819. Q1–Q14 to rule.
- 2026-12-08 — ✅ Q1–Q14 ruled as recommended (user, 2026-12-08: *"As recommended"*): one Sprint, four Tasks; reading state in `reading/<id>.json`, no History; EPUB positions `{href, progression}`, CFIs in S6; book scripts off, no network; one Reading window per work plus Reference windows on the Mac, full screen on iPad and iPhone; the ribbon's completed look is P.
- 2026-12-08 — 🟡 Activated (user, 2026-12-08: *"Implement SP-271"*); T-0816–T-0819 in Task-active.
- 2026-12-08 — Built. T-0816–T-0819 → 🟠 Implemented - Not Verified. ctest **990/990** (new: three `[arcade]` cases — open for each kind
  with the EPUB spine, cache and refusals; reading state set / shared / cleared / through remove and restore / never exported; Organize…
  by Last Accessed); Mac interop **447/447** (new: `ArcadeReaderInteropTests` ×4, among them the real EPUB controller over an unpacked
  book: ✅ **the book's own `<script>` does not run and the Reader's does** — the open risk named at planning — the chapter pages, Find…
  crosses chapters); iOS **41/41**; iOS and visionOS build; no warnings; `scripts/check-*.sh` pass. ⚠️ One Mac run had 2 issues, both
  in the known T-0739 Weave flake; the two full runs after it were clean. ⚠️ **Nothing seen on screen**: the Reader windows, the
  toolbar, the ribbon and the EPUB's pages are the live pass's.
  - Core: `ArcadeDocuments.{hpp,cpp}` (`readEpubSpine`, `unpackEpub` on `ProjectArchive::safeEntryName`); `scrivi_c_api.cpp`
    (`scrivi_arcade_open`, `scrivi_arcade_set_reading`, `reading/<id>.json`, `reading` on every work, remove / restore carry it);
    `ArcadeArrangement` (`accessed`); `scrivi.h`.
  - App: `ArcadeReaderView.swift` and `ArcadeEpubReader.swift` (new, in `Inkwyn.xcodeproj` for all three app targets);
    `ReaderPager` keeps its place through a closure (the Hall's `UserDefaults` key and behaviour unchanged); `ArcadeModel` and
    `ArcadeView` (the ribbon, the commands, the protected alert, Quick Look and the full-screen Reader on iPad and iPhone).
  - **Deviations** — ✅ D1 and D2 accepted (user, 2026-12-08: *"Accept both"*):
    - **D1 — no `ArcadeReading.{hpp,cpp}`.** The build order named a new core file; the spine and unpack went into
      `ArcadeDocuments` beside the OPF parsing they share, and the two endpoints into `scrivi_c_api.cpp` with every other Arcade
      endpoint. No new core file, so none in the Xcode project or CMake.
    - **D2 — a Collection's Last Accessed is its most recently opened work**, not its first work's (the rule every other Organize…
      key follows, SP-268 Q13). A first member's date would put a Collection just read from at the back. Organize…'s footer says so.
  - **Readings to confirm in the live pass** (built as ruled, the details not ruled):
    - Opening in Reading mode starts the reading at once (status *reading*), even without a page turned; a one-page PDF is then
      *read* on opening (its last page is reached).
    - Mark as Read sets the fraction to 1 and keeps no place, so Read then opens at the beginning; Resume / Restart appear only once
      there is a place.
    - Find… in the readable formats goes to the match's page but does not highlight it (the paged reader draws glyphs, not a
      selection); PDF and EPUB select the match.
    - The PDF's magnification is five steps from 0.75× to 3× the fitted page (⌘− / ⌘=); the text sizes 80–130 %.
    - On the Mac the EPUB turns pages by the keys, a trackpad swipe or the wheel, as the Hall's reader does — no click zones; on iPad
      and iPhone a swipe, a tap at either side, or a keyboard.
    - The protected message is an alert with *Open in <app>* (Mac) / *Quick Look* (iOS) and OK, not a sheet.
- 2026-12-08 — ✅ D1 and D2 accepted (user, 2026-12-08: *"Accept both"*). The live pass next.
- 2026-12-08 — ✅ **Live pass steps 1–12 pass on Mac, iPad and iPhone** (user, 2026-12-08: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone.  I have a finding though.  First, the cover artwork is distorted for any reader that is not in the same aspect ratio as the original cover art.  I have verified this on ePub.  PDF and docx seem to be ok.  Now, when the reader is wider than it is tall (i.e. in a landscape orientation on the iPad or iPhone, or resized on the Mac, or in full screen on the Mac), the text becomes a bit difficult for the eyes to track.  Therefore I propose that the reader, when it detects this condition, shift to a two column layout."*). Two findings, fixed:
  **I-0399** (an EPUB's SVG cover told not to keep its proportions stretched to the page) and **I-0400** (two columns when the
  Reader is wider than tall — EPUB, Markdown and `.docx`, and the Hall's reader, which shares the pager). Mac and iOS build,
  `scripts/check-*.sh` pass. Tests run once the app was quit (user, 2026-12-08: *"Quit it, run tests"*): Mac interop **447/447**
  (the two reader suites, 28 tests, first).
- 2026-12-08 — ✅ **I-0399 and I-0400 Verified** on Mac, iPad and iPhone (user, 2026-12-08: *"Both fixes pass on Mac, iPad and iPhone"*). Ready to close on the user's word.
- 2026-12-08 — ✅ **Closed** (user, 2026-12-08: *"Close SP-271"*). T-0816–T-0819 and I-0399, I-0400 ✅ Verified. ⚠️ Linux not built (another Epic), CI not checked, nothing committed at the close.

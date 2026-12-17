---
sprint: SP-288
epic: EP-069
status: Closed
platform: Cross
created: 2026-12-15
---

# SP-288 — `[Cross]` [EP-069] S5: the Reader and reading state

**Status:** ✅ **CLOSED** 2026-12-15 (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*); live pass steps 1–11 (user, 2026-12-15: *"Live Pass Steps 1-11 passed."*); Linux App CI green at `69428b90` (run 49672901153, the Reader smoke on Qt 6.4 included). Active 2026-12-15 (user, 2026-12-15: *"Installed; activate"*). Planned 2026-12-15 (user, 2026-12-15: *"Plan S5"*). ✅ **Q1–Q9 ruled as recommended** (user, 2026-12-15: *"As recommended"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S5 of seven (Epic Q9). Closes **LA8** and **LA9**; feeds LA15.
**Carries:** [T-0873] the Reader's script shared, the Mac adopting it · [T-0874] the Reader window, PDF and the readable formats,
Reading and Reference · [T-0875] the EPUB Reader in Qt WebEngine · [T-0876] the Arcade's side: the ribbon and the commands. Found in its testing: [I-0415] (a stale AT-SPI smoke).
**Reference:** the finished Mac Reader as [SP-271] left it (rulings Q1–Q14, D1–D2, [I-0399], [I-0400]):
`Inkwyn/Views/ArcadeReaderView.swift` (654 lines), `Inkwyn/Views/ArcadeEpubReader.swift` (681), `Inkwyn/App/ArcadeModel.swift:540–615`,
`Inkwyn/Views/ArcadeView.swift:564–600` (the ribbon), `:689–695` (the commands). Epic Q2 (Qt PDF), **Q3 (Qt WebEngine running the
Mac's own script, after a spike on `scrivi-vm`)**, Q5 (each Reader its own window).
**Size:** L — no core change; a new dependency (WebEngine), a shared script the Mac adopts, three Reader hosts, the Arcade's side.

---

## What reading the code found (2026-12-15, `main` at `1c3d1d26`)

1. **The core is finished and Linux already binds it.** `scrivi_arcade_open` and `scrivi_arcade_set_reading` (SP-271) are bound in
   `ScriviBridge.cpp:2466–2472` and exercised by `arcade_bridge_smoke.cpp:108–113`; every work from list / get carries `reading`.
   Organize…'s **Last Accessed** is already on Linux (`ArcadeArrange.cpp:93`, `:984`), from S2. **No core change.**
2. **The Linux Arcade opens nothing yet.** It has no double-click or Return action on a cover; the cover's menu offers Get Info…
   (`ArcadeSurface.cpp:855`) and the arrangement commands; no ribbon is drawn. Get Info… already says *"Protected — Inkwyn keeps it
   but cannot open it."* (`ArcadeInfo.cpp:242`).
3. **The Mac's reading rules are small and portable** (`ArcadeReaderView.swift:15–157`): Reading writes the place 600 ms after the
   pages settle and on close; the last page reached in Reading makes the work *read*; Reference never writes; Continue Reading from
   Here writes once and turns the window into Reading. A PDF's fraction is `page ÷ (pages − 1)` (`:546–551`). The text size or zoom
   is one of five steps, kept per format on the device (`:77`).
4. **The Mac's EPUB script is inline Swift** (`ArcadeEpubReader.swift:322–504`, 180 lines of JavaScript): pagination with CSS columns,
   fixed layout scaled to fit, the place, find, the [I-0399] and [I-0400] fixes, and S6's mark drawing. **Its only tie to WebKit is
   one `postMessage`** (`:464`, the selection, which is S6's). The repo already shares a resource folder between Xcode and CMake:
   `Resources/` (the fonts, `platforms/linux/CMakeLists.txt:30`).
5. **The spike's facts so far** (Epic Q2, Q3). `scrivi-vm` (Ubuntu 26.04.1, aarch64) has `qt6-pdf-dev` 6.10.2 installed, with
   `libqt6pdfwidgets6`; **`qt6-webengine-dev` 6.10.2 is available there but not installed.** CI runs `ubuntu-24.04` (Qt 6.4) and
   already installs `qt6-pdf-dev` (`scrivi-linux-ci.yml:70`), but not WebEngine. ⚠️ **Not yet tried:** WebEngine drawing a book on
   the VM under RDP, and in the smokes' offscreen platform.
6. ⚠️ **A readable work's offset means different things on the two platforms.** The Mac counts characters of the text it draws,
   with Markdown's markers **removed** (`EditionReaderText.attributed`, `HallView.swift:1050`). Linux's reader (the Hall's
   `HallReader`, SP-276) draws `text.md` in the manuscript's presenter with the markers **hidden but present**, so its positions
   are `text.md`'s. Reading state never leaves the device (a Collection package leaves `reading/` out, SP-271 Q4; O-12), so S5 is
   not affected. S6's marks are (LA10: *"a mark made on the Mac lands on the same words on Linux"*).
7. **The Linux Hall's reader is a scroll, not pages** (`HallReader.hpp:11–15`): a `QPlainTextEdit` in the edition's typography, its
   place the character at the top, kept in `QSettings`. The Mac's Arcade reader pages, in two columns when wider than tall ([I-0400]).

## Questions — ✅ ruled as recommended (user, 2026-12-15: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint, how many Tasks.** | **One Sprint, four Tasks**, as the Mac's SP-271: [T-0873] the shared script, the Mac adopting it; [T-0874] the Reader window, PDF and the readable formats, the two modes; [T-0875] the EPUB Reader; [T-0876] the Arcade's side. **The spike (Q2) comes first and gates T-0873 and T-0875 only**: if it fails, those two stop and come back to you with the alternatives, and T-0874 and T-0876 go on (an EPUB then opens in another app). *Alternative:* EPUB in its own Sprint (S5b). |
| **Q2** | **The spike** (Epic Q3, finding 5). | Before any Reader code, on `scrivi-vm`: **you install `qt6-webengine-dev`** (it needs `sudo`), then a throwaway program in the scratch folder, never committed, shows an unpacked EPUB chapter from its `file:` path. It passes if: **(a)** it draws under RDP; **(b)** it draws under `QT_QPA_PLATFORM=offscreen`, or failing that under `xvfb-run`; **(c)** the book's own `<script>` does not run while ours does; **(d)** a request to `http:` is refused. I record the results here. CI then adds `qt6-webengine-dev` to its apt line (Ubuntu 24.04 has it at Qt 6.4.2, to be confirmed by CI's first run) and `xvfb` where the smoke needs it. |
| **Q3** | **The shared script** (Epic Q3, finding 4). | **`Resources/Reader/inkwyn-reader.js`**, the Mac's script moved there whole, S6's mark functions included (Linux uses them in S6). The one `postMessage` goes through `inkwyn.post(body)`, which each host defines: WebKit's message handler on the Mac; on Linux nothing until S6. The Mac loads it from its bundle (the file added to `Inkwyn.xcodeproj`'s three app targets, as the fonts are); Linux from a Qt resource. The Mac's interop tests stay as they are and pass, the EPUB ones among them; one Mac live-pass step reads an EPUB. |
| **Q4** | **What a book may do** (the trust boundary, the Mac's SP-271 Q7). | **Nothing on its own.** `JavascriptEnabled` off, which in Qt WebEngine stops the page's scripts only; ours runs in its own world (`QWebEngineScript::ApplicationWorld`). An off-the-record profile; a **request interceptor refuses everything but `file:` inside that book's unpacked folder**, with `data:` and `blob:`; remote access from local content off; no plugins. Links move within the book; an outside link opens in the browser only when the writer clicks it. If the profile cannot be set up, the Reader says *"This book cannot be shown safely on this device."*, as the Mac's does. |
| **Q5** | **The PDF host** (Epic Q2). | **Qt PDF's `QPdfView`**, one page at a time, as the Mac's: zoom in the Mac's five steps (0.75× to 3× of the page fitted to the window; Ctrl+= / Ctrl+−); Find… (Ctrl+F, Ctrl+G / Ctrl+Shift+G) through `QPdfSearchModel`, going to the match's page, and marking it where this Qt can (to check in the spike: CI's Qt 6.4 may only go to the page). The place is `{page}`, the fraction `page ÷ (pages − 1)`, the last page *read*. Links `PdfWidgets` to the app. |
| **Q6** | **The readable formats** (Markdown, text, `.docx`, `.scriv`; finding 6, 7). | **The Linux Hall's reader view, reused**: `text.md` in the manuscript's presenter, scrolling, the text size in five steps (80–130 %), Find… as the Hall's. The place is `{offset}` in **Linux's own positions**, the fraction the offset over the length, the end reached *read*. Finding 6's mismatch goes into **S6's planning**, where marks must land on the same words; S5 does not try to match the Mac's count. *Alternative:* pages, as the Mac's; I recommend the scroll, since the Linux Hall reads that way and both are Linux's readers. |
| **Q7** | **Reading and Reference, and the windows** (Epic Q5, the Mac's Q10, Q11). | As the Mac's: **one Reading window per work**, brought forward when it is read again; a **Reference window** for each *Open for Reference*, so a work can be read in one and consulted in another. Each window is titled *"<title> — Reading"* or *"— Reference"*, and its size and place are kept in `QSettings`. Its toolbar holds the mode, *Continue Reading from Here* (Reference only), Find… and the size or zoom. The place is written 600 ms after the pages settle and on close. Reading → Reference is allowed any time; Reference → Reading only through Continue Reading from Here. |
| **Q8** | **The Arcade's side** (the Mac's Q12, Q13; finding 2). | **The ribbon:** a thin band across the cover's top, in the Weave's accent, filled to the fraction; none when unread; full, with a small check, when read. A click on it resumes. AT-SPI hears *"<title>, 40 % read"* or *", read"*. **The commands:** double-click or Return reads (from the saved place, or from the start if unread). The work's menu gains *Read* (*Resume* once started), *Open for Reference*, *Restart* (once started), *Mark as Read* / *Mark as Unread* (for the whole selection, as SP-270's rule), and *Open in Another App* (the desktop's default, through `QDesktopServices`). A missing document disables Read and Reference. Read on a protected work shows *"Protected — Inkwyn keeps it but cannot open it."* with *Open in Another App* and OK. Any other format (an image, say) opens in another app. |
| **Q9** | **Tests and verification.** | `arcade_smoke` §16 in the real Landing window: the commands and their enabling, the ribbon's three states and AT-SPI names, reading state through a PDF and a `.md` (Reading writes, Reference does not, Continue Reading from Here, the last page *read*, Mark as Read / Unread on a selection, Restart), protected and missing. A **new `arcade_reader_smoke`** for the EPUB host: the book's script does not run and ours does, an `http:` request refused, pages and the place, Find… across chapters, fixed layout not reflowed. The Mac's interop suite green on the shared script. A **live pass on `scrivi-vm`**, plus one EPUB step on the Mac. CI green. |

## Acceptance criteria

- [x] **AC1** — [T-0873] the spike passed and recorded (Q2); `Resources/Reader/inkwyn-reader.js` the one script, the Mac loading it, its
      interop suite green, its EPUB reading unchanged (Q3).
- [x] **AC2** — [T-0874] the Reader window for PDF and the readable formats: the saved place or the beginning, Find…, zoom / text size;
      Reading writes, Reference never, Continue Reading from Here once; the windows as Q7 (LA8, LA9).
- [x] **AC3** — [T-0875] the EPUB Reader: reflowable paged with the book's CSS, two columns when wider than tall, fixed layout never
      reflowed, the place as `{href, progression}`, Find… across the book, text size; the book's scripts never run and nothing loads
      from outside its folder (Q4) (LA8).
- [x] **AC4** — [T-0876] the Arcade: the ribbon, a click on it resuming, double-click / Return, the menu of Q8 with the selection, the
      protected message, a missing document's commands disabled, AT-SPI's names (LA9).
- [x] **AC5** — Q9's tests; all Linux smokes green on `scrivi-vm`; the live pass on `scrivi-vm` and the Mac's EPUB step; CI green (LA15).

## Not in this Sprint

Marks of any kind and side tabs (S6), and with them finding 6's offsets; links inside a PDF; the Linux Hall's reader changing (it is
reused, not changed); reading state across devices (O-12); iPad and iPhone changes (none: they load the same script); audio in an
EPUB; [EP-056]'s packaging.

## Build order

0. **The spike** (Q2), on `scrivi-vm`, after you install `qt6-webengine-dev`. Results recorded here before step 1.
1. [T-0873] `Resources/Reader/inkwyn-reader.js`; `ArcadeEpubReader.swift` loads it; `Inkwyn.xcodeproj`; the Mac's interop suite.
2. [T-0874] `platforms/linux/src/ArcadeReader.{hpp,cpp}` (new): the window, its toolbar and modes, the session's rules, the PDF host,
   the readable host on the Hall reader's view.
3. [T-0875] `platforms/linux/src/ArcadeEpub.{hpp,cpp}` (new): the WebEngine host, the profile and interceptor, the script, the pager,
   find, text size; `Qt6::WebEngineWidgets` in CMake; CI's apt line.
4. [T-0876] `ArcadeSurface`: the ribbon, double-click / Return, the menu; `arcade_smoke` §16, `arcade_reader_smoke`; all smokes on
   `scrivi-vm`. Then the live pass, after your push.

## Progress log

- **2026-12-15** — 🔵 Planned (user, 2026-12-15: *"Plan S5"*). IDs from `next-id.py`: SP-288, T-0873–T-0876. Q1–Q9 to rule.
- **2026-12-15** — ✅ Q1–Q9 ruled as recommended (user, 2026-12-15: *"As recommended"*). Still 🔵 Planning. The spike (Q2) waits on `qt6-webengine-dev` installed on `scrivi-vm`.
- **2026-12-15** — 🟡 Activated (user, 2026-12-15: *"Installed; activate"*). `qt6-webengine-dev` 6.10.2 on `scrivi-vm`. The spike first.
- **2026-12-15** — ✅ **The spike passes (Q2)**, on `scrivi-vm` with Qt WebEngine 6.10.2 (a throwaway program in the scratch folder,
  not committed: an unpacked chapter with its own `<script>` and two `<img>` from `http:` / `https:`):
  - **(a) the desktop session** (the one RDP shows): it draws under Xwayland (`DISPLAY=:0`) and native Wayland, the page's text
    readable in a capture. Seeing it over RDP itself is the live pass's.
  - **(b) headless:** it draws under `QT_QPA_PLATFORM=offscreen` (software GL; Qt logs GPU warnings, harmless) and under `xvfb-run`.
  - **(c) scripts:** with `JavascriptEnabled` off, the book's `<script>` did not run, the page's own world evaluates nothing, and our
    script in `ApplicationWorld` ran and answered.
  - **(d) network:** nothing reached the web (the VM itself can: `curl` got 200). Two layers each hold alone:
    `LocalContentCanAccessRemoteUrls` off stops the requests before they are made; with it on, the interceptor blocked both.
  - The profile with no storage name is off the record. ⚠️ CI's Qt 6.4 is untried until CI's first run with WebEngine.
- **2026-12-15** — 🟠 **T-0873–T-0876 Implemented - Not Verified.** New: `Resources/Reader/inkwyn-reader.js` (the Mac's script,
  shared), `platforms/linux/src/ArcadeReader.{hpp,cpp}`, `ArcadeEpub.{hpp,cpp}`, `tests/arcade_reader_smoke.{cpp,sh}`. Changed: the
  Mac's `ArcadeEpubReader.swift` and `Inkwyn.xcodeproj` (the `Reader` folder in all three app targets); `ArcadeSurface`; CMake
  (`PdfWidgets`, `WebEngineWidgets`, the script in every Arcade target, the new smoke); `main.cpp`; CI (`qt6-webengine-dev`, the new
  step). Green on `scrivi-vm`: the build, ctest **1,019/1,019**, **57 Linux smokes** (`arcade_smoke` §16 and the new
  `arcade_reader_smoke`, three runs each), `keep_atspi`. The Mac, iOS and visionOS apps build. The Mac's interop suite
  (user: *"Quit it, run tests"*): `ArcadeReaderInteropTests` 5/5, the real EPUB in WebKit with the script from the bundle; the whole
  suite **466/468** — the 2 are T-0739's Weave test (`weaveAnswersTheHand`), the flake under load [SP-279] recorded: `KeepShellTests`
  alone passes 55/55, twice. ⚠️ **Not run:** CI. **`accessibility_atspi`** failed (*"character count 174 = the page's 160"*), on your
  committed `1c3d1d26` build too: the test's expected page was stale since [SP-184] Q4 — **[I-0415]**, fixed in its own session
  (`accessibility_atspi.py:17`, test only), now `atspi-ok`. Nothing seen on screen yet.
  **Choices of mine to know:**
  - **PDF Find… reads each page's text** (`QPdfDocument::getSelection`) and goes to the page with the match, but does not mark it,
    on every Qt: Qt 6.4's `QPdfSearchModel` API differs from 6.10's, and `QPdfView` only marks matches from 6.6.
  - **The ribbon is in the desktop's highlight colour.** Q8 said the Weave's accent; the Mac actually uses the system accent colour,
    and the palette's highlight is Linux's equivalent.
  - **A readable work opens in the default typography** at the chosen text size: an Arcade work has no typography of its own
    (the Hall's editions do).
  - **Up and Down also turn a page** in a PDF or EPUB, as Left, Right, Page Up / Down and Space do; a wheel notch turns one page.
  - **The EPUB's right-click menu is off** until S6 brings the selection's mark commands.
  - **After each place written, the whole Arcade is re-read** to redraw the ribbon (the Mac replaces the one work).
  - `arcade_reader_smoke` drives the Reader directly, not through the Landing window, and proves "no network" with a local
    server the book points at, which must hear nothing.
- **2026-12-15** — ✅ **Live pass 1–11 passed** on `scrivi-vm` and the Mac, on `ce2d2532` (user, 2026-12-15: *"Live Pass Steps 1-11 passed."*). ⚠️ **CI red on `ce2d2532`, both
  workflows, before any test ran:** (1) the boundary guard (`scripts/check-package-boundary.sh`, first step of each) flagged four
  reads with no `boundary-ok:` reason — the Reader's script (`ArcadeEpubReader.swift:326`, `ArcadeEpub.cpp:52`), an EPUB chapter
  read for Find… (`ArcadeEpub.cpp:316`, the Mac's precedent at `ArcadeEpubReader.swift:269`), and the `text.md` the core hands
  the Reader (`ArcadeReader.cpp:592`); each now carries its reason. (2) The ASan job (`indent-asan`) did not install
  `qt6-webengine-dev`, so CMake could not configure; added. All four guards pass locally. **Not yet seen:** the Reader on CI's
  Qt 6.4 — the next push is its first run there.
- **2026-12-15** — ⚠️ **Linux CI red on `4e96dbb1`** (run 49626210257): everything built on Qt 6.4 and every smoke before it passed,
  but `arcade_reader_smoke` failed one check, *"§3 closing writes the place: the second chapter"*. The reopen right after it passed
  (the place **was** chapter 2) and §4 found a match on a later page of chapter 2, so only the status was wrong: the work was
  written **read**. Probable cause: after a chapter change Qt 6.4 answered the layout call before the Reader's script was in the
  page; no answer was taken as one page, so chapter 2's first page counted as the book's last. **Fix (`ArcadeEpub.cpp`, `laidOut`):**
  no answer → ask again every 50 ms (up to 2 s); the smoke now also checks the next chapter has more than one page and prints the
  status it got. Passes 3/3 on `scrivi-vm` (Qt 6.10). ⚠️ **Unproven on Qt 6.4 until your next push**; AC5 waits on it.

## Live pass — ✅ PASSED 2026-12-15 (1–11, on `ce2d2532`) — run on `scrivi-vm` after your push (`~/Dev/Scrivi`, `build-native/platforms/linux/scrivi_linux`)

1. A Collection with an unread reflowable EPUB, a fixed-layout EPUB, a PDF, a `.docx`, a protected EPUB, an image, and a work whose
   document is missing. No cover shows a ribbon.
2. Double-click the EPUB: it opens at its first page in a window *"<title> — Reading"*. Turn twenty pages. Close it: the cover's ribbon
   shows its progress, in every arch the work is in. Orca (or Accerciser) reads *"<title>, n % read"*.
3. Click the ribbon: it opens where it was left. Ctrl+F a word known to be later in the book: it goes there; Ctrl+G steps on. Text size
   up and down: the page reflows and the place is kept. Make the window wider than tall: two columns.
4. **Open for Reference** on the same work while its Reading window is open: a second window, *Reference*. Turn far ahead and close
   it: the ribbon has not moved. Open for Reference again, turn ahead, **Continue Reading from Here**: the ribbon moves there.
5. The fixed-layout EPUB: pages at their own proportions, scaled to fit, never reflowed; no text size.
6. The PDF: it opens, pages, zooms, finds; its ribbon after closing. Read it to the last page: the ribbon shows *read*.
7. The `.docx`: it opens at the saved place; text size works. The Hall's reader on an edition still keeps its own place.
8. **Mark as Unread** on the read PDF: the ribbon goes; Read opens at the beginning. **Restart** on the EPUB: it opens at the start.
   Ctrl-click three works, **Mark as Read**: all three show *read*.
9. The protected EPUB: Read shows the protected message; *Open in Another App* hands it to the desktop. The image: Read opens it in
   the desktop's viewer. The missing work: Read and Open for Reference are disabled.
10. Organize… by **Last Accessed**, most recent first: the works just opened come first. Ctrl+Z restores the order.
11. **On the Mac** (the shared script): read the same EPUB as in step 2: it pages, finds and keeps its place as before; a mark made in
    it still draws.
- **2026-12-15** — ⚠️ **Not closed: Linux CI is red on every SP-288 push** (49611566300, 49626210257, and 49643024047 on
  `7d3c00be`), each time `arcade_reader_smoke` §3 on CI's Qt 6.4 only. The `laidOut` retry pushed in `7d3c00be` did not fix it.
  The log of 49643024047 shows the cause: `ASSERT failure in ArcadeReader: "Called object is not of the correct type (class
  destructor may have already run)"`, and the place saved as **read**, not reading. While a closed Reader is destroyed, the EPUB
  view shrinks to nothing, reports its last page, and that "moved" reaches the half-destroyed window, which marks the book read.
  Fixed: `ArcadeReader::closeEvent` (`ArcadeReader.cpp:966`) cuts the view's connections to the window once the place is written.
  Both Reader smokes pass on `scrivi-vm` (Qt 6.10, where the teardown never sent it); Qt 6.4 cannot be run on the VM, so CI on the
  next push is the check. AC5 and the close wait on it.
- **2026-12-15** — ⚠️ CI on `99a18ad1` (49661170062) **still red, the same §3 failure** (status read): the teardown fix above was a
  real defect (the assertion is gone) but not the cause. **The cause, reproduced on `scrivi-vm`:** `ArcadeEpubHost::show` sets the
  page at once and reports when the page's script answers. A second turn before that answer, past the chapter's last page, starts
  the next chapter's load (the chapter number set first); the late answer then reported the NEW chapter with the OLD page — the
  book's last page — and the work was saved as read (it stays read). Faster pages on Qt 6.10 hid it; a person turning quickly
  could hit it too. **Fix:** the answer is dropped when a load has overtaken it (`ArcadeEpub.cpp:222`). **New test**
  (`arcade_reader_smoke.cpp:244`): two turns with no events between them, onto chapter 1's last page and past it — **fails
  without the fix on `scrivi-vm`** ("chapter 1, page 0, end 1"), **passes with it, 3/3**; `arcade_smoke` passes. CI on the next
  push decides AC5 and the close.
- **2026-12-15** — ✅ **Linux App CI green at `69428b90` (run 49672901153, the Reader smoke on Qt 6.4 included)** — the race fix holds; the build took 4½ min (T-0881's library). ✅ **Closed** (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*). T-0873–T-0876
  ✅ Verified and archived to `Tasks/Verified/`; [I-0415] ✅ Verified (its AT-SPI smoke among the 58 passing on `scrivi-vm`), archived.
  EP-069 LA8 and LA9 met.

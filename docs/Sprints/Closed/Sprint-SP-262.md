---
sprint: SP-262
epic: EP-063
status: Closed
platform: Cross
created: 2026-12-03
---

# SP-262 — `[Cross]` [EP-063] S3a: the paginated reader, the destination swipe, Edition History… and Literary Information…

**Status:** ✅ **CLOSED** 2026-12-03 (user, 2026-12-03: *"Verify and close"*) — T-0775, T-0778, T-0779 ✅ Verified; the live pass complete on Mac, iPad and iPhone (steps 1–14; step 13 removed by ruling; steps 5 and 7 repeated after the long-work fix); core 944 test cases, the Mac interop suite 415/415, iOS 41/41; ⚠️ CI not yet run (nothing committed at the close). Was 🟡 Active 2026-12-03 (user, 2026-12-03: *"Implement SP-262"*); Q1–Q13 ruled as recommended (user, 2026-12-03: *"As recommended"*) — S3b (T-0780–T-0782) is planned next, carrying Q10–Q13.
**Epic:** [EP-063] → [`../Epics/Closed/Epic-EP-063.md`](../../Epics/Closed/Epic-EP-063.md) — S3 of five (Epic Q1): **H8, H9**, plus two items from
[SP-261]'s live pass. Feeds H14.
**Carries (S3a):** [T-0775] the paginated reader · [T-0778] the two-finger swipe between destinations · [T-0779] Edition History… and
Literary Information…. **To S3b (Q1):** [T-0780] Add a Completed Work… — the core · [T-0781] Add a Completed Work… and Make a
Working Copy — the Hall · [T-0782] Export Work… and Export Bibliography… — with Q10–Q13 as ruled here.
**Rulings it builds on:** I-Q3 (an edition is a copy, with literary metadata and provenance), I-Q5 (the reader), I-Q6 (Add a
Completed Work…); Epic Q2 (the same Hall at every size); Revision 0.4 R1 (new ADDITIVE `scrivi_*` only), R3 (presentation stays on
the device); Design Architecture §4.1 (the command vocabulary), §4.2 (admitting completed works, Return to Production only with a
working project).
**Size:** M — S3a after the split (Q1).

## What reading the code found (2026-12-03, `main` at `3b10489`)

1. **An edition records no literary metadata.** I-Q3 and SP-260's Q4 promised `literary` (S3); the Tell writes title, subtitle,
   authors, word count, typography — not the form (`shortStory | novella | novel`) or the bar, which live in the project's
   `project.json` `literary` (`scrivi_set_project_literary`, `scrivi.h:771`). Literary Information… has nothing to show for a work
   whose project is gone.
2. **A work is its editions' shared `workID`** (the source `projectID`). The listing already numbers a work's editions (T-0776), so
   Edition History… is mostly a view over `bibliography_list_editions`.
3. **The import reads, but does not give Markdown.** `scrivi_import_manuscript` (`scrivi.h:149`) reads Markdown, text, .docx and a
   Scrivener `.scriv` folder or zip, with an honest `report`; without `newProject` it returns a `range` (scene structure for a
   paste), not the Markdown an edition stores as `text.md`. With `newProject` it makes a project, which
   `scrivi_export_manuscript` turns into exactly the Markdown a Tell stores. Nothing keeps the original file. PDF and EPUB are
   not read at all.
4. **The exporters read a project, never a text** (`scrivi_export_manuscript`, `scrivi.h:113`: Markdown, HTML page/body/print,
   .docx, EPUB). An edition is a frozen `text.md` with no project behind it — possibly none at all (an admitted work, a deleted
   project).
5. **Return to Production… finds a project by the edition's `source.projectID`** (`HallModel.canReturn`). An admitted work has no
   project; a working copy made LATER cannot be written into the edition — editions never change (H4).
6. **The reader scrolls** (`ReaderTextView`, `HallView.swift:430` Mac, `:498` iOS): one `NSTextView` / `UITextView`, the place kept as
   a scroll fraction. Nothing lays text out in pages except the PDF export's print page (`ManuscriptPDF.swift`).
7. **Swipes today:** iOS has `PanelSwipe` (`PanelSwipes.swift`) — ONE-finger edge swipes in the manuscript for its panels and next
   page. The Keep uses a one-finger drag to move a Folio, pinch and ⌥-scroll to scale it (`KeepView.swift:235`, `:353`). Nothing
   uses a two-finger horizontal swipe. The destinations are `Destination.allCases` — Keep, Hall, Arcade, Trunk
   (`KeepModel.swift:16`); the Arcade and the Trunk are still skeletons.

## Questions — ✅ Q1–Q13 as recommended (user, 2026-12-03: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two** (Size L). | **Split**, as the Keep's S5 was. **S3a — SP-262: reading and finding your way** — [T-0775] the paginated reader, [T-0778] the swipe, [T-0779] Edition History… and Literary Information…. **S3b — SP-263: admitting and exporting** — [T-0780], [T-0781] Add a Completed Work…, [T-0782] the exports. S3b needs S3a's reader for an admitted work's text. |
| **Q2** | **How the reader paginates** (finding 6). | **(a)** Lay the text out in page-sized containers (TextKit: one text container per page) and show one page; turning moves to the next container. The pages are recomputed when the window or the type size changes. The saved place becomes the **character position** of the page's first character (per device, as now), so a resized window or a rotated iPad opens on the same text. (b) Snap the existing scroll by a viewport — simpler, but a line can be cut across two pages. |
| **Q3** | **Turning a page.** | Next: swipe left or up, →, ↓, Page Down, Space; previous: swipe right or down, ←, ↑, Page Up, ⇧Space (T-0775). The Mac: a two-finger trackpad swipe and the keys; iPad and iPhone: a one-finger swipe, and a tap in the right or left third. A short slide; under Reduce Motion the page simply changes. VoiceOver: next/previous page actions, and it reads the whole page. |
| **Q4** | **What else the reader shows.** | A quiet "page 3 of 41" at the bottom. One page at a time at every size; a two-page spread on a wide window goes to the backlog. |
| **Q5** | **Which destinations the swipe moves between** (finding 7). | The destination menu's order — Keep, Hall, Arcade, Trunk — but only the **built** ones: Keep ↔ Hall now; the Arcade and the Trunk join when [EP-064] / [EP-065] build them. No wrap-around: past the last, nothing happens. Swipe left moves forward (Keep → Hall), right moves back. |
| **Q6** | **The swipe on each platform.** | The Mac: a two-finger horizontal trackpad swipe on the destination's surface (the scroll-wheel phases, as a browser's back/forward), ignored while ⌥ is held (the Keep's scaling) or a Folio is being dragged. iPad and iPhone: a two-finger horizontal pan (one finger already moves Folios and scrolls). It completes on release past a threshold, with the ordinary 0.2 s transition (none under Reduce Motion). **Not the only route** (H14): the destination menu gains Next Destination / Previous Destination, ⌃⌘→ / ⌃⌘←. |
| **Q7** | **What an edition records for Literary Information…** (finding 1). | The Tell adds `literary: {form, bar}` from the project (additive, optional — absent on editions told before: shown as "not recorded"). |
| **Q8** | **Literary Information….** | A read-only sheet (an edition never changes): title, subtitle, authors and the pen names they are credited under, form, word count, edition number, told date, the project's title at the Tell, the typography; for an admitted work (S3b) the original's file name and format, and what its reading kept (the import's `report`). |
| **Q9** | **Edition History….** | A sheet listing the work's editions, oldest first: "2nd Edition", told date, title at the Tell, word count, and whether its project still exists. Choose one to read it. No comparison (out of the Epic's scope). |
| **Q10** | **Add a Completed Work… — the core** (finding 3). | A new `scrivi_bibliography_admit(appSupportRoot, sourcePath, {title?, subtitle?, authors:[names]})`: the original is copied into the edition folder unaltered (`original.<ext>`; a `.scriv` folder as it is). Markdown, text, .docx and Scrivener are read by the existing import into a **temporary** project and its Markdown export becomes `text.md` — the same text a Tell stores, so the reader and the exports treat it alike; the temporary project is removed. PDF and EPUB are kept but not read: their Read this Work opens the system's viewer. The edition's `workID` is a new `admission_…`; `source: {admittedFrom, format, report?}`. No fidelity is claimed. |
| **Q11** | **Make a Working Copy and Return to Production for an admitted work** (finding 5). | The existing import with `newProject`, then the Keep admits the project. The link from the work to its project is **not** written into the edition: a small World file, `works.json` `{workID → projectID}`, holds it. Return to Production… resolves through it; and a later Tell of that project takes the admitted `workID`, so it becomes that work's 2nd Edition. Offered at admission (a checkbox) and later from the cover's menu. |
| **Q12** | **Export Work…** (finding 4). | A new `scrivi_bibliography_export_edition(appSupportRoot, editionID, options)` with the same options and formats as `scrivi_export_manuscript` — Markdown, HTML, .docx, EPUB, and the print page the app turns into PDF — made by reading the edition's frozen `text.md` into a temporary project with its typography and exporting that, so every exporter is reused, none rewritten. An admitted PDF or EPUB exports as a copy of its original. |
| **Q13** | **Export Bibliography….** | The shown pen name's bibliography (or every pen name's) as a document: per work, its title, subtitle, form, word count, coauthors, and each edition's number and date. A new `scrivi_bibliography_export(appSupportRoot, {penNameID?, format, destPath?})` builds it as Markdown and goes through the same exporters (Markdown, HTML, .docx, PDF). |

## Acceptance criteria (S3a; S3b's are drafted when it is planned)

- **AC1** — the reader shows one page at a time, no line cut across pages; next and previous by swipe, keys and taps (Q3); "page n
  of m"; it reopens on the same text after a resize, a rotation or a change of type size (T-0775; Q2–Q4).
- **AC2** — a two-finger horizontal swipe moves between the Keep and the Hall on the Mac, iPad and iPhone; it never moves or scales a
  Folio; Next / Previous Destination do the same from the menu and the keyboard (T-0778; Q5, Q6).
- **AC3** — a Tell records the work's form and bar; editions told before show "not recorded" (T-0779; Q7).
- **AC4** — Literary Information… and Edition History… open from a cover's context menu and the destination menu, read-only; Edition
  History lists the work's editions in order and reads the chosen one (T-0779; Q8, Q9).
- **AC5** — VoiceOver: page turns and both sheets are reachable and named; Reduce Motion: no slides (H14).
- **AC6** — core tests for the `literary` field; interop tests for the page model (page breaks, the saved character position across a
  resize) and the destination order; the Mac suite passes; live passes on the Mac, iPad and iPhone; CI green.

## Build order (S3a)

1. [T-0779] the `literary` field (core, its test, its binding), then the two sheets.
2. [T-0775] the page model (pure, tested), then the Mac and iOS readers.
3. [T-0778] the destination order and its commands, then the swipe on each platform.
4. Live passes: Mac, iPad, iPhone.

## Built (2026-12-03)

- **[T-0779]** the Tell records `literary {form, bar}` (not part of a telling's sameness); Literary Information… and Edition
  History… from a cover's context menu, the destination menu (for the chosen cover) and VoiceOver.
- **[T-0775]** `ReaderPages` / `ReaderPager` (`HallView.swift`): one TextKit container per page; the place is a character
  position (`scrivi.hall.readerPlace.v2.<id>` — a place saved by SP-261's scrolling reader is not carried over: those editions
  open on page 1). ⚠️ A page cannot be selected or copied.
- **[T-0778]** `Destination.neighbour` (Keep ↔ Hall); the Mac's trackpad swipe, iOS's two-finger pan; ~~Next / Previous
  Destination~~ — removed after the live pass (step 13).

## Live pass (Mac, iPad, iPhone)

| # | Step | Expected |
|---|---|---|
| 1 | Tell a work whose form you set (Keep: the Folio's form). Open the Hall, right-click (long press) its cover ▸ **Literary Information…**. | The title, subtitle, edition ("1st Edition" or later), told date, each author with "Pen name", the form and bar you set, words, the project's title at the Tell, typeface / size / indent. Done closes it. Nothing is editable. |
| 2 | **Literary Information…** on an edition told before today. | Form and Bar say **Not recorded**; everything else is filled. |
| 3 | On *The River of Time*'s cover ▸ **Edition History…**. | Its editions oldest first ("1st Edition", "2nd Edition"…), each with its told date, title at the Tell and words; a line saying whether its project is on this device. Choosing one closes the sheet and opens that edition in the reader. |
| 4 | Choose a cover (click / tap once), then the destination menu (top-left). | Edition History… and Literary Information… are there for that cover. |
| 5 | Read a long edition. Turn pages: Mac — → ↓ Page Down Space, back with ← ↑ Page Up ⇧Space, and a two-finger trackpad swipe left/up (next) and right/down (previous); iPad and iPhone — swipe left/up and right/down, tap the right or left third. | One page at a time, a short slide between them; no line is cut at the bottom of a page; "Page n of m" beneath; nothing before page 1 or past the last. |
| 6 | Turn to page 5, close the reader, read it again. | It opens on the same page. |
| 7 | On the Mac, resize the reader window much narrower, then back (iPad: rotate, and back). | The page shown still begins with (or holds) the same text; back at the first size, the same page number as before. |
| 8 | iPad: in the reader sheet, swipe down. | The previous page — the sheet does not close. Done closes it. |
| 9 | Reduce Motion on; turn pages, and swipe between the Keep and the Hall. | No slide: the page and the destination simply change. Turn it off again. |
| 10 | VoiceOver on, in the reader. | It reads the whole page, announced as "Page n of m"; the rotor's actions offer Next Page / Previous Page; iPad and iPhone: a three-finger swipe turns the page. |
| 11 | In the Keep, a two-finger swipe left (Mac: trackpad; iPad / iPhone: two fingers on the screen). Then right. | Left moves to the Hall; right back to the Keep. Swiping right in the Keep, or left in the Hall, does nothing. |
| 12 | Mac: in the Keep, ⌥ + two-finger scroll over a Folio; drag a Folio sideways. iPad / iPhone: pinch a Folio; drag it with one finger. | The Folio scales or moves; the destination never changes. |
| 13 | ~~Destination menu ▸ Next / Previous Destination~~ — removed (step 13's ruling, below). | — |
| 14 | The Hall's grid with many covers: scroll it vertically with two fingers. | It scrolls; the destination does not change. |

### Live pass — results (user, 2026-12-03)

Steps 1–4, 6, 8–11 and 14 pass on the Mac, iPad and iPhone.

- **Steps 5 and 7 — ❌ for a long work, then fixed.** *The France of Alexandre Dumas* took about 45 s to open and about 5 minutes
  to finish a resize. ✅ Cause (user's diagnosis, measured): the whole edition was paginated on the MAIN thread, and with one
  TextKit container per page — 10.6 s for 3.3 million characters against 0.33 s laid out once in one page-wide container — and
  the Mac re-paginated at every size during a live resize. ✅ Ruled (user, 2026-12-03): *"The re-pagination must be suspended until
  the resize is complete … Then the repagination should occur in a background thread with a progress bar."* Fix: `ReaderPages`
  lays the text out once and cuts pages at line boundaries; `ReaderPager` paginates on a background thread with a progress bar
  (shown after 0.25 s), a newer size cancelling an older; the Mac waits for the live resize to end, iOS for the size to settle
  (0.3 s). A cache of the pagination (the user's first suggestion) was not needed once pagination took well under a second; it
  remains possible if a long work is still slow. Test: `readerPagesLong` (1.8 s; Mac interop 415/415). ✅ Steps 5 and 7 repeated and pass for *The France of
  Alexandre Dumas* — the progress bar shows, load and resize times acceptable; closed (user, 2026-12-03: *"These issues can be closed."*).
- **Step 12 — passes.** Observed: ⌥ + two-finger scroll is taken by macOS as the screen zoom (Accessibility ▸ Zoom's modifier on
  this Mac); ⌃⌥ + two-finger scroll scales a Folio. Not this Sprint's change (the Keep's ⌥-scroll, SP-247/SP-248).
- **Step 13 — passes, but redundant.** ✅ Ruled (user, 2026-12-03: *"Recommend we remove NExt and Previous Destination"*): the
  destination list already in every destination menu names where each goes, so it is the swipe's command (H14). **Q6 amended:**
  Next / Previous Destination and ⌃⌘→ / ⌃⌘← removed from the destination menu, Window ▸ (Mac) and View ▸ (iPad).

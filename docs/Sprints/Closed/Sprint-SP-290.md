---
sprint: SP-290
epic: EP-069
status: Closed
platform: Cross
created: 2026-12-15
---

# SP-290 — `[Cross]` [EP-069] S6b: links — marks linked into projects, links inside documents

**Status:** ✅ **CLOSED** 2026-12-16 (user, 2026-12-16: *"Verify and close"*); live pass steps 1–10 on `791f84ad` (user, 2026-12-15: *"SP-290 Live Steps 1-10 pass"*) and 11–12 on `9d5bcb4a` (user, 2026-12-15: *"Live Pass Steps 11-12 pass"*); CI green: Linux App at `9d5bcb4a` (run 49714516860), Apple at `9d5bcb4a` (run 49714516846), ScriviCore at `aed71e4d` (run 49708471134). Active 2026-12-15 (user, 2026-12-15: *"Activate and implement"*). Planned 2026-12-15 (user, 2026-12-15: *"Plan S6b"*). ✅ **Q1–Q10 ruled as recommended** (user, 2026-12-15: *"For SP-290 Questions.  “As recommended.”"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S6b of eight (Epic Q9 as amended by [SP-289] Q1): the rest of
**LA10** — *"links into projects; Copy as Quotation"*. The Mac's S6b was [SP-273] (rulings Q1–Q14, Q4 amended).
**Carries:** [T-0882] the reader's link targets in the core · [T-0883] marks linked from the Linux Reader: *Link to…*, the popup's
links, Unlink, *Copy as Quotation* · [T-0884] a mark seen from a Linux project: Sources, relations, *Open in Reader*, a citation's
note ([T-0459] on Linux) · [T-0885] links inside documents in the Linux readers.
**Reference:** [SP-273] and its code: `ArcadeMarks.swift` (Link to…, the popover's links, Copy as Quotation),
`ObjectSourcesSection` / `SourcesCard.swift` (a mark in Sources, Edit Note…), `EditionReaderText` / `ReaderLinkScan`
(`HallView.swift`, links underlined and followed). Revision 0.4 Architecture §5.3; Acceptance AC-A11.
**Size:** M–L — one additive change in the core; three Linux surfaces (the mark popup, the project's Sources and relations, the
readable readers' links). Nothing new to bind but two calls.

## What reading the code found (2026-12-15, `main` at `69428b90`)

1. **The core part of the Mac's S6b serves Linux unchanged.** Linking (`scrivi_arcade_link`), a mark's links in every project
   (`scrivi_arcade_mark_links`), the quotation text (`scrivi_arcade_quotation`) and a mark with its work (`scrivi_arcade_mark`) are
   already bound in `ScriviBridge.cpp` (S1). **Two are not:** `scrivi_update_edge` (a citation's note, T-0459) and
   `scrivi_list_scenes` (a closed project's scenes, for *Link to…*, SP-273 Q4 as amended).
2. **A Collection's title under its name is already done on Linux** (`ArcadeSurface.cpp:664`): the selected work's title, a
   carousel's front work always — the Mac's T-0827. Nothing to do; the live pass confirms it.
3. **EPUB links are already done** (`ArcadeEpub.cpp:83`, `follow`): inside the book to the chapter and fragment, `http`, `https`,
   `mailto` to the default browser.
4. **PDF links: Qt 6.6+ only.** `QPdfView` follows nothing; finding a link under the pointer needs `QPdfLinkModel::linkAt`, which
   is *"Since: Qt Pdf 6.6"* (doc.qt.io). `scrivi-vm` has 6.10; **CI and Ubuntu 24.04 have 6.4**, which lacks it.
5. **The readable readers show links raw.** The Arcade's readable host and the Hall's reader (`HallReader.cpp:116`) hide only the
   emphasis markers and heading prefixes `analyzeMarkdown` reports, so `[words](https://…)` shows its brackets and target, and
   `<a id="x"></a>` shows as written. The core's `readerText` (SP-289) already drops both — but returns only the drawn text and its
   segments, **not the link targets or the anchors**. On the Mac those come from Swift (`ReaderLinkScan`), the same scan the core
   ported.
6. **A project's Sources list only sources.** `ObjectDetailDialog.cpp:1613` keeps a `cites` edge only when its far end is a
   `source`, so a citation made from a mark (stored *mark → object*, SP-273's progress) never shows. A mark in the relations list
   would show its indexed name (*"excerpt…" — Work, label*) with no Linux change, but nothing opens it. Linux has no *Edit Note…*.
7. **Following a link into a project:** on Linux, as on the Mac, the Landing Page and a project window are not up together;
   opening a project from the Keep hides the Landing Page (`LandingWindow.cpp:622`). A Reader window is its own top-level window and
   stays.

## Questions — ✅ Q1–Q10 as recommended (user, 2026-12-15: *"For SP-290 Questions.  “As recommended.”"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint.** | **One**, four Tasks, in build order: [T-0882] the core's link targets → [T-0885] links in the readers → [T-0883] the Reader's side → [T-0884] the project's side. *Alternative:* links inside documents (T-0882, T-0885) as their own Sprint. |
| **Q2** | **The Mac's rulings, carried.** | **As [SP-273]:** the link runs as stored there (a citation *mark → object*, `cites`; a quotation *scene or object → mark*, `quotes`; any other kind, a choice of the project's types); the Arcade World bound on the first link; *Link to…* and Unlink reach **every project on the Keep, open or not** (Q4 amended); a mark's links listed read-only in its popup, choosing one opens the project at the scene or object; the quotation text the core's (*“excerpt” — Author, Title, label*), as plain text; a bookmark offers no quotation. |
| **Q3** | **Where the link targets come from** (finding 5). | **The core.** `scrivi_reader_text` gains, additively, `links: [{drawn, length, target}]` and `targets: [{drawn, names}]` (an `<a id>`/`<a name>` anchor, and each heading's GitHub-style slug, on the first unit drawn after it) — the rule `ReaderLinkScan` keeps today. **The Mac adopts them** and `ReaderLinkScan` is deleted, as AC1 of SP-289 was done: the old and new held to the same attributed string first, then the Swift removed. One rule for what a link is, on every platform (user, 2026-12-15: *"The Mac will use the core's rule."*). *Alternative:* Linux only, the Mac keeping its scan, held equal by a test. |
| **Q4** | **How Linux hides a link's syntax.** | **Everything the core does not draw is hidden**: the presenter hides each source unit outside `readerText`'s segments, in the Arcade's readable host and the Hall's reader alike. Markers, heading prefixes, link brackets and targets, and anchors — one rule, the drawn text's. The editor (manuscript) is unchanged. |
| **Q5** | **How a readable link looks and is followed.** | **As the Mac (SP-273 Q11):** underlined, in the palette's link colour; the pointing hand over it; a click without a drag follows it, a drag selects. **Outside:** the default browser, `http`, `https`, `mailto` only. **Inside:** scrolls to the target (Linux's readable reader scrolls; the Mac's turns pages). A broken inside link does nothing; no Back, no contents menu (user, 2026-12-09). **The Hall's reader follows links too.** Where a link lies inside a mark, the link wins; the mark opens from its tab or the Marks list. |
| **Q6** | **PDF links** (finding 4). | **On Qt 6.6 and later**, through `QPdfLinkModel::linkAt`: a click without a drag follows (outside to the browser, inside to the page); the pointing hand over a link. **On Qt 6.4** (Ubuntu 24.04, CI) **not offered**, compiled out — as PDF Find's highlight was in [SP-288]. *Alternative:* none worth having (reading a PDF's link annotations ourselves would need a PDF parser). |
| **Q7** | **A mark's links, from the Reader** (T-0883). | In the mark's popup (SP-289): a **Links** section — each *Cites Myton — The Lone Golem*, choosing it opens the project (as the Keep opens one: the Landing Page hides, the Reader stays) and selects the scene or object; **Unlink** beside each. **Link to…** in the popup and the selection menu: project (every project on the Keep) → scene or object → relation. **Copy as Quotation** in both. The Marks list shows a link glyph on a linked mark. |
| **Q8** | **A mark, from a project** (T-0884). | **Sources** (the object's Detail and the scene's Sources card) list a citation from a mark as *“excerpt…” — Work, label*, beside sources; the relations list shows it already. Both offer **Open in Reader**: the Arcade's Reader opens the work **for reference** at the mark (the reading place unmoved), as the Mac. |
| **Q9** | **A citation's note** (T-0459 on Linux). | **Edit Note…** on a citation's row in Sources (its context menu), through `scrivi_update_edge`; the note shown on the row. The `page` migration is the core's and already runs. |
| **Q10** | **Tests and the live pass.** | Core: the link targets on the golden file and the S5/structural corpora (Mac's scan and core held equal before the Swift goes). `arcade_smoke` §18: link, list, follow, unlink, quotation, the project's Sources and Open in Reader, the note; the readable links (hidden syntax, followed in and out — the browser call caught, not made). `arcade_reader_smoke`: a PDF link on 6.6+, skipped on 6.4 with a line saying so. Mac: interop for the adoption. **Live pass on `scrivi-vm`** (Linux) **and on the Mac, iPad and iPhone** (the readable reader's links, since the Mac adopts the core's). **No step copies files by hand between devices.** |

## Endpoints (additive, R1)

- `scrivi_reader_text` gains `links` and `targets` (Q3). Nothing else in the core.
- Bound on Linux: `scrivi_update_edge`, `scrivi_list_scenes`.

## Acceptance criteria

- [x] **AC1** — [T-0882] `scrivi_reader_text` returns the links and targets; core tests; the Mac draws its links from them, proven
  identical (text and attributes) before `ReaderLinkScan` is deleted.
- [x] **AC2** — [T-0885] Linux's readable readers (Arcade and Hall) hide link syntax and anchors, underline links and follow them
  out and in; PDF links followed on Qt 6.6+; EPUB unchanged.
- [x] **AC3** — [T-0883] From the Reader: *Link to…* any project on the Keep, the popup's links followed into the project, Unlink,
  *Copy as Quotation*; the Marks list's link glyph.
- [x] **AC4** — [T-0884] From a project: a mark in Sources and relations, *Open in Reader* at the mark; *Edit Note…* on a citation.
- [x] **AC5** — Q10's tests; all Linux smokes green on `scrivi-vm`; the Mac's interop suite; the live pass; CI green (LA10, LA15).

## Not in this Sprint

Links in the manuscript editor, or kept by Import ▸ Manuscript… (SP-273 Q10); a contents menu or Back (user, 2026-12-09); PDF links
on Qt 6.4 (Q6); marks moving between devices (O-12); a Collection's title (finding 2: done); Worldbuilder without a project (T-0805).

## Build order

1. [T-0882] the core's `links` / `targets`; core tests; the Mac adopts them (old and new held equal, then the Swift scan removed).
2. [T-0885] Linux: the presenter hides what the core does not draw; links underlined and followed (Arcade, Hall); PDF on 6.6+.
3. [T-0883] the Reader's side: bindings, *Link to…*, the popup's links and Unlink, *Copy as Quotation*, the list's glyph.
4. [T-0884] the project's side: Sources, *Open in Reader*, *Edit Note…*.
5. Tests on `scrivi-vm` and the Mac; then the live pass.

## Live pass — ✅ steps 1–10 pass on `791f84ad` (user, 2026-12-15: *"I-0416 fix is verified.  SP-290 Live Steps 1-10 pass"*)

On `scrivi-vm`, from your build in `~/Dev/Scrivi` after your push (Inkwyn's launcher); steps 9–10 on the Mac, iPad and iPhone.
You need a project on the Keep with at least one scene and one source object (any of yours will do), and in the Arcade one Markdown
(or `.txt`/`.docx`) work that has a web link in it and a heading, and one PDF with a link.

1. **Links in a document (Arcade).** Read the Markdown work. Its links show only their words, underlined in the link colour — no
   `[`, `]`, `(…)`, no `<a id=…>`. Over a link the pointer is a hand. Click a web link: it opens in your browser. Drag across a
   link: it selects, nothing opens.
2. **Inside links.** In a work with a contents list or `[…](#heading)` links, click one: the Reader scrolls to that heading.
3. **The Hall.** Open a published edition in the Hall's reader that has a link: the same as step 1.
4. **PDF links.** Read the PDF; click its link: the browser opens it (an inside link goes to its page).
5. **Link to… from the Reader.** In the Markdown work select a few words, right-click → *Link to…*. Pick your project, then its
   source object, relation *Cites*; Link. Then pick a scene with *Cites*: a warning says a scene cannot cite, and Link is greyed.
   Cancel.
6. **The popup.** Click the passage you just linked: its popup shows *Cites <source> — <project>* under Links. Show Marks: the
   passage has 🔗. Press *Copy as Quotation*, and paste into a text editor: the passage in quotation marks with the work's author and
   title.
7. **Followed into the project.** In the popup, click the link row: the Landing Page hides, the project opens, and the source's
   detail opens. The Reader window stays where it was.
8. **From the project.** In that source's detail, Sources lists the passage with ❝. Right-click → *Edit Note…*, type `p. 12`, OK:
   the note shows under it. Click the passage: the Reader opens the work at that passage, for reference (the Arcade's reading place
   for that work does not move). Then, back in the Reader, the popup's *Unlink*: the link is gone from the popup, from Show Marks'
   🔗 and from the source's Sources.
9. **Mac, iPad, iPhone — the readable reader.** Read a Markdown work in the Arcade and an edition in the Hall: headings, bold,
   italics, paragraph indents, links (underlined, followed) look and behave as before this Sprint. (The Mac now draws them from the
   core; nothing should look different.)
10. **Mac — a link made on Linux's side of the rule.** In the Mac's Arcade, a passage's popup *Link to…* a source still works, and
    the source's Sources shows it, as before.


### Live pass — the scene's Sources card (Q8, added 2026-12-15) — ✅ steps 11–12 pass on `9d5bcb4a` (user, 2026-12-15: *"Live Pass Steps 11-12 pass"*)

11. **`scrivi-vm`:** in a project, cite a passage from an object in a scene (*Link to…* from the Reader, relation *cites*). In
    the scene's Inspector, add the **Sources** card: the passage is listed, ❝ before it, "via" the object. Click it: the Reader
    opens at the passage, your reading place unmoved. Right-click: *Open in Reader* only.
12. **Mac, iPad and iPhone:** the same in the scene's Sources card.

## Progress log

- **2026-12-15** — Planned (user, 2026-12-15: *"Plan S6b"*), while [SP-288]'s CI run and [SP-289]'s close were pending. IDs
  from `next-id.py`: SP-290, T-0882–T-0885. Q1–Q10 to rule.
- **2026-12-15** — ✅ Q1–Q10 ruled as recommended (user, 2026-12-15: *"For SP-290 Questions.  “As recommended.”"*): one Sprint, four Tasks; the Mac's SP-273 rulings carried; the link targets from the core, the Mac adopting them (`ReaderLinkScan` removed after an equality proof); Linux hides what the core does not draw; links followed as the Mac's; PDF links on Qt 6.6+ only; the Reader's and the project's sides; Edit Note…; the live pass on `scrivi-vm` and on Mac, iPad and iPhone, no hand-copied files.
- **2026-12-15** — 🟡 Activated (user, 2026-12-15: *"Activate and implement"*). T-0882–T-0885 → `Task-active.md` (archived to `Tasks/Verified/` at the close).
- **2026-12-15** — 🟠 Built; T-0882–T-0885 → Implemented - Not Verified. Core `[reader-text]` 292 assertions / 8 cases; the Mac's
  adoption held equal (12,222 comparisons, text and attributes) before `ReaderLinkScan` was deleted; Mac interop 474/474; iOS
  builds; `arcade_smoke` §18 green on `scrivi-vm`. ⚠️ **Two things beyond or short of the ruling, for the user:** (1) the core also
  returns `lines` and `styles` — Q3 said "nothing else in the core", but without them the Mac kept half its Swift scan; (2) **the
  scene's Sources card does not list a cited passage**: Q8 said it should, but the Mac's `SourcesCard.swift` lists only sources, so
  Linux alone would differ. Left as the Mac until ruled.
- **2026-12-15** — On `scrivi-vm`: a clean full build, ctest 1,027/1,027, **all 58 smokes pass**; after the last change (a passage in
  Related opens in the Reader too), `arcade_smoke` and `object_detail_smoke` rerun green. CI and the live pass wait on the push.
- **2026-12-15** — **Live pass: clicking any link inside an EPUB crashed the Linux app** (user, 2026-12-15: *"It's pretty clear that the app crashes when viewing an ePub with a TOC and I click one of the chapters in the TOC.  Actually clicking any of the internal links causes the app to crash."*). Filed **I-0416** (since [SP-288]):
  the Reader loaded the next chapter from inside Chromium's navigation check (a trap), and refusing the click left a stale
  `loadFinished(false)` to fail the new chapter. Fixed in `ArcadeEpub.cpp` (`followClicked`, `arm`); `arcade_reader_smoke` §1 now
  clicks a link: crashed before, 3/3 pass after on `scrivi-vm`; `arcade_smoke` and the six guards pass. Live pass to be rerun.
- **2026-12-15** — **Live pass steps 1–10 pass** on the user's build `791f84ad` (`scrivi-vm`; Mac, iPad and iPhone), and **I-0416 ✅
  Verified** (user, 2026-12-15: *"I-0416 fix is verified.  SP-290 Live Steps 1-10 pass"*). CI green on it: Scrivi Linux App CI run 49711472235 (Qt 6.4 and the ASan job); on `aed71e4d` ScriviCore CI
  49708471134 and Apple CI 49708471043. **AC1–AC5 ticked.** ⚠️ Still open: whether the scene's Sources card lists a cited passage
  (Q8; today it matches the Mac, which does not). Awaiting verification and close.
- **2026-12-15** — **Q8 settled: the scene's Sources card lists a cited passage on the Mac and Linux both** (user, 2026-12-15: *"Mac and Linux both"*). A passage its
  objects cite is listed beside sources, ❝ before its name, "via" its objects; a click (or *Open in Reader*) opens it in the
  Reader for reference. On the Mac, the Inspector's `openObjectDetail` now sends a mark to the Reader; on Linux, so does
  `EditorShell::onOpenObjectRequested` (which also covers a passage reached from the scene's relations). Mac interop 475: all
  pass but T-0739's Weave timing flake (its suite 3/3 alone); new `sourcesCardListsCitedPassage` passes. `scrivi-vm`: 58 smokes,
  57 in the full run (`accessibility_smoke` failed once, 2/2 alone); `object_detail_smoke` §11b new; the six guards pass.
  ⚠️ AC4 was ticked on the live pass before this change: steps 11–12 below check it.
- **2026-12-15** — **Live pass steps 11–12 pass** on `9d5bcb4a` (`scrivi-vm`; Mac, iPad and iPhone) (user, 2026-12-15: *"Live Pass Steps 11-12 pass"*); Scrivi Linux App CI run
  49714516860 and Apple CI 49714516846 green on it. AC4 confirmed for the scene's Sources card. All five ACs met; awaiting
  verification and close.
- **2026-12-16** — ✅ **Closed** (user, 2026-12-16: *"Verify and close"*). T-0882–T-0885 ✅ Verified, archived to `Tasks/Verified/`. CI green: Linux App at `9d5bcb4a` (run 49714516860), Apple at `9d5bcb4a` (run 49714516846), ScriviCore at `aed71e4d` (run 49708471134). LA10 met.

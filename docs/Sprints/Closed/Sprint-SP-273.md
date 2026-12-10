---
sprint: SP-273
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-09
---

# SP-273 — `[Cross]` [EP-064] S6b: links — marks linked into projects, links inside documents, a Collection's titles

**Status:** ✅ **CLOSED** 2026-12-09 (user, 2026-12-09: *"Close SP-273"*). Active 2026-12-09 (user, 2026-12-09: *"Implement SP-273"*). Planned 2026-12-09 (user, 2026-12-09: *"Yes, Plan 6b."*) — ✅ Q1–Q14 ruled as recommended (user, 2026-12-09: *"As recommended"*).
**Epic:** [EP-064] → [`../../Epics/Epic-EP-064.md`](../../Epics/Closed/Epic-EP-064.md) — S6b of nine (SP-272 Q1): **A10**'s links. Two
requests added at planning (user, 2026-12-09): **links inside a document** work in the Reader (*"Hyperlinks in each format are
shown, as in the browser, as underlined and active … External hyperlinks should open the computer's default browser. Internal
hyperlinks should simply go to that id in the document."* — and *"I don't want a contents menu. I don't want any special
surfaces."*), and **a Collection shows the title of its selected work**, and a carousel its front work's (*"The collection name
shows at the bottom, but the individual titles do not. And they should not. However, when I select an item in a collection the
title of the selected work should appear either as a subtitle below the collection name or in the space between the keystone and
the row or works or the carousel. In addition, a carousel should display the title of the frontmost work whether it is selected or
not."*).
**Carries:** [T-0824] linking a mark in the core · [T-0825] links in the Reader and in the project, *Copy as Quotation* ·
[T-0459] a citation's locator on the `cites` edge (from the backlog, SP-272 Q1) · [T-0826] links inside a document ·
[T-0827] a Collection's selected or front title.
**Authority:** Revision 0.4 — Architecture §5.3 (H05–H07: *"source locations"*, marks relatable to the writer's other objects);
Acceptance **AC-A11** (its linking half); Epic I-Q10 (links), I-Q7 (never exported). SP-272 Q1 (S6b's scope), Q2 (a citation's
link to a source in S6b), Q3 (a mark is indexed *"so S6b can link it"*). T-0459's ruling (user, 2026-08-24: one `source` per
publication, the locator on the edge, free text). Relationship graph §3.4 (citations attach to objects). R1 (additive `scrivi_*`),
R3, R4.
**Size:** L — one binding rule and three additive endpoints in the core; a picker and two display sites; one converter change and
a link layer in the shared paged reader; one line under an arch.

## What reading the code found (2026-12-09, `main` at `d90c455`)

1. **A mark is already linkable as an endpoint.** It is stamped and indexed as every World object is
   (`scrivi_c_api.cpp`, `markPath`, SP-272 Q3). Edges are **project** records (`scrivi_create_edge(projectRootPath, from, to, type,
   note)`, `scrivi.h:332`), endpoints resolved through the project's **bound** worlds; binding is `scrivi_add_world(projectRoot,
   packagePath)` (`scrivi.h:442`, used by `WorldsView.swift:442`). The Arcade World (`<appSupportRoot>/Arcade.inkwynworld`) is
   bound to no project. **Binding it is all a link needs** — Worldbuilder without a project (T-0805) is not on the path.
2. **There is no edge update.** `scrivi_create_edge`, `scrivi_delete_edge`, `scrivi_list_edges_for` only (T-0459's finding stands).
   `cites` is seeded, unconstrained on both ends (`RelationTypes.cpp:161–167`); writers can add their own types.
3. **Citations today:** `ObjectSourcesSection` creates and attaches `cites` edges with `note: ""` (`:405`, `:431`) and shows them
   through `CitationPopover` (`SourcesCard.swift`); `page` is `attributes["page"]` on the **source** (T-0459).
4. **A work's names in an arch:** a Collection's plate shows its name only; a work standing alone shows its title
   (`ArcadeView.swift`, `ArchView.plate`). The cover cell hides titles by design. A carousel's front is `arcade.featured(arch.id)`
   (`ArchView.body`). The plate is one line, `m.plate` high. The head between keystone and covers is `rise × 0.7` and narrows to
   the keystone.
5. **Links inside documents, by format:**
   - **EPUB** — already done (SP-271 Q7, `ArcadeEpubReader.swift:296`): a link inside the book goes to its chapter and fragment;
     `http`, `https`, `mailto` open in the browser on a click. The book's own CSS draws them.
   - **PDF** — a link is an invisible clickable box on the page (a URL or a go-to destination); any underline is printed on the
     page. PDFKit's `PDFView` follows both by default; `ArcadePDFView` sets no `PDFViewDelegate` and overrides nothing that would
     stop it. ⚠️ Not yet tried.
   - **The readable formats** (Markdown, plain text, `.docx`) are read by importing into a scratch project and exporting Markdown
     (`readOriginalText`, `scrivi_c_api.cpp:5375`). **`.docx` loses its links**: `<w:hyperlink>` keeps its words and notes
     `"link"` (`ManuscriptDocx.cpp:450`); its target (`r:id` → the relationships part, or `w:anchor` → a `w:bookmarkStart`) and
     the bookmarks are dropped. **The paged reader draws no links**: `EditionReaderText.attributed` (`HallView.swift:927`) styles
     headings and emphasis only, so a Markdown `[text](url)` shows its brackets. The pager is shared with the Hall.

## Questions — ✅ Q1–Q14 as recommended (user, 2026-12-09: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint.** | **One:** marks linked (T-0824, T-0825, T-0459), links inside documents (T-0826), the Collection's title (T-0827). The last two are small and touch other files. *Alternative:* links inside documents as their own Sprint (S6c). |
| **Q2** | **What a mark links to, and with which relation.** | The link runs **from the project's scene or object to the mark** (the project cites the passage). **Citation** → `cites` (from an object only, §3.4). **Quotation** → a new seeded type **`quotes`** (*quotes* / *quoted in*), unconstrained, so a **scene** can say it uses the passage. Every other kind, and any of them on request → a choice of the project's types. The edge's note holds anything more (T-0459). |
| **Q3** | **Binding the Arcade World into a project.** | **The core binds it on the first link**, idempotently, as `scrivi_add_world` does; it then shows in the project's Worlds list like any bound world. Its objects stay out of ordinary kind lists (its kinds' `home` is `arcade`, SP-267 Q1). Unbinding it makes its links *pending*, as any world (no new rule). |
| **Q4** | **Which projects *Link to…* offers.** | ~~The open projects only.~~ ✅ **Amended: every project on the Keep, open or not** (user, 2026-12-09: *"The Arcade lives next to the Keep.  We should call the entire structure the "Landing Page" to distinguish the window from the window's content.  Yes, make the changes as described."*). A project's window and the Landing Page (the window that holds the Keep, the Hall, the Arcade and the Trunk) are not up together — on iPad and iPhone never — so "open only" left *Link to…* with nothing to offer. The core writes the link into the project's folder; a project that happens to be open (the Mac's Reader is its own window) refreshes. Its scenes are read unopened (`scrivi_list_scenes`). |
| **Q5** | **A mark's links, seen from the Reader.** | The mark's popover lists **its links in every project the Keep knows**, read-only (*"Documents Myton — The Lone Golem"*); choosing one **opens the project** (if closed) and selects the scene or object. *Unlink* there (any project on the Keep, as Q4 amended). A mark in the Marks list shows a link glyph. |
| **Q6** | **A mark, seen from the project.** | Where an edge's far end is a mark, it shows as **“excerpt…” — *Work title*, label** in the Sources section and `CitationPopover` (`cites`) and the relations list (any other type), with **Open in Reader**, which opens the Arcade's Reader at the mark. |
| **Q7** | **Copy as Quotation.** | In the mark's popover and its selection menu: **“excerpt” — Author, *Title*, label** (label only when there is one), as plain text and Markdown on the pasteboard. Built by the core from the work's metadata. A bookmark has no excerpt: not offered. |
| **Q8** | **T-0459: the locator on the edge.** | **`scrivi_update_edge(projectRoot, edgeID, note)`**; the note is **shown and edited** when citing in `ObjectSourcesSection` and shown in `CitationPopover`. **`attributes["page"]` on a source:** the core copies it into the note of each `cites` edge to that source whose note is empty, the first time the project opens, then removes it, with History. *Alternative:* leave `page` where it is and show both. |
| **Q9** | **T-0805 (Worldbuilder without a project).** | **Stays in the backlog.** Finding 1: binding is enough for links. This amends SP-272 Q1, which listed it. |
| **Q10** | **Links in the readable text** (finding 5). | The core keeps a `.docx`'s links in `text.md` as Markdown: outside `[words](https://…)`, inside `[words](#name)`, and each bookmark as an invisible anchor `<a id="name"></a>`. **Only when a work is admitted to the Arcade** (a flag to the import); Import ▸ Manuscript… is unchanged, since the manuscript editor has no links yet. A Markdown original keeps its own links; `#name` resolves to an `<a id>`/`<a name>` anchor, else to a heading by its GitHub-style slug. **Plain text: none** (a browser links nothing in plain text either). **Works already admitted are not re-read**: Replace Document… gives one its links. |
| **Q11** | **How the paged reader shows and follows them.** | **Underlined, in the link colour; markers and anchors hidden.** Mac: the pointing hand over a link; a click without a drag follows it, a drag selects. iPad and iPhone: a tap on a link follows it rather than turning the page. **Outside:** the default browser (`http`, `https`, `mailto` only; anything else does nothing). **Inside:** the page holding the target, as a page turn (Back is not added — no special surfaces). A broken inside link does nothing. ⚠️ The pager is shared: **the Hall's reader follows links too.** |
| **Q12** | **EPUB and PDF.** | **No new code expected.** EPUB is done (finding 5); PDF relies on PDFKit, **tried in the live pass**, fixed only if it fails. A PDF's underline is whatever its page prints. Where a link lies inside a mark, **the link wins** on a click or tap; the mark opens from its tab or the Marks list. |
| **Q13** | **A Collection's title** (user, 2026-12-09). | **Below the Collection's name, as a smaller second line on its plate** (the plate grows by that line for every Collection, so arches do not jump). Not under the keystone: the head narrows there and a long title would be cut on a narrow arch. **Shown:** a **carousel** — its front work's title, always; side by side or overlapping — the title of the **selected work of that arch** (the most recently selected, when several are); otherwise the line is empty. The covers still show no titles. VoiceOver: hidden (each cover already says its title). |
| **Q14** | **Platforms and tests.** | Mac, iPad and iPhone; visionOS builds (stubs); Linux not (R4). Core tests for the binding, `quotes`, the update, the migration, the quotation text and the `.docx` links; interop tests for the bindings and the readable reader's links (an outside and an inside link hit-tested on a fixture). |

## Endpoints (additive, R1)

- `scrivi_arcade_link(projectRootPath, appSupportRoot, opJSON)`: `create {markID, fromID, relationTypeCode, note?}` binds the Arcade
  World when it is not bound, then creates the edge → `{edge, bound}`; `delete {edgeID}`. Each writes the mark's History. Refused
  `notFound`, the graph's own refusals (`duplicateEdge`, `worldPending:*`).
- `scrivi_arcade_mark_links(appSupportRoot, markID, projectPathsJSON)` → `{links:[{projectPath, projectTitle, edgeID, otherID,
  otherDisplayName, otherKind, label, note}]}` — read-only; a project that cannot be read is skipped and named in `unreadable`.
- `scrivi_arcade_quotation(appSupportRoot, markID)` → `{text, markdown}`.
- `scrivi_update_edge(projectRootPath, edgeID, note)` → `{edge}` (T-0459).
- `scrivi_arcade_mark(appSupportRoot, markID)` → `{mark, work:{collectedID, title}}` — for Open in Reader (added in the build).
- `scrivi_list_scenes(projectRootPath)` → `{scenes:[{sceneID, title, chapterTitle}]}` — a project's scenes unopened (Q4 amended).
- Seeded relation type `quotes` (*quotes* / *quoted in*).
- `readOriginalText` (internal): `.docx` links and bookmarks kept, behind the Arcade's flag.

## Acceptance criteria

- **AC1** — The core: a mark linked from a scene or object of a project, the Arcade World bound once; the link listed from both ends,
  unlinked; `quotes` seeded; `scrivi_update_edge`; `page` moved onto `cites` notes once; the quotation text; a `.docx` admitted with
  an outside link, an inside link and its bookmark keeps all three in `text.md`, and Import ▸ Manuscript… of the same file is
  unchanged; core tests; bindings, visionOS stubs, interop tests (T-0824, T-0459, T-0826).
- **AC2** — The Reader: *Link to…*, the popover's links followed into the project, Unlink, Copy as Quotation; the project: a mark
  shown in Sources, the citation popover and relations, Open in Reader; the note edited when citing (T-0825, T-0459).
- **AC3** — Links inside documents: underlined and followed in the readable formats (Arcade and Hall), outside to the default browser,
  inside to the target's page; EPUB and PDF links followed (T-0826).
- **AC4** — A Collection's plate shows its selected work's title, and a carousel its front work's (T-0827).
- **AC5** — The live pass on the Mac, iPad and iPhone; CI green.

## Not in this Sprint

Worldbuilder without a project (T-0805, Q9); links in the manuscript editor, or kept by Import ▸ Manuscript… (Q10); a contents menu,
Back, or any other link surface (user, 2026-12-09); re-reading works already admitted (Q10); reusing a passage by inserting it into
a manuscript (Copy as Quotation and paste does that, Q7); footnotes from citations (EP-032); Linux (R4); visionOS.

## Build order

1. [T-0824] + [T-0459]'s core: `scrivi_arcade_link`, `scrivi_arcade_mark_links`, `scrivi_arcade_quotation`, `scrivi_update_edge`,
   `quotes`, the `page` migration; core tests; bindings, stubs, interop tests.
2. [T-0826] core: `.docx` links and bookmarks in `ManuscriptDocx.cpp` behind the Arcade's flag; `#name` resolution rule in a test.
3. [T-0826] host: the link layer in `EditionReaderText` / the paged reader (Mac and iOS); then try EPUB and PDF.
4. [T-0825]: *Link to…* (open project → scene or object → relation), the mark popover's links, Copy as Quotation; the project's
   display of a mark and Open in Reader; the citation note (T-0459's UI).
5. [T-0827]: the plate's second line. Then the live pass.

## Live pass (Mac, then iPad and iPhone) — to run

1. On the Landing Page, with no project open: in the Arcade, open an EPUB in the Reader. Make a **Citation** labelled *p. 12*;
   **Link to…** → a project on the Keep → a character → *cites*. Open that project: its Worlds list now shows the Arcade World.
2. In the project, the character's Sources: the passage, *The Book*, *p. 12*; **Open in Reader** opens the book at it.
3. Back in the Reader, the citation's popover lists *Cites <character> — <project>* (the stored direction, see Progress); choose it: the project comes forward with
   the character selected. Close the project; the link still lists; choosing it opens the project.
4. Make a **Quotation**; **Link to…** a scene → *quotes*. **Copy as Quotation**; paste into the scene: *“…” — Author, Title*.
5. **Unlink** the quotation; the scene's relations no longer show it.
6. **The locator lives on each citation, not on the source (T-0459).** (a) A character's Detail ▸ Sources ▸ **New Source…** (in a
   project with no sources, *Cite* has nothing to offer: it only picks existing ones); on the new citation's row, **Edit Note…** →
   *ch. 3*: the row shows *ch. 3*, and so does its citation popover; change it to *ch. 4*: both follow. Cite the **same** source from a
   second character with a note *p. 12*: each row keeps its own note. (b) Only if one of your projects has a source saved before
   SP-273 with a **Page** (the app can no longer set one): open it; every citation of that source that had no note now shows that page,
   and the source's Detail no longer has it. No such project → skip (b); `ArcadeCApiTests` covers it.
7. Add a `.docx` with a table of contents and a web link to the Arcade. In the Reader the contents entries and the web link are
   underlined; choose a contents entry: the page with its heading; choose the web link: the default browser opens.
8. A Markdown work with `[x](https://…)` and `[y](#some-heading)`: both underlined, both followed. iPad and iPhone: a tap on a link
   follows it; a tap elsewhere at either side still turns the page. Mac: a drag across a link selects.
9. The Hall: an edition with a link — underlined and followed.
10. A PDF with a contents page and a web link: both followed. An EPUB: a note link and a web link followed (SP-271).
11. The Arcade: a Collection side by side — nothing under its name; select a work: its title appears under the name; select
    another: that one's. A carousel: its front work's title, selected or not; turn it: the title follows.
12. VoiceOver: the plate reads the Collection as before; a link in the readable reader reads as a link and activates.

## Progress

- 2026-12-09 — Planned (user, 2026-12-09: *"Yes, Plan 6b.  In addition I have a request.  In the Arcade, in a Colleciton, We need
  some additional features. …"*), with links inside documents added (user, 2026-12-09, quoted above). IDs from `next-id.py`: SP-273,
  T-0824–T-0827; T-0459 from the backlog. Q1–Q14 to rule.
- 2026-12-09 — ✅ Q1–Q14 ruled as recommended (user, 2026-12-09: *"As recommended"*): one Sprint; marks linked from a project's scene or object (`cites`, a new `quotes`), the Arcade World bound on the first link, open projects only; links seen from both ends; Copy as Quotation by the core; `scrivi_update_edge` and `page` moved onto `cites` notes; T-0805 stays in the backlog; `.docx` links kept for Arcade works only, followed underlined in the shared paged reader, EPUB done, PDF tried in the live pass; a Collection's title as a second line on its plate.
- 2026-12-09 — 🟡 Activated (user, 2026-12-09: *"Implement SP-273"*); T-0824–T-0827 and T-0459 in Task-active.
- 2026-12-09 — 🟠 **Implemented, Not Verified** (T-0824–T-0827, T-0459; file references in Task-active). Results: core **997/997**
  (ctest, `build-mactests`); Mac interop suite passed (454 Swift Testing tests, `** TEST SUCCEEDED **`); iOS tests passed (41, the
  iPhone 18 Pro simulator by ID); visionOS builds; `scripts/check-*.sh` all clean; no new warnings. **The live pass is the user's.**
  Deviations and readings, for the live pass to judge:
  - ⚠️ **A citation is stored *mark → object*** (Q2 said project → mark). `cites` reads *cites* / *documented by*, and a source is
    stored *source cites object* (`ObjectSourcesSection`); stored the ruled way, the Reader would have said *"documented by Myton"*.
    So the character reads *documented by “…” — The Book, p. 12* in its relations, and the mark *Cites Myton*. Live pass step 3
    amended to match. `quotes` and every other type run project → mark as ruled (*quotes* / *quoted in*).
  - **A mark's name in a project is its indexed name**, now “excerpt…” — *Work title*, label (`markName`), so Sources, the
    relations list and pending rows all show Q6's form with no new Swift. ⚠️ It is stamped when the mark is written: renaming the
    work leaves it stale until the mark is next edited (a `shortcut:` comment marks it).
  - **One more endpoint:** `scrivi_arcade_mark(appSupportRoot, markID)` → `{mark, work:{collectedID, title}}`, for Open in Reader
    (the edge carries only the mark's ID). Additive (R1).
  - **A refused citation binds nothing:** the scene check now runs before the Arcade World is bound.
  - **Open in Reader** opens the work *for reference* at the mark, so the saved reading place is not moved.
  - **Copy as Quotation on a selection** keeps the passage as a quotation mark, then copies it (the quotation is built from a mark).
  - **The note is edited with Edit Note… on a Sources row** (context menu; a long press on iPad and iPhone), not in the Cite… picker.
  - **The link glyph** in the Marks list reads every known project once per mark when the list opens (`shortcut:` comment).
  - **Readable marks** are ranges of the laid-out text: a Markdown work whose `[x](url)` brackets used to show now hides them, so a
    mark made on such a work before this Sprint may sit a few characters off.
- 2026-12-09 — ✅ **Q4 amended** (user, 2026-12-09: *"The Arcade lives next to the Keep.  We should call the entire structure the "Landing Page" to distinguish the window from the window's content.  Yes, make the changes as described."*): the live pass found that opening a project closes the Landing Page, so the
  Arcade and an open project are never up together (on iPad and iPhone, by construction). *Link to…* and Unlink now reach **every
  project on the Keep**, open or not, with the sandbox's grant held for the write (`ArcadeModel.withProject`, `ArcadeMarks.swift`); a
  new read-only `scrivi_list_scenes` gives a closed project's scenes (core and interop tests). Step 1 rewritten. **Term:** the
  *Landing Page* is the window; the Keep, the Hall, the Arcade and the Trunk are its content. Results: core **997/997**, iOS 41
  passed, visionOS builds, `scripts/check-*.sh` clean, the Mac app and its test bundle build. ⚠️ **The Mac interop suite was not
  run this time**: Inkwyn was running from Xcode, so the test host could not launch.
- 2026-12-09 — Step 6 rewritten (it asked to *Cite* in a project with no sources; *New Source…* makes the first one; the old-`page`
  half needs a project saved before SP-273, else skipped — `ArcadeCApiTests` covers it).
- 2026-12-09 — ✅ **Live pass passed on Mac, iPad and iPhone** (user, 2026-12-09: *"Steps 1-5 Pass on the Mac. … 7-12 pass."*;
  *"Step 6 passes on the Mac. all steps pass on iPad and iPhone"*).
- 2026-12-09 — ✅ **Closed** (user, 2026-12-09: *"Close SP-273"*); T-0824–T-0827 and T-0459 ✅ Verified, archived to `Tasks/Verified/`. ⚠️ Linux not built, CI not checked; the Mac interop suite last ran before the Q4 amendment.

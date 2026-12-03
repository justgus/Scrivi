---
sprint: SP-261
epic: EP-063
status: Planning
platform: Apple
created: 2026-12-03
---

# SP-261 — `[Apple]` [EP-063] S2: the Hall — pen-name tabs, the grid, Tell this story…, Read this Work, Return to Production…

**Status:** 🔵 **Planning** 2026-12-03 (user, 2026-12-03: *"Then Plan S2"*). ✅ Q1–Q10 ruled: Q8 as amended by the user, the rest as recommended (user, 2026-12-03: *"As recommended"*), Q6 = (a). Ready to activate.
**Epic:** [EP-063] → [`../Epics/Epic-EP-063.md`](../Epics/Epic-EP-063.md) — S2 of five (Epic Q1). The surface side of **H3–H7**;
feeds H14. Builds on [SP-260]'s core: `bibliographyTell`, `bibliographyListEditions`, `bibliographyGetEdition`, pen-name IDs.
**Carries:** [T-0770] the Hall surface · [T-0771] Tell this story… in the Keep and the manuscript · [T-0772] Read this Work ·
[T-0773] Return to Production… · [T-0774] the edition records its typography (core, additive — Q6 (a) ✅).
**Rulings it builds on:** I-Q5 (Read this Work), I-Q7 (grid now, arrangement S4), I-Q8 (visibility), I-Q11 (the Tell is quiet);
Epic Q2 (same Hall at every size), Q4 (where Tell is offered), Q6 (the text is the manuscript as the writer sees it).
**Size:** M–L — mostly SwiftUI; one small additive core field if Q6 (a).

## What reading the code found (2026-12-03, `main` at `e905d4d`)

1. **The Hall is a skeleton today:** `DestinationShell` (`Inkwyn/Views/KeepView.swift:33`) draws `SkeletonSurface` for every destination
   but the Keep. S2 replaces it for `.hall` only.
2. **The Keep already has the menus Tell joins:** the Folio's context menu (`WorkCard`, `KeepView.swift:439–464`) and the shelf spine's
   (`ShelfView.spineMenu`, `KeepView.swift:847`). The manuscript's File menu is `CommandGroup(replacing: .newItem)`
   (`Inkwyn/App/ScriviApp.swift:317` on the Mac, `:567` on iOS), with Export in `ImportExportCommands`.
3. **Opening a work by its project ID exists:** `AppEnvironment.ensureOpenAndShow(projectID:)` (`AppEnvironment.swift:691`), through
   `ProjectBookmarkStore.resolve(projectID:)`; it reports an unreachable project honestly. Return to Production uses it as is.
4. **Typography is per PROJECT, not per device:** `ProjectPreferences` keeps the face, size and indent in the project
   (`ProjectPreferences.swift:40–76`). An edition carries none of it, so a work whose project is gone has nothing to read in "the
   Manuscript View's typography" (I-Q5) — Q6.
5. **There is no read-only Markdown renderer:** the manuscript view draws scenes from an open project (`ManuscriptPresenter`), not
   a Markdown string. `MarkdownBlocks` parses headings and emphasis per block and can be reused; the reader needs its own small
   view (Q5).
6. **Editions that credit no pen name** (S1 Q6 ⚠️ "S2 decides where") have no tab of their own.

## Questions — ✅ Q1–Q10 ruled (Q8 as amended by the user; the rest as recommended (user, 2026-12-03: *"As recommended"*); Q6 = (a))

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The tabs.** | One tab per pen name, in the pen-name menu's order, the default first; equal status (H5). An edition appears in every credited pen name's tab, as one edition. A coauthored edition is the same object in each. |
| **Q2** | **Editions that credit no pen name** (finding 6). | An "Uncredited" tab, last, shown only while it holds an edition. Nothing is lost or hidden, and it disappears once a pen name matches. |
| **Q3** | **The grid before S4.** | A regular, scrollable grid of covers, newest Tell first; no reordering, Groups or search until S4. A cover is the edition's `artwork.png`, or a plain title card (title, subtitle, byline) when it has none; title and date beneath. Two editions of one work are two covers (H4). |
| **Q4** | **Tell this story… — where and how.** | "Tell this Story…" in the Folio's and the shelf spine's context menus, in the File menu after Export (the focused project), and from the Hall's own Tell a Story button (Q8). A sheet confirms what will be preserved — title, subtitle, word count, the credited authors and which pen names' tabs it joins — with Cancel and Tell. Quiet (I-Q11): afterwards a short confirmation, no navigation; the Hall refreshes when shown. |
| **Q5** | **Read this Work.** | A separate read-only window (a sheet on iPhone): the edition's Markdown drawn with `MarkdownBlocks` for headings and emphasis, in the typography of Q6. Its scroll position is kept on this device (UserDefaults, by edition ID — presentation stays on the device, R3). Double-click (tap on iPad and iPhone) or the context menu opens it. |
| **Q6** | **Whose typography the reader uses** (finding 4). | **(a)** The Tell records the project's face, size and indent in the edition (an additive, optional `typography` field — [T-0774]); the reader uses it, else the defaults. So a work reads as it was written even when its project is gone. (b) The defaults always — no core change, but not "as the writer saw it". |
| **Q7** | **Return to Production….** | In the cover's context menu only when `ProjectBookmarkStore` can resolve the edition's `source.projectID`; it calls `ensureOpenAndShow`. The edition is untouched. If the project is gone by then, the existing message says so. |
| **Q8** | **The empty Hall — ✏️ amended by the user (2026-12-03: *"I think I need the empty Hall to be more like the Keep.  With a Button that says \"Tell a Story\" that will bring up a list of Works currently in the Keep.  The writer selects one and the ceremony begins."*).** | A **"Tell a Story"** button near the bottom, as the Keep's Begin a Story (`KeepView.swift:187`, §3.7). It opens a list of the works in the Keep (title and author, the Shelf included), and choosing one opens Q4's confirmation sheet: the "ceremony". The glyph, name and invitation stay above an empty grid. ✅ Confirmed (user, 2026-12-03: *"Yes to both"*): (i) like the Keep's button, it **stays when the Hall has editions**; (ii) **shelved works are listed**. The destination menu also gets "Tell a Story…". The list is empty, with a line saying so, when the Keep is. |
| **Q9** | **iPad and iPhone** (Epic Q2). | The same Hall: at compact width the tabs become a pen-name picker; the grid reflows; long press opens the context menu; Read this Work is a full-screen sheet on iPhone. |
| **Q10** | **Accessibility** (H14). | VoiceOver reads each cover as "title, by authors, told on date"; each tab names its pen name; every action is in the context menu and the menu bar; Reduce Motion: no transitions. |

## Acceptance criteria

- **AC1** — the Hall shows one tab per pen name (plus "Uncredited" when needed), each with its editions; a coauthored edition appears
  in each credited pen name's tab as the same edition; nothing appears in a tab it does not credit (H5; Q1, Q2).
- **AC2** — Tell this Story… from the Folio, the shelf spine, the File menu, and the Hall's Tell a Story button (through its list of the Keep's works) confirms what it will preserve, makes one edition, and
  the new cover appears in the right tabs; a failure says so and leaves no cover (H3; Q4, Q8).
- **AC3** — editing, renaming or re-arting the work after a Tell changes no cover or text in the Hall; a second Tell is a second cover
  (H4).
- **AC4** — Read this Work shows the edition's text read-only, in its typography (Q6), headings and emphasis drawn, and reopens at the
  position it was left (H6; Q5).
- **AC5** — Return to Production… is offered only when the project can be found, opens it, and changes nothing in the edition; a
  project removed after the menu was shown is reported, not crashed on (H7; Q7).
- **AC6** — VoiceOver names editions and pen names; every action has a menu command (H14; Q10).
- **AC7** — interop tests for whatever logic is not drawing (tab membership, cover order, the reader's position key, T-0774);
  the Mac suite passes; live passes on the Mac, iPad and iPhone; CI green.

## Build order

1. [T-0774] (Q6 (a)): the typography field, its core test and binding.
2. [T-0770] the Hall model and surface: tabs, grid, covers, the empty state.
3. [T-0771] Tell this Story…: the sheet and its three entry points.
4. [T-0772] Read this Work.
5. [T-0773] Return to Production….
6. Live passes: Mac, iPad, iPhone.

## Progress log

- **2026-12-03** — planned (user, 2026-12-03: *"Then Plan S2"*). Q1–Q10 to rule.
- **2026-12-03** — Q8 amended by the user: the Hall gets a Tell a Story button that lists the Keep's works; the chosen work goes to the Tell sheet. Its two details are confirmed below.
- **2026-12-03** — Q8's two details confirmed (user, 2026-12-03: *"Yes to both"*): the button stays when the Hall has editions, and shelved works are listed. Q1–Q7, Q9 and Q10 are still to rule.
- **2026-12-03** — ✅ Q1–Q7, Q9, Q10 ruled as recommended (user, 2026-12-03: *"As recommended"*); Q6 = (a), so T-0774 is in scope. Ready to activate.

---
sprint: SP-261
epic: EP-063
status: Closed
platform: Apple
created: 2026-12-03
---

# SP-261 — `[Apple]` [EP-063] S2: the Hall — pen-name tabs, the grid, Tell this story…, Read this Work, Return to Production…

**Status:** ✅ **CLOSED** 2026-12-03 (user, 2026-12-03: *"Yes, verify and close"*) — T-0770–T-0774, T-0776, T-0777 and I-0391, I-0392 ✅ Verified; the live pass complete on Mac, iPad and iPhone (steps 1–15; 15 on the Mac only — no duplicate was left to reach elsewhere); core 943 test cases, the Mac interop suite 411/411, the iOS app builds; ⚠️ CI not yet run (nothing committed at the close). Was 🟡 Active 2026-12-03 (user, 2026-12-03: *"committed and pushed.  Implement SP-261."*).
**Epic:** [EP-063] → [`../Epics/Closed/Epic-EP-063.md`](../../Epics/Closed/Epic-EP-063.md) — S2 of five (Epic Q1). The surface side of **H3–H7**;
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
- **2026-12-03** — 🟡 **ACTIVE** (user, 2026-12-03: *"committed and pushed.  Implement SP-261."*) and built: T-0774 (core `typography`, `BibliographyCApiTests`), T-0770–T-0773 (`HallModel.swift`, `HallView.swift`, entry points in `KeepView.swift`, `ProjectArchiveFlow.swift`, `EditorView.swift`). Core ctest 942/942, Mac interop 410/410, iOS 41/41. ⏳ The live passes and CI.
  - ⚠️ **Two deviations to rule at the live pass:** (1) the Tell's "short confirmation" is the sheet's own last state ("… was told. It is in the Hall." and Done), so it shows in whichever window asked — not a toast; (2) on **iPad** Read this Work is a sheet, not a separate window (the iOS app is single-scene; Q5 names a window only on the Mac).
  - ℹ️ The visionOS target already failed to build before this Sprint (`EditorView.swift:590`, `ManuscriptStructure.swift:996`, `ManuscriptUITextView.swift:446`); nothing in it is the Hall's. Epic Q2: no visionOS.

## Live pass (Mac, then iPad, then iPhone)

1. With no editions, the Hall shows its glyph, name and invitation, and **Tell a Story** near the bottom (Q8).
2. **Tell a Story** lists every work in the Keep, the Shelf's included, with title and author; a work the Keep cannot reach is dimmed. Choose one: the sheet shows title, subtitle, words, the credited authors and the tabs it joins (Q4).
3. **Tell**: the sheet says it was told; Done. No navigation. The cover appears in each credited pen name's tab, newest first (AC1, AC2).
4. A coauthored work (two pen names) appears in both tabs; a work crediting no pen name appears under **Uncredited**, last, which is gone when there is none (Q1, Q2).
5. **Tell this Story…** from a Folio's context menu, from a shelf spine's, and from File ▸ Tell this Story… in a project window: each makes one edition (AC2).
6. Edit, rename and re-art a told work; the Hall's cover and text are unchanged. Tell it again: a second cover (AC3).
7. Double-click (tap on iPad and iPhone) a cover, or its context menu ▸ **Read this Work**: the text read-only, headings and emphasis drawn, in the project's face and size. Scroll, close, reopen: it opens where it was left (AC4).
8. A project with a chosen typeface and size, told: its reader uses them; a project without: the defaults (Q6).
9. **Return to Production…** is offered only when the project can be found and opens it; the edition is unchanged. Move the project away after showing the menu, then choose it: a message, no crash (AC5).
10. The destination menu (the Hall's glyph): Tell a Story…; with a cover chosen, Read this Work and Return to Production… (Q10).
11. VoiceOver: a cover reads "title, by authors, told on date"; the pen-name control names each pen name (AC6).
12. iPhone: the tabs are a picker; long press opens the context menu; Read this Work is full screen (Q9).


### Live pass — Mac, first run (user, 2026-12-03)

| Step | Result |
|---|---|
| 1, 2, 8, 11 | ✅ pass |
| 3 | ✅ pass — ℹ️ the user could not check the Bibliography World on disk: no path to it is shown (it lives in the app's container). |
| 4 | ❌ A co-author not in the pen-name menu at the Tell leaves the edition with the first author only; adding the co-author afterwards did not move it; a second Tell made a second edition, again with the first author only (the summary reads the authors from disk — so the co-author was not on disk at the second Tell). The duplicate cannot be removed (withdrawing an edition is the Trunk's, by I-Q8 — not built). Then: *"the project's earlier writes have not landed yet…"*, and the work dimmed in the Keep. ⏳ Needs the full message and the steps. |
| 5 | ❌ A cover's artwork (*The Twisted Remains of Myself*) was not clipped. ✅ Fixed (not verified): `EditionCover` fixes its 2:3 frame first and lays the art over it. |
| 6 | ❌ Relinking *The Brightness of Entropy*'s world: the open panel went into the `.inkwynworld` package instead of choosing it ("this used to work"); then the same "earlier writes have not landed" error. ℹ️ That project's world binding still names the Linux path `/mnt/scrivi-worlds/Alpha Centauri.scrivworld`. ✅ Cause found (not this Sprint's code): both Locate… and Add Existing World (user, 2026-12-03). An old build, `~/Desktop/Scrivi-Probe-Build/Scrivi.app`, is still registered with Launch Services and declares `com.caposoft.scrivi.world` with the OLD suffix `.scrivworld`; its declaration wins, so `.inkwynworld` is an unknown type (`dyn.…`) or a plain folder, and the panels (which filter on that type) treat the package as a folder. Remedy: unregister or delete that build; no code change. ✅ Unregistered by the user 2026-12-03 (`lsregister -u`); afterwards every `.inkwynworld` reads as `com.caposoft.scrivi.world` and `.inkwyn` as `com.caposoft.scrivi.project` (the project had read as a plain folder too). ⏳ Re-try Locate… in the app. |
| 7 | ❌ **New requirement:** the reader should be **paginated** (one page at a time; swipe left/up for the next page, right/down for the previous), not scrolled. ✅ Ruled (user, 2026-12-03): a later Sprint — **[T-0775]** in the backlog. SP-261's scrolling reader stands. |
| 9 | ❌ Offered and chosen, but failed with "earlier writes have not landed" — same cause as 4 and 6. |
| 10 | ❌ A cover could not be deselected. ✅ Fixed (not verified): a click or tap off every cover deselects; Escape too on the Mac. |
| 12 | ⏳ not run |

- ℹ️ **Wish (user):** a two-finger swipe between the Keep and the Hall. Not in this Sprint's scope — **[T-0778]** in the backlog.
- ⚠️ **The common cause of 4, 6 and 9:** the core refuses a Tell or an open only when the project's **write queue is already held** — a save or structural write failed with an I/O or permission error and is being retried (`WriteQueue.cpp:223`). The Tell did not cause it; it reported it. ✅ **Found from the user's console: [I-0391]** — closing a window opened from the Keep released the project's access before its last save, so that save held the queue. Fixed (not verified) in `ProjectSession.close()`. Step 4's co-author is to be re-checked after it: the co-author's write was likely refused by the same held queue. ✅ **The co-author is [I-0392]** (user ruling 2026-12-03): a co-author not on the pen-name menu had no tab; the Tell now adds them to it. Fixed, not verified.

### Live pass — Mac, second run (user, 2026-12-03)

✅ **Steps 1–12 all pass** (user, 2026-12-03: *"At this point in time Live Pass Steps 1-12 all pass."*), after [I-0391], [I-0392],
the cover clip (step 5), the deselect (step 10) and the Launch Services fix (step 6). New from this run, to the backlog:
- **[T-0776]** an edition says which edition it is ("2nd Edition").
- **[T-0777]** a Tell that changes nothing makes no edition; byte-identical editions (*The River of Time*'s two) can be collapsed.

✅ **Both brought into SP-261** (user, 2026-12-03: *"Build in SP-261"*), as recommended: the number is counted when listed, never
stored; duplicates are removed only on confirmation, and only while still duplicates. 🟠 Implemented - Not Verified — see
`Task-unverified.md`. Core 943 test cases pass; the Mac interop tests pass (411, the new one included); the iOS app builds.

**Live pass additions (Mac, then iPad, iPhone):**
13. Tell a work unchanged since its last edition: the sheet says nothing has changed and no edition was made; no new cover.
14. Change it and Tell again: the new cover reads "2nd Edition · <date>"; Read this Work's title says "2nd Edition"; VoiceOver too.
15. With *The River of Time*'s identical pair: the destination menu offers **Remove Duplicate Editions…**; the dialog names the
    later one and what it repeats; Cancel keeps both; Remove leaves one, and the menu item is gone.

### Live pass — steps 12–15 (user, 2026-12-03)

| Step | Mac | iPad | iPhone |
|---|---|---|---|
| 12 | — | — | ✅ pass |
| 13 | ✅ | ✅ | ✅ |
| 14 | ✅ | ✅ | ✅ |
| 15 | ✅ | ⏸ not reachable | ⏸ not reachable |

ℹ️ Step 15 could not be run on iPad or iPhone: the Mac's run removed the only duplicate, and the Tell can no longer make one
(T-0777). The removal is the same core endpoint on every platform; only its menu item and dialog differ there.
✅ Steps 1–11 pass on iPad and iPhone too (user, 2026-12-03: *"Yes, all passed"*). **The live pass is complete on all three.**

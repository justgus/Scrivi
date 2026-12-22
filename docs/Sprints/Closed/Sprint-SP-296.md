---
sprint: SP-296
epic: EP-065
status: Closed
platform: Apple + ScriviCore
created: 2026-12-17
---

# SP-296 — `[Apple]` [EP-065] S3: the Scriptorium — the Trunk's surface, its Ground, search that gathers, and admission

**Status:** ✅ **CLOSED** 2026-12-19 (user, 2026-12-19: *"Step 6 passes, close"*) — live pass steps 1–6 pass, findings 1–5 ✅ Verified; CI green: Scrivi Apple CI at `d69a926b` (run 50578626699); ScriviCore (run 50497691058) and Linux App (run 50497691089) at `67e789fa` (not triggered by `d69a926b`). T-0906–T-0910 ✅ Verified → [`../../Tasks/Verified/Task-verified-0906.md`](../../Tasks/Verified/Task-verified-0906.md). Activated 2026-12-17 (user, 2026-12-17: *"Activate and implement"*); Q1–Q11 ruled as recommended; created 2026-12-17 (user, 2026-12-17: *"Plan S3"*).

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · TR5 (and TR1–TR2's commands) · AC-T01–AC-T04,
AC-T25 · Epic rulings Q2, Q3, Q12, Q15, Q16.
**Tasks:** [T-0906] the polygon Ground · [T-0907] the corpus in the app (bindings, works, search across works) · [T-0908] the
Scriptorium surface and camera · [T-0909] gathering results and occurrences · [T-0910] admission: Set Aside…, Send a Copy…,
Retain, Resume Production.

## Goal

The Trunk is a destination the writer can open. Its surface — the Scriptorium — shows what rests there (set-aside works as their
Folios, passages as Fragments and Gatherings) over a flat polygon Ground that never moves with it. Typing a query searches every
work she can reach, gathers the matching objects into a compact arrangement with their occurrences, and lets everything else
recede; clearing it brings the surface back. She can pan and zoom it freely. She can set a whole work aside from the Keep and
resume it from the Trunk, and set aside or copy a passage from the Manuscript. Nothing a search touches changes.

**Not yet:** Discovery's weighting and Recompose… (S4), the Palimpsest an occurrence opens into (S5), Mosaics (S6–S7), Begin a
Story (S8), the Linux Trunk (its own Epic, R4).

## What reading the code found (2026-12-17, `main` at `cedb0dc0`)

1. **The Trunk is a skeleton.** `Destination.isBuilt` is false only for `.trunk` (`Inkwyn/App/KeepModel.swift:31`); no view exists.
   The interop test pins the built list (`Inkwyn/Tests/ScriviInteropTests.swift:9708`).
2. **The app has no binding for anything S1 and S2 built.** None of the ten `scrivi_trunk_*` endpoints is called from Swift;
   `KeepOp` has no `setAside` / `resume` (`ScriviEngine.swift:4065`); nothing calls the Hall's `withdraw` / `unwithdraw`.
3. **A set-aside work would show on the Keep today.** The Keep's model treats every work not on the Shelf as on the surface
   ([SP-294] finding). Once Set Aside… exists, the Keep must leave set-aside works out.
4. **Each destination's Ground is a pure core endpoint plus a Swift renderer** (`scrivi_keep_ground` → `KeepGround.swift`; the Hall's
   tree, the Arcade's sky). `keep_ground` draws circles, rings, arcs and orbits only; the Trunk's polygons (spec §6.4) are new.
5. **Only the app can reach a work** (security-scoped bookmarks; [SP-295] finding 3), so a search across works is the app calling
   `scrivi_trunk_search_work` once per work. Measured in [SP-295] (Release): the first search of a work whose history is not open
   reads its history and its index file — **422 ms** (Dumas) / **872 ms** (generated); a work with no index yet builds it —
   **1.1 s / 4.7 s**, with a large one-time memory peak. The core keeps ONE work's index in memory. A query over five Dumas-sized
   works would cost about two seconds as built.
6. **The Manuscript's cut is shared code** (`ManuscriptStructure.swift:587`, `cutAcrossScenes` at :752), so Set Aside of a passage can
   be an ordinary cut through the existing write path, as the spec requires.

## Questions — ✅ Q1–Q11 as recommended (user, 2026-12-17: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Searching across works** — finding 5. | **(a)** The app searches the works one at a time off the main thread, **streaming** each work's results onto the surface as they arrive; a newer query cancels the rest. **(b)** A small core addition: each work's **word list** (its index's words, ~1 MB) kept in memory for every work searched this session, so a work that cannot match a query's words is skipped without reading its history or index. Measured as it lands. Alternative: several whole indexes resident (≈130–300 MB each), or one merged corpus index (a redesign). |
| **Q2** | **Which matches of a work the Trunk shows.** The spec: historical material of every work is discoverable, but "do not imply current text of every non-admitted project is in the Trunk". | Works **in the Trunk** (set aside) and **Trunk entries**: every match. Works **not** in the Trunk (Keep, Shelf, Hall): only passages **no longer in their current text** (`inCurrentText` false) — what the Manuscript cannot show her. Alternative: every match, the current ones marked. |
| **Q3** | **The surface with no query** (Discovery is S4). | **Chronological by admission** as the interim order, newest first, laid out automatically; S4 adds Discovery and makes it the default. A Folio for each set-aside work; a **Fragment** for an entry up to ~150 words, a **Gathering** (layered leaves) above it — presentation classes only. Discovered results appear only while a query is active, until retained. |
| **Q4** | **What a result looks like** (AC-T03). | **One parent object per work** — its Folio with its real artwork and frontier (marked "in the Keep / on the Shelf / in the Hall" when not set aside) — with an occurrence count; expanding it lists each passage's context and citation (chapter › scene, when written, on how many branches). Entries match as themselves. Choosing an occurrence shows its context and provenance in the inspector; **Open in Palimpsest** arrives in S5 and is absent until then. |
| **Q5** | **Gathering and receding** (T04). | Matches are packed into rows by their actual sizes, most occurrences first, centred in the viewport; non-matches fade and drift out of the presented area and are not drawn while hidden; a large result set scrolls rather than shrinks. Clearing restores the previous arrangement and camera. Reduced motion: cross-fades only. |
| **Q6** | **The camera and semantic zoom** (T14, AC-T25). | Continuous zoom 10 %–400 %; pan on both axes (trackpad/scroll, drag on empty surface, pinch on iPad/iPhone). Three levels by on-screen size, not fixed zoom values: **overview** silhouettes and artwork, **normal** titles and counts, **detail** excerpts and provenance. **Fit All / Focus Selection / Actual Size** in the View menu (and the iPad keyboard), as the Keep's View menu is arranged. The query and the camera persist per device and come back on return. |
| **Q7** | **The Ground** (T07, O-02). | A new pure endpoint `scrivi_trunk_ground {seed, complexity}` → chamfered rectangles, triangles, pentagons and articulated derivatives with the Keep's drift, rotation and breathing fields, drawn by the Keep's renderer, fixed to the viewport, **no Weave**. Seed: the Trunk World's ID once it exists, a fixed seed before. Settings ▸ Trunk: Ground prominence, complexity, activity and rest, as the Keep's. |
| **Q8** | **Set Aside… and Send a Copy… of a passage** (AC-T02, Epic Q3, Q15). | From the Manuscript's Edit and context menus, for a selection **within one scene** (a selection across scenes is refused with a message in S3). Set Aside saves the entry first, then cuts the text through the shared cut path — **one undo** restores the text and removes the entry. Send a Copy only adds the entry (undoable). |
| **Q9** | **Set Aside… a whole work and Resume Production** (AC-T01, Epic Q2). | Set Aside… on a Keep tile's and a Shelf item's menu, with a short confirmation; a told work asks **Keep its Hall edition visible / Withdraw it** (withdraw reversible). The Keep's own undo reverses it. **Resume Production** on a set-aside Folio's menu in the Scriptorium returns it to the Keep where it was. The Keep (finding 3) leaves set-aside works out. |
| **Q10** | **A work with no index yet** — finding 5. | Built when a query first needs it, one work at a time, with "Indexing *title*…" on the surface; the query's other works keep streaming. Never two builds at once. |
| **Q11** | **Tests and the live pass** (Epic Q16). | Core tests for the Ground (determinism, kinds, bounds) and for Q1(b); Swift interop tests for every new binding; the live pass on the **Mac, iPad and iPhone** on a **copy** of dumas-prose-timelines-history (I-0150), with a set-aside work and entries. The Linux Trunk is not in this Epic. |

## Endpoints (additive, R1)

- `scrivi_trunk_ground(inputJSON)` — Q7. Pure, no I/O.
- Q1(b): the word-list prefilter — inside `scrivi_trunk_search_work` (a work that cannot match answers at once with
  `{"skipped": true}`), no new endpoint.

## Acceptance criteria

- [x] **AC1 — The destination.** The Trunk is built: in the destination menu and its order, with Discover a Story, a stationary
      search field and the glyph; an empty Trunk says so without placeholder content.
- [x] **AC2 — The surface (Q3, Q6, AC-T25).** Set-aside works as Folios with their real artwork and frontier, entries as Fragments
      and Gatherings; pan and zoom on both axes with three levels of detail; Fit All, Focus Selection, Actual Size; the Ground and the
      controls never move; the camera and query restored on return.
- [x] **AC3 — Search gathers (Q1, Q2, Q4, Q5, AC-T03, AC-T04).** A query searches every reachable work and the entries, matches
      gather with their occurrences (one object per work), non-matches recede, unreachable works are named; clearing restores the
      surface; no work's files change.
- [x] **AC4 — The Ground (Q7).** The polygon Ground from the core, deterministic, fixed in the viewport, no Weave, with its
      settings.
- [x] **AC5 — Admission (Q8, Q9, AC-T01, AC-T02).** Set Aside… and Resume Production of a whole work (and the Hall question);
      Set Aside… and Send a Copy… of a passage; Retain on a discovered occurrence; each undoable as Q15 rules.
- [x] **AC6 — Tests and passes (Q11).** Core and interop tests pass; the live pass on the Mac, iPad and iPhone; CI green.

## Build order

1. T-0906 — the Ground in the core, with its tests.
2. T-0907 — bindings, the Keep leaving set-aside works out, the word-list prefilter, search across works (measured).
3. T-0908 — the surface and camera; then T-0909 — gathering and occurrences.
4. T-0910 — admission commands.
5. Live pass.

## Implemented — 2026-12-17 (🟠 Not Verified)

**Core** (`ScriviCore/`):
- **T-0906** `src/trunk/TrunkGround.hpp/.cpp`, `scrivi_trunk_ground`: chamfered rectangles, triangles and pentagons, each with
  its outline (`points`, around its centre at angle 0), an orientation, sometimes a side left open or a concentric inset, and
  the Keep's drift / rotation / breathe; links between near neighbours. Seeded as the Keep's (`keep/Seed.hpp`), pure.
- **Q1(b)** `scrivi_trunk_search_work`: each closed work's word list (its index's two tables) is kept after it is first
  searched; while its history files are unchanged, a query its words cannot satisfy answers `skipped: true` at once. NOT never
  rules a work out; an OPEN work is never skipped. `couldMatch` in `trunk/Search.cpp`.
- **Q2** a request option `goneOnly`: only passages no longer in the current text, filtered BEFORE `total` and paging (so the
  app's counts are right). Additive.
- Tests (`TrunkSearchTests.cpp`, `[SP-296]`): the Ground (determinism, counts by complexity, kinds, points inside the
  circumradius, open sides valid, back to front, refused input); the skip (words, phrases, wildcards, AND / OR / NOT, Match
  Case, a changed work read again, an open work never skipped); `goneOnly`. **ctest 1059/1059.** Guard check 151/151.

**Apple** (`Inkwyn/`; new files `App/TrunkModel.swift`, `Views/TrunkView.swift`, in `project.pbxproj` for all three targets):
- **T-0907** bindings for all ten `trunk_*` endpoints and `trunk_ground` (visionOS stub matched), `KeepOp.setAside` /
  `.resume`, `KeepWork.setAsideAt`, `HallOp.withdraw` / `.unwithdraw`. The Keep's surface leaves set-aside works out
  (`surfaceWorks`; `setAsideWorks` newest first). `TrunkModel.search()` searches every work the Keep knows **one at a time**
  off the main thread, each work's results shown as it lands; a newer query cancels the rest; the entries are searched too;
  works in the Trunk show every match, the others `goneOnly` (Q2); an unreachable work is named under the field.
- **T-0908** the Trunk is a built destination (in the menu and the swipe's order); the Scriptorium: the polygon Ground fixed to
  the viewport (paused at Rest, Still, Reduce Motion, or the app inactive), no Weave; at rest, set-aside works as their Folios
  (the Keep's own `FolioShape`, its artwork and construction) and entries as Fragments (≤ 150 words) or Gatherings, newest
  admission first, packed into rows; pinch and drag to zoom (10–400 %) and pan; three levels of detail by on-screen width; Fit
  All / Focus Selection / Actual Size in View (Mac); query and camera kept per device. Settings ▸ Trunk (Ground activity,
  prominence, complexity, Rest; Restore Trunk Defaults), on the Mac and iOS.
- **T-0909** a query gathers one object per work (its count, and where the work is now), and the entries that match, most
  occurrences first, by size; the rest are not drawn; cross-fades (none under Reduce Motion); clearing restores the camera.
  Choosing a found work opens the inspector: each passage with its context (the match marked) and citation — chapter, scene
  (or "no longer in the manuscript"), when written, in how many versions, "no longer in the work".
- **T-0910** Set Aside… on a Keep tile's and a Shelf spine's menu — an ALERT (so iOS shows Cancel), reading the Hall first; a
  told work offers "Set Aside, Keep in the Hall" / "Set Aside and Withdraw from the Hall". Resume Production on a set-aside
  Folio. Set Aside to the Trunk / Send a Copy to the Trunk of a passage within one scene: Edit menu (Mac and iPad), the Mac
  editor's context menu, the iOS edit menu — shared in `ManuscriptStructure.sendSelectionToTrunk` (both hosts). The entry is
  saved first at the history's current event (pending typing committed first); Set Aside then deletes the passage as a `cut`
  history event, if the selection still holds what was sent, else the entry is taken back and nothing is cut. Across scenes:
  refused with a notice. Retain on an occurrence in the inspector (context menu, or swipe on iOS). Remove from the Trunk on an
  entry.
- Tests (`KeepShellTests`): the Ground binding; packing and the Fragment / Gathering rule; set aside → off the surface, into
  the Trunk, Resume → back; the search across works (gone-only in the Keep, every match once set aside, entries, a malformed
  query's error, Retain, Clear); Q8's undo rule. **Mac 484/484** (one run); **iOS 41/41**. Lint scripts all clean.

**Measured** (Release probe, copies; a closed work searched once, then):

| | Dumas (20,032 events) | Generated (107,730) |
|---|---|---|
| First search of the closed work | 430 ms | 889 ms |
| A query its words cannot satisfy (skipped) | **46 ms** | **45 ms** |
| A matching query, same work again | 54 ms | 82 ms |

⚠️ The 54 / 82 ms is the last work's index still in memory; across several works each still reads its own (the first-search
time) unless skipped. The skip's 45 ms is mostly the check that the history files are unchanged.

**Not done or done otherwise — for the live pass and your ruling:**
1. **Q8 — built 2026-12-18** (user, 2026-12-18: *"Build it before the pass"*): the window remembers each passage it set aside
   — the history events before and after the cut. An undo landing before the cut takes the entry back out of the Trunk; a redo
   landing on the cut puts it back (`ManuscriptStructure.followTrunkCuts`, test `trunkCutFollowsUndo`). ⚠️ For this window's
   session only: after reopening the work, undoing that cut leaves the entry. Send a Copy is still not undoable (no history
   event to tie it to); Remove from the Trunk takes a copy back out.
2. **Q9 the Hall withdrawal is on the Hall's own undo stack**, not with Set Aside's on the Keep's.
3. **Q10 the surface says "Searching *title*…", not "Indexing *title*…"** — telling them apart needs `trunk_index_status`,
   which reads the whole index file (SP-295 finding). One work at a time, so never two builds at once.
4. **Q6 pan on the Mac is drag only** — no two-finger scroll panning; pinch zooms. No keyboard shortcuts for Fit All / Actual
   Size: ⌘-digits belong to the copy buffers.
5. **Q5 the camera does not move when a query starts** (results begin at the surface's top left); Fit All shows them all.
6. **Found works not set aside show the Folio and its place, not "in the Hall"** — the Hall's editions are not read on the
   Trunk.
7. **visionOS** (user, 2026-12-18: *"The visionOS builds are broken"*) — two breaks, both mine, fixed: SP-293's Project
   Settings used `sizeClass`, declared for iOS only (`ProjectSettingsSheet.swift`, now every platform but the Mac), and this
   Sprint's Trunk used `.inspector`, which visionOS lacks (`TrunkView.swift`, left out there as the editor's is — so on
   visionOS a found work's passages are not shown). `InkwynApp-visionOS` builds; CI does not build visionOS (I-0253).
   **Warnings** (user, 2026-12-18: *"Warnings are errors in my house."*): visionOS warned twice — the stub's `trunkRemove`
   returned an entry where the real one returns nothing (the parity script checks names, not result types). Stub fixed. Clean
   builds of the Mac, iOS and visionOS apps and of the core (CMake, with tests): **no warnings**.
   **Linux** (user, 2026-12-18: *"The linux build is chock full of warnings."* … *"fix the 44 linux warnings."*) — none from
   this Sprint. CI (Qt 6.4) showed 44; the VM (Qt 6.10, GCC 15) 15 more. All fixed, clean VM build **0 warnings**:
   - 43 ignored `QTest::qWaitFor…` results and 13 ignored `QFile::open` results in the smokes: each now goes through the
     file's own `check`, so a wait that times out or a file that will not open FAILS the smoke (keep_smoke's existing
     `(void)` waits left as they were).
   - Two waits that had timed out silently, found that way, both in `arcade_reader_smoke.cpp`: §2's page loop expected a page
     number on its last turn, which crosses into the next chapter (test mistake, fixed); §7 followed `text/n1.xhtml`, which
     this book does not have (it is under `OEBPS/`) — so **the I-0423 check after it had never run**, passing because the
     reader was already in chapter 0. The href now comes from the reader's place; the check runs and passes (3/3).
   - `ManuscriptExport.cpp` and `ArcadeSkyCApiTests.cpp`: `snprintf` buffers GCC could not prove large enough, enlarged.
     `platforms/linux/src/KeepGround.cpp`: the deprecated `Qt::UTC` date form → `QTimeZone::utc()` (in Qt 6.4).
   - VM: core + Linux ctest 1064/1064; smokes 54/59 + the reader 3/3 after its fix. Not passing in that loop, none from
     these changes: `accessibility_smoke` (I-0346 timing check, intermittent: 2 of 3), `accessibility_atspi` (no AT-SPI
     bus over SSH), `dumas_world_fixture` and `keep_atspi` (need other arguments than the loop gives). Mac core 1059/1059
     (the parallel-only Bibliography test passes alone, 3/3). The VM's disk was full: 7 GB of my own unusable build
     folders in `~/Dev/Scrivi-wip` deleted; `~/Dev/Scrivi` untouched.
   - CI on `6b1722eb`: Linux App CI green with no compiler warnings. ScriviCore CI: Ubuntu's GCC (older than the VM's 15)
     flagged one more buffer, `HallTreeCApiTests.cpp:191`, enlarged after the push (⏳ next push). The macOS sanitizer job
     failed once at `ArcadeCApiTests.cpp:913` ("Associate a File…", untouched here) and passed on re-run: a flake, not
     diagnosed — its log was replaced by the re-run.

**The live pass** — on a **copy** of dumas-prose-timelines-history (I-0150), the Mac, iPad and iPhone:
1. The destination menu lists the Trunk; the swipe reaches it from the Arcade. Empty: "Nothing rests in the Trunk yet." and the
   polygon Ground moving slowly; Settings ▸ Trunk changes it at once; Rest stills it.
2. On the Keep, Set Aside… a work (Keep tile and Shelf spine): the alert shows Cancel; Cancel changes nothing; Set Aside takes it
   off the Keep; Edit ▸ Undo (the Keep's) brings it back; set it aside again. With a told work: both Hall choices appear;
   Withdraw takes its edition off the Hall.
3. In the Trunk the work shows as its Folio; its menu's Resume Production returns it to the Keep where it was.
4. In the Manuscript, select words within one scene: Set Aside to the Trunk cuts them; Undo brings them back AND takes the
   entry out of the Trunk; Redo cuts them again and the entry returns; Send a Copy leaves the text. A selection across a scene break is refused with a notice. Both appear in the
   Trunk as Fragments (a long one as a Gathering).
5. Search a word you deleted long ago: the work gathers with its count and "In the Keep"; choosing it opens the passages with
   their context and citation; Retain one; Clear restores the arrangement and camera. A word still in the text finds nothing
   from a work in the Keep, but everything once it is set aside. A malformed query (`garden AND (`) says where.
6. Pinch and drag; View ▸ Fit All, Focus Selection, Actual Size (Mac); the query and the camera come back after leaving and
   returning. Reduce Motion: cross-fades only, the Ground still.

## Live pass findings — 2026-12-19 (user; on `67e789fa`)

1. **The Trunk's search bar is half under the window's top on the Mac, out of full screen.** It sat 14 pt from the top; the
   Hall's picker and the Arcade's Find bar sit at 72. ✅ Moved to 72, its error notice below it (`TrunkView.swift:175`).
   ✅ Verified (user, 2026-12-19).
2. **Entering the Arcade takes about two seconds** — swiping from the Hall or the Trunk, or choosing it in the destination menu.
   ⚠️ **Not found by reading:** SP-296 changed nothing in the Arcade (`ArcadeView.swift` / `ArcadeModel.swift` untouched since
   `cedb0dc0`), and the Arcade is built afresh on each arrival (`DestinationShell`'s `switch`). ✅ **Found by the user's sample** (10 s, main thread ~3.3 s busy): every cover and its context
   menu, on every redraw, called `ArcadeModel.work(_:)` — a scan of the whole `works` list (~1.7 s) — and
   `ArcadeModel.externalName` — a Launch Services query per cover (~0.7 s). Now `work(_:)` reads an index rebuilt when `works`
   changes (it still reads `works`, so views keep observing it), and the "Open in …" name is asked once per file type
   (code `shortcut:`: a changed default app shows its new name on the next launch). ✅ Verified (user, 2026-12-19).
3. **Set Aside and Withdraw: Undo and Resume Production brought the work back but not its editions;** only the Hall's own undo
   did (the deviation recorded as item 2 above). ✅ Now as Q9 ruled: the withdrawal rides the **Keep's** undo, not the Hall's.
   `KeepModel.followSetAside` watches each Keep write: a work newly set aside with Withdraw chosen has its editions withdrawn
   (so redo too); a work leaving the Trunk — by Resume or the Keep's undo — has them shown again
   (`HallModel.setWithdrawn(ofProject:_:)`, which reuses the core's exact inverse within a launch). `HallArrangement` now
   decodes `withdrawn`. Test `setAsideWithdrawsEditions`. ⚠️ After a relaunch a returned edition rejoins its tabs where the
   Hall's normalization puts it, not its old place (code `shortcut:`). ✅ Verified (user, 2026-12-19).
4. **Set Aside from the Keep is the only way to take an edition out of the Hall.** As designed so far: the specification ties
   withdrawal to Set Aside (T01, Interaction Specifications §Hall "Withdraw visibility reversible"), and the Hall inventory's
   Q8 put no Withdraw in the Hall. ✅ The user (2026-12-19: *"there is no "Set Aside..." option for an edition in the Hall"*):
   **Set Aside…** at the end of an edition's menu, asking in an alert; it withdraws that one edition, on the **Hall's** own undo
   (`HallModel.setAside`, `HallView.swift`). In the test above. ✅ Verified (user, 2026-12-19). ⚠️ **No way back after a relaunch** except
   Set Aside and Resume of its work (which shows all the work's editions again): the Trunk does not list withdrawn editions.
5. **T-0739's Weave test failed most full Mac runs** (user: fix it, intermittent or not). Its cleanup of ended touches runs on
   the main actor, which the full parallel suite keeps busy; the test waited a fixed 0.3 s past the touch's span, then its
   "Off" half found the same leftover touches. Now it waits for the cleanup (up to 5 s); a late cleanup draws nothing, since
   an ended touch's envelope is already 0. ✅ Verified (user, 2026-12-19).

Checked 2026-12-19, before items 2, 4 and 5: Mac 485/486 (the one failure the pre-existing T-0739 Weave timing test), iOS 41/41; the Mac, iOS and
visionOS builds show no warnings. CI on `67e789fa`: ScriviCore green; Linux App CI failed `hall_smoke` §12 "less drawn without
it, once faded" (a pixel count after the Ground's fade; this push changed no logic there); ✅ green on re-run.
After items 2, 4 and 5: Mac **486/486, three full runs in a row** (T-0739's test passing each time; it had failed the runs
before); iOS 41/41; the Mac, iOS and visionOS builds show no warnings.

**Live pass — 2026-12-19 (user, on `d69a926b`): steps 1–5 pass; findings 1–5 ✅ Verified** (user, 2026-12-19: *"Live Pass Steps
1-5 all pass and all findings are verified fixed."*). Step 6 passes (user, 2026-12-19: *"Step 6 passes, close"*). CI on `d69a926b`: Scrivi Apple CI green (ScriviCore and Linux App CI last ran green on `67e789fa`).

---
sprint: SP-310
epic: EP-070
status: Closed
platform: Linux
created: 2026-12-25
---

# SP-310 — `[Linux]` [EP-070] S6: passages that follow their work, World objects, tags and To Dos

**Status:** ✅ **CLOSED** 2026-12-25 (user, 2026-12-25: *"all steps pass, verify and close on green"*); live pass complete on Linux. Linux App CI ✅ green at `fffff023`, both jobs, `trunk_follow_smoke` among them; ScriviCore CI ✅ green at `4921bfac` (the core has not changed since). Active 2026-12-25 (user, 2026-12-25: *"Activate and build"*). Was 🔵 Planning 2026-12-25 (user, 2026-12-25: *"Plan S6"*) — Q1–Q9 ✅ ruled as recommended (user, 2026-12-25: *"As recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — S6 of eight. Finishes **LT8**.
**Carries:** [T-0964] following a passage · [T-0965] Review, Adopt and Keep Mine · [T-0966] World objects · [T-0967] tags and To Dos.
**Reference:** the finished Mac (`Inkwyn/App/MosaicModel.swift`, `Inkwyn/Views/MosaicView.swift`), with [SP-301]'s rulings and [SP-302]'s Q14 and Q15.
**Size:** M — no core or Mac change planned (⚠️ the core did change: Q3, below); no new surface: marks on the tiles, three dialogs and one list.

## Goal

A passage in a Mosaic stays as she chose it, unless she asks it to follow its work. Then it says when the work has newer words, shows both, and changes only when she adopts them. A
Mosaic can also hold the characters, places and other World objects her story is about, each a pointer and never a copy. And she can give a passage or a note tags and To Dos, which
will go with it when she begins a story from the Mosaic (S7).

**Not yet, and not shown until it works:** *Begin a Story* (S7); the carved words, and the fade from one tab's Ground to another's (S8).

## What reading the code found (2026-12-25, `main` at `ff2c3716`; nothing built, run or measured)

1. **The core and the binding are done.** `trunkFollow` and the acts `follow`, `adopt`, `annotate` and the `object` tile are bound; `trunk_bridge_smoke` tests the first. Nothing in the
   Linux app calls them. The names of these acts for Undo are already there (`MosaicModel::titleOf`).
2. **⚠️ The Linux tile drops four things it is given:** whether it follows, the revision kept away, its tags and its To Dos (`tileOf`, `MosaicModel.cpp`). Nothing is lost in the Mosaic itself:
   each act sends only what changes. A World object made elsewhere is drawn today as a plain card with its name.
3. **⚠️ Looking for newer words reads the work's whole history,** so it must share the one queue ([SP-307] Q4), or it could hold up opening a project. The Mac looks again each time the
   app comes to the front. Over the network share that could be often and slow; not measured. (Q3)
4. **⚠️ The Landing Page is closed while a project is open,** so she always changes the passage and *then* comes back. `TrunkPage::load` runs at that moment but does not look at an open
   Mosaic again. It must, for followed passages and for World objects' names.
5. **A World object's name and picture come from `listObjects`,** read through the work it was added from, and its details from `openObject`. Both are bound. Its glyph is found from its kind as the
   Inspector finds it (`SceneInspector.cpp:480`), so no list of kinds is written here.
6. **The list to choose a World object from half exists:** the Trunk's World Criteria dialog has the search field and the list, but offers only what rests in the Trunk, and ticks instead of picking.
   The works behind this Mosaic's own passages have to be added, as on the Mac.
7. **⚠️ [SP-309]'s fault can come back here.** On the Mac, *Follow Its Work* on one of several chosen passages acts on that one alone, like the three commands in [I-0447]. (Q4)
8. **The Linux Inspector's tags and To Dos are plain text** (tags with commas, To Dos one to a line with `[x]`). The Mac's Mosaic has chips and a checklist. (Q8)
9. **⚠️ The Dumas copy shares its World files with the original:** both point at the same `Dumas-Characters-Places.inkwynworld`. Renaming a character through the copy would rename it in the original,
   so the live pass makes a small work with a World of its own for that (Q9).

## Questions — ✅ ruled as recommended (user, 2026-12-25: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint, or two?** | **One,** its four Tasks built in order. *Alternative:* following first, World objects and tags after: following sooner, at the cost of a second live pass. |
| **Q2** | **Following.** | **As the Mac** ([SP-301] Q1–Q5). **Follow Its Work** and **Stop Following**, on the tile's menu and by name on the bar at the foot. The tile keeps its words and says at its foot *Following*, *Newer revision*, *No longer in the work*, *Could not be traced* or *Work not available*, with *another branch* where that is so. |
| **Q3** | **When it looks** (findings 3, 4). | When the Mosaic opens, when the Landing Page comes back, and when Inkwyn comes to the front, as the Mac; each work read once, through the one queue, ahead of searches still waiting; *Looking for newer words…* at the foot while it does. **Measure first:** 50 followed passages of the Dumas copy, on the VM's disk and on the share. If a look repeated on the share takes more than **2 s**, I bring you the figures and a choice before going on. |
| **Q4** | **Several chosen** (finding 7). | **Follow Its Work** and **Stop Following** act on every chosen passage, as one act, as [SP-309]'s step 8 now does. **Review…**, **Look** and **Tags and To Dos…** are for one tile. The Mac keeps what it does; ✅ added to [I-0447]. |
| **Q5** | **Review…** | A window of its own on the tile's menu, on the bar, and by clicking *Newer revision*: her words and the work's newer ones side by side, each with its date, no marks between them; one above the other when it is narrow. **Adopt**, **Keep Mine** and **See It in the Spyglass** under each. The Spyglass is its own window on Linux, so Review can stay open beside it. |
| **Q6** | **Adding a World object** (finding 6). | **Add World Object…** in the Mosaic's bar and the destination menu: a list by kind with a search field; **Return** or a double-click adds one to the middle of the view and closes it, as the Mac. ⚠️ Only objects tied to a scene of these works are offered, also as the Mac. |
| **Q7** | **A World object's tile.** | A rounded plaque, unlike a passage or a note: its kind's glyph, name and kind; *Not available* when it cannot be reached. **Look**, a double-click or **Return** opens its picture and written details, read-only. It moves, connects and is removed like any tile; it cannot join the order; nothing here changes a World. |
| **Q8** | **Tags and To Dos…** (finding 8). | **The Mac's panel, not the Inspector's text fields:** tags as chips, those of the source scene offered to add; To Dos as a checklist to tick, edit, reorder with buttons, and remove. Each change is one act, so Undo and Earlier States have it. The tile shows its tags and *2 to do* or *All done* at its foot, never over its words. |
| **Q9** | **Tests and the live pass** (finding 9). | A new `trunk_follow_smoke`, in CI: a change inside, before and after a passage; Adopt, Undo, Keep Mine and a later change; removed, brought back, a work moved away; several passages in one act; a World object added, renamed, out of reach and refused by the order; tags and To Dos through Undo and a restart; every source file and World the same before and after, but for the edits the test makes itself. The live pass on `scrivi-vm`: Dumas on a **copy** (I-0150), and ⛔ renaming and moving only in a small work with a World of its own. |

## Acceptance criteria

- [x] **AC1** — [T-0964] following as Q2; a change inside the passage is said and one outside is not; no tile's words change unless adopted; an existing Mosaic opens unchanged.
- [x] **AC2** — [T-0964] it looks as Q3, never two histories at once, and the window answers meanwhile; Q3's figures recorded and its limit kept, or your choice built.
- [x] **AC3** — [T-0965] Review as Q5; Adopt is one act and Undo brings the old words back; Keep Mine quiets that revision and a later change is said again.
- [x] **AC4** — [T-0966] World objects as Q6 and Q7; a renamed one shows its new name; one out of reach keeps its last name; no World file changes; none in the order.
- [x] **AC5** — [T-0967] tags and To Dos as Q8, each change one act, kept after a restart; none covers a tile's words.
- [x] **AC6** — on several chosen tiles, every command that can apply to them all does (Q4).
- [x] **AC7** — every gesture a command by name; marks, World objects, tags and To Dos read out by AT-SPI; no command edits a passage's words; kinds only from the core.
- [x] **AC8** — the smoke in CI; every Linux smoke and ctest green on `scrivi-vm`; it compiles on Qt 6.4 before the first push; the live pass; CI green.

## Build order

1. Q3's measurement, with a small tool that asks the core alone. 2. T-0964: the tile's four fields, the look, the marks. 3. T-0965. 4. T-0966. 5. T-0967.
6. Pictures of the app at two sizes, Light and Dark (they found what the smoke missed in [SP-309]). 7. Every Linux smoke, then the live pass, its steps written against what was built, each naming its place.

## Q3 — the core reads only what changed

User, 2026-12-25: *"Fix it in the core"* (choice (a) in the log). `keptOrder` (`scrivi_c_api.cpp`, there since [SP-308]) now keeps each chapter folder's scene files and reads again only the folders whose
time changed, side by side; `scrivi_trunk_follow` uses it. Before, it opened all 1,206 files for every look. Test: *"the manuscript's order is read again only where its folders changed"* (`TrunkFollowTests.cpp`).

50 passages of the Dumas copy, over the share:

| A look | Before | Now |
|---|---|---|
| The first after starting | 19 s | 1.2 s |
| Again, nothing changed | 19 s | **0.03–0.07 s** |
| After one scene file changed | 19 s | 1.15 s |
| ⚠️ After a real edit (history and scene both written) | 19 s | **2.5–3.4 s** (three edits) |

⚠️ **After a real edit it is over the 2 s of Q3**, and over the "about 1 s" I gave with the choice: that figure left out the undo history, which is read again whole. It happens once per edit, off the window, with
*Looking for newer words…* at the foot. Reading both at once might save about a second (an estimate); it is not done, because the history would then be opened before the work is known to be there ([I-0443]).
✅ **Accepted as it is** (user, 2026-12-25: *"Accept it"*).
Two things said with the choice were wrong: the first look is not 19 s any more, and later Spyglass pages were quick already ([SP-308]).

## What was built (2026-12-25)

- **[T-0964]** `MosaicModel`: the tile's follow, seen, tags and To Dos; `lookAgain` when a Mosaic opens, when the Landing Page comes back and when Inkwyn comes to the front, each work once through
  `HistoryGate`. Marks at the tile's foot; **Follow Its Work** / **Stop Following** for every chosen passage, one act.
- **[T-0965]** Review, **[T-0966]** Add World Object… and Look, **[T-0967]** Tags and To Dos…: `MosaicPanels.cpp`.
- **The words end above the foot**, on a card and on a note. Where the marks and the tags do not fit side by side they take two rows; tags are shortened before *2 to do* is.
- **Tests.** `trunk_follow_smoke`, new, in CI. Two faults found on the way and fixed: a Mosaic reopened at launch before the Keep had read where its works are said *Work not available* and went on saying it
  (1 run in 24 under load; 48 of 48 since); and *Not available* was cut off on a World object's plaque (seen in the pictures).

## Live pass — Linux, on a COPY (I-0150)

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, then pull and build `~/Dev/Scrivi`. Steps 1–13 use a small new work with a World of its own; ⛔ rename nothing in the Dumas copy, whose World is
the original's too. The Landing Page (the Keep, the Trunk) is never up beside a project: close the project's window to come back to it.

1. **A small work, in the Keep.** Make a new work, `Lamplight`. In its manuscript write three sentences: `Night fell. The cat sat by the door. Rain came down the lane.` From the menu bar choose **Project ▸ Manage
   Worlds…**, type `Westmarch` in *New world name*, press **Create…** and choose your home folder. In the Inspector's **Worldbuilding** tab make a new character, `Abel`, in that scene. Close the project's window.
2. **Into a Mosaic, in the Trunk.** In the Keep, choose *Lamplight*'s Folio ▸ **Set Aside…**. In the Trunk press **Build a Mosaic**; go back to *The Trunk*'s tab, right-click *Lamplight* ▸ **Look Back Through the
   Spyglass**. Select `The cat sat by the door.` ▸ **Add to Mosaic…** ▸ the new one. Do the same with `Rain came down the lane.` Close the Spyglass and open the Mosaic's tab.
3. **Follow, in the Mosaic.** Click one passage, Ctrl-click the other, right-click either ▸ **Follow Its Work**. Both say *Following*. Press **Undo**: neither does. Press **Redo**.
4. **A change outside them.** In the Trunk, right-click *Lamplight* ▸ **Resume Production**. Open it from the Keep, change `Night fell.` to `Night fell early.`, wait a few seconds, close the project's window. In
   **the Trunk**, open the Mosaic: both still say *Following*.
5. **A change inside one.** Open *Lamplight* from the Keep, change `sat` to `slept`, wait a few seconds, close its window. In the Mosaic the cat's passage says *Newer revision*, and its words have not changed.
6. **Review, in the Mosaic.** Click *Newer revision* on the tile. Yours is at the left, the newer at the right. Press **See It in the Spyglass** under one: both windows stay open. Press **Adopt**: the tile has the new
   words. Press **Undo**: yours are back.
7. **Keep Mine, in the Mosaic.** Right-click the cat's passage ▸ **Review…** ▸ **Keep Mine**: it says *Following*. Change `slept` to `purred` in *Lamplight* as in step 5: it says *Newer revision* again.
8. **Removed.** In *Lamplight* delete `Rain came down the lane.` and close its window. In the Mosaic that passage says *No longer in the work* and keeps its words.
9. **A World object, in the Mosaic.** Press **Add World Object…**, type `abe`, press **Return**. *Abel* is a rounded plaque in the middle. Double-click it: what is written of him opens, and nothing there can be changed. Right-click
   it: there is no **Add to the Order**.
10. **Renamed.** In *Lamplight*, rename *Abel* to `Abelard` in the Inspector and close its window. In the Mosaic the plaque says *Abelard*.
11. **Out of reach.** Quit Inkwyn. In the file manager, rename the folder `Lamplight.inkwyn` (where you made it in step 1) to `Away.inkwyn`. Start Inkwyn and open the Mosaic in the Trunk: the passages say *Work not available*, the plaque says
    *Not available*, and all keep their words and name. Quit, rename the folder back, start: all is as it was.
12. **Tags and To Dos, in the Mosaic.** Right-click a passage ▸ **Tags and To Dos…**. Add a tag and three items; tick one, move one up, change one's words, remove one; press **Done**. The tile's foot says the tag and what is left to do,
    and covers none of its words. Press **Undo** a few times: each change goes back by itself. Do the same on a note.
13. **A restart.** Quit Inkwyn and start it. In the Trunk, the Mosaic has its marks, tags, To Dos and *Abelard*.
14. **Over the share, with the Dumas copy.** The copy is `/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name). In the Trunk's *The Lantern* (from [SP-309]),
    right-click a Dumas passage ▸ **Follow Its Work**. *Looking for newer words…* may show for a few seconds; the window answers meanwhile. Switch to another app and back: nothing is slow.
15. **By keyboard only, in the Mosaic.** Arrows choose a tile; the **Menu** key has **Follow Its Work**, **Review…**, **Look** and **Tags and To Dos…**; **Return** on *Abelard* opens him.
16. **How it looks.** Light and Dark, and the Landing Page made narrow: nothing at the foot of a tile, or in Review, is cut off.
17. **By ear, if Orca is on.** Each tile is read with its mark, its tags and what is to do.

### Result — 2026-12-25 (user)

**Passed:** 1–17 (user, 2026-12-25: *"all steps pass, verify and close on green"*). The app is the same at `4921bfac` and `fffff023`; only a test changed between them.

## Progress log

- 2026-12-25 — 🔵 Planned (user, 2026-12-25: *"Plan S6"*): findings 1–9, Q1–Q9, T-0964–T-0967 filed. Nothing is built or measured yet.
- 2026-12-25 — ✅ Q1–Q9 ruled as recommended (user, 2026-12-25: *"As recommended"*). Still 🔵 Planning.
- 2026-12-25 — 🟡 Activated (user, 2026-12-25: *"Activate and build"*).
- 2026-12-25 — ⏸️ **Q3 measured; over its limit, so stopped before building, for the user's choice.** 50 passages of the Dumas copy (93 sessions, 1,180 scenes) on `scrivi-vm`:
  a repeated look takes **0.08 s** on the VM's disk and **18.6–18.9 s** on the share, every time (limit 2 s). Cause: `scrivi_trunk_follow` asks which scenes the manuscript still has, and
  `ManuscriptOrderResolver::resolve` opens every scene's file for it, one after another; the Spyglass's first page (`trunk_work_at`, 18.8 s) does the same. The history itself is quick. Measured on the share:
  the size and date of all 1,206 files **0.8 s**; the history's three files 0.06 s; the scene files read eight at a time 4.7 s. Choices: **(a)** the core remembers each scene file it
  has read and opens only those whose size or date changed (expected about 1 s, also after an edit; the first look after starting still about 19 s); **(b)** the app looks again only when the work's
  history has changed (about 0.1 s when not, still about 19 s after each edit; no core change); **(c)** as it is.
- 2026-12-25 — ✅ Choice (a) (user, 2026-12-25: *"Fix it in the core"*): built and measured, figures under *Q3* above. ⚠️ A look after a real edit is 2.5–3.4 s, over Q3's 2 s.
- 2026-12-25 — T-0964–T-0967 → 🟠 Implemented - Not Verified. Tests: all 64 Linux smokes and 1,093 core tests on `scrivi-vm`; on the Mac 1,088 core, 513 macOS and
  47 iOS tests; the app compiles on Qt 6.4 and its follow, Mosaic and search smokes pass there. Pictures looked at in Light and Dark at two sizes. ⏳ The live pass, CI.
- 2026-12-25 — ✅ Q3: 2.5–3.4 s for the look right after an edit, over the share, is accepted (user, 2026-12-25: *"Accept it"*); no further change.
- 2026-12-25 — ❌ Linux CI failed at `4921bfac`, in the Keep smoke's §9 (ScriviCore CI passed); the steps after it, `trunk_follow_smoke` among them, did not run. The test's fault, not the app's, and not
  this Sprint's: the first Folio lands at a random place, in front, and there it covered the middle of the second, so the drag took the first. Forcing that overlap gives CI's two failures exactly (3 of 3);
  with the second brought to the front first, the same overlap passes (3 of 3). ⏳ CI on the next push.
- 2026-12-25 — ✅ **Closed** (user, 2026-12-25: *"all steps pass, verify and close on green"*). Linux App CI ✅ green at `fffff023`, both jobs, `trunk_follow_smoke` among them; ScriviCore CI ✅ green at `4921bfac` (the core has not changed since).

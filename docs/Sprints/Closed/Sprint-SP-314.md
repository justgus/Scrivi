---
sprint: SP-314
epic: none
status: Closed
platform: Cross
created: 2026-12-30
---

# SP-314 — `[Cross]` Two versions of a work, one in the Keep and one in the Trunk; the destinations first in the menu; Linux tidying

**Status:** ✅ **CLOSED** 2026-12-30 (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*); T-0977–T-0980, [I-0361], [I-0368], [I-0445], [I-0451], [I-0452], [I-0453], [I-0454] and [I-0455] ✅ Verified. Live pass ✅ on Linux, the Mac, iPad and iPhone; CI ✅ on `82224c00` (Linux app) and `5873ffd3` (core, Apple). Active 2026-12-30 (user, 2026-12-30: *"Q9-Q13 as recommended now and build it."*). Was 🔵 Planning 2026-12-30 (user, 2026-12-30: *"Linux Tidying Sprint."*). Q1–Q8 ✅ ruled as recommended (user, 2026-12-30: *"Q1-Q8 as recommended."*). **Widened 2026-12-30:** Q1 replaced by B (user, 2026-12-30: *"No! B! no additional sprint.  Add it to SP-314."*), and the menu added. Q9–Q13 ✅ ruled as recommended (user, 2026-12-30: *"Q9-Q13 as recommended now and build it."*).
**Epic:** none.
**Carries, new:** [T-0977] the core keeps two versions of a work · [T-0978] the same on Linux · [T-0979] on the Mac, iPad and iPhone; together they fix [I-0452] · [T-0980] the destinations at the top of the menu, everywhere.
**Carries, Linux tidying:** [I-0445] the Arcade Reader's Find · [I-0451] the Reader's layout on a busy machine · [I-0368] the scene's tags · [I-0361] the timeline's zoom buttons.
**Carries, from the live pass:** [I-0453] the Hall on a busy share (Linux) · [I-0454] the menus' missing commands · [I-0455] file dialogs remember their folder (Linux).
**Size:** L (was S–M).

## Goal

A writer sets an older version of a work aside and goes on with a newer one: the older stays in the Trunk, searchable, while the newer is in the Keep. The destination menu opens with its destinations. Four known Linux faults are fixed before testers get Inkwyn on Ubuntu ([EP-056]).

## What reading found (2026-12-30, `main` at `7149e70c`)

1. **[I-0452], confirmed in the user's own Keep** (`~/.local/share/Scrivi/keep.json` on `scrivi-vm`, read only): the one Dumas entry is `dumas-prose-timelines-history copy.inkwyn`, `setAsideAt` 2026-12-25. Both packages carry the
   same `projectID` (`project_01a09603-…`), because a copied folder keeps its work's ID. The Keep holds one entry per work, and a work set aside keeps its entry, so it can be resumed.
   `KeepModel::findKeptCopy` (`KeepModel.cpp:914`) looks through every entry and never at `setAsideAt`; the question (`LandingWindow.cpp:969`) then says the copy is *in the Keep* and to *remove the other from the Keep first*.
   Neither can be done: it is not shown there, and a work set aside has no *Remove from the Keep* in the Trunk's menu.
2. **The Mac, iPad and iPhone have the same fault, by reading:** `AppEnvironment.originalOfCopy` asks `keep.works.contains` only, with the same words.
3. **A second gap beside it:** Add ▸ Inkwyn Project… on the **set-aside package itself** opens it and leaves it in the Trunk, saying nothing (`KeepModel::admit` returns when the path matches; the Mac's `admit` too).
4. **[I-0445]:** `TextHost::find` (`ArcadeReader.cpp:501`) searches the stored text. The drawn text and its map are already in that class (`drawnText_`), and the Spyglass already searches this way (`Spyglass.cpp:448`).
5. **[I-0451] is probably in the Reader too, not only its test.** `ArcadeEpubHost::relayout` (`ArcadeEpub.cpp:283`) returns at once while a page is still being laid out, and nothing asks again. So a text size or window
   size changed in that moment is kept but never drawn, which fits the failure *more pages (6 → 6)*. ⚠️ By reading; not reproduced. The other two failures (Find's page, *Go to Note*) are not explained yet.
6. ⚠️ **[I-0368] can change a writer's tags.** The field saves whenever it loses the focus, changed or not (`SceneInspector::onTagsEdited`, `:2078`), splitting at commas. A tag made on the Mac as *Paris, France* becomes two tags
   when a Linux writer only clicks into the field and out. So it is raised from Low to **Medium**. The object window's chips (`ObjectDetailDialog::rebuildTags`) are the pattern.
7. **[I-0361]:** ◎ and − are letters from fallback fonts (`TimelinePanel.cpp:57`, `:74`). Inkwyn's own drawn icons have no zoom, plus or minus.
8. **What finds a work by its ID today.** `keep.json` holds one entry per `projectID` (`KeepStore.cpp`, `find`; *admit* is refused for a second). Both apps then take the work's path from that entry: the Folio, its card and growth, the Trunk's
   search and Discovery, retained and set-aside passages, every Mosaic tile, the Spyglass's window. On Apple the path comes from a bookmark, also one per `projectID` (`ProjectBookmarkStore`). The core's own reads of a history take a **path**, so they
   already work on either version.
9. **Two copies share their past.** Every event from before the copy was made is in both, with the same ID; later ones are in one only. So the version a passage belongs to can be found by asking which history holds its event.
10. **The destination menu** is one list per platform: `LandingWindow::buildDestinationMenu` and `KeepView.menuItems` (the Mac, iPad and iPhone share it). Both put the four last, after Settings, by [SP-246] Q8; Revision 0.4 (UX-03) asks only that the menu holds them.

## How two versions are kept (T-0977)

✅ **Two lists** (user, 2026-12-30: *"It seems to me that Inkwyn should maintainseparate lists for what is in the Keep and what is in the Trunk."*), in place of one list with a mark on the works set aside:
- **The Keep's list:** what is on the surface and the Shelf. One version of a work at most, because the list holds one entry per `projectID`.
- **The Trunk's list:** the works set aside. Any number of versions of the same work, each with an ID of its own.

*Set Aside* moves an entry from the first to the second; *Resume Production* moves it back. Code that asks what is in the Keep can then no longer meet a work that is not there, which is how [I-0452] came about.
Both lists stay in the **one file**, `keep.json`, so a move is one write and one Undo: a crash between two files could lose a work or show it twice. An existing file is read as it is, and its works marked set aside go to the Trunk's list.
Neither package nor its ID is touched. Where only a `projectID` is known (a passage, a Mosaic tile), Q12 says which version is meant.

## Questions — ✅ ruled as recommended (user, 2026-12-30: *"Q1-Q8 as recommended."*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What happens to the older version** when a newer one is added. | ✅ **REPLACED (user, 2026-12-30: *"No! B! no additional sprint.  Add it to SP-314."*): both are kept.** If the other is set aside in the Trunk, the new one is simply added to the Keep, with no question; the older stays in the Trunk. *Keep This One Instead* is not built. Q9 covers the case where the other is still in the Keep. |
| **Q2** | **The Mac, iPad and iPhone too?** (finding 2) | **Yes:** the same fault and the same words. It adds the Mac and iOS tests, and three steps to the live pass there. |
| **Q3** | **Adding the very package that is set aside** (finding 3). | **It resumes:** it returns to the Keep, as *Resume Production* does. You asked to add it to the Keep. |
| **Q4** | **[I-0445].** | Search what is drawn, as the Spyglass; upper and lower case alike, as now; nothing else changes. |
| **Q5** | **[I-0451].** | Remember a size changed during a layout and lay out again when it ends. Then find the other two failures under load, and fix the Reader where it is at fault, else the test. **Done when 40 runs, six at once, all pass** on `scrivi-vm`. If one cannot be explained, I bring you what I found. |
| **Q6** | **[I-0368].** | The object window's chips: ✕ on each, *Add a tag…*, blanks and duplicates refused. Saved only when a tag is added or removed. |
| **Q7** | **[I-0361].** | Draw the three buttons' marks (◎, +, −) as simple lines in the text's colour, so they match and need no font. |
| **Q8** | **Left out.** | [I-0360] (did not come back in 8 runs) and [I-0349] Part 3 (0.75 s after opening Dumas): neither is tidying. [I-0444] (readers show hidden backslashes) is the core's and Apple's. |

### Questions the change brings — ✅ ruled as recommended (user, 2026-12-30: *"Q9-Q13 as recommended now and build it."*)

| # | Question | Recommendation |
|---|---|---|
| **Q9** | **Adding a version while the other is still in the Keep** (or on its Shelf). | The question stays, but says where the other is and offers **Set the Other Aside** (it goes to the Trunk, this one takes its place in the Keep, one Undo), *Open the Copy*, and *Cancel*. An edition in the Hall stays shown. |
| **Q10** | **Resume Production on the older, while the newer is in the Keep.** | **They change places,** after asking: *Set the other aside and resume this one?* One Undo. |
| **Q11** | **Telling them apart.** Both have the same title. | Where a work has more than one version, its **folder's name** stands under the title: on the Folio, in the Trunk's results, in a Mosaic and on the Spyglass's window. Screen readers say it too. Works with one version look as they do now. |
| **Q12** | **Which version a passage or a Mosaic tile means.** | **Seeing where it came from** opens the version whose history holds that moment, the Keep's first where both do. **A passage that follows its work** follows the version in the Keep, the one being written, or the one set aside if none is there. A whole Folio placed in a Mosaic stays the version you placed. |
| **Q13** | **Does the Shelf count as in the Keep?** In December you wanted copies to be able to lie on the Shelf beside one on the surface. | **Yes, it counts:** one version across the Keep and its Shelf, the rest in the Trunk. The Trunk is now where versions rest, and two places for them would be harder to follow. |

The menu needs no ruling: **The Keep, The Hall, The Arcade, The Trunk**, a line, the place's own commands, a line, *Inkwyn Settings…*.

## Acceptance criteria

- [x] **AC1** — [I-0452], [T-0977]–[T-0979]: with a version set aside, another is added to the Keep with no question; both are then found by the Trunk's search, each as itself; Q9–Q13 as ruled; Undo restores; nothing in either package changes; an existing `keep.json` opens unchanged.
- [x] **AC2** — Q3 (adding the very package that is set aside resumes it); Linux, Mac, iPad and iPhone alike.
- [x] **AC2a** — [T-0980] the four destinations are first in the menu, a line below them, in all four places, on Linux, the Mac, iPad and iPhone.
- [x] **AC3** — [I-0445] *very still*, *stood very still* and *The Marsh Book* are found in `golden.md`, forward and back, and the match is selected.
- [x] **AC4** — [I-0451] as Q5.
- [x] **AC5** — [I-0368] a tag with a comma survives being looked at, added and removed; keyboard and AT-SPI reach each chip.
- [x] **AC6** — [I-0361] the three marks match, light and dark, and no fallback font is opened for them.
- [x] **AC7** — every Linux smoke and ctest green on `scrivi-vm`; it compiles on Qt 6.4 before the push; the Mac and iOS suites; the live pass; CI green.

## Build order

1. T-0980, the menu. 2. T-0977, the core, with tests on two copies of one work. 3. T-0978, Linux. 4. T-0979, Apple. 5. [I-0368]. 6. [I-0445]. 7. [I-0451]. 8. [I-0361]. 9. The live pass, on every platform.

## Live pass

Linux: built from your own commit in `~/Dev/Scrivi` on `scrivi-vm`. **V1–V9 on Linux, the Mac, iPad and iPhone; L1–L4 on Linux only.** The work's folder may be written in small letters with dashes (`marsh-test.inkwyn`); *the first* and *the finer one* below mean the two folders of step V2.

- **V1. The menu.** In the Keep, open the menu at the top left: *The Keep, The Hall, The Arcade, The Trunk* come first, then a line, then the rest. The same in the Hall, the Arcade and the Trunk.
- **V2. Two versions.** In the Keep, begin a story called `Marsh Test`, write `An old marigold grew here.` and close it. In the file manager (Finder, Files), copy its folder and name the copy `marsh-test-finer.inkwyn`, in the same place.
- **V3. The older one aside.** In the Keep, choose **Set Aside…** on *Marsh Test*. It is in the Trunk, and no longer in the Keep or on the Shelf.
- **V4. The finer one in.** In the Keep, **Add a Work ▸ Inkwyn Project…**, choose `marsh-test-finer.inkwyn`. ✅ No question; it opens. Write `A finer juniper grew here.` after the first sentence and close it. In the Keep, *Marsh Test* has `marsh-test-finer` under its title; in the Trunk, the other has its own folder's name.
- **V5. The Trunk finds the right one.** In the Trunk, search `marigold`: it is found under the first folder's name. Open the passage: the Spyglass's title names that folder too.
- **V6. They change places.** In the Trunk, choose **Resume Production** on the first. It asks, and says where the other is. **Cancel**: nothing changes. Again, **Set the Other Aside**: the first is in the Keep, in the finer one's place, and the finer one in the Trunk. In the Keep, **Undo** once: both are back.
- **V7. Adding while the other is there.** In the Keep, move *Marsh Test* (the finer one) to the Shelf, then **Add a Work ▸ Inkwyn Project…** and choose the first. It says the other is *on the Shelf*. **Cancel**. Again, **Open the Copy**: it opens; close it, and the Keep and Trunk are as before. Again, **Set the Other Aside**: they change places.
- **V8. Both aside, and one back.** In the Keep, set *Marsh Test* aside: both versions are in the Trunk, told apart by folder. In the Keep, **Add a Work ▸ Inkwyn Project…**, choose the finer one: it returns to the Keep, nothing asked, and only the first is in the Trunk. Quit Inkwyn and start it: the same.
- **V9. In a Mosaic.** In the Trunk, add the first's Folio to a Mosaic. Its tile is named with its folder. In the Trunk, resume the first (**Set the Other Aside**): the tile still means the first.
- **L1. Tags.** Open any small work. In the Inspector, on the scene's **Tags** card, add `Paris, France`: one chip. Click in the add field and out again, and go to another scene and back: still one chip. Add the same tag again: refused. Remove it with ✕. Then reach the chips with **Tab** only.
- **L2. Find in the Arcade Reader.** In the Arcade, add `~/Dev/Scrivi/ScriviCore/tests/fixtures/reader/golden.md` and open it. Find `very still`, `stood very still` and `The Marsh Book`, forward and back: each is found and selected.
- **L3. The Reader's text size.** In the Arcade, open an EPUB with long chapters. Press *Larger Text* and *Smaller Text* several times quickly, then resize the window: the page always ends at the last size chosen, and turning pages skips nothing.
- **L4. The timeline.** Open a work with a timeline: the three buttons at its lower right (◎, +, −) match, in Light and in Dark.

A Folio put in a Mosaic before this build does not say which version it was: it means the one in the Keep, or else the one set aside last.

### Results

First pass, 2026-12-30: **V2, V3, V4, V6, V7, V8, V9 ✅** on Linux, the Mac, iPad and iPhone. V1 → [I-0454]; V5 → [I-0453]; L2 → [I-0455]. ⏳ No result yet for V5's search itself, L1, L2's Find, L3 and L4.

Second pass, 2026-12-30: **R2, R3 (V5 again), R4, L1, L2, L3, L4 ✅**. R1 → [I-0454] again (user, 2026-12-30: *"The goal is to have all options available on all platforms!"*); replaced by M1–M6.

Third pass, 2026-12-30: **M1–M6 ✅** on Linux, the Mac, iPad and iPhone (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). Nothing is left to run.

### Checked in the third pass

The menu is the button at the top left. Every command is always listed; one that does not apply is grey. Compare the four platforms side by side.

- **M1. The Hall** (all four). With nothing chosen, open the menu: *Remove Duplicate Editions…*, *Group with…*, *Open Group*, *Rename Group…*, *Ungroup*, *Remove from Group*, *Move Earlier*, *Move Later* are all there. Choose an edition, then **Group with…** another. Choose the Group: from the menu, **Open Group**, **Close Group**, **Rename Group…**, **Move Later**, **Move Earlier**, **Ungroup**.
- **M2. The Arcade** (all four). Choose **Select Works** from the menu, then click or tap two works: both are chosen. Choose **New Collection…** and name it: it holds both. Choose **Done Selecting**. With nothing chosen, **New Collection…** makes an empty Collection; **Undo** from the menu removes it.
- **M3. The Trunk** (all four). From the menu: **Search Everything…** and search for a word in one of your works; **Cancel the Search** while it runs (only a large Trunk gives time); **Clear Search**. Choose a Folio, then **Discover Related Material…**, then **Show All**.
- **M4. An open Mosaic** (all four). From the menu: **Add Note**, **Add World Object…**, **Select Several**; choose two tiles, then **Connect**, **Add to the Order**, **In Order**, **Free**, **Earlier States…**, **Undo**, **Redo**. **The Chosen Tile ▸** holds what the tile's own menu holds.
- **M5. A connection** (the Mac, iPad, iPhone). In that Mosaic, right-click or long-press the dot or name on the line: **Edit Connection…** and **Remove the Connection**.
- **M6. The Keep** (all four). The menu is as before.

## Log

- 2026-12-30 — created in 🔵 Planning (user, 2026-12-30: *"Linux Tidying Sprint."*); [I-0452] filed from the user's report; [I-0368] raised to Medium.
- 2026-12-30 — Q1–Q8 ruled as recommended (user, 2026-12-30: *"Q1-Q8 as recommended."*), after the user asked whether the set-aside work must leave the Trunk first: with Q1 it need not be done by hand, but it does leave.
- 2026-12-30 — Q1 replaced by B, in this Sprint (user, 2026-12-30: *"No! B! no additional sprint.  Add it to SP-314."*); the destination menu added (user, 2026-12-30: *"We should move thos targets (The Keep, The Hall, The Arcade, and the Trunk) to the top of the menu separated from the other menu items by a separator ruled line.  This should be true on both Linux and the Mac and iOS."*); T-0977–T-0980 filed; Q9–Q13 opened.
- 2026-12-30 — the design changed to two lists (user, 2026-12-30: *"It seems to me that Inkwyn should maintainseparate lists for what is in the Keep and what is in the Trunk."*).
- 2026-12-30 — Q9–Q13 ruled as recommended; 🟡 Activated (user, 2026-12-30: *"Q9-Q13 as recommended now and build it."*).
- 2026-12-30 — **Built.** T-0977–T-0980 and the five Issues 🟠. Tests: 1,103 of 1,103 core tests and 67 of 67 Linux smokes on `scrivi-vm`; the core suite, 515 app tests and 47 iOS tests on the Mac; [I-0451] 40 of 40 runs, six at once. The Mac's tests caught a crash made on the way (a Folio's drag read the works while changing one); fixed. It compiles on Qt 6.4. ⏳ the push, CI, the live pass.
- 2026-12-30 — pushed (`1e7e5d39`) and the first live pass (see Results). CI: every job green but *macos-latest (sanitizers)*, for which GitHub had no machine. **[I-0453]–[I-0455] filed and fixed.** Tests after the fixes: 1,103 of 1,103 core tests and 67 of 67 Linux smokes on `scrivi-vm`; 1,097 core, 516 app and 47 iOS tests on the Mac. Not compiled on Qt 6.4 before the push: CI does it. ⏳ the push, CI, R1–R4 and L1–L4.
- 2026-12-30 — the second push (`a9feb0e3`), CI green on every workflow, and the second live pass: R2–R4 and L1–L4 ✅; R1 found the menus still different. **[I-0454] widened** (user, 2026-12-30: *"The goal is to have all options available on all platforms!"*): one list for all platforms, and a test of it on each side. Tests: 67 of 67 Linux smokes on `scrivi-vm`, 517 app and 47 iOS tests on the Mac; the core did not change. Not compiled on Qt 6.4 before the push: CI does it. ⏳ the push, CI, M1–M6.
- 2026-12-30 — pushed (`5873ffd3`); M1–M6 ✅ (user, 2026-12-30: *"M1–M6 pass"*): every live-pass step has passed. AC1–AC6 met. ⏳ CI on this push (AC7), then the user's approval to close.
- 2026-12-30 — the user approved the close on green CI (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). ⚠️ CI on `5873ffd3` was not green: *ubuntu-24.04 (Qt 6.4)* failed at `inscription_smoke` §4, *from one Mosaic to another*; every other job passed. The test's fault, not the app's: it watched for a fade that lasts 0.3 s, so one pause as long hides it. Reproduced on `scrivi-vm` by forcing pauses of 0.32 s (3 of 3 runs). **Fixed:** `TrunkGroundLayer::fades()` counts the fades begun, and the test compares the count: with the same pauses 3 of 3 pass; with the fade taken out it fails. ⏳ the push, CI, then the close.
- 2026-12-30 — pushed (`82224c00`): its Linux app CI is green.
- 2026-12-30 — ✅ **Closed** (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). T-0977–T-0980, [I-0361], [I-0368], [I-0445], [I-0451], [I-0452], [I-0453], [I-0454] and [I-0455] ✅ Verified. Live pass ✅ on Linux, the Mac, iPad and iPhone; CI ✅ on `82224c00` (Linux app) and `5873ffd3` (core, Apple).

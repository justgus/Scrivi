---
sprint: SP-308
epic: EP-070
status: Closed
platform: Linux
created: 2026-12-24
---

# SP-308 — `[Linux]` [EP-070] S4: the Spyglass

**Status:** ✅ **CLOSED** 2026-12-25 (user, 2026-12-25: *"all pass, verify and close on green"*); live pass complete on Linux. Linux App CI and ScriviCore CI ✅ green at `8d2c7733`. Active 2026-12-24 (user, 2026-12-24: *"Activate and build"*). Was 🔵 Planning 2026-12-24 (user, 2026-12-24: *"Plan S4"*) — Q1–Q8 ✅ ruled as recommended (user, 2026-12-24: *"As recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — S4 of eight. Closes **LT7**.
**Carries:** [T-0956] reading a work as it stood · [T-0957] revisions, branches and comparison · [T-0958] opening it and coming back.
**Reference:** the finished Mac (`Inkwyn/Views/PalimpsestView.swift`), with [SP-299]'s rulings and its two live-pass findings.
**Size:** M — no core change planned; one new window and its ways in.

## Goal

From the Trunk, the writer opens any work and reads the whole of it as it once stood. She steps back and forward through her writing sessions, looks at other
branches, finds words in it, sets two revisions side by side, and comes back later to where she was. Nothing in it can be edited, and nothing it does changes the
work or its branch.

**Not yet:** *Add to Mosaic…* on a selection (S5); *See It in the Spyglass* from a scene's *Begun from* line (S7). Neither is shown until it works.
⛔ Writers see **the Spyglass**, never "Palimpsest".

## What reading the code found (2026-12-24, `main` at `25803a64`; none of it reproduced)

1. **The core and the binding are done.** `trunkWorkAt` and `trunkRevisions` (`ScriviBridge.hpp:723`) are bound and tested ([T-0939]). Nothing in the app calls them.
2. **The page exists.** `HallReader` and the Arcade's `TextHost` (`ArcadeReader.cpp:447`) already draw a read-only work with `ManuscriptPresenter` and what the core's reader
   draws. The view holds the work's own text with its marks hidden, so a passage's place in the text is its place on the page.
3. **⚠️ A very large work may freeze the window each time a revision is chosen.** The Mac lays out only the page shown. Linux gives the whole text to one view, on the interface's
   thread, and `HallReader` also prepares it there. Dumas is 3.2 MB. Not measured. (Q1)
4. **⚠️ The Spyglass must share the Trunk's queue.** Its reads hold the lock a search also needs, and a search waiting for that lock can hold up opening a project
   ([SP-307] finding 4). The queue is private to `TrunkSurface` (`TrunkSearch.cpp`, `ask`). (Q5)
5. **⚠️ A missing work must be refused before the core is asked** ([I-0443]); [SP-307]'s `missing` guard does it, and the Spyglass uses the same one.
6. **⚠️ The Arcade Reader's Find would miss words on Linux.** It searches the stored text, hidden marks included, so *the end.* is not found where the text holds `the end\.`, nor
   words partly in italics. The Mac searches what is drawn. (Q4)
7. **Dumas has 82 writing sessions and 458 branches.** The Mac lists them in menus. A menu of 458 lines on Linux runs off the screen and must be scrolled a line at a time. (Q3)
8. **Return is taken on a found work:** it shows its passages. On anything else in the Trunk, Return and a double-click do nothing today. (Q2)
9. **`scrivi-vm` answers, but its disk is 98% full: 1.7 GB free.** The build may need room first; I would clear only my own build in `~/Dev/Scrivi-wip`.

## Questions — ✅ ruled as recommended (user, 2026-12-24: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **A very large work** (finding 3). | **Measure first**, before building the window: a copy of Dumas on `scrivi-vm`, from choosing a revision to its page showing, and how long the window does not answer. Everything that can be is prepared off the interface's thread. If the window still stops for **more than a second**, I bring you the figures and a choice (for instance, reading one chapter at a time) before going on. |
| **Q2** | **Opening it.** | **As the Mac.** A double-click or **Return** on a passage or Gathering opens its work at that passage, marked in yellow; on a Folio, where you last were in that work, else as it is now. A found work's **Return** still shows its passages; a double-click or Return on **one of those** opens at the words found. In the menus: *See It in the Spyglass* (a passage, a Gathering, a search's passage) and *Look Back Through the Spyglass* (a Folio). |
| **Q3** | **The bar, and long lists** (finding 7). | **The Mac's bar**, above the page, every command named: **Earlier**, **Later**, **Revisions**, **Branches**, **Compare With…**, **Return to the Start**; in a narrow window the last four fold into one **Revisions** menu. ⚠️ Different from the Mac: Revisions, Branches and Compare With… each open **a scrolling list** of dates, newest first, not a menu. |
| **Q4** | **Find** (finding 6). | A field in the header, **Ctrl+F** to reach it, **Return** for the next, *Not found* when there is none, as the Mac. It searches **what is drawn**. I also **file the Arcade Reader's Find as an Issue**, once a test shows it, and do not fix it here. *Alternative:* fix it in this Sprint, with a step added to the live pass. |
| **Q5** | **Reading and the queue** (finding 4). | **One queue for the Trunk and the Spyglass.** A revision goes ahead of searches still waiting, but the one being read finishes first; the page says *Reading…* meanwhile. A work that cannot be read says why, and nothing is invented. |
| **Q6** | **The window.** | **Its own, one per work** (Epic Q3), scrolling, in the work's own typeface, size and indents, titled with the work's name and *Spyglass*. Opening the work again brings that window forward at the new place. It stays open when you open a project, as the Hall's reader does. **Compare With…** puts the second revision beside the first at the same scene, with no change marks. |
| **Q7** | **Coming back.** | **As the Mac:** each work's revision and place are remembered on this device, and a Folio opens there. A passage opens at the passage. **Return to the Start** goes back to where this window opened. A comparison's second side is not remembered. |
| **Q8** | **Tests and the live pass.** | A new `trunk_spyglass_smoke`, in CI: opening at a passage, marked; at a Folio's kept place after a restart; Earlier and Later to each end; another branch, with the work's own unmoved; a comparison; Find across hidden marks; a missing work; opening during a search; the package's files the same before and after (but for its derived index). The live pass on `scrivi-vm`, on a **copy** of Dumas (I-0150). |

## Acceptance criteria

- [x] **AC1** — [T-0956] the whole work as it stood at a revision, in its own typography; scenes since removed under *No longer in the manuscript*; the revision's date and time shown, and
      *another branch* when it is not the work's own.
- [x] **AC2** — [T-0956] Find finds what is drawn; a work that cannot be read says so; no folder is made where a missing work was.
- [x] **AC3** — [T-0956] every read goes through the one queue; Q1's figures are recorded and its limit kept, or the user's choice built.
- [x] **AC4** — [T-0957] Earlier and Later by writing session, unavailable at each end; Revisions and Branches list every one; the work's own branch does not move.
- [x] **AC5** — [T-0957] Compare With… sets two revisions side by side at the same scene, and closes.
- [x] **AC6** — [T-0958] each way in of Q2 opens at its place, marked; Return to the Start; the place kept after a restart; the Trunk as it was on closing.
- [x] **AC7** — nothing in it can be edited; every command by name, in plain sight and by keyboard; the page, bar and lists named to AT-SPI.
- [x] **AC8** — the smoke in CI; every Linux smoke and ctest green on `scrivi-vm`; the live pass; CI green.

## Build order

1. Room on the VM, then Q1's measurement. 2. The shared queue. 3. T-0956. 4. T-0957. 5. T-0958. 6. Every Linux smoke, then the live pass, its steps written against what was built,
each naming its place.

## Known limit, kept from the Mac

The history records no scene's creation, so a scene made after a revision and never edited also shows in that revision ([SP-299], marked `shortcut:` in the core).

## What was built (2026-12-24)

`Spyglass.cpp/.hpp` (the page and the window), `HistoryGate.hpp` (the one queue and the missing-work guard, moved out of `TrunkSearch.cpp`), and the ways in from `TrunkSurface.cpp` and
`TrunkSearch.cpp`. No core or Apple code changed.

**Q1, measured** on `scrivi-vm` in the real window, on a copy of Dumas (2.9 million characters, 1,180 scenes, 92 sessions, 479 branches; Debug, offscreen, without the bundled fonts):

| What | Result |
|---|---|
| Opening it, the first time | shown after 1.9 s |
| Each earlier revision | shown after 0.9 s |
| Longest time the window does not answer | 0.21–0.25 s |
| Find, through the whole work | under 10 ms |
| The list of 479 branches | 13 ms |

⚠️ **Measured on the VM's own disk, not on the share the live pass uses.** There each revision took about 17 s: see the live pass's result, which corrects this table.

Under Q1's one second, so the whole work is one page and there is no choice to bring.

**Different from the Mac, beyond Q3:**
- **Earlier and Later stay on the branch being read.** On the Mac, from a revision two branches share, Later goes along the work's own ([I-0446]).
- **Return to the Start, for a Folio,** goes to the revision and place the window opened at, as Q7 says; the Mac goes to the work as it is now, from its beginning.
- **A remembered revision no longer in the history** opens the work as it is now.

**Found while building:** [I-0444] the readers show escape backslashes on Apple; [I-0445] the Arcade Reader's Find on Linux (Q4); [I-0446] the Mac's Later.

## Live pass — Linux, on a COPY (I-0150)

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, then pull and build `~/Dev/Scrivi`. The copy is
`/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name).

1. **A passage to open, in the copy's project window.** From **the Keep**, open the copy. At the end of its last scene write *The saffron lantern went out.*, choose *saffron* and make
   it italic with the **Format** menu. Wait a few seconds, delete the sentence, and close the project's window.
2. **From a search, in the Trunk.** Search for `saffron`, press **Return** on the Folio found, then double-click the passage at the right. The Spyglass opens in its own window, the
   whole work around the word, *saffron* marked yellow. The Trunk stays as it was.
3. **From a card, in the Trunk.** Right-click that passage ▸ **Retain in the Trunk**, press **Clear**, and double-click the new card. The same Spyglass window comes forward at the passage.
   Close it, choose the card with the arrows and press **Return**: it opens again.
4. **Earlier and Later, in the Spyglass.** Press **Earlier**. The top says *Reading…*, then the revision's date, within about a second. The page goes to the words that revision changed,
   marked yellow. Where it only took words out, the paragraph they were in is marked and the top says *words taken out here*; where it changed nothing, *no words changed*, and the page
   stays. Press **Earlier** several times, then **Later** as many: you come back to the passage,
   marked. Press **Later** once more: the end of that sitting, where the sentence was deleted; **Earlier** is the passage again. **Later** cannot be pressed at the newest revision.
5. **Revisions, in the Spyglass.** Press **Revisions** and double-click a date: it opens where that revision changed the text. Choose the last line (the oldest): **Earlier** cannot be
   pressed there.
6. **Branches, in the Spyglass.** Press **Branches** and double-click one that is not *the work's own*. The top says *another branch*, and the page is where its last session changed the
   text. **Earlier** and **Later** move along it.
7. **Return to the Start, in the Spyglass.** It goes back to the date and passage this window opened at, the passage marked.
8. **Compare, in the Spyglass.** Press **Compare With…**, choose a date and **Compare**: two pages side by side, both at the first place where they differ (in the scene you were in, if it
   differs), with no marks. If nothing differs, the right one says *the same words*. **Close Comparison**.
9. **Find, in the Spyglass.** Press **Ctrl+F**, type `the saffron lantern`, press **Return**: found, though one word is italic. Type `zzzz` and press **Return**: *Not found*.
10. **Read-only, in the Spyglass.** Click in the text and type: nothing changes.
11. **A Folio, in the Trunk.** In **the Keep**, put the copy in the Trunk (its menu ▸ **Set Aside…**). In **the Trunk**, right-click its Folio ▸ **Look Back Through the Spyglass**. It opens
    where you last were. Press **Earlier** a few times, scroll, close it, quit Inkwyn, start it, go to **the Trunk** and double-click the Folio: the same revision and place.
12. **Beside a project.** With the Spyglass open, go to **the Keep** and open another work. The Spyglass stays open and still reads.
13. **Narrow, in the Spyglass.** Make its window narrow: *Revisions*, *Branches*, *Compare With…* and *Return to the Start* fold into one **Revisions** menu. Widen it: they come back.
14. **How it looks and feels.** The work's own typeface and indents; Light and Dark; whether the short stop when a revision appears bothers you.
15. **By ear, if Orca is on.** The buttons, the date, the text, the lists and *Not found* are read out.

### Result — 2026-12-24 (user), at `c2849c3c`

**Passed:** 1–3. **Failed:** 4–8 (4 *"these buttons do not seem to work"*; 5 and 6 *"not at the place that revision happened"*; 7 *"has no effect"*; 8 *"no different than the one on
the left"*). Stopped there; 9–15 not run. Two causes, both fixed here:

- **Each revision took about 17 s, and nothing said so.** `scrivi.log`: `scrivi_trunk_work_at` 16–17 s, 2,464 file operations, every time: it read the whole manuscript's order again over
  the share. Meanwhile the page looked idle and dropped every click. ✅ The core keeps the order between reads while the chapter folders are unchanged (`keptOrder`, `scrivi_c_api.cpp`;
  the Trunk's search uses it too). The top says *Reading…*, and a revision, a branch or Return to the Start chosen meanwhile takes over.
- **The page stayed where it was,** as the plan and the Mac have it (Q4 of [SP-299]), on words the revision had not touched. One change was 2.6 million characters away. ✅ A revision now
  opens at the words it changed; a comparison, where the two differ. ⚠️ **Different from the Mac,** which stays at the same scene.

**Measured again, on the share, on the same copy, in the real window:** the first read 22 s (*Reading…* shows); each revision after it 0.8–0.9 s; a comparison 1.0 s; the window never stops for
more than 0.24 s. After a search in the Trunk the first read has less to do, as the order is already known (not timed).

**Known limits:** a revision that changed several scenes says how many (*"2 scenes changed"*) but goes to one of them. Several changes in one scene are marked as one run, from the first to the last.

**CI at `c2849c3c` failed:** `Spyglass.cpp` did not compile on Qt 6.4 (`QString + QStringView`, which Qt 6.10 allows). Fixed; the next push proves it.

### Result — 2026-12-25 (user), at `94f25f92`

**Passed:** 5–13. **Failed:** 4 (*"No sequence of Earlier or Later takes me to the original passage"*), and the search found the passage *"twice (should be once)"*. **Not reported:** 14 and 15.
Both reproduced on a scratch copy of that history, and fixed:

- **Found twice.** Making *Saffron* italic, with a new paragraph begun, is recorded as one change: `Saffron lantern went out\.` written over with `*Saffron* lantern went out\.` and two
  line breaks. The search took it for a second passage. ✅ In the core (`changesOf`, `Replay.cpp`), where words are written over with the same words and only `*` or `_` differ, the
  words stay the passage they were. The Mac, iPad and iPhone search the same way, so they change too. ⚠️ The search index's version is now 2: **the first search of each work rebuilds
  its index once** (about 7 s for Dumas on the VM's own disk; not timed on the share).
- **Earlier and Later passed the passage by.** They stop at the end of each writing session, and this sentence was written and deleted within one. ✅ The revision the window opened at
  is now a stop too, on its own branch, marked as when it opened. ⚠️ **Different from the Mac,** whose Earlier and Later stop only at session ends (from reading its code).

**CI at `94f25f92` failed** in `trunk_spyglass_smoke`. ✅ The fault was in the smoke, not the app: one check read the reopened window while building its message, before the window had been
found again; GCC on x86 works that argument out first. Reproduced in an x86 container with Qt 6.4 (the committed version crashed every time), then 24 of 24 runs pass.
**Found on the way:** `ReaderLinks` read a page's view while that view was being destroyed (the sanitizer; all three readers on Linux). No crash was seen from it. Fixed.

**Run again** at `8d2c7733`: ✅ the search (one passage), 4, 14 and 15 pass (user, 2026-12-25: *"all pass, verify and close on green"*).

## Progress log

- 2026-12-24 — 🔵 Planned (user, 2026-12-24: *"Plan S4"*): findings 1–9, Q1–Q8, T-0956–T-0958 filed. Nothing is built or measured yet.
- 2026-12-24 — ✅ Q1–Q8 ruled as recommended (user, 2026-12-24: *"As recommended"*). Still 🔵 Planning.
- 2026-12-24 — 🟡 Activated (user, 2026-12-24: *"Activate and build"*).
- 2026-12-24 — 🟠 T-0956–T-0958 built. On `scrivi-vm`: `trunk_spyglass_smoke` new and in CI; all 62 Linux smoke steps in CI's list pass; ctest 1092/1092; no build warnings; the six
  `scripts/check-*.sh` pass. No core or Apple code changed, so the Mac's and iOS's tests were not run. I-0444–I-0446 filed. ⏳ The live pass and CI (its Qt 6.4) are left.
- 2026-12-24 — Live pass (user): 1–3 pass, 4–8 fail; both causes and CI's compile error fixed. On `scrivi-vm`: 61 of 62 smoke steps pass, the other (Accessibility) on 4 of 5 more runs: its
  sub-millisecond timing check ([I-0346]) also fails 1 run in 12 on the build before this fix. ctest 1092/1092; macOS 513/513; iOS 47/47. ⏳ Steps 4–15 and CI.
- 2026-12-25 — Live pass (user): 5–13 pass; 4 fails, and *saffron* is found twice; both fixed, and CI's crash (in the smoke). On `scrivi-vm`, four smokes at a time: 60 of 62 steps pass
  on the final code; the Arcade Reader and the Keep failed, then passed 5 of 5 run again. Under heavier load the Arcade Reader fails 2 of 20 with the `ReaderLinks` change and 2 of 20
  without it (waits for a web page run out). ctest 1093/1093 (one new); macOS 513/513; iOS 47/47; the six `scripts/check-*.sh` pass. ⏳ The search, 4, 14 and 15; CI.
- 2026-12-25 — ✅ **Closed** (user, 2026-12-25: *"all pass, verify and close on green"*). Linux App CI and ScriviCore CI ✅ green at `8d2c7733`.

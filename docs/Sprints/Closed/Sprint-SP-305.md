---
sprint: SP-305
epic: EP-070
status: Closed
platform: Linux
created: 2026-12-23
---

# SP-305 — `[Linux]` [EP-070] S2: passages, scenes and chapters to the Trunk

**Status:** ✅ **CLOSED** 2026-12-23 (user, 2026-12-23: *"Verify and close"*); live pass complete on Linux, R1–R3, F1 and F2 included. CI at `3bcd6188`: Linux App CI and both ubuntu jobs of ScriviCore CI are green; ⚠️ closed without waiting for its two macOS jobs (user: *"close without the Mac jobs"*): `macos-latest` passed after the close; `macos-latest (sanitizers)` got no machine and was cancelled. On the user's Mac: core tests 1082/1082 at `3bcd6188`; the Mac app suite 504/505 (Replace All, [T-0950]). T-0943–T-0946, I-0427, I-0428, I-0431, I-0432 ✅ Verified. 🟡 Activated 2026-12-23 (user, 2026-12-23: *"Activate and implement"*). Was 🔵 Planning 2026-12-23 (user, 2026-12-23: *"Once SP-304 is closed, plan S2"*) — Q1–Q8 ✅ ruled as recommended (user, 2026-12-23: *"As recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — S2 of eight. Closes **LT2**.
**Carries:** [T-0943] a selection to the Trunk · [T-0944] the entry follows Undo and Redo · [T-0945] whole scenes and chapters from the Navigator · [T-0946] the manuscript's right-click menu.
**Reference:** the finished Mac (`Inkwyn/Views/ManuscriptStructure.swift:935–1069`), with [SP-296] Q8's and [SP-298]'s rulings.
**Size:** M — no core change; no new surface. The Trunk already draws and names what this makes ([SP-304]).

## Goal

While writing, the writer can put a passage, a scene, several scenes or a chapter in the Trunk: **Set Aside to the Trunk** takes it out of
the manuscript, **Send a Copy to the Trunk** leaves it there. One Undo brings back what was set aside, and its entry leaves the Trunk.

**Not yet:** finding it again by search (S3), reading it in the Spyglass (S4), Mosaics (S5).

## What reading the code found (2026-12-23, `main` at `f8f94b7a`)

1. **The core and the binding are done.** `trunkAdmit`, `trunkRemove` and `trunkRestore` are on `ScriviBridge` ([T-0939]). Nothing in the
   manuscript calls them yet.
2. **The cut exists, for one scene and for many.** Inside a scene, `ManuscriptEditor::cutSelection` (`:1209`) is its own undo step; across scenes,
   `EditorShell::cutAcrossScenes` (`:2882`) is one structural step. It needs a fourth way of keeping, *Trunk*. ⚠️ `cutRange` (`:2864`) passes no
   *failed* handler on, and an admitted entry has to be taken back when its cut fails.
3. **The text to keep exists.** `selectionRun` and `crossSceneCopy` (`:1320`, `:959`) give the scenes, the balanced pieces, and the chapters'
   titles. The Trunk's text adds `# Title` before a piece that opens its chapter ([SP-298] Q3).
4. **The history gives the event.** `ScriviBridge::historyGetTree(root, 1)` returns `currentNodeID`, once pending typing is flushed.
5. **⚠️ On Linux the entry must follow a structural undo when it lands, not when it is asked for.** `applyStructuralInverse` (`:3299`) can be refused and
   step the history back. The Mac moves the entry first (`ManuscriptStructure.swift:159`), so by reading, a refused undo there would leave the entry
   out of the Trunk while the passage is still cut.
6. **⚠️ The manuscript's right-click menu on Linux is Qt's own.** `ManuscriptEditor` has no menu of its own, so by reading, its *Cut* and *Delete* skip
   the guard that Ctrl+X goes through (`cutSelection`): over a scene break they would remove the break as text. ✅ Reproduced 2026-12-23 → [I-0427].
7. **⚠️ The Mac refuses *Send a Copy* of a manuscript's only scene or only chapter** from the Navigator (`:1065`), with the rule meant for Set Aside. A
   copy removes nothing.
8. **The Navigator's menu** (`onNavigatorContextMenu`, `:1084`) has Rename and Delete on a scene or chapter row. Delete there cannot be undone; Set
   Aside can.

## Questions — ✅ ruled as recommended (user, 2026-12-23: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What goes, and as what.** | **As the Mac:** any selection, or whole scenes and chapters, each as **one** entry with where it came from. The entry is saved first; then the cut is made, and the entry is taken back if the text has changed meanwhile or the cut fails. |
| **Q2** | **Where the commands are.** | **Set Aside to the Trunk** and **Send a Copy to the Trunk**, with those full names everywhere: the **Edit** menu, the manuscript's **right-click** menu (Q3), and a scene's or chapter's menu in the **Navigator**. No keyboard shortcut, as on the Mac. |
| **Q3** | **The right-click menu** (finding 6). | **Give the manuscript its own:** Cut, Copy, Paste and Select All through the same guarded commands as the Edit menu, then the two for the Trunk. Finding 6 is reproduced first, and filed as an Issue if it is real. |
| **Q4** | **Undo and Redo.** | One Undo returns the text and takes the entry out; Redo does the reverse. **The entry moves when the undo has landed** (finding 5). As on the Mac, this holds until the project is closed: afterwards, undoing the cut leaves the entry. Send a Copy is not an undo step; *Remove from the Trunk* takes a copy out. |
| **Q5** | **The only scene or chapter** (finding 7). | **Set Aside** is refused with a message, as Linux's Delete Scene is. **Send a Copy works.** |
| **Q6** | **The two Mac faults** (findings 5 and 7). | **File them as Issues now** ([I-0425], [I-0426]) **and fix them on the Mac after this Sprint**, so S2 stays Linux only. *Alternative:* fix them here, with a Mac, iPad and iPhone pass added. |
| **Q7** | **Saying that a copy was sent.** | **Nothing is shown, as on the Mac.** *Alternative:* a short notice, since the Trunk is never up beside a project; it would be for the Mac too. |
| **Q8** | **Tests and the live pass.** | `trunk_passages_smoke`, in CI: one scene, across scenes and chapters, whole rows, the only scene, a failed cut, Undo and Redo, a refused undo, and closing the project while an entry is being saved. The live pass on `scrivi-vm`, on a **copy** of the Dumas history (I-0150); each step says where to click and which folder. |

## Acceptance criteria

- [x] **AC1** — [T-0943] a selection within a scene, across scenes, and across chapters each make one entry, its text and place as the Mac's.
- [x] **AC2** — [T-0943] Set Aside removes exactly what was kept; Send a Copy changes nothing in the manuscript.
- [x] **AC3** — [T-0943] a cut that fails, or text that moved, leaves the manuscript whole and no entry behind.
- [x] **AC4** — [T-0944] one Undo restores scenes, chapters, titles and sidecars and removes the entry; Redo reverses it; a refused undo changes neither.
- [x] **AC5** — [T-0945] both commands on scene and chapter rows, a chapter taking all its scenes even while the Navigator is filtered; Q5's rule.
- [x] **AC6** — [T-0946] nothing in the right-click menu can break a scene or chapter boundary; it opens from the keyboard.
- [x] **AC7** — the smoke in CI; every Linux smoke and ctest green on `scrivi-vm`; the live pass; CI green ⚠️ *except ScriviCore CI's macOS sanitizers job, which got no machine (user: "close without the Mac jobs")*.

## Build order

1. Reproduce finding 6. 2. T-0943, one scene and then across. 3. T-0944. 4. T-0945. 5. T-0946. 6. Every Linux smoke, then the live pass.

## What was built (2026-12-23) — ✅ Verified 2026-12-23

- **[T-0946] first: finding 6 is real → [I-0427].** Qt's own *Cut* over a scene break removed the break and joined the two scenes on the
  page, and the page no longer matched the project's scenes. `ManuscriptEditor::contextMenuEvent` now opens the manuscript's own menu: Cut,
  Copy, Paste, Select All (the Edit menu's guarded commands), then the two for the Trunk. From the keyboard it opens at the caret.
- **[T-0943]** `EditorShell::toTrunk`: the text and its place as the Mac's, saved off the GUI thread; then the cut, only if the text and the
  selection are as they were. No cut → the entry is taken back. The clipboard and the copy buffers are untouched. A close waits for it.
- **[T-0944]** `followTrunkCuts` moves the entry when an undo or redo has **landed**, so a refused one leaves it (Q4). Until the project closes.
- **[T-0945]** `sendScenesToTrunk` and `sendChapterToTrunk`, on the Navigator's rows. A chapter takes all its scenes while the Navigator is filtered.
  The only scene or chapter: Set Aside says why not; Send a Copy works (Q5).

**Tests on `scrivi-vm`:** ctest 1085/1085; all 59 CI smokes, with the new `trunk_passages_smoke` (added to CI); `keep_atspi` and
`accessibility_atspi`. `scripts/check-*.sh`: all six pass. ⚠️ ctest's first run had one failure, in a test this Sprint does not touch: *Bibliography: a pen
name's bibliography…* tells two editions with no pause between, and when both fall in one millisecond their order is random. It failed 5 times in
60. ✅ Fixed (user, 2026-12-23: *"Fix it"*): 3 ms between the two (`apart()`, as SP-281 did for the Hall's tests); then 0 of 200. ⚠️ The Mac's suite was not run: no Mac or core code changed.

## Live pass — Linux, on a COPY (I-0150)

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, then pull and build `~/Dev/Scrivi`. In the Keep, open the copy that is already there:
`/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name).

**To look in the Trunk:** the Trunk is never up beside a project, so close the project's window; in the Landing window choose **The Trunk** in the
destination menu. To go on, go back to **The Keep** and open the copy again.

1. **Right-click, in the manuscript.** Select a few words inside one scene and right-click them: *Cut, Copy, Paste, Select All, Set Aside to the Trunk,
   Send a Copy to the Trunk*. Close it, and press the **Menu** key (or **Shift+F10**): the same menu, at the caret. With nothing selected, Cut and the two for the
   Trunk are dimmed.
2. **Cut across a scene break, in the manuscript** (I-0427). Select from the end of one scene into the next; right-click ▸ **Cut**. The two scenes become
   one, in the manuscript and in the Navigator. **Ctrl+Z** brings both back.
3. **Send a Copy, from the manuscript.** Select a sentence; **Edit ▸ Send a Copy to the Trunk**. Nothing changes and nothing is shown (Q7). Look in the Trunk: the
   passage rests there, with the work and scene it came from.
4. **Set Aside within a scene, from the manuscript.** Select a sentence; right-click ▸ **Set Aside to the Trunk**. It leaves the page. Look in the Trunk: it is there.
5. **Undo takes it out.** In the manuscript, set another sentence aside, then **Ctrl+Z**: the sentence returns. Look in the Trunk: that one is **not** there.
6. **Redo puts it back.** In the manuscript, set a sentence aside, **Ctrl+Z**, then **Ctrl+Shift+Z**: it leaves the page again. Look in the Trunk: it is there, once.
7. **Across chapters, from the manuscript.** Select from the middle of one chapter into the middle of the next; **Edit ▸ Set Aside to the Trunk**. Look in the
   Trunk: **one** entry with both parts.
8. **A scene, from the Navigator.** Right-click a scene's row ▸ **Set Aside to the Trunk**. The scene leaves the Navigator and the manuscript. **Ctrl+Z** brings it back
   with its title and its Inspector details.
9. **A chapter, from the Navigator, while it is filtered.** Type a word in the Navigator's search field so that a chapter shows only some of its scenes. Right-click that
   chapter's row ▸ **Set Aside to the Trunk**, then clear the search: the **whole** chapter is gone. **Ctrl+Z** brings it all back, with its title.
10. **The only scene.** In the Keep, make a new work and write a line in it. In its Navigator, right-click the scene's row ▸ **Set Aside to the Trunk**: a message says
    why not. **Send a Copy to the Trunk** works. Look in the Trunk: the line is there.
11. **Closing at once.** In the copy's manuscript, set a sentence aside and close the window straight away. Look in the Trunk: it is there. Open the copy
    again: the sentence is not on the page.

As the Mac: once the project is closed, undoing an earlier Set Aside returns the text but leaves its entry in the Trunk.

### Result — 2026-12-23 (user), and what it found

**Passed:** 1–4, 5 (as written), 6, 10, 11; 7 with a finding. **Step 9 failed.** Step 8 was not reported.

- **Step 9 → [I-0428], fixed here.** The whole chapter did go; its title then passed to the chapter after it, so it looked as if scenes were left. The user's *"question"*
  about 34 scenes was right too: the entry holds 33, and the card counted the untouched scene beside them. The Ctrl+Z that emptied the search one letter at a time went to
  the search field, not the manuscript: the history has no undo between the two cuts. All three fixed on Linux.
- **Step 7 → [I-0430], filed.** The hidden `##` of a heading stays behind. It is every cut's rule, on both platforms; needs a ruling.
- **Step 5's addition** is Q4's ruled limit: after a reopen, undoing the cut leaves the entry. Raised again with the user.
- The Mac has the chapter fault by reading → [I-0429].

**Tests after the fixes, on `scrivi-vm`:** ctest 1086/1086; all 59 CI smokes (`keep_smoke` failed once beside the Mac's suite, passed alone). `scripts/check-*.sh`: all six.
**On the Mac:** 504 of 505. *Replace All writes only the matched scenes…* (`ScriviInteropTests.swift:8040`) fails in the full suite, 3 runs of 3, and passes with its own suite alone.
⚠️ It is not this change's: the commit before it (`d1406f33`) fails the same way, 1 run of 2.

### Again, after the fixes — Linux, on the same copy

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, pull and build `~/Dev/Scrivi`. In the Keep, open
`/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn`. The Fifth Chapter is still set aside in it: click in the manuscript, press
**Ctrl+Z** and accept the undo from an earlier session. "The Fifth Chapter" is back with 17 scenes, and the chapter after it has its own title.

- **R1. A chapter, from the filtered Navigator.** Note the title of the chapter after "The Fifth Chapter". Type *duel* in the Navigator's search; right-click **The Fifth Chapter**'s row ▸
  **Set Aside to the Trunk**; clear the search. That chapter is gone, and the next one keeps **its own** title. In the manuscript, **Ctrl+Z** brings it back, titled.
- **R2. Ctrl+Z at once.** As R1, but press **Ctrl+Z** straight after choosing the command, without clicking anywhere: the search field keeps *duel*, and the chapter comes back or never goes.
- **R3. The first chapter, and the count.** In the Navigator, right-click the **first** chapter's row ▸ **Set Aside to the Trunk**: the second keeps its own title. Look in the Trunk: its card says one
  fewer *more scenes* than the chapter had scenes. Open the copy again if you want the chapter back, and undo.
- **Step 8**, as written above.

### The freeze opening Dumas from the Keep — Linux, on the same copy

Added (user, 2026-12-23: *"Fix it now"*): [I-0431], [I-0432]. ctest 1087/1087 and all 59 CI smokes on `scrivi-vm`.

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, pull and build `~/Dev/Scrivi`. In the Keep, open
`/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn`.

- **F1. After an undone cut.** In the manuscript, select from the middle of one scene into the next, **Ctrl+X**, then **Ctrl+Z**. Close the project's window. In the Landing window, go to
  **The Trunk** and back to **The Keep** a few times, then double-click Dumas's Folio in the Keep. *Opening this project…* shows at once, the window goes on responding, and the project
  opens in seconds.
- **F2. The question about a copy.** In the Keep, **Add a Work… ▸ Inkwyn Project…** and choose the original,
  `/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history.inkwyn`. *Opening this project…* shows, then *Project already in the Keep* asks. ⛔ Choose **Cancel**: nothing opens
  and the Keep is unchanged. (Only if the copy, not the original, is the one in your Keep.)

## Progress log

- 2026-12-23 — 🔵 Planned (user, 2026-12-23: *"Once SP-304 is closed, plan S2"*): findings 1–8, Q1–Q8, T-0943–T-0946 filed.
- 2026-12-23 — ✅ Q1–Q8 ruled as recommended (user, 2026-12-23: *"As recommended"*). I-0425 and I-0426 filed (Q6); finding 6 is filed once reproduced (Q3).
- 2026-12-23 — 🟡 Activated (user, 2026-12-23: *"Activate and implement"*).
- 2026-12-23 — 🟠 T-0943–T-0946 built; finding 6 reproduced and filed as I-0427, fixed; `trunk_passages_smoke` in CI. The live pass and CI are left.
- 2026-12-23 — The flaky bibliography test fixed (`BibliographyCApiTests.cpp`; a test only) (user, 2026-12-23: *"Fix it"*).
- 2026-12-23 — Live pass (user): 1–7, 10, 11 pass; **9 failed** → [I-0428], fixed; step 7's `##` → [I-0430]; the Mac's half → [I-0429]. ⏳ Steps 8 and R1–R3, and CI.
- 2026-12-23 — ✅ Live pass complete (user: *"R1-R3 passed.  Step 8 passed."*). A freeze opening Dumas from the Keep, seen then → [I-0431], [I-0432], [I-0433].
- 2026-12-23 — 🟠 [I-0431], [I-0432] fixed (user, 2026-12-23: *"Fix it now"*); ⏳ F1, F2 and CI.
- 2026-12-23 — ✅ F1 and F2 pass (user: *"F1 and F3 passed."*; there is no F3, read as F2). The Bibliography test that could fail beside another test
  (*a readable work is admitted*, `BibliographyCApiTests.cpp`) now looks in a temporary folder of its own (user, 2026-12-23: *"Fix the failing test."*); a test only. ⏳ CI, and the user's verification.
- 2026-12-23 — ✅ **Closed** (user, 2026-12-23: *"Verify and close"*). CI at `3bcd6188`: Linux App CI and both ubuntu jobs of ScriviCore CI are green; ⚠️ closed without waiting for its two macOS jobs (user: *"close without the Mac jobs"*): `macos-latest` passed after the close; `macos-latest (sanitizers)` got no machine and was cancelled. On the user's Mac: core tests 1082/1082 at `3bcd6188`; the Mac app suite 504/505 (Replace All, [T-0950]).

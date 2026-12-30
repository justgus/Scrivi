---
sprint: SP-306
epic: EP-070
status: Closed
platform: All
created: 2026-12-23
---

# SP-306 — `[ScriviCore]` `[Linux]` `[Apple]` What a cut takes with it: heading marks, a later undo, and the Mac's Trunk faults

**Status:** ✅ **CLOSED** 2026-12-24 (user, 2026-12-24: *"Verify and close"*); live pass complete on Linux, Mac, iPad, iPhone and Duo. CI: Apple CI ✅ at `6d0cf2b9`; Linux App CI ✅ at `540cf390`; ScriviCore CI at `6b38a24b` (no core change since): both ubuntu jobs and `macos-latest (sanitizers)` ✅, ⚠️ `macos-latest` got no machine and was cancelled. On the user's Mac: iOS 47/47; macOS app 511/511, with T-0740's timing-sensitive Awakening test failing in some runs. T-0947–T-0951 and I-0425, I-0426, I-0429, I-0430, I-0435–I-0441 ✅ Verified ([I-0434] earlier). 🟡 Activated 2026-12-23 (user, 2026-12-23: *"Once SP-305 is closed, activate and implement SP-306"*). Planned 2026-12-23 (user: *"Yes, plan it"*). Built 2026-12-23. Q1–Q9 ✅ ruled as recommended (user, 2026-12-23: *"As recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — an extra Sprint between S2 and S3; S3–S8 keep their numbers (Q8).
**Carries:** [T-0947] a heading's and list item's mark goes with it ([I-0430]) · [T-0948] a Trunk entry remembers its cut · [T-0949] the entry follows an undo after the
project is reopened, and only one that landed ([I-0425]) · [T-0950] the Apple chapter title, count, Send a Copy and focus ([I-0429], [I-0426]).
**Reference:** [SP-305]'s live pass (steps 5, 7, 9) and its fix of [I-0428]; [SP-296] Q8; [SP-298]; [SP-162] Q1.
**Size:** M–L — a small core addition, then Linux and the shared Apple code; live passes on Linux, Mac, iPad and iPhone.

## Goal

What the writer cuts, copies or sets aside is whole: a heading goes with its mark, and a chapter with its own title. An undo takes the entry out of the Trunk
whether it is made at once or after the project has been closed and opened again. The Mac, iPad and iPhone do what Linux does.

## What reading the code found (2026-12-23, `main` at `eac437bd`)

⚠️ None of the Apple faults has been reproduced; each is reproduced by a test before it is fixed.

1. **The heading mark** ([I-0430]). The caret can only rest after a hidden `## `, so a selection of the whole heading never holds it. Each command then acts on that
   selection as it is: `balancedEdit` and `balancedCopy` (`ScriviCore/src/markdown/Editing.cpp:501`, `:552`), and the raw stored text for a Set Aside within one scene. So the
   selection has to be widened **once, before** the command, or the kept text and the cut will disagree.
2. **⚠️ A mark that travels can land in the wrong place.** Copy a whole heading and paste it into the middle of a sentence: the `## ` would show there as plain text. Today it
   cannot happen, because the mark never leaves (Q2).
3. **The later undo.** The link between a cut and its entry is kept in memory only (`ManuscriptStructure.trunkCuts`, `:89`; Linux's `trunkCuts_`). The entry on disk
   has the event **before** the cut, but not the cut's own event, and `trunk_list` does not list removed entries. Undo could be followed from what is stored; Redo could not.
4. **⚠️ A copy of a work has the same project ID and the same history events** (T-0897). Matched by those alone, undoing a Set Aside in the copy would take the **original's** entry
   out of the Trunk, while the original still lacks the passage.
5. **A Mosaic is safe.** A passage tile has its own copy of the text (`scrivi.h:1118`), so an entry that leaves the Trunk empties nothing.
6. **The refused undo** ([I-0425]). `apply(step:)` moves the entry (`ManuscriptStructure.swift:159`) before the structural undo runs. Linux moves it once the undo has landed.
7. **The chapter's title** ([I-0429]). `cutAcrossScenes` (`:784`) does not set `dropsChapter`. The core's half and the Swift field are already in ([I-0428]).
8. **The count** ([I-0429]). `TrunkObject.place` (`TrunkModel.swift:24`) counts the zero-length scene beside a whole scene or chapter.
9. **Send a Copy of the only scene or chapter** ([I-0426]) is refused at `ManuscriptStructure.swift:1068`, with no explanation for Set Aside either.
10. **Where Undo goes after a Navigator command.** On Linux the keyboard stayed in the search field until the cut landed. `sendScenesToTrunk` (`:1049`) does not move the focus on
    Apple; what happens there has not been tried.
11. **The intermittent Mac test.** *Replace All writes only the matched scenes…* (`ScriviInteropTests.swift:8040`) leaves an unmatched scene unsaved and expects that no one writes
    it. The likely cause is its own 1-second autosave firing when the full suite runs slowly. It fails without this work too. ⚠️ Apple CI does not run it: that job only checks source text, on Ubuntu, so the Mac suite runs on this Mac alone.

## Questions — ✅ ruled as recommended (user, 2026-12-23: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **When does a mark go with its text?** | **When the selection takes all the visible text of a heading or list item, its mark goes too**, in Cut, Copy, Delete, the copy buffers and both Trunk commands, on every platform. Part of a heading leaves the mark. **Typing or pasting over it keeps the mark**, so a heading can be retitled. *Alternative:* the Delete key keeps the mark, as word processors do; the text after a selection can then become a heading, as you saw. |
| **Q2** | **Pasting one back** (finding 2). | **The mark is kept only when the paste starts a paragraph;** inside a line, the words alone go in. Other apps get the words without marks, as now. |
| **Q3** | **Undo after the project was closed.** | **The entry follows, as in the same session:** Undo takes it out of the Trunk, Redo puts it back, with nothing shown. The question before undoing an earlier session's change stays. This replaces [SP-305] Q4's limit. |
| **Q4** | **How it is remembered.** | **The entry stores its cut's event and where the work's package was.** Two additive core calls: one records that, one lists a work's cuts when it opens, removed entries included. Both platforms fill the list they already have from it. |
| **Q5** | **Copies and moved works** (finding 4). | **It follows only while the package is where it was when the cut was made.** In a copy, or a work since moved or renamed, the entry stays, as today. The safe mistake is a passage in both places, never in neither. ⚠️ On iPad and iPhone an app update may count as a move. *Alternative:* follow in moved works too, and accept that a copy can take the original's entry. |
| **Q6** | **Entries set aside before this Sprint.** | **Left as they are:** they do not say which cut made them. *Remove from the Trunk* takes one out. |
| **Q7** | **The Apple faults.** | **Exactly Linux's rules:** the entry moves when the undo has landed; a whole chapter takes its own title; only scenes with text are counted; Set Aside of the only scene or chapter says why not, and Send a Copy works; the keyboard goes to the manuscript when the command is chosen, if finding 10 proves real. |
| **Q8** | **Where this Sprint belongs.** | **[EP-070], as an extra Sprint before S3**, since [EP-065] is closed and [SP-305] raised all of it. *Alternative:* an Epic of its own, for one Sprint. |
| **Q9** | **Tests, and the Mac test of finding 11.** | Core tests for the mark and the cut list; `trunk_passages_smoke` extended; Apple tests in the shared code, run on macOS and the iOS simulator. **Fix finding 11's test here too**, by keeping the autosave out of it. Live passes on Linux, Mac, iPad and iPhone, on **copies** (I-0150). |

## Acceptance criteria

- [x] **AC1** — [T-0947] a whole heading or list item cut, copied, deleted, put in a buffer or sent to the Trunk takes its mark, within a scene and across scenes; part of one does not; typing over it keeps the mark.
- [x] **AC2** — [T-0947] pasted at the start of a paragraph it is a heading or list item again; pasted inside a line, no mark shows. One Undo restores the text exactly.
- [x] **AC3** — [T-0948], [T-0949] set aside, close, reopen, Undo: the text returns and the entry leaves the Trunk; Redo reverses both. Within one scene, across scenes, and for a chapter.
- [x] **AC4** — [T-0949] an undo in a copy, or in a moved work, never takes an entry out; nor does it touch a Send a Copy entry or a Mosaic's passage.
- [x] **AC5** — [T-0949] on Apple, a refused undo or redo moves neither the text nor the entry ([I-0425]).
- [x] **AC6** — [T-0950] on Apple, a whole chapter's cut leaves the next chapter its own title, one Undo restores both, and the card counts only scenes with text ([I-0429]).
- [x] **AC7** — [T-0950] on Apple, the only scene or chapter: Send a Copy works, Set Aside says why not ([I-0426]); Undo straight after a Navigator command goes to the manuscript.
- [x] **AC8** — ctest and every Linux smoke on `scrivi-vm`; the macOS and iOS suites, finding 11's test included; the live passes; CI green.

## Build order

1. Tests that show findings 6–10 on the Mac. 2. T-0950, whose core half is already in. 3. T-0947: the core rule, then Linux, then Apple. 4. T-0948, then T-0949 on both.
5. Every check, then the live passes.

## What was built

- **[T-0947], the mark.** `scrivi_markdown_with_block_mark` (additive) widens a selection of a whole heading or list item to its mark; every cut, copy, delete, buffer and Trunk
  command asks it first (`ManuscriptPresenter.withBlockMark`; Linux `ManuscriptEditor::widenedSelection`). Typing or pasting over does not. A paste inside a line drops the
  mark of its first line (`balancedEdit`, `balancePastePieces`).
- **[T-0948], the cut remembered.** `scrivi_trunk_note_cut` and `scrivi_trunk_cuts` (additive; `scrivi_c_api.cpp:10277`, `:10309`), and an additive `fromNodeID` in each undo's and
  redo's answer: an entry moves only when a step really crossed its cut. The first event has the same ID in every history, so where a step lands is not enough.
- **[T-0949], the later undo.** Each cut is noted as it lands. ⚠️ An earlier session's cuts are read at the window's **first undo or redo**, not when the project opens (Q4's words):
  opening costs nothing more. `ManuscriptStructure.followTrunkCuts` (`:108`), `EditorShell::followTrunkCuts` (`:3344`). On Apple a structural undo moves the entry
  once it has landed ([I-0425]).
- **[T-0950], the Apple faults.** The next chapter keeps its title (`ManuscriptStructure.swift:875`), the card counts scenes with text (`TrunkModel.swift:23`), Send a Copy of the only scene or
  chapter works and Set Aside says why not (`:1122`), the keyboard goes to the manuscript (`SceneNavigatorView.swift:131`), and the Replace All test keeps the autosave out.

**Changed expectations (Q2).** Three checks expected a heading pasted inside a line to read `## Scene## Scene`: one case of the shared `manuscript_format_corpus.json` (run by the Mac and by
Linux's `escape_smoke`) and one Mac test. They now expect the words alone, and a new case checks that a paste at the start of a paragraph keeps the mark.

**Known limits.** Dragging a whole heading with the mouse on the Mac leaves its mark behind. The numbers of a list are not renumbered after a cut, as before. A cut's note that cannot
be written leaves the entry in the Trunk at a later undo, as before this Sprint.

**Tests.** Core ctest: 1086/1086 on the Mac, 1091/1091 on `scrivi-vm`. macOS 510/510. iOS 41/41 (⚠️ none of them drives the heading mark: the live pass does).
All 59 CI smokes on `scrivi-vm`, `trunk_passages_smoke` with §8 and §9 new. `scripts/check-*.sh`: all six.

## Live pass — on COPIES (I-0150)

**To look in the Trunk:** the Trunk is never up beside a project. Close the project's window; in the Landing window choose **The Trunk**. To go on, go back to **The Keep** and
open the copy again. An undo of a change from before the project was closed asks first: choose **Undo**.

### Linux

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, then pull and build `~/Dev/Scrivi`. In the Keep, open
`/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name).

- **L1. A heading goes whole.** In the manuscript, on a new line, write `A Heading`, and a line of text below it. Click in the first line and choose **Format ▸ Heading 2** (Ctrl+Alt+2).
  Select all of the heading's words; right-click ▸ **Cut**. The line below stays ordinary text: it does not turn into a heading, and no `##` shows. **Ctrl+Z** brings the heading back.
- **L2. Pasting it.** In the manuscript, cut the heading again. **Ctrl+V** on an empty line: a heading. **Ctrl+V** in the middle of a sentence: only the words, no `##`.
- **L3. Retitling.** In the manuscript, select all of the heading's words and type others: it is still a heading.
- **L4. Undo after reopening.** In the manuscript, set a sentence aside (right-click ▸ **Set Aside to the Trunk**). Look in the Trunk: it is there. Go back to the Keep, open the copy, click in
  the manuscript and press **Ctrl+Z**. The sentence returns. Look in the Trunk: it is **not** there.
- **L5. Redo after reopening.** Open the copy again, click in the manuscript and press **Ctrl+Shift+Z**. The sentence leaves the page. Look in the Trunk: it is there, once.
- **L6. The same for a chapter.** In the Navigator, first rename a chapter to a name no Trunk card has, such as `L6 Chapter`: an older card of the same chapter looks exactly like the new
  one, since a card shows the date and not the time. Right-click that chapter's row ▸ **Set Aside to the Trunk**. Then do L4's looks and undo. The chapter is back with its title, and
  no card in the Trunk is called *L6 Chapter*.
- **L7. A copy of the work.** Set a sentence aside in the copy and close its window. In the Files app, in `/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture`, copy
  `dumas-prose-timelines-history copy.inkwyn` to a new name. In the Keep, add that new one (if asked, keep it as a copy, not a separate work) and press **Ctrl+Z** in its manuscript. The sentence returns there. Look in the
  Trunk: the entry **is still there**.

### Mac

**Setup.** Build and run `InkwynApp`. Use a copy, such as `dumas-prose-timelines-history copy 2.inkwyn` in iCloud Drive ▸ Scrivi ▸ projects ▸ Scrivi-Dumas-Fixture.

- **M1–M6.** Do L1–L6, with **⌘Z** and **⇧⌘Z**. Headings are **Format ▸ Heading 2** (⌥⌘2). Also, in the manuscript, write `salt` on a line of its own, choose **Format ▸ Bulleted List** (⌥⌘L), select the word and press **⌫**: its bullet goes too.
- **M7. The next chapter's title.** In the Navigator, rename a chapter so you will know it. Right-click the chapter **before** it ▸ **Set Aside to the Trunk**. The renamed chapter keeps its name. Look in
  the Trunk: the card's "more scenes" is one fewer than the scenes the chapter had. Undo in the manuscript brings the chapter and its title back.
- **M8. Undo after a Navigator command.** Type a word in the Navigator's search field. Right-click a scene's row ▸ **Set Aside to the Trunk**, then press **⌘Z** at once: the scene returns, and
  the search word is untouched.
- **M9. The only scene.** In the Keep, make a new work and write a line. In its Navigator, right-click the scene's row ▸ **Set Aside to the Trunk**: a message says why not. **Send a Copy to the
  Trunk** works. Look in the Trunk: the line is there.

### iPad and iPhone

**Setup.** Build and run `InkwynApp-iOS`. In the Files app, duplicate a project's `.inkwyn` package and open the duplicate from the Keep. Do not install a new build between setting aside and undoing: that
may count as moving the work (Q5).

- **P1.** L1–L3, in the manuscript. The heading: touch and hold in its line ▸ **Format** ▸ **Heading 2**. Cut and Paste are in the selection's own menu.
- **P2.** L4–L6 (in the manuscript the selection's menu calls it **Set Aside…**): set aside, look in the Trunk, reopen, Undo, look, reopen, Redo, look.
- **P3.** M7 and M9, from the Navigator (touch and hold a row).
- **P4.** M8 on the iPad.

### iPhone, after the fixes of [I-0435], [I-0436] and [I-0437]

**Setup.** Build and run `InkwynApp-iOS` on the iPhone and hold it upright. In the Files app, duplicate a project's `.inkwyn` package; open the duplicate from the Keep. All of it is in the manuscript
unless a step says otherwise.

- **N1. The buttons,** on the iPhone, the iPad, and the iPhone Duo folded and unfolded. In the manuscript, **Undo** (the arrow curving left) and **Redo** are the first buttons after the one that goes
  back or shows the Navigator, and come before **View**. Type a sentence: **Undo** lights up. Tap it: the sentence goes. Tap **Redo**: it comes back. **Close Project** is last: at the end of the bar, or
  at the bottom of the ⋯ menu.
- **N2. Retitling (L3).** Write a line, then touch and hold in it ▸ **Format** ▸ **Heading 2**. Tap the line three times to select all of it and type other words, key by key: it is still a heading.
- **N3. Sliding.** Select the same heading with three taps and slide a word across the keyboard instead: the word replaces the heading, it is still a heading, and the app keeps responding.
- **N4. Pasting over.** Copy a word from the body text. Select the heading with three taps ▸ **Paste**: it is still a heading.
- **N5. P1–P3 on the iPhone,** with the new **Undo** and **Redo** buttons wherever a step says Ctrl+Z, ⌘Z or Redo. The Trunk is on the Landing Page: close the project first.
- **N6. Folding keeps the cursor ([I-0438], [I-0439]),** on the iPhone Duo, folded, in a copy of the long dumas project.
  1. In the manuscript, tap **‹** to open the Navigator. Open a chapter well into the book and tap one of its scenes. The manuscript opens with that scene's heading in view and the cursor at it.
  2. Go back to the Navigator and tap a scene in a much earlier chapter, then one in a much later one. Each time the scene you tapped is the one you see.
  3. In the manuscript, tap in the middle of a paragraph and type a word. Unfold the Duo: the same paragraph is in view within a second or two, and the app responds. Type a second word.
  4. Fold it. The same paragraph is in view. Type a third word: the three stand side by side where you tapped. If the keyboard has not come back, tap after the second word first, and say so in your report.

- **N7. The launch screen ([I-0440], [I-0441]),** on the iPhone and the iPad, light and dark. Build and run once, **restart the device**, then swipe Inkwyn away in the App Switcher and tap its icon on the Home Screen. While it loads you see the empty Keep —
  **The Keep** at the top, the Shelf at the right, **Begin a Story** at the bottom, a Ground and a Weave behind them, on parchment in light and dark green in dark — never a black or white screen, and those parts stay put when the real Keep appears. On the Duo they shift a little; that is known.
- **N9. The backgrounds ([I-0441]),** on the iPhone and the iPad, light and dark. From the menu at the top left go to **The Keep**, **The Hall** and **The Trunk**, and in the Trunk open a Mosaic: each lies on parchment in light, on dark
  green in dark, to the edges of the screen. The Arcade keeps its sky.
- **N8. The icon ([T-0951]).** On the Home Screen of the iPhone and iPad, and in the Mac's Dock: the new parchment icon. The green one shows where the system's icon style is **Dark** (touch and hold the Home Screen ▸ **Edit** ▸
  **Customize**; on the Mac, System Settings ▸ **Appearance**). On Linux, after a pull and build, the window's icon is the parchment.

### Mac, after the fix of [I-0434]

**Setup.** Build and run `InkwynApp`, then quit it from the Landing Page, with no project open.

- **F1. Double-click with Inkwyn closed.** In the Finder, in iCloud Drive ▸ Scrivi ▸ projects ▸ Scrivi-Dumas-Fixture, double-click `dumas-prose-timelines-history copy 2.inkwyn`. Inkwyn starts and opens that project's manuscript.
- **F2. Double-click with Inkwyn on the Landing Page.** Close the project's window; the Landing Page comes back. Double-click the same package in the Finder: its manuscript opens.

AC5, a refused undo, is covered by tests alone (`trunkRefusedUndo`; `trunk_passages_smoke` §3): it needs the file changed under the open project.

## Out of scope

"Restore to the Manuscript" ([SP-298] Q8); quotations and any other Markdown block; repairing chapter titles that an earlier cut already changed; search in the Trunk (S3).

## Progress log

- 2026-12-23 — 🔵 Planned (user, 2026-12-23: *"Yes, plan it"*): findings 1–11, Q1–Q9, T-0947–T-0950 filed; I-0425, I-0426, I-0429 and I-0430 attached.
- 2026-12-23 — ✅ Q1–Q9 ruled as recommended (user, 2026-12-23: *"As recommended"*). To be activated when [SP-305] closes (user: *"Once SP-305 is closed, activate and implement SP-306"*).
- 2026-12-23 — 🟡 Activated (user, 2026-12-23: *"Once SP-305 is closed, activate and implement SP-306"*): [SP-305] is closed.
- 2026-12-23 — 🟠 T-0947–T-0950 implemented; I-0425, I-0426, I-0429 and I-0430 resolved. All the tests above pass. Not committed; the live passes and CI are left.
- 2026-12-23 — **Linux live pass, first report** (`5b2166f9`; user: *"L1. You don't type a heading. You certainly don't create one by typing ##. L6. Chapter looked, and undone. Went back to the
  Trunk, Chapter still there."*). **L1:** the step was wrong, not the app; L1, M1 and P1 now make headings and list items from the Format menu. **L6:** no fault found. The Trunk's own
  record shows L6's entry created 19:03:22, out at the undo 19:03:49, back at a redo 19:03:59 and out at the undo 19:04:35, before the Landing window came up; it is in `removed/`. The card still
  there is an older one of the same chapter, set aside at 15:11 before this build, which stays by Q6. The two cards read the same. L6 now uses a chapter name of its own. ⏳ L6 to be repeated;
  L2–L5 and L7 not reported.
- 2026-12-24 — ✅ **Live pass complete** (user: *"L1-L7 pass. M1-M6 pass. M7 passes. M8 passes. M9 passes. … P1-P4 passed."*): L6 repeated and L1 as corrected.
- 2026-12-24 — 🟠 [I-0434] found by the user in that pass and fixed here: a double-click that launches the Mac app now opens the project. The Mac app and its tests build; iOS 41/41. ⏳ F1–F2 and CI are left.
- 2026-12-24 — macOS suite, two full runs: 510/511, then 511/511; the test of [I-0434] passes in both. ⚠️ The one failure is T-0740's *the Awakening ends by itself*
  (`ScriviInteropTests.swift:11790`), which this Sprint does not touch: it allows a fixed 0.4 s past the animation, too little when the full run keeps the main actor busy.
- 2026-12-24 — ✅ [I-0434] Verified (user, 2026-12-24: *"I-0304 is verified fixed."*, taken as I-0434).
- 2026-12-24 — ⚠️ **Correction: P1–P4 passed on the iPad only** (user: *"P1-P4 passed on the iPad. They did not pass on the iPhone. On the iPhone, in compact layout, how do I undo/redo? … Second, on
  the iPhone, L3 failed outright."*). The entry above that calls the live pass complete does not hold for the iPhone.
- 2026-12-24 — 🟠 [I-0435] (no Undo or Redo on the iPhone), [I-0436] (L3) and [I-0437] (a freeze found while fixing L3) fixed here. ctest: macOS 1087/1087, `scrivi-vm` 1092/1092; macOS app 511/511; iOS 43/43,
  four times; all 59 Linux smokes pass. Not committed. ⏳ N1–N5 on the iPhone; L3 with a triple click on Linux and the Mac; CI.
- 2026-12-24 — 🟠 [I-0435] changed (user: *"Undo/redo should be first, (i.e. "left or before" View). Close should always be last."*; missing on the iPad and the unfolded Duo): Undo and Redo lead the bar at
  every width on iOS. iOS 43/43, macOS app 511/511. ⏳ N1–N5; N1 on the iPad and the Duo as well.
- 2026-12-24 — ✅ Live pass on `de5564ba`: everything passes but N1 on the folded Duo (user, 2026-12-24: *"N1 Fails on iPhone Duo when folded. Buttons still appear below the Close Button. All other tests, including N1 on other devices and N2-N4 and F1 and F2 pass."*).
- 2026-12-24 — 🟠 [I-0435] fixed again: Undo and Redo are one toolbar item, so the folded Duo's side bar cannot split them. iOS 43/43; the Mac app builds, its tests not run again (Inkwyn was open; the change is
  iOS only). [I-0438] found and filed: folding moves the cursor. ⏳ N1 on the folded Duo, and a look at the iPhone, iPad and unfolded Duo; CI.
- 2026-12-24 — 🟠 [I-0438] fixed here (user, 2026-12-24: *"Fix it now"*): folding or unfolding the Duo keeps the cursor. iOS 44/44, macOS app 511/511; tried in the Duo simulator. Not committed. ⏳ N1 on the folded Duo, N6; CI.
- 2026-12-24 — ✅ N1 passes on the folded Duo (user, 2026-12-24: *"N1 passes."*). N6 could not be done: a scene tapped in the Navigator opened at the wrong text.
- 2026-12-24 — 🟠 [I-0439] filed and fixed here: that jump, a hang of about 7 s as the Duo unfolds, and a cursor sent to the start of the book by a fold soon after a tap. iOS 47/47, macOS app 511/511; tried in the Duo
  simulator with a copy of dumas. N6 rewritten to cover it. Not committed. ⏳ N6; CI.
- 2026-12-24 — 🟠 [I-0440] filed and fixed here (user, 2026-12-24: *"while the app is loading, the screen is black … Can we do something like a screenshot of the empty Keep and use that as the app's launch image?"*): a launch screen that is the empty Keep. 🟠 [T-0951] filed and done here: the new app icon. macOS app 511/511, iOS 47/47, `glyph_smoke` on `scrivi-vm`; launches
  recorded on the iPhone, iPad and Duo simulators. Not committed. ⏳ N6–N8; CI.
- 2026-12-24 — 🟠 [I-0441] filed and fixed here (user, 2026-12-24: *"the background in Dark mode appears black instead of dark green. Also, the empty Keep should have a ground and a weave"*; *"I had thought Light Mode … would show the background
  more "parchment like" like it does on Linux"*): parchment and forest green behind the four places on iOS, and a Ground and Weave on the launch screen. iOS 47/47 and the six source checks; macOS app 511/511 in two of four full runs, the other two failing only the timing-sensitive T-0740 Awakening test (`ScriviInteropTests.swift:11796`), which this change does not touch. Launches recorded on the iPhone, iPad and folded Duo simulators. Not committed. ⏳ N6–N9; CI.
- 2026-12-24 — ✅ N6–N9 pass (user, 2026-12-24: *"N6-N9 pass."*): the live pass is complete on every platform. ⏳ CI; the user's approval to close.
- 2026-12-24 — ✅ Ruled: the manuscript views keep the system's plain background; parchment and forest green are for the Keep, Hall and Trunk only (user, 2026-12-24: *"Leave it plain"*).
- 2026-12-24 — ✅ **Closed** (user, 2026-12-24: *"Verify and close"*). CI: Apple CI ✅ at `6d0cf2b9`; Linux App CI ✅ at `540cf390`; ScriviCore CI at `6b38a24b` (no core change since): both ubuntu jobs and `macos-latest (sanitizers)` ✅, ⚠️ `macos-latest` got no machine and was cancelled. On the user's Mac: iOS 47/47; macOS app 511/511, with T-0740's timing-sensitive Awakening test failing in some runs.

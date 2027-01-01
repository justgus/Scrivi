---
sprint: SP-315
epic: none
status: Closed
platform: Cross
created: 2026-12-30
---

# SP-315 — `[Cross]` Cleanup on every platform: the Issues left over, the tests that fail now and then, and five backlog Tasks

**Status:** ✅ **CLOSED** 2027-01-01 (user, 2027-01-01: *"Close on green"*); T-0556, T-0628, T-0667, T-0784 and T-0981–T-0983, [I-0352], [I-0355], [I-0360], [I-0367], [I-0377], [I-0446], [I-0447], [I-0456], [I-0457], [I-0458] and [I-0459] ✅ Verified; [T-0473] closed, not built. Live pass ✅ on Linux, the Mac, iPad and iPhone; CI ✅ on `8c463e19` (ScriviCore, Linux App) and `15089056` (Apple). Active 2026-12-30 (user, 2026-12-30: *"Activate and build"*); created 2026-12-30 (user, 2026-12-30: *"Let's make a cleanup Sprint for all platforms so far and put the remainder of I-0447, I-0377, I-0446, and I-0367 on it."*). ✅ Q1–Q12 ruled as recommended (user, 2026-12-30: *"As recommended"*).
**Epic:** none.
**Carries, Issues:** [I-0447] (what is left of it) · [I-0377] · [I-0446] · [I-0367].
**Carries, tests that fail now and then:** [I-0352] · [I-0355] · [I-0360] (user: *"likely timing issues … with an eye on eliminating these as well"*).
**Carries, Tasks:** [T-0556], [T-0982], [T-0983] Focus Mode · [T-0784] read an ePub as a manuscript · [T-0628] keep held changes on this machine · [T-0667] paste into AO3 (user: *"We now have access to AO3"*).
**Filed with this plan:** [T-0981] remove a temporary CI job · [I-0456] the visionOS app does not build (Q10).
**Size:** L–XL. [T-0784] and [T-0628] are the large ones. Focus Mode is S–M (it was overstated here at first; the user's design is simpler), and so is everything else together.

## Goal

The small faults left in the backlog are gone on every platform, no test fails without a reason, and the Tasks are done.

## What reading found (2026-12-30, `main` at `82224c00`)

1. **[I-0447], what is left:** on the Mac, iPad and iPhone, *Follow the Source* acts on one tile (`MosaicView.swift:480`, `followCommands(_ t:)`), and the selection bar offers it only for a single passage. Linux acts on every chosen passage. The rest of the Issue was fixed in [SP-314].
2. **[I-0446]:** `PalimpsestView.swift:104` reads the history through the revision being looked at, so *Later* can leave the chosen branch. Linux keeps the branch's tip (`SpyglassPage::tip`).
3. **[I-0377]:** no iPad or iPhone picker that opens a work, a World or an archive says where to start, so the system's last folder is used, even one in Recently Deleted.
4. **[I-0367]:** `ObjectCardKind.all` (`ObjectCard.swift:63`) names the ten kinds and each one's relation type by hand. Linux takes the kinds from the core and the relation type from the project's own vocabulary.
5. **[I-0355], [I-0352]:** 37 core test files name their temporary folder from the clock alone, so two tests started together can share one. Newer tests add the process ID and a counter. Suspected, not proven: neither failure has been seen again.
6. **[I-0360]:** failed once in four runs (2026-11-13), 8 of 8 clean since (2026-12-28). A writer would see the same thing if the fault is in the app: the caret left off screen after reopening.
7. **[T-0556]:** each panel can already be hidden and stays as it was left, on both platforms ([I-0255], [I-0256]). Focus need not touch those settings: it covers them while it is on, so ending it shows what was showing. The Mac has full screen and remembers it for each project (`ProjectWindowFrameStore.swift`). **Linux has no full screen at all**, and its menu bar is inside the window, so it needs a way to be reached.
8. **[T-0628]:** the queue holds its jobs as code in memory (`WriteQueue.hpp`, `Job::run`), so it can't be written to disk as it is. Each job must first carry what it was asked to do, as data.
9. **[T-0473]: nothing would use these three calls.** Linux can reach them, but no Linux window or menu calls them, and neither app can put a timeline in a World. The offset a writer does set, on an imported timeline, already works on both platforms.
10. **[T-0784]:** the core already opens an EPUB's package and finds its cover, for the Arcade and the Hall (`ArcadeDocuments.cpp`). Turning its chapters into a manuscript is new.
11. **visionOS does not build today** (built 2026-12-30: two errors, `ManuscriptPresenter.swift:555` and `:556`). [I-0356]'s own errors are gone; this is a call added on 2026-12-23 (`markdownWithBlockMark`) and missing from visionOS's stand-in engine. The script meant to catch that says all is well, because it looks for `public func` and this is a `public static func`. More errors may appear once these are fixed.

## Questions — ✅ ruled as recommended (user, 2026-12-30: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The order.** | The small Issues and the tests first, then Focus Mode, the ePub, and the held changes last: it is the riskiest, because it handles unsaved writing. You could run the live pass in two halves, after Focus Mode and at the end. |
| **Q2** | **[T-0473]: calls nothing uses** (finding 9). | **Close it.** Nothing a writer can do differs between the platforms. Timelines in Worlds would be a feature of its own, and would bring these calls with it. The other choice: add the three calls and their tests, with nothing to see. |
| ✅ | **Focus Mode, ruled** (user, 2026-12-30: *"Change "Hide All" to "Begin Focus", which becomes "End Focus" to exit."*). | View ▸ **Begin Focus**, which becomes **End Focus**. Only the manuscript is left, full screen on the Mac and Linux. One project at a time: no switching to another while it is on. It is remembered over a quit. *Hide All* and *Restore All* are dropped, and [T-0557] (Buffers for each window) is no longer needed for this. |
| **Q3** | **Focus: other open projects, and ways out to them.** | Their windows are hidden, and come back at *End Focus*. New, Open, Open Recent, the Landing Page and the window list are grey. If a project is opened from outside (Finder, a file manager, Spotlight, a link), Inkwyn asks whether to end Focus and open it. |
| **Q4** | **Focus: how it ends, and what still shows.** | *End Focus* in the View menu, or ⇧⌘F (Ctrl+Shift+F on Linux), which also begins it; both are free today. On Linux the menu bar comes down when the pointer touches the top edge, as on the Mac. Leaving full screen the Mac's own way also ends Focus. Find still opens when asked for, and a warning that writing can't be saved always shows. The panels' own Show commands are grey. |
| **Q5** | **The ePub: what a chapter is.** | The book's own table of contents where it has one, else one chapter per file. |
| **Q6** | **The ePub: covers, title pages, contents and copyright pages.** | Left out when the book marks them as such, and listed in the import's notes. The cover becomes the project's artwork. |
| **Q7** | **The ePub: locked books, and pictures.** | A copy-protected book is refused, with that as the reason. Pictures inside chapters are left out and counted in the notes, as for Word. |
| **Q8** | **Held changes: when they are kept.** | Mac and Linux: the question at quitting or closing gains **Keep Them on This Computer**, as its first choice. iPad and iPhone have no such question, so they are kept whenever the app leaves the screen. They are kept per folder, not per work, so two versions never mix. |
| **Q9** | **Held changes: when the project returns.** | They are saved in order when the project next opens, and the kept copy is then deleted. If a file was changed elsewhere meanwhile, saving stops there, nothing is overwritten, and Inkwyn says which scene and offers the kept text to copy. ⚠️ Until then, that writing is on this computer outside the project. |
| **Q10** | **[I-0456] visionOS** (finding 11). | Yes: make it build, and make the script catch this kind of gap. It stays a stand-in, as you described it. |
| **Q11** | **Which folder the iPad and iPhone pickers open in** ([I-0377]). | The folder of the work opened most recently that still exists and isn't in Recently Deleted. The same for works, Worlds and archives; picture pickers stay as they are. |
| **Q12** | **The Audit Check and the backlogs.** T-0390, T-0391 and T-0418 stayed in the Task backlog for four months after they were verified. The Check looked only at the Epic's own records. | Add a check to `Audit-Guidelines.md`: nothing verified or closed may still be in a backlog. Then clear what it finds. I looked today: T-0416 is the only one left, and two Issue rows left behind by [SP-314]’s close are already removed. |

## Acceptance criteria

- [x] **AC1** — [I-0447] *Follow the Source* acts on every chosen passage on the Mac, iPad and iPhone, from the bar, the menu and a right-click or long press.
- [x] **AC2** — [I-0446] *Later* stays on the branch being read, up to its end.
- [x] **AC3** — [I-0377] as Q11.
- [x] **AC4** — [I-0367] the Mac, iPad and iPhone cards come from the core's kinds and the project's vocabulary; a test fails if a kind has no card.
- [x] **AC5** — [I-0355], [I-0352]: every core test has a folder of its own, from one shared helper; 40 full parallel runs pass. The old naming is first made to fail on purpose, to show it was a cause.
- [x] **AC6** — [I-0360] 40 runs under load pass. If one fails, the cause is found: the app is fixed if a writer could meet it, else the test.
- [x] **AC7** — Focus Mode as ruled, and as Q3 and Q4, on Linux, the Mac, iPad and iPhone: *Begin Focus* leaves only the manuscript, full screen; *End Focus* brings back exactly the panels, the window and the other projects that were there. After a quit in Focus, Inkwyn opens in it, and *End Focus* still brings everything back. A window that was already full screen stays so.
- [x] **AC8** — [T-0784] as Q5–Q7: Import ▸ Manuscript… of an EPUB makes a project with its chapters, title, authors and cover; a completed EPUB can be read, counted and exported like a Word document; on every platform.
- [x] **AC9** — [T-0628] as Q8 and Q9, with core tests: kept, quit, returned and saved in order; a file changed meanwhile is never overwritten; a quit halfway through loses nothing.
- [x] **AC10** — [T-0473] as Q2: ⛔️ closed 2026-12-30, not built → [`Task-closed-0473.md`](../../Tasks/Closed/Task-closed-0473.md).
- [x] **AC11** — [T-0667] a chapter copied with *Copy as HTML* and pasted into AO3 looks right in AO3's own preview.
- [x] **AC12** — [T-0981] the `indent-asan` CI job is gone. [I-0456] as Q10. Q12's check is written and the backlogs are clear.
- [x] **AC13** — every Linux smoke and ctest on `scrivi-vm`; the Mac and iOS suites; the live pass; CI green.

## Build order

1. [T-0981], [I-0456], Q12. 2. [I-0355] and [I-0352], then [I-0360]. 3. [I-0447], [I-0446], [I-0377], [I-0367]. 4. [T-0556], [T-0982], [T-0983]. 5. [T-0784]. 6. [T-0628]. 7. The live pass; [T-0667] is a step of it.

[T-0667] is the user's to run, in their own AO3 account, and stops at the preview: nothing is posted. It does not wait for the build, because *Copy as HTML* is already in the app.

## Left out

- **[I-0444]**, closed (user, 2026-12-30: *"Close it."*). Its code is unchanged, so the live pass has one step that looks for a stray backslash in the readers.
- **[I-0318]** (the caret after a large cut) stays in the backlog.

## Log

- 2026-12-30 — created in 🔵 Planning. Closed or verified the same day, on the user's word: I-0301, I-0308, I-0317, I-0349, I-0354, I-0356, I-0359, I-0444.
- 2026-12-30 — Focus Mode redesigned by the user (user, 2026-12-30: *"Change "Hide All" to "Begin Focus", which becomes "End Focus" to exit."*): *"I think we can get it all into one Sprint."* [T-0982] and [T-0983] filed; [T-0557] stays in the backlog, unassigned; Q3 and Q4 are new.
- 2026-12-30 — Q1–Q12 ✅ ruled as recommended (user, 2026-12-30: *"As recommended"*); [T-0473] closed (Q2).
- 2026-12-30 — 🟡 Active (user, 2026-12-30: *"Activate and build"*).
- 2027-01-01 — ✅ **Closed** (user, 2027-01-01: *"Close on green"*). T-0556, T-0628, T-0667, T-0784 and T-0981–T-0983, [I-0352], [I-0355], [I-0360], [I-0367], [I-0377], [I-0446], [I-0447], [I-0456], [I-0457], [I-0458] and [I-0459] ✅ Verified; [T-0473] closed, not built. Live pass ✅ on Linux, the Mac, iPad and iPhone; CI ✅ on `8c463e19` (ScriviCore, Linux App) and `15089056` (Apple).

## What was built (2026-12-30) — ✅ verified 2027-01-01

- **[T-0981], [I-0456], Q12.** The `indent-asan` job is gone. visionOS builds; `check-engine-stub-parity.sh` now also sees static calls. `Audit-Guidelines.md` has check 8 (nothing verified or closed stays in a backlog).
- **[I-0355], [I-0352]:** the cause was real: two test processes started together shared a folder named by the clock. 1,000 cold starts with the old names collided 6 times, 2,000 with the new names never. One helper (`ScriviCore/tests/mocks/UniqueStamp.hpp`) in 42 files; 40 of 40 full parallel runs pass.
- **[I-0360]:** a fault in the Linux editor, not only the test: a change of the window's width while the page was still being laid out lost the caret's place. Before: 6 of 40 failed under load. After: 40 of 40 pass, and with the fix off the new check fails.
- **[I-0447], [I-0446], [I-0377], [I-0367]** on the Mac, iPad and iPhone, as planned. ⚠️ [I-0377]'s starting folder has no automatic test.
- **[T-0556], [T-0982], [T-0983] Focus Mode:** `FocusMode.swift`; on Linux `AppEnvironment::beginFocus` / `endFocus`, `ScriviWindow::setFocusMode`, `EditorShell::setFocusMode`. Tests: `focusModeKeepsThePanels`, `toolbar_smoke`.
- **[T-0784]:** `ManuscriptEpub.cpp`; the import, the Hall and the Arcade read an ePub (EPUB 3 nav, EPUB 2 NCX). A protected or textless one is kept as it is in the Hall and Arcade, and refused by Import. A JPEG cover is kept as it came and exported as a JPEG. ⚠️ An ePub already in the Hall or Arcade stays unread until it is added again.
- **[T-0628]:** the queue's jobs carry their request as data; `scrivi_keep_held_writes`, `scrivi_restore_kept_writes`, `scrivi_forget_kept_conflicts`; one file per folder in the app's own `KeptWrites/`. The test really quits: another process keeps and ends. If the project's undo history was written elsewhere meanwhile, the words are saved and only the kept undo steps are dropped. A held split or merge alone is kept without asking.

**Tests:** core 1,105 on the Mac and 1,110 on `scrivi-vm`; Mac 522; every Linux smoke. The full Mac and Linux runs made at the same time each failed once in the Arcade's EPUB Reader (load); alone, 2 of 2 and 6 of 6 pass. ⛔ **The iOS tests build but did not run:** the simulator cannot start on this Mac today (its audio service fails with an input/output error). Qt 6.4 is compiled first by CI.

## Live pass

Linux is `~/Dev/Scrivi` on `scrivi-vm`, built from your push. "All" is Linux, Mac, iPad and iPhone.

**First half: Focus Mode and the small fixes**

| # | Where | Do | Expect |
|---|---|---|---|
| **F1** | Linux, Mac; an open project's window, with a second project's window also open | Hide one panel, then View ▸ **Begin Focus**. | Only the manuscript, full screen. The other project's window is hidden. The command reads **End Focus**. New, Open, Open Recent and the Landing Page are grey. |
| **F2** | The same window, in Focus | Touch the top edge with the pointer. Open Find. Then View ▸ **End Focus**. | The menu bar comes down; Find opens. Afterwards the same panels as before F1, the window at its old size and place, and the other project's window back. |
| **F3** | Linux, Mac | Begin Focus with ⇧⌘F (Ctrl+Shift+F on Linux), then leave full screen the system's own way. | Focus ends too. |
| **F4** | Linux, Mac | Begin Focus, quit Inkwyn, start it again. Then End Focus. | It opens in Focus on that project; End Focus brings the panels back. |
| **F5** | Mac; a second project's window that is itself full screen | Begin Focus in the first project, then End Focus. | The second project's window comes back. |
| **F6** | iPad, iPhone; an open project | Begin Focus from the View menu, then End Focus. | Only the manuscript; then the panels as they were. |
| **F7** | Mac; in Focus | In Finder, double-click another project. | Inkwyn asks whether to end Focus. *Stay in Focus* opens nothing. |
| **S1** | Mac, iPad, iPhone; an open Mosaic in the **Trunk** | Choose three passages, then *Follow the Source*, from the bar and from a right-click or long press. | All three follow. |
| **S2** | Mac, iPad, iPhone; an open project | In a scene, type a sentence, **Undo** it, then type a different one. The sentence you undid is an "undone branch". Open the **Spyglass** on that scene, choose that branch, go back a few steps, then *Later* to its end. | It stays on that branch. |
| **S3** | iPad, iPhone; the **Keep** | Add a project with the file picker. | It starts in the folder of the work you opened last, not in Recently Deleted. |
| **S4** | Mac, iPad, iPhone; the **Hall** and the **Arcade** | Read a work that has lines beginning with a number and a full stop, `*` or `#`. | No stray backslash ([I-0444]). |

**Results, first run** (user, 2026-12-31, on `617b45f4`)

| Steps | Result |
|---|---|
| F1–F4, F6, F7, S1, S3, S4, E2, E3, H1–H4, A1 | ✅ Pass |
| **F5** | ✅ Linux · ❌ Mac → [I-0458] |
| **S2** | ⏳ Not run: the step did not say what an undone branch is. Rewritten. |
| **E1** | ✅ Mac · ❌ Linux → [I-0457] · ⏳ iPad, iPhone: the step named a menu they do not have. Rewritten. |

**Results, second run** (user, 2027-01-01, on `a29d07fd`)

| Steps | Result |
|---|---|
| F5 (Mac), E1 (Linux), S2 (Mac, iPad, iPhone) | ✅ Pass |
| E1 (iPad, iPhone) | ❌ Import can only be found inside an open project → [I-0459]. K1 and K2 replace it. |

**Third run** (user, 2027-01-01, on `15089056`): ✅ K1 and K2 pass on all platforms. **The live pass is complete.**

| # | Where | Do | Expect |
|---|---|---|---|
| **K1** | iPad, iPhone; the **Keep**, no project open | Top-left menu ▸ **Import ▸ Manuscript…**, choose an ePub. | A new project on the Keep: its chapters as in the book's contents, its title, authors and cover. The notes name the pages left out and count the pictures. |
| **K2** | All; the **Keep** | Long-press (Mac, Linux: right-click) the open Ground, not a Folio. | The same menu: **Add a Work…**, which asks for an Inkwyn project, and **Import ▸** Manuscript…, Scrivener Project…, Archive…. |

⚠️ CI on `a29d07fd`: the Linux app job failed in `hall_smoke` §8. The test counted the Hall's covers before §6's removed duplicate had left the grid. Reproduced by slowing the Hall's read (the same four failures); the fixed test passes with the same delay. The app was not at fault.

⚠️ CI on `15089056`: the core job failed in *Hall: Find…*, which searched for "2026", the year its editions are told. They are told today, so it failed from 1 January 2027. The year now comes from the edition. The app was not at fault.

**Second half: the ePub and the held changes**

| # | Where | Do | Expect |
|---|---|---|---|
| **E1** | All; an open project. Linux: also with no project open, from the **Keep** and the **Arcade** | File ▸ Import ▸ **Manuscript…** (iPad, iPhone: **⋯ ▸ Import/Export ▸ Import ▸ Manuscript…**), choose an ePub from outside Inkwyn, and make a new project of it. | Its chapters as in the book's contents, its title, authors and cover. The notes name the pages left out and count the pictures. |
| **E2** | All; the **Hall** | **Add a Completed Work…**, choose an ePub. Read it, then export it to Word. | It has a word count, opens in the reader and exports. |
| **E3** | Any; a copy-protected ePub, if you have one | Import it. | Refused, because it is copy-protected. |
| **H1** | Linux, Mac; a **copy** of a project on a drive or share that you can disconnect | Type a sentence, disconnect the drive, type another, then quit. Choose **Keep Them on This Computer**. | Inkwyn quits. |
| **H2** | The same computer | Reconnect the drive, start Inkwyn and open that project from the **Keep**. | Both sentences are there, and Undo takes the last one back. |
| **H3** | The same | Do H1 again. Before opening the project, change that scene's file on the drive with another program. Then open the project. | Inkwyn says which scene was not saved and overwrites nothing. **Copy the Kept Text** pastes your sentences. After **Stop Keeping It**, it no longer asks. |
| **H4** | iPad; a project on a USB drive | Type, pull the drive, type again, go to the Home Screen, close Inkwyn in the app switcher. Reconnect the drive and open the project. | Both sentences are there. |
| **A1** | Any; an open project | Copy a chapter with **Copy as HTML**, paste it into a new work's HTML box on AO3, choose **Preview**. Post nothing. | It looks right ([T-0667]). |

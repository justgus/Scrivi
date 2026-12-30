# Verified Issues — I-0431 – I-0440

*Last Updated: 2026-12-30 — I-0433 archived with [SP-313]'s close (user, 2026-12-30: *"Close SP-313"*).*
*Last Updated: 2026-12-24 — I-0435–I-0440 archived with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).*
*Last Updated: 2026-12-24 — I-0434 archived (user, 2026-12-24: *"I-0304 is verified fixed."*, taken as I-0434).*
*Last Updated: 2026-12-23 — batch opened: I-0431, I-0432 archived with [SP-305]'s close (user, 2026-12-23: *"Verify and close"*).*

---

## I-0440: `[iOS]` The screen is black while the app loads

**Found:** 2026-12-24, the user, on the iPhone and iPad: *"while the app is loading, the screen is black. I thought we had addressed that with a launch image."*
**Cause:** there never was a launch image. The iOS target's launch screen was generated empty, so iOS showed its plain background: black in dark mode, white in light.
**Fix:** `Inkwyn/App/LaunchScreen.storyboard` draws the empty Keep: its name and glyph, the collapsed Shelf and *Begin a Story*, light and dark. Laid out, not one screenshot, which would be stretched on every size but
its own. The lettering is `InscriptionArt`'s own drawing (`Inkwyn/Assets.xcassets/Launch/`). `INFOPLIST_KEY_UIStatusBarHidden` ([SP-046], no reason recorded) is removed: it only hid the clock during the launch, and
that gave the launch screen the wrong margins.
**Checked** in recordings of the launch: iPhone 18 Pro, light and dark, and iPad Pro 11-inch, both ways up — launch screen and Keep lie at the same points.
⚠️ **Limits:** on the iPhone Duo, folded or not, the picture shifts as the Keep takes over: iOS gives the launch screen no margin for the Duo's side strip, and a launch screen cannot tell a Duo. A Shelf set to the left shows on
the right until the Keep appears. A change to those parts of the Keep has to be made in the storyboard too. An iPhone sideways was not looked at.
**Severity:** Medium.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

---

## I-0439: `[iOS]` In a long manuscript, a jump or a fold can show the wrong text

**Found:** 2026-12-24, the user, on the folded iPhone Duo in [SP-306]'s N6: *"I can't get to where I want to type the word for N6! Every time I go back to the Navigator and tap on iRaoul is not a poser, while folded,
the app takes me only partway there."* Reproduced in the Duo simulator with a copy of the user's 2.9-million-character dumas project. Three faults, all in `Inkwyn/Views/ManuscriptUITextView.swift`:
1. **The jump.** The cursor went to the right scene, but the page showed another. TextKit 2 works with estimated heights, and scrolling by them left other text drawn at the place it reported for the cursor (up to 48,000 characters
   away). **Fix:** `centre` moves TextKit to the text first (`relocateViewport`). An undo or a Find match far away takes the same jump (`ManuscriptFind.swift`).
2. **A new width.** As the Duo unfolds, the text's width changes; UIKit then laid out over and over for about 7 s, the app not responding, and could stop at another scene. **Fix:** `layoutSubviews` goes straight to the text that showed.
3. **The cursor at 0 (a hole in [I-0438]'s fix).** If the fold came soon after a tap, UIKit moved the cursor to the start of the book while the old view gave up the keyboard, and that was recorded: the next words went to another
   scene. **Fix:** the view keeps its cursor while it gives up the keyboard (`keepingSelection`).
**Tests:** `everyJumpShowsItsText` and `newWidthKeepsThePlace` (both fail without their fix; the second took 14 to 20 s), and `resigningKeepsTheCaret`. In the Duo simulator, with the dumas copy: jumps forward and back land on the scene;
words typed folded and unfolded stand side by side; the unfold no longer hangs.
⚠️ **Limit:** as in [I-0438], iOS sometimes takes the keyboard back as the Duo folds and does not return it (seen in the simulator, folding within 2 s of typing); a tap in the text brings it back. The Mac has its own jump code, not changed.
**Severity:** High — words could be typed into the wrong scene.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

---

## I-0438: `[iOS]` Folding or unfolding the Duo moves the cursor to the start of the scene

**Found:** 2026-12-24, in the iPhone Duo simulator (27.1), both ways, while fixing [I-0435]. The next words typed went to the wrong place.
**Cause:** width compact and width regular have different layouts (`Inkwyn/Views/EditorView.swift`), so the manuscript's view is made anew. It resumes through `restoreWritingSurface`, but the
saved place it reads is used up when the project opens, so it fell back to the scene's start.
**Fix:** a view made anew takes the caret's scene and place from the loader, which hears every caret move. `Inkwyn/Views/ManuscriptUITextView.swift` (`restoreWritingSurface`); iOS only.
**Test:** `remadeViewKeepsTheCaret` (fails without the fix). In the Duo simulator, a 12-paragraph scene with the cursor in the middle: unfolding and folding both keep it, and typing goes on there.
⚠️ **Limits:** a selection becomes a cursor at its start; the page returns to the cursor, even if the writer had scrolled away. A key that arrives in the instant of the fold is lost and leaves the keyboard
down until a tap: iOS's keyboard service drops and restores the keyboard as the Duo folds (seen in the simulator's log). A narrowed iPad window takes the same code; not tried.
**Severity:** Medium.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

---

## I-0437: `[iOS]` Sliding a word over some selections freezes the app

**Found:** 2026-12-24, in the simulator, while fixing [I-0436]; a sample of the stuck app names the line.
**What:** a slid word (or a keyboard suggestion) that replaces a selection the rules must rewrite locks the app for good; it has to be force quit. With [I-0436]'s fix a whole heading is such a selection.
⚠️ By the code, bold or italic text cut through by the selection was one already; that case was not tried.
**Cause:** the keyboard asks `textView(_:shouldChangeTextIn:replacementText:)` from inside its own queue. The rules' edit was made, and the caret moved, before the answer, and the keyboard then waited for
itself.
**Fix:** the edit goes in right after the answer, if the text has not changed since (`ManuscriptUITextView.shouldChange`).
**Test:** `typingOverWholeLineKeepsMark` (nothing changes before the answer); the slide itself was repeated in the simulator.
**Severity:** High.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

---

## I-0436: `[Core]` Typing over a heading selected with a triple tap turns it into body text

**Found:** 2026-12-24, the user, on the iPhone in [SP-306]'s live pass: *"L3 failed outright."*
**Cause:** a triple tap (or a triple click, or Select All in a one-line scene) takes the heading's hidden `## ` into the selection, and typing then replaced it. A double tap starts after the mark,
so it passed. The rule is the core's, so every platform had it; list items too.
**Fix:** typing or pasting over a selection that took in the mark keeps the mark, as [SP-306] Q1 ruled (`balancedEdit`, `ScriviCore/src/markdown/Editing.cpp`). A delete, a Return, and Inkwyn's own
copy with its own mark still replace it.
**Also fixed (iOS):** an undo that brought a heading back could leave the caret inside the hidden mark, where typing would break the heading (`structurePlaceCaret`).
**Tests:** a core test, `blockMarkGoesWithItsText` (Mac), `typingOverWholeLineKeepsMark` and `undoneCaretLeavesHiddenMark` (iOS), `trunk_passages_smoke` §8 (Linux). ⚠️ 17 of the 5,661 answers recorded
from Apple's old code (`markdown_editing_parity.jsonl`) were re-recorded, the old answer kept beside each: all 17 start inside a hidden mark, and each now equals the same edit made from just after it.
**Severity:** Medium.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

---

## I-0435: `[iOS]` The iPhone has no Undo or Redo to tap

**Found:** 2026-12-24, the user, on the iPhone in [SP-306]'s live pass: *"in compact layout, how do I undo/redo? I can't find those controls anywhere."*
**Cause:** Undo and Redo were only on ⌘Z, the iPad's menu bar and iOS's own gestures (three-finger swipe, shake). At width compact nothing on screen offered them. Older than [SP-306].
**Fix:** two buttons on the manuscript's bar, dimmed when there is nothing to do (`HistoryCapture.Offer`). They run the same undo as ⌘Z. `Inkwyn/Views/ProjectToolbar.swift`.
**Changed the same day (user):** they first sat at the end, after Close, and only at width compact, so the iPad and the unfolded Duo had none: *"Undo/redo should be first, (i.e. "left or before" View).
Close should always be last."* They are now the first items on the bar at every width, on the leading side; the iOS toolbar only, the Mac's is unchanged.
**Test:** `systemUndoRunsHistory` checks what enables them; the bar was looked at in the iPhone 18 Pro (upright and sideways) and iPad Pro 11-inch simulators.
**The folded Duo (user, 2026-12-24: *"N1 Fails on iPhone Duo when folded. Buttons still appear below the Close Button. All other tests, including N1 on other devices and N2-N4 and F1 and F2 pass."*):** its bar runs down the side, and with the keyboard up there is room for one button only. The system split the pair and put
Redo at the end of ⋯, after Close; reproduced in the Duo simulator. Undo and Redo are now ONE toolbar item, which the system keeps whole and puts at the top left. Checked in the simulators with the
keyboard up: Duo folded and unfolded, iPhone 18 Pro, iPad Pro 11-inch.
**Severity:** Medium.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

---

## I-0434: `[Apple]` Double-clicking a project to launch the Mac app shows the Landing Page instead of the project

**Found:** 2026-12-24, the user, after [SP-306]'s Mac live pass: with Inkwyn last quit on the Landing Page, a double-clicked `.inkwyn` starts the app on the destination last shown there. Expected (user): *"when double clicking a project package … the app will load the Manuscript View with that project loaded"*.
**Cause:** macOS hands a launching double-click to `AppDelegate.application(_:open:)` while the app starts, but `onOpenURLs` was set later, in `launchSetup`, so the URL was dropped without a word. The app's log agrees: a launch at 11:19:44 and no project window made.
Older than [SP-306]. With a project open at the last quit, the restored session hid it. A double-click while the app runs was not affected. iOS has its own path (`launchURL`, [SP-224]).
**Fix:** `Inkwyn/App/ScriviApp.swift` — URLs that arrive before the handler is set are held and handed over once. The handler is now set after the session restore, so the project double-clicked is in front of the restored ones and is never loaded twice.
**Test:** `FinderOpenTests.heldUntilReady`. It passes on the Mac.
**Severity:** Medium.
**Sprint:** [SP-306].
**Status:** ✅ **Verified** 2026-12-24 (user, 2026-12-24: *"I-0304 is verified fixed."*, taken as I-0434).

---

## I-0432: `[Linux]` Opening a work from the Keep freezes the window while its summary is read

**Found:** 2026-12-23, by the user, who had to force quit. The diagnostic log has both sessions.
**What:** `LandingWindow::openPath` (`platforms/linux/src/LandingWindow.cpp:605`) reads the summary on the GUI thread, for the question about copies ([SP-293], T-0897), before
"Opening…" is shown. With a stale cache ([I-0431]) that froze the window for 18.2 s (15:10:19–15:10:37). In the session that was force quit it also had to wait for two summaries already
running, 28 s and counting; about 7 more were left. `KeepModel::keptCopyOf` (`KeepModel.cpp:921`) reads another one there, under a `shortcut:` comment that names this limit.
**It is asked too often as well:** every showing of the Keep or the Trunk starts a new refresh of every work, without stopping or joining the one before; five slow reads queued in
one minute. ⚠️ The Trunk's and the change of destination's refresh came with [SP-304]'s step 13 fix (`LandingWindow.cpp:341`).
**Fix:** "Opening this project…" shows first; the question about copies is then answered off the GUI thread (`KeepModel::findKeptCopy`, which `admit` uses too), and for a work opened
from its own place in the Keep it reads nothing. The Keep reads its works once at a time, with at most one read waiting (`KeepModel::refresh`). Cancel in the question also
forgets the link that asked for the opening; it used to be followed in whatever opened next.
⚠️ **What is left:** the ID is read with the whole summary, so a project with a stale cache that is opened from elsewhere, or while the Keep is reading it, still takes its time; "Opening
this project…" shows and the window responds.
**Test:** `keep_smoke` §4: opening makes no core call on the GUI thread, for a work in the Keep and for a copy; eight showings during a slow read cost one more read.
**Severity:** High — the window looks dead, and nothing says why.
**Sprint:** [SP-305] → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md) (user, 2026-12-23: *"Fix it now"*).
**Status:** ✅ **Verified** 2026-12-23, with [SP-305]'s close (user, 2026-12-23: *"Verify and close"*).

---

## I-0431: `[ScriviCore]` Undoing a cut across scenes, or pasting scenes, leaves the word-count cache stale, so every later summary reads every scene

**Found:** 2026-12-23, by the user on Linux (*"I went to open Dumas from the Keep.  It stopped responding."*). ✅ Reproduced with a core test on the Mac: after a cut the summary
comes from the cache; after its undo it is a `scan`; and it stays a scan through the next cut.
**What:** a paste (an undo of a cut is one) puts the scenes it creates into the index without their word counts (`createdLocations`, `ScriviCore/src/manuscript/RangeOperations.cpp:891`),
so `ProjectIndex::totals()` has no total and `.scrivi-cache/summary.json` is marked stale. `scrivi_get_project_summary` then reads every scene, and by design writes nothing
([SP-245] Q3), so each later call pays again until the project is opened. For Dumas on the VM's share: 16–19 s and 2,481 file operations a call, against about 0.15 s and 8.
Shared by every platform; the Mac asks off its main thread.
**Fix:** a paste gives the scenes it creates the counts and dates of their new sidecars, and patches the caret scene's; a cut patches the scene that survives it
(`RangeOperations.cpp`).
**Also found and fixed:** the survivor's (and the caret scene's) new count never reached the index, so after a cut across scenes the summary came from the cache and was **wrong** (8 words for 7
in the test) until the project was next opened. The Keep's Folio and a told edition's word count read it. The scenes' own counts were right.
**Test:** *Summary: a cut across scenes, its undo and its redo keep the cache fresh AND exact* (`KeepCApiTests.cpp`); it fails on the old code both ways.
**Severity:** Medium by itself; High with [I-0432].
**Sprint:** [SP-305] → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md) (user, 2026-12-23: *"Fix it now"*).
**Status:** ✅ **Verified** 2026-12-23, with [SP-305]'s close (user, 2026-12-23: *"Verify and close"*).

---

## I-0433: `[Linux]` The Landing window takes about 400 ms a frame on the VM while its Ground moves

**Found:** 2026-12-23, in the same log: median 395–440 ms, for 63 s at 14:54 and 18 s at 15:10, against a timer of 50 ms. The GUI thread is then busy almost all the time, so clicks lag.
⚠️ Inferred, not measured: that it is the Keep, because each run starts once its Folios are read. The log names no destination. The VM draws in software; a machine with a GPU may differ.
**The Trunk too, 2026-12-24 ([SP-307]):** a frame of it takes about 67 ms (1600 × 1000, offscreen, Debug) against the same 50 ms timer. The user's live pass: the movement is
*"jerky (i.e. not smooth)"*, but *"does not appear to cause lag in the UI"*.
**Way round:** Settings ▸ Keep's Rest, or the desktop's Reduce Motion, stills the Ground.
**Measured 2026-12-28** (`scrivi-vm`, Debug, 1600 × 1000, into a picture): the Keep's Ground 12 ms and its Weave 4 ms, the Trunk's Ground 5 ms. So most of a frame is not the Ground. ⚠️ By reading: every Folio is drawn anew each frame, its artwork scaled afresh (`KeepSurface::paintFolio`).
**Fix direction:** measure a frame first (which layer costs what, at the user's window size); keep what does not move as a picture; lengthen the timer when a frame overruns it.
**Severity:** Medium.
**Sprint:** [SP-313] → [`../../Sprints/Closed/Sprint-SP-313.md`](../../Sprints/Closed/Sprint-SP-313.md)
**Cause, measured 2026-12-28** (`scrivi_linux_frame_probe`: `scrivi-vm`, Debug, 1600 × 1000, ten Folios with artwork, the median of 15): of the Keep's 191 ms, the Folios were 175; the Trunk's frame was 114 ms. Every cell of every Folio was laid out and its artwork scaled again each frame.
**Fix:** `platforms/linux/src/KeptPictures.hpp`: an unchanged Folio, Trunk object, or Mosaic passage or Folio is kept as a picture, and drawn again when anything it shows changes. **The whole window's frame is now 10 ms in the Keep and 5 ms in the Trunk** (Q10's limit: 50). `keep_smoke` §6b: nothing drawn afresh while nothing changes; a choice, a size and the palette each redraw; the picture is the drawing itself.
⚠️ While a Folio is dragged, glides or zooms it is still drawn each frame, as before.
**Status:** ✅ **Verified** 2026-12-30, with [SP-313]'s close (user, 2026-12-30: *"Close SP-313"*): live-pass step 10, and the figures in the Sprint's record.

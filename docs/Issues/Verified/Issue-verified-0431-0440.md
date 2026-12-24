# Verified Issues — I-0431 – I-0440

*Last Updated: 2026-12-24 — I-0434 archived (user, 2026-12-24: *"I-0304 is verified fixed."*, taken as I-0434).*
*Last Updated: 2026-12-23 — batch opened: I-0431, I-0432 archived with [SP-305]'s close (user, 2026-12-23: *"Verify and close"*).*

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

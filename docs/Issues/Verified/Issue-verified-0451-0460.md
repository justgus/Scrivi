# Verified Issues — I-0451 – I-0460

*Last Updated: 2026-12-30 — batch opened: I-0451–I-0455 archived with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*).*

---

## I-0451: `[Linux]` The Arcade Reader's smoke fails now and then when the machine is busy

**Found:** 2026-12-30, by [SP-313]'s full runs on `scrivi-vm`. Six at once: 3 of 9 fail on `253a3275` (before the Sprint), 3 of 9 with it. Alone it passes. It passed in CI on the last pushes.
**What:** `arcade_reader_smoke`, one of three checks: *§4 larger text: more pages (6 → 6)*, *§7 Go to Note: the note's own page (chapter 1, page 0)*, or *§4 and its page is shown: 0*.
**Likely:** a page count or place read before WebEngine has laid the chapter out again. ⚠️ Not looked into: if the Reader does it and not only the test, *Go to Note* on a busy machine can land on the chapter's first page.
**Severity:** Low.
**Read 2026-12-30:** `ArcadeEpubHost::relayout` drops a size change made while a page is being laid out, and nothing asks again; this fits *6 → 6*, and would be the Reader's fault. Not reproduced.
**Sprint:** [SP-314] → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md).
**Status:** ✅ **Verified** 2026-12-30, with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). Resolved 2026-12-30 — **mostly the test's fault:** copies run at once shared one settings file and changed each other's text size; each run now has its own (`XDG_CONFIG_HOME`). The Reader had a real fault beside it, by reading: a size changed while a page was being laid out was dropped; it is now laid out when that ends (`ArcadeEpubHost::again`). 40 of 40 runs pass, six at once; before, 27 of 40.

---

## I-0452: `[Cross]` The Keep refuses a copy of a work that is set aside, and says it is in the Keep

**Found:** 2026-12-30, by the user on Linux (*"It is telling me there that dumas-prose-timelines-history copy is already in the Keep and so I can't add this version of this project.  However, Nothing in the Keep currently indicates that that project is in the Keep.  In fact, the dumas... copy was "Set Aside" a while ago and now resides in the Trunk."*).
**What:** a work set aside keeps its one entry in `keep.json`. The check for a copy (`KeepModel::findKeptCopy`; the Mac's `AppEnvironment.originalOfCopy`) ignores `setAsideAt`, so the question names the Keep, and its advice
(*remove the other from the Keep first*) cannot be followed from the Trunk. Adding the set-aside package itself opens it and leaves it in the Trunk without a word.
**Until fixed:** in the Trunk, *Resume Production* on the work; in the Keep, *Remove from the Keep*; then add the other. Neither touches a package on disk.
**Severity:** Medium.
**Ruled:** both versions are kept, the older in the Trunk (user, 2026-12-30: *"No! B! no additional sprint.  Add it to SP-314."*): T-0977–T-0979.
**Sprint:** [SP-314] → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md).
**Status:** ✅ **Verified** 2026-12-30, with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). Resolved 2026-12-30 — the Trunk has a list of its own, so a work there no longer hinders another version (T-0977–T-0979).

---

## I-0453: `[Linux]` "The Hall could not be changed", and the Hall empties, while the shared folder is busy

**Found:** 2026-12-30, by the user on Linux at step V5 (user, 2026-12-30, [SP-314] live pass: *"Received an error message stating that "The Hall could not be changed"  The Hall appeared empty.  Check the logs."*).
**What:** nothing was lost: the change was written at 11:36:20, 14 s after it was asked for. Linux gave every read and write of the Hall 5 s, then called a write failed and a read "the folder has gone", which empties the Hall until the next read. The load compared every edition's text and artwork to look for duplicates: about 4 s on the share with nothing else running, 5–20 s while the Trunk read Dumas (`scrivi_trunk_work_profile`, 95 s in the user's log).
**Fix:** only the question whether the folder answers is timed, as on the Mac (`HallSurface::load` / `readHall`); a write, a read, Find and Read wait for their answer. The core reads two editions' files only while they can still be the same (`sameStoredTelling`): the Hall's reads now take about 0.25 s while the Trunk reads Dumas.
**Test:** `hall_smoke` §8 (a folder that is held for 6.5 s), `BibliographyCApiTests`.
**Severity:** Medium.
**Sprint:** [SP-314] → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md).
**Status:** ✅ **Verified** 2026-12-30, with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). Resolved 2026-12-30.

---

## I-0454: `[Cross]` The destination menu is not the same on every platform

**Found:** 2026-12-30, by the user at step V1 (user, 2026-12-30, [SP-314] live pass: *"Mac Arcade menu is missing "Add a Folder...".  Mac Trunk menu is missing the following, "Build a Mosaic", "Search Everything..." World Criteria...", "Organization", […] "Recompose", "Fit All", Focus Selection", "Actual Size",  and "Zoom In", "Zoom Out".  Linux Trunk menu is missing "Clear Search"."*).
**Fix, first round:** the Mac, iPad and iPhone: *Add a Folder…* (the picker offers folders only) and `TrunkDestinationCommands`; with a Mosaic open, *Build a Mosaic*, *Rename…*, *Delete…* and the camera's commands. Linux: *Clear Search* is always there, grey with nothing to clear.
**Found again:** 2026-12-30, at step R1 (user, 2026-12-30: *"The goal is to have all options available on all platforms!"*): the first fix added only the commands named, and left others different. Missing on Linux: *Open Group*, *Rename Group…*, *Ungroup*, *Move Earlier*, *Move Later* (there only when a Group's own cell was the current one), *New Collection…* (grey with nothing chosen), *Select Works*. Missing on the Mac, and in part on iPad and iPhone: *Remove Duplicate Editions…* (shown only with duplicates), *Select Works*, Undo/Redo, *Cancel the Search*, *Show All*, and most of an open Mosaic's.
**Fix:** one list of the commands of all four places and an open Mosaic, `ScriviCore/tests/fixtures/destination_menus.txt`: the same names in the same order everywhere. ⛔ A command that does not apply is grey, never absent. Linux: `FixedMenu.hpp`; the Mac, iPad and iPhone: `DestinationMenuItems`, `HallChosenCommands`, `ArcadeChosenCommands`, `TrunkDestinationCommands`, with nothing for one platform alone. Also the same now: a Mosaic tile's menu (*Edit Connection ▸*; its commands act on all the chosen), a connection's menu, and the order of a Folio's last two commands.
**Test:** the real menus against the list: `inscription_smoke` §1a (Linux), `KeepShellTests.destinationMenus` (the Mac; iPad and iPhone run the same view); a chosen Group's in `hall_smoke` §11; *Select Works* and an empty *New Collection…* in `arcade_smoke` §13; `trunkZoomSteps` (the zoom's steps).
**Severity:** Low.
**Sprint:** [SP-314] → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md).
**Status:** ✅ **Verified** 2026-12-30, with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). Resolved 2026-12-30.

---

## I-0455: `[Linux]` File dialogs open at the home folder each time

**Found:** 2026-12-30, by the user at step L2 (user, 2026-12-30, [SP-314] live pass: *"On Linux, the file dialog does not remember the last folder it showed the first time it is displayed.  It always reverts to the ~ folder."*).
**Fix:** `LastFolder.hpp`: each dialog opens in the folder where something was last chosen in it, also after Inkwyn was quit; one not used yet opens where any dialog was last used. The dialogs that start beside the open work (*Export Manuscript…*, *Export Timeline…*, *Export Archive…*, *Import Timeline…*) or beside the file just chosen are unchanged. ⚠️ A folder looked at and then cancelled is not remembered.
**Test:** `hall_smoke` (the rule; the dialogs themselves by the live pass).
**Severity:** Low.
**Sprint:** [SP-314] → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md).
**Status:** ✅ **Verified** 2026-12-30, with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). Resolved 2026-12-30.

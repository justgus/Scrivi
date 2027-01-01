# Verified Issues — I-0441 – I-0450

*Last Updated: 2027-01-01 — I-0446, I-0447 archived with [SP-315]'s close (user, 2027-01-01: *"Close on green"*).*
*Last Updated: 2026-12-30 — I-0445 archived with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*).*
*Last Updated: 2026-12-30 — I-0443, I-0449 archived with [SP-313]'s close (user, 2026-12-30: *"Close SP-313"*).*
*Last Updated: 2026-12-28 — I-0450 archived with [SP-312]'s close (user, 2026-12-28: *"Close SP-312"*).*
*Last Updated: 2026-12-27 — I-0448 archived with [SP-311]'s close (user, 2026-12-27: *"Try again.  Close without it if necessary."*).*
*Last Updated: 2026-12-24 — I-0442 archived (user, 2026-12-24: *"I-0442 passes, verify and close"*).*
*Last Updated: 2026-12-24 — batch opened: I-0441 archived with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).*

---

## I-0441: `[iOS]` The Keep, Hall and Trunk lie on black or white, not on the forest green or parchment

**Found:** 2026-12-24, the user, on the iPhone and iPad: *"the background in Dark mode appears black instead of dark green. Also, the empty Keep should have a ground and a weave (any will do)."* And: *"I had thought Light
Mode on the iPad and iPhone would show the background more "parchment like" like it does on Linux. But instead all I'm seeing is an off white."*
**Cause:** VIS-01 asks for parchment and forest green, and the inks were chosen for them, but no background was ever set: the places lay on the system's white and black.
**Fix:** one named colour, `DestinationGround` (`Inkwyn/Assets.xcassets/Launch/`), behind all four places through `Destination.surface` (`Inkwyn/Views/KeepGround.swift`): light is the top colour of the Linux Keep's backdrop
(`#ece7e0`), dark the green of the render studies (0.12, 0.23, 0.17). The lettering's halo, the Trunk's cards and the Mosaic's tiles take it too. The Scriptorium sets it inside its `.inspector`, which iOS gives an opaque background.
The launch screen uses the same colour and now draws the empty Keep's own Ground and Weave (`LaunchGroundSmall`, `LaunchGroundLarge`), with its lettering and Shelf redone for the new colours.
**Checked** in the simulators, light and dark: launches on the iPhone, iPad and folded Duo; the Hall on the iPhone, the Trunk on the iPad. The Arcade keeps its sky.
⚠️ **Limits:** in the simulator iOS shows the launch screen's colours slightly stronger than the app's (green `143c2a` for `1f3b2b`). After an update without a restart, iOS can draw the launch screen without its new pictures until
the device is restarted (seen in the simulator). The launch screen's Ground and Weave are the empty Keep's: with works, the Keep's own differ, and they still vanish and draw themselves in as the Keep appears. iOS only: the Mac keeps its
window's background, and Linux's dark backdrop is a warm grey-brown, not green.
**Ruled:** the manuscript views keep the system's plain background; parchment and forest green are for the Keep, Hall and Trunk only (user, 2026-12-24: *"Leave it plain"*).
**Severity:** Medium.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).

---

## I-0442: `[Apple]` A passage retained in the Trunk shows no text

**Found:** 2026-12-24, by reading the Mac's code to plan [SP-307]. Reproduced 2026-12-24 by a test: the card's text was empty just after Retain and in a later launch.
**What:** *Retain in the Trunk* stores where the passage is, not its words (`TrunkModel.retain`, `Inkwyn/App/TrunkModel.swift:446`), as [SP-294] Q4 ruled: they are to be
read from the work's history *"when shown"*. Nothing in the Trunk reads them, and the card is made with empty text (`:280`). So it has the work's title and
the date only, and two passages retained from one work look alike. The Mac, iPad and iPhone share this code.
**Nothing is lost:** the words are still in the work's history.
**Fix 2026-12-24** ([SP-307] Q7's rule, as Linux does): `TrunkModel.readWords` reads each retained passage with `historyTextAt` off the main thread, when the Trunk is shown and after Retain;
`around` adds up to 80 characters each side, on its own line. A passage whose work cannot be read says *"Its words could not be read from the work."* (VoiceOver too), and is tried again when
the Trunk is next shown. Nothing new is stored. `Inkwyn/App/TrunkModel.swift`, `Inkwyn/Views/TrunkView.swift`.
**Tests:** two new (`retainedWords`, `wordsAround`); macOS 513/513, iOS 47/47. In a first macOS run beside the iOS build, T-0740's timing-sensitive Awakening test failed; it passed in the run alone.
**Live pass — Mac, iPad and iPhone** (✅ passed 2026-12-24):
1. **In the Keep,** make a new work. In its manuscript write two paragraphs: `The lantern stood in the garden all night.` and `Nobody came for it.` Then delete both, write `The end.`, and close the project.
   (The Trunk's search shows a work in the Keep only for words it no longer holds.)
2. **In the Trunk,** type `lantern` in the Search field and press Return. Choose the work found, and in its list of passages Control-click (iPad and iPhone: touch and hold) the passage ▸ **Retain in the Trunk**.
3. **In the Trunk,** clear the search. The passage's card reads *Retained*, with the date and *The lantern stood in the garden all night.* Zoom in if the card shows only its title.
4. **In the Trunk,** search for `nobody` and retain that passage the same way. The two cards can be told apart by their words.
5. Quit Inkwyn, open it again and go to **the Trunk**. Both cards still show their words.
**Severity:** Medium.
**Sprint:** None; fixed after [SP-307] (its Q7) → [`../../Sprints/Closed/Sprint-SP-307.md`](../../Sprints/Closed/Sprint-SP-307.md) (user, 2026-12-24: *"Fix I-0442"*).
**Status:** ✅ **Verified** 2026-12-24 (user, 2026-12-24: *"I-0442 passes, verify and close"*).

---

## I-0448: `[Linux]` `[Apple]` A work begun from a Mosaic does not show the characters it brought

**Found:** 2026-12-27, [SP-311]'s live pass, step 8 (user, 2026-12-27: *"Abelard was not imported into the work.  I checked that he was attached to Night Fell Early and Rain came down the lane but was not added to thos scenes."*).
**What:** the new work's scenes are linked to *Abelard* and its World is there, as read from the user's own `lamplight-and-quill.inkwyn`. The Inspector's Worldbuilding tab said *No cards yet*, so nothing showed him.
**Cause:** an object is seen only on its kind's card, and a new work starts with no Worldbuilding cards. *Lamplight* has a Characters card because one was added there by hand.
**Fix:** `scrivi_mosaic_begin` also returns `linkedKinds` (additive); `BeginStoryDialog` starts the new work with a card for each (`InspectorLayoutStore::startWith`). Every scene of it has those cards. A work that brought no object starts as before.
The Mac, iPad and iPhone the same, in `MosaicModel.begin` (user, 2026-12-27: *"Fix it there too."*).
**Checked:** `trunk_begin_smoke` §5 reads the name on the card with nothing added by hand; `MosaicBeginTests` reads `linkedKinds`; `beginAStory` reads the Mac's cards. 513 macOS and 47 iOS tests pass.
⚠️ **Limits:** works begun before this keep their empty tab: **+**, then **Characters**, shows him.
**Severity:** Medium.
**Sprint:** [SP-311] → [`../../Sprints/Closed/Sprint-SP-311.md`](../../Sprints/Closed/Sprint-SP-311.md)
**Status:** ✅ **Verified** 2026-12-27, with [SP-311]'s close (user, 2026-12-27: *"Try again.  Close without it if necessary."*): step 8 passes on Linux and R2 on the Mac, iPad and iPhone.

---

## I-0450: `[Cross]` Begin a Story holds its dialog open, and says nothing of how far it has come

**Reported:** (user, 2026-12-27: *"Steps 1-9 pass on all platforms.  My only complaint is that responsiveness fails for the large work when you click "Begin a Story".  The dialog does not go away and nothing is done to acknowledge that work is underway.  I would prefer the operation to go into the background and maybe even a progress bar appear."*)
**Cause:** the dialog waited for the whole begin, and the core could not say how far it had come.
**Fix:** the dialog checks the place and closes; the story is made in the background and followed by a notice on the Landing Page (`LandingWindow.cpp` `storyPanel`; `BeginCeremony.swift` `StoryNotice`, `AppEnvironment.swift` `beginStory`). `scrivi_mosaic_begin_progress` reports it. Quitting waits. Behaviour, timings and limits: [`Sprint-SP-312.md`](../../Sprints/Closed/Sprint-SP-312.md).
**Tests:** `MosaicBeginTests.cpp`, `trunk_begin_smoke` §8, `KeepShellTests.storyInTheBackground`.
**Severity:** Medium.
**Sprint:** [SP-312] → [`../../Sprints/Closed/Sprint-SP-312.md`](../../Sprints/Closed/Sprint-SP-312.md)
**Status:** ✅ **Verified** 2026-12-28, with [SP-312]'s close (user, 2026-12-28: *"Close SP-312"*): B1–B6 pass on every platform they name.

---

## I-0443: `[Core]` The Trunk's search and work profile make a folder where a missing work was

**Found:** 2026-12-24, building [SP-307]: `trunk_smoke` moved a work away and could not move it back. Reproduced alone on `scrivi-vm`.
**What:** for a path that does not exist, `scrivi_trunk_work_profile` and `scrivi_trunk_search_work` answer `ok` with nothing found, and `saveIndex`
(`ScriviCore/src/public_api/scrivi_c_api.cpp:8004`) creates `<path>/.scrivi-cache/trunk-index.bin`. The folder left there is in the way when the work returns.
**Not reached from the apps:** the Mac's `KeepModel.withProjectPath` checks the path first, and so does Linux since [SP-307] (`missing`, `TrunkSearch.cpp`). A drive that goes
away between the check and the call could still meet it.
**Fix direction:** both endpoints answer with an error when the package is not there; `saveIndex` never creates the package's own folder.
**Severity:** Low.
**Sprint:** [SP-313] → [`../../Sprints/Closed/Sprint-SP-313.md`](../../Sprints/Closed/Sprint-SP-313.md)
**Fix:** both endpoints answer an error (`ioError`) when the package's folder is not there (`packageGone`), and `saveIndex` makes nothing where it was. Test: `[I-0443]` in `TrunkSearchTests.cpp`.
**Status:** ✅ **Verified** 2026-12-30, with [SP-313]'s close (user, 2026-12-30: *"Close SP-313"*): its test, and every platform's own tests.

---

## I-0449: `[Linux]` The accessibility smoke's timing check fails now and then

**Found:** 2026-12-27, running every smoke for [SP-312].
**What:** *a split costs under a quarter of a full build* (`platforms/linux/tests/accessibility_smoke.cpp:277`) compares two short timings from one run. On `scrivi-vm`, run alone, it failed 3 of 12 on the last commit's build (`3fef83bd`) and 2 of 12 on [SP-312]'s, at 329–476 µs against 1,180–1,302 µs.
**Fix direction:** time each several times and compare the fastest, as one slow moment then fails nothing.
**Severity:** Low: only the test. It can turn CI red for no fault.
**Sprint:** [SP-313] → [`../../Sprints/Closed/Sprint-SP-313.md`](../../Sprints/Closed/Sprint-SP-313.md)
**Fix:** the check counts instead of timing: `PresentedText::refresh` says how many scenes it rebuilt, and a split may rebuild 2. (The fix first planned, the fastest of several timings, did not catch the [I-0346] fault: with it put back a split still cost 12 % of a build.) On `scrivi-vm`: 40 runs, no failure; with the fault put back, 587 of 1,187 scenes rebuilt and it fails every time.
**Status:** ✅ **Verified** 2026-12-30, with [SP-313]'s close (user, 2026-12-30: *"Close SP-313"*): 40 runs without a failure, and CI green.

---

## I-0445: `[Linux]` The Arcade Reader's Find misses words across a hidden mark

**Found:** 2026-12-24, by reading while planning [SP-308] (its finding 6); ✅ reproduced on `scrivi-vm` in `golden.md`: *in the* is found, but *very still* (`**very** still`), *stood
very still* and *The Marsh Book* (`*Marsh*`) are not.
**What:** `TextHost::find` (`platforms/linux/src/ArcadeReader.cpp`) searches the stored text, its marks included. The Mac searches what is drawn.
**Fix direction:** as the Spyglass (`SpyglassPage::find`): search the drawn text, then map to the source with `ReaderText::sourceAt`.
**Severity:** Medium.
**Sprint:** [SP-314] → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md). Was not assigned ([SP-308] Q4: filed, not fixed there).
**Status:** ✅ **Verified** 2026-12-30, with [SP-314]'s close (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*). Resolved 2026-12-30 — Find searches the drawn text and maps back (`ReaderText::find`, shared with the Spyglass).

---

## I-0446: `[Apple]` In the Spyglass, Later can leave the branch being read

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Resolved 2026-12-30, [SP-315]; cause and fix: the Sprint record, "What was built").

**Found:** 2026-12-24, building [SP-308]. ⚠️ By reading; not reproduced in the app.
**What:** `PalimpsestView.swift`'s `load` asks for the revisions `through` the revision shown. After choosing another branch and pressing **Earlier** back to a revision both branches
share, the core answers for the work's own branch (✅ shown by `trunk_spyglass_smoke`), so **Later** goes on along that one. Linux keeps the branch chosen.
**Fix direction:** keep the chosen branch's tip and pass it as `through`, as `SpyglassPage::tip` does.
**Severity:** Low.
**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md). Was: Not assigned.
**Status:** ✅ Verified 2027-01-01.

---

## I-0447: `[Apple]` On a Mosaic, a tile's own menu does it to that tile alone when several are chosen

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Resolved 2026-12-30, [SP-315]; cause and fix: the Sprint record, "What was built").

**Found:** 2026-12-25, in [SP-309]'s live pass, on Linux (step 8). ⚠️ On the Mac, iPad and iPhone by reading; not reproduced in the app.
**What:** with several tiles chosen, the menu on one of them ▸ **Add to the Order**, **Remove from the Order** or **Remove from the Mosaic** acts on that tile only (`menu(_:)`,
`MosaicView.swift`), while **Move** there, and the buttons in the selection's bar, act on them all. Linux had the same fault, fixed in [SP-309].
**Follow Its Work** and **Stop Following** there do the same (`followCommands`), and the selection's bar offers them for one passage only; Linux will act on every chosen passage ([SP-310] Q4).
**Fix direction:** `menu(_:)` already works out the tiles for **Move**; use them for the others, as `MosaicSurface::addCommands` does.
**Severity:** Low: the selection's bar does it.
**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md). Was: Not assigned.
**Status:** ✅ Verified 2027-01-01.

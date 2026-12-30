---
sprint: SP-313
epic: EP-070
status: Closed
platform: Linux
created: 2026-12-28
---

# SP-313 — `[Linux]` [EP-070] S8: the inscriptions in all four places, smoother Grounds, and the last sweep of the Trunk

**Status:** ✅ **CLOSED** 2026-12-30 (user, 2026-12-30: *"Close SP-313"*); T-0974–T-0976, [I-0380], [I-0433], [I-0443] and [I-0449] ✅ Verified. Live pass 1–14 ✅ on Linux; CI ✅ on `32acf186`, all six jobs. Active 2026-12-28 (user, 2026-12-28: *"Activate and build"*). Was 🔵 Planning 2026-12-28 (user, 2026-12-28: *"Plan S8.  Add I-0449 to the Sprint."*). Q1–Q10 ✅ ruled as recommended (user, 2026-12-28: *"As recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — S8, the last. Finishes **LT10** and **LT11**.
**Carries:** [T-0974] the inscription, in the Keep, Hall and Arcade · [T-0975] the Trunk and its Mosaics: their inscriptions, what shares the foot, the fade between tabs · [T-0976] the LT10 sweep · [I-0449] the timing check.
**With it (Q1):** [I-0433] slow frames · [I-0443] a folder made where a missing work was · [I-0380] to verify only.
**Reference:** the finished Mac ([SP-303]; `Inkwyn/Views/Inscription.swift`), with its rulings Q1–Q7 and finding 1.
**Size:** M–L, with Q1's Issues.

## Goal

Each place on Linux invites the writer in words cut into its Ground, as on the Mac, in place of an ordinary button, and its Ground moves smoothly behind them. After this the Linux Trunk is finished.

## What reading and measuring found (2026-12-28, `main` at `79807b0f`)

1. **Much of LT11 is already there.** Tabs, a Ground for the Trunk and for each Mosaic, and the glide when something is added came with [SP-304] and [SP-309] (`TrunkGroundLayer`). Left: the inscriptions, and the fade
   from one tab's Ground to another's (`TrunkGroundLayer::show` changes at once).
2. **Five ordinary buttons to replace:** `LandingWindow.cpp:241`, `:248`, `:251` (Keep, Hall, Arcade), `TrunkPage.cpp:72` (Build a Mosaic), `MosaicSurface.cpp:318` (Begin a Story…).
3. **The empty Hall still says *Tell this story*** (`LandingWindow.cpp:68`). [SP-303] Q6 made it *Tell a Story* on the Mac.
4. **Figtree is already in the Linux app.** The Epic says it is not; the Arcade's fonts list brought it since (`Resources/Fonts/fonts.json:86`).
5. ⚠️ **The lettering's weight.** The Mac sets Figtree's variable weight to 550. Qt can set a variable axis directly only from 6.7, and CI builds on 6.4. Whether `QFont::setWeight` reaches 550 there is not known; the study (Q9) settles it.
6. **The foot is shared.** The notice of a story being made stands at the bottom left, 290 px wide ([I-0450]); a Mosaic's bar for what is chosen, *Added to…* and *Deleted…* stand at the bottom centre. The larger words need all of them moved up at small windows.
7. ✅ **The Ground is not what makes a frame slow.** Timed on `scrivi-vm` (Debug, drawn into a picture, median of 15, ms):

   | Window | Keep's Ground, Balanced / Rich | Keep's Weave, Normal / Dense | Trunk's Ground, Balanced / Rich |
   |---|---|---|---|
   | 1100 × 720 | 5.7 / 8.3 | 2.5 / 3.1 | 2.4 / 3.4 |
   | 1600 × 1000 | 12.3 / 20.3 | 4.1 / 5.1 | 5.3 / 8.0 |
   | 2560 × 1400 | 21.6 / 36.7 | 8.1 / 8.7 | 9.4 / 13.2 |

   A whole frame of the Trunk was 67 ms at 1600 × 1000, and the log showed about 400 ms for the Landing window. So most of it is elsewhere. ⚠️ By reading, not yet measured: every frame draws every Folio again, its
   outlines, its shadow and its artwork scaled afresh (`KeepSurface::paintFolio`), and the Trunk's cards lay out their text again, though none of them has changed.
8. **LT10, what is not covered:** no test calls `trunkCuts`, `trunkNoteCut` or `mosaicBeginProgress` directly (they are reached only through the app's own code). The Keep is read over a real AT-SPI bus (`keep_atspi`); the Trunk and
   Mosaics are checked only inside the process. The optional Orca steps of S1–S7 were never reported on.
9. ✅ **[I-0380] is already fixed:** [SP-288] corrected the test's expected page (`ce2d2532`). Run again today on `scrivi-vm`: `atspi-ok`.
10. **[I-0360] did not come back:** 8 of 8 clean today on `scrivi-vm`. It was seen once in four in a container. Left in the backlog.

## Questions — ✅ ruled as recommended (user, 2026-12-28: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Which backlog Issues join, besides [I-0449].** | **[I-0433]**: the words will lie on these moving Grounds, and finding 7 shows where to look. **[I-0443]**: the Trunk's own fault, small; ⚠️ it is in the core, so the Mac and iOS tests run too. **[I-0380]**: verify and archive with this Sprint, nothing to build. **Not** [I-0445] (the Arcade Reader's Find), [I-0368] (tag chips) or [I-0361] (the timeline's buttons): real, small and Linux, but in windows this Sprint does not touch. They would make a good Linux tidying Sprint of their own. **No backlog Task fits.** |
| **Q2** | **The look.** | **The Mac's, unchanged** ([SP-303] Q1, Q2, Q7 and its finding 1): the same cut letters, line-work and colours; the Arcade's words pale, on its earth. |
| **Q3** | **Size.** | **As the Mac:** about 50 px, following the desktop's text size, smaller and then on two lines only where the window needs it. The Hall and the Arcade leave more room below, so their last row scrolls clear. |
| **Q4** | **Still a button.** | It brightens under the pointer, sinks when pressed, shows a ring for the keyboard; Tab, Space and Return work it; AT-SPI reads the plain words. High contrast strengthens it. Drawn once and kept as a picture, so it adds almost nothing to a frame. |
| **Q5** | **Disabled, in a Mosaic.** | **As the Mac:** the letters only outlined, with the reason in one line below, and read out. |
| **Q6** | **The words.** | *Begin a Story*, *Tell a Story*, *Add a Story*, *Build a Mosaic*, and *Begin a Story* in a Mosaic, without *…*; the menus keep theirs. The empty Hall's *Tell this story* becomes *Tell a Story*. |
| **Q7** | **What shares the foot** (finding 6). | The bars and notices stand just above the words, centred; the story notice stays bottom left and rises above the words only where the two would touch. |
| **Q8** | **From one tab to another.** | The Grounds **cross-fade over 0.3 s**; at once under Reduce Motion. |
| **Q9** | **A render study first** (Epic Q6). | **Yes:** the five inscriptions beside the Mac's, light and dark, two window sizes, in Latin, Cyrillic, Japanese and Arabic, on Qt 6.4 and on `scrivi-vm`. **You judge it before the buttons are replaced.** If 550 cannot be had on 6.4, it shows the nearest weight. |
| **Q10** | **Smoothness, tests and the live pass.** | **The limit: 50 ms for a whole frame** of the Keep and of the Trunk, ten Folios with artwork, 1600 × 1000, on `scrivi-vm` (the timer asks for one every 50 ms). First measure each part; then keep what does not change as pictures. If it is still over, I bring you the figures and a choice. A new `inscription_smoke` in CI, tests for finding 8's three calls, and a `trunk_atspi` run on `scrivi-vm`. The live pass on Linux, with one round on a **copy** of Dumas (I-0150) for LT10, and Orca's steps if you can run them. |

## Acceptance criteria

- [x] **AC1** — [T-0974] the Keep, Hall and Arcade show their inscription, light and dark, at the smallest window, nothing cut off or trapped behind it; each does what its button did.
- [x] **AC2** — [T-0975] the same in the Trunk and in each Mosaic; disabled as Q5; the bars and notices as Q7.
- [x] **AC3** — by mouse, keyboard and AT-SPI as Q4; the lettering drawn in four scripts.
- [x] **AC4** — [T-0975] tabs' Grounds fade as Q8.
- [x] **AC5** — [T-0976] LT10: every gesture has a command by name and by keyboard; objects and tiles read over a real AT-SPI bus; Reduce Motion stills everything; nothing drawn while hidden; every Trunk and Mosaic endpoint tested.
- [x] **AC6** — [I-0449] the timing check does not fail in 40 runs on `scrivi-vm`, and still catches the [I-0346] fault.
- [x] **AC7** — Q1's Issues as ruled; [I-0433]'s figures recorded, and Q10's limit kept or your choice built.
- [x] **AC8** — every Linux smoke and ctest green on `scrivi-vm`; it compiles on Qt 6.4 before the first push; the live pass; CI green.

## Build order

1. Q9's study: the lettering, then **your judgement**. 2. [I-0433]: measure, then the pictures. 3. T-0974. 4. T-0975. 5. [I-0449] and [I-0443]. 6. T-0976, last, over the finished places. 7. The live pass.

## Live pass — Linux, on `scrivi-vm` — ✅ passed 2026-12-30

Built from your own commit in `~/Dev/Scrivi`. The Mac, iPad and iPhone look as they did, so there is nothing to walk through there. *The words* below are the ones cut into the Ground at the foot of each place.

1. **The Keep.** Start Inkwyn. At the foot: *Begin a Story*, cut into the Ground, with line-work at both sides. It brightens under the pointer and sinks when pressed. Click it: the *Begin a Story* dialog opens. Cancel.
2. **The Hall.** Go to the Hall. *Tell a Story* stands at its foot, with the Ground behind it. Click it: it asks for a work, as the button did. Cancel. With more covers than fit, scroll to the end: the last row stands clear above the words.
3. **The Arcade.** Go to the Arcade. *Add a Story* is pale, on the brown earth. Click it: the file dialog opens. Cancel. With more arches than fit, scroll to the end: the last arch stands clear above the words.
4. **The Trunk.** Go to the Trunk. Click *Build a Mosaic*: an empty Mosaic opens in a new tab.
5. **An empty Mosaic.** In it, *Begin a Story* is only outlined, and a line below says to put something in the order first. Clicking it does nothing. Choose **Add Note**, write `She waits.`, and add the note to the order from its menu: the words fill in. Click them: the dialog opens. Cancel.
6. **What shares the foot, in that Mosaic.** Click the note: its bar stands just above the words and covers nothing. Remove the note: *Deleted…* stands there too. Undo.
7. **From tab to tab, in the Trunk.** Click *The Trunk*'s tab, then a Mosaic's, then another Mosaic's: each Ground fades into the next in about a third of a second, with no flash.
8. **A story being made.** Make the Landing Page narrow. From a Mosaic with something in the order, begin a small story. The notice at the bottom left never covers the words; in the narrow window it stands above them.
9. **By keyboard only.** In each of the four places, press **Tab** until the words have a ring, then **Space**: it does what the click did. **Escape** closes the dialog.
10. **Smoothness.** With several Folios in the Keep, watch its Ground move, then the Trunk's: it is smooth, and typing or dragging does not stutter.
11. **Light, Dark and narrow.** In all four places and in a Mosaic, in Light and in Dark, wide and as narrow as the window goes: the words are whole and easy to read, and in the Keep they stand beside the Shelf, not under it.
12. **Reduce Motion.** Turn it on in the Keep's settings: the Grounds stand still, and one tab's gives way to another's at once. Turn it off.
13. **With the Dumas copy.** Open `/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name) from the Keep and close it. In the Trunk, search everything for `Athos`, add a passage
    to a Mosaic, and go between the tabs: the Ground, the words and the fade stay smooth.
14. **By ear, if Orca is on.** The words are read as plain buttons; the outlined one says why. A Mosaic is announced by its own name, also after **Rename…**. On a tab, Orca's own *press* goes to it.

## Not in this Sprint

Any change to the Mac's look; a new kind of Ground; [EP-056]'s packaging. The Epic's close is a step of its own after this Sprint, with its Audit Check.

## Progress log

- 2026-12-28 — 🔵 Created (user, 2026-12-28: *"Plan S8.  Add I-0449 to the Sprint."*); T-0974–T-0976 filed; [I-0449] assigned. Q1–Q10 to rule.
- 2026-12-28 — ✅ Q1–Q10 ruled as recommended (user, 2026-12-28: *"As recommended"*). [I-0433], [I-0443] and [I-0380] join. Still 🔵 Planning.
- 2026-12-28 — 🟡 Activated (user, 2026-12-28: *"Activate and build"*).
- 2026-12-28 — ⏳ **Q9's study drawn, for the user to judge** → [`SP-313-render-study/`](../SP-313-render-study/README.md). On Qt 6.10 the letters are the Mac's; Qt 6.4 draws them at the font's lightest weight (finding 5 settled). `Inscription.hpp/.cpp` is written; no button is replaced yet.
- 2026-12-28 — [I-0433] 🟠: a whole frame of the Keep 191 → 10 ms, of the Trunk 114 → 5 ms, against Q10's 50. [I-0443] 🟠, [I-0449] 🟠. Tests: 65 of 65 Linux smokes and 1,100 of 1,100 core tests on `scrivi-vm`; the Mac's core 1,094 of 1,094, macOS 514 of 514; it compiles on Qt 6.4. ⏳ iOS: it builds, but the simulator would not start, twice (the audio-service error of 2026-12-27); [I-0443] changed the core it uses, so the 47 tests are still to run.
- 2026-12-30 — ✅ The study judged (user, 2026-12-28: *"Yes, put them in"*). **T-0974, T-0975, T-0976 → 🟠 Implemented - Not Verified.** The five buttons are inscriptions; the bars and notices stand above them; tabs' Grounds fade in 0.3 s; the empty Hall says *Tell a Story*.
  **Found and fixed on the way:** in a very narrow window the Keep's words ran under the Shelf; ⚠️ over AT-SPI, *toggle* on a Trunk tab, on *Free*/*In Order* and on *Earlier States…* ticked it and did nothing (they listened for a click only); ⚠️ every Mosaic was announced as *The Mosaic*, never by its name.
  **LT10:** every mouse gesture of the Trunk and of a Mosaic has a menu command, reachable by key (by reading the code); `trunk_atspi` (new, `scrivi-vm` only) reads the Trunk, its tabs, a Mosaic and its tiles over a real bus; Reduce Motion, hidden windows and finding 8's three calls are in the new `inscription_smoke` (in CI).
  **Tests:** on `scrivi-vm`, 65 of 66 smokes in the last full run, and the 66th (the Arcade Reader, below) 5 of 5 alone; 1,100 of 1,100 core tests; `trunk_atspi`, `keep_atspi` and `accessibility_atspi`; a whole frame of the Keep 11 ms, of the Trunk 5 ms, the words included. iOS 47 of 47, so [I-0443] is covered on every platform; no Swift or core code changed since the 514 macOS tests. Qt 6.4 in a container: all of it compiles, and the six smokes of these places pass.
  **Not this Sprint's:** the Arcade Reader's smoke fails under load, 3 of 9 runs on `253a3275` and 3 of 9 here → [I-0451], filed.
- 2026-12-30 — ✅ **Live pass 1–14** on `scrivi-vm` (user, 2026-12-30: *"I've pushed it.  And I ran the Live Pass.  Steps 1-14 pass."*). Pushed as `32acf186`; ⏳ CI, then the user's approval to close.
- 2026-12-30 — ✅ CI green on `32acf186`: all six jobs of ScriviCore CI and Linux App CI. AC8 ticked; the Arcade Reader's smoke passed there and alone on `scrivi-vm`, its failures under load are [I-0451]. ⏳ The user's approval to close.
- 2026-12-30 — ✅ **Closed** (user, 2026-12-30: *"Close SP-313"*). T-0974–T-0976, [I-0380], [I-0433], [I-0443] and [I-0449] ✅ Verified. Live pass 1–14 ✅ on Linux; CI ✅ on `32acf186`, all six jobs.

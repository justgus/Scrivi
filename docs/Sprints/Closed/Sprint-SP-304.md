---
sprint: SP-304
epic: EP-070
status: Closed
platform: Linux
created: 2026-12-22
---

# SP-304 — `[Linux]` [EP-070] S1: the Trunk on Linux — the bindings, whole works set aside and resumed, the surface and its Ground

**Status:** ✅ **CLOSED** 2026-12-23 (user, 2026-12-23: *"Verify and close"*); live pass 13 of 13 ✅ on Linux (user, 2026-12-23: *"Step 1-12 passed"*, *"Step 13 passes"*). CI green at `f8f94b7a`: Scrivi Linux App CI (run 51375586186); Scrivi Apple CI green at `21251be1` (run 51365236116), nothing under `Inkwyn/` having changed since. The core is unchanged, so ScriviCore CI did not run; ctest passed 1085/1085 on `scrivi-vm`. T-0939–T-0942 ✅ Verified. Was 🟡 Active 2026-12-22 (user, 2026-12-22: *"Planning for SP-304 is complete.  You may activate and implement it now."*). Was 🔵 Planning 2026-12-22 (user, 2026-12-22: *"As recommended, plan S1"*). ✅ **Q1–Q9 ruled as recommended** (user, 2026-12-22: *"As recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — S1 of eight. Closes **LT1** and **LT5**; feeds LT10 and LT11.
**Carries:** [T-0939] the binding · [T-0940] Set Aside… and Resume Production · [T-0941] the polygon Ground · [T-0942] the surface and its camera.
**Reference:** the finished Mac Trunk (`Inkwyn/App/TrunkModel.swift`, `Inkwyn/Views/TrunkView.swift`), with [SP-296]'s and [SP-303]'s rulings.
**Precedent:** [SP-284], the Linux Arcade's S1: bind everything first, one painted surface, a headless smoke.
**Size:** L — no core or Mac change; one new painted widget, one Ground renderer.
⚠️ **Before building:** `scrivi-vm` must be running (it did not answer 2026-12-22).

## Goal

The Trunk is a place on Linux. The writer sets a whole work aside from the Keep or the Shelf, sees it resting in the Trunk as its own
Folio over the polygon Ground, moves about and zooms, and resumes it. Nothing in the work changes.

**Not yet:** passages from the manuscript (S2), search and discovery (S3), the Spyglass (S4), Mosaics and tabs (S5), the carved words (S8).

## What reading the code found (2026-12-22, `main` at `99ad079c`)

1. **27 endpoints, none bound** (`scrivi.h:1049–1219`): 16 `trunk_*`, 11 `mosaic_*`. `setAside` / `resume` are operations of the Keep endpoint
   that `KeepModel` already calls, and `withdraw` / `unwithdraw` of the Hall one `HallSurface` already calls.
2. **⚠️ Four places in the Linux Keep must learn that a work can be set aside.** `KeepModel::Work` has no `setAsideAt`; the surface
   (`KeepModel.cpp:251`), rummaging (`:585`) and the Ground's membership (`:1287`) each ask only *"is it on the Shelf?"*. A set-aside work
   would be drawn, pushed about and counted. One shared test replaces the three.
3. **The Hall needs no drawing change:** its grid is built from the core's tabs (`HallArrange.cpp:147`), which leave a withdrawn
   edition out. Only the question and the write are missing.
4. **The Keep's undo is the core's inverse** (`KeepCommand`, `KeepModel.cpp:462`), so Set Aside and Resume undo like any Keep change. The Hall's
   withdrawal has to follow that undo and redo, as the Mac's `followSetAside` does.
5. **The Trunk shows the placeholder page** (`LandingWindow.cpp:325`); the Hall and Arcade replaced theirs with stack pages 2 and 3.
6. **`KeepGround` draws circles, rings and arcs, not polygons.** Its ink, prominence, activity, clock and rest carry over; the shapes' outlines,
   open sides, insets and links are new (the Mac's `TrunkGroundLayer.draw`, ~75 lines).
7. **The Folio is drawn by `KeepSurface::paintWork`**, a private method that places the work on the Keep. The Trunk needs the same Folio
   at a place of its own, so the drawing is shared out of it, not copied.
8. **The Mac's Trunk holds passages too.** On Linux none can be made until S2, but the surface draws them now: the smoke admits some
   through the binding.

## Questions — ✅ ruled as recommended (user, 2026-12-22: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **How much to bind.** | **All 27 now**, with `trunk_bridge_smoke` ([SP-276] Q1, [SP-284] Q1): each one called, each refusal checked. S2–S7 then only use them. |
| **Q2** | **Set Aside… : where, and what it asks.** | **As the Mac:** on a Keep work's menu, a Shelf spine's, and a Hall cover's (that edition only). It asks first. A told work offers *Set Aside, Keep in the Hall* or *Set Aside and Withdraw from the Hall*. The Keep's Undo reverses it, and the Hall's edition follows. |
| **Q3** | **Resume Production.** | On the resting Folio's menu; the work returns to the Keep where it was. It is **the Keep's** undo that reverses it, as on the Mac: in S1 the Trunk itself has nothing to undo, so its menu shows no Undo. |
| **Q4** | **The surface.** | **One painted `TrunkSurface`**: Folios with their artwork and growth, passages and gatherings as cards, in rows, **newest first** until S3 brings Discovery. Three levels of detail by size on screen. An empty Trunk says *"Nothing rests in the Trunk yet."* |
| **Q5** | **Moving about with a mouse, touchpad or keys.** | Drag empty Ground, or two fingers or the wheel (Shift for sideways), to move; **Ctrl+wheel or a pinch** to zoom, 10–400 %, about the pointer. **Ctrl +** and **Ctrl −** zoom, **Ctrl 0** is Actual Size. Arrows move between objects and bring the chosen one into view; the menu key opens its menu. **Fit All, Focus Selection** and **Actual Size** are in the Trunk's menu. The place is remembered on this device. |
| **Q6** | **The Ground: when it changes.** | **Now, for the Trunk:** it is seeded by what rests there, exactly as the Mac's, and glides over about a second when that changes ([SP-303] Q13), rather than being built one way here and rebuilt in S8. Mosaics' Grounds stay S5's. No Weave. |
| **Q7** | **Settings ▸ Trunk.** | **The Ground's half now** (Activity, Prominence, Complexity, Rest, Restore Trunk Defaults), since S1 has the motion they govern; S3 adds Discovery's three sliders. This moves part of the Epic's S3 forward. |
| **Q8** | **What you judge first.** | **A render study of the Ground** beside the Mac's, light and dark, at two window sizes (Epic Q6), sent to you before the surface is finished. |
| **Q9** | **Tests and the live pass.** | `trunk_bridge_smoke` and `trunk_smoke` (set aside from the Keep and the Shelf, resume, undo and redo, the Hall following, a restart, the surface's rows, detail and camera, AT-SPI names, Reduce Motion, nothing drawn while hidden), both added to CI. The live pass on `scrivi-vm`, on **copies** of works (I-0150). |

## Acceptance criteria

- [x] **AC1** — [T-0939] each of the 27 endpoints has a `ScriviBridge` method and a binding test; a refused call returns its error, never a crash.
- [x] **AC2** — [T-0940] a work set aside leaves the Keep and the Shelf at once, takes no part in rummaging or the Keep's Ground, and
      stays set aside after a restart; nothing in its package changes.
- [x] **AC3** — [T-0940] a told work's edition is kept or withdrawn as chosen, and follows Undo, Redo and Resume Production; Set Aside… on one Hall
      edition undoes in the Hall.
- [x] **AC4** — [T-0940] Resume Production returns the work to its place with its artwork, growth and target.
- [x] **AC5** — [T-0941] the polygon Ground, the Mac's for the same contents, fixed while the surface moves; it glides on a change; its
      settings; still under Rest, Still and Reduce Motion; nothing drawn while hidden or minimized.
- [x] **AC6** — [T-0942] the Trunk replaces its placeholder: Folios, passages and gatherings in rows, three levels of detail, the
      camera and its commands (Q5), the place remembered; an unavailable work says why.
- [x] **AC7** — Every action in a menu and by keyboard; each object named to AT-SPI as the Mac's; both smokes in CI; ctest and every Linux smoke
      green on `scrivi-vm`; the live pass; CI green.

## Build order

1. T-0939, with its smoke.
2. T-0940: the Keep and Shelf first, then the Hall.
3. T-0941 and its render study → your eye (Q8).
4. T-0942, then Settings ▸ Trunk.
5. Every Linux smoke on `scrivi-vm`, then the live pass.

## What was built (2026-12-22) — ✅ Verified 2026-12-23

- **[T-0939]** 27 methods on `ScriviBridge`; `trunk_bridge_smoke` calls each one and checks each refusal.
- **[T-0940]** `KeepModel`: `Work::setAsideAt` and one shared test, `onSurface`, for the surface, rummaging and the Ground; `setAside`,
  `resume`, `setAsideWorks`. *Set Aside…* on the Folio's, the spine's and the Hall cover's menus. `withdrawalChanged` carries the edition
  with the Keep's own undo (`HallSurface::setWithdrawn`).
- **[T-0941]** `TrunkGround` draws the core's polygons. **The render study** ([`SP-304-render-study/`](../SP-304-render-study/README.md))
  shows it beside the Mac's: the mean difference is 0.32–0.36 of 255 levels. Settings ▸ Trunk (`KeepSettings::trunkPane`).
- **[T-0942]** `TrunkSurface`, the Landing window's fifth page. The Folio's drawing is shared out of `KeepSurface` (`paintFolio`), not copied.

**As the Mac, and worth knowing:**

- After a restart, a returning edition rejoins its Hall tabs where the core puts it. Its exact place comes back only within the launch.
- The core dates an admission to the second; two in the same second are ordered by ID.
- A work the Keep has only just listed from the recents, with no project ID read yet, has no *Set Aside…* until it is opened.

**Tests on `scrivi-vm`:** ctest 1085/1085; all CI smokes, with the new `trunk_bridge_smoke` and `trunk_smoke` (both added to CI);
`keep_atspi` and `accessibility_atspi` over a real AT-SPI bus. `scripts/check-*.sh`: all six pass. ⚠️ `keep_smoke` §9 (dragging to
the Shelf) failed once with five smokes running at once, and passed both times with less running beside it: the timing of a loaded machine. ⚠️ The Mac's
suite was not run in full: its only change is the study's gated test.

## Live pass — Linux, on COPIES of works (I-0150)

Setup, after your push: pull and build `~/Dev/Scrivi`. In the Keep, have a copy with some writing in it and its artwork, and a second
copy. Tell the first (*Tell this Story…*) so that it has an edition in the Hall.

1. **The empty Trunk.** Choose **The Trunk** in the destination menu: the polygon Ground, slowly moving, and *"Nothing rests in the Trunk yet."*
2. **Set aside a told work, from the Keep** (not from the Hall: that is step 12). Go to **the Keep**, and on the first work's Folio there choose **Set Aside…**. The work goes to the Trunk; the question is only what happens to its cover in the Hall. It offers *Set Aside, Keep in the Hall*, *Set Aside and Withdraw from the
   Hall* and *Cancel*. **Cancel** changes nothing. Choose **Withdraw**: it leaves the Keep, and its cover leaves the Hall.
3. **Undo and redo.** In the Keep, **Ctrl+Z**: the work is back where it was, and its cover is back in the Hall. **Ctrl+Shift+Z**: both go again.
4. **Set aside from the Shelf.** In the Keep, put the second work on the Shelf, then choose **Set Aside…** on its spine: a plain question, since it was never told. It leaves the Shelf for the Trunk.
5. **The Trunk.** Both rest there as their own Folios, newest first, the first with its artwork. The Ground is not the empty Trunk's.
   **Resume Production** on the second while you watch: the old Ground turns into the new over about a second. Set it aside again.
6. **Moving about.** Drag the empty Ground; the wheel, and with **Shift** sideways; two fingers on a touchpad. **Ctrl+wheel** (or a
   pinch) zooms about the pointer. **Ctrl +**, **Ctrl −**, **Ctrl 0**. The Ground stays where it is. Far out, a Folio is only its shape; nearer, its name; near, the date too.
7. **By keyboard.** Arrows move between the Folios and bring each into view; the **menu key** (or **Shift+F10**) opens its menu. The Trunk's own
   menu has **Fit All**, **Focus Selection** and **Actual Size**, and no Undo.
8. **Orca** (optional): each Folio reads *"⟨title⟩, set aside"*.
9. **Settings ▸ Trunk.** Activity, Prominence and Complexity each show at once; **Rest** stills the Ground. **Restore Trunk Defaults** puts them back and touches no work.
10. **Quit and start again.** Both works still rest in the Trunk, and the view is where you left it.
11. **Resume Production** on the told work: it returns to the Keep in its old place, with its artwork and growth, and its cover is back
    in the Hall. Open it: nothing in it has changed. In the Keep, **Ctrl+Z** sends it back to the Trunk.
12. **Set aside one edition, from the Hall.** Go to **the Hall**, and on a cover choose **Set Aside…**. This one only hides that cover on this device: the work stays in the Keep, and nothing goes to the Trunk. The Hall's **Undo** brings it back.
13. **A missing work.** Setting a work aside does not move its files, so there is no Trunk folder to look in: rename the **work's own** `.inkwyn` folder, where you saved it
    (on `scrivi-vm`, `/mnt/scrivi-net/projects/`). With the work resting in the Trunk, rename that folder in Files, then in Inkwyn choose **The Keep** and **The Trunk** again: its Folio is dimmed and says why.
    Rename it back to exactly the old name, and go to the Keep and back again: itself again. ⚠️ Needs the 2026-12-23 fix (progress log).

Passages and gatherings cannot be made on Linux until S2; `trunk_smoke` draws and names them.

## Progress log

- 2026-12-22 — 🔵 Planned (user, 2026-12-22: *"As recommended, plan S1"*): findings 1–8, Q1–Q9, T-0939–T-0942 filed.
- 2026-12-22 — ✅ Q1–Q9 ruled as recommended (user, 2026-12-22: *"As recommended"*).
- 2026-12-22 — 🟡 Activated (user, 2026-12-22: *"Planning for SP-304 is complete.  You may activate and implement it now."*). `scrivi-vm` was not running; Claude started it.
- 2026-12-22 — 🟠 Implemented - Not Verified: T-0939–T-0942. The Ground's render study sent to the user (Q8). ⏳ The live pass, and CI after the user's push.
- 2026-12-23 — Live pass (user): step 2 did not say *where* to choose Set Aside…, and step 13 not which folder; steps 2, 4, 12 and 13 reworded. Checking 13 found a defect: going to the Keep or the Trunk did not look for the works again, as the Mac does (only the window reappearing did). Fixed in `LandingWindow::setDestination`; `trunk_smoke` §6 now goes to the Keep and back instead of reloading by hand.
- 2026-12-23 — Live pass (user): **steps 1–12 pass**. ⏳ Step 13 failed: the Trunk refreshed only after a restart, both ways. The build run was `21251be1` (10:12), from before the `setDestination` fix, which was not committed yet; 13 is to be run again on a build with it.
- 2026-12-23 — ✅ **Live pass complete** (user: *"Step 13 passes"*), on `f8f94b7a`, which has the fix: 13 of 13. CI: Linux and Apple green on `21251be1`; Linux on `f8f94b7a` still running. T-0939–T-0942 stay 🟠 until the user verifies them.
- 2026-12-23 — ✅ **Closed** (user, 2026-12-23: *"Verify and close"*); T-0939–T-0942 ✅ Verified; CI green on `f8f94b7a`.

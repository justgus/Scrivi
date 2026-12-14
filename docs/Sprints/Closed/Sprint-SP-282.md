---
sprint: SP-282
epic: EP-068
status: Closed
platform: Linux
created: 2026-12-12
---

# SP-282 — `[Linux]` [EP-068] S4: Yggdrasil standing still — the tree drawn and its render study, the season, the Hall's Ground and Weave, Settings ▸ Hall

**Status:** ✅ **CLOSED** 2026-12-13 (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*); all 9 live-pass steps ✅ on Linux (user, 2026-12-13: *"SP-282 Live Pass passes all Steps (1-9)."*). Was 🟡 **ACTIVE** 2026-12-12 (user, 2026-12-12: *"Activate and implement"*). Planned 2026-12-12 (user, 2026-12-12: *"Plan S4"*). ✅ **Q1–Q9 ruled as recommended** (user, 2026-12-12: *"As recommended"*).
**Epic:** [EP-068] → [`../Epics/Epic-EP-068.md`](../../Epics/Closed/Epic-EP-068.md) — S4 of five (Epic Q8). Closes **LH12 without motion** and
**LH13** (see Q7); LH14 for both. S5 brings the breeze, the fall and the awakening, including SP-280's tree and Weave Awakening on
Linux (SP-280 Q7).
**Carries:** [T-0855] the tree drawn and its render study · [T-0856] the Hall's Ground and Weave · [T-0857] Settings ▸ Hall.
**Reference:** the Mac's Hall as [SP-265] (S5a, Q1–Q13) left it, with SP-266's settings — `Inkwyn/Views/HallTree.swift`
(`TreeStyle`, `TreeRenderer`, `Palette`, `HallGroundLayer`, `DestinationWeaveLayer`, `HallSettingsView`) and `Inkwyn/App/HallModel.swift`
(`treeDetail`, `weaveDensity`, `groundInputs`, `refreshGround`, the `scrivi.hall.*.v1` keys).
**Size:** M. Nothing new in the core. One ~400-line translation (the renderer), one painted layer behind the grid, and one Settings pane.

---

## What reading the code found (2026-12-12, `main` at `b18a0fe`)

1. **The core and the binding are done.** `ScriviBridge::hallTree` and `hallSeason` (`ScriviBridge.cpp:2359–2360`) came with S1 and
   are smoke-tested (`hall_bridge_smoke.cpp:94–98`). The tree's shape and the season both come from the core, so the two platforms'
   trees cannot differ in form. Only the drawing can differ.
2. **What the Mac draws is all in `TreeRenderer`** (`HallTree.swift:27–410`): `frames` (each limb's base and turn, parents first),
   `rootOffset` / `footHalf`, `fit` (aspect-fit, 5 % margin), tapering limb outlines capped at the parent's width, bark lines,
   leaf / midrib / bud / blossom paths, and `Palette` (bark, grain, leaf green to five autumn hues, petals). The whole tree is drawn
   as **one layer with its opacity applied once** (`TreeStyle.Prominence`: subtle 0.55, normal 0.8, bold 0.95), so a branch never
   looks darker where it meets its parent. That was ruled in SP-265's round 4 (user, 2026-12-05). The motion parts (`Breeze`,
   `TreeMotion`, `sway`, `flutter`, `detach`) are S5's.
3. **The Hall's Weave is the Keep's engine with its own membership.** On the Mac, `refreshGround` calls
   `engine.keepWeave(membership: <the shown tab's edition IDs>, density:)` (`HallModel.swift:381`). It recomposes over ~1.2 s when
   the tab or its editions change, and the hand can disturb it. Linux already has all of that for the Keep: `KeepWeave::draw` with
   `opacity`, `drawn`, `bloom` and `touches` (`KeepWeave.hpp:48`), the crossings, and `KeepModel`'s membership call
   (`KeepModel.cpp:1276`). So **the Hall's Weave on Linux is the Keep's code with the Hall's membership and the Hall's settings.**
4. **Nothing paints behind the Hall's grid yet.** The grid is a `QListWidget` (SP-281 Q1). Its `paintEvent` paints the items and
   then the drop line (`HallSurface.cpp:139`). SP-281 Q1 ruled that *"S4's tree goes behind a transparent viewport"*.
5. **The Keep's Ground shows the pattern for when to draw** (`KeepSurface.cpp:405–434`): a `QTimer` that runs only while the window
   is exposed, not minimized, and something is moving; Reduce Motion from GNOME's `enable-animations` or the Keep's own
   `reduceMotion` setting.
6. **Settings ▸ Hall exists on Linux, but only the editions folder is in it** (`HallSurface::settingsPane`, `HallSurface.cpp:652`,
   SP-277 Q9). The Keep's pane (`KeepSettings.cpp`) shows the form to copy: grouped boxes, a combo or checkbox per key that applies
   on change, and a scoped Restore Defaults.
7. **The Mac's settings have eight keys** (`HallModel.swift:313–320`): prominence, detail, hemisphere, Weave activity, Weave density,
   Rest, the tree's Ambient Activity (SP-266 Q3, the breeze) and Weave Responsiveness (SP-266 Q9, the hand). Detail and density
   default to the device: on a desktop, **Balanced** and **Normal**.
8. **The Mac's study runs from the app's own renderer** (`treeStudy`, under `SCRIVI_STUDY`; SP-265 Q8). **`SCRIVI_HALL_DATE`**
   (SP-265 Q12) replaces today's date for the Hall. The Linux half of a study is written by a smoke with a render directory, as
   SP-281's ornament study was (`hall_smoke` §11, `HALL_RENDER_DIR`).

## Questions — ✅ Q1–Q9 ruled as recommended (user, 2026-12-12: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Where the tree is painted** (finding 4). | **In the grid's viewport, under the items**: the viewport's background is cleared, and the Ground (tree, then Weave) is painted first in viewport coordinates, so **it stays put while the covers scroll over it** (as the Mac's `HallGroundLayer`). The still tree is cached in a pixmap at the viewport's size and device pixel ratio, and redrawn only when its season, size, prominence, detail, theme or tab changes (SP-265 Q13). Never hit-tested and not visible to AT-SPI. |
| **Q2** | **The translation** (finding 2). | **`HallTree.cpp` / `.hpp`: `TreeRenderer` and `Palette` in `QPainter`**, with the Mac's constants and names (`frames`, `rootOffset`, `fit`, `cap`, `barkLine`, `leafPath`, `Palette::leaf`, …). The whole tree is drawn into one transparent layer, then composited **once** at the prominence's opacity (finding 2). Only the still tree is drawn: `frames` without `sway`. The motion types come in S5. |
| **Q3** | **The render study.** | **Before the tree is wired into the Hall.** Linux's image beside the Mac's, each from its own renderer: **3 pen names × the 6 points in the year from SP-265 Q8** (late winter, spring blossom, early summer, high summer, autumn turning, late autumn) **× light and dark, at Balanced**, plus **one tree at Simple, Balanced and Rich**, all at the same size. The Mac's half from `treeStudy`, Linux's from `hall_smoke` with `HALL_RENDER_DIR`. The study's README puts each pair side by side, as SP-281's did. ⏸ You sign off (or ask for another round) before T-0856 shows the tree. |
| **Q4** | **The season.** | **As the Mac (SP-265 Q6, Q7, Q12):** from `hallSeason` with the local date and time and the hemisphere, or `SCRIVI_HALL_DATE` if it is set. Read when the Hall is shown and every ten minutes while it is seen; nothing stored. **Uncredited has no tree**, only its Weave (SP-265 Q3). |
| **Q5** | **The two transitions that are not S5's motion.** | **Built here, as the Mac's:** a tab change **cross-fades the trees over ~0.4 s** (SP-265 Q11), and a hemisphere change **glides over ~2 s** (SP-265 Q7), as a cross-fade between the two seasons' cached pixmaps. Reduce Motion: a cut. Neither is the breeze, the fall or the awakening, so neither waits for S5. |
| **Q6** | **The Weave** (finding 3). | **All of it now, because Linux already has it for the Keep:** the Keep's `KeepWeave` seeded by the **shown tab's edition IDs**, at the Hall's density. It has its ambient motion at the Hall's Activity, recomposes over ~1.2 s when the tab or its editions change, and **answers the pointer** at the Hall's Responsiveness, the hand's reach being the cover width, as on the Mac (SP-266 Q9). It is painted between the tree and the covers. Its timer follows finding 5: stopped while the Hall is hidden, its window not exposed or minimized, or at Rest / Still / Reduce Motion with nothing recomposing or disturbed. |
| **Q7** | **Settings ▸ Hall: which controls, and when** (findings 6, 7). | **Seven of the Mac's eight now**, under the editions folder: **Tree** (Prominence, Botanical Detail, Hemisphere); **Weave** (Activity, Density, Responsiveness); **Rest**, with the Mac's caption; **Restore Hall Defaults**, which resets those and leaves the folder alone. **The tree's Ambient Activity (the breeze) comes in S5**, with the breeze it controls; a control that does nothing is not shown. ⚠️ So **LH13 is ticked at S5's close, not S4's**. Each change shows at once. The Mac's keys are used (`scrivi.hall.tree.prominence.v1`, …) in the Linux preference store, kept per device as on the Mac. |
| **Q8** | **Reduce Motion in the Hall** (Epic Q6). | **One setting for the whole app, not one per destination.** The Hall reads the Keep's existing `reduceMotion` (and GNOME's `enable-animations`). Settings ▸ Hall shows **the same toggle** in a Motion box, so changing it in either tab changes both. |
| **Q9** | **Tests.** | `hall_smoke` §12: the tree painted for a credited tab and not for Uncredited; Uncredited still has its Weave; the pixmap is not redrawn on a scroll but is on a tab, size, prominence, detail or hemisphere change; `SCRIVI_HALL_DATE` gives the season; the Weave's membership is the tab's editions; nothing is drawn while the window is hidden; every setting applies and Restore Defaults resets only its own keys (the folder untouched). `settings_smoke` for the pane. Every Linux smoke on `scrivi-vm`; the Mac suite unchanged; a live pass on `scrivi-vm`; CI green. |

## Acceptance criteria

- **AC1** — The render study, Linux beside the Mac for the same trees, seasons, themes and details, **signed off by the writer**
  before the tree is shown in the Hall (T-0855; Q2, Q3).
- **AC2** — Each credited tab shows its pen name's tree, the same as the Mac's, behind the covers and still while they scroll;
  Uncredited shows no tree. The season follows the date and the hemisphere (`SCRIVI_HALL_DATE` for the pass). A tab change
  cross-fades and a hemisphere change glides, or cuts under Reduce Motion (T-0856; Q1, Q4, Q5).
- **AC3** — The Hall's Weave, seeded by the shown tab's editions, lies between the tree and the covers. It moves at its Activity,
  recomposes on a change, answers the pointer, and is still at Rest, under Reduce Motion, and while hidden (T-0856; Q6, Q8).
- **AC4** — Settings ▸ Hall: Prominence, Botanical Detail, Hemisphere; the Weave's Activity, Density and Responsiveness; Rest; Reduce
  Motion (shared with the Keep). Each change shows at once, and Restore Hall Defaults resets only these settings (T-0857; Q7, Q8).
- **AC5** — Nothing is drawn while the Hall is hidden, its window is minimized or covered, or another destination is shown; the
  still tree is not redrawn per frame (LH14; Q1, Q6).
- **AC6** — `hall_smoke` §12 and `settings_smoke` pass; every Linux smoke passes on `scrivi-vm`; a live pass there; CI green (LH14; Q9).

## Tasks (`Task-active.md`)

| Task | Scope |
|---|---|
| [T-0855] | `HallTree.cpp` / `.hpp`: `TreeRenderer` and `Palette` translated (still); the render study, Linux's half from `hall_smoke`, the Mac's from `treeStudy` |
| [T-0856] | The Hall's Ground in the grid's viewport: the cached tree, the season (`SCRIVI_HALL_DATE`), the tab cross-fade and hemisphere glide; the Hall's Weave (membership, recompose, the pointer) and its timer |
| [T-0857] | Settings ▸ Hall: the Tree, Weave, Rest and Motion boxes; Restore Hall Defaults |

## Build order

1. [T-0855]: the renderer, then the study. ⏸ The study goes to you, and T-0857 is built while you look at it.
2. [T-0857]: the settings pane (its keys are read by T-0856).
3. [T-0856]: after the study is signed off, the Ground, the season and the Weave.
4. The smokes, the guards, a run on `scrivi-vm`, the Mac suite; then the live pass on `scrivi-vm`.

## Progress log

- **2026-12-12** — Planned (user, 2026-12-12: *"Plan S4"*): findings 1–8, Q1–Q9, T-0855–T-0857 filed in the backlog.
- **2026-12-12** — ✅ Q1–Q9 ruled as recommended (user, 2026-12-12: *"As recommended"*). Q7: LH13 completes at S5's close, with the tree's Ambient Activity.
- **2026-12-12** — 🟡 Activated (user, 2026-12-12: *"Activate and implement"*). T-0855–T-0857 → `Task-active.md`.
- **2026-12-12** — **T-0855 built; ⏸ its render study is yours to sign off.** `platforms/linux/src/HallTree.cpp` / `.hpp`: the
  Mac's `TreeRenderer` and `Palette` with their constants, still, the tree drawn as one layer composited once at the prominence's
  opacity (non-zero fill, butt caps and mitre joins, as SwiftUI). Added to every target that builds `HallSurface`. The study:
  [`SP-282-render-study/`](../SP-282-render-study/README.md) — the Mac's `treeStudy` sheets beside Linux's, the same layout at 2×
  (3 pen names × 6 points in the year, light and dark; one tree at the three details). The pairs match branch for branch.
- **2026-12-12** — 🟠 **T-0857 Implemented - Not Verified.** `KeepSettings::addHallSettings` (the Keep pane's helpers), placed by
  `HallSurface::settingsPane` below the editions folder: Tree (Prominence, Botanical Detail, Hemisphere), Weave (Activity, Density,
  Responsiveness), Motion (Rest; Reduce Motion — the Keep's own key, Q8), Restore Hall Defaults (the seven Hall keys only). The
  Mac's `scrivi.hall.*.v1` keys, in this device's `keep-preferences.json`. The Keep's pane now reloads on a change too, so Reduce
  Motion set in either tab shows in the other. Nothing reads the keys until T-0856.
  - **Tests:** `hall_smoke` §12 new — the tree read; summer inks more than winter; the same inputs draw the same; subtle < normal <
    bold; another pen name, another tree; Rich carries more leaves; Settings ▸ Hall's boxes and defaults, a choice kept at once,
    Reduce Motion the Keep's, Restore resetting only the Hall's keys (not Reduce Motion, not the folder). **All 53 Linux smokes pass
    on `scrivi-vm`**; the guards clean. No Mac code changed (the Mac's study test passed).
  - **Next:** T-0856 (the Ground and Weave in the Hall) after you sign off the study (Q3).
- **2026-12-12** — ✅ **The render study signed off** (user, 2026-12-12: *"Signed off"*) — AC1. T-0856 begins.
- **2026-12-12** — 🟠 **T-0855 and T-0856 Implemented - Not Verified.** `platforms/linux/src/HallGround.cpp` / `.hpp` (new, in every
  target that builds `HallSurface`): the Mac's `HallGroundLayer` and `DestinationWeaveLayer`. `HallGrid::paintEvent` paints it in the
  viewport before the covers, and `scrollContentsBy` repaints instead of blitting, so the Ground stays put while the covers scroll (Q1).
  The tree is drawn once into a pixmap at the viewport's size and redrawn only when its season, size, prominence, detail, theme or tab
  changes; trees are cached by pen name and detail. Tab cross-fade 0.4 s, hemisphere glide 2 s, a cut under Reduce Motion (Q5); no
  tree for Uncredited (Q4). The season comes from `hallSeason` at the Hall's clock (`SCRIVI_HALL_DATE` + the time since launch, as the
  Mac's), read when the Hall is shown and every ten minutes while it is (Q6). The Weave is `keepWeave` over the shown tab's editions
  (Groups' members included) at the Hall's density, recomposing over 1.2 s; a click on a cover stirs it, and a drag holds a
  disturbance under the cover it is over (Q6). The tree, the Weave and the season are all read off the UI thread. Frames run only
  while the Hall is seen and something moves (AC5). `KeepModel::WeaveTouch` is now public, so the Hall reuses its envelope.
  - **Tests:** `hall_smoke` §12 new: the tree is the shown pen name's; the Weave is seeded; the Ground paints; Calm runs the frames and
    Rest stops them; a stir runs them at Rest, then they stop; Uncredited has no tree, fades, and draws less; the tree comes back from
    the cache; Southern gives another botanical season and glides; Reduce Motion cuts; hidden, no frames. **All 53 Linux smokes pass on
    `scrivi-vm`**; the guards are clean. The grid as drawn: [`SP-282-render-study/linux-hall-ground.png`](../SP-282-render-study/README.md).
  - ⚠️ **Not checked:** "covered" in AC5. As in the Keep, a window hidden behind another may still count as exposed under a
    compositor. The Mac suite was not rerun, because no Mac code changed.
  - **Next:** the live pass on `scrivi-vm` (below), then CI.

✅ **Live pass: all nine steps pass** (user, 2026-12-13: *"SP-282 Live Pass passes all Steps (1-9)."*)

## Live pass (on `scrivi-vm`, after your push: `~/Dev/Scrivi`, `build-native/platforms/linux/scrivi_linux`)

1. Open the Hall on a credited tab. The pen name's tree stands behind the covers (bare in December), with the Weave over it moving slowly.
2. Scroll the grid (narrow the window if there are few covers). The covers move; the tree and the Weave stay put.
3. Change tabs. The tree cross-fades (~0.4 s) to the other pen name's; Uncredited shows only the Weave.
4. Settings ▸ Hall ▸ Tree: Prominence Subtle / Bold makes the tree lighter or stronger at once. Botanical Detail Simple / Rich gives
   fewer or more twigs. Hemisphere Southern glides (~2 s) into summer leaf; Northern glides back.
5. Settings ▸ Hall ▸ Weave: Activity Still stops it and Lively quickens it. Density Sparse / Dense recomposes it (~1.2 s). Click a
   cover and the Weave stirs; drag a cover across others and the disturbance follows it. Responsiveness Off: nothing stirs.
6. Rest on: the Weave stills, but a click still stirs it. Reduce Motion on (also shown in Settings ▸ Keep): tab and hemisphere changes
   are cuts and nothing stirs.
7. Quit, then relaunch with `SCRIVI_HALL_DATE=2026-04-12 build-native/platforms/linux/scrivi_linux`: blossom. Try `2026-07-20` for
   high summer and `2026-10-08` for autumn colour.
8. Switch to a dark theme: the tree's dark palette, the Weave's dark ink.
9. Show the Keep, or minimize the window: the Hall draws nothing (CPU idle in `top`).

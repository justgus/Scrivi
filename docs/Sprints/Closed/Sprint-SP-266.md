---
sprint: SP-266
epic: EP-063
status: Closed
platform: Apple
created: 2026-12-05
---

# SP-266 — `[Apple]` [EP-063] S5b: Yggdrasil in motion — the breeze, the fall, the awakening on a Tell, the Weave answers the hand

**Status:** ✅ **CLOSED** 2026-12-05 (user, 2026-12-05: *"Verify and close"*) — T-0793–T-0796 ✅ Verified; the live pass complete on Mac, iPad and iPhone (steps 1–16), the pen-name switch crash fixed and confirmed; the Mac interop suite 427/427 at the build and `KeepShellTests` 55/55 after the fix, iOS 41/41, no compiler warnings; ⚠️ CI not checked, nothing committed at the close. Active 2026-12-05 (user, 2026-12-05: *"Implement SP-266"*). Planned 2026-12-05 (user, 2026-12-05: *"Plan S5b"*); ✅ Q1–Q12 ruled as recommended (user, 2026-12-05: *"As recommended"*).
**Epic:** [EP-063] → [`../Epics/Closed/Epic-EP-063.md`](../Epics/Closed/Epic-EP-063.md) — S5b, the Epic's last Sprint ([SP-265] Q1). It completes
**H12** (the motion) and **H13** (Ambient Activity, Responsiveness).
**Carries:** [T-0793] the breeze · [T-0794] leaves and petals fall from their sites · [T-0795] a Tell awakens the tree ·
[T-0796] the Hall's Weave answers the hand.
**Authority:** Revision 0.4 — Design Architecture §4.3 (H13.5–H13.8, H13.12, H13.15), §3.3 (the Weave's responsiveness); Shared
Interface Architecture §Tell (*"season-respecting tree awakening"*) and its three clocks; Interaction §7 (*"Rest affects ambient, not
clock or user operations"*); Acceptance **AC-H10, AC-H11**, AC-H12; Tunables **TU-17** (botanical ambient), **TU-18** (Hall response),
TU-02; Decision Register 07 / H13.5–H13.8. Epic **I-Q10** (*the renderers own motion*). [SP-265] Q9 (the Weave's hand is S5b's), Q10
(*no control that does nothing* — so Ambient Activity and Responsiveness arrive now), T-0792 (user, 2026-12-05: *"Yes, until S5b"*).
**Platforms:** the Mac, iPad and iPhone. No visionOS (Epic Q3). Linux later, from the rule written in `HallTree.hpp` (Q11).
**Size:** L.

## What reading the spec and the code found (2026-12-05, `main` at `99c5c4e`)

1. **The core already carries what the breeze needs.** Every limb has `phase` and `flex` (`ScriviCore/src/hall/HallTree.hpp:20`,
   *"for the breeze (S5b)"*; `HallTree.cpp:82–83`, flex grows with level). Every site has its own thresholds; a leaf's `drop` and a
   blossom's `blossom` say when it leaves. **No core change and no new endpoint are needed** — motion is the renderer's (I-Q10).
2. **The tree is drawn once, not per frame.** `TreeCanvas` is `Equatable` and redraws only on a season, size, style, detail or tab
   change (`Inkwyn/Views/HallTree.swift:400`). Motion means redrawing ~1,700 / 3,600 / 4,200 leaves (simple / balanced / rich) plus
   the wood and its strands per frame. ⚠️ **Its cost per frame has never been measured** — on iPhone or the Mac.
3. **The renderer already works in the hierarchy the spec asks for.** `TreeRenderer.frames` (`HallTree.swift:29`) builds each limb's
   frame from its parent's; a deflection added to a limb's turn carries every child, twig, leaf and blossom with it (H13.12).
4. **The Weave's answer to the hand exists in the Keep** (SP-253, T-0739): `KeepModel.WeaveTouch` with its monotone envelope (no
   rebound), `stirWeave` / `holdWeave` / `releaseWeave` (`Inkwyn/App/KeepModel.swift:428–495`), `WeaveRenderer`'s `touches`
   (`KeepWeave.swift:175`), `WeaveResponsiveness` Off / Gentle / Lively (`:232`). The Hall's Weave layer (`HallTree.swift:415`)
   passes no touches.
5. **The Hall's drag is a drop, not a gesture.** Covers drag with `.onDrag` / `HallDrop` (`HallView.swift:123, 262`); the delegate's
   `dropUpdated` knows which cover the drag is over, not a continuous point.
6. **A Tell mostly happens where the Hall is NOT shown** — from a Folio, the Shelf or File ▸ Tell this Story… (`KeepView.swift:568,
   983`, `EditorView.swift:131`), as well as from the Hall's Tell a Story. `HallModel.tell` (`HallModel.swift:126`) knows the new
   edition (`ToldEdition.edition`) and whether it was `unchanged`.
7. **Rest today stills only the Weave** (`HallSettingsView`'s text, `HallTree.swift:481`); there is no Ambient Activity for the tree.

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-05: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Where the motion lives.** | In the app's renderer, per I-Q10 — **no core change, no new `scrivi_*`**. The breeze reads the core's `phase` and `flex`; a site's own flutter phase and flexibility are derived from its index and size in the renderer. |
| **Q2** | **How the tree moves (AC-H10).** | Each limb's turn gains a deflection = its `flex` × the gust at its place and time, so a branch carries its twigs, leaves and blossoms (finding 3). **Roots and trunk never move**; level-1 branches sway least, twigs most. A gust has a **direction, intensity, duration** (≈ 3–9 s) and **travels across the crown** (the far side answers a fraction of a second later); it rises and dissipates with no rebound (TU-07's rule, as the Weave). Leaves **flutter on their own** (each its own phase), stronger in a gust. Between gusts: **stillness** — nothing moves and nothing is redrawn. Per season: spring gentle sway; summer occasional branch-wide movement, leaves busy; autumn as summer, with the fall (Q4); **winter rare, a brief shiver of the bare twigs, long stillness**. |
| **Q3** | **The breeze's clock.** | Elapsed visible time (the Shared Interface's second clock), never the date: the gusts follow a schedule derived from the time itself, so nothing is stored and nothing is simulated while hidden; on return the tree is at rest and the next gust comes when due. **Ambient Activity** sets it: **Still** (no breeze), **Calm** (default — a gust every ~40–120 s), **Lively** (~15–45 s, stronger) — the Keep's `GroundActivity` values, the tree's own setting. |
| **Q4** | **Leaves and petals detach and fall (H13.7, H13.12).** | The season still decides when each leaf is gone (`fall ≥ drop`, unchanged). A leaf is **loose** when its `drop` is within a small margin ahead of the season's `fall` (it would go within about a day). In a gust, loose leaves **detach from their own site** and fall — drifting with the wind, tumbling, fading at the roots' line, inside the view — and are not drawn again until the season has dropped them too (held in memory, never stored). Petals: a blossom about to close sheds its five petals in a gust, the same way. The awakening in autumn (Q6) also lets a few go. |
| **Q5** | **Performance (H13.15: *"Detail adapts under performance pressure without identity change"*).** | **Measured first** (T-0793's first step): a frame's draw time at Rich on the Mac and Simple / Balanced on iPhone and iPad, recorded here. Then: the breeze draws at **30 fps** (the Weave's 20 if the budget is tight), only during a gust; **under pressure** — frames over budget, Low Power Mode, or a serious thermal state — the moving tree drops to the **next lower detail** (the core's own tree for that detail: the roots, trunk and main branches are equal across details, [SP-265] Q4) until the Hall is next shown. The still tree keeps the writer's detail. |
| **Q6** | **The awakening (AC-H11, TU-18).** | When a Tell makes a **new** edition (not `unchanged`), the tree of every tab that holds it awakens once: a light that rises **from the roots' tips to the foot (≈ 0.6 s), up the trunk and out through the branches by level (≈ 1 s), and into the sites (≈ 0.8 s)**, then rest — ≈ 2.4 s. The sites answer by season: **spring** blossoms brighten and a few petals loosen; **summer** a flutter runs through the canopy; **autumn** a handful of loose leaves fall; **winter** a shiver and the buds catch the light. Nothing about the tree changes after (no size, no density, no reward — H13). The Weave gives the new cover its accretion pulse (§3.3). |
| **Q7** | **A Tell while the Hall is hidden.** | Most Tells are (finding 6). The awakening **waits, in memory, and plays the next time that tree is seen** (the Hall shown, the window visible, that tab) — once. A relaunch forgets it. A Tell from the Hall's own Tell a Story plays when its sheet closes. |
| **Q8** | **Rest and Reduce Motion.** | **Rest** stills the breeze and the Weave's ambient motion; the calendar keeps going (H13.15); the awakening and the hand's disturbance still play — they are events, not ambient (Interaction §7; the Keep's T-0739 precedent). **Reduce Motion**: no breeze, no fall, no awakening, no hand disturbance; the tree shows its season's final state, as now. |
| **Q9** | **The Hall's Weave answers the hand (§3.3; [SP-265] Q9).** | As the Keep's, its own instance: **selecting a cover** — a small passing disturbance at it; **dragging a cover** — a disturbance held under the cover the drag is over, moving with it from cover to cover (finding 5), relaxing smoothly on drop or cancel; **a Tell** — the accretion pulse at the new cover, when it is shown. Never moves a cover; never takes a click. Touch points in the Ground's own space (the grid scrolls over it). **Reuse** `KeepModel.WeaveTouch`, its envelope and `WeaveRenderer`'s touches; the Hall keeps its own short list of touches and the three calls — no change to the Keep's verified code. |
| **Q10** | **Settings ▸ Hall.** | Each control arrives with what it controls ([SP-265] Q10): Tree ▸ **Ambient Activity** (Still / Calm / Lively, default Calm, `scrivi.hall.tree.activity.v1`); Weave ▸ **Responsiveness** (Off / Gentle / Lively, default Gentle as the Keep's, `scrivi.hall.weave.responsiveness.v1`); **Rest**'s line becomes *"Rest stills the tree's breeze and the Weave's ambient motion. The seasons keep turning."*; **Restore Hall Defaults** resets these too and still nothing of the Keep's. |
| **Q11** | **The motion rule for other renderers.** | Written into `HallTree.hpp` as the wood's is (*"HOW THE TREE MOVES"*): what moves, what never does, how a deflection carries down the hierarchy, loose leaves and petals, the awakening's order — **behaviour, not numbers**, so Linux moves the same tree the same way. A comment only; the core's output is unchanged (golden `0xdab0be493db4da10`). |
| **Q12** | **Judging the motion.** | **In the app, not a study** — [SP-265] round 4 found the study did not show what the Hall draws. A launch variable **`SCRIVI_HALL_BREEZE=often`** (a gust every ~8 s; test only, as `SCRIVI_HALL_DATE`) with `SCRIVI_HALL_DATE` lets you see each season's breeze, fall and awakening without waiting. ⏸ **A tuning round with you** ends T-0793–T-0795 (your "looks right"), then the live pass. |

## Acceptance criteria

- **AC1** — In each season (`SCRIVI_HALL_DATE` + `SCRIVI_HALL_BREEZE`), gusts move the branches hierarchically — twigs, leaves and
  blossoms carried with their branch, leaves fluttering on their own, roots and trunk still; winter sways rarely and shivers; each
  gust dissipates into stillness without rebound; no motion and no redraw between gusts (T-0793; Q2, Q3, AC-H10).
- **AC2** — Ambient Activity Still / Calm / Lively changes the breeze at once; Rest stills it; the season keeps advancing through Rest
  (T-0793; Q3, Q8, Q10, AC-H12).
- **AC3** — Frame cost measured and recorded; under pressure the moving tree drops a detail level with its roots, trunk and main
  branches unchanged; the still tree keeps the chosen detail (T-0793; Q5).
- **AC4** — In autumn leaves, and in spring petals, leave from their own sites in gusts, fall inside the view and do not reappear;
  the season's own count of leaves is never ahead of what is drawn by more than the loose margin (T-0794; Q4, AC-H10).
- **AC5** — A Tell that makes a new edition awakens that tab's tree root → branches → foliage, appropriate to the season, then rest;
  a Tell from the Keep or the manuscript plays it the next time that tree is seen, once; an unchanged Tell does not; the tree is
  identical afterwards (T-0795; Q6, Q7, AC-H11).
- **AC6** — The Hall's Weave answers a selection, a drag (moving with it) and a Tell; Responsiveness Off / Gentle / Lively; it plays
  at Rest; never moves a cover or takes a click (T-0796; Q9, Q10).
- **AC7** — Settings ▸ Hall as Q10; Restore Hall Defaults touches nothing of the Keep's; Reduce Motion shows final states with no
  breeze, fall, awakening or disturbance; nothing drawn while the Hall is hidden or its window covered; VoiceOver ignores it all;
  `HallTree.hpp` carries the motion rule (Q11); interop tests for the pure parts (the gust schedule, the deflection's hierarchy, loose
  leaves, the awakening's envelope); the Mac suite passes; iOS builds and its tests pass; live passes on the Mac, iPad and iPhone; CI
  green (H14).

## Build order

1. [T-0793] **Measure** the per-frame cost (Q5) and record it here. Then the breeze in `TreeRenderer` / `HallGroundLayer`
   (`Inkwyn/Views/HallTree.swift`): the gust schedule, deflection through `frames`, flutter, winter shiver, stillness; Ambient
   Activity; Rest; the pressure fallback; `SCRIVI_HALL_BREEZE`.
2. [T-0794] Loose leaves and petals, their fall.
3. [T-0795] The awakening: `HallModel.tell` records it; the Ground plays it when that tree is next seen.
4. [T-0796] The Hall's Weave answers the hand; Responsiveness.
5. `HallTree.hpp`'s motion rule (Q11).
6. ⏸ **The tuning round with you** (Q12), then live passes: Mac, iPad, iPhone. Then CI.

## Progress

- 2026-12-05 — Planned (user, 2026-12-05: *"Plan S5b"*). IDs from `next-id.py`; its store had gone stale since 2026-12-03 (SP-265,
  T-0789–T-0792 assigned by hand) and was set past them first. ⚠️ Corrected 2026-12-05 (EP-063 Audit Check F-5): this note
  said I-0394–I-0400 were assigned by hand too, and moved the issue counter to 401; they were never used, and it is back at 394.
- 2026-12-05 — ✅ Q1–Q12 ruled as recommended (user, 2026-12-05: *"As recommended"*).
- **2026-12-05 — Activated** (user, 2026-12-05: *"Implement SP-266"*).
- **2026-12-05 — Q5 measured (Mac).** The tree at a Mac window's size (1100 × 720 at 2×), one frame drawn on the CPU
  (`treeFrameCost`, runs with `SCRIVI_STUDY`): **Simple 8 ms, Balanced 16 ms, Rich 23 ms** (summer and autumn alike). So the
  breeze draws at **20 fps** (Q5's fallback: Balanced leaves too little of a 30 fps frame). iPad and iPhone: the app writes each
  gust's average to the diagnostic log (`hall tree: N ms a frame (detail)`) — read them in the live pass.
- **2026-12-05 — T-0793–T-0796 built.** `Inkwyn/Views/HallTree.swift`: `Breeze` (gusts from elapsed time by slot, each slot's own
  hash; Calm a slot of 80 s, Lively 30 s, `SCRIVI_HALL_BREEZE=often` 8 s; winter: 60 % of slots still, the rest brief shivers);
  `TreeMotion` (a limb's sway by its `flex` and `phase`, carried through `TreeRenderer.frames(_:sway:)`; roots and trunk never
  move; a leaf's flutter; loose leaves and closing blossoms let go and fall inside the bounds; the awakening's light by rank —
  roots' tips, trunk, branches, sites — and its seasonal answer; frame costs); `HallTreeLayer` replaces the still canvas: its
  timeline runs only while something moves and sleeps to the next gust, never while the Hall is unseen. `HallModel`
  (`Inkwyn/App/HallModel.swift`): Ambient Activity and Responsiveness keys; `season` a day ahead; `underPressure` /
  `shownDetail`; the awakening that waits (`awakening`, `shownTabAwakens`, `awakened()` — which gives the new cover its pulse); the
  Hall's own Weave touches (`stirWeave` / `holdWeave` / `releaseWeave`, `KeepModel.WeaveTouch` reused; `KeepModel.reduceMotion`
  made visible to it — the Keep's code otherwise unchanged). `HallView.swift`: each cover's centre in the Ground's space; a tap
  stirs; a drag holds over the cover it is over and relaxes on leaving, dropping or cancelling. Settings ▸ Hall: Ambient
  Activity, Responsiveness, Rest's new line, Restore Hall Defaults. `HallTree.hpp`: *HOW THE TREE MOVES* (Q11).
  ⚠️ **Two departures from the rulings, for you to confirm:**
  1. **Q5 — under pressure the WHOLE tree drops a detail, not only the moving one.** Dropping it only while it moves would make
     the finer twigs and leaves vanish at each gust's start and return at its end. It cross-fades once (as a tab change) and
     holds until the Hall is next shown. Pressure: ten frames averaging over 28 ms, Low Power Mode, or a serious thermal state.
  2. **`SCRIVI_HALL_DATE` now runs on from launch** (it was frozen at its date) — "tomorrow" (Q4) needs a moving clock. A date
     alone still means its midnight; a malformed one is still ignored.
- Interop: `hallBreezeSchedule`, `hallTreeSwayCarries`, `hallLooseLeaves`, `hallAwakeningOrder` (+ `treeFrameCost`, study only).
  **Mac interop 427/427; iOS 41/41**; no new warnings. The core is unchanged (a comment in `HallTree.hpp`). Nothing committed.
- **2026-12-05, first run (user): choosing another pen name crashed** — `Index out of range`. The tree layer was keyed on the
  TAB, which changes before its tree arrives (`refreshGround` runs after), so it was rebuilt holding the OLD tree's `TreeMotion`,
  and the new tree was then indexed through the old one's per-limb arrays. Fixed: the layer and its cross-fade are keyed on the
  TREE (`penNameID|detail`), `HallTree.swift` `HallGroundLayer`. `KeepShellTests` 55/55 (T-0731's cover test failed once on
  `drawingIn`, then passed twice — unrelated, flaky). ✅ Confirmed (user, 2026-12-05: *"No crash now when switching pen names..  All Live Pass Steps pass."*).
- **2026-12-05 — live pass complete** (user, 2026-12-05: *"No crash now when switching pen names..  All Live Pass Steps pass."*): steps 1–16. The tuning round (Q12) needed no change. ⚠️ Step 15's device frame times were not reported, and the two
  departures above were not ruled separately — taken as accepted with the pass unless you say otherwise.

## ✅ The tuning round (Q12) — no change needed (the live pass, 2026-12-05)

Set in the scheme (Edit Scheme ▸ Run ▸ Arguments ▸ Environment Variables) **`SCRIVI_HALL_BREEZE` = `often`** (a gust in every
8 s), and in turn **`SCRIVI_HALL_DATE`** = `2027-04-10` (spring), `2027-07-15` (summer), `2027-10-28` (autumn, leaves loose),
`2027-01-20` (winter). Watch a few gusts in each; Tell a work into the shown pen name for the awakening. Tell me what is too
much, too little, too fast or too slow — amplitude, gust length, flutter, how many leaves fall, the awakening's light — or
*"looks right"*. Clear both variables afterwards.

## ✅ Live pass (Mac, iPad, iPhone) — complete 2026-12-05 (user, 2026-12-05: *"No crash now when switching pen names..  All Live Pass Steps pass."*)

Setup: a build with this Sprint's changes; a pen name with editions in the Hall and a work in the Keep to Tell. `SCRIVI_HALL_BREEZE`
and `SCRIVI_HALL_DATE` as named per step; clear them afterwards.

| # | Step | Expected |
|---|---|---|
| 1 | No variables set; Ambient Activity Calm. Watch the Hall for three minutes. | Now and then a gust: the branches sway (twigs most), the leaves flutter, then stillness; the roots and the trunk never move; no rebound at a gust's end. |
| 2 | `SCRIVI_HALL_BREEZE=often`, `SCRIVI_HALL_DATE` `2027-07-15`. | Summer: gusts every few seconds crossing the crown from one side; whole branches move, each leaf its own flutter. |
| 3 | `SCRIVI_HALL_DATE` `2027-01-20`. | Winter: long stillness; now and then a brief shiver of the bare twigs. |
| 4 | `SCRIVI_HALL_DATE` `2027-10-28`. | Autumn: in each gust some leaves let go of their own places, drift and tumble down to the roots and fade; they do not come back. |
| 5 | `SCRIVI_HALL_DATE` `2027-05-05` (blossom passing). | Petals shed from blossoms in gusts and fall the same way. |
| 6 | Settings ▸ Hall ▸ Ambient Activity Still, then Lively; then Rest on and off. | Still: no breeze; Lively: more and stronger gusts; Rest: no breeze; the season unchanged throughout. |
| 7 | With the Hall shown, Tell a Story… into the shown pen name. | When the sheet closes the tree awakens: light from the roots' tips up the trunk, out the branches, into the leaves (by season), then rest; the new cover's Weave pulses. The tree is the same afterwards. |
| 8 | From the Keep (a Folio's Tell this Story…), Tell a work; then open the Hall on its pen name. | The awakening plays as the Hall appears — once. Showing the Hall again does not replay it. |
| 9 | Tell the same work again with nothing changed. | "Nothing … has changed": no awakening. |
| 10 | Click or tap a cover; drag a cover across others and drop it; drag one and cancel (Escape, or drop outside). | The Weave stirs at the cover; under a drag it bulges beneath the cover being passed over and relaxes after; nothing springs back; covers and clicks behave as before. |
| 11 | Settings ▸ Hall ▸ Weave ▸ Responsiveness Off, Gentle, Lively; then Rest on and step 10 again. | Off: no answer; Lively: a larger one. At Rest the Weave is still but still answers the hand. |
| 12 | Restore Hall Defaults; check Settings ▸ Keep. | Ambient Activity Calm, Responsiveness Gentle, the rest as before; the Keep's settings untouched. |
| 13 | Reduce Motion on; steps 2, 7 and 10. | No breeze, no falling, no awakening, no disturbance; the tree shows its season. |
| 14 | Mac: Activity Monitor, `often` set; cover or minimize the window mid-gust. | CPU falls to near idle; the tree is at rest when shown again. |
| 15 | iPad and iPhone, `often` set: after a minute, read the `hall tree: … ms a frame` lines in the app's diagnostic log (`Library/Logs/Scrivi/scrivi.log` in the app's container — Xcode ▸ Devices ▸ the app ▸ Download Container). | Record the numbers here; if they ran over 28 ms the tree drops one detail (Rich → Balanced → Simple) and stays there until the Hall is next shown. |
| 16 | VoiceOver through the Hall. | The tree and the Weave are never read. |

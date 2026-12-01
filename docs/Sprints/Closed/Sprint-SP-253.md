---
sprint: SP-253
epic: EP-061
status: Closed
closed: 2026-11-30
platform: Cross
created: 2026-11-30
---

# SP-253 — `[Cross]` [EP-061] S6b: the Weave

**Status:** ✅ **CLOSED** 2026-11-30 (user, 2026-11-30: *"Close SP-253.  Run the Audit Check for EP-061."*). Active 2026-11-30 (user, 2026-11-30: *"committed and pushed.  Scrivi CI is reporting failures.  Begin SP-253"*) — Q1–Q8 ruled; built; ✅ live passes (Mac, iPad, iPhone). Planned 2026-11-30 — split from [SP-252] (Q1) (user, 2026-11-30: *"Q1-Q11 as recommended, excluding Q10.  I need to know exactly what you mean by stand in animation.  I do want animation as the view loads.  That is explicitly specified in the Awakening\"."*). Its questions are raised when it is planned, after SP-252.
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../../Epics/Epic-EP-061.md) — S6b; with [SP-252] closes **AC11**.
**Carries:** [T-0737] the Weave's network (core) · [T-0738] over and under (app) · [T-0739] its response to the writer's hand — and the
Weave's part of the Awakening ([T-0740], built in SP-252, gains the threads here).
**Platforms:** the Mac, iPad and iPhone together. **No visionOS build.**

## Already ruled (in SP-252)

- **Q2:** the core makes the deterministic base (`scrivi_keep_weave`, its own seed domain, the Keep's membership without the Shelf);
  the app animates it.
- **Q7:** built to the crossing variant the user signs off in SP-252's study ([T-0733]).
- **Q8:** Keep Settings gains Weave Activity, Responsiveness and Density.
- **Q9 / Q11:** ~20 fps, paused when not seen, at rest or under Reduce Motion; never intercepts input; the iPhone one step simpler.
- ⏳ **Q10 (Birth)** — if the user chooses to design it now (SP-252 Q10 (a)), it lands here, after the Weave exists.

## Questions to rule (2026-11-30)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The core's path grammar (T-0737).** | A coarse lattice over the Keep, extended a cell past each edge. Paths walk it in orthogonal and 45° runs, with an occasional quarter-curve at a turn. Most close into loops; a few end (termini) or leave the edge. A **node** is drawn only where paths actually join; a plain crossing is not a node. The core returns the paths and nodes. The app finds the crossings and their order, as the signed-off study does. |
| **Q2** | **Density.** | ~5–8 paths at Normal, set by the Density setting (Sparse · Normal · Dense), never by the count of Folios. The empty Keep has its own, fuller profile (as the Ground's did). The iPhone one step sparser by default (SP-252 Q11). |
| **Q3** | **The look.** | Teal threads of even width and light, magenta nodes, both tuned per theme; the crossing as signed off (narrow gap, long soft shadow); the Weave shadows the Ground. **A render study for your eye first**, as for the Ground: 3 memberships × 3 densities, both themes, at real size. |
| **Q4** | **Ambient motion.** | Extremely subtle, like the Ground: nodes drift within a small tether and the threads follow them. It shares the Ground's clock and rests with it. Weave Activity (Still · Calm · Lively); Rest and Reduce Motion stop it. The crossing order never flips while it moves. |
| **Q5** | **Topology evolution** (paths re-forming over time; spec: *P, rare and nonblocking*). | **Not in S6b.** The topology changes only when membership changes, recomposing over ~1.2 s like the Ground. Leave evolution open. |
| **Q6** | **Response to the hand (T-0739).** | A small local deflection of nearby threads (a few points, within about one Folio's reach of the touch), carried along connected nodes and fading with distance. Selection: one small disturbance. Drag: a disturbance that travels with the Folio. Rummage: repeated disturbances. Release: a smooth relaxation with no rebound or wobble. A Folio's growth sends a pulse. Never moves a Folio, never takes a click. **Responsiveness** setting: Off · Gentle · Lively. |
| **Q7** | **The Awakening.** | As ruled in SP-252 (R2-Q2): the threads draw along their paths after the Ground begins; the nodes bloom last, all within the 2 s. |
| **Q8** | **Hall and Arcade.** | The Keep only. The spec leaves the Weave's seed and triggers in the Hall and Arcade open (O); they come with EP-063 and EP-064. |

## Rulings (user, 2026-11-30: *"Q1-Q8 as recommended.  proceed."*)

- **Q1–Q8 — as recommended.**

## Acceptance criteria

This Sprint carried no criteria list of its own: its Tasks' acceptance and its live-pass steps were the criteria — T-0737–T-0739 ✅ Verified on the Mac, iPad and iPhone (recorded 2026-11-30, EP-061 Audit Check F-2).

## Progress log

- **2026-11-30 — created in Planning** (SP-252 Q1) (user, 2026-11-30: *"Q1-Q11 as recommended, excluding Q10.  I need to know exactly what you mean by stand in animation.  I do want animation as the view loads.  That is explicitly specified in the Awakening\"."*). T-0737–T-0739 moved here.
- **2026-11-30 — 🟡 ACTIVE** (user, 2026-11-30: *"committed and pushed.  Scrivi CI is reporting failures.  Begin SP-253"*). Q1–Q8 raised. `WeaveRenderer` (`KeepWeave.swift`, SP-252's study) is the drawing it builds on.
- **2026-11-30 — Q1–Q8 ruled as recommended** (user, 2026-11-30: *"Q1-Q8 as recommended.  proceed."*).
- **2026-11-30 — T-0737 built; the Weave study ⏸ for the user's eye.** Core `keep/KeepWeave.cpp`, `scrivi_keep_weave` {membership, density} →
  paths (loops: lattice rectangles with plain, chamfered or rounded corners; spurs from a loop: terminus, off-screen, bridge), nodes only
  where a spur joins a loop, and a three-wave displacement field (≤ 1.2 %). A 16-cell lattice on a square of the LONGER side, centred,
  so 45° stays 45°. ctest `[weave]` 4 cases (AC-K05 order/repeats, density not works, loops predominate, every run orthogonal or 45°,
  nodes on their paths, motion bound, refusal). App: `KeepWeave` decode, `WeaveRenderer.layout` (the field), crossings AT a node no
  longer cut; the study (`weaveStudy`, `SCRIVI_STUDY`): 3 memberships × 3 densities over the Ground, both themes, a full-size Keep, a
  two-minute time-lapse. ⚠️ **First render, fixed before showing:** an 8-cell lattice let threads run ALONG each other and touch at
  T-junctions with no node (against K20), and rounded turns showed facets. Now a 16-cell lattice, any path that overlaps or touches
  another except at its own node is redrawn, and turns are 16 chords.
- **2026-11-30 — the study ruled: more overlap, then T-0738** (user, 2026-11-30: *"More overlap between loops, then continue with T-0738"*).
  **Overlap:** after the first, a loop is placed (85 %) with one corner inside an existing loop and the opposite corner outside, so their
  sides cross; the clash rule still refuses running along or touching. New ctest: ≥ 70 % of loops cross another (40 memberships).
  **T-0738 built:** `KeepModel` `weave` / `previousWeave` / `weaveDensity` (the iPhone Sparse by default) — made with the Ground on the
  same change and key; `GroundLayer` draws the Weave above the Ground in the same canvas, under the same pauses (still only when both
  Activities are Still, or Rest, or Reduce Motion); a membership change fades the old Weave into the new over 1.2 s; the Awakening's
  part — threads traced from 0.4 s to 1.6 s, nodes blooming 1.6–2.0 s; Settings ▸ Keep ▸ **Weave** (Activity, Density), Restore Keep
  Defaults resets them, Rest moved to its own section and stills both. **Tests:** ctest 927/927 (`[weave]` 5); Mac interop 395/395
  (`groundFollowsMembership` checks the Weave: cancelled drag no change, shelving recomposes, returning the same); iOS 41/41. Seen on
  the iPhone simulator.
- **2026-11-30 — T-0739 built** (user, 2026-11-30: *"continue with T-0739"*). Selection a passing disturbance; a drag holds one under the Folio's centre as it travels, relaxed
  smoothly (0.8 s) on release; each rummage shake another (stronger); a work's growth a pulse. The field bulges threads away from the
  touch within about a Folio's reach, nothing at the touch and nothing far off; a node within reach passes a 0.4 share to the nodes its
  paths join. Monotone envelopes — no rebound, no wobble. The crossing order still comes from the Weave at rest, so a push never flips
  an over-under. It plays at Rest (not ambient motion), never under Reduce Motion; Settings ▸ Keep ▸ Weave **Responsiveness** (Off ·
  Gentle 5 pt · Lively 11 pt), reset by Restore Keep Defaults. **Tests:** Mac interop 398/398 (+3: `weaveAnswersTheHand` — incl.
  Folios never move and Off answers nothing; `weaveTouchNeverRebounds`; `weaveFieldShape`); iOS 41/41; ctest 927/927; check scripts clean.
  ⚠️ Not yet seen with Folios on a live Keep (the simulator's Keep is empty) — the live pass covers it.
- **2026-11-30 — ✅ live passes, Mac, iPad and iPhone** (user, 2026-11-30: *"All steps pass on mac, ipad and iphone."*): all twelve steps. T-0737–T-0739 → ✅ Verified. With [SP-252], EP-061 **AC11** (Ground and Weave) and the Keep Settings half of **AC12** are met. 
- **2026-11-30 — ✅ CLOSED** (user, 2026-11-30: *"Close SP-253.  Run the Audit Check for EP-061."*). T-0737–T-0739 archived to `Tasks/Verified/`.

## Live pass (Mac, iPad, iPhone)

1. Quit and relaunch. The Ground draws itself, then teal threads trace in, then the magenta nodes appear — all within about 2 s.
2. Look where threads cross: one passes over, the other is cut either side with a soft shadow. A node appears only where threads join.
3. Watch for a minute. The Weave sways extremely subtly with the Ground, and rests with it.
4. Click a Folio. Threads near it bulge away briefly, then settle with no bounce.
5. Drag a Folio slowly across the Keep. A small bulge travels under it; release, and it relaxes smoothly.
6. Drag and shake (rummage). Each shake stirs the threads again.
7. Put a work on the Shelf: the Weave fades into a new one. Return it: the same Weave as before.
8. Settings ▸ Keep ▸ Weave: Density Sparse, then Dense — the Weave changes at once. Activity Lively, then Still.
9. Responsiveness Lively, click a Folio: a larger bulge. Off: none.
10. Turn Rest on: all ambient motion stops, but a click still stirs the threads.
11. Restore Keep Defaults: Weave Activity Calm, Density the device's default, Responsiveness Gentle.
12. Reduce Motion on, relaunch: no Awakening, the Weave still, and a click stirs nothing.

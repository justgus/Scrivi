---
sprint: SP-252
epic: EP-061
status: Closed
closed: 2026-11-30
platform: Cross
created: 2026-11-30
---

# SP-252 — `[Cross]` [EP-061] S6a: the Ground, the Awakening, Keep Settings

**Status:** ✅ **CLOSED** 2026-11-30 (user, 2026-11-30: *"Close SP-252"*). Active 2026-11-30 (user, 2026-11-30: *"R2-Q1, R2-Q2 Q10 as recommended.  Begin SP-252"*) — every question ruled; built; ✅ live passes (Mac, iPad, iPhone). Planned 2026-11-30 (user: *"Plan S6"*).
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../../Epics/Epic-EP-061.md) — S6, the Epic's last. Closes **AC11** (Ground and Weave), the
Keep Settings half of **AC12**, and **AC13** (accessibility and motion: rendering stops while hidden, input never waits).
**Carries:** [T-0733] the crossing-fidelity study · [T-0734] the Ground's base (core) · [T-0735] the Ground drawn, alive and
recomposing (app) · [T-0736] Keep Settings and rendering only while seen · [T-0740] the Awakening.
⏩ **[SP-253] (S6b)** carries the Weave: [T-0737] its network · [T-0738] over and under · [T-0739] its response — and the Weave's part
of the Awakening.
**Platforms:** the Mac, iPad and iPhone together. **No visionOS build.**
**Design:** `Inkwyn_Design_Architecture_Specification.md` §3.2 (K19, the Ground), §3.3 (K20, the Weave), VIS-01–VIS-04, S04;
Acceptance AC-K05–K09, AC-S06–S08; Tunables TU-03–TU-07; Decision Register K20 (*"crossing visual studies failed fidelity"*), O-02;
Epic **Q5** (*Ground and Weave last, after a crossing-fidelity study the user rules on*).

**Size:** XL — two new generators (core), two layered animated renderers, a settings section. ⚠️ Q1 recommends splitting it.

## What reading the spec and the code found (2026-11-30)

- **Nothing of either exists.** The Keep's surface today is a plain background behind the Folios and the Shelf.
- **The spec is precise about WHAT, and says the look is unproven.** Ground (K19): flat, inscribed circles, rings, arcs, orbits,
  radial marks — seeded by the membership of the Folios on the Keep (never the Shelf), the same base for the same membership whatever
  the order or positions (AC-K05), recomposing smoothly when membership changes, drifting / rotating / breathing within a tether, with
  rest. Weave (K20): ELEVATED teal threads with magenta junction nodes, mostly closed loops, Celtic over-under crossings — the lower
  thread continuous but visually interrupted by the upper, which casts a LOCAL shadow on it — stable crossing order while it moves.
  ⚠️ **The Decision Register records that every earlier crossing study FAILED fidelity**; AC-K08 requires the writer's visual sign-off.
- **Neither is semantic.** No Ground circle or Weave path stands for a work (VIS-04, K19.3: *"no one-circle-per-work mapping"*); neither
  ever moves a Folio; neither intercepts a tap or a click.
- **The seed machinery is ready** (`keep/Seed.hpp`: one DOMAIN per use, integer-only), as for the Folio and its artwork.
- **AC12's startup half already exists** (SP-246: Settings ▸ General ▸ Resume / Previous destination / Always the Keep). The Keep
  section (SP-250) holds only the Glyph Style.
- **The Epic's S6 row also names the Folio Birth ceremony (O-04)** — but Q-E2 ruled *no interim animation* and O-04 has no design (Q10).

## Questions to rule

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | Two. **SP-252 (S6a): the crossing study, the Ground, Keep Settings, rendering only while seen** (T-0733–T-0736). **SP-253 (S6b): the Weave** (T-0737–T-0739), built to the crossing you sign off. The study runs FIRST in SP-252, so your ruling is ready by the time the Weave is built. |
| **Q2** | **Who computes what.** | The **core** makes each deterministic BASE (`scrivi_keep_ground`, later `scrivi_keep_weave`: the membership's sorted project IDs → primitives / paths, each with its motion phases and ranges) — so Linux draws the same Ground. The **app** animates it per frame (drift, rotation, breathing are functions of time from those phases). No per-frame state is ever stored (K19.3, K20). |
| **Q3** | **The Ground's look.** | Fine inscribed lines in a low-contrast ink (parchment: a soft sepia; dark: a muted pale green), no fill: circles, interrupted and segmented rings, eccentric rings, arcs, satellite rings, small orbits with a bead, radial marks. ⛔ No evenly ticked ring and no crosshair (K19.4: *never a clock or a reticle*). Broad weighted sizes; ~12–20 primitives at Balanced. **A render study for your eye** before it is wired in, as for the glyphs. |
| **Q4** | **Membership changes (admit, shelve, return, remove).** | The old base turns into the new over ~1.2 s: primitives that persist (matched by their seed position) glide to their new radius and place; new ones grow from nothing; departing ones fade. A cancelled Shelf drag changes nothing (AC-K06). Reduce Motion: the new base simply appears. |
| **Q5** | **Ambient motion and rest.** | Slow: each primitive drifts within a small tether (≤ 3 % of the Keep) over minutes, articulated rings rotate at their own rates, radii breathe ±2 %; every few minutes it RESTS (all still) for 20–40 s. **Rest** in Settings stops it entirely; Reduce Motion stops it too. Folios never move with it. |
| **Q6** | **An empty Keep.** | Its own seed ("the empty Keep"): more elaborate and more prominent (K19.6), still no tutorial and no fabricated work; the first admission recomposes from it smoothly. |
| **Q7** | **The crossing-fidelity study (T-0733).** | Rendered by the APP's own drawing (so what you sign off is what ships): one short Weave section with ~6 crossings, in **six variants** — gap width (narrow / wide) × shadow (none / soft-short / soft-long) — each in light and dark, at 1× and at 3× (to judge the joins). Still images AND a 5-second loop of the threads moving, to judge that the over-under never flickers. You pick one (or ask for a round). The Weave is built to it. |
| **Q8** | **Keep Settings (AC12).** | Inkwyn Settings ▸ Keep: **Ground** — Activity (Still · Calm · Lively), Prominence (Faint · Normal · Strong), Complexity (Simple · Balanced · Rich); **Weave** (added in S6b) — Activity, Responsiveness, Density; **Rest** (pause all ambient motion); **Shelf** — On the Left / Right; **Artwork** — Glyph Style; and **Restore Keep Defaults**, which resets only this section — never artwork, arrangement or History (AC-S07). |
| **Q9** | **Cost and hidden windows (AC13, S04).** | The Ground draws in one `Canvas` under a `TimelineView` at a low rate (~20 fps — its motion is slow), paused when the window or app is not active, when another destination is showing, under Rest and under Reduce Motion. It never intercepts input (`allowsHitTesting(false)`); the exposed-Ground context menu keeps working. |
| **Q10** | **The Folio Birth ceremony (O-04).** | **Not in S6.** Q-E2 ruled no interim animation, and O-04 has no design; it needs one before anything is built. Recommend: record it as an open item for after the Hall/Arcade/Trunk Epics, and close EP-061 without it. |
| **Q11** | **The iPhone.** | The same Ground and Weave at the phone's scale, one complexity step simpler by default (Balanced → Simple) — a default, not a ceiling; the setting overrides it. |

## Rulings, round 1 (user, 2026-11-30: *"Q1-Q11 as recommended, excluding Q10.  I need to know exactly what you mean by stand in animation.  I do want animation as the view loads.  That is explicitly specified in the Awakening\"."*)

- **Q1–Q9, Q11 — as recommended.** S6 splits: this Sprint (S6a) and [SP-253] (S6b, the Weave). The core makes the bases, the app
  animates them; the Ground's look comes to a render study first; ~1.2 s recomposition; slow motion with rest; the empty Keep its
  own base; the crossing study in six variants, still and moving; Keep Settings with Restore Keep Defaults; ~20 fps, paused when not
  seen; the iPhone one step simpler by default.
- **Q10 — NOT as recommended; held.** The user asked what "stand-in animation" meant, and wants animation as the view loads — *"That is
  explicitly specified in the Awakening"*.
- ⚠️ **What Q10 conflated, and what the plan missed.** Two different things: **Birth** — the choreography for a WHOLLY NEW Folio
  (Begin a Story), *"Weave-to-Folio"*, its exact form still P (spec §3.1; Decision Register K01–K18: *"Exact wholly new Folio Birth
  animation P"*); Q-E2 ruled out an interim version of THAT. And the **Awakening** — SPECIFIED: *"The full initial Awakening establishes a
  surface; later visits restore its arrangement and emphasize changes"* (§3.1); *"Initial Awakening is a brief self-drawing of the
  surface"* (Rev 0.3 §37, carried); *"first presentation full appropriate Awakening, later return reconciles changes … Input never
  blocked"* (S04); AC-S02. **The plan left the Awakening out — a planning gap, not a ruling.** → [T-0740], here.

## Questions, round 2

| # | Question | Recommendation |
|---|---|---|
| **R2-Q1** | **When the Awakening plays.** | At the Keep's FIRST presentation in each launch of the app (and after a long absence, if you want — see R2-Q2's note). Coming back to the Keep from another destination or from a manuscript window is ordinary navigation: quiet, with what changed emphasised — a Folio grown while you wrote shows its growth (already built, SP-247). |
| **R2-Q2** | **What it looks like.** | About 2 s, never blocking: the Ground's lines **draw themselves** (each circle or arc sweeping round from its start, staggered from the centre out); the Folios **arrive** — each fading up and settling from slightly smaller to its place and scale, staggered; in S6b the Weave's threads draw along their paths and the junctions bloom last. A click, a drag or a key works at once and simply ends the Awakening there. Reduce Motion: the finished Keep at once. |
| **Q10** | **Birth (a wholly new Folio).** | Still recommended out of S6, but as a QUESTION FOR YOU, not a ruling of mine: Q-E2 ruled out an interim Birth, and the spec leaves its form provisional (*"Weave-to-Folio"*). Either **(a)** design it with you now — it would belong in S6b, after the Weave exists, since it starts from the Weave — or **(b)** leave it open past EP-061. Until it exists a new Folio, like any work, arrives with the Awakening's arrival when the Keep is next presented, and otherwise appears where it is admitted. |

## Rulings, round 2 (user, 2026-11-30: *"R2-Q1, R2-Q2 Q10 as recommended.  Begin SP-252"*)

- **R2-Q1 — as recommended:** the Awakening plays at the Keep's first presentation in each launch; coming back from another
  destination or a manuscript window is quiet, with changes emphasised.
- **R2-Q2 — as recommended:** ~2 s, never blocking — the Ground's lines draw themselves from the centre out, the Folios arrive (fade up,
  settle from slightly smaller), the Weave's threads join in S6b; any click, drag or key ends it there; Reduce Motion: the finished Keep.
- **Q10 — (b):** Birth stays open past EP-061; until it exists a new Folio arrives with the next Awakening, otherwise appears where it
  is admitted.

## Build order (once ruled)

0. **T-0733 the crossing study** — first, so your ruling is ready for S6b. ⏸ your sign-off.
1. **T-0734 the Ground's base (core)** — `scrivi_keep_ground` {membership, complexity} → primitives with phases; ctest: same
   membership in another order and other positions → the same base (AC-K05); empty → its own; Shelf members excluded.
2. **The Ground study** — 3 memberships × 3 complexities, both themes, at real size. ⏸ your eye.
3. **T-0735 the Ground drawn (app)** — under the Folios; ambient motion and rest; recomposition on membership change.
4. **T-0736 Keep Settings and rendering only while seen** — the section, Restore Keep Defaults; the pauses of Q9.
5. **T-0740 the Awakening** — the Ground drawing itself and the Folios arriving (R2-Q1, R2-Q2).
6. (S6b, [SP-253]) **T-0737–T-0739 the Weave** — to the signed-off crossing; its threads join the Awakening.

## Acceptance criteria

- [x] **AC1 (T-0733):** the crossing study, signed off by the user (AC-K08's *"writer visual sign-off required"*).
- [x] **AC2 (T-0734):** the same membership gives the same Ground whatever the order or positions; the Shelf is not membership;
      the empty Keep has its own base (AC-K05, AC-K06) — boundary-tested through `scrivi_*`.
- [x] **AC3 (T-0735):** circular integrity on any window shape; bounded drift, rotation and breathing with rest; a membership change
      recomposes smoothly; a cancelled transfer changes nothing (AC-K06, AC-K07).
- [x] **AC4 (T-0736):** Keep Settings with Restore Keep Defaults (AC-S06, AC-S07); nothing drawn while hidden, at rest or under
      Reduce Motion; no input waits (AC-S04, AC13).
- [x] **AC5 (T-0740):** the Awakening at first presentation — the Ground draws itself, the Folios arrive; later visits quiet with
      changes emphasised; input never waits; Reduce Motion shows the finished Keep (AC-S02, S04).

## Progress log

- **2026-11-30 — planned** (user, 2026-11-30: *"Plan S6"*). T-0733–T-0739 filed; Q1–Q11 to rule.
- **2026-11-30 — round 1 ruled** (user, 2026-11-30: *"Q1-Q11 as recommended, excluding Q10.  I need to know exactly what you mean by stand in animation.  I do want animation as the view loads.  That is explicitly specified in the Awakening\"."*): Q1–Q9, Q11 as recommended; Q10 held. The Awakening was missing from the plan → [T-0740]; R2-Q1, R2-Q2 raised; [SP-253] created (Q1) with T-0737–T-0739.
- **2026-11-30 — 🟡 ACTIVE** (user, 2026-11-30: *"R2-Q1, R2-Q2 Q10 as recommended.  Begin SP-252"*). R2-Q1, R2-Q2, Q10 (b) ruled.
- **2026-11-30 — step 0, the crossing study (T-0733), ⏸ for sign-off.** `Inkwyn/Views/KeepWeave.swift` — `WeaveRenderer`, the renderer
  S6b ships: crossings found geometrically, alternated along each thread (the Celtic rule); the lower thread CUT by the upper's stroke
  widened by the gap; the upper's local shadow drawn on the lower only, never in the cut; the Weave's soft shadow on the Ground; junction
  nodes only where paths join. The study (`crossingStudy`, runs only with `SCRIVI_STUDY`): six variants (narrow / wide gap × none /
  short / long soft shadow), light and dark, 1× and a 3× close-up, plus a 5-second moving loop of each theme.
  ⚠️ **What the study found, and fixed:** (1) the order was recomputed every frame and **flipped in 13 of 50 frames** — a crossing
  sliding past a loop's start re-parities a loop with an odd count. Now the order is decided ONCE, at rest, and every moving crossing
  inherits it. (2) Inheriting from the NEAREST crossing at rest swapped partners when two crossings 8 pt apart moved 5 pt; it is now
  their SEQUENCE along the thread (rotated on a loop). 0 of 50 frames change. Permanent test: `weaveOrderHolds` (ten crossings, 50
  frames). (3) Also: T-0716's "no two on one line" check was too strict for a layout seeded from new project IDs each run — it
  failed now and then (likely SP-250's uncaught failure); it now checks "not in rows". Mac interop 389/389.
- **2026-11-30 — the crossing signed off** (user, 2026-11-30: *"narrow gap, long soft shadow."*): **variant 3 — narrow gap (1.2 pt), long soft shadow (offset 2.8, blur 2.2, 32 %)** — now `WeaveStyle`'s defaults. AC1 met (T-0733).
- **2026-11-30 — T-0734 built; the Ground study ⏸ for the user's eye.** Core `keep/KeepGround.cpp`, `scrivi_keep_ground` {membership,
  complexity} → primitives back to front (circle, segmented, interrupted, eccentric, arc, satellite, orbit, radial — radial only on
  larger rings, 3–7 marks at irregular angles) with drift ≤ 3 %, rotation, breathing; near-neighbour links by index; the empty Keep its
  own base, 8 more primitives. ctest `[ground]` 4 cases (AC-K05 order/repeats, empty, counts, bounds/tether/no dial, refusal).
  App: `KeepGround.swift` (`GroundRenderer`, `GroundStyle` prominence × theme) — the drawing the Keep will use; the study
  (`groundStudy`, `SCRIVI_STUDY`): 3 memberships × 3 complexities, light and dark, and a two-minute time-lapse. First render: orbit
  beads read as planets (capped at 0.3–0.7 % of the side) and links crossed the whole surface (now near neighbours, ≤ 0.3).
- **2026-11-30 — the Ground study, round 2** (user, 2026-11-30: *"The lines seem a little dim.  I would say stronger.  The Balanced
  option seems right.  The Motion.  This is exaggerated for illutration purposes right?  I was hoping for an extremely subtle default
  motion.  But the direction of the motion seems right.  In the original studies, the rings also included "inner arc segments" that
  would rotate as well.  Are we keeping those or have they been lost?"*). **Prominence** raised a step (Normal 0.34; Faint 0.22,
  Strong 0.48). **Balanced** confirmed as the default. **Motion** (the GIF was a 24× time-lapse) made extremely subtle at the default:
  drift ≤ 1.2 %, breathing ≤ 0.8 %, turning ≤ 0.01 rad/s; the Activity setting scales it (Still 0 · Calm 1 · Lively 2.5).
  **Inner arc segments — they had been lost** (the Rev 0.3 *living-geometry-lab* ring: a dashed concentric ring just inside, long and
  short arcs, turning with it); restored as `innerArcs` on ~60 % of rings, which then turn. ctest `[ground]` 5 cases.
- **2026-11-30 — the Ground signed off with its outer marks; T-0735 built** (user, 2026-11-30: *"yes, restore the ticks and outer arc, then continue with T-0735"*). **Restored** (core): `ticks` — a short run of 5–9
  radial marks over ≤ 1.3 rad just outside ~40 % of larger rings (never round a whole ring) — and `outerArc`, a short arc further out;
  both turn with the ring. **T-0735** (app): `KeepModel` `ground` / `previousGround` / `refreshGround()` — the presented works only,
  sorted (the Shelf never), complexity from Settings (the iPhone Simple by default); `GroundLayer` under the Folios and the Shelf,
  the whole window, `TimelineView` at 20 fps, paused when inactive, at Rest, Activity Still or Reduce Motion — except while it
  recomposes; `GroundRenderer.draw(from:to:)` — a shape of the same kind at the same place glides, others fade (the new growing in),
  1.2 s eased; `GroundClock` — real time, still for 30 s in every 240 s (Q5). **Tests:** ctest 922/922 (`[ground]` 6 cases); Mac interop
  392/392 (`groundFollowsMembership` — AC-K05/K06: a cancelled Shelf drag no change, shelving recomposes, returning gives the same
  Ground; `groundClockRests`); iOS 41/41; check scripts clean. Seen live on the iPhone simulator (the empty Keep, moving).
- **2026-11-30 — T-0736 and T-0740 built** (user, 2026-11-30: *"continue with T-0736 and T-0740"*). Keep Settings with Restore Keep Defaults; the Mac window's occlusion pauses the
  Ground; the Awakening (Ground traced centre-out, Folios arriving, ends on input or at 2 s, never under Reduce Motion). **Tests:**
  ctest 922/922; Mac interop 394/394 (+2: `awakening`, `awakeningEndsAndReduceMotion`); iOS 41/41; check scripts clean.
- **2026-11-30 — ✅ live passes, Mac, iPad and iPhone** (user, 2026-11-30: *"All steps pass on mac, ipad and iphone."*): all eleven steps and the Mac-only minimize check. T-0733–T-0736, T-0740 → ✅ Verified; AC1–AC5 met. 
- **2026-11-30 — ✅ CLOSED** (user, 2026-11-30: *"Close SP-252"*). T-0733–T-0736, T-0740 archived to `Tasks/Verified/`. The Weave continues in [SP-253].

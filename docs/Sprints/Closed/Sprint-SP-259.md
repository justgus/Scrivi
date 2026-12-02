---
sprint: SP-259
epic: EP-066
status: Closed
platform: Linux
created: 2026-12-02
---

# SP-259 — `[Linux]` [EP-066] S5b: the Weave, and its crossing order in the core

**Status:** ✅ **CLOSED** 2026-12-02 (user, 2026-12-02: *"Close SP-259"*) — T-0762–T-0765 ✅ Verified; the live pass ✅ on `scrivi-vm`, light and Dark Mode, and the Mac (user, 2026-12-02: *"Live pass done"*); ctest 940/940 on `scrivi-vm`. ✅ CI ✅ green on `0f0d352` (runs 46990773445 Linux App, 46990773496 ScriviCore, 46990773530 Apple) (recorded at EP-066's Audit Check, F2). The study passed (user, 2026-12-02: *"Study passes, continue"*). Planned 2026-12-02 (user: *"Plan S5b"*); Q1–Q10 ruled as recommended (user, 2026-12-02: *"As recommended"*).
**Epic:** [EP-066] → [`../Epics/Epic-EP-066.md`](../../Epics/Closed/Epic-EP-066.md) — S5b, the last of six (Epic Q9 as amended by [SP-258] Q1).
Closes the Weave half of **L11**, and with it **L11**; adds the Weave to **L12** (Settings) and **L13** (Reduce Motion, nothing drawn
while unseen). Feeds L14. ⚠️ After this Sprint every EP-066 criterion has its Sprint: the Epic's Audit Check comes next.
**Carries:** [T-0762] `scrivi_keep_weave_crossings`, and the Mac adopting it · [T-0763] the Weave drawn on Linux: the study, motion,
recomposition, the Awakening · [T-0764] the Weave answers the hand · [T-0765] Settings ▸ Keep ▸ Weave.
**Reference:** the closed Apple Sprints [SP-252] (Q7: the crossing study, the signed-off look) and [SP-253] (Q1–Q8), as built:
`Inkwyn/Views/KeepWeave.swift` (the renderer, the crossing order, the hand's field), `Inkwyn/App/KeepModel.swift` (the Weave's
model, `WeaveTouch`), `Inkwyn/Views/KeepGround.swift` (the drawing loop), `Inkwyn/Views/KeepArtwork.swift` (Settings ▸ Keep ▸ Weave).
**Size:** L — the one core change of S5 (Epic Q2), its adoption on the Mac, and the Weave on Linux.

---

## What reading the code found (2026-12-02)

- **The core describes the network; the platform orders its crossings.** `scrivi_keep_weave {membership, density}` (bound on Linux
  since S1, `ScriviBridge::keepWeave`) returns paths (points, closed), nodes (where paths JOIN, never a crossing) and a motion field
  (sine terms) — its own seed, the same membership giving the same Weave. "The caller finds crossings": the Mac does, in
  `WeaveRenderer.crossings` (≈ 75 lines of Swift).
- **The crossing order is logic, not drawing** — and it is what the user signed off (K20, SP-252 Q7). Along each thread crossings
  alternate over and under, threads taken in turn, an earlier thread's choice kept. ⚠️ It is decided ONCE on the Weave at rest; a
  moving crossing inherits the order of the rest crossing it came from, matched by its SEQUENCE along the lower-numbered thread
  (rotated on a loop, the rotation that moves them least) — not by nearness. The study found recomputing per frame flipped 13 of 50
  frames, and nearness swapped two crossings 8 pt apart. A crossing with no counterpart is ordered afresh. A crossing AT a node is
  a join and is dropped (the Mac does this in `draw`, after ordering). This is the piece Epic Q2 moves into the core, so the
  over-under does not exist twice.
- **The Mac computes it every frame**: `crossings(rest)` and `crossings(now, base: rest)`, at up to 20 fps — pure geometry, a few
  hundred segments at Normal.
- **The drawing** (`WeaveRenderer.draw`): (1) the whole Weave's soft shadow on the Ground (offset 1.2, blurred, 0.18); (2) each
  thread, 3 pt, round caps, CUT where it passes under (a clip of the upper's stroke widened by the 1.2 pt gap, near the crossing
  only); (3) the upper's long soft shadow on the lower only (offset 2.8 × 1.3, blur 2.2, 0.32), never in the cut; (4) magenta
  nodes, r 4, a 0.75 hairline. Teal and magenta per theme. ⚠️ Two of these are BLURS — `QPainter` has no blur filter.
- **Placement and motion** (`layout`): x, y are fractions of a square on the surface's LONGER side, centred; each point moved by
  the field's sine terms × Activity (Still 0 · Calm 1 · Lively 2.5, the Ground's scale), on the Ground's clock and rest. Points at
  one place move together, so a node stays joined.
- **Recomposition**: with the Ground's, over 1.2 s, the old Weave fading out as the new fades in (SP-253 Q5: topology changes only
  with membership). **The Awakening** (R2-Q2): threads trace from 0.4 s to 1.6 s; nodes bloom from 1.6 s to 2 s.
- **The hand** (T-0739, SP-253 Q6): `WeaveTouch` — a passing touch rises in 0.12 s, decays, gone by 1.6 s; a held one (a drag)
  travels with the Folio and relaxes over 0.8 s on release; never springs back. Selection stirs (1), a drag holds (1), each rummage
  shake stirs (1.4), a Folio's growth stirs (0.8). The push is a smooth field away from each touch, peaking near 0.7 of the reach
  (a Folio's width), with a 0.4 share carried to nodes joined by a path. Responsiveness Off 0 · Gentle 5 pt · Lively 11 pt. Not
  ambient: it shows at Rest; Reduce Motion and Off show none. It never moves a Folio or takes a click.
- **Settings ▸ Keep ▸ Weave** on the Mac: Activity (Still · Calm · Lively), Density (Sparse · Normal · Dense; the iPhone one step
  sparser by default), Responsiveness (Off · Gentle · Lively); Rest's caption names the Weave; Restore Keep Defaults resets them.
- **Linux today**: `KeepSurface` draws the Ground (S5a); its frame gate, Reduce Motion, the Awakening and the recomposition clock are
  there to extend. `keepWeave` is bound and smoke-tested, never drawn.

## Questions — ✅ ruled 2026-12-02, all as recommended

| # | Question | Recommendation |
|---|----------|----------------|
| **Q1** | **The endpoint's contract.** | **`scrivi_keep_weave_crossings {threads: [{points: [x,y,…], closed}], nodes: [[x,y],…], base?: [crossing…]}` → `{crossings: [{x, y, upper, lower, upperDirection: [dx,dy], lowerDirection: [dx,dy], along}]}`** — pure, no I/O, additive. Geometry in, in any unit (the caller's points). Without `base` it is the order at rest; with it, the sequence-kept order. Crossings at a node (< 1 unit) are dropped AFTER ordering, as the Mac does — so that rule is the core's too. A straight port of the Swift, the study's two findings as named tests. |
| **Q2** | **Calling it per frame.** | **Synchronously on the UI thread, the rest crossings cached per (Weave, surface size) — one call per frame.** It is pure and small; an off-thread round trip would trail the frame it belongs to. ✅ A budget in the ACs: ≤ 2 ms per call at Dense on `scrivi-vm` (Debug), measured; if it misses, the JSON is the cost and we look again before building on it. |
| **Q3** | **The Mac adopts it in this Sprint** (Epic Q2). | **Yes: `WeaveRenderer.crossings` becomes a call through `ScriviEngine`, and its Swift body (`crossings`, `cost`, `position`, `intersect`, `segments` where unused) is deleted.** First, a gated interop test proves the core equals the Swift on the study's frames (every crossing, its order, 50 moving frames, both findings); then the Swift goes. The Mac's look is unchanged — the same order, now from one place. |
| **Q4** | **A render study first** (as S5a's Q2). | **Yes — the Weave over the Ground, Mac and Linux side by side:** the empty Keep, three works, eight works × Sparse · Normal · Dense × light and dark, at t = 0 and t = 100 s, plus a zoomed crossing sheet. ⏸ Your eye before T-0764. |
| **Q5** | **The two blurs on Linux** (`QPainter` has none). | **Stacked strokes, not a blur:** each shadow drawn as 3 strokes of rising width and falling opacity, summing to the Mac's strength — cheap at 20 fps and resolution-free. A real blur (an offscreen image, blurred each frame) is the fallback if the study shows a difference you can see. |
| **Q6** | **The hand on Linux.** | **As the Mac, constants named alike:** `WeaveTouch`'s envelope, the field, the 0.4 share along joined paths; select, drag (held, travelling, relaxed on release), rummage shake, growth. Reach a Folio's width. It shows at Rest and wakes the frame gate until settled; Reduce Motion or Off: none. |
| **Q7** | **Settings ▸ Keep ▸ Weave.** | A **Weave** group in the Keep tab, between Ground and Motion: Activity (Still · Calm · Lively), Density (Sparse · Normal · **Dense**; default Normal — Linux has no phone), Responsiveness (Off · Gentle · Lively); Rest's caption names the Weave. Keys `weaveActivity`, `weaveDensity`, `weaveResponsiveness` in `keep-preferences.json`; Restore Keep Defaults clears them. A Density change asks the core again. |
| **Q8** | **Recomposition and the Awakening.** | **As the Mac:** on the Ground's change, over its 1.2 s, the old Weave fades out as the new fades in (even at Rest); Reduce Motion: at once. In the Awakening, threads trace 0.4–1.6 s and nodes bloom 1.6–2 s; a key or click ends it, as now. |
| **Q9** | **The frame gate.** | **Extended, not rebuilt:** it also runs while the Weave moves (Weave Activity > Still, not resting, not Reduce Motion) or a touch has not settled. Still nothing drawn while unseen. |
| **Q10** | **Tests.** | **Core:** the Celtic alternation; at rest twice, the same; 50 moving frames, no flip; the 8-pt pair keeps partners; a crossing at a node dropped; a new crossing ordered afresh; bad input refused. **Bridge:** the endpoint reached (`keep_bridge_smoke`) and counted in the ABI parity. **Mac:** the gated core-vs-Swift test, then the suite. **`keep_smoke` §12:** the Weave is the core's and drawn; Density asks again; a drag stirs it and it settles; Off and Reduce Motion stir nothing; Weave Still with Ground Still gives no frames; a stir at Rest gives frames until settled; the Awakening's thread and bloom windows; Restore Keep Defaults clears the Weave keys. Mutations: the gate ignoring a touch; a touch ignoring Reduce Motion; the order recomputed per frame (the 50-frame test fails). |

## Acceptance criteria

- [ ] **AC1** — [T-0762] `scrivi_keep_weave_crossings` in the core as Q1, its tests as Q10, bound on Linux and counted; ≤ 2 ms per call
      at Dense on `scrivi-vm` (Q2).
- [ ] **AC2** — [T-0762] the Mac takes its crossings from the core; the gated test shows the core equals the old Swift on the study's
      frames; the Swift order deleted; the Mac interop suite green; the Mac's Weave looks as before.
- [ ] **AC3** — [T-0763] the render study, ruled by your eye before T-0764 (Q4, Q5). The Weave drawn over the Ground and under the
      Folios, matching the Mac's for the same membership and density; it never takes input.
- [ ] **AC4** — [T-0763] it moves on the Ground's clock and rests with it, its crossings never flipping; recomposes with the Ground; its
      part of the Awakening (Q8).
- [ ] **AC5** — [T-0764] it answers selection, a drag, a rummage and growth as Q6, at Rest too; Off and Reduce Motion: none.
- [ ] **AC6** — [T-0765] Settings ▸ Keep ▸ Weave as Q7, each shown at once and remembered; Restore Keep Defaults clears them.
- [ ] **AC7** — no frame while unseen or nothing moves (Q9); ctest green; `keep_smoke` §12; a live pass on `scrivi-vm` in light and
      Dark Mode, and a look at the Mac's Weave; CI green (Linux and Apple).

## Build order (once ruled)

0. **[T-0762]** the endpoint and its core tests; `ScriviBridge::keepWeaveCrossings`; the timing.
1. **[T-0762]** the Mac: the gated parity test, then adopt and delete; the interop suite.
2. **[T-0763] the study** (Q4): `KeepWeave.{hpp,cpp}` (placement, motion, drawing with stacked-stroke shadows); `artwork_study … weave`;
   the Mac's study writing files; the sheets. ⏸ Your eye.
3. **[T-0763]** the Weave in `KeepSurface`: motion, recomposition, the Awakening; the gate.
4. **[T-0764]** the hand.
5. **[T-0765]** the Weave group.
6. `keep_smoke` §12; renders at real size in both appearances before the live pass.

## Progress log

- **2026-12-02** — planned (user, 2026-12-02: *"Plan S5b"*). Q1–Q10 to rule.
- **2026-12-02** — Q1–Q10 ruled as recommended (user, 2026-12-02: *"As recommended"*). ⏸ Q4: the render study pauses for your eye before T-0764.
- **2026-12-02** — 🟡 activated (user, 2026-12-02: *"Implement SP-259"*); T-0762 first.
- **2026-12-02** — **[T-0762] the endpoint built** (step 0). `scrivi::keep::weaveCrossings` in `ScriviCore/src/keep/KeepWeave.{hpp,cpp}`
  (a straight port of the Mac's `WeaveRenderer.crossings`), `scrivi_keep_weave_crossings` in `scrivi.h` / `scrivi_c_api.cpp`.
  ⚠️ Q1's `nodes` is FLAT (`[x0, y0, …]`), like the points. **Tests** (`ArtworkCApiTests.cpp`, `[keep][weave]`): the Celtic
  alternation; a moving crossing keeps its base's order by sequence, not nearness (the study's 8-pt swap); a pair with no
  counterparts ordered afresh; a crossing at a node dropped; the same input, the same answer; 50 moving frames of two real Weaves
  (`w12` Normal, `w6` Dense — 99 and 170 pattern flips ordered afresh) never flip with the base; malformed input refused. 11/11 on
  `scrivi-vm`. Mutation: the base ignored → both order tests fail. **Q2's budget:** 0.39 ms a call through the C ABI at Dense (the
  hidden `[.timing]` test), 0.62 ms through `ScriviBridge` — inside 2 ms. Bound: `ScriviBridge::keepWeaveCrossings`;
  `keep_bridge_smoke` passes. ⚠️ No endpoint count is kept anywhere automated (the ABI audit is a dated snapshot): nothing to bump.
  Mac: `ScriviEngine.keepWeaveCrossings` (static — called per frame).
- **2026-12-02** — **[T-0762] the Mac adopts it** (step 1). The gated `weaveCrossingParity()` first FAILED in 133 of 765 frames:
  crossings ON a thread's vertex (the lattice makes them common) counted by one side and not the other — Clang on ARM fuses
  `a*b+c` into one FMA and Swift does not, so the last bit differed. ✅ `ScriviCore/CMakeLists.txt` compiles `KeepWeave.cpp` with
  `-ffp-contract=off` (not MSVC), so every platform finds the same crossings (GCC on ARM fuses by default too). Then **765 frames,
  10,995 crossings, every one equal** — the study's three memberships × three densities plus two that flip often, at rest and 50
  frames at Lively, each from its rest. `WeaveRenderer.crossings` now calls the core (and takes `nodes`, so the join rule is the
  core's); its Swift order and geometry deleted; the parity test removed with it (it would compare the core with itself). The Mac
  interop suite: **403 tests in 47 suites passed**.
- **2026-12-02** — **[T-0763] the render study, ⏸ your eye** (step 2). `platforms/linux/src/KeepWeave.{hpp,cpp}` — the Mac's
  `layout`, `draw`, `field`, `propagated`; `artwork_study … weave`; the Mac's gated `weaveParity()`. ⚠️ **Q5 as built differs:**
  translucent stacked strokes for the Weave's shadow on the Ground took 18 ms of a 1600 × 1000 frame — it is drawn opaque at half
  size and laid over scaled up (the scaling is the blur). The threads, their cuts (the Mac's even-odd mask), the upper's short
  local shadow (still stacked strokes) and the nodes go into one layer, laid over whole — so a recomposition's fade is the layer's,
  as the Mac's. **5.4 ms a frame** at Dense, 1600 × 1000 (Debug, `scrivi-vm`). **Difference** (36 pairs, the Mac's study backdrop,
  Balanced Ground beneath): mean |Δ| **0.43 / 255**; off by more than 8 levels 1.9 %, by more than 32 **0.006 %**; worst pixel 77
  (the Ground alone was 0.195 — the rest is the shadow's softness). ⚠️ Seen in the study, on BOTH platforms: where three threads
  cross at one point, each is cut by the others and the centre shows pale — the Mac's look, matched, not fixed here.
- **2026-12-02** — the study passed (user, 2026-12-02: *"Study passes, continue"*). **[T-0763]–[T-0765] built → all four 🟠.**
  - **[T-0763] the Weave in the Keep** (`KeepModel`, `KeepSurface`): `refreshGround()` asks the core for the Ground AND the Weave
    (at `weaveDensity`) on the same change, one worker trip; a change keeps the old Weave and fades it out as the new fades in
    over the Ground's 1.2 s (`previousWeave()`), even at Rest; at once under Reduce Motion. Drawn after the Ground, before the
    Folios; never takes input. Its crossings at rest are kept per Weave and size (`KeepSurface::weaveBase`), so a frame asks the
    core once. `weaveActivity()`: 0 at Rest or under Reduce Motion, else Still 0 · Calm 1 · Lively 2.5. The Awakening: threads
    trace 0.4–1.6 s (`kWeaveDrawStartMs`), nodes bloom 1.6–2 s. The frame gate: also while the Weave moves or a touch has not
    settled — so §11's "Activity Still: no frames" now stills the Weave too (the Mac: still only when both are).
  - **[T-0764] the hand:** `KeepModel::WeaveTouch` (the Mac's envelope: rise 0.12 s, gone by 1.6 s; held, then relaxed over 0.8 s,
    no rebound); `stirWeave` on a selection (1), each rummage shake (1.4), growth (0.8); `holdWeave` under a dragged Folio as it
    travels, `releaseWeave` on the drop. Responsiveness Off 0 · Gentle 5 · Lively 11 px; reach a Folio's width; a 0.4 share at
    nodes joined by a path. Shows at Rest; none under Reduce Motion or Off.
  - **[T-0765] Settings ▸ Keep ▸ Weave** (`KeepSettings.cpp`): Activity, Density, Responsiveness between Ground and Motion; Rest's
    caption names the Weave; Restore Keep Defaults clears `weaveActivity`, `weaveDensity`, `weaveResponsiveness`; a Density change
    asks the core again.
  - **Tests:** `keep_smoke` §12 — the Weave is the core's (Normal, then Dense); Ground and Weave Still give no frames; Dense kept,
    asked again and drawn at once; the Weave at Calm moves with the Ground Still; a selection stirs it at Rest and it settles, the
    frames stopping; a drag holds a touch and lets it go; Responsiveness Off and Reduce Motion stir nothing; Restore Keep Defaults
    clears the Weave's keys. **Passes on `scrivi-vm`.** Mutations, each failing §12: the gate ignoring a touch (two checks); a
    touch ignoring Reduce Motion (⚠️ only when BOTH of its guards go — `weaveResponds` and the amplitude, as the Mac has both).
    ⚠️ The Awakening's thread and bloom windows are not checked in the smoke (it plays once per launch, at §11's start).
  - **The full ctest on `scrivi-vm`: 940/940 passed** (build clean). ✅ CI ✅ green on `0f0d352` (runs 46990773445 Linux App, 46990773496 ScriviCore, 46990773530 Apple).

- **2026-12-02** — ✅ **the live pass passed** (user, 2026-12-02: *"Live pass done"*). ✅ **Closed** (user, 2026-12-02: *"Close SP-259"*).

## Live pass — `scrivi-vm` — light, then Dark Mode; then the Mac

Pull, build and start Inkwyn from the Desktop icon, as before. Have at least three works on the Keep.

1. **The Weave is there.** Above the faint Ground circles and under the Folios: teal lines in straight and 45° runs, mostly
   closed shapes, with small magenta dots where lines JOIN. Where two teal lines simply cross, one passes over: the one beneath
   has a small gap each side of it and a soft shadow on it. Clicks and drags on Folios work as before — the lines never get in
   the way.
2. **It holds its over-under.** Watch one crossing for half a minute while the lines drift: the same line stays on top.
3. **The Awakening.** Quit Inkwyn and start it again. For about two seconds: the Ground draws in, then the teal lines trace along
   their paths, then the magenta dots grow last. Quit and start again, and press Shift at once: everything jumps to its finished look.
4. **It changes with the works.** Put a Folio on the Shelf: over about a second the old teal pattern fades out as a new one fades
   in. Drag it back onto the Keep: again. Drag a Folio toward the Shelf and back to where it was: the lines do NOT change.
5. **It answers your hand.** Click a Folio: the teal lines near it bulge out a little and ease back within two seconds. Drag a
   Folio slowly: the lines near it give way as it passes and follow it; let go: they ease back, without bouncing. Shake a Folio
   quickly over another (rummage): the lines ripple with each shake.
6. **Settings ▸ Keep ▸ Weave.** Open the Keep's menu → **Inkwyn Settings…** → **Keep**. Move the window so you can see the Keep.
   - **Activity: Still** — the teal lines stop (the Ground still drifts). **Lively** — faster. Back to **Calm**.
   - **Density: Sparse** — fewer teal lines. **Dense** — more. Back to **Normal**.
   - **Responsiveness: Off** — click a Folio: the lines do not move. **Lively** — a bigger bulge. Back to **Gentle**.
7. **Rest.** Tick **Rest**: the Ground and the Weave both stand still. Click a Folio: the lines still bulge and ease back (your
   hand shows even at Rest). Untick it.
8. **Reduce Motion.** Tick **Reduce Motion**: everything stands still; click a Folio — nothing bulges; put one on the Shelf and
   back — the Weave changes at once, without fading. Untick it.
9. **Restore Keep Defaults.** Set the Weave to Lively / Dense / Lively, press **Restore Keep Defaults**: Calm / Normal / Gentle.
10. **Nothing drawn when nothing moves.** Set the Ground's and the Weave's Activity to **Still**. In a Terminal run
    `top -p $(pgrep -f -n scrivi_linux)`: CPU near 0. Click a Folio: it rises for a moment, then falls back to near 0. Press `q`.
    Put both Activities back to **Calm**.
11. **Dark Mode.** Switch Ubuntu to Dark (Settings → Appearance) and repeat steps 1, 5 and 6 (Density only): the teal is lighter,
    the dots pinker, and the Folios still read clearly over them.
12. **The Mac.** Pull, build and run Inkwyn on the Mac (and on the iPad or iPhone if you have it to hand). The Keep's Weave looks
    as it did — the same crossings, the same over-under — now taken from the core.

---
sprint: SP-286
epic: EP-069
status: Closed
platform: Cross
created: 2026-12-14
---

# SP-286 — `[Cross]` [EP-069] S3: the Group presenter — its geometry in the core, the Arcade's carousel, the Linux Hall's band

**Status:** ✅ **CLOSED** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*), after Linux App CI and Apple CI green at `0a4ca2d5` (Linux run 49450567272, both jobs); all 13 live-pass steps ✅ on the Mac, iPad, iPhone and Linux (user, 2026-12-14: *"Live Pass Steps 1-11 pass."*) (user, 2026-12-14: *"Live Pass Steps 12-13 pass."*). Was 🟡 **ACTIVE** 2026-12-14 (user, 2026-12-14: *"Activate and implement"*). Planned 2026-12-14 (user, 2026-12-14: *"Verify and plan S3"*). ✅ **Q1–Q8 ruled as recommended** (user, 2026-12-14: *"As recommended"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S3 of seven (Epic Q9). Closes **LA5**, and LA6's
remainder (Find… turning a carousel to its match); feeds LA15.
**Carries:** [T-0868] the presenter's geometry in the core, the Mac adopting it · [T-0869] the Linux presenter, in the Arcade ·
[T-0870] the Linux Hall's band.
**Reference:** the finished Mac presenter as EP-064 left it (`Inkwyn/Views/GroupPresenter.swift`, all 353 lines;
`Inkwyn/Views/ArcadeView.swift:350–400`; `Inkwyn/Views/HallView.swift:126–160`, `:196–232`, `:250–260`;
`Inkwyn/App/ArcadeModel.swift:210–221`; `Inkwyn/App/HallModel.swift:284–292`), the rulings of [SP-269] (Q2–Q11) and its tuning
(TU-20), and its tests (`Inkwyn/Tests/ScriviInteropTests.swift:11608–11633`).
**Precedent:** [EP-066] Q2 — only what two platforms must agree on moves into the core (`scrivi_keep_weave_crossings`,
`scrivi_keep_rummage`); the drawing is translated.
**Size:** L — one additive core endpoint, a Mac change (macOS, iPadOS and iOS share the presenter), and two Linux hosts.

---

## What reading the code found (2026-12-14, `main` at `c4dc9a2a`)

1. **The Mac's presenter is two parts.** `GroupGeometry` (`GroupPresenter.swift:33–88`) is pure: the width, the overlap's step,
   each cover's place in a line, the share of a cover left showing, the switch to a carousel **with hysteresis** (onset 0.30,
   release 0.38), the ring's radius, a cover's place round the ring (`offset`) and which cover is in front (`front`). The rest
   (`GroupRing`, `:205–262`) draws: the ring seen from above (`slotAngle` π/5, `lift` 0.10, `backScale` 0.55, `backOpacity` 0.40,
   nine covers at most), the blend from line to ring, and the turning gestures.
2. **Epic Q4 moves the geometry into the core**, with the Mac adopting it in this Sprint. It is the part the two platforms must
   agree on: when a Collection becomes a carousel, and which cover is in front, decide what the writer sees and what Find… turns to.
3. **The front is already kept by the core.** `setFeatured` exists in both arrangements (`arcade_arrange`'s, the Hall's);
   the Mac saves a turn when it settles, never on the Undo stack (SP-269 Q7, Q8). **Linux reads and writes none of it yet.**
4. ⚠️ **Linux's overlap is stacked the other way from the Mac's.** SP-284's `ArcadeSurface` (`ArcadeSurface.cpp:367–372`, `:471`)
   draws the later cover over the earlier, so the **last** is whole; the Mac's line puts the **first** in front (`zIndex(-i)`,
   `GroupPresenter.swift:254`). The core's geometry settles it; Linux adopts the Mac's order.
5. **The Linux Arcade is one painted surface; the Linux Hall is a `QListWidget` in icon mode** (SP-276). So the Linux presenter
   cannot be a widget in the Arcade: it is a painter-and-events object a host drives, and the Hall wraps it in a widget for its band.
6. **The Mac's Hall bands an open Group only when its members need more than one row** (`HallView.swift:134–140`); a smaller open
   Group stays as member cells after the Group, as Linux shows today ([SP-281] Q3).
7. **What the carousel changes in the hosts:** a carousel takes a drop after its front only (Mac Q10); a work dropped into a
   carousel comes to the front in the same Undo (`ArcadeModel.swift:218–221`); Find… turns a carousel to its match (`findFront`).

## Questions — ✅ ruled as recommended (user, 2026-12-14: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What moves into the core** (finding 1, 2). | **The decisions, not the drawing**, as [EP-066] Q2: one additive endpoint, `scrivi_group_geometry(inputJson)` — in: each cover's width, the gap, the most width it may use, whether it was a carousel, and the rotation; out: the width, the step (or none), the share showing, carousel or not, each cover's x in a line, the ring's radius, the front's index, and each cover's place round the ring. Onset and release move with it. The ring's drawing tunables stay with each platform's drawing. In `ScriviCore/src/arcade/GroupGeometry.cpp`, pure, with Catch2 tests carrying the Mac's eight expectations. |
| **Q2** | **The Mac's adoption.** | `GroupGeometry` becomes a decode of the endpoint, same fields, same callers; the Mac's interop tests stay and pass unchanged. ⚠️ The ring asks for each cover's place on every frame while it turns; I'd measure that on the Mac first, and **if one call costs more than 1 ms**, the Mac asks once per change and works out the turning frames itself from the core's `offset` rule. That would leave a three-line copy, checked by the same tests. |
| **Q3** | **The Linux presenter's shape** (finding 5). | **`GroupPresenter`, a plain object, not a widget**: it holds one Group's covers, its mode, the blend (0.35 s) and the rotation (a 0.4 s settle); it places each cover, paints in the host's painter through a callback for each cover, and takes the host's mouse, wheel and key events. The Arcade keeps one per arch; the Hall's band is a small widget around one. |
| **Q4** | **Turning** (SP-269 Q6). | As the Mac: drag on the ring, a sideways wheel or trackpad scroll over it, a click on a back cover (the short way round), ← / → when it has focus, snapping to a cover; the front alone has the host's menu, drag and double-click. AT-SPI hears the front as "*n* of *m*" and the back covers not at all. Reduce Motion: every turn and the blend are a cut. |
| **Q5** | **The front kept** (finding 3). | Read `featured` from both arrangements; a turn that settles writes `setFeatured`, **off the Undo stack**, as the Mac. Find…'s match is a front for the Find only, and is not saved (the Mac's `findFront`). |
| **Q6** | **The Arcade's carousel** (finding 4, 7). | The presenter replaces SP-284's overlap. The overlap is stacked as the Mac's, the first cover in front. A carousel arch takes a drop after its front only, and a work dropped into one comes to its front in the same Undo (a `batch` with `setFeatured`). Find… turns a carousel to its match, finishing LA6, and SP-285 Q5's draw-on-top is removed. |
| **Q7** | **The Linux Hall's band** (finding 6). | As the Mac: an open Group whose members need more than one row opens as **one band** the grid's width, through the presenter: a full-width item in the `QListWidget`, so the keyboard and AT-SPI keep working. The front cover reads, drags out and has a member's menu. A smaller open Group stays as it is. |
| **Q8** | **Tests and verification.** | Catch2 for the endpoint; `scrivi_bridge_parity` or `arcade_bridge_smoke` for its binding; the Mac's interop suite; `arcade_smoke` and `hall_smoke` §s for the presenter (the mode switches at the core's thresholds, turning by key, the front kept, a drop into a carousel, Find… turning). A **live pass on the Mac, iPad, iPhone and `scrivi-vm`**, because the Mac's presenter changes underneath. |

## Acceptance criteria

- [x] **AC1** — [T-0868] `scrivi_group_geometry` in the core with Catch2 tests; the Mac uses it (Q1, Q2); the Mac's interop suite green.
- [x] **AC2** — [T-0869] the Linux presenter in the Arcade: line, overlap (the first in front), carousel and back, at the core's
      thresholds; turning as Q4; the front kept as Q5; drops and Find… as Q6 (LA5, LA6's remainder).
- [x] **AC3** — [T-0870] the Linux Hall's band as Q7 (LA5: the same presenter serves the Hall's Groups).
- [x] **AC4** — Q8's tests; ctest green on the Mac and on `scrivi-vm`; a live pass on the Mac, iPad, iPhone and `scrivi-vm`; CI green.

## Progress log

- **2026-12-14** — 🔵 Planned (user, 2026-12-14: *"Verify and plan S3"*). Q1–Q8 to rule.
- **2026-12-14** — ✅ Q1–Q8 ruled as recommended (user, 2026-12-14: *"As recommended"*). Still 🔵 Planning.
- **2026-12-14** — 🟡 Activated (user, 2026-12-14: *"Activate and implement"*). T-0868 first.
- **2026-12-14** — 🟠 **T-0868–T-0870 Implemented - Not Verified.** The core decides (`scrivi_group_geometry`); the Mac reads it
  every frame (**Q2 measured: 21 µs a turning frame of 20 covers**, under the 1 ms line, so no copy is kept); the Linux
  `GroupPresenter` serves the Arcade (T-0869) and the Hall's band (T-0870). Green: `ScriviCoreTests` (1,013), the Mac's interop
  suite, the iOS tests (41 in 10 suites), all 55 Linux smokes on `scrivi-vm` (`arcade_smoke` §14, `hall_smoke` §14), the guard
  scripts. **Two choices of mine to know:** ← / → on a carousel's front turn it on Linux, going on to the next arch or cell past its
  ends (the Mac's keys only move between covers); and the Linux Hall's cells are now sized by their items rather than one grid
  size, so a band can be wider than a cell. CI has not run; the live pass is yours.
- **2026-12-14** — 🐞 **I-0414** filed and fixed (`[Cross]`) (user, 2026-12-14: *"As with the Mac, I have the same problem here.  If I select multiple items in the Arcade and Drag the \"selecton\" into a collection, I only get the one I dragged into the collection, not all the selected works as expected."*): dragging a selection into a Collection took only the cover
  dragged, on both platforms. Fixed on both; the Mac's `ArcadeBulkInteropTests` and `arcade_smoke` §10 green. Live-pass step 11.
- **2026-12-14** — ✅ **Live pass: steps 1–11 pass** (user, 2026-12-14: *"Live Pass Steps 1-11 pass."*). CI next.
- **2026-12-14** — 🐞 **I-0414 widened** (user, 2026-12-14: *"Both, on both platforms"*): a dragged selection onto a work standing alone makes one Collection of all of
  them, and between arches gives each an arch of its own there, side by side — on the Mac and on Linux. The Mac's
  `ArcadeBulkInteropTests` and `arcade_smoke` §10 green. Live-pass steps 12–13.
- **2026-12-14** — ✅ **Live pass: steps 12–13 pass** (user, 2026-12-14: *"Live Pass Steps 12-13 pass."*): every step, 1–13, has passed. CI next.
- **2026-12-14** — Pushed as `0a4ca2d5`; Apple CI green there. **To close when CI is green** (user, 2026-12-14: *"Close when CI is green"*).
- **2026-12-14** — ✅ **Closed** (user, 2026-12-14: *"Close when CI is green"*): Linux App CI and Apple CI green at `0a4ca2d5`. T-0868–T-0870 ✅ Verified and archived; [I-0414] stays 🟠 for your verification. ✅ Verified 2026-12-15 (user, 2026-12-15: *"Verify I-0414"*). LA5 and LA6's remainder met.

## Live pass — ✅ passed 2026-12-14 — Mac, iPad, iPhone, then `scrivi-vm` (after your push: `~/Dev/Scrivi`, `build-native/platforms/linux/scrivi_linux`)

Each platform needs an Arcade Collection of about fifteen works: **Add a Folder…** on `docs/Audits` (16 files), into a new
Collection. On the iPad and iPhone, use a Collection of a dozen or more works you already have.

**On the Mac, iPad and iPhone** (the presenter's decisions now come from the core; nothing should look different):

1. **The carousel.** The Collection's arch shows a carousel: one cover in front, the rest round a ring behind. Make the window (or,
   on the iPad, the split) narrower and wider: the covers go between overlapping and the carousel as before.
2. **Turning.** Drag across it, click (tap) a cover behind, and on the Mac scroll sideways: it turns and settles on a cover. Quit and
   reopen: the same cover is in front.
3. **The Hall's band** (Mac and iPad). Group two or more editions of a pen name, open the Group, and narrow the window until they need
   more than one row: they become one band; turn it as in step 2.

**On `scrivi-vm`:**

4. **The carousel.** In the Arcade, the Collection's arch is a carousel, the plate's subtitle its front work's title. Widen and
   narrow the window: past the overlap's limit it becomes a carousel; widened, it goes back to overlapping covers, **the first cover
   in front** (SP-284 had the last).
5. **Turning by mouse.** Click a cover behind the front: it comes round. Drag across the ring (not on the front): it turns and
   settles. If your mouse or trackpad scrolls sideways, that turns it too; up and down still scroll the Arcade.
6. **Turning by key, and the front kept.** Click the front cover, then press → a few times: it turns, and the front stays chosen.
   Press ← until the first cover is in front, then ← once more: the choice goes on to the arch before. Quit and reopen Inkwyn: the
   front you left is in front. Turning is never on the Undo list.
7. **A drop.** Drag a work standing alone onto the carousel's front cover and choose **Move**: it joins the Collection **after the
   front** and comes to the front. Ctrl+Z: it leaves the Collection and the old front comes back, in one Undo.
8. **Find….** Ctrl+F and type the title of a work behind the front: the carousel turns to it. Escape: it turns back to the front it
   keeps.
9. **The Hall's band.** In the Hall, drag one edition onto another (name the Group), open the Group (double-click its cell), then
   narrow the window until one cover fits across: the members become one band the grid's width — overlapping, then a carousel when
   narrower still. Turn it with ← / → and by clicking a cover behind; double-click the front cover to read it; right-click it for its
   menu; drag it out of the band onto another cover. Widen the window: the band becomes the member cells again.
10. **Reduce Motion.** Settings ▸ Keep ▸ Reduce Motion on: turns and the change into and out of the carousel are immediate.
11. **I-0414 — a dragged selection** (Mac and `scrivi-vm`). Choose two works standing alone (Cmd-click on the Mac, Ctrl-click on
    Linux), drag one of them onto a Collection and choose **Move**: both join it, next to each other. Undo takes both out.
12. **I-0414 — a selection onto a work** (Mac and `scrivi-vm`). Choose two works standing alone, drag one onto a third work standing
    alone, and name the Collection: all three are in it, the one you dropped onto first. Undo: all three stand alone again.
13. **I-0414 — a selection between arches** (Mac and `scrivi-vm`). Choose two works standing alone, drag one to the end of the
    Arcade (below every arch): both go there, side by side, in the order you chose them. Undo puts them back. Then choose a work
    standing alone and a cover inside a Collection, drag one to the left edge of another arch and choose **Move**: both stand there,
    and the cover has left its Collection. Undo puts both back.

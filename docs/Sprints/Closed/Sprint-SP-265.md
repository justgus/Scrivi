---
sprint: SP-265
epic: EP-063
status: Closed
platform: Cross
created: 2026-12-04
---

# SP-265 — `[Cross]` [EP-063] S5a: Yggdrasil — the tree in the core, its render study, the Hall's Ground and Weave, Settings ▸ Hall

**Status:** ✅ **CLOSED** 2026-12-05 (user, 2026-12-05: *"Verify and close only"*) — T-0789–T-0792 ✅ Verified; the live pass complete on Mac, iPad and iPhone (steps 1–16); core 964 test cases, the Mac interop suite 422/422, iOS 41/41, no compiler warnings; CI ✅ green on `99c5c4e` after two fixes (§ CI after the close). S5b (the motion) is not yet planned. Was 🟡 **ACTIVE** 2026-12-04 (user, 2026-12-04: *"Implement SP-265"*); ✅ T-0790's study round 3 signed off (user, 2026-12-05: *"Signed off"*); **T-0789–T-0792 built** (🟠, `Task-unverified.md`); ✅ live passes on the Mac, iPad and iPhone passed (user, 2026-12-05: *"Steps 1-16 pass on the Mac, iPad, and iPhone."*); awaits your verification and close. Planned 2026-12-04 (user, 2026-12-04: *"Plan S5"*); ✅ Q1–Q13 ruled as recommended (user, 2026-12-04: *"As recommended"*).
**Epic:** [EP-063] → [`../Epics/Closed/Epic-EP-063.md`](../Epics/Closed/Epic-EP-063.md) — S5, the Epic's last (Epic Q1: *"S5 may split, as the Keep's
did"*). This Sprint is **S5a**: **H12** without its motion, and **H13**. ⏩ **S5b** (planned after this one, Q1) carries the motion:
the breeze, flutter, detachment and fall, the awakening on a Tell, Ambient Activity, and detail under performance pressure.
**Carries:** [T-0789] the tree and its season in the core · [T-0790] the tree drawn, and its render study · [T-0791] the Hall's
Ground: the tree behind the grid, the Weave over it · [T-0792] Settings ▸ Hall.
**Authority:** Revision 0.4 — Design Architecture §4.3 (H13.1–H13.15), §3.3 (the Weave, T07: *"Weave overlays the tree"*); Acceptance
AC-H08, AC-H09, AC-H12, AC-H13 (AC-H10, AC-H11 are S5b's); Tunables TU-15 (the tree generator), Hall settings (§2); Decision Register
07 / H13.1–H13.15, O-02 (the Hall's Weave seed), O-14 (botanical artwork — open); the accepted study
`studies/yggdrasil_articulated_botanical_study.html` (*accepted with refinement notes, not final artwork*) and
`visual-references/Yggdrasil_botanical_reference.png` (*aesthetic ambition, not an asset*). Epic **I-Q9** (a render study ruled first;
until then the Weave over a plain Ground), **I-Q10** (the tree made in the core — pen-name ID, date, hemisphere, detail → structure
and season; the renderers own motion), Epic **Q5** (the Hall's Weave seeded by the shown pen name's editions). Revision 0.4 R1
(ADDITIVE `scrivi_*`; backend logic in the core), R3 (presentation stays on the device), R4 (Apple first).
**Platforms:** the Mac, iPad and iPhone. No visionOS (Epic Q3). Linux draws the same tree later, from the same core (R4).
**Size:** XL as S5 stood — a botanical generator, a seasonal model, a layered renderer that must win a visual sign-off, a settings
section, and then all of its motion. ⚠️ Q1 splits it; S5a alone is L.

## What reading the spec and the code found (2026-12-04, `main` + SP-264)

1. **Nothing of the tree exists.** No generator, no seasonal model, no hemisphere setting. The Hall draws a plain `.background`
   behind its grid (`Inkwyn/Views/HallView.swift:47`) — ⚠️ **not even the Weave over a plain Ground that I-Q9 promised meanwhile.**
2. **The spec is precise about WHAT and says the look is unproven.** One persistent, distinct tree per pen name, from its stable
   identity, never its spelling (H13.1–H13.4); roots, a tapering trunk, irregular asymmetric branching, bark, foliage clusters,
   individual leaves, buds and blossoms (H13.9–H13.14); the whole silhouette, roots included, inside the view at every size and
   orientation, never stretched or clipped (AC-H08); seasons from the real date and a hemisphere choice, continuous, never presets,
   never tied to how much the writer wrote (AC-H09). ⚠️ **O-14 is open:** the accepted study is *"not implementation validation"*;
   AC-H13 requires the writer's review of the rendering. As with the Keep's crossing (SP-252 T-0733), **a render study comes first.**
3. **The study's algorithm is small and a fair starting point** (`studies/source/yggdrasil_articulated_botanical_study.js`, 105
   lines): a recursive branch (length, width, angle, curve, phase, children at fractions along the parent), 13 roots with forks,
   leaves at sites with per-leaf maturity / drop / bloom / shade thresholds compared against a season's foliage / fall / bloom levels.
   Its notes list what production must improve: irregularity, taper, bark and roots, leaf and blossom variety, continuous growth,
   real detachment sites, coherent wind, containment, performance.
4. **The core already has what a deterministic tree needs.** `keep/Seed.hpp`: `seedFor(domain, identity)` and an integer-only
   `SplitMix64`, so the Mac, Linux and Windows draw the same thing (the Keep's Folio, Ground and Weave use it). The pen-name ID exists
   since SP-260 (T-0769), and the Hall's tabs carry it (`HallTab.id`, `Inkwyn/App/HallModel.swift:153`).
5. **The Keep's Ground and Weave are reusable, not their layer.** `WeaveRenderer` / `WeaveStyle` (`Inkwyn/Views/KeepWeave.swift`),
   `GroundClock`, and the "nothing drawn while hidden" test (`Inkwyn/Views/KeepGround.swift:181` — scene phase and window
   occlusion) are general; `GroundLayer` (`:158`) reads `KeepModel` directly. The Weave's network and crossings come from the core
   (`scrivi_keep_weave`, `scrivi_keep_weave_crossings`), seeded by a membership list — the Hall can pass its own.
6. **Settings has a pattern to copy.** Settings ▸ Keep (`KeepSettingsView`, `Inkwyn/Views/KeepArtwork.swift:191`): `@AppStorage`
   keys, device-default complexity and density (`""` = the device's default), Rest, a scoped **Restore Keep Defaults**. The Hall's
   settings are a separate instance (§3.3: *"Independent destination instances/configurations"*).
7. **"Uncredited" is a tab, not a pen name** (SP-264): it has no pen-name ID to seed a tree from (Q3).

## Questions — ✅ Q1–Q13 as recommended (user, 2026-12-04: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | Two, as the Keep's S6 split. **SP-265 (S5a): the tree and its season in the core, the tree drawn and its study, the Hall's Ground and Weave, Settings ▸ Hall** (T-0789–T-0792). **S5b (planned after): the motion** — hierarchical breeze and flutter with stillness, winter shiver, leaves and petals detaching from their sites and falling, the Weave's response to the hand, the awakening on a Tell (AC-H10, AC-H11), Ambient Activity, Rest over the tree, detail under performance pressure. The tree is still in S5a — but its structure keeps the local, hierarchical coordinates the breeze will need. |
| **Q2** | **What the core makes (I-Q10).** | Two pure endpoints, no I/O. **`scrivi_hall_tree {penNameID, detail}`** → the structure in a unit frame whose bounds include the roots: roots (with forks), trunk and branches as a hierarchy (each: parent, position along it, angle, length, base and tip width, curve, bark marks, flexibility for S5b), and **sites** — each leaf, bud and blossom with its own size, angle, hue and its own timing thresholds (emerge, open, turn, drop). **`scrivi_hall_season {date, hemisphere}`** → the year's position and the season's channels (budding, blossom, foliage, turning, fall, bareness). The app compares a site's thresholds with the channels — so every leaf turns and falls on its own, and Linux draws the same. The structure is fetched once per pen name and detail; the season is cheap. |
| **Q3** | **The tree's identity.** | `seedFor("hall.tree", penNameID)` — a rename keeps it (AC-H08); a new pen name gets a new tree; nothing about editions, counts or words enters (no reward for volume). **Uncredited has no tree**: its tab shows the Weave over the plain Ground. |
| **Q4** | **Botanical Detail.** | Three levels — Simple, Balanced, Rich — the device's default as the Keep's complexity (Balanced on the Mac and iPad, Simple on iPhone — `KeepModel.groundComplexity`). Detail adds twigs, leaves and bark marks; ⛔ **it never changes the roots, the trunk or the major branches**, so the tree stays recognisable (H13.15: *"without identity change"*). A core test holds the major structure equal across levels. |
| **Q5** | **Where the tree sits.** | It is the Hall's **Ground**: flat and inscribed (§4.3: *"The Ground is flat/inscribed and not attached to Folios"*) — no shadow of its own; the Weave above it casts the shadow. The whole tree, roots to crown, aspect-fit into the Hall's surface with a margin, centred, in portrait and landscape; **fixed while the grid scrolls over it** (Decision Register: *"works scroll independently"*). Tree Prominence sets its contrast against the paper, so the covers stay readable. Mac, iPad, iPhone. |
| **Q6** | **The season.** | The year's position from the local date and time (day of the year and the time of day ÷ that year's length — leap years included), continuous and periodic so 31 December runs into 1 January. Northern: spring March–May, summer June–August, autumn September–November, winter December–February, each blending into the next; Southern: half a year on. Each site's thresholds spread the change across days, leaf by leaf, with diverse autumn hues (green, gold, copper, red, russet). Recomputed when the Hall appears and every ten minutes while it shows; nothing is stored. |
| **Q7** | **Hemisphere.** | **Northern by default**, chosen in Settings ▸ Hall; never the device's location (H13: *"without location permission"*). A change glides to the other season over ~2 s (Reduce Motion: at once) — §4.3 asks for continuity. |
| **Q8** | **The render study (T-0790).** | Drawn by the **app's own renderer**, so what you sign off is what ships (SP-252 Q7's rule): 3 pen names × 6 points in the year (late winter, spring blossom, early summer, high summer, autumn turning, late autumn) × light and dark × the three details, at a Mac window's size and an iPhone's portrait and landscape, beside the reference image; plus a time-lapse of one tree through a year. Stills, judged against AC-H13. You sign off (or ask for a round); the Hall is wired to the signed-off renderer. ⏸ It holds T-0791. |
| **Q9** | **The Hall's Weave.** | The Keep's engine and look (as signed off in SP-252), its own instance: seeded by the **shown tab's edition IDs** (Epic Q5, O-02), so a Tell or a tab change recomposes it (~1.2 s, as the Keep's); between the tree and the covers; it never intercepts a click or a tap. Ambient motion as the Keep's; **its response to the hand comes in S5b** with the breeze. |
| **Q10** | **Settings ▸ Hall.** | A new section beside Keep: **Tree Prominence** (Subtle / Normal / Bold), **Botanical Detail** (Q4), **Hemisphere** (Q7); **Weave** — Activity, Density, Responsiveness (the Keep's three, its own values); **Rest** (stills the Weave now, the tree's breeze in S5b; the calendar keeps going through Rest — H13.15); **Restore Hall Defaults**, resetting only these (AC-S07). Each change shows at once (AC-H12). Ambient Activity for the tree arrives with S5b — no control that does nothing. |
| **Q11** | **Switching tabs.** | The trees cross-fade (~0.4 s) and the Weave recomposes; Reduce Motion: a cut. The tree never drifts (§4.3: *"No global tree drift"*). |
| **Q12** | **Testing a year (AC-H09).** | A launch environment variable, **`SCRIVI_HALL_DATE`** (an ISO-8601 date), replaces today's date for the Hall — for the study and the live pass, never a user setting; the Settings section names nothing of it. |
| **Q13** | **Hidden and idle.** | Nothing drawn while the Hall is hidden, its window occluded or the app inactive — the Keep's test (`KeepGround.swift:181`). In S5a the tree redraws only when the season, size, prominence, detail or tab changes. |

## Acceptance criteria

- **AC1** — `scrivi_hall_tree`: the same pen-name ID and detail give the same tree on every platform (a core golden test); distinct IDs
  give distinct trees; the roots, trunk and major branches are equal across the three details; every element lies inside the reported
  bounds; a missing or empty ID is refused (T-0789; Q2–Q4, AC-H08).
- **AC2** — `scrivi_hall_season`: continuous through the year, across 31 December → 1 January and across 29 February; Southern is
  Northern half a year on; its only inputs are the date and the hemisphere (T-0789; Q6, AC-H09).
- **AC3** — The render study signed off by the writer (AC-H13; O-14 recorded as ruled for S5a) (T-0790; Q8).
- **AC4** — The Hall shows its pen name's tree, whole and undistorted, on the Mac (any window size), iPad and iPhone in both
  orientations; the grid scrolls over it; the Weave between them; the covers readable at every Prominence; Uncredited shows the Weave
  over the plain Ground (T-0791; Q3, Q5, Q9, Q11, AC-H08).
- **AC5** — With `SCRIVI_HALL_DATE` stepped through a year, buds and blossom, full canopy, individual autumn colour and bareness
  follow continuously; a hemisphere change glides (T-0791; Q6, Q7, Q12, AC-H09).
- **AC6** — Settings ▸ Hall as Q10; each change shows at once; Restore Hall Defaults touches nothing else; renaming a pen name keeps
  its tree (T-0792; Q10, AC-H12).
- **AC7** — Nothing drawn while hidden; Reduce Motion shows final states; VoiceOver ignores the tree and the Weave (decorative); core
  tests for both endpoints; interop tests for their decode; the Mac suite passes; live passes on the Mac, iPad and iPhone; CI green
  (H14; Q13).

## Build order

1. [T-0789] `scrivi_hall_tree` (from the study's algorithm, refined as its notes ask: irregular taper, forked roots, bark marks,
   per-site thresholds) and `scrivi_hall_season`; core tests; the Swift bindings.
2. [T-0790] the renderer (`Inkwyn/Views/HallTree.swift`, added to `project.pbxproj`) and the study (`treeStudy`, runs only with
   `SCRIVI_STUDY`). ⏸ **Your sign-off**; rounds as needed.
3. [T-0791] the Hall's Ground: the tree behind the grid, the Weave over it, the season clock, tab changes, hidden-and-idle.
4. [T-0792] Settings ▸ Hall.
5. Live passes: Mac, iPad, iPhone.

## Progress

- **2026-12-04 — T-0789 built.** `ScriviCore/src/hall/HallTree.{hpp,cpp}` (in `ScriviCore/CMakeLists.txt`): `scrivi_hall_tree` and
  `scrivi_hall_season` (`scrivi.h`, `scrivi_c_api.cpp`). The header is normative for every renderer: the geometry (y down, the
  trunk's foot at the origin, a child's frame from its parent's tangent) and how a site reads the season. Each limb draws from a
  seed derived from its place, so detail adds and never moves levels 0–2 (Q4). Leaves: about 1,700 / 3,600 / 4,200 (simple /
  balanced / rich). Core `ScriviCore/tests/integration/HallTreeCApiTests.cpp`, 8 cases `[hall][tree]`: a golden structure hash
  (no trigonometry in it, so the same bytes on every platform), distinct IDs, majors equal across details, containment walked
  independently, refusals, the year's shape, **continuity every six hours through 2027 into 2028 past 29 February (at most 4 % of
  sites change; measured 1.8 %) and at the turn of the year (identical)**, Southern = Northern + 6 months. ⚠️ Found and fixed
  while testing: drop thresholds clamped at 0.999 piled a quarter of the leaves onto one value, so they fell in the same hour.
  Bindings `hallTree` / `hallSeason`, `HallTree` / `HallSeason` (`Inkwyn/Engine/ScriviEngine.swift`); interop `hallTreeDecodes`.
- **2026-12-04 — T-0790: the renderer and the study, round 3 — ⏸ for your sign-off.** `Inkwyn/Views/HallTree.swift`
  (`TreeRenderer`, `TreeStyle`; in `project.pbxproj` for all three app targets): limbs as tapering outlines along their curve,
  bark grain, the trunk and roots flaring at the foot; each site read per HallTree.hpp; each leaf its own green turning to its own
  autumn hue; flat, aspect-fit with a 5 % margin. The study `treeStudy` (`SCRIVI_STUDY`; prints each image in numbered chunks — the
  app's stall log breaks into long printed lines). Images: `build-study/SP-265-round3/` (git-ignored) — `tree-year-light.png`,
  `tree-year-dark.png` (3 pen names × 6 points in the year), `tree-detail.png`, `tree-mac-light.png`, `tree-mac-dark.png`,
  `tree-iphone.png`, `tree-year.gif` (a year in eight seconds).
  Rounds 1–2 were judged here against the reference before showing: round 1's roots hung beneath the foot, its trunk was thin and
  its limbs straight sticks; round 2 arched the limbs (the crown domes), spread the roots and thickened the trunk; round 3 flattened
  the roots along the ground, slimmed branch bases, smoothed the flare and dropped limb outlines (they read as planks laid over
  each other).
  ⚠️ **Still short of the reference (O-14):** the bark is lines, not texture; the trunk is a single taper, not the reference's
  braided, buttressed one; the crown is open and clumped rather than a full dome; no ground plants. Each is reachable; which
  matter is your call.
- **2026-12-05 — ✅ AC3: round 3 signed off** (user, 2026-12-05: *"Signed off"*). O-14 is recorded as ruled for S5a with the four
  gaps above standing; the Hall is wired to this renderer, golden `0xdab0be493db4da10`.
- Core 964 test cases; Mac interop 421/421; iOS builds; no new warnings.
- **2026-12-05 — T-0791 built.** `HallGroundLayer` (`Inkwyn/Views/HallTree.swift`) is `HallSurface`'s background (`HallView.swift`), so
  the grid scrolls over a fixed tree. The tree is drawn only when its season, size, style, detail or tab changes (an `Equatable`
  canvas); the Weave above it is `keepWeave` with the shown tab's edition IDs as its membership (its own instance, no new endpoint),
  recomposing over 1.2 s as the Keep's and paused as the Keep's Ground is (inactive, covered, Rest, Still, Reduce Motion). Trees
  cross-fade over 0.4 s on a tab change; a hemisphere change cross-fades the two seasons over 2 s; Reduce Motion cuts both.
  Uncredited (and an empty Hall) has no tree. The season: `HallModel.season(at:hemisphere:)` from the local Gregorian date and time
  (`localStamp`), or `SCRIVI_HALL_DATE` when the core accepts it; refreshed when the Hall becomes active and every ten minutes.
  `WindowOcclusion` (`KeepGround.swift`) is now shared. Interop `hallLocalStamp`.
- **2026-12-05 — T-0792 built.** `HallSettingsView` (`HallTree.swift`), a Hall tab on the Mac and a row on iPad and iPhone
  (`AuthorshipViews.swift`): Tree — Prominence, Botanical Detail, Hemisphere; Weave — Activity, Density; Rest; Restore Hall Defaults
  (these keys only, `scrivi.hall.*.v1`). ✅ **Responsiveness is left out until S5b** (user, 2026-12-05: *"Yes, until S5b"*): Q10 lists it, but the Weave answers the
  hand only in S5b (Q9), and Q10's own rule is *no control that does nothing*.
- Core 964/964; Mac interop 422/422; iOS 41/41. Nothing committed.
- **2026-12-05 — T-0790 round 4: the tree as the Hall draws it** (user, 2026-12-05: *"The study pictures looked better than the actual implemented trees.  First, the bark lines are almost invisible.  the translucency causes the abrupt branch beginnings to look \"cartoony\".  …  a little less alpha channel and some better blending might be in order here."*) The study had drawn at Bold (0.9);
  the Hall draws at Normal (0.62), where each shape's own translucency darkened every overlap, so branches read as pasted on.
  `TreeRenderer` (`HallTree.swift`) now: draws the tree into **one layer** with the opacity applied once (Subtle / Normal / Bold
  0.55 / 0.8 / 0.95); draws **all the wood, then all the grain**, each branch's grain starting where it clears its parent's edge;
  caps a branch's width at its parent's where it leaves (no shoulder where the leader meets the trunk); a **stronger bark grain**
  (darker, 0.8 opacity, wider lines). The study now draws at Normal, as the Hall does. Images: `build-study/SP-265-round4/`.
  The core is unchanged (golden as signed off). Mac interop 422/422; iOS builds.
- **2026-12-05 — T-0790 round 5: the trunk becomes its roots and its branches** (user, 2026-12-05: *"My only complaint is the flat base of all the branches. … This is a tree.  The blending should be better and there should be no straight lines anywhere."*) (user, 2026-12-05: *"they must \"blend\".  they must become the trunk just as the trunk must become the branches."*) `TreeRenderer`
  (`HallTree.swift`): every limb grows out of its parent as a **strand** — a tapering cubic curve that starts inside the parent,
  running along it, and bends into the limb's base; a root's strand runs down out of the trunk, its base 0.45 of the flared foot out
  on its own side (the fit widens the bounds to match). Limbs are rounded at base and tip and their sides smoothed (no straight
  line); a branch swells into a collar, never wider than its parent there; roots and trunk are one wood, one colour. Grain runs
  through the strands, each line starting at its own place so none begin on one edge. The study adds `tree-closeup.png` (the
  joints at three times the Mac size). Images: `build-study/SP-265-round5/`. The drawing rule is written into `HallTree.hpp` for
  other renderers; the core's output is unchanged. Mac interop 422/422; iOS builds.
- **2026-12-05 — ✅ round 5 accepted** (user, 2026-12-05: *"Looks right"*). The Hall draws with it; the live passes (Mac, iPad, iPhone) are next.

## Live pass (Mac, iPad, iPhone)

✅ **Passed 2026-12-05** (user, 2026-12-05: *"Steps 1-16 pass on the Mac, iPad, and iPhone."*) — all 16 steps on Mac, iPad and iPhone, so the cover titles stay readable at Bold and the Hall idles when it cannot be seen. Presented 2026-12-05 (user, 2026-12-05: *"Please present the Live Pass steps."*). Setup: a build with this Sprint's changes; two pen
names with editions in the Hall, and — for step 6 — an edition told with no credited author. Steps 9–10 set `SCRIVI_HALL_DATE`
in the scheme (Edit Scheme ▸ Run ▸ Arguments ▸ Environment Variables), e.g. `2027-04-10`; clear it afterwards.

| # | Step | Expected |
|---|---|---|
| 1 | Open the Hall on a pen name. | The pen name's tree is behind the covers, whole from roots to crown, centred, undistorted; the trunk grows into its roots and its branches with no seam; the Weave lies over the tree, under the covers. Light and dark. |
| 2 | Resize the Mac window tall, wide and small; on iPad and iPhone, rotate. | The tree stays whole and in proportion at every size and orientation. |
| 3 | Scroll the grid. | The covers move; the tree and the Weave stay still. |
| 4 | Click or tap on and around the tree between covers; drag a cover. | The tree and the Weave never take a click, a tap or a drag; selection, deselection and drag work as before. |
| 5 | Switch pen-name tabs, and back. | The trees cross-fade (~0.4 s) and the Weave recomposes (~1.2 s); each pen name has its own tree; returning brings the same tree back. |
| 6 | Show the Uncredited tab. | The Weave over the plain ground — no tree. |
| 7 | Settings ▸ Pen Names: rename the pen name shown, then return to the Hall. | The same tree. |
| 8 | Read the titles and dates under the covers at Tree Prominence Subtle, Normal and Bold (Settings ▸ Hall). | Readable at every Prominence, light and dark; the tree changes at once. |
| 9 | With `SCRIVI_HALL_DATE` set in turn to `2027-02-20`, `2027-04-10`, `2027-07-15`, `2027-10-15`, `2027-11-20`, relaunch and open the Hall. | Late winter bare with buds; spring blossom and young leaves; full green summer; autumn with each leaf its own colour (gold, copper, red, russet); late autumn thinning toward bare. |
| 10 | With `2027-07-15` set, change Settings ▸ Hall ▸ Hemisphere to Southern, then back. | The tree glides (~2 s) to a bare winter tree, then back to summer. |
| 11 | Settings ▸ Hall ▸ Botanical Detail: Simple, Balanced, Rich. | Finer detail adds twigs and leaves; the roots, trunk and main branches never move. iPhone's default is Simple; the Mac's and iPad's Balanced. |
| 12 | Settings ▸ Hall ▸ Weave Activity Still / Calm / Lively; Density Sparse / Normal / Dense; Rest on, then off. | Each shows at once: the Weave stills, moves, thins and fills; Rest stills it. |
| 13 | Change the Keep's own settings (Settings ▸ Keep), then Settings ▸ Hall ▸ Restore Hall Defaults. | The Hall's settings return to their defaults; the Keep's are untouched. Restore Keep Defaults leaves the Hall's untouched too. |
| 14 | Turn on Reduce Motion; switch tabs and change the Hemisphere. | Changes cut, with no cross-fade or glide; the Weave is still. |
| 15 | Turn on VoiceOver and move through the Hall. | VoiceOver reads the tabs, covers and buttons, and never the tree or the Weave. |
| 16 | Mac: open Activity Monitor; with the Hall shown and the Weave at Calm, minimize or cover the window. | The app's CPU falls to near idle while the Hall cannot be seen, and the Weave moves again when shown. |

## CI after the close (user, 2026-12-05: *"you need to check the CI.  All runs failed."*)

On `2d504b6` (SP-265 Live Pass): **Linux App CI ✅**; **ScriviCore CI ❌** on both Ubuntu jobs; **Apple CI ❌**.

- **ScriviCore — the golden tree differed on x86_64.** `Hall tree: one ID, one tree on every platform` got `0xe36e34ba6a16dabf`
  where macOS (and the ARM64 Linux VM) get `0xdab0be493db4da10`. Cause: five expressions in `HallTree.cpp` drew two or more random
  values at once — the branch curve (`r.range(…) + r.range(…)`), a leaf's angle, the leader's arguments, each root fork's
  arguments. C++ leaves that order unspecified; GCC evaluates arguments right to left on x86_64 (left to right on ARM64, which is
  why the VM agreed). ✅ Fixed: one draw per statement, in the signed-off (left-to-right) order, with a ⚠️ note on `Rng` — so the
  tree and the golden are unchanged. ✅ Proved in an x86_64 Ubuntu 24.04 container (GCC 13.3, CI's): the committed generator
  reproduces CI's `0xe36e…` exactly; the fix passes all 8 `[hall][tree]` cases. Core 964/964 on the Mac. ⚠️ The cross-platform
  claim (AC1) had been tested only on ARM until CI ran it.
- **Apple CI — the TextKit 2 guard** (`scripts/check-textkit2.sh`), already failing since SP-262's paged reader (it failed on
  SP-264's commit too): `ReaderPages` (`HallView.swift`) and its test construct their own `NSLayoutManager`, attached to no text
  view, so nothing can be downgraded. ✅ Both allow-listed with the reason, as the script asks; a `.layoutManager` read still
  fails it (checked). The other three guards pass.
- ✅ **CI green on `99c5c4e`** (SP-265 complete, 2026-12-05): Apple CI, ScriviCore CI (macOS, Ubuntu, both sanitizer builds) and Linux App CI all pass.

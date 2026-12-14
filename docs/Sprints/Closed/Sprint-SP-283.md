---
sprint: SP-283
epic: EP-068
status: Closed
platform: Linux
created: 2026-12-13
---

# SP-283 — `[Linux]` [EP-068] S5: Yggdrasil in motion — the breeze, the fall, the awakening; Ambient Activity

**Status:** ✅ **CLOSED** 2026-12-13 (user, 2026-12-13: *"Close now"*); all 9 live-pass steps ✅ on Linux (user, 2026-12-13: *"SP-283 Live Pass passes all Steps (1-9)."*). ⚠️ Closed while CI on `7efa6296` was still running. Was 🟡 **ACTIVE** 2026-12-13 (user, 2026-12-13: *"Activate and implement"*). Planned 2026-12-13 (user, 2026-12-13: *"Plan S5"*). ✅ **Q1–Q9 ruled as recommended** (user, 2026-12-13: *"As recommended"*).
**Epic:** [EP-068] → [`../Epics/Epic-EP-068.md`](../../Epics/Closed/Epic-EP-068.md) — S5, the last of five (Epic Q8). Closes **LH12** (its motion)
and **LH13** (Ambient Activity, [SP-282] Q7), and with them **LH14** if CI is green. It also carries the Hall's half of
[SP-280]'s arrival Awakening to Linux ([SP-280] Q7).
**Carries:** [T-0858] the breeze, the flutter and the fall, with Ambient Activity · [T-0859] the awakening: a Tell's, and the Hall's
first showing.
**Reference:** the Mac's Hall as [SP-266] (Q1–Q13) and [SP-280] (Q1–Q7) left it — `Inkwyn/Views/HallTree.swift` (`Breeze`,
`TreeMotion`, `TreeRenderer.draw(…, motion:, time:)`, `HallTreeLayer.run`, `DestinationAwakening`) and `Inkwyn/App/HallModel.swift`
(`awakening`, `shownTabAwakens`, `awakened()`, `treeActivityKey`). The motion rule: *"HOW THE TREE MOVES"* in
`ScriviCore/src/hall/HallTree.hpp`.
**Size:** M. Nothing new in the core. About 250 lines of motion to translate, a change to how the Ground schedules its frames, and
one setting.

---

## What reading the code found (2026-12-13, `main` at `cdb1f7b`)

1. **The core already gives everything the motion reads.** Each limb's `level`, `phase` and `flex` come in `hallTree`'s JSON
   (`ScriviCore/src/hall/HallTree.hpp:16–19`), but **Linux's `HallTree::Limb` drops them** (`platforms/linux/src/HallTree.hpp:15`).
   The motion rule is in the core's header as behaviour, not numbers (`:43–59`, SP-266 Q11). The numbers are the Mac's.
2. **The Mac's motion is self-contained** (`HallTree.swift:410–680`):
   - **`Breeze`** is a pure function of elapsed time. Time is cut into slots (80 s Calm, 30 s Lively, 8 s with
     `SCRIVI_HALL_BREEZE=often`), and each slot's SplitMix64 hash says whether a gust comes, when, for how long, how strongly
     and which way. Winter gusts are rare shivers. Nothing is stored.
   - **`TreeMotion`** holds one showing: each limb's place across the crown and its rank for the awakening, the leaves and
     petals that have let go, and what is falling.
   - **`TreeRenderer.draw`** takes `motion` and `time`. `frames` gains each limb's sway, so a branch carries its children.
     Sites flutter, loose ones let go, and the falling ones are drawn last. The awakening's light is laid over the wood and
     tints the sites.
3. **Linux's `frames` has no sway yet** (`HallTree.cpp:48`), and `draw` takes no motion (`:449`). The still tree is one cached
   pixmap, redrawn only on a change ([SP-282] Q1).
4. **The Mac runs frames only while something moves** (`HallTreeLayer.run`, `HallTree.swift:726`). It asks
   `busyUntil(now)`, which covers the gust, the awakening and the last falling leaf, then sleeps until the next gust. Its frame
   interval is **1/20 s for the breeze and 1/30 s during the arrival** (`:708`). The arrival's rate follows the user's ruling
   of ≥ 24 fps ([SP-280] Q4).
5. **Linux's Ground already has one frame timer** (`HallGround.cpp:27`, `KeepModel::kGroundFrameMs` = 50 ms). It runs while
   the Weave moves and the Hall is seen, so the tree's motion only has to keep that timer running and redraw.
6. **A Tell on Linux already knows whether it made a new edition.** `TellDialog::told(bool unchanged)` (`HallTell.cpp:132`) →
   `LandingWindow` reloads the Hall (`LandingWindow.cpp:519`). The Tell's result carries the new edition, as the Mac reads it
   (`HallModel.swift:245–250`). Nothing on Linux remembers it yet.
7. **The Keep's Linux arrival is the pattern for the Hall's** (`KeepModel::awaken`, `endAwakening`, `awakeningMs`,
   `KeepModel.hpp:206–227`). It plays once per launch, at first sight, and a key or a click anywhere ends it. Its Weave
   traces from 0.4 to 1.6 s and blooms by 2.0 s (`kWeaveDrawStartMs`, `kGroundDrawMs`, `kAwakeningMs`). **Linux has no wipe
   between destinations** (the Mac's 0.35 s `afterWipe` exists only because of its wipe).
8. **Settings ▸ Hall on Linux has seven of the Mac's eight keys** ([SP-282] T-0857). The eighth, the tree's
   **Ambient Activity** (`scrivi.hall.tree.activity.v1`, Still / Calm / Lively, default Calm), was held for this Sprint
   ([SP-282] Q7).

## Questions — ✅ Q1–Q9 ruled as recommended (user, 2026-12-13: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Where the motion lives** (findings 1–3). | **In Linux's renderer, translated from the Mac's with its constants and names**, as the still tree was ([SP-282] Q2): `Breeze` and `TreeMotion` in `HallTree.cpp` / `.hpp`; `frames` with a sway; `draw` taking a motion and a time. `Limb` reads `level`, `phase` and `flex`. **No core change, no new `scrivi_*`** ([SP-266] Q1). |
| **Q2** | **Frame rate** (finding 4). | **30 fps whenever the tree moves** (the breeze, a fall, an awakening) on Linux, to honour your ≥ 24 fps ruling ([SP-280] Q4). One timer drives both the tree and the Weave, and the Weave alone stays at 20 fps. ⚠️ **This differs from the Mac**, whose breeze draws at 20 fps. If you want the Mac raised to match, that is a separate Task, not this Sprint. |
| **Q3** | **The cached still tree while it moves** (finding 3). | **The pixmap stays for stillness only.** While something moves, the tree is drawn each frame with its motion. When it is still again, the pixmap is redrawn once, **without the leaves and petals that fell**, so a fallen leaf is not back on the branch. A new showing (the Hall shown again, a tab change, a new season) starts with every leaf the season holds ([SP-266] Q4). |
| **Q4** | **Performance** ([SP-266] Q5). | **Measure first:** a frame's draw time at Simple, Balanced and Rich on `scrivi-vm`, recorded here. Then, as the Mac: ten frames averaging over 28 ms is pressure, and **the moving tree drops to the next lower detail** until the Hall is next shown. The still tree keeps your detail. Linux has no Low Power Mode or thermal state to read, so only frame cost counts. |
| **Q5** | **A Tell's awakening** ([SP-266] Q6, Q7; finding 6). | **As the Mac:** a Tell that makes a **new** edition (not `unchanged`) remembers its edition ID, in memory only. The awakening plays the next time a tab holding it is shown and the window is seen; it plays once, and a relaunch forgets it. It is a light rising from the roots' tips to the crown and sites over about 2.4 s. By season, blossoms brighten and loosen a petal, leaves flutter, loose leaves let go, or bare twigs shiver. **The Weave pulses at the new cover** (`stir`, strength 0.8). Since the Tell dialog is modal, the awakening begins once it has closed. |
| **Q6** | **The Hall's first showing** ([SP-280] Q2, Q5, Q6, carried by its Q7; finding 7). | **As the Keep's Linux arrival and the Mac's Hall:** the first time the Hall is seen in a launch, **the tree awakens and the Weave draws in** (traced 0.4–1.6 s, bloomed by 2.0 s), about 2.4 s in all, at 30 fps. **A key or a click ends it there**, showing everything at rest. There is none under Reduce Motion, and Rest does not stop it. If a Tell's awakening is waiting too, **the two play as one awakening**, with the Tell's pulse. It **starts at once**, with no 0.35 s delay, because Linux has no wipe. |
| **Q7** | **Ambient Activity** (finding 8). | **Settings ▸ Hall ▸ Tree ▸ Ambient Activity**: Still / Calm / Lively, default Calm, the Mac's key `scrivi.hall.tree.activity.v1`. Calm gives about one gust a minute or two, Lively one every half minute, and Still none. **Restore Hall Defaults** resets it too. Rest's caption stays as the Mac's: *"Rest stills the tree's breeze and the Weave's ambient motion. The seasons keep turning."* **This completes LH13.** |
| **Q8** | **Rest, Reduce Motion, and hidden** ([SP-266] Q8, Epic Q6). | **Rest** and **Still** stop the breeze; an awakening and the hand still play. **Reduce Motion** (the shared setting, or GNOME's `enable-animations`) stops all of it: no breeze, no fall, no awakening, and the season's final state. A waiting Tell's awakening is then spent, and the new cover is the whole response. **Hidden, minimized, or another destination shown:** no frames. On return the tree is at rest and the next gust comes when due. |
| **Q9** | **Judging it, and tests.** | **Judged in the app, not a study** ([SP-266] Q12): `SCRIVI_HALL_BREEZE=often` (a gust every ~8 s, test-only) with `SCRIVI_HALL_DATE`, set in the desktop icon's `Exec=` line as for [SP-282]. **Tests** in `hall_smoke` §13:<br>• **the same breeze as the Mac's:** a table of gusts for fixed slots, computed from the Mac's `Breeze`, is checked on Linux;<br>• roots and trunk never move;<br>• no frames between gusts, at Rest, Still, under Reduce Motion, or while hidden;<br>• a loose leaf falls once and is not redrawn on that showing;<br>• a Tell's awakening plays once, on its tab, and not under Reduce Motion;<br>• the first showing plays once per launch, and a key ends it;<br>• pressure drops the moving tree's detail;<br>• Ambient Activity and Restore Hall Defaults.<br>Every Linux smoke on `scrivi-vm`, the Mac suite unchanged, a live pass on `scrivi-vm`, and CI green. |

## Acceptance criteria

- **AC1** — In a gust, the tree's branches sway with their twigs, leaves and blossoms; roots and trunk stay still. Leaves
  flutter. Loose leaves and closing blossoms let go and fall to the roots' line, and are not back on the branch afterwards. In
  winter, the bare twigs shiver. Between gusts, nothing is redrawn. The breeze is the Mac's for the same moment (T-0858; Q1–Q3,
  Q9).
- **AC2** — Ambient Activity in Settings ▸ Hall (Still / Calm / Lively) sets how often gusts come; Restore Hall Defaults resets
  it (T-0858; Q7). **LH13.**
- **AC3** — A Tell that makes a new edition awakens the tree of each tab holding it, once, when that tab is next seen, with the
  Weave's pulse at the new cover. An unchanged Tell does not (T-0859; Q5).
- **AC4** — The Hall's first showing in a launch awakens the tree and draws the Weave in, about 2.4 s at 30 fps. A key or a click
  ends it, and with a waiting Tell it plays as one awakening (T-0859; Q6).
- **AC5** — Rest and Still stop the breeze but not an awakening. Reduce Motion stops all motion. Nothing is drawn while the Hall
  is hidden, minimized or another destination is shown. Under frame pressure the moving tree drops a detail level (LH14; Q4,
  Q8).
- **AC6** — `hall_smoke` §13 and `settings_smoke` pass, every Linux smoke passes on `scrivi-vm`, a live pass is done there, and
  CI is green (LH14; Q9).

## Tasks (`Task-active.md`)

| Task | Scope |
|---|---|
| [T-0858] | `Breeze`, `TreeMotion` and the moving `draw` in `HallTree.cpp`; `Limb`'s `level` / `phase` / `flex`; the Ground's frames while the tree moves (30 fps), the pixmap re-cached after a fall; frame pressure; Ambient Activity in Settings ▸ Hall; `SCRIVI_HALL_BREEZE=often` |
| [T-0859] | The awakening: a Tell's (remembered, played on its tab once, the Weave's pulse) and the Hall's first showing in a launch (tree and Weave, ended by a key or a click), as one when both wait |

## Build order

1. [T-0858]: `Limb`'s fields, `Breeze` (checked against the Mac's gust table), `TreeMotion`, the moving `draw`, then the Ground's
   frames. Measure the frame cost (Q4) and record it here. Then Ambient Activity.
2. [T-0859]: the awakening's light and the sites' answers, then a Tell's, then the first showing.
3. The smokes, the guards, a run on `scrivi-vm`, the Mac suite; then the live pass on `scrivi-vm`.

## Progress log

- **2026-12-13** — Planned (user, 2026-12-13: *"Plan S5"*): findings 1–8, Q1–Q9, T-0858–T-0859 filed in the backlog.
- **2026-12-13** — ✅ Q1–Q9 ruled as recommended (user, 2026-12-13: *"As recommended"*). Q2: 30 fps for the tree's motion on Linux; the Mac's breeze stays at 20.
- **2026-12-13** — 🟡 activated (user, 2026-12-13: *"Activate and implement"*); T-0858, T-0859 → `Task-active.md`.
- **2026-12-13** — **Q4, the frame cost measured** on `scrivi-vm` (aarch64 VM, software raster), the tree drawn in motion at 1280 × 860,
  the mean of 20 frames: **Simple 14.7–14.9 ms · Balanced 27.8–29.6 ms · Rich 38.7–39.3 ms** (`hall_smoke` §13 prints it). ⚠️ So
  on this VM a full-window Balanced tree sits at the 28 ms pressure line and Rich over it: under Q4 the moving tree may drop a
  detail (Rich → Balanced, Balanced → Simple) until the Hall is next shown. Keeping the layer between frames saved nothing, so it was
  not kept; the cost is the drawing.
- **2026-12-13** — 🟠 **T-0858, T-0859 Implemented - Not Verified.** `hall_smoke` §13: the Mac's gust table (24 slots, run from the Mac's
  own `Breeze`) matches; roots and trunk never move; stillness between gusts; loose leaves let go once and all is still after;
  pressure once; Ambient Activity kept and reset by Restore Hall Defaults (§12's checks updated); a Tell's awakening plays on its
  tab; the first showing at 30 fps, ended by a key, once a launch; Reduce Motion stills it all; a gust brings 30 fps frames; Rest
  ends the gusts; hidden, no frames. **All 53 Linux smokes pass on `scrivi-vm`; the guards are clean.** No Mac code changed; the
  Mac suite not rerun. ⚠️ Not checked: a window covered by another (as S4's AC5); the motion's look — that is the live pass.

- **2026-12-13** — ✅ **The live pass passes all nine steps** (user, 2026-12-13: *"SP-283 Live Pass passes all Steps (1-9)."*), on `~/Dev/Scrivi` built from commit `7efa6296`. Awaiting CI, then verification.

- **2026-12-13** — ✅ **Closed** (user, 2026-12-13: *"Close now"*): T-0858, T-0859 ✅ Verified. LH12, LH13 ticked; LH14 waits for CI.

## Live pass (on `scrivi-vm`, after your push: `~/Dev/Scrivi`, `build-native/platforms/linux/scrivi_linux`)

Set the variables in the desktop icon's `Exec=` line, as for SP-282: `Exec=env SCRIVI_HALL_BREEZE=often SCRIVI_HALL_DATE=… /home/justgus/Dev/Scrivi/build-native/platforms/linux/scrivi_linux`.
`SCRIVI_HALL_BREEZE=often` brings a gust about every 8 seconds; without it, Calm is one every minute or two.

1. With `SCRIVI_HALL_BREEZE=often` only, launch and open the Hall on a pen name's tab. **The first showing:** a light rises from the
   roots' tips up the trunk and out through the branches, and the Weave draws itself in, about 2.4 s.
2. Quit, relaunch, open the Hall, and press a key (or click) while it plays: it ends at once, at rest. Go to the Keep and back: it
   does not play again.
3. Watch the tree: in each gust the branches sway, the twigs most, carrying their leaves; **the roots and the trunk never move**; the
   leaves flutter. Between gusts nothing moves.
4. `SCRIVI_HALL_DATE=2026-10-28`: in the gusts, a few leaves let go, drift and tumble down to the roots and fade. They do not come
   back on the branch.
5. `SCRIVI_HALL_DATE=2026-01-15`: the bare twigs shiver briefly; the branches do not sway.
6. Settings ▸ Hall ▸ Tree ▸ **Ambient Activity**: Still — no more gusts; Lively — stronger. **Rest** stills the breeze too.
   **Restore Hall Defaults** puts it back to Calm.
7. Change a work in the Keep and **Tell this story…**: the Hall is shown, that pen name's tree awakens, and the Weave pulses at the new
   cover. Tell it again unchanged: nothing awakens.
8. Turn **Reduce Motion** on: no gusts; a new Tell's cover appears with no awakening; after a relaunch, no first showing.
9. During a gust, go to the Keep (or minimize the window) and come back: the tree is at rest, every leaf the season holds on it.

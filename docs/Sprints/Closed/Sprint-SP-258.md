---
sprint: SP-258
epic: EP-066
status: Closed
platform: Linux
created: 2026-12-02
---

# SP-258 — `[Linux]` [EP-066] S5a: the Ground, the Awakening, Settings ▸ Keep, Reduce Motion

**Status:** ✅ **CLOSED** 2026-12-02 (user, 2026-12-02: *"Close SP-258"*) — AC1–AC5 met; the live pass ✅ steps 1–11 on `scrivi-vm` (user, 2026-12-02: *"committed pulled and built. steps 1-11 pass."*). AC6: ⚠️ **CI fixed at close, ✅ confirmed: CI ✅ green on `0f0d352` (runs 46990773445 Linux App, 46990773496 ScriviCore, 46990773530 Apple) (EP-066 Audit Check F2):** Linux CI (Qt 6.4) failed on `f201b65` — `QTimeZone::UTC` is Qt 6.5+ (`KeepGround.cpp:224` → `Qt::UTC`) — and on SP-257's `e466b87` — `keep_smoke` §9's drop onto the Shelf released the instant the Shelf began to open (the drag now pauses until it is open; 3/3 on `scrivi-vm`). Apple CI ✅ on both. Activated 2026-12-02 (user: *"Implement SP-258"*). Planned 2026-12-02 (user, 2026-12-02: *"Plan S5"*). Q1–Q10 ruled as recommended (user, 2026-12-02: *"As recommended"*).
**Epic:** [EP-066] → [`../Epics/Epic-EP-066.md`](../../Epics/Closed/Epic-EP-066.md) — S5a of S5 — split in two by Q1 (ruled), so Epic Q9 is now six Sprints. This half
closes **L12** and the Ground half of **L11**, and finishes **L13** (Reduce Motion; nothing drawn while unseen). Feeds L14.
**Carries:** [T-0758] the Ground: the render study, drawn, alive, recomposing · [T-0759] the Awakening · [T-0760] Settings ▸ Keep
and At startup · [T-0761] Reduce Motion and drawing only while seen.
⏩ **S5b** (planned after this one, Q1) carries the Weave: the crossing order into the core with the Mac adopting it (Epic Q2), the
Weave drawn over the Ground, its answer to the hand, and its part of the Awakening.
**Reference:** the closed Apple Sprints [SP-252] (Q1–Q11, R2-Q1, R2-Q2) and [SP-253], as built after their live passes
(`Inkwyn/Views/KeepGround.swift`, `KeepModel.swift`'s Ground section, `KeepArtwork.swift`'s `KeepSettingsView`,
`AuthorshipViews.swift`'s `GeneralSettingsView`).
**Size:** L. **No core change:** `scrivi_keep_ground` and `scrivi_keep_weave` are bound and smoke-tested since S1
(`ScriviBridge::keepGround` / `keepWeave`).

---

## What reading the code found (2026-12-02)

- **The core describes and the app draws** (SP-252 Q2). `scrivi_keep_ground {membership, complexity}` returns the Ground's base for
  the works ON the Keep (never the Shelf): primitives back to front — circles, interrupted and segmented rings, eccentric rings,
  arcs, satellite rings, orbits with a bead, radial marks — each with its drift, rotation and breathing phases, and optional links.
  The same membership gives the same base; the empty Keep has its own, richer one. The Mac's `GroundRenderer` (≈ 120 lines) draws
  it: fine lines, no fill, in one ink (light: a soft sepia; dark: a muted pale green) at the Prominence's opacity (Faint 0.22 ·
  Normal 0.34 · Strong 0.48; the empty Keep ×1.35, at most 0.5).
- **Its motion is a function of time** — nothing per frame is kept. `GroundClock` runs a 240 s cycle that RESTS (all still) for its
  last 30 s, counted from the reference date (2001-01-01), so two machines at the same moment show the same phase. Activity scales
  it: Still 0 · Calm 1 · Lively 2.5. The Mac draws at most 20 fps and pauses when nothing would move.
- **A membership change** (admit, shelve, return, remove; never a cancelled Shelf drag) turns the old base into the new over
  1.2 s: what persists glides, what is new grows, what leaves fades. It animates then even at Rest.
- **The Awakening** (R2-Q1, R2-Q2): at the Keep's first presentation in each launch, about 2 s and never blocking — the Ground's
  lines sweep round from their starts, staggered from the centre out, and the Folios fade up and settle from slightly smaller,
  staggered. A click, a drag or a key ends it there. Reduce Motion: the finished Keep at once.
- **The Mac's Settings ▸ Keep:** Ground (Activity, Prominence, Complexity) · Weave (Activity, Density, Responsiveness) · Rest ·
  Shelf side · Glyph Style · **Restore Keep Defaults** (this section only — never artwork, arrangement or History). Each change
  shows at once. **Settings ▸ General ▸ At startup:** Resume previous workspace (default) · Return to previous destination · Always
  begin in the Keep. Resume brings back the project windows; the first two bring back the last destination.
- **Linux today:**
  - `KeepSurface::paintEvent` fills a warm-grey gradient (your ruling of 2026-11-02, so the Keep window cannot be taken for a
    project window on GNOME) and draws the Folios on it. No Ground.
  - `keep-preferences.json` exists (SP-256 Q5) and holds Organize's choices and `artworkStyle`; nothing else reads it.
  - Edit ▸ Settings… (`SettingsDialog`, `AuthorshipDialogs.cpp`) has one tab, Pen Names.
  - Startup always restores `session.ini`'s projects (`AppEnvironment::restoreSession`); **the destination is not remembered.**
  - **Four animations always run**, each marked `shortcut:` until this Sprint: the glide (`LandingWindow.cpp:331`), growth
    (`KeepModel.cpp:368`), the Shelf morph and the drawn-in (`KeepModel.cpp:1169`).
- **The Mac's Ground study** exists (`ScriviInteropTests` `KeepShellTests`, gated): three memberships × three complexities, light
  and dark. It can write the same images for Linux to sit beside, as S4's did.

## Questions — ✅ ruled 2026-12-02, all as recommended

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two** (Epic Q9 put the Ground, the Weave, the Awakening, Settings and the crossing endpoint in one). | **Two, as the Mac did** (SP-252 / SP-253). **This one (S5a):** the Ground, the Awakening (Ground and Folios), Settings ▸ Keep and At startup, Reduce Motion, drawing only while seen. **S5b:** `scrivi_keep_weave_crossings` in the core with the Mac adopting it (Epic Q2), the Weave, its response, its part of the Awakening and its three settings. Amends Epic Q9 from five Sprints to six. |
| **Q2** | **The render study.** | **First, as in S4:** the Mac's study writes each image to a file; Linux renders the same bases (empty, one, six works × Simple · Balanced · Rich, light and dark, at a fixed time) with `QPainter`; side by side at real size, with a difference figure. ⏸ **Your eye decides** before T-0759. The Linux images sit on Linux's warm-grey backdrop, which stays (your 2026-11-02 ruling) — the Ground is drawn over it. |
| **Q3** | **How Linux draws it.** | In `KeepSurface::paintEvent`, under the Folios, from a new `KeepGround.{hpp,cpp}` — the Mac's `GroundRenderer` and `GroundClock` translated, with their constants named alike. A 50 ms `QTimer` (20 fps) runs only while something moves (Q9). It never takes input: the bare Keep's context menu keeps working. |
| **Q4** | **A membership change.** | **As the Mac:** the old Ground turns into the new over 1.2 s (persisting primitives glide, new ones grow, departing ones fade), even at Rest. A cancelled Shelf drag changes nothing. Reduce Motion: the new one simply appears. |
| **Q5** | **The Awakening.** | **As R2-Q2, without the Weave (S5b adds it):** at the Keep's first presentation in each launch, once its works are read; about 2 s; the Ground's lines sweep round from the centre out while the Folios fade up and settle, staggered. A click, a drag or a key ends it there. Not when the launch opens on the Hall, Arcade or Trunk: it plays when the Keep is first shown. Reduce Motion: the finished Keep at once. |
| **Q6** | **Reduce Motion on Linux** (Epic Q3, ruled: GNOME's `enable-animations`, plus a setting). | Read `org.gnome.desktop.interface enable-animations` with `gsettings get` at launch and whenever the Keep window is activated (no new library; no `gsettings` → animations on). **Reduce Motion** is also a switch in Settings ▸ Keep. Either one stills everything: the glide, growth, the morph, the drawn-in, the Ground's motion and recomposition, the Awakening — each shows its final state. The four `shortcut:` comments go. |
| **Q7** | **Settings ▸ Keep on Linux.** | A **Keep** tab in Edit ▸ Settings…: **Ground** — Activity (Still · Calm · Lively), Prominence (Faint · Normal · Strong), Complexity (Simple · Balanced · Rich); **Rest**; **Reduce Motion** (Linux only — the Mac uses its system switch); **Shelf** — On the Left / On the Right; **Artwork** — Glyph Style; **Restore Keep Defaults** (this tab only). Defaults: Calm, Normal, Balanced, Rest off, Reduce Motion off, the right, Any. Kept in `keep-preferences.json`; each change shows at once. The Weave's three controls come with S5b. |
| **Q8** | **At startup.** | A **General** tab in Settings… with the Mac's three choices, default **Resume previous workspace**: Resume = today's restore plus the last destination; Return to previous destination = the destination, no projects; Always begin in the Keep = neither. Linux starts remembering the destination. Both go in `keep-preferences.json` (`startup`, `destination`). `SCRIVI_NO_RESTORE` and an offscreen run still restore nothing. |
| **Q9** | **Drawing only while seen** (L13, AC13). | The Ground's timer runs only when all hold: the Keep window is exposed and not minimized, the app is active, the Keep (not Hall, Arcade or Trunk) is showing, and something moves — Activity not Still and no Rest and no Reduce Motion, OR a recomposition or the Awakening is under way. Otherwise no frames at all. Input never waits for a frame. |
| **Q10** | **Tests.** | `keep_smoke` §11 (offscreen, wrapped): the Ground's base fetched for the presented membership; shelving recomposes it and a cancelled drag does not; the Ground drawn on screen (ink present on the backdrop); every setting persisted and shown at once; Restore Keep Defaults resets only its tab; the timer stops at Rest, under Reduce Motion, on another destination and when hidden; the Awakening ends on a key; Reduce Motion makes the glide, growth and drawn-in final at once; the three startup choices. A mutation check on the frame gate. |

## Acceptance criteria

- [ ] **AC1** — [T-0758] the render study, ruled by your eye before T-0759 (Q2). The Ground is drawn under the Folios, matching the
      Mac's for the same membership; it never takes input (Q3).
- [ ] **AC2** — [T-0758] it moves as the Mac's — the same clock, its rest, Activity — and recomposes over 1.2 s when the works on the
      Keep change; a cancelled Shelf drag changes nothing (Q4).
- [ ] **AC3** — [T-0759] the Awakening at the Keep's first presentation in each launch; a click, a drag or a key ends it (Q5).
- [ ] **AC4** — [T-0760] Settings ▸ Keep with every control in Q7, each shown at once and remembered; Restore Keep Defaults resets
      only that tab. Settings ▸ General ▸ At startup, its three choices behaving as Q8.
- [ ] **AC5** — [T-0761] Reduce Motion, from GNOME or the setting, shows every final state at once (Q6). No frame is drawn while the
      Keep cannot be seen or nothing moves (Q9). Input never waits.
- [ ] **AC6** — `keep_smoke` §11 as Q10; ctest green; a live pass on `scrivi-vm` in light and Dark Mode; CI green.

## Build order (once ruled)

0. **[T-0758] the study** (Q2): `KeepGround.{hpp,cpp}` (renderer and clock); a Linux study tool beside `artwork_study`; the Mac's
   study writing files; the side-by-side sheet. ⏸ Your eye.
1. **[T-0758]** the Ground in `KeepSurface`, its timer, recomposition.
2. **[T-0761]** Reduce Motion (GNOME, the setting) through the five animations; the frame gate.
3. **[T-0760]** the Keep and General tabs; `startup` and `destination`.
4. **[T-0759]** the Awakening.
5. `keep_smoke` §11; renders at real size in both appearances before the live pass.

## Progress log

- **2026-12-02** — planned (user, 2026-12-02: *"Plan S5"*). Q1–Q10 to rule.
- **2026-12-02** — Q1–Q10 ruled as recommended (user, 2026-12-02: *"As recommended"*). S5 is two Sprints; S5b is planned after this one. ⏸ Q2: the render study pauses for your eye before T-0759.
- **2026-12-02** — 🟡 activated (user, 2026-12-02: *"Implement SP-258"*); T-0758 step 0, the render study, first.
- **2026-12-02** — **[T-0758] step 0, the render study, done; ⏸ your eye.**
  - **Linux renderer:** `platforms/linux/src/KeepGround.{hpp,cpp}` — the Mac's `GroundRenderer`, `GroundStyle` (ink, Prominence,
    Activity) and `GroundClock` (240 s with a 30 s rest, from 2001-01-01 UTC) in `QPainter`. Lines are built as polylines (an arc
    sampled every ≤ 1.5 px) so a shape can be traced part-way by length for the Awakening, as the Mac's `trimmedPath`; a full ring
    is closed (no seam). Also `drawChange` (Q4's recomposition).
  - **The study:** the Mac's existing study's memberships (the empty Keep, three works, eight works — not "one, six" as Q2 said) ×
    Simple · Balanced · Rich × light and dark × t = 0 and t = 100 s, 800 × 500 on the Mac study's backdrop: Mac by the new gated
    `groundParity()` (`ScriviInteropTests`), Linux by `scrivi_linux_artwork_study <out> ground`, which also draws eight works over
    the Linux Keep's own backdrop (`keep-light/dark.png`).
  - **Difference** (36 pairs): mean |Δ| **0.195 / 255**; pixels off by more than 8 levels 0.75 %, by more than 32 levels **0.004 %**;
    worst pixel 58 — line antialiasing only (the empty Keep, which has the most lines, is the highest at 0.5). The motion at t = 100
    matches as closely as t = 0.
- **2026-12-02** — the study passed (user, 2026-12-02: *"Study passes, continue"*). **[T-0758]–[T-0761] built → 🟠 Implemented - Not Verified.**
  - **[T-0758] the Ground** (`KeepSurface`): painted over the backdrop, under the Folios; takes no input. `KeepModel::refreshGround()`
    asks the core (off the UI thread) when the works ON the Keep or Complexity change — keyed by the sorted ids, so a cancelled
    Shelf drag asks nothing. A change keeps the old base and draws `KeepGround::drawChange` for 1.2 s (smoothstep), even at Rest.
  - **[T-0761] the frame gate:** a 50 ms timer (20 fps) runs only while the Keep is shown, its window exposed and not minimized,
    the app active, AND something moves (Activity > Still and not resting and not Reduce Motion, or a recomposition, or the
    Awakening). **Reduce Motion:** the setting, or GNOME's `org.gnome.desktop.interface enable-animations` (read with `gsettings`
    off the UI thread, again whenever the app becomes active). Under it: no Ground motion, no recomposition, no glide, no growth
    (two states), no drawn-in, no Awakening, no Morph between destinations — each final state at once.
  - **[T-0760] Settings:** `KeepSettings.{hpp,cpp}` adds a **General** tab first (At startup: Resume previous workspace · Return
    to previous destination · Always begin in the Keep) and a **Keep** tab last (Ground Activity / Prominence / Complexity; Rest
    and Reduce Motion with their captions; Shelf side; Glyph Style; Restore Keep Defaults) to Edit ▸ Settings…. Each change
    shows at once and lands in `keep-preferences.json`. The destination is remembered (`destination`); `main.cpp` restores the
    open projects only under *Resume previous workspace*. Restore Keep Defaults clears only the Keep tab's keys.
  - **[T-0759] the Awakening:** at the Keep's first presentation in each launch, 2 s: the Ground traces from the centre out over
    1.6 s; the Folios arrive from 0.35 s, staggered, fading up from 92 % size. A key or a click anywhere ends it.
  - **Tests:** `keep_smoke` §11 (Q10) — the Ground is the core's; the timer runs; a cancelled drag leaves the Ground alone; shelve
    and return each recompose, then stop; both tabs and every control; Still draws no frames; Prominence shows; Complexity asks
    the core again; Rest; Reduce Motion (no glide, no draw-in, growth in two states); Restore Keep Defaults touches only its tab;
    no frames on the Hall or while hidden; the three startup choices; the Awakening and a key ending it.
    **Mutations, each failing §11 as it should:** the gate ignoring sight; the glide, the growth and the drawn-in each ignoring
    Reduce Motion. **On `scrivi-vm` (scratch copy):** ctest **935/935** before §11; `keep_smoke` with §11 passes. ⚠️ Its
    cancelled-drag check was flaky (1 in 10): the drop landed on the wider open Shelf; the drag now goes back far left, and it
    passed after. §9's like-shaped drag was left as it is.
  - ⚠️ **Not run since the last changes:** the full ctest, CI, the Mac interop suite (only the gated `groundParity()` study was
    added and run). Renders at real size in Dark Mode were not looked at — the live pass is the check.
- **2026-12-02** — ✅ live pass steps 1–11 on `scrivi-vm` (user, 2026-12-02: *"committed pulled and built. steps 1-11 pass."*).
- **2026-12-02** — ✅ **closed** (user, 2026-12-02: *"Close SP-258"*). ⚠️ **CI fixed at close, ✅ confirmed: CI ✅ green on `0f0d352` (runs 46990773445 Linux App, 46990773496 ScriviCore, 46990773530 Apple) (EP-066 Audit Check F2):** Linux CI (Qt 6.4) failed on `f201b65` — `QTimeZone::UTC` is Qt 6.5+ (`KeepGround.cpp:224` → `Qt::UTC`) — and on SP-257's `e466b87` — `keep_smoke` §9's drop onto the Shelf released the instant the Shelf began to open (the drag now pauses until it is open; 3/3 on `scrivi-vm`). Apple CI ✅ on both.

## Live pass — `scrivi-vm` (✅ 1–11, 2026-12-02) — light, then Dark Mode

Pull, build and start Inkwyn from the Desktop icon, as before. Have at least three works on the Keep.

1. **The Ground is there.** Look behind the Folios: fine circles, rings and arcs in one soft colour (light: brown-ish; dark: pale
   green). They never get in the way — click and drag a Folio as usual. Watch for half a minute: the lines drift and turn slowly.
   (For 30 s out of every 4 minutes they rest and stand still — that is meant.)
2. **The Awakening.** Quit Inkwyn and start it again. When the Keep first shows, for about two seconds the lines draw themselves
   in from the middle outwards and the Folios fade in, growing a little. Quit and start again; this time press a key (Shift) at
   once: everything jumps to its finished look.
3. **It changes with the works.** Right-click a Folio → put it on the Shelf. Over about a second the lines rearrange — some
   slide, some fade out, new ones grow. Drag it back onto the Keep: they rearrange again. Now drag a Folio toward the Shelf and
   drop it back where it was: the lines do NOT change.
4. **Settings open.** Open the Keep's menu → **Inkwyn Settings…**. The tabs are **General**, **Pen Names**, **Keep**, in that
   order, and General is the one showing.
5. **The Keep tab, each change at once.** Click **Keep**. Move the window so you can see the Keep behind it. Then:
   - **Activity: Still** — the lines stop moving. **Lively** — they move faster. Put it back to **Calm**.
   - **Prominence: Strong** — the lines get darker. **Faint** — lighter. Back to **Normal**.
   - **Complexity: Rich** — more lines. **Simple** — fewer. Back to **Balanced**.
   - **Rest** on — the lines stand still. Off — they move again.
   - **Shelf: On the Left** — the Shelf moves left. Back to **On the Right**.
6. **Reduce Motion (the setting).** Tick **Reduce Motion**. The lines stop. Put a Folio on the Shelf and take it back: the
   lines and the Folio jump straight to where they end — nothing slides or grows. Untick it.
7. **Restore Keep Defaults.** Change Activity to Lively and Prominence to Strong, and on **General** pick *Always begin in the
   Keep*. Go back to **Keep** and press **Restore Keep Defaults**: the Keep tab goes back to Calm / Normal / Balanced, Rest and
   Reduce Motion off, Shelf on the Right. Click **General**: *Always begin in the Keep* is still picked (the button leaves it
   alone). Close Settings.
8. **At startup.** With *Always begin in the Keep* picked: go to the Hall, quit, start again — you are in the Keep. In Settings
   ▸ General pick *Return to previous destination*: go to the Hall, quit, start again — you are in the Hall. Pick *Resume
   previous workspace*: open a project, quit (leave it open), start again — the project opens again, as before this Sprint.
9. **Reduce Motion (the desktop).** Open Ubuntu's **Settings** app → **Accessibility** → turn on **Reduce Animation** (on some
   versions: **Seeing** → **Animation Effects** off). Click back into Inkwyn. The Keep's lines stand still, and moving a Folio to
   the Shelf and back jumps at once, as in step 6. Turn the desktop's animation back on.
10. **Nothing drawn when unseen.** Leave the Keep with Activity Calm. In a Terminal, run `top -p $(pgrep -f -n Inkwyn)` and note
    its CPU. Minimize Inkwyn: CPU falls to about 0. Restore it, go to the Hall: about 0 again. Back to the Keep: a little again.
    Press `q` to leave `top`.
11. **Dark Mode.** Switch Ubuntu to Dark (Settings → Appearance), and repeat steps 1, 3 and 5 (Prominence only). The lines are a
    muted pale green and still faint enough to read the Folios over.

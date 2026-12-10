---
sprint: SP-275
epic: EP-064
status: Closed
platform: Apple
created: 2026-12-09
---

# SP-275 — `[Apple]` [EP-064] S8: the celestial Ground drawn — the sky in the Arcade, its light on the arches, Settings ▸ Arcade's sky

**Status:** ✅ **CLOSED** 2026-12-09 (user, 2026-12-09: *"Close SP-275"*). Active 2026-12-09 (user, 2026-12-09: *"Implement SP-275"*). Planned 2026-12-09 (user, 2026-12-09: *"Please plan S8"*) — ✅ Q1–Q12 ruled as recommended (user, 2026-12-09: *"As recommended"*).
**Epic:** [EP-064] → [`../../Epics/Epic-EP-064.md`](../../Epics/Closed/Epic-EP-064.md) — S8, **the Epic's last** (Q1): **A13** (the celestial
Ground drawn), **A14** (Settings ▸ Arcade), and the closing **A15** sweep. Draws what SP-274's render study ruled (user, 2026-12-09:
*"Looks right"*) from `scrivi_arcade_sky`.
**Carries:** [T-0831] the sky as the Arcade's Ground, lighting the arches, covers and Weave · [T-0832] Settings ▸ Arcade's sky
controls and the reference picker · [T-0833] the acknowledgements owed for the sky data · [T-0834] A15 across the Arcade, and CI.
**Authority:** Revision 0.4 — Architecture §5.4 (A01–A02.8), **§5.5** (A03: *"Lighting varies continuously dawn/day/dusk/night, with
warm low-angle light, directional highlights and corresponding soft architectural shadows; lunar illumination cool/subdued. Ground's
lighting informs Weave and literary Group rendering while preserving distinct layers … Application light/dark appearance independent
of celestial time … Never recolor or obscure original covers to the point of illegibility. Settings: Celestial Environment (Earth
initially), Geographic Reference, Celestial Prominence, Illumination Strength, Shadow Strength, Show Constellations (C), Rest
Celestial Motion … Rest suspends presentation animation, not underlying astronomical clock. Resume reconciles to actual state."*);
Acceptance **AC-A16**; Epic **A13–A15**; SP-274 Q6–Q11 and its ruled study; `third_party/README.md` (the credits owed).
**Size:** L — a sky layer and a lighting pass over the existing arches on three platforms; a Settings section with a place search;
two About surfaces; an Epic-wide sweep.

## What reading the code found (2026-12-09, after SP-274)

1. **The Arcade is not the study's composition.** The study stood three arches on a horizon. The real Arcade is **rows of arches
   that wrap and scroll** (`ArchRows`, `ArcadeView.swift:245`) over a **fixed** background (`ArcadeView.swift:63`: a plain
   `Rectangle().fill(.background)` and the Weave). There is no ground line the arches stand on.
2. **The stone follows the theme today**: `ArchView` picks a light or dark stone and edge by `colorScheme` (`ArcadeView.swift:363`).
   A03 makes the sky independent of the theme, and the ruled study lit the stone by the sky.
3. **Rest is already read** (`ArcadeModel.restKey`, honoured by the Weave) but has **no control** in Settings ▸ Arcade
   (`ArcadeView.swift:1373`); the Hall's and the Keep's sections each have one (`HallTree.swift:858`, `KeepArtwork.swift:229`).
4. **The Hall shows the pattern for a clock-driven Ground**: it reads the season on appearing and every ten minutes while the scene
   is active (`HallTree.swift:680–690`), and draws nothing while hidden.
5. **Both About surfaces exist**: the Mac's standard panel with `credits` (`AboutView.swift:85`) and the iOS `AboutView`. Neither
   credits the sky data yet; SP-274 left that owed before TestFlight.
6. **CI exists** for the core, Apple and Linux (`.github/workflows/`).

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-09: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint.** | **One** — it is the Epic's last; the A15 sweep closes it. |
| **Q2** | **Composition** (finding 1). | **The sky fills the window, fixed**, behind the scrolling arches; a **low horizon** — the bottom ~10 % a ground wash, lit by the key light — fixed too. The bodies at their places behind everything. **The arches cast soft drop shadows** away from the light (not shadows on a ground they don't stand on): offset by the light's azimuth, longer as it lowers, strength by `directional` × Shadow Strength. The Weave stays between the sky and the arches (its layer today). |
| **Q3** | **The view** (S7 Q11's frame). | It **faces the equator** — south in the north, north in the south; the simplified sky faces south. **240° of azimuth across the width at any aspect** (so mid-latitude summer sunrises and sunsets stay in view), altitude 0–90° up the sky; the Sun and Moon keep their **painted round size** whatever the aspect. A body outside the span shows only its glow at the edge. |
| **Q4** | **Stone, covers, chrome** (finding 2, A03). | **The stone is lit by the sky, not the theme**, as the study: one stone colour × the light's colour and level, the side towards the light brighter, the far side shaded by `directional`, with a **floor** so an arch is always clearly seen at night. **Covers as ruled: tinted ≤ 15 %, never below 85 % brightness.** **Plates, titles, selection, controls and menus follow the theme.** |
| **Q5** | **The Weave over a sky** (*"informs Weave … while preserving distinct layers"*). | The Weave keeps its colours, and **picks its light or dark palette by the sky's brightness** (the light's intensity), not the theme — so it reads against what is actually behind it; its threads take the light's tint at ≤ 10 %. The Keep's and Hall's Weaves are unchanged. |
| **Q6** | **The clock and motion** (S7 Q10; A15). | Ask the core **once a minute**, on appearing, on wake and on Resume; **a one-second crossfade** between states, so no minute step shows. **Twinkle:** a slow, slight brightness drift on a few stars, the sky's only ambient motion. **Rest and Reduce Motion** stop the twinkle and the crossfade — the sky still follows the clock, each minute's state shown as it is. **Nothing is drawn while the Arcade is hidden**; on return it shows the present sky (*"Resume reconciles"*). |
| **Q7** | **Settings ▸ Arcade ▸ Sky** (A14). | **Celestial Environment:** Earth (the only entry, its place kept for D-01). **Geographic Reference:** *None — simplified* (the default) · a **place** (a search field over `scrivi_arcade_sky_places`) · **coordinates** (latitude and longitude fields); under it, *"Simplified: sunrise 06:00, sunset 18:00, the Moon's real phase"* while none is set; and S7 Q6's alternative as a one-click **"Use <your time zone's city>"**, never assumed. **Celestial Prominence:** Subtle · Normal · Vivid. **Illumination Strength** and **Shadow Strength:** Off · Low · Normal · High. **Show Constellations:** off. **Rest** (its first control). **Restore Arcade Defaults** resets these with the rest. Per device, in `UserDefaults` (`scrivi.arcade.sky.*.v1`), as the Arcade's other settings; changes show at once. |
| **Q8** | **Prominence's and the strengths' meaning.** | Prominence scales the painted bodies (0.75 · 1 · 1.25) and the sky's saturation; the glow with them. Illumination scales how far the light colours the **stone and ground** (0 · ½ · 1 · 1¼); covers keep their 15 % cap whatever it is. Shadow Strength scales the shadows' opacity (0 · ½ · 1 · 1½). |
| **Q9** | **Acknowledgements** (owed by SP-274). | One text, `Acknowledgements` in Swift, shown by **the Mac's About panel** (its `credits`, under the stanza) and by an **Acknowledgements** button in the iOS `AboutView`: the Bright Star Catalogue's credit (Hoffleit & Warren; NASA ADC) and **the d3-celestial BSD-3 notice in full**; the tz database named (public domain, no notice required). |
| **Q10** | **VoiceOver and the sky.** | The sky stays out of the hit path but is **one VoiceOver element**: *"Sky: dusk. The Moon, waxing crescent, low in the west."* (twilight, the Moon's phase name and place by compass point; *"simplified"* when it is). Read from the same result; updated with it. |
| **Q11** | **The A15 sweep** (the Epic's last criterion). | **T-0834, read then fix:** every Arcade and Reader gesture listed with its command (menu, keyboard or toolbar); VoiceOver names on works, Collections, marks, side tabs and the sky; Reduce Motion showing final states in the Arcade, carousels, Reader and sky; nothing animating while hidden. Gaps found are filed as Issues **in this Sprint** and fixed. **CI green** on the core, Apple and Linux workflows at the close. ⚠️ Not an Audit, and not the Epic-close Audit Check, which follows separately. |
| **Q12** | **Platforms.** | Mac, iPad, iPhone. visionOS: the stubs it has. Linux after (R4): the core's sky is already there for it. |

## Acceptance criteria

- [ ] **AC1** — [T-0831] the sky as the Arcade's fixed Ground (Q2, Q3), the arches lit and shadowed by it, covers within the cap,
  chrome following the theme (Q4), the Weave's palette by the sky (Q5); the clock, crossfade, twinkle, Rest, Reduce Motion, hidden
  (Q6); VoiceOver's sky (Q10); AC-A16: dark and light at noon and midnight, all legible, the light coherent.
- [ ] **AC2** — [T-0832] Settings ▸ Arcade ▸ Sky (Q7, Q8): each control applied at once; the place search; coordinates refused
  outside ±90°, ±180°; the simplified note; Restore Defaults; interop tests on the settings' effect.
- [ ] **AC3** — [T-0833] the acknowledgements on the Mac and iOS (Q9).
- [ ] **AC4** — [T-0834] A15: the sweep's list in this Sprint, its gaps fixed as Issues; CI green (Q11).

## Not in this Sprint

Custom skies in Worlds (D-01); weather, clouds, eclipses, planets; the Keep's or the Hall's Grounds lit by a sky; the Linux Arcade
(R4); visionOS; the Epic-close Audit Check (it follows).

## Build order

1. [T-0833] `Acknowledgements` and the two About surfaces — small, and it unblocks TestFlight's debt.
2. [T-0831] `ArcadeSkyLayer` (the study's renderer lifted into `Inkwyn/Views/`, in `Inkwyn.xcodeproj` for all three targets): the
   sky, bodies, stars, constellations, the ground wash; `ArcadeModel.sky` on the minute clock; the arches' lighting and shadows;
   the covers' cap; the Weave's palette; VoiceOver.
3. [T-0832] the Sky section and the reference picker.
4. [T-0834] the A15 sweep; its Issues; CI. Then the live pass.

## Live pass (Mac, then iPad and iPhone) — ✅ passed

1. With no reference: the Arcade shows a sky for the local hour, and Settings ▸ Arcade ▸ Sky says *Simplified*. Choose *Use <your
   city>*: the sky changes to the actual one; the note goes.
2. At night (or launched with `SCRIVI_HALL_DATE`, the Hall's test clock, e.g. `2026-12-16T19:00`): stars; a Moon at its phase, lit on the side towards the Sun; the arches cool and
   dim but clearly seen; their shadows faint, or none with the Moon down.
3. In daylight: warm stone on the Sun's side, soft shadows falling away from it. Switch light ↔ dark mode: the sky does not
   change; the plates, titles and controls do; every cover and title is legible.
4. Scroll the arches: the sky, horizon and Weave stay; the shadows go with their arches.
5. Settings: Prominence Vivid → larger, richer bodies; Illumination Off → plain stone; Shadow Strength Off → none; Show
   Constellations → lines at night. Restore Arcade Defaults → all back, simplified again.
6. Rest: the twinkle stops; leave it a few minutes — the sky still moves on. Reduce Motion: the same, with no crossfade.
7. Hide the Arcade (another destination, or minimise) for a while and return: the present sky, at once.
8. VoiceOver: the sky reads its twilight and the Moon; works, Collections and marks read their names.
9. About (Mac panel; iOS Acknowledgements): the star catalogue's credit and the BSD notice.

## Progress

- 2026-12-09 — Planned (user, 2026-12-09: *"Please plan S8"*). IDs from `next-id.py`: SP-275, T-0831–T-0834. Q1–Q12 to rule.
- 2026-12-09 — ✅ Q1–Q12 ruled as recommended (user, 2026-12-09: *"As recommended"*): one Sprint, the Epic's last; the sky fixed behind the scrolling arches with a low lit horizon, drop shadows away from the light; facing the equator, 240° across; the stone lit by the sky with a floor, covers capped, chrome by the theme; the Weave's palette by the sky; the minute clock with a crossfade and a twinkle, both stopped by Rest and Reduce Motion; Settings ▸ Arcade ▸ Sky as listed; the acknowledgements on both About surfaces; the sky one VoiceOver element; the A15 sweep with its Issues here, CI green.
- 2026-12-09 — 🟡 Activated (user, 2026-12-09: *"Implement SP-275"*); T-0831–T-0834 in Task-active.
- 2026-12-09 — 🟠 **Implemented - Not Verified** (user, 2026-12-09: *"Implement SP-275"*). Built in the planned order:
  - **T-0833**: `Acknowledgements` in `AboutView.swift` — the Bright Star Catalogue's credit, the d3-celestial BSD-3 notice in full,
    the tz database named; on the Mac's About panel under the stanza, and an **Acknowledgements** sheet from the iOS About.
  - **T-0831**: `Inkwyn/Views/ArcadeSky.swift` (new; in `Inkwyn.xcodeproj` for the Mac, iOS and visionOS): `ArcadeSkyLayer` (the
    study's painter, lifted), `SkyFrame` (Q3: facing the equator, 240° across, 0–90° up, the bodies' painted size by the shorter side),
    `ArcadeLighting` (Q4, Q5, Q8), `SkyDescription` (Q10). `ArcadeModel.refreshSky()` / `sky` / `lighting` / `skyGeneration`.
    `ArcadeView.swift`: the sky behind the arches (Q2: the horizon band is the bottom 10 %); the stone from `lighting` with its lit
    face towards the light and a drop shadow away from it; covers `.colorMultiply` within the cap; the Weave's palette by the sky
    (`colorScheme` from `skyDark`) and its 10 % tint; plates, the empty Arcade's text and "Empty" on the theme's own backgrounds, so
    they read over any sky. The Rest key the Weave already read now also stills the twinkle.
  - **T-0832**: Settings ▸ Arcade ▸ **Sky** (Celestial Environment: Earth; Geographic Reference: None — Simplified / A Place / Coordinates,
    with *Use <your zone's city>*; Prominence; Illumination and Shadow Strength; Show Constellations) and a **Rest** section;
    Restore Arcade Defaults resets them with the rest. `scrivi.arcade.sky.*.v1`.
  - **T-0834**: the A15 sweep, below. ⚠️ Found and fixed: [I-0405] (the sky drew while covered), [I-0406] (the error message
    tap-only); and, for *"CI green"*, two Linux failures: [I-0407] (SP-274's `unix` variable, a GCC macro) and [I-0408] (SP-273's
    fifth relationship type against a Linux smoke test that restated four).
  - Deviation: **Celestial Environment** is shown, not chosen — Earth is its only entry (D-01), so it is a labelled value, not a picker.
  - Tests: `ArcadeSkyDrawnTests` (4: VoiceOver's words with waxing/waning about the 24 December full Moon; the cover cap, the night
    floor, the light's side, Off plain; coordinates refused, the store; the minute's new state). **ctest 1005/1005; Mac interop
    461/461; iOS 41/41; visionOS builds; `scripts/check-*.sh` clean.** ⚠️ **Linux not run** (VM unreachable; no Qt here): I-0407
    checked by compiling with the macros, I-0408 not run — the next push's CI is their test. CI on `aae5f75`: Apple ✅; core and
    Linux ❌ (I-0407, I-0408); the SP-273 core run's macOS jobs failed only because no runner was acquired.

### A15 sweep (T-0834) — the list

| Gesture or surface | Its command | ✓ |
|---|---|---|
| Tap a cover / plate — select; ⇧/⌘ extend | VoiceOver activates; the menu acts on the selection | ✓ |
| Double-click a cover — Read | Read / Resume (menu, VoiceOver action) | ✓ |
| Drag a work onto a Collection / a work | Move to Collection ▸, Copy to Collection ▸, New Collection… | ✓ |
| Drag to reorder | Move Earlier / Move Later | ✓ |
| Drag out to space | Stand Alone | ✓ |
| Tap empty space — deselect | Escape (`onExitCommand`) | ✓ |
| Tap the error message — dismiss | **was none** → a Button ([I-0406]) | ✓ fixed |
| Reader: bookmark, highlight, note, step marks, Marks, Find, zoom, undo | menu items with shortcuts; VoiceOver actions | ✓ |
| VoiceOver names | works (`spokenLabel`), Collections (plate), marks and their margin tabs (`spoken`), the sky (Q10) | ✓ |
| Reduce Motion | the Arcade's moves (`transaction`), the carousels (the shared presenter), the sky (no crossfade, no twinkle); the Reader has no animation | ✓ |
| Nothing animating while hidden | the Weave (occlusion); the sky — **was scene only** → occlusion too ([I-0405]) | ✓ fixed |
- 2026-12-09 — ✅ **Live pass: steps 1–9 pass** (user, 2026-12-09: *"Steps 1-9 pass. Today, however, I did not get to see the moon. It rose at 8:04 and set at 5:01 (New Moon)."*). Correct for the day: a New Moon is up only in daylight, beside the Sun, unlit — the painter draws no lit limb (`illuminatedFraction` ≈ 0) and no earthshine by day. ⚠️ The Moon's phase and lit side (step 2) were therefore not seen in the app; they were seen in SP-274's render study. A waxing crescent is in the evening sky from about 2026-12-11.
- 2026-12-09 — The sky follows the Hall's test clock (user, 2026-12-09: *"we could use that value set up in the hall"*): `HallModel.clock()` (`SCRIVI_HALL_DATE`, SP-265 Q12) is now shared, and `ArcadeModel.refreshSky()` asks for the sky at it — never a user setting, never the device's clock. ⚠️ The iOS scheme has `SCRIVI_HALL_DATE=2027-11-15` enabled, so the iOS Arcade shows that night's sky until it is changed or switched off.
- 2026-12-09 — ✅ **Closed** (user, 2026-12-09: *"Close SP-275"*), the test clock confirmed (user, 2026-12-09: *"That works.  Confirmed."*); T-0831–T-0834 ✅ Verified, archived to `Tasks/Verified/`; I-0405–I-0408 ✅ Verified, archived to `Issues/Verified/Issue-verified-0401-0410.md`. ⚠️ Linux not run: I-0407 and I-0408 rest on CI at the next push (reopen if it fails). EP-064's last Sprint: the Epic's Audit Check and completion next.

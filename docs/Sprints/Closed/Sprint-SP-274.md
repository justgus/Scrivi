---
sprint: SP-274
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-09
---

# SP-274 — `[Cross]` [EP-064] S7: the sky in the core — Sun, Moon, twilight, stars, and the render study

**Status:** ✅ **CLOSED** 2026-12-09 (user, 2026-12-09: *"Close SP-274"*). Active 2026-12-09 (user, 2026-12-09: *"Implement SP-274"*). Planned 2026-12-09 (user, 2026-12-09: *"Please plan S7"*) — ✅ Q1–Q12 ruled as recommended (user, 2026-12-09: *"As recommended"*).
**Epic:** [EP-064] → [`../../Epics/Epic-EP-064.md`](../../Epics/Closed/Epic-EP-064.md) — S7 of nine (Epic Q1, with S6b): **A11** (the actual
sky), **A12** (stars, if cheap) and A13's **render study, ruled first**. S8 draws the sky in the Arcade and adds Settings ▸ Arcade's
sky controls (A13, A14).
**Carries:** [T-0828] the sky in the core: the Sun, the Moon, twilight, the key light, the simplified cycle, reference places ·
[T-0829] stars: the catalogue decision, and constellation lines only if licensed · [T-0830] the render study.
**Authority:** Revision 0.4 — Architecture §5.4 (A01–A02.8: *"Compute terrestrial solar/lunar positions, local-date/seasonal
sunrise/sunset, phases and continuous twilight locally"*; *"Without location use an explicitly simplified local-clock cycle"*;
*"Do not develop a planetarium, custom star catalogue or orbital mechanics engine"*), §5.5 (A03, the light); Acceptance
**AC-A12–AC-A15** (AC-A16 is S8's); Decision Register **C-01** (stars only if cheap), **D-01** (the generalized boundary now,
authoring later), **O-07** (model, tolerances, time and observer); Tunables **TU-23**. Epic I-Q11 (the sky made in the core, a list
of bodies), I-Q12 (Meeus; a picked place or coordinates; the device's clock; never ask for location; the simplified cycle), I-Q13
(BSC to magnitude ~4.5, licence to confirm), I-Q14 (a render study ruled first). R1 (additive `scrivi_*`), R4 (Linux after).
**Size:** M — one pure module in the core with three small data tables, two additive endpoints, bindings; a render study in the
interop target. No app surface changes (that is S8).

## What reading the code found (2026-12-09, `main` at `ef857dc`)

1. **Nothing astronomical exists.** No Sun, Moon, Julian-date or time-zone code in `ScriviCore/` or `Inkwyn/`. The Arcade's
   Ground is a plain `Rectangle().fill(.background)` under the Weave (`ArcadeView.swift:63`, *"Q14: a plain Ground (the sky is
   S7–S8)"*).
2. **The pattern to follow is there twice.** `scrivi_keep_ground(inputJson)` and `scrivi_hall_tree` / `scrivi_hall_season`
   (`scrivi.h:1010–1042`) are pure, I/O-free endpoints whose output is **normative for every renderer**, so Linux draws what the
   Mac draws. The sky is the same kind of thing.
3. **The render studies are interop tests.** `groundStudy`, `weaveStudy`, `treeStudy` (`ScriviInteropTests.swift:10463…11131`)
   draw with SwiftUI `Canvas` into `ImageRenderer`, print each sheet as a base64 PNG and a time-lapse GIF. S7's study is one more.
4. **Rest is already read.** `ArcadeModel.restKey` (`ArcadeModel.swift:882`, *"in Settings with the sky (S8)"*) — the Weave
   honours it; the sky will too, in S8.
5. **The Mac has no `zone1970.tab`** (only `/usr/share/zoneinfo/zone.tab`), and iOS's sandbox gives no tz files at all. A list of
   places with coordinates must ship with the core.

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-09: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint, and where it stops.** | **One.** The core's sky, stars and the render study; ⏸ **the study pauses for your eye**, and S8 draws what you rule. Nothing in the app changes in S7. |
| **Q2** | **The call** (I-Q11, finding 2). | **`scrivi_arcade_sky(inputJson)`**, pure: `{instant (UTC, ISO-8601), utcOffsetMinutes (the device's, for the simplified cycle only), reference?: {latitude, longitude}, stars?: bool}` → `{environment: "earth", simplified, twilight: "day" \| "civil" \| "nautical" \| "astronomical" \| "night", bodies: [{id, kind: "sun" \| "moon", altitude, azimuth, angularDiameter, illuminatedFraction, brightLimbAngle}], light: {…} (Q8), stars?: [...] (Q9)}`. Degrees throughout; altitude is **apparent** (with standard refraction), so rising and setting are at −0.833° as almanacs give them. |
| **Q3** | **Model and tolerances** (O-07, AC-A12). | **Meeus, *Astronomical Algorithms*:** the Sun by ch. 25 (≈0.01°); the Moon by ch. 47's full term tables (≈10″ geocentric), **with topocentric parallax** (up to ~1°, which a painted Moon at the horizon would show). Tolerances in the tests: Sun alt/az **±0.05°**, Moon **±0.2°**, illuminated fraction **±0.01**, sunrise and sunset **±2 min**. **Fixtures** from **JPL Horizons** (observer tables), each recorded in the test with the query that produced it so anyone can re-run it. |
| **Q4** | **The cases** (AC-A13). | Midnight; each twilight; noon in June and December; a daytime Moon; the Moon below the horizon; new and full Moon; **polar day and polar night** (Longyearbyen, June / December: the Sun never sets / never rises, twilight as it is); the southern hemisphere; near the date line; **DST**: the core works in UTC, so the same instant across a clock change gives the same sky — a test pins that. |
| **Q5** | **Time and the reference** (I-Q12). | The core takes a **UTC instant and coordinates — never a time zone**. The app passes the device's clock. The reference is a **place from a list** or **typed coordinates**; it need not be where the writer is, and location permission is **never asked**. The list ships in the core: the tz database's **`zone1970.tab`** principal cities with coordinates (public domain, ~310 places), searched by **`scrivi_arcade_sky_places(inputJson)`** `{query}` → `{places: [{name, zone, countryCode, latitude, longitude}]}`. Settings uses it in S8. |
| **Q6** | **Without a reference** (I-Q12; ⚠️ AC-A13 says *"no fixed 6–18 assumption"*, which reads as applying to the referenced sky). | **As ruled in I-Q12:** an explicitly **simplified** cycle on the device's local clock — sunrise 06:00, sunset 18:00, an hour of twilight each side, a fixed noon height — with the **Moon's real phase** (the phase depends only on the instant) placed by that phase (a full Moon rises at 18:00). `simplified: true` in every result; S8's Settings says so. ⚠️ Alternative: S8's Settings *offers* the device time zone's city as a one-click reference — still never assumed. |
| **Q7** | **Several bodies** (D-01, AC-A15). | **The contract is a list**, and the renderer draws any list. The study feeds it a **hand-made test sky** (two suns, three moons, as JSON decoded by the same Swift type); **no test environment ships in the core**. Earth is the only environment a writer can choose. |
| **Q8** | **The light, in the core** (A03; finding 2). | The core returns one **key light** for the scene — `{source: "sun" \| "moon" \| "sky", azimuth, altitude, intensity 0…1, warmth −1 (cool) … +1 (warm)}` — from the Sun's altitude through twilight, then the Moon's by its altitude and phase, then starlight. **Normative**, so Linux lights the arches as the Mac does. Colours, gradients and shadows stay the renderer's. |
| **Q9** | **Stars** (C-01, AC-A14, I-Q13). | **The Yale Bright Star Catalogue (5th rev.) to V ≈ 4.5** (~900 stars: RA/Dec J2000, V, B–V) as a compiled table (~15 KB), precessed to date (Meeus ch. 21) and placed for the reference. **Step 0 confirms its licence**; if it is not freely redistributable, **no stars**, and the night is a modest field that claims nothing. **Constellation lines** only with a permissively licensed set (a candidate is checked in step 0); else none. `stars: true` only when asked; S8 asks from nautical twilight down, and Show Constellations is off by default. |
| **Q10** | **Cadence.** | A call costs microseconds. S8 asks **once a minute**, on wake and on Resume after Rest (Rest stops the drawing, never the clock — A03). Nothing in S7 runs on a timer. |
| **Q11** | **The render study** (A13, I-Q14). | **Before S8, for your eye**, as the Ground's and the Weave's: the Arcade's Ground with **three arches and their covers** at pre-dawn, civil dawn, morning, noon, evening, dusk, night with a full Moon up, night with the Moon down (stars), a daytime crescent, and polar noon in December — × **light and dark mode** (the sky is independent of both); the **test multi-body sky**; and a **24-hour time-lapse GIF**. The look proposed: soft painted washes keyed to the Sun's altitude; the **Sun a gilt disc with fine radiating rays** (gold leaf); the **Moon a pale silver disc** with its terminator at `brightLimbAngle` and faint maria; **stars small gilt points** sized by magnitude; arches shaded from the key light with a **soft cast shadow**; covers never tinted past ~15 % (*"Never recolor or obscure original covers"*). |
| **Q12** | **Platforms.** | The core and the bindings: Mac, iPad, iPhone; visionOS stubs. The study on the Mac (the same SwiftUI draws on iOS). Linux after (R4). |

## Endpoints (additive, R1)

- `scrivi_arcade_sky(inputJson)` → the sky (Q2, Q8, Q9). Pure, no I/O. Refused: `invalidInstant`, `invalidReference` (latitude
  outside ±90°, longitude outside ±180°).
- `scrivi_arcade_sky_places(inputJson)` `{query}` → `{places}` (Q5), case- and accent-insensitive on the city name, at most 50.

## Acceptance criteria

- [ ] **AC1** — [T-0828] `scrivi_arcade_sky`: the Sun and Moon against the Horizons fixtures within Q3's tolerances; every Q4
  case coherent; the simplified cycle labelled; the key light continuous through dawn and dusk (no step larger than a set bound
  minute to minute); `scrivi_arcade_sky_places`; core tests; bindings, visionOS stubs, interop tests.
- [ ] **AC2** — [T-0829] the star catalogue's licence recorded with its source; stars placed within 0.1° of Horizons for three
  bright stars (or, if the licence fails, no stars and the decision recorded); constellation lines only if licensed, off by default.
- [ ] **AC3** — [T-0830] the render study, ⏸ **ruled by your eye**; the multi-body sky drawn by the same renderer (AC-A15).

## Not in this Sprint

The sky drawn in the Arcade, light and shadows on the live arches, Settings ▸ Arcade's sky controls, Rest's control (S8); the
Weave and Groups lit by the sky (S8); custom skies in Worlds (D-01, deferred); planets, eclipses, weather (*"not measured weather"*);
the Linux Arcade (R4); visionOS.

## Build order

0. **Licences and data**, with your approval of each download (named, sized): `zone1970.tab` from the IANA tz release; the Yale
   BSC5 from NASA/CDS; a constellation-line candidate; the Horizons fixtures. Licences recorded in this Sprint before any use.
1. [T-0828] `ScriviCore/src/arcade/ArcadeSky.{hpp,cpp}` and `ArcadePlaces.{hpp,cpp}` (CMake and `Inkwyn.xcodeproj`): Julian
   dates, the Sun, the Moon with parallax, refraction, twilight, the key light, the simplified cycle; the places table; the two
   endpoints; core tests with the fixtures; `ScriviEngine` bindings, visionOS stubs, interop tests.
2. [T-0829] `ArcadeStars.{hpp,cpp}`: the table, precession, placement; tests.
3. [T-0830] `arcadeSkyStudy` in the interop target: the sheets and the GIF. ⏸ **Your eye.**

## Live pass — the study (Mac)

1. The study sheets, light and dark: at each hour the sky reads as that hour; covers and titles stay legible; the light falls the
   same way on every arch.
2. The full Moon at night lights the arches cool and dim; with the Moon down, starlight only; the daytime crescent's lit side faces
   the Sun.
3. Polar noon in December: no Sun, the twilight as it is.
4. The multi-body sky: two suns and three moons, each drawn, the light coherent.
5. The time-lapse: dawn and dusk are continuous — no jumps.

## Progress

- 2026-12-09 — Planned (user, 2026-12-09: *"Please plan S7"*). IDs from `next-id.py`: SP-274, T-0828–T-0830. Q1–Q12 to rule.
- 2026-12-09 — ✅ Q1–Q12 ruled as recommended (user, 2026-12-09: *"As recommended"*): one Sprint ending at the study for your eye; `scrivi_arcade_sky` and `scrivi_arcade_sky_places`; Meeus with lunar parallax against Horizons fixtures; UTC and coordinates, never a zone, never location permission; the simplified cycle as I-Q12; the multi-body sky a hand-made list in the study; the key light in the core; BSC5 stars if licensed; the render study before S8.
- 2026-12-09 — 🟡 Activated (user, 2026-12-09: *"Implement SP-274"*); T-0828–T-0830 in Task-active. Step 0 (the downloads) waits for your approval of each.
- 2026-12-09 — Step 0 (user, 2026-12-09: all four downloads approved): `zone1970.tab` (public domain), the BSC5P from NASA HEASARC
  (credit to the ADC, Hoffleit and Warren — informal permission), d3-celestial's constellation lines (BSD-3; ⚠️ the notice is owed in
  the app's acknowledgements before TestFlight), 28 + 6 JPL Horizons values. Recorded in `third_party/README.md`.
- 2026-12-09 — 🟠 **Implemented, Not Verified** (T-0828–T-0830; file references in Task-active). Results: ctest **1005/1005**, Mac interop **457/457**, iOS **41/41**, visionOS builds, no new warnings, `scripts/check-*.sh` clean. Against
  Horizons the largest errors are the Sun **0.010°**, the Moon **0.036°**, the lit fraction **0.008** (Q3: ±0.05°, ±0.2°, ±0.01);
  six sunrises and sunsets within 2 minutes. Deviations and readings:
  - ⚠️ **The Moon is the truncated series of Montenbruck & Pfleger** (*Astronomy on the Personal Computer*, from the same lunar
    theory), not Meeus ch. 47's full tables (Q3): measured at 0.036°, well inside ±0.2°.
  - **Refraction fades out below −1°** (to nothing by −3°): below the horizon nothing is seen through the air, and the twilight
    thresholds stay true. Horizons keeps applying its formula there (+0.65° at −6°), so those 13 rows are Horizons' airless values.
  - **The light's bounds, minute to minute:** intensity ≤ 0.01, warmth ≤ 0.05, direction ≤ **10°**. The fastest swing (8.6°/min
    measured) is the handover between a setting full Moon and the rising Sun: the light passes over the zenith in about 20 minutes,
    faint while the two cancel.
  - **AC2's star check** (*"within 0.1° of Horizons for three bright stars"*) could not be run as written: Horizons serves no
    catalogue stars. Precession is checked against Meeus example 21.b (0.0002°), and Polaris against the latitude; the alt/az step is
    the one the Sun and Moon fixtures check.
  - **The simplified cycle** is the equinox sky at 40° N on the local clock (rises 06:00 east, 50° at noon, sets 18:00 west).
  - **The study (round 1, `build-study/SP-274-round1/`):** the arches are **open** — the sky shows through them, else a body
    behind an arch's covers is hidden (the round's first draft lost the full Moon that way); the Sun and Moon are painted larger
    than life; earthshine only by night; the full Moon frame is 24 December (76° up), as May's sat behind the books. ⏸ **Your eye.**
- 2026-12-09 — ✅ **The render study, round 1, ruled** (user, 2026-12-09: *"Looks right"*): the look S8 draws — open arches, a gilt Sun with rays, a silver Moon with its terminator and faint maria, gilt four-point stars, the painted washes, soft shadows from the key light, covers tinted ≤ 15 %. The study's live pass is done;
- 2026-12-09 — ✅ **Closed** (user, 2026-12-09: *"Close SP-274"*); T-0828–T-0830 ✅ Verified, archived to `Tasks/Verified/`. ⚠️ Linux not built, CI not checked; the BSD notice and the star catalogue's credit are owed in the app's acknowledgements before TestFlight.

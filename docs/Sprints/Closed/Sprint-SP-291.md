---
sprint: SP-291
epic: EP-069
status: Closed
platform: Cross
created: 2026-12-16
---

# SP-291 — `[Cross]` [EP-069] S7: the sky — the celestial Ground drawn, Settings ▸ Arcade ▸ Sky, the acknowledgements, the LA15 sweep

**Status:** ✅ **CLOSED** 2026-12-16 (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*) — live pass steps 1–13 passed (user, 2026-12-16: *"Live Pass Steps 1-10 pass also"*; *"Live Pass Steps 11-13 pass"*); CI green at `f8c17e4f`: Apple (run 49911392425), Linux App (run 49911392441), ScriviCore (run 49911392605; its macOS sanitizer job was cancelled before it started and passed on rerun). T-0886–T-0890, I-0417–I-0419 and I-0421–I-0423 ✅ Verified; I-0420 closed (limit accepted). Active 2026-12-16 (user, 2026-12-16: *"Activate and implement"*). Planned 2026-12-16 (user, 2026-12-16: *"Plan S7"*). ✅ **Q1–Q10 ruled as recommended** (user, 2026-12-16: *"As recommended"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S7, the Epic's last (Q9 as amended): **LA11–LA14**, and
**LA15**'s sweep. The Mac's were [SP-274] (the sky in the core and its study) and [SP-275] (the sky drawn, its settings, the
acknowledgements, the A15 sweep), with [SP-280]'s Awakening (its Q7 carried the Arcade's to this Epic).
**Carries:** [T-0886] the sky's light, view and description in the core, the Mac adopting them · [T-0887] the sky painted on Linux
and its render study · [T-0888] the sky as the Linux Arcade's Ground: the stone lit, the shadows, the covers, the Weave, the clock,
the Awakening · [T-0889] Settings ▸ Arcade ▸ Sky and the acknowledgements · [T-0890] the LA15 sweep.
**Reference:** `Inkwyn/Views/ArcadeSky.swift` (`SkyFrame`, `ArcadeLighting`, `SkyDescription`, `SkyPainter`, `ArcadeSkyLayer`,
`ArcadeSkyReferencePicker`), `ArcadeModel.swift` (the once-a-minute sky, the rise), `ArcadeView.swift` (the lit stone, Settings ▸
Arcade ▸ Sky), `AboutView.swift` (`Acknowledgements`). Revision 0.4 R1 A02–A03; Acceptance AC-A12–AC-A16.
**Size:** L — one additive change in the core and the Mac's adoption; on Linux a painter, a study, the Ground's wiring, a settings
section and the Epic's sweep.

## What reading the code found (2026-12-16, `main` at `9d5bcb4a`)

1. **The astronomy is done and bound.** `scrivi_arcade_sky` and `scrivi_arcade_sky_places` are in `ScriviBridge` since S1
   (`ScriviBridge.cpp:2595`), tested by `arcade_bridge_smoke`. The same instant and place already give the same Sun, Moon, stars and
   key light on both platforms (LA12's astronomy).
2. **Three pieces of the Mac's sky are logic, not drawing,** as EP-069 Q4 foresaw, all in `ArcadeSky.swift`:
   - **`ArcadeLighting`** (~35 lines): from the core's key light and the two strengths, the stone's lit and shaded faces, the edge,
     the shadow's offset and opacity, the covers' tint (the 15 % cap), the Weave's tint, and whether the sky is dark enough for the
     Weave's dark palette.
   - **`SkyFrame`** (the view): facing the equator, 240° across the width, the horizon at 90 % of the height.
   - **`SkyDescription`** (what VoiceOver says): the twilight's name, the Moon's phase (waxing or waning from the hour angles), its
     height and compass point.
   Each would be restated in C++ if translated. The Mac has tests for all three (`ScriviInteropTests.swift:12335`–`12387`).
3. **The rest of `ArcadeSky.swift` is drawing** (`SkyPainter`, ~100 lines): the two washes by the Sun's height, the glow about a
   low Sun, the stars as four-point sparks with their twinkle, constellation lines, the Moon's lit part and earthshine, the Sun's
   rays, the lit ground band. EP-069 Q4: translate the drawing.
4. **The Linux Arcade's Ground has no sky yet,** by SP-284 Q4: `ArcadeSurface` paints a `HallGround` (the Weave only, the
   `kArcadeKeys` set, no first showing) and the stone in the Mac's unlit colour (`kStone`, `ArcadeSurface.cpp:50`). The Weave picks
   its palette from the **desktop's** light or dark (`HallGround.cpp:403`), which SP-275 Q5 replaces with the sky's brightness.
5. **The Arcade's Awakening isn't on Linux.** The Hall's is ([SP-283]: the Weave's draw-in, a key or a click ends it); the Arcade
   opts out (`HallGround.hpp:40`). The Mac's Arcade adds the sky rising from midnight to now in 2 s at 30 fps ([SP-280] Q4).
6. **Settings ▸ Arcade exists without the sky** (`KeepSettings.cpp:249`): the Weave, Rest (its caption says the stars join it in
   S7) and Restore Arcade Defaults. **About** is the shared menu bar's (`ScriviWindow.cpp:937`, also on the Landing Page), with no
   acknowledgements.
7. **The Mac's study renderer is not what ships.** SP-274's study test (`ScriviInteropTests.swift:12252`) has its own renderer;
   SP-275 lifted it into `SkyPainter` and changed it as ruled. A study for Linux needs a Mac half drawn by the shipped `SkyPainter`
   and the lit arch, as the Linux Hall's ([SP-282] Q3) came from the shipped tree.
8. **Soft shadows need care in Qt.** The Mac uses `.shadow(radius: 6)`; `QPainter` has no blurred shadow on a painted surface.
   A shadow image per arch size, blurred once and redrawn only when the light changes (once a minute), costs nothing per frame.
9. **The clock is already shared:** `HallGround::now()` honours `SCRIVI_HALL_DATE` (EP-069 Q8), as the Mac's `HallModel.clock`.

## Questions — ✅ Q1–Q10 as recommended (user, 2026-12-16: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | **One, with five Tasks** and a pause for the study, as the Linux Hall's [SP-282]: the core needs nothing astronomical, so the Mac's SP-274 has no Linux counterpart beyond the study. ⏸ T-0888 waits for your sign-off on the study; T-0886 and T-0889 are built while you look. |
| **Q2** | **The sky's light, view and description in the core** (finding 2; EP-069 Q4). | `scrivi_arcade_sky` gains an optional input **`scene: {illumination, shadow}`** (the two strengths' factors); its result then also carries **`scene: {lighting: {colour, level, side, stoneLit, stoneShade, edge, shadowOffset: {dx, dy}, shadowOpacity, cover, weave, skyDark}, view: {centre}, description}`**, and every body, star and constellation point gains its place in the view, **`x` and `y` as fractions** (−0.5…0.5 of the width from the centre; 0 at the horizon, 1 at the zenith). Additive: without `scene` the result is today's. **The Mac adopts it**, as SP-289 Q2: first a test that the core and today's Swift agree over a year of hours at four places and every strength, then the Swift logic deleted; `SkyPainter` keeps only drawing. |
| **Q3** | **The render study** (LA13; finding 7). | **Before the sky is wired into the Linux Arcade.** Linux beside the Mac, each from its own shipped renderer: **SP-274 Q11's ten hours** (pre-dawn, civil dawn, morning, noon, evening, dusk, night with a full Moon up, night with the Moon down and stars, a daytime crescent, polar noon in December) with **three lit arches and their covers**, **× the desktop's light and dark** (the sky ignores both), plus **constellations on** at night and **the multi-body test sky**. The Mac's half from a new `SCRIVI_STUDY` test drawing `SkyPainter` and the lit arch; Linux's from `arcade_smoke` with `ARCADE_RENDER_DIR`. A README sets each pair side by side. ⏸ You sign off, or ask for another round. |
| **Q4** | **The Ground drawn** (LA13; SP-275 Q2–Q6). | **As the Mac:** the sky fixed behind the scrolling arches, the low horizon lit by the key light; the stone lit by the sky with its floor at night; soft shadows away from the light (finding 8's cached image); covers tinted ≤ 15 %, never below 85 %; plates, titles and menus on their own backgrounds; the Weave's palette **by the sky's brightness**, its threads tinted ≤ 10 %; the Keep's and the Hall's Weaves unchanged. The core asked **once a minute while seen**, on showing and on Resume; a **1 s crossfade**; the **twinkle** at night. **Rest and Reduce Motion** stop the twinkle and the crossfade, never the clock. Hidden: no timer, nothing drawn. |
| **Q5** | **The Arcade's Awakening** ([SP-280] Q7, carried here). | **As the Mac's and the Linux Hall's:** on the Arcade's first showing in a launch, the Weave's draw-in (the Hall's code, now with the Arcade's keys) and **the sky rising from the sky's midnight to now in 2 s at 30 fps**, easing out, the stone's light following. A click, a drag or a key ends it. **Reduce Motion: none. Rest does not stop it.** |
| **Q6** | **Settings ▸ Arcade ▸ Sky** (LA14; SP-275 Q7, Q8). | **As the Mac's**, above the Weave's section: **Celestial Environment** (Earth, alone); **Geographic Reference** — *None — Simplified* (the default, with its caption), **a place** (a search over `scrivi_arcade_sky_places`) or **coordinates** (refused outside ±90°, ±180°), and a *Use ‹city›* button for this computer's time zone, never assumed; **Celestial Prominence** (Subtle · Normal · Vivid); **Illumination** and **Shadow Strength** (Off · Low · Normal · High); **Show Constellations**. Each applied at once. **Restore Arcade Defaults** resets the sky too. Rest's caption: *"Rest stills the stars' twinkle and the Weave's ambient motion. The sky keeps following the clock."* The keys are the Mac's names, per device. |
| **Q7** | **The acknowledgements** (LA14; EP-069 Q7). | **One text, shared:** the Mac's `Acknowledgements` moves to a resource file (`Resources/Acknowledgements.md`), which the Mac's About panel and iOS sheet read, and Linux's About dialog shows under the stanza, behind an *Acknowledgements* button. Otherwise the BSD notice would be copied into C++ and could drift. |
| **Q8** | **The sky to Orca** (LA15; SP-275 Q10). | The sky is **one accessible element**, out of the click path, named by the core's description (*"Sky: dusk. The Moon, waxing crescent, low in the west."*), updated with it. |
| **Q9** | **The LA15 sweep** (the Epic's last criterion; SP-275 Q11). | **T-0890, read then fix**, over the whole Linux Arcade and Reader: every gesture listed with its command (menu, keyboard or toolbar); works, Collections, marks, side tabs and the sky named to AT-SPI; Reduce Motion showing final states (the Arcade, carousels, the Reader, the sky, the Awakening); nothing drawn while hidden; a `ScriviBridge` test for every Arcade endpoint. **Gaps are filed as Issues in this Sprint and fixed.** The list goes in this record. |
| **Q10** | **Tests and verification.** | **Core:** Catch2 tests for `scene` (the cover cap at every hour, the night floor, the light's side, Off plain, the description's phases and twilight names, the view's fractions). **Mac:** the agreement test, then the existing T-0831 tests through the core. **Linux:** `arcade_smoke` §19 — the sky drawn under `SCRIVI_HALL_DATE`, the stone and Weave following it, each setting applied at once, Rest and Reduce Motion, no timer while hidden, the Awakening ended by a key, the sky's accessible name. **Live pass** on `scrivi-vm`, and on the Mac, iPad and iPhone for the Mac's adoption of `scene`. No step copies files between devices. |

## Endpoints (additive, R1)

- `scrivi_arcade_sky` — the optional `scene` input and result (Q2). No new call.
- `scrivi_arcade_epub_note(epubRoot, href, id)` → `{text}` — a note's text for the EPUB Reader's popup ([I-0423], ruled 2026-12-16).

## Acceptance criteria

- [x] **AC1** — [T-0886] `scene` from the core, with its tests; the Mac's agreement test passed, then its Swift logic removed; the
      Mac's sky unchanged on the Mac, iPad and iPhone (live pass).
- [x] **AC2** — [T-0887] the render study, Linux beside the Mac, ⏸ **signed off by you**.
- [x] **AC3** — [T-0888] the sky as the Linux Arcade's Ground as Q4 and Q5, the same sky as the Mac's for the same instant and place
      (LA11, LA12, LA13).
- [x] **AC4** — [T-0889] Settings ▸ Arcade ▸ Sky as Q6; the acknowledgements on Linux, the Mac and iOS from one text (LA14).
- [x] **AC5** — [T-0890] the LA15 sweep's list in this record, its gaps fixed as Issues; CI green.

## Not in this Sprint

- Other skies than Earth's, weather (EP-069's out of scope); the Trunk; [EP-056]'s packaging.
- The Hall's and the Keep's Weaves: unchanged (SP-275 Q5).
- The Epic's Audit Check: it runs before EP-069 closes, after this Sprint.

## Build order

1. [T-0886] the core's `scene`, then the Mac's agreement test and adoption.
2. [T-0887] `SkyPainter` translated on Linux, the study's two halves. ⏸ The study goes to you; [T-0889] is built while you look.
3. [T-0888], after the sign-off: the Ground, the light on the stone, the clock, the Awakening.
4. [T-0890] the sweep, last.

## The LA15 sweep (T-0890) — the list

Read over the whole Linux Arcade and Reader (`platforms/linux/src`), then fixed. Gaps are [I-0417]–[I-0420].

| Gesture or surface | Its command | ✓ |
|---|---|---|
| Click a cover or plate — select; Shift extends | ←/→/↑/↓, Shift+←/→ (`ArcadeSurface.cpp`, `keyPressEvent`) | ✓ |
| Click empty space — deselect | Escape | ✓ |
| Double-click — Read; click the ribbon — Resume | Return; Read / Resume in the menu | ✓ |
| Right-click — the menu | the Menu key, Shift+F10 | ✓ |
| Drag to reorder; into, onto, out of a Collection | Move Earlier / Later (Ctrl+Shift+←/→); Move to / Copy to Collection ▸; New Collection…; Stand Alone | ✓ |
| Drop files from outside | Add a Work…, Add a Folder… | ✓ |
| A carousel: wheel, drag, a back cover clicked | ←/→ on its front; AT-SPI increase / decrease | ✓ |
| Reader: a page turned by the wheel | arrows, Page Up / Down, Space, Home / End | ✓ |
| Reader: the marks' menu; a side tab; the Marks list | the Marks button, its shortcuts (Ctrl+D, …); Tab to the side tabs, Ctrl+Alt+↑/↓; Return in the list | ✓ |
| Reader: a click on a marked passage — its popup | **was none** → Return in the Marks list opens it ([I-0417]) | ✓ fixed |
| Reader (text): a click on a link | **was none** → Return at the caret ([I-0417]) | ✓ fixed |
| Reader (PDF, EPUB): a passage selected; a PDF's link | **none, as on the Mac** — [I-0420], ✅ the limit accepted (user, 2026-12-16: *"Accept the limit"*) | ✓ ruled |
| AT-SPI names | works, Collections (plates), marks, the side tabs, the sky (the last child); the text view; **the PDF and EPUB views were not** → named ([I-0418]) | ✓ fixed |
| Reduce Motion | carousels, the Arcade, the Reader (no animation), the sky (no crossfade, no twinkle, no rise), the Awakening | ✓ |
| Nothing drawn while hidden | the Ground's frames, the sky's minute and the season stop unless seen; other timers are single-shot | ✓ |
| A ScriviBridge test per endpoint | all 26 `scrivi_arcade_*` in `arcade_bridge_smoke`; **`list_scenes`, `reader_text`, `cluster_positions` were not** → tested there ([I-0419]) | ✓ fixed |

## Live pass

Linux on `~/Dev/Scrivi` after your push; the Mac, iPad and iPhone from Xcode.

1. **Linux — the Awakening.** Launch and open the Arcade: the sky rises from midnight to now in about 2 seconds while the Weave
   draws in. Quit, launch again, open the Arcade and press a key while it rises: it stops on now's sky.
2. **Linux — the sky and the stone.** The sky fits the hour (daytime blue with the Sun, or night with stars twinkling). The arches are
   lit on the Sun's or Moon's side and cast a soft shadow; at dusk or night the covers are slightly dimmed. Labels stay readable.
3. **Linux — Settings ▸ Arcade ▸ Sky.** Choose *A Place* and pick a city; then *Coordinates*, try latitude 91 (refused), then a real
   one; then *None* and *Use ‹your city›*. The sky changes within a second each time.
4. **Linux — the other Sky settings.** Celestial Prominence Vivid (bigger bodies, richer colour); Illumination Off (flat stone, covers
   untinted); Shadow Off (no shadow); Show Constellations (lines, at night). Restore Arcade Defaults returns all of it, and the sky to
   *None — Simplified*.
5. **Linux — Rest and Reduce Motion.** Rest on: the stars stop twinkling and the caption says the sky keeps following the clock.
   Reduce Motion on, quit and relaunch: the Arcade opens on now's sky with no rise, and a sky change has no crossfade.
6. **Linux — Orca.** In the Arcade, after the covers, Orca reads the sky's description ("Morning. The Sun …"). In the Reader, a PDF's
   and an EPUB's page are read as "‹title›, the text".
7. **Linux — the Reader by keyboard.** In the Marks list, choose a mark and press Return: the Reader goes to it and its popup opens.
   In a Markdown or `.docx` work, put the caret on a link and press Return: it is followed.
8. **Linux — Help ▸ About ▸ Acknowledgements.** The stars, the constellation lines with their BSD notice, and the places.
9. **Mac, iPad, iPhone — the sky.** The Arcade's sky, stone and covers look as before at this hour, and VoiceOver reads the sky's
   description. About ▸ Acknowledgements shows the same three sections as before.
10. **Linux beside the Mac.** Choose the same city in both: the Sun and the Moon stand in the same places in both skies.
11. **Linux and Mac — the Arcade's name ([I-0421]).** In Light mode, with the sky at night (or a place where it is night now, e.g.
    Coordinates 0, 180 or 0, 0 — whichever is dark), the Arcade's name and glyph at the top left are white; at daytime, black.
    The Keep, the Hall and the Trunk keep the system's colours.
12. **Linux, then Mac, iPad, iPhone — Page n of m ([I-0422]).** Open *The Lord of the Rings One Volume*: the bar says "Counting
    pages…" briefly, then "Page n of m" for the whole book (on the VM about 16 s). Turning a page adds one; Larger Text, or
    resizing the window, counts again.
13. **Linux, then Mac, iPad, iPhone — notes and Back ([I-0423]).** Click a footnote number: the note opens in a popup by the number
    and the page does not move; Escape (or a click outside) closes it. *Go to Note* opens the note's own page, and a **Back to
    Page n** button appears in the bar (⌘[ on the Mac): it returns to the page you left, and goes. A link that is not a note
    (in the contents) is followed, with Back offered the same way.

## Progress log

- **2026-12-16** — 🔵 Planned (user, 2026-12-16: *"Plan S7"*). T-0886–T-0890 filed. Q1–Q10 to rule.
- **2026-12-16** — ✅ Q1–Q10 ruled as recommended (user, 2026-12-16: *"As recommended"*). Still 🔵 Planning.
- **2026-12-16** — 🟡 Activated (user, 2026-12-16: *"Activate and implement"*). T-0886–T-0890 → `Task-active.md`.
- **2026-12-16** — 🟠 **T-0886** implemented: the core's `scene`; the Mac takes its light, view and description from it. The agreement test (6,784 skies) passed before the Swift was deleted; x/y are now unrounded (rounding moved 70 stars at the view's edge). Core `[sky]` 11/11, Mac 477/477, iOS builds.
- **2026-12-16** — 🟠 **T-0887** implemented: the sky painted on Linux (`ArcadeSky.cpp`), `arcade_smoke` §19. The arch is filled non-zero as SwiftUI does (even-odd had cut the plinths and keystone out). ⏸ **The render study is ready for sign-off:** [`SP-291-render-study/`](../SP-291-render-study/README.md).
- **2026-12-16** — 🟠 **T-0889** implemented: Settings ▸ Arcade ▸ Sky on Linux; the acknowledgements from one text (`Resources/About/acknowledgements.md`, added to all three Apple app targets). `arcade_smoke` §12, `ArcadeSkyDrawnTests.acknowledgements`. Guards clean.
- **2026-12-16** — ✅ **The render study is signed off** (user, 2026-12-16: *"Signed off"*). T-0888 begins.
- **2026-12-16** — 🟠 **T-0888** implemented: the sky as the Linux Arcade's Ground, the lit stone and its shadow, the covers and the Weave tinted, the Awakening's rise, the sky to AT-SPI. `arcade_smoke` §7 (the sky the last child) and §20 (settings, a refused place, the rise ended by a key, once per launch). Found while testing: a window shown for the first time could be looked at before it was on screen and then show no sky; the Ground now looks again on its first paint.
- **2026-12-16** — 🟠 **T-0890** — the LA15 sweep: the list above. Gaps filed and fixed in this Sprint: [I-0417] (a mark's popup and a text link by keyboard), [I-0418] (the PDF and EPUB views named), [I-0419] (three endpoints tested); [I-0420] (keyboard selection in a PDF or an EPUB, as on the Mac) left 🔴 Open, to rule. `arcade_smoke` §17, §18; `arcade_bridge_smoke`. Live pass written.
- **2026-12-16** — ✅ [I-0420] ruled: the limit is accepted (user, 2026-12-16: *"Accept the limit"*). Keyboard selection in a PDF or an EPUB is not built, on either platform.
- 2026-12-16 — I-0421 (the Arcade's name over a night sky) fixed on the Mac and Linux; I-0422 (Page n of m) and I-0423 (EPUB footnotes) filed, to rule (user, 2026-12-16).
- **2026-12-16** — 🟠 [I-0422] and [I-0423] built as recommended (user, 2026-12-16: *"As recommended"*): the core's `scrivi_arcade_epub_note`; the shared script asks for a note by the link's own address with `?inkwyn-note=x,y` (Chromium drops a scheme of our own before Qt sees it); a popup on Linux, a popover on the Mac; Back in the Reader's bar; the whole book counted in a hidden view. Tests: core `[arcade]` 47/47; Linux `arcade_reader_smoke` §7; Mac `notesAndBack`. On the VM the real book counts in 16 s ("Page 766 of 998") and note 41 opens in the popup. Live pass steps 11–13 added.
- **2026-12-16** — [I-0423] live pass on the Mac: a crash clicking a note's own number (user, 2026-12-16: *"If, when the footnote is displayed you click the linked superscript (the \"3\") the app crashes"*). Fixed: the popover's one layout; a note's number leading back to the text is followed (the core's `backLink`: text before the target in its paragraph). Still 🟠.
- **2026-12-16** — Mac tests after the [I-0423] crash fix: Reader 6/6; the full suite 474/478, the failures T-0739 and T-0735 — both wait a fixed time, and the Keep's suite alone passes 55/55, then 54/55 (T-0739). Neither is touched here.
- **2026-12-16** — ✅ live pass steps 11–13 pass on `f8c17e4f` (user, 2026-12-16: *"Live Pass Steps 11-13 pass"*): the Arcade's name over the sky ([I-0421]), Page n of m ([I-0422]), notes and Back ([I-0423]).
- **2026-12-16** — ✅ live pass steps 1–10 pass (user, 2026-12-16: *"Live Pass Steps 1-10 pass also"*): the whole live pass, steps 1–13, has passed. AC1–AC5 are ticked once CI is green on `f8c17e4f`.
- **2026-12-16** — ✅ **Closed** (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*). CI green at `f8c17e4f`: Apple (run 49911392425), Linux App (run 49911392441), ScriviCore (run 49911392605; its macOS sanitizer job was cancelled before it started and passed on rerun). AC1–AC5 ticked. T-0886–T-0890 → `Tasks/Verified/`; I-0417–I-0419 → batch 42, I-0421–I-0423 → batch 43 (opened); I-0420 → `Issues/Closed/Issue-closed-0420.md`. EP-069's LA11–LA15 met: every Sprint of the Epic is closed.

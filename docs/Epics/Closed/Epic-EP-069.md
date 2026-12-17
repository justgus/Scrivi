# Epic EP-069 — CLOSED

# EP-069: `[Linux]` **The Linux Arcade** — EP-064's Arcade on Linux: Collections in arches, the Reader and its marks, under the real sky

**Status:** ✅ **CLOSED** 2026-12-16 (user, 2026-12-16: *"Close EP-069"*) — LA1–LA15 met; Apple CI, Linux App CI (Qt 6.4 and ASan) and ScriviCore CI ✅ green on `f8c17e4f` (runs 49911392425, 49911392441, 49911392605); `bb934b47` changed only docs. Audit Check [`Audit-Check-20261216-EP069.md`](../../Audits/Audit-Check-20261216-EP069.md), F-1 – F-4 fixed. Complete 2026-12-16. Was 🟡 **ACTIVE** 2026-12-13 (user, 2026-12-13: *"Activate EP-069 and plan S1"*) — S1 = [SP-284] ✅ Closed 2026-12-14; LA1–LA3 met. S2 = [SP-285] ✅ Closed 2026-12-14; LA4, LA6 met (LA6's carousel turn is S3's). S3 = [SP-286] ✅ Closed 2026-12-14; LA5 and LA6 met. S4 = [SP-287] ✅ Closed 2026-12-15; LA7 met. S5 = [SP-288] ✅ Closed 2026-12-15; LA8, LA9 met. S6a = [SP-289] ✅ Closed 2026-12-15. S6b = [SP-290] ✅ Closed 2026-12-16; LA10 met. S7 = [SP-291] ✅ Closed 2026-12-16; LA11–LA15 met — every LA met; the Audit Check and the close are yours. Was 🔵 **DRAFT** 2026-12-09 (user, 2026-12-09: *"plan the Linux Epics for The Hall and the Arcade"*). ✅ **Q1–Q10 ruled 2026-12-10, every one as recommended** (user, 2026-12-10: *"As recommended"*).
**Goal:** On Linux, as on the Mac, the Arcade is where the writer keeps what she reads. Works sit in arches and Collections under the
actual sky. She reads EPUB and PDF in the Reader, which remembers her place and keeps her marks, each linkable to her own work.
Today the Arcade is a placeholder on Linux.
**Date Created:** 2026-12-09
**Target Close Date:** —

## Authority and rulings

- **The reference is the finished Apple Arcade, [EP-064]** ([`Epic-EP-064.md`](Epic-EP-064.md)), and every ruling in its Sprints
  [SP-267]–[SP-275]. ⚠️ **Linux adopts Apple's shape**, differing only where Linux needs it. Mirror the FINISHED surface.
- **Precedent:** [EP-066], the Linux Keep, and [EP-068], the Linux Hall, which comes first (EP-068 Q9). Their rulings carry here
  unless a question below says otherwise.
- **Design:** `docs/Inkwyn_Revision_0.4/` (R1, R4); **porting order** and **verification** as EP-068.

## What exists (read 2026-12-09)

- **The core is done:** 26 `scrivi_arcade_*` endpoints, boundary-tested: the Arcade World, works, Collections, arrangement, Find,
  export and import, reading state, marks and their links, quotations, the sky and its reference places. **Linux binds none of them.**
- **Linux today:** the destination menu lists the Arcade (`LandingWindow.cpp:43`), which shows the placeholder. The Keep's Ground and
  Weave exist to reuse. The Linux app links Qt Widgets, Concurrent and Svg only: **no PDF or web module.**
- **Apple's Arcade is ~5,500 lines of Swift:** `ArcadeView.swift` (1,453), `ArcadeModel.swift` (1,122), `ArcadeMarks.swift` (727),
  `ArcadeEpubReader.swift` (681), `ArcadeReaderView.swift` (654), `ArcadeSky.swift` (413), `GroupPresenter.swift` (353).
  - The Mac's Reader stands on Apple frameworks: **PDFKit** for PDF, and **WebKit** for EPUB, driven by a reader script inlined in
    `ArcadeEpubReader.swift` that paginates and places marks.
  - ⚠️ **Some of the Swift is logic, not drawing,** and two platforms that must agree would each own a copy: the Group presenter's
    overlap-to-carousel geometry, and the sky's lighting (`ArcadeLighting`: the stone's light and shade, shadow offset, cover and Weave
    tints), its projection (`SkyFrame`) and its spoken description (`SkyDescription`).

## Acceptance Criteria

Each mirrors EP-064's criterion of the same number, on Linux (Ubuntu 26.04, Qt 6.4+).

- [x] **LA1 — The Arcade World.** The same World as the Mac's, created on first use. (Worldbuilder browsing is [T-0805], out.)
- [x] **LA2 — Add a Work….** The original kept unaltered; metadata read and editable with History; the cover chain; no grouping by resemblance.
- [x] **LA3 — Arches.** Each work its own arch; arches scroll with their Groups, upright, on a shared baseline; Ground and Weave fixed.
- [x] **LA4 — Collections.** Move / Copy / Cancel between arches, reorder within, a new arch on empty space, a name on converging; one undo each.
- [x] **LA5 — The Group presenter.** Overlap, then a radial carousel as a Group grows, and back; the same presenter serves the Linux Hall's Groups. ✅ [SP-286].
- [x] **LA6 — Organize… and Find….** The six orders, both directions, three spacings; Find… subtractive, a carousel turning to the match. ✅ [SP-285]; the carousel turning to a match ✅ [SP-286].
- [x] **LA7 — Export Collection… and Import Collection….** All four combinations; provenance; missing documents shown as missing. ✅ [SP-287].
- [x] **LA8 — The Reader.** EPUB and PDF, read-only, with search, magnification and typography where the format allows; several works open ✅ [SP-288].
      at once, each in its own window; protected or unsupported files refused with the reason.
- [x] **LA9 — Reading state.** The ribbon, resume, restart, read/unread; Reference mode; Continue Reading from Here. ✅ [SP-288].
- [x] **LA10 — Marks.** The five kinds at exact positions, with History; side tabs clustered; links into projects; *Copy as Quotation*.
      ⚠️ **A mark made on the Mac lands on the same words on Linux**, and the reverse.
- [x] **LA11, LA12 — The actual sky and stars** from the core, as the Mac; the same sky for the same instant and place.
- [x] **LA13 — The celestial Ground drawn.** A render study beside the Mac's first; the light on the stone, soft shadows, covers and text
      readable; independent of the desktop's light/dark; Rest stops the motion, not the astronomy.
- [x] **LA14 — Settings ▸ Arcade**, as the Mac's, with Restore Defaults scoped to the section; the acknowledgements in About.
- [x] **LA15 — Accessibility, motion, tests, CI.** Every gesture a command; keyboard reachable; works, Collections and marks named to
      AT-SPI; reduced motion; nothing drawn while hidden; a `ScriviBridge` binding test for every Arcade endpoint; a headless smoke per
      Sprint; live passes on `scrivi-vm`; CI green.

## Questions (✅ ruled 2026-12-10, every one as recommended (user, 2026-12-10: *"As recommended"*))

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What the Arcade is built with.** | **Qt Widgets, one painted `ArcadeSurface`** (the sky, the arches, the covers, the Weave), as EP-066 Q1 and EP-068 Q1. |
| **Q2** | **The PDF reader.** | **Qt PDF** (`QPdfDocument`, `QPdfView`, `QPdfSearchModel`; the `Qt6::Pdf` and `Qt6::PdfWidgets` modules, in Qt since 6.3). ⚠️ It adds a package to CI and the rig (`qt6-pdf-dev` on Ubuntu, **to be confirmed on 24.04 and 26.04** before S5 starts). |
| **Q3** | **The EPUB reader.** | **Qt WebEngine** (`QWebEngineView`) running **the Mac's own reader script**, lifted out of `ArcadeEpubReader.swift` into one shared `.js` resource, with the Mac adopting it in the same Sprint. Then pagination and mark positions come from the same code on both platforms, which LA10 needs. ⚠️ WebEngine is Chromium: a large dependency, and under RDP/VNC it may need software rendering. **A spike on `scrivi-vm` comes first.** (The alternative, `QTextBrowser`, has no real CSS layout or pagination, so marks would land differently from the Mac's.) |
| **Q4** | **The logic the Mac keeps in Swift.** | **Move what must agree into the core**, as additive endpoints, with the Mac adopting them in the same Sprint, as EP-066 Q2 did: the Group presenter's geometry (S3) and the sky's lighting, projection and description (S7). Translate the drawing. |
| **Q5** | **Several works open at once (LA8).** | Each Reader is its own top-level window, as the manuscript's are; the Arcade stays in the Keep's window. |
| **Q6** | **Reduce Motion, Rest and hidden windows.** | As EP-068 Q6. |
| **Q7** | **The acknowledgements (LA14).** | Linux's About dialog gains the same text as the Mac's: the star catalogue's credit and the d3-celestial BSD notice. |
| **Q8** | **The sky's test clock.** | `SCRIVI_HALL_DATE` sets the Linux sky too, as it now does on the Mac. It is never a user setting. |
| **Q9** | **Sprints.** | Seven, in EP-064's order: **S1** the binding, the Arcade destination, arches and Collections read-only, Add a Work… (LA1–LA3); **S2** dragging, Collections, Organize…, Find…, Undo, Settings ▸ Arcade without the sky (LA4, LA6); **S3** the Group presenter, in the Arcade and the Linux Hall (LA5); **S4** Export and Import (LA7); **S5** the Reader and reading state, after Q2's and Q3's spike (LA8, LA9); **S6** marks and links (LA10); **S7** the sky drawn, its settings, the acknowledgements (LA11–LA14). LA15 in every Sprint. ✅ **Amended 2026-12-15: eight** — S6 split as the Mac's: **S6a** marks in the Reader ([SP-289]), **S6b** links into projects and *Copy as Quotation* ([SP-289] Q1, (user, 2026-12-15: *"As recommended"*)). |
| **Q10** | **Order.** | After the Linux Hall ([EP-068]). |

## Out of scope

Opening the Arcade World in Worldbuilder ([T-0805]); the Linux Trunk; [T-0784] (an ePub read as a manuscript); custom skies, weather;
DRM removal; [EP-056]'s packaging.

## Sprints

| Sprint | Scope | Status |
|---|---|---|
| [SP-284] | S1: the binding, the Arcade destination, arches and Collections read-only, Add a Work…, Get Info… (LA1–LA3) ([T-0860]–[T-0863]) | ✅ Closed 2026-12-14 → [`../Sprints/Closed/Sprint-SP-284.md`](../../Sprints/Closed/Sprint-SP-284.md) |
| [SP-285] | S2: the Arcade's Undo, dragging, Collections, Organize…, Find…, Settings ▸ Arcade without the sky (LA4, LA6) ([T-0864]–[T-0867]) | ✅ Closed 2026-12-14 → [`../Sprints/Closed/Sprint-SP-285.md`](../../Sprints/Closed/Sprint-SP-285.md) |
| [SP-286] | S3: the Group presenter — its geometry in the core (the Mac adopting it), the Arcade's carousel, the Linux Hall's band (LA5, LA6's remainder) ([T-0868]–[T-0870]) | ✅ Closed 2026-12-14 → [`../Sprints/Closed/Sprint-SP-286.md`](../../Sprints/Closed/Sprint-SP-286.md) |
| [SP-287] | S4: Export Collection… and Import Collection…, Associate a File… (LA7) ([T-0871], [T-0872]) | ✅ Closed 2026-12-15 → [`../Sprints/Closed/Sprint-SP-287.md`](../../Sprints/Closed/Sprint-SP-287.md) |
| [SP-288] | S5: the Reader and reading state — the shared script, PDF, the readable formats, EPUB in WebEngine, the ribbon (LA8, LA9) ([T-0873]–[T-0876]) | ✅ Closed 2026-12-15 → [`../Sprints/Closed/Sprint-SP-288.md`](../../Sprints/Closed/Sprint-SP-288.md) |
| [SP-289] | S6a: marks in the Reader — the readable reader's text in the core, positions and highlights, commands, popup, tabs, list; the timeline on the core (LA10 without links) ([T-0877]–[T-0880]) | ✅ Closed 2026-12-15 → [`../Sprints/Closed/Sprint-SP-289.md`](../../Sprints/Closed/Sprint-SP-289.md) |
| [SP-290] | S6b: links — the reader's link targets in the core, marks linked from the Linux Reader, a mark seen from a project, links inside documents (LA10's rest) ([T-0882]–[T-0885]) | ✅ Closed 2026-12-16 → [`../Sprints/Closed/Sprint-SP-290.md`](../../Sprints/Closed/Sprint-SP-290.md) |
| [SP-291] | S7: the sky — its light, view and description in the core (the Mac adopting them), the sky painted on Linux and its study, the Arcade's Ground and Awakening, Settings ▸ Arcade ▸ Sky, the acknowledgements, the LA15 sweep (LA11–LA15) ([T-0886]–[T-0890]) | ✅ Closed 2026-12-16 → [`../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md) |

## Scope Notes

- 2026-12-09 — 🔵 drafted from EP-064 and a read of the Linux app (user, 2026-12-09: *"plan the Linux Epics for The Hall and the Arcade"*). Q1–Q10 to rule.
- 2026-12-10 — ✅ Q1–Q10 ruled, every one as recommended (user, 2026-12-10: *"As recommended"*). Still 🔵 Draft: not activated, no Sprint created.
- 2026-12-12 — **Scope gains the Arcade's Awakening** ([SP-280] Q7): on its first showing in a launch, the Weave drawn in and the sky rising from midnight to now in 2 s at ≥ 24 fps, as the Mac's (T-0850) (user, 2026-12-12: *"40 frames at 2 seconds is about 20 frames per second.  To make sure the animation appears \"continuous\" you will need at least 24 frames per second, which amounts to at least 48 frames.  With that caveat Q1-Q7 as recommended.  I wanted to get this done before we started planning for S3-5"*).
- 2026-12-13 — 🟡 **ACTIVATED** (user, 2026-12-13: *"Activate EP-069 and plan S1"*), after [EP-068] closed (Q10). S1 = [SP-284] created in 🔵 Planning; its Q1–Q8 to rule. Its Q2 proposes bringing Q2's Qt PDF (`Qt6::Pdf` only) forward from S5, since Add a Work… needs a PDF's facts and first page.
- 2026-12-13 — [SP-284] Q1–Q8 ruled as recommended (user, 2026-12-13: *"As recommended"*). Its Q2 brings Epic Q2's Qt PDF (`Qt6::Pdf`) into S1; `PdfWidgets` stays S5's.
- 2026-12-13 — [SP-284] 🟡 activated (user, 2026-12-13: *"Activate and implement"*).
- 2026-12-13 — [SP-284] T-0860–T-0863 🟠 implemented, not verified; all 55 Linux smokes pass on `scrivi-vm`. Live pass and CI to come.
- 2026-12-14 — [SP-284]: the live pass passes all ten steps (user, 2026-12-14: *"SP-284 Live Pass passes all Steps (1-10)."*). Awaiting CI, then verification and the Sprint's close.
- 2026-12-14 — [SP-284] ✅ **closed** (user, 2026-12-14: *"Close now"*), while CI on `adf0566d` was still running. T-0860–T-0863 ✅ Verified; **LA1–LA3 ticked**. S2 next.
- 2026-12-14 — S2 = [SP-285] created in 🔵 Planning (user, 2026-12-14: *"Plan S2"*); Q1–Q9 to rule. T-0864–T-0867.
- 2026-12-14 — [SP-285] Q1–Q9 ruled as recommended (user, 2026-12-14: *"As recommended"*).
- 2026-12-14 — [SP-285] 🟡 activated (user, 2026-12-14: *"Activate and implement"*).
- 2026-12-14 — [SP-285] T-0864–T-0867 🟠 implemented, not verified; all 55 Linux smokes pass on `scrivi-vm`. Live pass and CI to come.
- 2026-12-14 — [SP-285]: the live pass passes all ten steps (user, 2026-12-14: *"SP-285 Live Pass passes all Steps (1-10)."*).
- 2026-12-14 — [SP-285]: Find at the top, Ctrl+F in the Hall and Arcade, Ctrl+G / Ctrl+Shift+G re-checked (user, 2026-12-14: *"Both work"*).
- 2026-12-14 — [SP-285]: CI red since [SP-284]'s push — [I-0412] (a folder's files in the C locale) and [I-0413] (a test race) filed and fixed; Linux App CI green at `c4dc9a2a` (run 49371257226, both jobs).
- 2026-12-14 — [SP-285] ✅ **closed** (user, 2026-12-14: *"Close when CI is green"*). T-0864–T-0867 ✅ Verified; **LA4 and LA6 ticked** (LA6's carousel turn is S3's). S3 next.
- 2026-12-14 — [I-0412], [I-0413] ✅ Verified (user, 2026-12-14: *"Verify and plan S3"*).
- 2026-12-14 — S3 = [SP-286] created in 🔵 Planning (user, 2026-12-14: *"Verify and plan S3"*); Q1–Q8 to rule. T-0868–T-0870. `[Cross]`: Epic Q4's core endpoint, the Mac adopting it.
- 2026-12-14 — [SP-286] Q1–Q8 ruled as recommended (user, 2026-12-14: *"As recommended"*).
- 2026-12-14 — [SP-286] 🟡 activated (user, 2026-12-14: *"Activate and implement"*).
- 2026-12-14 — [SP-286] T-0868–T-0870 🟠 Implemented - Not Verified: the core decides the Group presenter's layout, the Mac reads it each frame (21 µs), the Linux presenter serves the Arcade and the Hall's band. Every suite green; CI and the live pass to come.
- 2026-12-14 — [SP-286] live pass: steps 1–11 pass (user, 2026-12-14: *"Live Pass Steps 1-11 pass."*).
- 2026-12-14 — [SP-286] live pass: steps 12–13 (I-0414) pass (user, 2026-12-14: *"Live Pass Steps 12-13 pass."*).
- 2026-12-14 — [SP-286] ✅ **closed** (user, 2026-12-14: *"Close when CI is green"*): Linux App CI and Apple CI green at `0a4ca2d5`. T-0868–T-0870 ✅ Verified; **LA5 and LA6 ticked**; [I-0414] 🟠 for verification. ✅ Verified 2026-12-15 (user, 2026-12-15: *"Verify I-0414"*). S4 next.
- 2026-12-15 — S4 = [SP-287] created in 🔵 Planning (user, 2026-12-15: *"Please begin planning S4."*); Q1–Q8 to rule. T-0871, T-0872. `[Linux]` only: the core and its bindings are done (SP-270, SP-284).
- 2026-12-15 — [SP-287] Q1–Q8 ruled as recommended (user, 2026-12-15: *"As recommended"*). Its Q7 moves opening a `.inkwyncollection` from the file manager to [EP-056].
- 2026-12-15 — [SP-287] 🟡 activated (user, 2026-12-15: *"Activate and implement"*).
- 2026-12-15 — [SP-287] T-0871, T-0872 🟠 Implemented - Not Verified; ctest and all 55 Linux smokes green on `scrivi-vm`. Live pass and CI to come.
- 2026-12-15 — [SP-287] live pass steps 1–10 pass on `scrivi-vm` and Mac↔Linux; CI green. Awaiting verification and close.
- 2026-12-15 — [SP-287] ✅ **closed** (user, 2026-12-15: *"Verify and close"*): Linux App CI green at `1c3d1d26` (run 49583489551). T-0871, T-0872 ✅ Verified; **LA7 ticked**. S5 next.
- 2026-12-15 — S5 = [SP-288] created in 🔵 Planning (user, 2026-12-15: *"Plan S5"*); Q1–Q9 to rule. T-0873–T-0876. `[Cross]`: the Mac adopts the shared Reader script; WebEngine's spike on `scrivi-vm` first (Epic Q3).
- 2026-12-15 — [SP-288] Q1–Q9 ruled as recommended (user, 2026-12-15: *"As recommended"*). The spike first, once `qt6-webengine-dev` is on `scrivi-vm`.
- 2026-12-15 — [SP-288] 🟡 activated (user, 2026-12-15: *"Installed; activate"*).
- 2026-12-15 — [SP-288] T-0873–T-0876 🟠 Implemented - Not Verified; ctest and 57 Linux smokes green on `scrivi-vm`. The Mac's interop suite, the live pass and CI to come.
- 2026-12-15 — [SP-288] live pass 1–11 passed on `ce2d2532` (user, 2026-12-15: *"Live Pass Steps 1-11 passed."*). CI red on that commit (the boundary guard, the ASan job's packages); fixed, awaiting your push.
- 2026-12-15 — S6a = [SP-289] created in 🔵 Planning (user, 2026-12-15: *"Plan S6"*); Q1–Q10 to rule. T-0877–T-0880. Q1 proposes splitting S6 in two, as the Mac's (links and *Copy as Quotation* in S6b).
- 2026-12-15 — [SP-289] Q1–Q10 ruled as recommended (user, 2026-12-15: *"As recommended"*). **Q9 amended: eight Sprints** (S6a = [SP-289], S6b next).
- 2026-12-15 — [SP-289] 🟡 activated (user, 2026-12-15: *"Activate and implement"*).
- 2026-12-15 — S6b = [SP-290] created in 🔵 Planning (user, 2026-12-15: *"Plan S6b"*); Q1–Q10 to rule. T-0882–T-0885. Findings: a Collection's title and EPUB links are already done on Linux; PDF links need Qt 6.6.
- 2026-12-15 — [SP-288] ✅ Closed (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*): CI green at `69428b90` (the Reader race fixed; the build 4½ min with [T-0881]); T-0873–T-0876 ✅ Verified; LA8, LA9 met.
- 2026-12-15 — [SP-289] ✅ Closed (user, 2026-12-15: *"Close SP-289"*); T-0877–T-0881 ✅ Verified. LA10 completes with S6b ([SP-290]).
- 2026-12-15 — [SP-290] Q1–Q10 ruled as recommended (user, 2026-12-15: *"For SP-290 Questions.  “As recommended.”"*).
- 2026-12-15 — [SP-290] 🟡 Active (user, 2026-12-15: *"Activate and implement"*).
- 2026-12-15 — [SP-290] live pass steps 1–10 pass (`791f84ad`), I-0416 Verified, CI green; awaiting verification and close.
- 2026-12-15 — [SP-290] live pass steps 11–12 (the scene's Sources card, Q8) pass on `9d5bcb4a`, CI green; awaiting verification and close.
- 2026-12-16 — [SP-290] ✅ Closed (user, 2026-12-16: *"Verify and close"*); T-0882–T-0885 ✅ Verified. LA10 met.
- 2026-12-16 — S7 = [SP-291] created in 🔵 Planning (user, 2026-12-16: *"Plan S7"*); Q1–Q10 to rule. T-0886–T-0890. Findings: the astronomy is bound; `ArcadeLighting`, `SkyFrame` and `SkyDescription` are logic to move into the core (Q4); the Arcade's Awakening is carried here from [SP-280].
- 2026-12-16 — [SP-291] Q1–Q10 ruled as recommended (user, 2026-12-16: *"As recommended"*).
- 2026-12-16 — [SP-291] 🟡 Active (user, 2026-12-16: *"Activate and implement"*).
- 2026-12-16 — [SP-291] live pass steps 1–13 pass; CI green at `f8c17e4f`: Apple (run 49911392425), Linux App (run 49911392441), ScriviCore (run 49911392605; its macOS sanitizer job was cancelled before it started and passed on rerun).
- 2026-12-16 — [SP-291] ✅ Closed (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*); LA11–LA15 met. Every Sprint of EP-069 is closed and every LA is met: the Epic is ready for its Audit Check and close, on your word.

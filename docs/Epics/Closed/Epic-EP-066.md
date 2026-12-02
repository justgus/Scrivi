# Epic EP-066 — CLOSED

## EP-066: `[Linux]` **The Linux Keep** — the launch window: the writer's works as Folios, and the four destinations

**Status:** ✅ **CLOSED** 2026-12-02 (user, 2026-12-02: *"Close EP-066"*). Complete 2026-12-02 (user, 2026-12-02: *"Fix both, complete"*) — all six Sprints closed, L1–L14 met; Audit Check F1 (criteria unticked) and F2 (CI ⏳ in SP-258/SP-259) fixed; CI ✅ green on `0f0d352` (runs 46990773445 Linux App, 46990773496 ScriviCore, 46990773530 Apple). Was 🟡 **ACTIVE** 2026-12-01 (user, 2026-12-01: activate EP-066 and plan S1); S1 = [SP-254] ✅ Closed 2026-12-01; S2 = [SP-255] ✅ Closed 2026-12-01; S3 = [SP-256] ✅ Closed 2026-12-02; S4 = [SP-257] ✅ Closed 2026-12-02; S5a = [SP-258] ✅ Closed 2026-12-02; S5b = [SP-259] ✅ Closed 2026-12-02. Drafted 2026-12-01 (user, 2026-12-01: *"Plan the Linux Keep Epic.  Keep I-0377 in the backlog for now."*). Q1–Q10 ruled (user, 2026-12-01: *"Q4:  The recents become the first set of folios in the Keep.  The recent list does not need to exist.  The wording may be construed as an intent to keep a recents list somewhere.  Q1-Q10 as recommended (assuming the above for Q4)."*);
**Goal:** On Linux, as on the Mac, the first thing a writer sees is the Keep: every work as a Folio whose shape shows its form and
growth, freely arranged, a Shelf, artwork, the Ground and the Weave — and from it she begins a story, adds one, opens any work, and
reaches the Hall, the Arcade and the Trunk (placeholders until their own Epics).
**Date Created:** 2026-12-01
**Target Close Date:** —
**Actual Close Date:** 2026-12-02

## Authority and rulings

- **The reference is the finished Apple Keep, [EP-061]** ([`Closed/Epic-EP-061.md`](Epic-EP-061.md)) and every ruling in its
  Sprints [SP-245]–[SP-253]. ⚠️ **Linux adopts Apple's shape**; it differs only where that is right on Linux (the Ubuntu desktop, the
  mouse and keyboard, no pinch through every input path). Mirror the FINISHED surface, never a placeholder Apple replaced.
- **Design:** `docs/Inkwyn_Revision_0.4/`; rulings carried from EP-061: existing contracts unchanged, new ADDITIVE `scrivi_*` allowed (R1);
  Apple first, Linux after (R4) — this is that "after".
- **Porting order:** [`../Scrivi_Platform_Porting_Outline_v0_1.md`](../../Scrivi_Platform_Porting_Outline_v0_1.md) — ABI binding → data
  models → read-only surfaces → editing → navigation.
- **Verification:** live passes on `scrivi-vm` count; any pass that needs the rig (x86_64, GPU) is held under [EP-057] and never holds a
  Sprint open.

## What exists (read 2026-12-01)

- **The core is done.** All 13 Keep endpoints exist and are boundary-tested: `scrivi_keep_get` / `_apply` / `_organize` /
  `_make_room` / `_ground` / `_weave`, `scrivi_get_project_summary`, `scrivi_set_project_literary`, `scrivi_folio_construction`,
  `scrivi_artwork_generate` / `_history` / `_commit` / `_restore`. **Linux binds none of them** — `ScriviBridge` has no Keep call.
- **Linux today:** the Landing is its own `LandingWindow` (`QMainWindow` hosting `Landing.qml`, 470 lines: recents, New, Open);
  project windows are Qt Widgets (`ScriviWindow`, `SceneInspector`, …). No `QUndoStack` anywhere; Settings… is Edit ▸ Settings… (Ctrl+,).
- **Apple's app side is ~3,200 lines of Swift:** `KeepModel.swift` (1,213), `KeepView.swift` (1,051), `KeepArtwork.swift` (350),
  `KeepWeave.swift` (316), `KeepGround.swift` (263). ⚠️ **Some of it is logic, not drawing** — the Weave's crossing order (decided at
  rest, kept by sequence while moving), the rummage push, the Shelf's drop slot, the disturbance envelope and field, the Ground's rest
  cycle. A Linux port re-derives each, and two platforms that must look the same would then each own a copy (Q2).

## Acceptance Criteria

Each mirrors EP-061's criterion of the same number, on Linux (Ubuntu 26.04, Qt 6.4+).

- [x] **L1 — Destinations.** The destination glyph opens a menu of the four (Keep, Hall, Arcade, Trunk), the current one marked; the
      Hall, Arcade and Trunk show the placeholder (name, invitation, empty surface), as on the Mac. ✅ SP-254.
- [x] **L2 — The Keep is the launch window.** It replaces `Landing.qml`; Begin a Story creates and admits; Add a Work… opens or imports
      (Open, Manuscript, Scrivener, Archive); cancelling changes nothing. The first launch admits the recents as the first Folios,
      placed by Organize — and from then on **there is no recents list**: the Keep is the writer's list of works (Q4). No disk scan. ✅ SP-254.
- [x] **L3 — A Folio for every work**, without opening it: title within its boundary, pen name, word count, and at larger scales
      chapters and scenes — one `scrivi_get_project_summary` per work, never on the UI thread. ✅ SP-254.
- [x] **L4 — Form and the bar:** chosen by the writer (notches 2/1/0, nascent 3:2 → mature 2:3), suggestions dismissible, Change the Bar…. ✅ SP-254.
- [x] **L5 — Growth:** the same frontier as the Mac for the same work (the core's construction); accretes and shreds visibly; further volumes. ✅ SP-254.
- [x] **L6 — Manipulation:** select brings forward; double-click opens the manuscript window; context menu (no Z change); drag with soft
      bounds; per-Folio scale (Ctrl+wheel, Adjust Size…, Restore Default Size — ⛔ never gesture-only); Bring to Front / Send to Back;
      rummage (a shake while dragging pushes neighbours aside in X and Y, never Z). ✅ SP-255.
- [x] **L7 — Shelf:** left or right, spines over the Keep's edge, never hidden; drag in commits only on drop; the Folio morphs to a spine
      and back; Arrange by…, title search; growth while shelved reconciles on return. ✅ SP-256.
- [x] **L8 — Organize…:** order / group / spacing, strewn not rows, one undo, choices remembered. ✅ SP-256.
- [x] **L9 — Spatial undo:** every deliberate Keep operation one undoable, redoable step (Edit ▸ Undo, Ctrl+Z), separate from the
      manuscript's history. ✅ SP-255.
- [x] **L10 — Artwork:** generated automatically; Another Symbol; Generated Design; Cover Image; the artwork History (Use This Design adds
      an entry); the glyph drawn in (0.25 s). ⚠️ The committed image is the same file format as the Mac's, so a project carried between
      them shows the same art. ✅ SP-257.
- [x] **L11 — Ground and Weave:** the membership-seeded Ground and the elevated Weave with the signed-off crossing, ambient and responsive
      (selection, drag, rummage, release, growth); the Awakening at the first presentation in each launch. ✅ SP-258 (Ground), SP-259 (Weave).
- [x] **L12 — Startup and Settings:** Resume previous workspace (default) / previous destination / always the Keep; Settings ▸ Keep —
      Ground (Activity, Prominence, Complexity), Weave (Activity, Density, Responsiveness), Rest, Shelf side, Glyph Style, Restore Keep
      Defaults (this section only). ✅ SP-258, SP-259.
- [x] **L13 — Accessibility and motion:** every gesture has a command; keyboard reachable; Folios named to assistive technology (AT-SPI);
      reduced motion shows final states (Q3); nothing drawn while the window is hidden or minimized; input never waits for an animation. ✅ SP-258, SP-259.
- [x] **L14 — Tests and CI:** a `ScriviBridge` binding test for every Keep endpoint; a headless smoke per Sprint (wrapped, offscreen, as
      the others); live passes on `scrivi-vm`; CI green. ✅ SP-254–SP-259; CI ✅ green on `0f0d352` (runs 46990773445 Linux App, 46990773496 ScriviCore, 46990773530 Apple).

## Questions to rule

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What the Keep is built with.** | **Qt Widgets: one `KeepSurface` widget that paints the Ground, the Weave and the Folios with `QPainter`** and hit-tests them itself, the Shelf an overlay widget beside it, inside `LandingWindow` (which becomes the Keep window); `Landing.qml` retired. The Linux shell is Widgets; a 20 fps animated surface with custom hit-testing is simplest as one painted widget. (Alternative: QML `Canvas`/`Shape` — a second paradigm for one window, and `Landing.qml` is the only QML left.) |
| **Q2** | **The logic Apple keeps in Swift.** | **Move the two pieces that must agree across platforms into the core, as additive endpoints, and have Apple adopt them in the same Sprint:** the Weave's crossing order (`scrivi_keep_weave_crossings` — at rest, then kept by sequence) and the rummage push (`scrivi_keep_rummage`). Port the rest — drawing, the disturbance envelope, the Ground's clock — as straight translations with their constants named alike. ⚠️ Without this, the over-under the user signed off would exist twice. |
| **Q3** | **Reduce Motion on Linux** (no single system switch). | Honour GNOME's `org.gnome.desktop.interface enable-animations` where present, plus **Reduce Motion** in Settings ▸ Keep. Either one stills it: final states, no Awakening, no disturbance. |
| **Q4** | **The Landing's job moves to the Keep.** | ✅ **Ruled (amended):** the recents become the first set of Folios in the Keep, and **the recents list does not exist after that** — no File ▸ Open Recent, no recents anywhere; `RecentsStore` serves only that first admission, then is retired. The Keep window keeps the Landing's menu bar and its New and Open verbs. Closing the last project window shows the Keep, as Landing does today ([R-Q3]). |
| **Q5** | **Spatial undo.** | A `QUndoStack` owned by the Keep: each operation one command (drag with its bring-forward and rummage as one, as on the Mac); Edit ▸ Undo / Redo in the Keep window only, never mixed with a manuscript's history. |
| **Q6** | **Scale without pinch.** | Ctrl+wheel over a Folio (the Mac's ⌥-scroll), Adjust Size… and Restore Default Size; a touchpad pinch only where Qt delivers it — never the only path (the VNC/RDP paths drop gestures). |
| **Q7** | **The artwork image.** | Linux renders the design's strokes to the same 512 × 512 PNG with `QPainter` and commits it through `scrivi_artwork_commit`; a cover through `QFileDialog`. A render study (Mac image beside Linux image, same design) before it ships. |
| **Q8** | **Fonts and the Folio's writing.** | The desktop's own UI font, as the Mac's Keep uses the system font (not the manuscript's bundled faces), at sizes matched to the Mac's text styles; checked side by side in the S1 live pass. |
| **Q9** | **Sprints.** | Five, in porting order: **S1** binding + the Keep window + read-only Folios + destinations (L1–L5 read side); **S2** handling + spatial undo (L6, L9); **S3** Shelf + Organize (L7, L8); **S4** artwork (L10); **S5** Ground, Weave, Awakening, Settings, Q2's core endpoints (L11, L12). L13 and L14 run through all. |
| **Q10** | **Order against the other Linux Epics.** | This first; the Linux Hall, Arcade and Trunk follow their Apple Epics (EP-063–EP-065), not this one. [EP-056] (the `.deb`) still waits for all four. |

## Rulings (user, 2026-12-01: *"Q4:  The recents become the first set of folios in the Keep.  The recent list does not need to exist.  The wording may be construed as an intent to keep a recents list somewhere.  Q1-Q10 as recommended (assuming the above for Q4)."*)

- **Q1–Q3, Q5–Q10 — as recommended.** Qt Widgets (one painted `KeepSurface`, the Shelf an overlay; `Landing.qml` retired); the
  crossing order and the rummage push move into the core, the Mac adopting them in the same Sprint; Reduce Motion from GNOME's
  `enable-animations` plus a Keep setting; a `QUndoStack` for spatial undo; Ctrl+wheel and menu commands for scale; the same artwork PNG
  (a side-by-side render study first); the desktop UI font; five Sprints in porting order; this Epic before the Linux Hall, Arcade, Trunk.
- **Q4 — amended:** the recents are the Keep's first Folios, and then no recents list exists anywhere (see the table).

## Out of scope

The Hall, Arcade and Trunk beyond their placeholders; the Birth ceremony (open past EP-061, O-04); [I-0377] (an Apple picker issue —
stays in the backlog, user 2026-12-01); [EP-056]'s packaging.

## Sprints

| Sprint | Scope | Status |
|---|---|---|
| [SP-254] | S1 — the binding, the Keep window and destinations, read-only Folios, form and bar (L1–L5) · T-0741–T-0745 | ✅ Closed 2026-12-01 → [`../Sprints/Closed/Sprint-SP-254.md`](../../Sprints/Closed/Sprint-SP-254.md) |
| [SP-255] | S2 — handling a Folio and spatial undo (L6, L9) · T-0746–T-0749 | ✅ Closed 2026-12-01 → [`../Sprints/Closed/Sprint-SP-255.md`](../../Sprints/Closed/Sprint-SP-255.md) |
| [SP-256] | S3 — the Shelf and Organize… (L7, L8) · T-0750–T-0753 | ✅ Closed 2026-12-02 → [`../Sprints/Closed/Sprint-SP-256.md`](../../Sprints/Closed/Sprint-SP-256.md) |
| [SP-257] | S4 — Folio artwork (L10) · T-0754–T-0757 | ✅ Closed 2026-12-02 → [`../Sprints/Closed/Sprint-SP-257.md`](../../Sprints/Closed/Sprint-SP-257.md) |
| [SP-258] | S5a — the Ground, the Awakening, Settings ▸ Keep, Reduce Motion (L11 Ground, L12, L13) · T-0758–T-0761 | ✅ Closed 2026-12-02 → [`../Sprints/Closed/Sprint-SP-258.md`](../../Sprints/Closed/Sprint-SP-258.md) |
| [SP-259] | S5b — the Weave, and `scrivi_keep_weave_crossings` with the Mac adopting it (L11 Weave, L12, L13) · T-0762–T-0765 | ✅ Closed 2026-12-02 → [`../Sprints/Closed/Sprint-SP-259.md`](../../Sprints/Closed/Sprint-SP-259.md) |

S5 is two Sprints ([SP-258] Q1, ruled — Q9 amended to six): S5a ([SP-258]), then S5b (the Weave and the crossing endpoint), planned after it.

## Scope Notes

- 2026-12-02 — ✅ **CLOSED** (user, 2026-12-02: *"Close EP-066"*) → `Closed/Epic-EP-066.md`.
- 2026-12-02 — 🟠 **COMPLETE** (user, 2026-12-02: *"Fix both, complete"*). Audit Check: F1 L1–L14 unticked though every Sprint closed — ticked, each citing its Sprint; F2 SP-258/SP-259 still said CI ⏳ — CI ✅ green on `0f0d352` (runs 46990773445 Linux App, 46990773496 ScriviCore, 46990773530 Apple), recorded. Nothing systemic; no Audit recommended.
- 2026-12-02 — [SP-259] (S5b) ✅ closed (user, 2026-12-02: *"Close SP-259"*): the Weave on Linux (L11 Weave), its crossing order in the core with the Mac adopting it (Epic Q2), L12 and L13 for the Weave. Live pass ✅ (user, 2026-12-02: *"Live pass done"*). ctest 940/940; ⏳ CI on the next push.
- 2026-12-02 — [SP-259] Q1–Q10 ruled as recommended (user, 2026-12-02: *"As recommended"*).
- 2026-12-02 — S5b planned as [SP-259] (user, 2026-12-02: *"Plan S5b"*): the Epic's one remaining core change (Q2's crossing order, the Mac adopting it in the same Sprint) and the Weave on Linux. Q1–Q10 to rule. After it, every L has its Sprint: the Audit Check before the Epic close.
- 2026-12-02 — [SP-258] (S5a) ✅ closed (user, 2026-12-02: *"Close SP-258"*): L12 and the Ground half of L11 met on Linux, L13 finished; the render study matched the Mac (mean difference 0.195/255). Live pass ✅ steps 1–11 (user, 2026-12-02: *"committed pulled and built. steps 1-11 pass."*). Linux CI (Qt 6.4) fixed at close — `QTimeZone::UTC` and SP-257's §9 drag flake. S5b (the Weave) is next to plan.
- 2026-12-02 — [SP-258] Q1–Q10 ruled as recommended (user, 2026-12-02: *"As recommended"*): ⚠️ **Q9 amended** — S5 splits into S5a ([SP-258]) and S5b (the Weave, `scrivi_keep_weave_crossings` with the Mac adopting it); six Sprints in all.
- 2026-12-02 — S5 planned as [SP-258] (user, 2026-12-02: *"Plan S5"*). Its Q1 proposes two Sprints, as the Mac did: S5a here; S5b the Weave, with `scrivi_keep_weave_crossings` in the core and the Mac adopting it (Epic Q2). ⚠️ If ruled, Epic Q9 becomes six Sprints.
- 2026-12-02 — [SP-257] (S4) ✅ closed (user, 2026-12-02: *"Close SP-257"*): L10 met on Linux; the render study matched the Mac (mean difference 0.01/255). Two Shelf defects found after its live pass and fixed in it: [I-0381] (Linux) and [I-0382] (Apple: Mac, iPad, iPhone).
- 2026-12-02 — [SP-257] (S4) live pass ✅, steps 1–11 (user, 2026-12-02: *"Live PAss Steps 1-9 all pass."*; *"committed pulled and built. steps 10-11 pass."*).
- 2026-12-02 — [SP-257] Q1–Q8 ruled as recommended (user, 2026-12-02: *"As recommended"*).
- 2026-12-02 — S4 planned as [SP-257] (user, 2026-12-02: *"Plan S4"*); no core change (the artwork endpoints were bound in S1). It opens with the render study (Epic Q7).
- 2026-12-02 — [SP-256] (S3) ✅ closed (user, 2026-12-02: *"Close SP-256"*): L7 and L8 met on Linux; the Mac's undo race (found in S2) reproduced and fixed. ⚠️ `keep_atspi.sh` still covers Folios only; spines are checked in-process.
- 2026-12-02 — [SP-256] (S3) live pass ✅, all 11 steps (user, 2026-12-02: *"committed pulled and built. live pass passes all 11 steps."*); ⏳ close.
- 2026-12-01 — S3 planned as [SP-256] (user, 2026-12-01: *"Plan S3"*); it carries the Mac's undo race from S2 as T-0753 (test first).
- 2026-12-01 — [SP-255] (S2) ✅ closed (user, 2026-12-01: *"Close SP-255"*): L6 and L9 met on Linux; `scrivi_keep_rummage` in the core, the Mac adopting it; the Orca focus-return fix with `keep_atspi.sh`. ⚠️ Open on the Mac: its `KeepModel.apply` may drop an uncommitted ⌥-scroll size if an undo lands mid-run (found on Linux, not reproduced on the Mac).
- 2026-12-01 — [SP-255] Q1–Q6 ruled as recommended (user, 2026-12-01: *"As recommended"*): ⚠️ Q2's `scrivi_keep_rummage` comes in S2, not S5 (Q9 amended for that endpoint only); the crossing order stays in S5.
- 2026-12-01 — S2 planned as [SP-255] (user, 2026-12-01: *"Plan S2"*). ⚠️ Its Q1 asks to bring Q2's `scrivi_keep_rummage` forward from S5 (Linux needs the push now).
- 2026-12-01 — [SP-254] (S1) ✅ closed (user, 2026-12-01: *"Close SP-254"*): L1–L5 met on Linux; the Folio's unwritten cells given their own tone on BOTH platforms (live pass step 4). S2 carries the amended Q7 (remove a dimmed Folio).
- 2026-12-01 — SP-254 Q1–Q7 ruled (user, 2026-12-01: *"Q4/Q7: I want to make sure that, dimmed Folios are easily removed from the Keep, even when they cannot be found.  Otherwise, Q1-Q7 are accepted as recommended."*). ⚠️ **S2 carries it:** Remove from the Keep works on a dimmed (unreachable) Folio without resolving it — context menu and Delete, one undoable step (L6, L9).
- 2026-12-01 — 🟡 activated; S1 = [SP-254] planned (user, 2026-12-01: activate EP-066 and plan S1).
- 2026-12-01 — Q1–Q10 ruled (user, 2026-12-01: *"Q4:  The recents become the first set of folios in the Keep.  The recent list does not need to exist.  The wording may be construed as an intent to keep a recents list somewhere.  Q1-Q10 as recommended (assuming the above for Q4)."*); Q4 amended: no recents list after the first admission.
- 2026-12-01 — drafted from the closed EP-061 and a read of the Linux app (user, 2026-12-01: *"Plan the Linux Keep Epic.  Keep I-0377 in the backlog for now."*). Q1–Q10 to rule.

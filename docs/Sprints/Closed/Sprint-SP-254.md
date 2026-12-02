---
sprint: SP-254
epic: EP-066
status: Closed
platform: Linux
created: 2026-12-01
---

# SP-254 — `[Linux]` [EP-066] S1: the Keep window and its Folios

**Status:** ✅ **CLOSED** 2026-12-01 (user, 2026-12-01: *"Close SP-254"*) — AC1–AC5 met; AC6's CI was still running at close (Linux ✅ and Apple ✅ on `c8e7f39`, the SP-254 code; Apple ✅ on `b973151`) and is checked after. Live pass ✅ on `scrivi-vm` (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*). Activated 2026-12-01 (user: *"Implement SP-254"*). Q1–Q7 ruled (user, 2026-12-01: *"Q4/Q7: I want to make sure that, dimmed Folios are easily removed from the Keep, even when they cannot be found.  Otherwise, Q1-Q7 are accepted as recommended."*); Q4/Q7 amended (below). Created with EP-066's activation (user, 2026-12-01: activate EP-066 and plan S1).
**Epic:** [EP-066] → [`../Epics/Epic-EP-066.md`](../../Epics/Closed/Epic-EP-066.md) — S1 of 5 (Epic Q9). Closes **L1**, **L2**, **L3**, **L4**,
**L5**; feeds L13, L14.
**Carries:** [T-0741] the Keep binding · [T-0742] the Keep window and the destinations · [T-0743] Begin a Story, Add a Work and the
first admission · [T-0744] the Folio, read-only · [T-0745] form and the bar.
**Reference:** the closed Apple Sprints [SP-246] (the shell) and [SP-247] (the Folio) and their rulings — Linux mirrors their FINISHED
surface (Epic, *Authority*).
**Size:** L — no core change; one new painted widget (`KeepSurface`); the Landing window changes role and its QML is retired.

---

## What reading the code found (2026-12-01)

- **No Keep call on Linux.** `ScriviBridge` (2,526 lines) binds none of the 13 Keep endpoints; `bridge_parity_smoke` is the existing
  pattern for a binding test.
- **The Landing is QML inside Widgets:** `LandingWindow` (`QMainWindow`) hosts `Landing.qml` (470 lines) in a `QQuickWidget`. The QML
  does more than show recents — it **bootstraps the identity**, runs **the open flow** (the "Opening this project…" progress, the
  *can't open yet* repair dialog, the error text) and hosts **`NewProjectDialog.qml`** (Title, Slug, Author, Location). Retiring the QML
  (Epic Q1) means each of those moves to Widgets, not only the list.
- **QML is used nowhere else.** After the Landing and the New Project dialog, `Qt6::Quick` / `QuickWidgets` / `Qml` serve only
  `QML_ELEMENT` registrations on `ScriviBridge` and `RecentsStore` (`CMakeLists.txt:27, 207–209, 311, 341, 375`) → Q2.
- **The lifecycle today ([R-Q3]):** Landing **stays shown** when a project opens; closing the last project window shows it; closing it
  hides rather than quits while projects are open (`LandingWindow.cpp:74–92`). The Mac's Keep is **dismissed** when a project opens
  and reopened when the last closes ([SP-246] Q1) → Q5.
- **Recents:** `RecentsStore` (`<appSupportRoot>/recents.json`) has exactly one consumer, `Landing.qml`. No project window has an
  Open Recent menu.
- **The glyphs are already exported:** `resources/glyphs/inkwyn.destination.{keep,hall,arcade,trunk}-{small,medium,large}.svg` and
  `inkwyn.menu.expansion-*` exist (EP-060's pipeline). `GlyphIcon` draws them.
- **Apple's Folio logic to translate** (`Inkwyn/Views/KeepModel.swift`, `KeepView.swift`): the construction → path drawing, the text
  inside the boundary, the scale tiers for chapters and scenes, the strewing of an admission. All of it is drawing or calls an endpoint;
  none of Epic Q2's shared logic (crossings, rummage) is in S1.

## Questions — ✅ ruled 2026-12-01, as recommended except Q4/Q7's amendment

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **How much to bind.** | **All 13 Keep endpoints in S1**, each with a binding test (L14) — the porting order's first layer, done once; S2–S5 then only use them. (Alternative: the seven S1 calls — `keep_get` / `_apply` / `_organize` / `_make_room`, `get_project_summary`, `set_project_literary`, `folio_construction` — and the rest with their Sprint.) |
| **Q2** | **The New Project dialog, and Qt Quick.** | **Port `NewProjectDialog.qml` to a Widgets *Begin a Story* dialog** — its four fields plus **Form** (default Novel, as [SP-246] Q5) — and **drop `Quick`, `QuickWidgets` and `Qml` from the build** (and the `QML_ELEMENT` registrations). One UI paradigm; one fewer Ubuntu dependency for [EP-056]. |
| **Q3** | **What admits a work.** | **As the Mac ([SP-246] Q4): only Begin a Story and Add a Work… admit.** File ▸ Open from a project window and the session restore **open without admitting**. |
| **Q4** | **The first admission, and `recents.json`.** | When `keep.json` does not exist, admit **every** recents entry — the unreachable ones too, dimmed with *Not available* ([SP-246] Q7), so nothing the writer had is lost — strewn by Organize's defaults; then **delete `recents.json`** and remove `RecentsStore` (Epic Q4: no recents list anywhere). Once `keep.json` exists, no seed ever runs again. ✅ **Amended with Q7:** a dimmed Folio must be easy to remove. |
| **Q5** | **The Keep window's lifecycle.** | **As the Mac:** hidden when a project opens, shown when the last project window closes (already so), **Window ▸ The Keep** in every project window to bring it back. Closing it still hides, never quits, while projects are open. (Alternative: keep today's Linux behaviour — it stays behind the project windows; then S5's ambient motion must stop when it is covered, which Qt cannot tell us reliably under Wayland.) |
| **Q6** | **The destination control.** | **As the Mac ([SP-246] Q2, Q3, Q8):** the current destination's glyph is the Menu Expansion, top-left; its menu as the Mac's finished one (`KeepView.swift:55–80`): Begin a Story…, Add a Work ▸ (Inkwyn Project…, External Document…, Scrivener Project…, Archive…), Inkwyn Settings…, then the four destinations (current marked). Undo/Redo, Organize… and Shelf join with their Sprints. Hall, Arcade and Trunk swap the Keep's surface for the placeholder (glyph, name, invitation, empty surface) in the same window. Begin a Story also sits at the bottom centre. |
| **Q7** | **An unreachable work.** | Dimmed, *Not available* and the reason, never removed automatically ([SP-246] Q7). **Remove from the Keep** waits for S2 with spatial undo (L9), so every removal is undoable from the first. ✅ **Amended:** *dimmed Folios are easily removed from the Keep, even when they cannot be found* — Remove from the Keep never needs to resolve the work (it forgets the placement by `projectID` only), is in the Folio's context menu and on Delete, and is carried into S2 as an acceptance criterion (Epic record). |

## Acceptance criteria

- [x] **AC1** — [T-0741] every bound Keep endpoint has a `ScriviBridge` method and a binding test through `scrivi_*` (keep_bridge_smoke,
      wrapped, offscreen); a refused call returns its error, never a crash.
- [x] **AC2** — [T-0742] the Keep window replaces the Landing (Q5's lifecycle); the destination menu (Q6) opens the Hall, Arcade and Trunk
      placeholders and returns to the Keep; `Landing.qml` is gone (and Qt Quick, per Q2). The open flow's progress, repair dialog and
      errors work from the Keep as they did from the Landing.
- [x] **AC3** — [T-0743] Begin a Story creates, admits at the centre (others pushed aside, `scrivi_keep_make_room`) and opens; Add a Work…
      opens or imports and admits; cancelling leaves `keep.json` byte-for-byte unchanged; an already-admitted work moves nothing; File ▸ Open
      and the restore do not admit (Q3); the first launch admits the recents and then no recents list exists (Q4).
- [x] **AC4** — [T-0744] a Folio per work without opening it: one `scrivi_get_project_summary` per work, never on the UI thread; the shape
      from `scrivi_folio_construction`; title inside the boundary, pen name, word count, chapters and scenes at larger scales; click selects,
      double-click opens the manuscript, context menu Open Manuscript; an unreachable work per Q7; each Folio named to AT-SPI and reachable
      by keyboard (Tab / arrows, Return opens).
- [x] **AC5** — [T-0745] notches 2/1/0 and 3:2 → 2:3 as on the Mac for the same work; growth accretes and shreds visibly on return to the
      Keep; further volumes; the Folio's context menu as the Mac's (`KeepView.swift:435–452`) — Literary Form ▸, Change the Bar…, and while there is a suggestion Make It a … / Dismiss the Suggestion — through `scrivi_set_project_literary`.
- [x] **AC6** — a headless smoke per Task (wrapped, offscreen, as the others); ctest green on the Mac and on `scrivi-vm`; a live pass on
      `scrivi-vm`, including a side-by-side with the Mac for the same works (Epic Q8's fonts); CI green.

## Progress log

- **2026-12-01** — planned with EP-066's activation. Q1–Q7 to rule.
- **2026-12-01** — Q1–Q7 ruled (user, 2026-12-01: *"Q4/Q7: I want to make sure that, dimmed Folios are easily removed from the Keep, even when they cannot be found.  Otherwise, Q1-Q7 are accepted as recommended."*); Q4/Q7 amended: removing a dimmed Folio must be easy, and must not need the work to be found.
- **2026-12-01** — 🟡 activated and **built** (user, 2026-12-01: *"Implement SP-254"*):
  - **[T-0741]** all 13 Keep endpoints on `ScriviBridge` (`keepGet` … `artworkRestore`), no identity needed; `keep_bridge_smoke`
    (13 endpoints through the bridge, writes read back, a refused op reported).
  - **[T-0742]** `LandingWindow` is the Keep's window: `KeepSurface` (one painted widget, Epic Q1) in a stack with the destination
    placeholder; the destination glyph-menu top-left (Q6), Begin a Story at the bottom centre; the open flow, its progress, the
    repair dialog and the errors moved from `Landing.qml`; Window ▸ The Keep in every window; hidden when a project window
    finishes loading (Q5, `AppEnvironment::projectWindowLoaded`). ⛔ **Retired:** `Landing.qml`, `NewProjectDialog.qml`,
    `RecentsStore`, Qt Quick / QuickWidgets / Qml from the build (Q2), and `quit_smoke` (it tested only the QML engine's quit
    wiring, which no longer exists). `persistence_smoke` and `lifecycle_smoke` now persist and reopen through the Keep.
  - **[T-0743]** `BeginStoryDialog` (Title, Slug, Author, **Form**, Location); Begin a Story, Add a Work ▸ (Inkwyn Project…,
    External Document…, Scrivener Project…, Archive…), File ▸ New and the imports admit; File ▸ Open and the restore do not
    (Q3). Admission at the centre through `scrivi_keep_make_room`, one batch.
  - **[T-0744]** `KeepModel` (summaries, constructions and growth off the UI thread) and the Folio drawn as the Mac's
    `FolioShape`: notches, frontier, volumes behind, the suggestion's ghost, the writing inside by tier; click selects and brings
    forward, double-click opens, the context menu; keyboard (Tab / arrows / Return / Shift+F10); each Folio an AT-SPI child named
    by its title.
  - **[T-0745]** Literary Form ▸, Change the Bar… (Use the Default), Make It a … / Dismiss the Suggestion.
  - **Tests** (Docker, Ubuntu 24.04 / Qt 6.4 arm64 — ⚠️ `scrivi-vm` was not running): ctest **933/933**; Linux smokes
    **51/51** (`dumas_world_fixture` is a fixture generator, skipped as §9 says), `keep_smoke` and `keep_bridge_smoke` new and in
    CI. Mutation checks: admitting on File ▸ Open, and keeping `recents.json`, each fail `keep_smoke`. A render of the window
    caught a grid of holes in every Folio (odd-even fill over overlapping cells) — fixed (winding fill).
  - ⚠️ **Found while building — for the live pass to judge:**
    1. **A recents entry with no readable project has no projectID**, but the Keep keys works by projectID. It is admitted as
       `recent:<path>` (dimmed, *Not available*) and takes its real ID, in the same place, the first time its project can be
       read (`keep_smoke` §6). Removing it is S2's (the amended Q7).
    2. **Q8's fonts:** the Mac's Folio title is the system SERIF (`.serif`), not the UI font. Linux draws the title in the
       desktop's serif and the rest in the UI font, matching the Mac rather than Q8's premise.
    3. **Reduce Motion** (Epic Q3) arrives with Settings in S5; until then the growth animation always runs (≤ 1.5 s) — a
       `shortcut:` comment in `KeepModel.cpp`.
    4. The CI and Docker images still install the QML packages; nothing uses them now. Left for [EP-056]'s packaging.
    5. The ABI gap audit is a 2026-08-24 snapshot and is not edited (as SP-245 found).
- **2026-12-01** — **on `scrivi-vm`** (user, 2026-12-01: *"I pulled and built on the VM.  "Inkwyn (Linux) 1.0.467 (c8e7f39), Qt 6.10.2" .  You can conduct your tests and then give the Live Pass steps."*):
  ctest **933/933** (`-j6`), Linux smokes **51/51**. **Over a real AT-SPI bus** (own D-Bus session and Xvfb, the real app): each
  Folio is a `button` child of the Keep, named by its title, described (*"Not available. It is not where it was — its drive may
  be away."*), not ENABLED when dimmed, with the actions Press and ShowMenu; the destination control reads *"The Keep menu"*.
  ⚠️ **Pre-existing, not this Sprint's — filed as [I-0380]:** `accessibility_atspi.sh` (the manuscript over AT-SPI; not in CI) fails — it expects a
  chapter end to read as an empty line, but since SP-184's live pass (`1228d3b`, 2026-11-06) it reads *"End of chapter"*.
  The VM's `recents.json` (19 entries) was copied to `~/recents-backup-2026-12-01.json` before the first launch, so step 1 can
  be repeated.
- **2026-12-01** — **live pass on `scrivi-vm`:** steps 1–3 and 5–10 ✅; step 4 ⚠️ (user, 2026-12-01: *"1. passed.  2. passed.  3. passed.
  4. passed?  The folios do not appear to be growing visibly.  No pixelation is shown on any available work.  5. passes.  6. passes.
  7. passes.  8. passes.  9. passes.  10. passes."*). **Investigated** (a copy of the VM's profile, the real app under Xvfb, a
  screenshot): the frontier IS drawn — *The River of Time* (153 of a 200-word bar) shows its ragged foot — but the grown cells (paper,
  ≈ 251/248/241) and the faint empty ones (paper at 45 % over the Keep's warm grey, ≈ 242/238/231) differ by about 9 levels: next to
  invisible. Two further reasons growth is hard to see: a paragraph against a novel's 50,000-word bar fills about 0.2 % of the
  Folio (a handful of cells), and the Mac's Folios show growth mostly through the glyph, drawn only where the Folio has grown
  (SP-250) — Linux has no artwork until S4. ⏳ To rule (below the steps).
- **2026-12-01** — **step 4 ruled: stronger contrast, both platforms** (user, 2026-12-01: *"I think stronger contrast on both
  platforms.  Keeping in mind that, while you are testing in Light Mode, I am primarily testing in Dark Mode."*). Built: the
  envelope's unwritten cells take a tone of their own — Light (0.86, 0.83, 0.78) at 60 %, Dark white 0.17 at 60 % — not the paper at
  45 %; and the Dark paper rises from white 0.24 to 0.32 (on Linux it had been DARKER than the top of the Keep's grey). Grown vs
  unwritten: ~9 levels → ~25–45, both modes. Mac `KeepView.swift` (`FolioShape`, and `SpineView`'s paper to match); Linux
  `KeepSurface.cpp`. Checked by render on Linux in both modes (a half-grown Folio's frontier now plain). Linux Keep smokes green;
  Mac tests ✅ (`** TEST SUCCEEDED **`), iOS 41/41. ⚠️ The Mac and iOS builds first failed before compiling: `build/`,
  `build-iphonesimulator/` and `build-iphoneos/` held CMake caches made when the repo was `…/Xcode-Projects/Scrivi`; each was
  MOVED aside (`*.stale-Scrivi-path`, not deleted) and regenerated. ⚠️ `build.stale-Scrivi-path` escaped `.gitignore` (`/build/`, `/build-*/`) and was committed — the push was refused (a 141 MB file); it was dropped from the unpushed commit and moved OUT of the repo, to `~/Xcode-Projects/Inkwyn-stale-builds/build`. `build-coretests/`, `build-tests/` and `build-sp186-mac/`
  still point at the old path (no Xcode phase uses them). ⏳ Step 4 again, on the Mac and `scrivi-vm`, in Dark Mode.
- **2026-12-01** — step 4 ✅ on the new contrast, and the live pass complete (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*). T-0741–T-0745 → ✅ Verified. CI: Apple ✅
  and Linux ✅ on `c8e7f39` (the SP-254 code, both Keep smokes); Apple ✅ on `b973151`, Linux running at the time of writing.

## Live pass — `scrivi-vm` (✅ 2026-12-01)

Build with `platforms/linux/deploy-to-rig.sh` (`SCRIVI_RIG=scrivi-vm`); Help ▸ About shows the build.

1. **First launch:** with a `recents.json` from the old Landing in `~/.local/share/Scrivi`, launch. Every entry is a Folio,
   strewn; one whose project is gone is dimmed, *Not available*, with the reason. `recents.json` is gone.
2. **Destinations:** the Keep's glyph and name top-left; its menu: Begin a Story…, Add a Work ▸, Inkwyn Settings…, then the four
   destinations (the Keep checked). The Hall, Arcade and Trunk show glyph, name, invitation and nothing else; back to the Keep.
3. **Begin a Story:** the dialog asks Form (Novel). Begin → the Folio appears at the centre, any it overlaps nudged aside; the
   project window opens and the Keep steps aside. Repeat and Cancel → nothing changes.
4. **Return:** write a paragraph, close the project. The Keep returns and that Folio grows (visibly).
5. **Add a Work ▸ Inkwyn Project…** admits and opens; **File ▸ Open** from a project window opens WITHOUT admitting.
   Add a Work ▸ External Document… / Scrivener Project… / Archive… make a work and admit it.
6. **Handling:** click selects and brings forward; double-click opens; right-click: the title and words, Open Manuscript,
   Literary Form ▸, Change the Bar…, and — while suggested — Make It a … / Dismiss the Suggestion. Right-click on the bare Keep:
   the Keep's menu.
7. **Form and the bar:** Short Story → two notches, Novella → one, Novel → none; Change the Bar… and Use the Default; past the
   bar, volumes stand behind.
8. **Keyboard and Orca:** Tab into the Keep selects a Folio; arrows move; Return opens; Shift+F10 opens its menu. Orca reads each
   Folio's title and, as its description, pen name, words and form.
9. **Window ▸ The Keep** from a project window brings the Keep back.
10. **Side by side with the Mac** for the same works: shape, notches, text sizes and fonts (Epic Q8).
- **2026-12-01** — ✅ **closed** (user, 2026-12-01: *"Close SP-254"*). T-0741–T-0745 archived to `Tasks/Verified/`. AC6: CI on `b973151` (Linux) still running at close — checked after.
- **2026-12-01** — AC6 ✅ after the close: Scrivi Linux App CI ✅ on `b973151` (run 46715638765), Scrivi Apple CI ✅ (run 46715639018).

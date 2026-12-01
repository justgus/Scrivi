---
sprint: SP-246
epic: EP-061
status: Closed
platform: Apple
created: 2026-11-29
---

# SP-246 — `[Apple]` [EP-061] S2: the shell

**Status:** ✅ **CLOSED** 2026-11-29 (user, 2026-11-29: *"We should not hold the tasking as dependent on the CI pass.   I don't want to stop moving forward because the CI step hasn't completed yet."*) — AC1–AC5, AC7, AC8 met; AC6's CI was still running at close (Apple CI ✅ on `ba837f9`) and is checked after. Activated 2026-11-29 (user: *"Q10-Q13 as recommended … implement SP-246"*). Created 2026-11-29 (user: *"Plan S2"*).
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../Epics/Epic-EP-061.md) — S2 of 6. Closes **AC1**, **AC2**, and AC12's
**startup** half (Keep Settings is S6). Feeds AC14.
**Carries:** [T-0712] the destination shell · [T-0713] the Keep as the launch panel · [T-0714] Begin a Story, Add a Work and the
first-launch seed · [T-0715] the startup preference · [T-0716] the works strewn, not in rows · [T-0717] dragging a work.
**Platforms:** the Mac, iPad and iPhone together (as EP-055 / EP-060). Linux adopts in its own Epic (R4). **No visionOS build.**
**Builds on:** [SP-245]'s endpoints — `scrivi_keep_get` / `scrivi_keep_apply`, `scrivi_get_project_summary`,
`scrivi_keep_organize`. S2 binds them in `ScriviEngine` (their first Apple callers). `scrivi_folio_construction` and
`scrivi_set_project_literary` stay unbound until S3.
**Design:** Revision 0.4 — Architecture UX-03, UX-04, §3.7 (K24), S02, S05; Interaction §1, §2, §6; Shared Interface §2–3;
Tunables §1–2; destination glyph sketches `studies/later_interface_studies.html` (D-06, O-05: provisional).
**Size:** L — one core change ([T-0716]'s Organize); one new Swift surface family, and the Mac's landing window changes role.

---

## What reading the code found (2026-11-29)

- **The landing is a title and three buttons** — `Inkwyn/Views/LandingView.swift` (Open Project…, New Project…, Import ▸
  Manuscript / Scrivener / Archive), plus the load's progress bar ([I-0199]: it lives here because the editor window does not
  exist during a load) and the archive progress line. It hosts `NewProjectSheet` and, on iOS, the `.fileImporter`.
- **Mac:** it is the SwiftUI `Window("Welcome to Inkwyn", id: "welcome")` (`ScriviApp.swift:186`); `WelcomeWindowRoot`
  **dismisses it as soon as a project opens** (`:813`) and `openWelcomeAction` reopens it when the last project closes
  (`AppEnvironment.swift:828`). Project windows are AppKit (`ProjectWindowManager`). ⚠️ Epic Q1 says the Keep **stays open
  behind** the project windows — that dismissal goes.
- **iOS:** `iOSRootView` shows `EditorView` for `activeSession`, else `NavigationStack { LandingView() }` (`ScriviApp.swift:831`).
  The Keep takes the landing's place; the manuscript still covers it, as today (Epic Q1).
- **One admission point already exists:** every open — panel, Files tap, deep link, restore, create, import — ends in
  `loadProject`, which records the bookmark (`AppEnvironment.swift:509`). Admitting there catches every route at once (Q4).
- **The device's known projects** (Epic Q8) are `ProjectBookmarkStore`'s keys — on the Mac and, since [SP-224], on iOS
  (`.minimalBookmark`). It stores only projectID → bookmark; the Keep store's `lastPath` comes from resolving it.
- **Startup:** `OpenSessionManifest` (the open projectIDs) restores every project window on the Mac, the first one on iOS
  (`AppEnvironment.swift:357`); `SCRIVI_NO_PROJECT_LOAD` suppresses it. Nothing records a destination yet.
- **Glyphs:** `inkwyn.menu.expansion` (the double-chevron Menu Expansion) already exists. **No destination glyphs** — the
  study's four 64 × 64 SVG paths are the only drawings, and they are provisional (D-06, O-05).
- **Settings:** `AppSettingsView` (⌘, on the Mac, a sheet on iOS) holds the pen names; it has no General section yet.

## Rulings (user, 2026-11-29) and what is still open

| # | Question | Ruling |
|---|---|---|
| **Q1** | **The Mac's Keep window.** | ✅ **It need not stay open** (*"It does not need to stay open, unless doing so impedes performance."*). The Welcome window becomes the Keep and keeps today's lifecycle: dismissed when a project opens, reopened when the last project closes. ⚠️ **Amends Epic Q1** ("the Keep stays open behind"). The build measures the Keep's reopen; if reopening is slow, it stays open hidden instead — reported, not decided silently (→ AC5). **Window ▸ The Keep** reopens it on demand. |
| **Q2** | **The destination glyph.** | ✅ **The current destination's glyph IS the Menu Expansion** (*"the glyph becomes the menu expansion indicator. The four destination glyphs become menu items in the expansion menu."*). One control; no separate » on a destination. ⚠️ **Departs from the spec**, which keeps » (destination commands) apart from the destination glyph (navigation) — Interaction §1, UX-03; the ruling governs. The four glyphs: the study's SVG paths → `inkwyn.destination.keep / hall / arcade / trunk`, provisional (D-06). Placement and size: Q12. |
| **Q3** | **The skeletons.** | ✅ Each shows its own glyph as its Menu Expansion, its name, its invitation and an empty surface; **no internal buttons**. Its menu: the four destinations and Inkwyn Settings…. |
| **Q4** | **What admits a work.** | ✅ **Only Begin a Story and Add a Work… admit** (*"we need to distinguish the act of opening a project with that of putting a project in the Keep"* — a work in the Hall or the Trunk must not be pulled back by opening it). File ▸ Open, Open Recent, a Files tap, a deep link and a restore **open without admitting**. The first-launch seed (Epic Q8) still admits the known projects once. Open: Q10. |
| **Q5** | **Where a newly admitted work goes.** | ✅ **The centre of the surface, with any works it overlaps pushed aside to make room.** Placement is backend logic, so the core computes it: Q11. Already admitted → nothing moves. |
| **Q6** | **A Folio in S2.** | ✅ As recommended: a 3:2 card, title always inside, pen name and word count from `scrivi_get_project_summary` off the main thread; click selects and brings forward, double-click opens; context menu Open Manuscript. |
| **Q7** | **An unreachable work.** | ✅ As recommended: dimmed, "Not available" and the reason; never removed automatically; **Remove from the Keep** forgets the placement only, never the work. |
| **Q8** | **The Keep's menu in S2.** | ✅ As recommended — Begin a Story…, Add a Work ▸ (Open…, Manuscript…, Scrivener Project…, Archive…), Inkwyn Settings… — **plus the four destinations, the Keep itself among them** (marked current). Organize, Undo/Redo, Shelf, Appearance absent until their Sprints. Begin a Story also persistent at the bottom centre. |
| **Q9** | **Startup.** | ✅ **Resume previous workspace** (*"Resume previous workspace."*): the last destination plus every project window that was open. Open: Q13. |

### Ruled second (user, 2026-11-29: *"Q10-Q13 as recommended"*)

| # | Question | Ruling |
|---|---|---|
| **Q10** | File ▸ New Project… and the menu bar's Import ▸ items. | ✅ **They admit** — each makes a NEW work (UX-04). Only opening an EXISTING work stays apart from admitting it. |
| **Q11** | Push aside: the placement function. | ✅ A new pure core endpoint, **`scrivi_keep_make_room`** — with the model the investigation below found, not the recommendation's "least distance that clears it". |
| **Q12** | The glyph's place and size. | ✅ Top-leading, 32 pt, the destination's name beside it. |
| **Q13** | The other two startup choices. | ✅ All three built in Settings ▸ General; Resume previous workspace the default. |

#### Q11 — was rummaging specified, and can it be adapted? (the user asked, 2026-11-29)

- ✅ **Rummaging IS specified** — K22.1, K22.6, Interaction §2 ("Shake/rummage"), AC-K16, TU-12 — ⛔ **but it cannot be adapted:** it is
  a Z-order behaviour. Friction during a deliberate drag *"can occasionally transfer Z-order"*, and the spec says twice that it moves
  no one: *"displaced neighbors keep position"* (K22.6) and *"no arbitrary neighbor displacement"* (AC-K16).
- ✅ **What IS specified for this activity is "local admission displacement"** — Developer Tunables **TU-11** (Keep arrangement:
  *"local admission displacement … overlap penalty, overflow handling"*; invariant *"no auto shelf/scale; preserve relations"*) — and
  the user's own Revision 0.3 design conversation describes it: a placed work may be moved only a little to make room for a newer
  one, *"like a page being jostled on an overcrowded desktop"*, never so far the writer loses track of it, with overlap allowed.
- ✅ **Built that way:** the newcomer at the centre; each work it overlaps moves directly away from it by what clears it, **capped at
  a quarter of the newcomer's size** (`kAdmissionJostle`, a TU-11 calibration — O-03); only works it overlaps move (no chain
  reaction, K22.6); never pushed further off the surface than it was; overlap may remain.

## Acceptance criteria

- [x] **AC1** — [T-0712] the current destination's glyph is its Menu Expansion; its menu lists the four destinations (current
      marked) and that destination's commands; choosing another navigates; no permanent strip; Hall / Arcade / Trunk show their
      glyph, name, invitation and an empty surface with no buttons (Q2, Q3, Q8). Mac, iPad, iPhone.
- [x] **AC2** — [T-0713] the Keep replaces the landing on every Apple platform, with today's window lifecycle on the Mac (Q1);
      each admitted work shows as a card from one summary call, with no project opened (Q6); double-click opens it; an
      unreachable work says so, stays, and can be removed from the Keep (Q7); the load's progress bar still shows ([I-0199]).
- [x] **AC3** — [T-0714] Begin a Story creates and admits; Add a Work… opens or imports and admits (and Q10's menu items, as
      ruled); **opening a work any other way does not admit it** (Q4); a new work lands at the centre and the works it overlaps
      are pushed aside (Q5, Q11); cancelling leaves `keep.json` byte-for-byte unchanged; the first launch admits the device's
      known projects, placed by `scrivi_keep_organize` (Epic Q8); nothing scans the disk.
- [x] **AC4** — [T-0715] after a real quit (Stop in Xcode / force-quit on iOS), Resume previous workspace restores the last
      destination and the open project windows (Q9; and Q13's other choices, as ruled).
- [x] **AC7** — [T-0716] the works are STREWN across the surface, as on a desk — never in rows; none overlaps when they can all
      lie apart, and they overlap as little as possible when they cannot (never shrunk); on an iPhone the default Folio is twice
      the size, so it is readable — and the overlap shows there; Organize… (confirmed, as no undo exists yet) strews an existing
      Keep afresh. The first-launch seed strews too.
- [x] **AC8** — [T-0717] a work can be dragged anywhere on the Keep: it follows the pointer or finger, comes forward, stays where
      dropped across a relaunch; soft bounds keep a quarter of it on the surface, no bounce; a click never becomes a drag; Move
      Left / Right / Up / Down for VoiceOver. Spatial undo of a drag stays S3 (Epic AC9).
- [x] **AC5** — the Keep's main thread never waits on a summary read; the Keep opens (and, on the Mac, reopens) with 30
      admitted works in under a second (measured, recorded; Q1's fallback if not).
- [x] **AC6** — tests: ctest boundary tests for `scrivi_keep_make_room` (Q11); interop tests for the bindings and admission
      (Begin, Add, cancel, open-without-admit, seed — through `ScriviEngine`, against `scrivi_*`); iOS tests for the Keep model;
      the existing landing tests moved, not deleted; ctest, Mac interop and iOS tests green; live passes on the Mac, iPad and
      iPhone; CI green.
      ✅ Ticked 2026-11-30 (EP-061 Audit Check F-2): the tests and live passes at the close; CI green once [I-0359] was fixed — CI green on `11b1a77`: ScriviCore CI run 46564819036 (4/4 jobs, sanitizers included), Scrivi Linux App CI run 46564819124 (2/2, the I-0359 ASan indent smoke included); Scrivi Apple CI green on the SP-253 push (run 46563632406; path-filtered on `11b1a77`).

## Progress log

- **2026-11-29** — planned (user, 2026-11-29: *"Plan S2"*). Q1–Q9 to rule.
- **2026-11-29** — Q1–Q9 ruled (user, 2026-11-29); Q1 amends Epic Q1, Q2 departs from the spec (both recorded). Q10–Q13 raised.
- **2026-11-29** — 🟡 activated, Q10–Q13 as recommended, and Q11's rummage question investigated (above) (user, 2026-11-29: *"Q10-Q13 as recommended … implement SP-246"*). **Built:**
  - **Core:** `scrivi_keep_make_room` (`KeepOrganize.{hpp,cpp}`, `kAdmissionJostle`), 3 boundary tests in `KeepCApiTests.cpp`.
  - **Engine:** `keepGet`, `keepApply` (`KeepOp`: admit, remove, move, setPath, restack, batch), `projectSummary`, `keepOrganize`,
    `keepMakeRoom`, with the visionOS stub (parity check ✅).
  - **App:** `KeepModel.swift` (destinations, startup choice, the Keep: load, seed, admit, remove, select — every `keep.json` write
    OFF the main thread, in order); `KeepView.swift` (the shell: glyph = menu, skeletons, the surface, cards); `LandingView` hosts
    it; `loadProject(admit:)` and its callers (Q4, Q10); the restore honours the startup choice; Settings ▸ General; the Mac's
    window is "Inkwyn", 1200 × 800, Window ▸ The Keep (⇧⌘K); four provisional glyphs (`Resources/Icons/Inkwyn_Destinations_Provisional`,
    the Arcade's arcs rewritten as Béziers for the glyph tool).
  - **First launch = no `keep.json`.** The seed always writes it (even empty), so it runs once and never sweeps in a work opened
    later by File ▸ Open (Q4) — not a `UserDefaults` flag, which could.
  - **Tests:** ctest **904/904**; Mac interop **362/362** (+6, "The Keep"); iOS **41/41** (+1). ⚠️ The iOS autosave test failed once
    (its fixed 1.6 s wait — the [SP-244] flake): now polled, 4 runs green. **AC5:** the Keep's reads for 30 works **8 ms** in the full
    parallel suite (37 ms for `load()` alone; 6 s for `load()` in the full suite was the test host's main actor, not the Keep — the
    test times the reads off the main actor and says so).
  - **Seen on the iPhone simulator:** the Keep, its glyph, Begin a Story; three cards (title wrapped inside, pen name, words) and a
    dimmed "Not available" one. ⚠️ **On an iPhone in portrait the 1600 × 1000 landscape surface is a band across the middle and the
    cards are small (~60 pt)** — Epic Q7 ("the same model at a smaller scale") as built; for the live pass to judge.
- **2026-11-29** — Mac, iPad and iPhone live passes: steps 1–11 ✅ (user, 2026-11-29: *"Steps 1-11 pass on the Mac and iPad and iPhone."*). ❌ The user objected to the seeded works in a row across the top: K22.7 asks for an organic arrangement and "Do not restore old rigid grid proposals" — SP-245 Q9's rows-with-nudges (my recommendation) read as a grid. **[T-0716] and [T-0717] filed and built** (user, 2026-11-29: *"File both Tasks in SP-246 and implement them.  Only overlap them if you have to. … The idea is to "strew" them across the desk surface as if I was looking at each one deciding which one to do next."*):
  - **Core ([T-0716]):** `scrivi_keep_organize` now STREWS — each work (in order, each group in its own band of the surface) takes the best of 48 seeded places plus places against its neighbours' edges: least overlap, then least intrusion into the spacing, then the most room around it. SP-245's rows remain only as a fallback, used when the strew overlaps and the rows would not. Same input contract. New boundary test "Organize: strews works apart across the surface" (3/6/12 desk-sized works apart, no two on a line, spread over the surface; 6 phone-sized apart; 12 overlap, all inside).
  - **App:** a phone's default Folio is 2× (`KeepModel.phoneCardScale`, by idiom: a size class could change a Folio's size under a placed Keep); Organize… in the Keep's menu, confirmed; drag with soft bounds and the four Move commands ([T-0717]).
  - **Tests:** ctest **905/905**; Mac interop **364/364** (+2: drag, Organize); iOS **41/41** (the phone Folio size). Check scripts ✅.
  - ⚠️ An existing Keep keeps its rows until Organize… is chosen — the seed runs only once.
- **2026-11-29** — live pass of [T-0716] / [T-0717] ✅ on the Mac, iPad and iPhone (user, 2026-11-29: *"All of these pass."*). Found: a double-click opened the work clicked while ANOTHER stayed selected (user, 2026-11-29: *"I think that double clicking a work should select it first, and then open it (even if that takes extra time)."*). Fixed ([T-0713]): `WorkCard`'s double-tap now calls `keep.select` before opening.
- **2026-11-29** — the double-click fix ✅ and the live pass complete (user, 2026-11-29: *"It's fine.  and this live pass is complete."*). AC1–AC5, AC7, AC8 met; **T-0712–T-0717 → ✅ Verified**. ⏳ AC6 waits only for CI on the push.
- **2026-11-29** — ✅ **CLOSED** (user, 2026-11-29: *"We should not hold the tasking as dependent on the CI pass.   I don't want to stop moving forward because the CI step hasn't completed yet."*), without waiting for CI: Apple CI ✅ on `ba837f9`; Linux App CI and ScriviCore CI still running — checked after the close. T-0712–T-0717 archived.

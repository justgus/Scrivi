# Epic EP-068 — CLOSED

## EP-068: `[Cross]` **The Linux Hall** — EP-063's Hall on Linux: the writer's bibliography, a tab and a tree per pen name

**Status:** ✅ **CLOSED** 2026-12-13 (user, 2026-12-13: *"Close EP-068"*) — LH1–LH14 met; Linux App CI ✅ green on `7efa6296` (run 49200469688); Apple CI and ScriviCore CI ✅ on `b18a0fe5`, nothing they build changed since. Audit Check [`Audit-Check-20261213-EP068.md`](../../Audits/Audit-Check-20261213-EP068.md), F-1 – F-3 fixed. Complete 2026-12-13. Was 🟡 **ACTIVE** 2026-12-10 (user, 2026-12-10: *"Activate and plan S1"*) — all eight Sprints ✅ Closed — S1 = [SP-276], [SP-277] (inserted), S2 = [SP-278], [SP-279] (inserted), [SP-280] (appended), S3 = [SP-281], S4 = [SP-282], S5 = [SP-283] (closed 2026-12-13). **LH1 – LH14 ✅ ticked** (LH14 on Linux App CI ✅ green at `7efa6296`, 2026-12-13); closed 2026-12-13. Status rewritten per Audit Check `Audit-Check-20261213-EP068.md` F-1 (user, 2026-12-13: *"Fix as recommended"*). Was 🔵 **DRAFT** 2026-12-09 (user, 2026-12-09: *"plan the Linux Epics for The Hall and the Arcade"*). ✅ **Q1–Q9 ruled 2026-12-10, every one as recommended** (user, 2026-12-10: *"As recommended"*).
**Goal:** On Linux, as on the Mac, the Hall holds what the writer has finished: Tell this story preserves an edition, each pen name has
its own tab and its own tree, and she reads, arranges, exports and returns to production from it. Today the Hall is a placeholder on
Linux.
**Date Created:** 2026-12-09
**Target Close Date:** — · **Closed:** 2026-12-13

## Authority and rulings

- **The reference is the finished Apple Hall, [EP-063]** ([`Closed/Epic-EP-063.md`](Epic-EP-063.md)), and every ruling in its
  Sprints [SP-260]–[SP-266]. ⚠️ **Linux adopts Apple's shape.** It differs only where Linux needs it: the Ubuntu desktop, mouse and
  keyboard, and no pinch or swipe as the only way to do something. Mirror the FINISHED surface.
- **Precedent:** [EP-066], the Linux Keep ([`Closed/Epic-EP-066.md`](Epic-EP-066.md)). Its rulings carry here unless a question
  below says otherwise: Qt Widgets with one painted surface; Reduce Motion from GNOME's `enable-animations` plus a setting; a
  `QUndoStack` per destination; menu commands for everything a gesture does; render studies beside the Mac before a look ships.
- **Design:** `docs/Inkwyn_Revision_0.4/` (R1: existing contracts unchanged, new ADDITIVE `scrivi_*` allowed; R4: Apple first, Linux after).
- **Porting order:** [`../Scrivi_Platform_Porting_Outline_v0_1.md`](../../Scrivi_Platform_Porting_Outline_v0_1.md) — ABI binding → data
  models → read-only surfaces → editing → navigation.
- **Verification:** live passes on `scrivi-vm` count; a pass that needs the rig (x86_64, GPU) is held under [EP-057] and never holds a
  Sprint open.

## What exists (read 2026-12-09)

- **The core is done.** The Hall's endpoints exist and are boundary-tested: `scrivi_hall_get` / `_apply` / `_find` / `_season` /
  `_tree`; `scrivi_bibliography_tell` / `_admit` / `_list_editions` / `_get_edition` / `_export` / `_export_edition` /
  `_make_working_copy` / `_find_duplicate_editions` / `_collapse_duplicate_editions`; the pen-name IDs (`scrivi_get_pen_names`,
  `_put_pen_names`, `_rename_pen_name`). **Linux binds none of the Hall's or the Bibliography's.** `ScriviBridge` has the pen-name
  calls only.
- **Linux today:** the destination menu lists the Hall (`LandingWindow.cpp:42`), which shows the placeholder (EP-066 L1). The Keep's
  Ground and Weave (`KeepGround.cpp`, `KeepWeave.cpp`) and the manuscript's typography (`ManuscriptTypography.cpp`) exist to reuse.
- **Apple's Hall is ~3,700 lines of Swift:** `HallView.swift` (2,202), `HallTree.swift` (880), `HallModel.swift` (645). The tree's
  shape comes from the core (`scrivi_hall_tree`: limbs; `scrivi_hall_season`: the season). ⚠️ **Drawing it is Swift:** the strands,
  bark, leaves and palette, and the breeze (a seeded gust sequence). A Linux port translates these with their constants named alike.

## Acceptance Criteria

Each mirrors EP-063's criterion of the same number, on Linux (Ubuntu 26.04, Qt 6.4+).

- [x] **LH1 — The Bibliography World.** The same World as the Mac's, created on first use if absent. (Browsing it in Worldbuilder is
      [T-0805], out of this Epic, as it is out of EP-064.)
- [x] **LH2 — Pen names have identities.** The tabs follow the pen-name IDs; renaming keeps the tab and its tree.
- [x] **LH3 — Tell this story….** From the Keep's context menu and the manuscript window: one call, no readiness gate, a failure writes nothing.
- [x] **LH4 — Editions are immutable.** Later edits, artwork or renames never change an edition; a later Tell is a second edition.
- [x] **LH5 — A tab per pen name**, equal status; a coauthored edition appears in each credited pen name's tab as one edition.
- [x] **LH6 — Read this Work.** Double-click reads an edition read-only in the manuscript's typography, its position remembered.
- [x] **LH7 — Return to Production….** Only when the working project exists; an absent project reported honestly.
- [x] **LH8 — Add a Completed Work….** The original kept unaltered; what the reading keeps reported; Make a Working Copy; provenance.
- [x] **LH9 — Edition History…, Literary Information…, Export Work…, Export Bibliography….**
- [x] **LH10 — Arrangement.** The scrollable grid; drag reorders; Group with…; Organize…; subtractive Find…; every operation one undo.
- [x] **LH11 — Ornament, not rank.** The singular and interwoven borders; artwork untouched; short works equal to long.
- [x] **LH12 — Yggdrasil.** A render study beside the Mac's first; the same tree as the Mac for the same pen name; the season from the
      real date and hemisphere; the breeze, flutter and fall; the Weave over it; a Tell awakens it.
- [x] **LH13 — Settings ▸ Hall.** Tree Prominence, Botanical Detail, Ambient Activity, Rest, hemisphere, the Weave; scoped Restore Defaults.
- [x] **LH14 — Accessibility, motion, tests, CI.** Every gesture has a command; keyboard reachable; editions and pen names named to
      AT-SPI; reduced motion shows final states; nothing drawn while hidden; a `ScriviBridge` binding test for every Hall endpoint; a
      headless smoke per Sprint; live passes on `scrivi-vm`; CI green.

## Questions (✅ ruled 2026-12-10, every one as recommended (user, 2026-12-10: *"As recommended"*))

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What the Hall is built with.** | **Qt Widgets, one painted `HallSurface`** (the Ground, the tree, the Weave and the grid of covers), hit-testing itself, inside the Keep's window as a destination, as EP-066 Q1 did for the Keep. The tab bar a `QTabBar` above it. |
| **Q2** | **The tree's drawing, which is Swift on the Mac.** | **Translate it** (`HallTree.swift`'s strands, bark, leaves, palette, breeze) into `HallTree.cpp` with the same constants, and **check it with a render study**: the Mac's image beside Linux's for the same tree, season and size, as the Keep's artwork was (EP-066 Q7). Nothing new in the core: the shape already comes from it, so the two trees cannot differ in form. |
| **Q3** | **Read this Work (LH6).** | Reuse the manuscript view, read-only, with the edition's frozen text, in its own window; its position kept as the Mac keeps it. No paginated reader of Linux's own. |
| **Q4** | **A completed work that is a PDF or an ePub (LH8)**, before the Linux Arcade's Reader exists. | Open it with the desktop's own viewer (`QDesktopServices`), which EP-063's H8 allows (*"or opened by the system viewer"*). The Linux Arcade's Reader ([EP-069]) takes over when it lands. |
| **Q5** | **Groups of overlapping covers (LH10)** — on the Mac, the shared Group presenter that EP-064 S3 made. | Overlapping covers only, here. The carousel comes with the Linux Arcade, which builds the presenter for both, as the Mac did. |
| **Q6** | **Reduce Motion, Rest and hidden windows.** | As the Keep (EP-066 Q3): GNOME's `enable-animations`, or Reduce Motion in Settings ▸ Hall, stills it. Nothing is drawn while the window is hidden or minimized; the calendar continues. |
| **Q7** | **Tell this story… from the manuscript window.** | A File-menu command in `ScriviWindow`, beside the Keep's context menu, as on the Mac. |
| **Q8** | **Sprints.** | Five, in porting order: **S1** the binding, the Hall destination, tabs and a read-only grid, Tell this story…, Read this Work, Return to Production… (LH1–LH7); **S2** Add a Completed Work…, Edition History…, Literary Information…, the exports (LH8, LH9); **S3** arrangement and ornaments (LH10, LH11); **S4** Yggdrasil still: its render study, the season, the Ground and Weave, Settings ▸ Hall (LH12 without motion, LH13); **S5** Yggdrasil in motion: the breeze, the fall, the awakening (LH12). LH14 in every Sprint. |
| **Q9** | **Order against the other Linux Epics.** | **This first, then the Linux Arcade ([EP-069])**, as on the Mac: the Arcade's Group presenter then serves the Hall too. The Linux Trunk follows EP-065. [EP-056] (the `.deb`) waits for all four. |

## Out of scope

The Linux Arcade and its Reader ([EP-069]); opening the Bibliography World in Worldbuilder ([T-0805]); edition comparison (D-04);
history retention ([EP-062]); [EP-056]'s packaging.

## Sprints

| Sprint | Scope | Status |
|---|---|---|
| [SP-276] | S1: the binding, the Hall destination, tabs and a read-only grid, Tell this story…, Read this Work, Return to Production… (LH1–LH7) | ✅ Closed 2026-12-10 → [`../Sprints/Closed/Sprint-SP-276.md`](../../Sprints/Closed/Sprint-SP-276.md) |
| [SP-277] | Inserted (its Q1, ruled 2026-12-11): the Hall's editions in a folder the writer chooses, shared between platforms ([T-0841]–[T-0843]), `[Cross]` | ✅ Closed 2026-12-11 → [`../Sprints/Closed/Sprint-SP-277.md`](../../Sprints/Closed/Sprint-SP-277.md) |
| [SP-278] | S2: Add a Completed Work…, Edition History…, Literary Information…, the exports (LH8, LH9) | ✅ Closed 2026-12-11 → [`../Sprints/Closed/Sprint-SP-278.md`](../../Sprints/Closed/Sprint-SP-278.md) |
| [SP-279] | Inserted (T-0848 Q4): after a Tell from the Keep, go to the Hall and show the new edition ([T-0848]), `[Cross]` | ✅ Closed 2026-12-12 → [`../Sprints/Closed/Sprint-SP-279.md`](../../Sprints/Closed/Sprint-SP-279.md) |
| [SP-280] | Appended (user, 2026-12-12): the Hall's and the Arcade's Awakening on Apple — the tree, the Weave, the sky rising ([T-0849], [T-0850]), `[Apple]` | ✅ Closed 2026-12-12 → [`../Sprints/Closed/Sprint-SP-280.md`](../../Sprints/Closed/Sprint-SP-280.md) |
| [SP-281] | S3: arrangement and ornaments — drag, Groups, Organize…, Find…, the Hall's Undo; the borders (LH10, LH11) ([T-0851]–[T-0854]) | ✅ Closed 2026-12-12 → [`../Sprints/Closed/Sprint-SP-281.md`](../../Sprints/Closed/Sprint-SP-281.md) |
| [SP-282] | S4: Yggdrasil standing still — the tree drawn and its render study, the season, the Ground and Weave, Settings ▸ Hall (LH12 without motion; LH13 completes in S5, its Q7 ruled) ([T-0855]–[T-0857]) | ✅ Closed 2026-12-13 → [`../Sprints/Closed/Sprint-SP-282.md`](../../Sprints/Closed/Sprint-SP-282.md) |
| [SP-283] | S5: Yggdrasil in motion — the breeze, the flutter and the fall, Ambient Activity; the awakening, a Tell's and the first showing (LH12, LH13; SP-280's Hall arrival, its Q7) ([T-0858]–[T-0859]) | ✅ Closed 2026-12-13 → [`../Sprints/Closed/Sprint-SP-283.md`](../../Sprints/Closed/Sprint-SP-283.md) |

## Scope Notes

- 2026-12-09 — 🔵 drafted from the closed EP-063 and a read of the Linux app (user, 2026-12-09: *"plan the Linux Epics for The Hall and the Arcade"*). Q1–Q9 to rule.
- 2026-12-10 — ✅ Q1–Q9 ruled, every one as recommended (user, 2026-12-10: *"As recommended"*). Still 🔵 Draft: not activated, no Sprint created.
- 2026-12-10 — 🟡 activated; S1 = [SP-276] created in 🔵 Planning (user, 2026-12-10: *"Activate and plan S1"*).
- 2026-12-10 — [SP-276]'s Q1–Q8 ruled, every one as recommended (user, 2026-12-10: *"Continue planning SP-0276 with all questions ruled as recommended."*).
- 2026-12-10 — [SP-276] ✅ closed (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*); its live-pass side-by-side (AC6) waived — each device's pen names have their own IDs.
- 2026-12-10 — [SP-277] created in 🔵 Planning for [T-0841] (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*); whether it belongs to this Epic is its Q1.
- 2026-12-11 — [SP-277] Q1–Q10 ruled as recommended (user, 2026-12-11: *"As recommended"*): it stays in this Epic as an inserted Sprint, and the scope gains *"and the Hall's shared folder"*.
- 2026-12-11 — [SP-277] 🟡 activated (user, 2026-12-11: *"Activate SP-277"*).
- 2026-12-11 — [SP-277] ✅ closed, T-0841–T-0843 ✅ Verified (user, 2026-12-11: *"Verify and close"*, after CI was green). Open from it: what renaming a pen name reaches, and whether an edition stays fixed once told (step 6 — to be rethought).
- 2026-12-11 — S2 = [SP-278] created in 🔵 Planning (user, 2026-12-11: *"Plan S2"*); Q1–Q5 to rule.
- 2026-12-11 — [SP-278]'s Q1–Q5 ruled, every one as recommended (user, 2026-12-11: *"As recommended"*).
- 2026-12-11 — [SP-278] 🟡 activated (user, 2026-12-11: *"activate and implement SP-278"*).
- 2026-12-11 — [SP-278] implemented: T-0844–T-0847 → 🟠 Implemented - Not Verified; Linux smokes green; the live pass waits.
- 2026-12-11 — [T-0848] filed (Mac, iPad, iPhone, Linux): after a Tell from the Keep, go to the Hall; Q1–Q4 as recommended (user, 2026-12-11: *"As recommended"*). Its own inserted Sprint after [SP-278].
- 2026-12-11 — [SP-278] ✅ Closed (user, 2026-12-11: *"Close and plan"*): T-0844–T-0847 and I-0410 ✅ Verified; LH8, LH9 met.
- 2026-12-11 — [SP-279] created in 🔵 Planning for [T-0848] (user, 2026-12-11: *"Close and plan"*); Q5–Q7 to rule.
- 2026-12-11 — [SP-279] 🟡 activated (user, 2026-12-11: *"Activate and implement"*).
- 2026-12-12 — [SP-279] ✅ Closed (user, 2026-12-12: *"Live Pass Steps 1-6 pass.  YOu are authorized to close SP-279."*): T-0848 ✅ Verified.
- 2026-12-12 — **`[Linux]` → `[Cross]`**, and [SP-280] appended in 🔵 Planning for [T-0849], [T-0850] (Apple) (user, 2026-12-12: *"… on the Mac (which is finished for both the Hall and the Arcade) neither the Hall nor the Arcade have an \"Awakening\" animation. … So, perhaps the tree can \"shiver\" after it is drawn … And perhaps the Arcade \"sky\" can \"rise\" into place. Let's say it starts at mindnight, then the starry sky rotates through however many hours are between midnight and the current time.  All in 2 seconds. … This is a new Sprint, appended to the current Epic (which is now a cross)."*).
- 2026-12-12 — [SP-280] Q1–Q7 ruled (Q4 ≥ 24 fps) and 🟡 activated (user, 2026-12-12: *"40 frames at 2 seconds is about 20 frames per second.  To make sure the animation appears \"continuous\" you will need at least 24 frames per second, which amounts to at least 48 frames.  With that caveat Q1-Q7 as recommended.  I wanted to get this done before we started planning for S3-5"*). Q7: the Linux tree's and Weave's Awakening belongs to S3–S5's scope here, the Linux Arcade's to EP-069.
- 2026-12-12 — [SP-280] ✅ Closed (user, 2026-12-12: *"Close it"*): T-0849, T-0850 ✅ Verified; [I-0411] (the Arcade froze on its covers) ✅ Verified.
- 2026-12-12 — [SP-281] (S3) created in 🔵 Planning (user, 2026-12-12: *"plan S3"*); Q1–Q8 to rule. **LH1–LH7 ticked** — [SP-276] closed them 2026-12-10 with every Task verified; the boxes were missed then.
- 2026-12-12 — [SP-281] Q1–Q8 ruled as recommended; Q9 added — Organize… groups each work's editions, the latest on top (core and Mac too, so SP-281 is `[Cross]`) (user, 2026-12-12: *"As recommended.  At the risk of impeding performance I'd also like to add an \"Organize\" option that automatically groups Editions together, with the latest edition on top.  If \"Organize\" is in a subsequent Sprint (S4? S5?), then mark it as an AC in that Sprint and proceed as recommended."*).
- 2026-12-12 — [SP-281] Q9a–c ruled; 🟡 activated (user, 2026-12-12: *"As recommended, activate"*).
- 2026-12-12 — [SP-281] T-0851–T-0854 🟠 Implemented - Not Verified; the live pass is the user's.
- 2026-12-12 — [SP-281] Q10–Q13 ruled from live-pass steps 7 and 9 (Organize… remembers how each tab is ordered, in the shared `hall.json`; Manual; the order stands for a new Tell; one Undo) and built.
- 2026-12-12 — [SP-281] ✅ Closed (user, 2026-12-12: *"Close it"*): T-0851–T-0854 ✅ Verified; **LH10, LH11 ticked**.
- 2026-12-12 — [SP-282] (S4) created in 🔵 Planning (user, 2026-12-12: *"Plan S4"*); Q1–Q9 to rule. Its Q7 proposes LH13 completes in S5 (the tree's Ambient Activity comes with the breeze).
- 2026-12-12 — [SP-282] Q1–Q9 ruled as recommended (user, 2026-12-12: *"As recommended"*). By its Q7, **LH13 is ticked at S5's close**, not S4's (amends Q8's split).
- 2026-12-12 — [SP-282] 🟡 activated (user, 2026-12-12: *"Activate and implement"*).
- 2026-12-12 — [SP-282]: the render study signed off (user, 2026-12-12: *"Signed off"*); T-0855–T-0857 🟠, awaiting the live pass.
- 2026-12-13 — [SP-282]: the live pass passes all nine steps (user, 2026-12-13: *"SP-282 Live Pass passes all Steps (1-9)."*). Awaiting CI, then verification.
- 2026-12-13 — [SP-282] ✅ Closed (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*): T-0855–T-0857 ✅ Verified. No LH ticked: LH12 waits for S5's motion, LH13 for S5 (its Q7). S5 next.
- 2026-12-13 — [SP-283] (S5) created in 🔵 Planning (user, 2026-12-13: *"Plan S5"*); Q1–Q9 to rule. Its Q2 proposes 30 fps for the tree's motion on Linux (the Mac's breeze is 20).
- 2026-12-13 — [SP-283] Q1–Q9 ruled as recommended (user, 2026-12-13: *"As recommended"*).
- 2026-12-13 — [SP-283] 🟡 activated (user, 2026-12-13: *"Activate and implement"*).
- 2026-12-13 — [SP-283] T-0858, T-0859 🟠 Implemented - Not Verified; the live pass is the user's.
- 2026-12-13 — [SP-283]: the live pass passes all nine steps (user, 2026-12-13: *"SP-283 Live Pass passes all Steps (1-9)."*). Awaiting CI, then verification and the Sprint's close.
- 2026-12-13 — [SP-283] ✅ Closed (user, 2026-12-13: *"Close now"*), while CI on `7efa6296` was still running: T-0858, T-0859 ✅ Verified. **LH12, LH13 ticked.** LH14 waits only for that CI run to be green; then every criterion is met and the Epic goes to its Audit Check and close.
- 2026-12-13 — Audit Check [`Audit-Check-20261213-EP068.md`](../../Audits/Audit-Check-20261213-EP068.md) run (user, 2026-12-13: *"Run the Audit Check for EP-068"*); F-1 – F-3 fixed as recommended (user, 2026-12-13: *"Fix as recommended"*): this Status, `Epic-active.md`'s and `Epic-Documentation.md`'s brought up to date; the ID counter set past SP-283 / T-0859; `SP-XXX-render-study/` folders named in `Sprint-GUIDELINES.md`.
- 2026-12-13 — Linux App CI ✅ green at `7efa6296` (run 49200469688; Apple CI and ScriviCore CI ✅ at `b18a0fe5`, nothing they build changed since). **LH14 ticked: every criterion met.** Ready to close on the user's word.
- 2026-12-13 — ✅ **CLOSED** (user, 2026-12-13: *"Close EP-068"*) → `Closed/Epic-EP-068.md`. LH1–LH14 met; eight Sprints (SP-276 – SP-283), Tasks T-0835 – T-0859 ✅ Verified, Issues I-0409 – I-0411 ✅ Verified. **Next: [EP-069], the Linux Arcade.**

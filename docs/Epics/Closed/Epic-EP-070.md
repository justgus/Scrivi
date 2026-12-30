# Epic EP-070 — CLOSED

# EP-070: `[Linux]` **The Linux Trunk** — EP-065's Trunk on Linux: search across history, the Spyglass, Mosaics, Begin a Story

**Status:** ✅ **CLOSED** 2026-12-30 (user, 2026-12-30: *"Close EP-070"*) — LT1–LT11 met through [SP-304]–[SP-313], all ✅ Closed; CI ✅ green: ScriviCore and Linux App on `32acf186`, the last push that changed code (runs 52769386771, 52769386832); Apple on `253a3275`, the last that changed the app (run 52306581710). Audit Check [`Audit-Check-20261230-EP070.md`](../../Audits/Audit-Check-20261230-EP070.md): F-1–F-4 fixed, F-5 nothing to do. Was 🟡 Active 2026-12-22 (user, 2026-12-22: *"As recommended, plan S1"*) — Q1–Q10 ✅ ruled as recommended; S1 = [SP-304] ✅ Closed 2026-12-23 → [`../../Sprints/Closed/Sprint-SP-304.md`](../../Sprints/Closed/Sprint-SP-304.md); S2 = [SP-305] ✅ Closed 2026-12-23 → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md); [SP-306] ✅ Closed 2026-12-24 → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md); S3 = [SP-307] ✅ Closed 2026-12-24 → [`../../Sprints/Closed/Sprint-SP-307.md`](../../Sprints/Closed/Sprint-SP-307.md); S4 = [SP-308] ✅ Closed 2026-12-25 → [`../../Sprints/Closed/Sprint-SP-308.md`](../../Sprints/Closed/Sprint-SP-308.md); S5 = [SP-309] ✅ Closed 2026-12-25 → [`../../Sprints/Closed/Sprint-SP-309.md`](../../Sprints/Closed/Sprint-SP-309.md); S6 = [SP-310] ✅ Closed 2026-12-25 → [`../../Sprints/Closed/Sprint-SP-310.md`](../../Sprints/Closed/Sprint-SP-310.md); S7 = [SP-311] ✅ Closed 2026-12-27 → [`../../Sprints/Closed/Sprint-SP-311.md`](../../Sprints/Closed/Sprint-SP-311.md); [SP-312] ✅ Closed 2026-12-28 → [`../../Sprints/Closed/Sprint-SP-312.md`](../../Sprints/Closed/Sprint-SP-312.md); S8 = [SP-313] ✅ Closed 2026-12-30 → [`../../Sprints/Closed/Sprint-SP-313.md`](../../Sprints/Closed/Sprint-SP-313.md). Was 🔵 Draft 2026-12-22 (user, 2026-12-22: *"No.  We've done the Keep, Hall, and Arcade on Linux.  Next is the Trunk on Linux."*).
**Goal:** On Linux, as on the Mac, the writer can set work aside without losing it and find it again: search everything she has ever
written, read any work as it once stood, gather what she finds into Mosaics, and Begin a Story from one. Today the Trunk is a
placeholder on Linux.
**Date Created:** 2026-12-22
**Closed:** 2026-12-30

## Authority and rulings

- **The reference is the finished Apple Trunk, [EP-065]** ([`Epic-EP-065.md`](Epic-EP-065.md)), and every ruling and finding in its
  Sprints [SP-294]–[SP-303]. ⚠️ **Linux adopts Apple's shape**, differing only where Linux needs it. Mirror the FINISHED surface.
- **Precedent:** [EP-066] the Linux Keep, [EP-068] the Linux Hall, [EP-069] the Linux Arcade. Their rulings carry here unless a question
  below says otherwise.
- **Names:** writers see **the Spyglass**, never "Palimpsest" (user, 2026-12-21).
- **Design:** `docs/Inkwyn_Revision_0.4/` (R1, R4). **Porting order:** `docs/Scrivi_Platform_Porting_Outline_v0_1.md`.
- **Before:** [EP-056] (the `.deb`) waits for this, the last of its four. [SP-228] (TestFlight) comes after this Epic (user, 2026-12-22, above).

## What exists (read 2026-12-22)

- **The core is done:** 16 `scrivi_trunk_*` and 11 `scrivi_mosaic_*` endpoints, tested. **Linux binds none of the 27.** Set Aside and
  Resume Production of a whole work are Keep operations (`setAside`, `resume`), reached through the Keep endpoint Linux already uses.
- ⚠️ **The Linux Keep does not know a work can be set aside.** `KeepModel.cpp` never reads `setAsideAt`, so once a work is set aside
  the Keep would still draw it. S1 has to close this in the same step as the command.
- **Linux today:** the destination menu lists the Trunk and shows a placeholder reading *"Discover a Story"* (`LandingWindow.cpp:56`);
  the Mac's now reads *"Build a Mosaic"*.
- **To reuse:** the Keep's and Hall's Ground drawing, the Keep's undo and Folios, `HallReader` with `ManuscriptPresenter` (the Spyglass's
  page), `EditorShell::cutRange` / `cutAcrossScenes` (Set Aside across scenes), `ReaderLinks`, Settings and its Reduce Motion rule.
- **Already bound:** the history walk and text-at.
- **Apple's Trunk is ~3,860 lines of Swift** in seven files: `MosaicView` (1,136), `MosaicModel` (687), `TrunkView` (643), `TrunkModel`
  (503), `PalimpsestView` (489), `Inscription` (278), `BeginCeremony` (127); with changes to the manuscript, the new-project sheet, the
  Inspector and the Keep, Hall and Arcade.
- **The carved words** use Figtree, which the repository holds (`Resources/Fonts/Figtree`) and the Linux app does not bundle.
- ⚠️ **`scrivi-vm` did not answer on 2026-12-22** (nor during [SP-302]). It must be running before S1 is built.

## Acceptance Criteria

LT1–LT10 mirror EP-065's TR1–TR10, on Linux (Ubuntu 26.04, Qt 6.4+). LT11 is [SP-303]'s.

- [x] **LT1 — Set aside and resume.** Set Aside… moves a whole work to the Trunk unchanged, and it leaves the Keep and Shelf; Resume Production returns
      it as it was. A told work asks whether to keep or withdraw its Hall edition. Each undoes.
- [x] **LT2 — Passages.** Set Aside to the Trunk and Send a Copy to the Trunk for a selection, a scene, several scenes or a chapter; one
      undo in the manuscript, and the Trunk's entry follows undo and redo.
- [x] **LT3 — Search everything written.** Every work the Keep knows, deleted text and other branches included; one result per written passage with
      its occurrences; an unreachable work listed as unavailable.
- [x] **LT4 — The grammar.** The core's, with its errors shown at their position.
- [x] **LT5 — The surface.** Folios, passages and gatherings on the polygon Ground with no Weave; the camera, zoom, Fit All, Focus
      Selection, Actual Size; nothing searched is changed.
- [x] **LT6 — Discovery.** The three influences, World criteria, Organization, Recompose…, Discover Related Material…; Settings ▸ Trunk.
- [x] **LT7 — The Spyglass.** A whole work at any revision and branch, navigated, searched and compared; its place remembered on this
      device; read-only; its commands named and in plain sight ([SP-299] finding 1).
- [x] **LT8 — Mosaics.** Many, kept; layout, notes, connections and order; Undo and Earlier States; passages that follow their work, with
      Review and Adopt; World objects; tags and To Dos.
- [x] **LT9 — Begin a Story.** From a Mosaic's order, to a new work in the Keep: scenes, outlines, tags, To Dos, World links and each
      scene's origin; the Mosaic unchanged; the ceremony; nothing left behind on failure.
- [x] **LT10 — Accessibility, motion, tests, CI.** Every gesture a command; keyboard reachable; objects and tiles named to AT-SPI; reduced
      motion; nothing drawn while hidden; a binding test for each of the 27 endpoints (30 by the close, all tested: Audit Check F-3); a headless smoke per Sprint; live passes on
      `scrivi-vm`, on a **copy** of the Dumas history (I-0150); CI green.
- [x] **LT11 — The inscriptions, tabs and Grounds.** The carved invitations in all four places and in each Mosaic, plainly different when
      unavailable, in any script; the Trunk and Mosaics as tabs; a Ground of its own for each, gliding when something is added.

## Questions — ✅ ruled as recommended (user, 2026-12-22: *"As recommended, plan S1"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What the Trunk is built with.** | **Qt Widgets, one painted `TrunkSurface` and one painted `MosaicSurface`**, as EP-066 Q1, EP-068 Q1 and EP-069 Q1. No new Qt module. |
| **Q2** | **The logic the Mac keeps in Swift.** | **Translate it; no core or Mac change planned.** The searching, following, discovery, Mosaic edits and new work are all in the core already. What is left in Swift is arrangement on screen (rows, the first clear place), timing and drawing, and small differences there harm nothing. If a Sprint finds a rule both must share, it is raised then. |
| **Q3** | **The Spyglass's window.** | **Its own top-level window, one per work**, as the Mac's and the Hall reader's, drawn by `ManuscriptPresenter`. ⚠️ Linux's reader scrolls; the Mac's turns pages. I recommend **scrolling**, as every manuscript and Hall reader on Linux does. |
| **Q4** | **The carved words' font.** | **Bundle Figtree in the Linux app**, so the words look as they do on the Mac; another script falls back to the desktop's font, carved the same way. |
| **Q5** | **When the inscriptions come.** | **Last (S8), all four places together**, so they are judged side by side. Until then the Trunk and Mosaics use ordinary buttons like the other three. |
| **Q6** | **A render study first?** | **Yes, for S1's polygon Ground and S8's inscriptions**, each set beside the Mac's before you judge it in the app, as [SP-282] and [SP-291] did. |
| **Q7** | **Reduce Motion, Rest and hidden windows.** | As EP-068 Q6: GNOME's setting or the app's own stills the Ground, the camera and the ceremony. |
| **Q8** | **Searching a large history on the VM.** | The first index of a work costs time and memory (on the Mac about 1 GB at its peak for Dumas). **Measure it on `scrivi-vm` in S3**, off the interface's thread, with progress shown and Cancel. |
| **Q9** | **Sprints.** | Eight, below. LT10 in every Sprint. |
| **Q10** | **Order.** | **This, then the `.deb` ([EP-056]) and TestFlight ([SP-228])**, in the order you choose at that time. |

## Sprint plan (Q9)

| Sprint | Scope | Meets |
|---|---|---|
| **S1** = [SP-304] ✅ | The 27 bindings and their test; whole works set aside and resumed (the Keep, Shelf and Hall learning of it); the Trunk's surface, Ground and camera | LT1, LT5 |
| **S2** = [SP-305] ✅ | Passages, scenes and chapters to the Trunk from the manuscript and Navigator, following undo and redo | LT2 |
| [SP-306] ✅ | Extra, before S3 (its Q8): heading marks, a later undo, and the Apple Trunk faults | from S2's live pass |
| **S3** = [SP-307] ✅ | Search and its results; discovery, World criteria, Organization; Settings ▸ Trunk | LT3, LT4, LT6 |
| **S4** = [SP-308] ✅ | The Spyglass | LT7 |
| **S5** = [SP-309] ✅ | Mosaics as tabs: layout, notes, connections, order, Undo and Earlier States | LT8, LT11 in part |
| **S6** = [SP-310] ✅ | Passages that follow their work; World objects; tags and To Dos | LT8 |
| **S7** = [SP-311] ✅ | Begin a Story from a Mosaic, the scene's origin, the ceremony | LT9 |
| [SP-312] ✅ | Extra, before S8: a Folio in a Mosaic's order joins the begun work, on every platform | from S7's live pass |
| **S8** = [SP-313] ✅ | The inscriptions in all four places, the gliding Grounds, the LT10 sweep | LT10, LT11 |

## Out of scope

Anything the Mac's Trunk does not do; word-stem matching (EP-065 Q7); "Restore to the Manuscript" ([SP-298] Q8: Undo only); [EP-056]'s packaging.

## Log

- 2026-12-22 — 🔵 Drafted from EP-065 and a read of the Linux app (user, 2026-12-22: *"No.  We've done the Keep, Hall, and Arcade on Linux.  Next is the Trunk on Linux."*). Q1–Q10 to rule.
- 2026-12-22 — ✅ Q1–Q10 ruled as recommended; 🟡 activated; S1 = [SP-304] created in 🔵 Planning (user, 2026-12-22: *"As recommended, plan S1"*).
- 2026-12-22 — [SP-304] Q1–Q9 ruled as recommended (user, 2026-12-22: *"As recommended"*).
- 2026-12-22 — [SP-304] 🟡 Activated (user, 2026-12-22: *"Planning for SP-304 is complete.  You may activate and implement it now."*).
- 2026-12-22 — [SP-304] built: T-0939–T-0942 🟠 Implemented - Not Verified; ⏳ its live pass and CI. Settings ▸ Trunk's Ground section came with it (Q7), so S3 adds only Discovery's sliders.
- 2026-12-23 — [SP-304] ✅ Closed (user, 2026-12-23: *"Verify and close"*); T-0939–T-0942 ✅ Verified; live pass 13 of 13; CI green.
- 2026-12-23 — S2 = [SP-305] created in 🔵 Planning (user, 2026-12-23: *"Once SP-304 is closed, plan S2"*); Q1–Q8 to rule.
- 2026-12-23 — [SP-305] Q1–Q8 ruled as recommended (user, 2026-12-23: *"As recommended"*); I-0425 and I-0426 (Mac) filed.
- 2026-12-23 — [SP-305] 🟡 Activated (user, 2026-12-23: *"Activate and implement"*).
- 2026-12-23 — [SP-305] 🟠 Implemented - Not Verified; I-0427 found and fixed. The live pass and CI are left.
- 2026-12-23 — [SP-305] live pass (user): step 9 failed → [I-0428], fixed; [I-0429] (Mac) and [I-0430] filed. ⏳ Steps 8, R1–R3, CI.
- 2026-12-23 — [SP-306] created in 🔵 Planning, an extra Sprint before S3 (user, 2026-12-23: *"Yes, plan it"*); its Q1–Q9 to rule.
- 2026-12-23 — [SP-306] Q1–Q9 ruled as recommended (user, 2026-12-23: *"As recommended"*).
- 2026-12-23 — [SP-305] ✅ Closed (user, 2026-12-23: *"Verify and close"*); T-0943–T-0946 ✅ Verified; LT2 done.
- 2026-12-23 — [SP-306] 🟡 Activated (user, 2026-12-23: *"Once SP-305 is closed, activate and implement SP-306"*).
- 2026-12-23 — [SP-306] built: T-0947–T-0950 🟠; the live passes and CI are left.
- 2026-12-24 — [SP-306] live pass complete on Linux, Mac, iPad and iPhone (user); [I-0434] found on the Mac and fixed. macOS 511/511 on the second full run. ⏳ F1–F2, CI.
- 2026-12-24 — [SP-306] ⚠️ P1–P4 passed on the iPad only, not the iPhone (user). [I-0434] ✅ Verified. [I-0435], [I-0436], [I-0437] fixed, 🟠. ⏳ N1–N5 on the iPhone (N1 also on the iPad and the Duo), CI.
- 2026-12-24 — [SP-306] live pass passes but for N1 on the folded Duo (user); [I-0435] fixed again. [I-0438] filed (backlog). ⏳ N1 on the folded Duo, CI.
- 2026-12-24 — [SP-306]: 🟠 [I-0438] fixed (user, 2026-12-24: *"Fix it now"*). ⏳ N1 and N6 on the Duo, CI.
- 2026-12-24 — [SP-306]: ✅ N1 passes (user). 🟠 [I-0439] fixed: a jump or a fold in a long manuscript showed the wrong text (iOS). ⏳ N6 on the Duo, CI.
- 2026-12-24 — [SP-306]: 🟠 [I-0440] fixed (a launch screen: the empty Keep) and 🟠 [T-0951] done (the new app icon), both asked for by the user. ⏳ N6–N8, CI.
- 2026-12-24 — [SP-306]: 🟠 [I-0441] fixed: parchment and forest green behind the iOS places, a Ground and Weave on the launch screen. ⏳ N6–N9, CI.
- 2026-12-24 — [SP-306]: ✅ N6–N9 pass (user, 2026-12-24: *"N6-N9 pass."*); the live pass is complete. ⏳ CI, the user's approval to close.
- 2026-12-24 — [SP-306] ✅ Closed (user, 2026-12-24: *"Verify and close"*); T-0947–T-0951 ✅ Verified. S3 is next.
- 2026-12-24 — S3 = [SP-307] created in 🔵 Planning (user, 2026-12-24: *"Next in EP-070 is S3.  Please plan it."*); Q1–Q9 to rule.
- 2026-12-24 — [SP-307] Q1–Q9 ruled as recommended (user, 2026-12-24: *"As recommended"*); I-0442 (Mac) filed.
- 2026-12-24 — [SP-307] 🟡 Activated (user, 2026-12-24: *"Activate and build"*).
- 2026-12-24 — [SP-307] 🟠 T-0952–T-0955 built; Q8 measured; I-0443 (core) filed. ⏳ Live pass, CI.
- 2026-12-24 — [SP-307] live pass (user): 1–13 pass; step 5's cut-off list fixed, R1 passes; the jerky Ground → [I-0433].
- 2026-12-24 — [SP-307] ✅ Closed (user, 2026-12-24: *"R1 passes, close on green."*); T-0952–T-0955 ✅ Verified. S4 is next.
- 2026-12-24 — S4 = [SP-308] created in 🔵 Planning (user, 2026-12-24: *"Plan S4"*); Q1–Q8 to rule.
- 2026-12-24 — [SP-308] Q1–Q8 ruled as recommended (user, 2026-12-24: *"As recommended"*).
- 2026-12-24 — [SP-308] 🟡 Activated (user, 2026-12-24: *"Activate and build"*).
- 2026-12-24 — [SP-308] 🟠 T-0956–T-0958 built; Q1 measured; I-0444–I-0446 filed. ⏳ Live pass, CI.
- 2026-12-24 — [SP-308] live pass (user): 1–3 pass, 4–8 fail; fixed (17 s a revision over the share; the page not at what changed). ⏳ 4–15, CI.
- 2026-12-25 — [SP-308] live pass (user): 5–13 pass; 4 fails and a passage is found twice; both fixed, and CI's smoke. ⏳ 4, 14, 15, CI.
- 2026-12-25 — [SP-308] ✅ Closed (user, 2026-12-25: *"all pass, verify and close on green"*); T-0956–T-0958 ✅ Verified. S5 is next.
- 2026-12-25 — S5 = [SP-309] created in 🔵 Planning (user, 2026-12-25: *"Plan S5"*); Q1–Q9 to rule.
- 2026-12-25 — [SP-309] Q1–Q9 ruled as recommended (user, 2026-12-25: *"As recommended"*).
- 2026-12-25 — [SP-309] 🟡 Activated (user, 2026-12-25: *"Activate and build"*).
- 2026-12-25 — [SP-309] T-0959–T-0963 → 🟠 Implemented - Not Verified. ⏳ The live pass, CI.
- 2026-12-25 — [SP-309] live pass (user): all 16 steps but 8 pass; 8 fixed (a tile's menu acted on that tile alone). ⏳ R1, CI.
- 2026-12-25 — [SP-309] ✅ Closed (user, 2026-12-25: *"R1 passes, verify and close on green"*); T-0959–T-0963 ✅ Verified. S6 is next.
- 2026-12-25 — S6 = [SP-310] created in 🔵 Planning (user, 2026-12-25: *"Plan S6"*); Q1–Q9 to rule.
- 2026-12-25 — [SP-310] Q1–Q9 ruled as recommended (user, 2026-12-25: *"As recommended"*).
- 2026-12-25 — [SP-310] 🟡 Activated (user, 2026-12-25: *"Activate and build"*).
- 2026-12-25 — [SP-310] T-0964–T-0967 → 🟠 Implemented - Not Verified. The core changed too (user: *"Fix it in the core"*). ⏳ The live pass, CI.
- 2026-12-25 — S7 = [SP-311] created in 🔵 Planning (user, 2026-12-25: *"Plan S7"*); Q1–Q9 to rule.
- 2026-12-25 — [SP-310] ✅ Closed (user, 2026-12-25: *"all steps pass, verify and close on green"*); T-0964–T-0967 ✅ Verified. **LT8** ✅.
- 2026-12-27 — [SP-311] Q1–Q9 ruled as recommended (user, 2026-12-27: *"Please rule all open Questions as recommended"*).
- 2026-12-27 — [SP-311] 🟡 Activated (user, 2026-12-27: *"Activate and build"*).
- 2026-12-27 — [SP-311] T-0968–T-0970 → 🟠 Implemented - Not Verified; the checks on `scrivi-vm`, the live pass and CI are left.
- 2026-12-27 — [SP-311] every smoke and core test passes on `scrivi-vm`; ⏸️ Q5 over its limit on the share (about 80 s, limit 30 s): the user's choice.
- 2026-12-27 — [SP-311] Q5 fixed in the core (user, 2026-12-27: *"Fix it in the core"*): 71 s → 14–15 s on the share. The live pass and CI are left.
- 2026-12-27 — [SP-311] live pass 18 of 18 on Linux (user); [T-0971] filed: Folios in the order join the begun work. ⏳ [I-0448] on the Mac, iPad and iPhone, CI, approval to close.
- 2026-12-27 — [SP-312] created in 🔵 Planning (user, 2026-12-27: *"Plan it next"*): a Folio in a Mosaic's order becomes part of the begun work (T-0971–T-0973); Q1–Q10 to rule.
- 2026-12-27 — [SP-311] regression R1–R7 pass on the Mac, iPad and iPhone (user, 2026-12-27: *"R1-R7 pass on Mac, iPad and iPhone."*). ⏳ CI (one macOS job), approval to close.
- 2026-12-27 — [SP-312] Q1–Q10 ruled as recommended (user, 2026-12-27: *"Rule Q1-Q10 as recommended."*); still 🔵 Planning.
- 2026-12-27 — [SP-311] ✅ Closed (user, 2026-12-27: *"Try again.  Close without it if necessary."*); T-0968–T-0970 and [I-0448] ✅ Verified. ⚠️ Closed without ScriviCore CI's plain macOS job at `1229c242`: GitHub gave it no machine in three tries, so it ran no test. Its other three jobs (macOS sanitizers, both Ubuntu) ✅, Linux App CI ✅ at `1229c242`, Apple CI ✅ at `282a93dd`; 1,089 core tests ✅ on the Mac. **LT9** ✅.
- 2026-12-27 — [SP-312] 🟡 Activated (user, 2026-12-27: *"Activate and build"*).
- 2026-12-27 — [SP-312] ⏸️ Q9 over its limit (122 s on the disk, 158 s on the share, limit 60 s): the user's choice; nothing built.
- 2026-12-27 — [SP-312] built: Q9 fixed in the core (user, 2026-12-27: *"Fix it in the core."*), 50 s on the share against 60 s; T-0971–T-0973 🟠 Implemented - Not Verified; ⏳ the live pass, CI.
- 2026-12-27 — [SP-312] live pass 1–9 ✅ on every platform; [I-0450] 🟠 Resolved - Not Verified: a story is made in the background, with a bar; macOS 514 of 514; ⏳ the iOS tests, B1–B6, CI.
- 2026-12-28 — [SP-312] live pass B1–B6 ✅ (user, 2026-12-28: *"B1-B6 pass on all platforms."*); 47 of 47 iOS tests; CI green on `253a3275`; ⏳ the user's approval to close.
- 2026-12-28 — [SP-312] ✅ Closed (user, 2026-12-28: *"Close SP-312"*); T-0971–T-0973 and [I-0450] ✅ Verified. Live pass 1–9 and B1–B6 ✅; CI ✅ on `253a3275`, all jobs.
- 2026-12-28 — [SP-313] (EP-070 S8) created in 🔵 Planning (user, 2026-12-28: *"Plan S8.  Add I-0449 to the Sprint."*): the inscriptions, smoother Grounds, the LT10 sweep (T-0974–T-0976, [I-0449]); Q1–Q10 to rule.
- 2026-12-28 — [SP-313] Q1–Q10 ruled as recommended (user, 2026-12-28: *"As recommended"*): [I-0433], [I-0443] and [I-0380] join it; still 🔵 Planning.
- 2026-12-28 — [SP-313] 🟡 Activated (user, 2026-12-28: *"Activate and build"*).
- 2026-12-30 — [SP-313]: the inscriptions, the fade and the LT10 sweep are built (user, 2026-12-28: *"Yes, put them in"*); T-0974–T-0976 🟠; ⏳ the live pass (14 steps), CI.
- 2026-12-30 — [SP-313] live pass 1–14 ✅ on Linux (user, 2026-12-30: *"I've pushed it.  And I ran the Live Pass.  Steps 1-14 pass."*); CI green on `32acf186`; ⏳ the user's approval to close.
- 2026-12-30 — [SP-313] ✅ Closed (user, 2026-12-30: *"Close SP-313"*); T-0974–T-0976, [I-0380], [I-0433], [I-0443] and [I-0449] ✅ Verified. Live pass 1–14 ✅ on Linux; CI ✅ on `32acf186`, all six jobs. LT10 and LT11 met: every criterion is. ⏳ The Epic's own close, with its Audit Check.
- 2026-12-30 — Audit Check run (user, 2026-12-30: *"Run the check"*); F-1–F-4 fixed. ✅ **EP-070 CLOSED** (user, 2026-12-30: *"Close EP-070"*). [EP-056] and [SP-228] no longer wait.

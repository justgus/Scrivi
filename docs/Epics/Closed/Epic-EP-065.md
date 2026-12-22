# Epic EP-065 — CLOSED

## EP-065: `[Apple]` **The Trunk** — discovery and dormancy: full-text search across history, the Scriptorium, the Palimpsest, Mosaics

**Status:** ✅ **CLOSED** 2026-12-22 (user, 2026-12-22: *"Yes, close it"*) — TR1–TR10 met through [SP-294]–[SP-303], all ✅ Closed; CI ✅ green: ScriviCore on `7021b771`, the last push that changed the core (run 51118450786, attempt 5, all four jobs); Linux App on `7021b771` (run 51118450409); Apple on `99ad079c` (run 51166829509). Audit Check [`Audit-Check-20261222-EP065.md`](../../Audits/Audit-Check-20261222-EP065.md): F-1–F-5 fixed. Was 🟡 Active 2026-12-17 (user, 2026-12-17: *"Activate and plan S1"*). Stage 0 Q1–Q16 ✅ ruled as recommended (user, 2026-12-17: *"As recommended"*): [`../../Scrivi_Trunk_Integration_Inventory_v0_1.md`](../../Scrivi_Trunk_Integration_Inventory_v0_1.md). Proposed 2026-11-28; Draft 2026-12-17.
**Design:** `docs/Inkwyn_Revision_0.4/`. **Rulings carried from [EP-061]:** existing contracts unchanged, new additive `scrivi_*` allowed (R1); Apple first, Linux after (R4). **Before:** [SP-228] (TestFlight) waits for it (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*).
**Spec:** §6 (T01–T15); Interaction §5; Acceptance AC-T01–AC-T25. Roadmap stages **11** (Set Aside / Send a Copy / Resume;
the rebuildable full-text index over current and historical text, abandoned branches included), **12** (the Scriptorium:
gathering search, discovery by World objects, words and chance), **13** (the Palimpsest: read-only whole-work reading at any
revision and branch), **14** (Mosaics with full branching History) and **15** (Begin a Story from a Mosaic, and its ceremony).
**Rough scope:** the search grammar (quoted phrases with punctuation, Boolean, `?`, `*`, optional morphology); provenance on every
result; the polygonal Ground (no Weave); multiple persistent Mosaics; creation of a new manuscript from a Mosaic's sequence.
**Depends on:** [EP-061]; **[EP-062]** (what history is kept decides what can be discovered).
**Conditional / open:** C-02 (World objects in Mosaics), O-08 (grammar), O-09 (historical spans, dedup), O-10, O-11.

**Goal:** The writer can set work aside without losing it, and find it again. Whole works rest in the Trunk with everything they
were; passages set aside or copied keep where they came from. She searches everything she has ever written — deleted text and
abandoned branches included — with a precise grammar, reads any work as it stood at any revision, and gathers what she finds into
Mosaics that keep their own branching History. From a Mosaic's sequence she can Begin a Story: a new work in the Keep.

**Acceptance criteria** (from the inventory's rulings; the spec's AC-T01–AC-T25 are the tests):
- [x] **TR1 — Set aside and resume (Q2, Q15).** Set Aside… moves a whole work to the Trunk unchanged; Resume Production returns it
      with identity, artwork, construction, target, History and World links. A told work asks keep or withdraw its Hall edition,
      reversibly; the edition never changes. AC-T01. ✅ [SP-294], [SP-296] (Audit Check F-1, 2026-12-22).
- [x] **TR2 — Passages (Q3).** Set Aside of a passage is a recorded edit plus a Trunk entry; Send a Copy leaves the source; a
      retained discovery records provenance, not a copy of the history. The Trunk World and `trunkEntry` under the derived-list
      rule. AC-T02. ✅ [SP-294], [SP-296], [SP-298] (Audit Check F-1, 2026-12-22).
- [x] **TR3 — The index (Q4, Q5).** Per work, derived and rebuildable; current, deleted, superseded and inactive-branch text; an
      incremental update equals a full rebuild; unreachable works listed as unavailable. One result per written passage with all
      its occurrences, cited as work › chapter › scene › position at an event. AC-T05, AC-T09, AC-T10. ✅ [SP-295] (Audit Check F-1, 2026-12-22).
- [x] **TR4 — The grammar (Q6, Q7).** As Q6, with errors at their position; no regex, no morphology. AC-T06–AC-T08. ✅ [SP-295] (Audit Check F-1, 2026-12-22).
- [x] **TR5 — The Scriptorium (Q12).** The surface, gathered results with occurrences, the camera and semantic zoom, the polygon
      Ground with no Weave; nothing searched is changed. AC-T03, AC-T04, AC-T25. ✅ [SP-296] (Audit Check F-1, 2026-12-22).
- [x] **TR6 — Discovery (Q8).** Relational, lexical and chance weights; World criteria with a query; Organization and Recompose…;
      presentation only. AC-T11, AC-T12. ✅ [SP-297] (Audit Check F-1, 2026-12-22).
- [x] **TR7 — The Palimpsest (Q9).** A whole work at any event and branch, navigated, searched and compared, in device-local
      sessions; no editing. AC-T13, AC-T14, AC-T20. ✅ [SP-299] (Audit Check F-1, 2026-12-22).
- [x] **TR8 — Mosaics (Q10, Q11, Q13).** Many, persistent; layout, notes, links and sequence apart; full branching History;
      Historical and Following references; World objects as references, profiled. AC-T15–AC-T19, AC-T21. ✅ [SP-300], [SP-301] (Audit Check F-1, 2026-12-22).
- [x] **TR9 — Begin a Story (Q14).** Sequenced tiles become scenes of a new work with provenance and World links, the Mosaic and
      sources unchanged; the ceremony, reduced motion, no phantom Folio on failure. AC-T22–AC-T24. ✅ [SP-302] (Audit Check F-1, 2026-12-22).
- [x] **TR10 — Safety and passes (Q16).** Tests for each core piece; each Sprint's live pass on the Mac, iPad and iPhone on a copy
      of the Dumas history; CI green. The Linux Trunk is its own Epic. ✅ every Sprint; CI ✅ green: ScriviCore on `7021b771`, the last push that changed the core (run 51118450786, attempt 5, all four jobs); Linux App on `7021b771` (run 51118450409); Apple on `99ad079c` (run 51166829509) (Audit Check F-1, 2026-12-22).

**Sprint plan (Q1, inventory §4):** S1 the corpus · S2 the index and grammar · S3 the Scriptorium · S4 Discovery · **S4b chapters and scenes to the Trunk ([T-0915], added 2026-12-20) = [SP-298]** · S5 the Palimpsest ·
S6 Mosaics · S7 references and World tiles · S8 Begin a Story · **S9 the inscriptions, and Mosaics as tabs (added 2026-12-22) = [SP-303]**.

## Sprints

| Sprint | Scope | Status |
|---|---|---|
| [SP-294] | S1 `[ScriviCore]`: the corpus — Set Aside / Resume for whole works and the Hall's withdrawal; the Trunk World and `trunkEntry`; the passage-identity spike (TR1–TR2 core, TR3's Q5) ([T-0899]–[T-0901]) | ✅ Closed 2026-12-17 → [`../../Sprints/Closed/Sprint-SP-294.md`](../../Sprints/Closed/Sprint-SP-294.md) |
| [SP-295] | S2 `[ScriviCore]`: the index and the grammar — Unicode tables, the parser, the passage index, search and results (TR3, TR4) ([T-0902]–[T-0905]) | ✅ Closed 2026-12-17 → [`../../Sprints/Closed/Sprint-SP-295.md`](../../Sprints/Closed/Sprint-SP-295.md) |
| [SP-296] | S3 `[Apple]`: the Scriptorium — the polygon Ground, the surface and camera, search that gathers across works, Set Aside… / Send a Copy… / Retain / Resume Production (TR5, TR1–TR2 commands) ([T-0906]–[T-0910]) | ✅ Closed 2026-12-19 → [`../../Sprints/Closed/Sprint-SP-296.md`](../../Sprints/Closed/Sprint-SP-296.md) |
| [SP-297] | S4 `[Apple]`: Discovery — the three influences, World criteria, Organization, Recompose…, Discover Related Material… (TR6) ([T-0911]–[T-0914]) | ✅ Closed 2026-12-21 → [`../../Sprints/Closed/Sprint-SP-297.md`](../../Sprints/Closed/Sprint-SP-297.md) |
| [SP-298] | S4b `[Apple]`: whole scenes, several scenes and chapters to the Trunk ([T-0915], [T-0916]) | ✅ Closed 2026-12-21 → [`../../Sprints/Closed/Sprint-SP-298.md`](../../Sprints/Closed/Sprint-SP-298.md) |
| [SP-299] | S5 `[Apple]`: the Palimpsest — a whole work at any revision and branch, read-only (TR7) ([T-0917]–[T-0920]) | ✅ Closed 2026-12-21 → [`../../Sprints/Closed/Sprint-SP-299.md`](../../Sprints/Closed/Sprint-SP-299.md) |
| [SP-300] | S6 `[Apple]`: Mosaics — free layout, notes, connections, order, branching History (TR8) ([T-0921]–[T-0925]) | ✅ Closed 2026-12-21 → [`../../Sprints/Closed/Sprint-SP-300.md`](../../Sprints/Closed/Sprint-SP-300.md) |
| [SP-301] | S7 `[Apple]`: passages that follow their work, and World objects in Mosaics (TR8) ([T-0926]–[T-0929]) | ✅ Closed 2026-12-21 → [`../../Sprints/Closed/Sprint-SP-301.md`](../../Sprints/Closed/Sprint-SP-301.md) |
| [SP-302] | S8 `[Apple]`: Begin a Story from a Mosaic, and its ceremony (TR9) ([T-0930]–[T-0934]) | ✅ Closed 2026-12-22 → [`../../Sprints/Closed/Sprint-SP-302.md`](../../Sprints/Closed/Sprint-SP-302.md) |
| [SP-303] | S9 `[Apple]`: the inscriptions, and Mosaics as tabs ([T-0935]–[T-0938]) | ✅ Closed 2026-12-22 → [`../../Sprints/Closed/Sprint-SP-303.md`](../../Sprints/Closed/Sprint-SP-303.md) |

## Log

- 2026-12-17 — 🔵 Draft; Stage 0 inventory, Q1–Q16 (user, 2026-12-17: *"Plan EP-065"*).
- 2026-12-17 — Q1–Q16 ruled as recommended (user, 2026-12-17: *"As recommended"*); TR1–TR10 written.
- 2026-12-17 — 🟡 Active; S1 = [SP-294] planned ([T-0899]–[T-0901]) (user, 2026-12-17: *"Activate and plan S1"*).
- 2026-12-17 — [SP-294] Q1–Q8 ruled as recommended (user, 2026-12-17: *"As recommended"*).
- 2026-12-17 — [SP-294] built (T-0899–T-0901 🟠); the passage spike says GO for S2 (3.6 s on 100,000 events); [I-0424] filed — `text_at` wrong at 4 archived events.
- 2026-12-17 — [SP-295] (S2) created in 🔵 Planning (user, 2026-12-17: *"Plan S2"*); Q1–Q10 to rule.
- 2026-12-17 — [SP-295] Q1–Q10 ruled as recommended (user, 2026-12-17: *"As recommended"*); [I-0424] attached.
- 2026-12-17 — [SP-294] ✅ Closed (user, 2026-12-17: *"Verify and close"*) on green CI (`ab0227db`); T-0899–T-0901 ✅ Verified.
- 2026-12-17 — [SP-295] → 🟡 Active (user, 2026-12-17: *"Activate and implement"*).
- 2026-12-17 — [SP-295] built: T-0902–T-0905 🟠 Implemented - Not Verified, [I-0424] 🟠; findings recorded (memory 1.06 GB on Dumas, 2.2 GB on the generated history).
- 2026-12-17 — [SP-296] (S3) created in 🔵 Planning (user, 2026-12-17: *"Plan S3"*); Q1–Q11 to rule.
- 2026-12-17 — [SP-295] ✅ Closed (user, 2026-12-17: *"Verify and close"*); CI green at `cedb0dc0`; T-0902–T-0905 and [I-0424] ✅ Verified.
- 2026-12-17 — [SP-296] Q1–Q11 ruled as recommended (user, 2026-12-17: *"As recommended"*).
- 2026-12-17 — [SP-296] → 🟡 Active (user, 2026-12-17: *"Activate and implement"*).
- 2026-12-19 — [SP-296] ✅ Closed (user, 2026-12-19: *"Step 6 passes, close"*); live pass 1–6 pass, findings 1–5 verified; CI green at `d69a926b`; T-0906–T-0910 ✅ Verified.
- 2026-12-19 — [SP-297] (S4) created in 🔵 Planning (user, 2026-12-19: *"Plan S4"*); Q1–Q11 to rule.
- 2026-12-20 — [SP-297] Q1–Q11 ruled as recommended (user, 2026-12-20: *"As recommended"*).
- 2026-12-20 — [SP-297] → 🟡 Active (user, 2026-12-20: *"Activate and implement"*).
- 2026-12-20 — [SP-297] built: T-0911–T-0914 🟠 Implemented - Not Verified; profile 425–520 ms first, 2 ms again (Dumas); discover 19 ms on 200 objects.
- 2026-12-20 — [T-0915] filed: Set Aside… / Send a Copy… of whole scenes, several scenes and chapters, its own Sprint **S4b** after [SP-297] (user, 2026-12-20: *"File it as a Task, its own Sprint"*); the spec's §6.1 admits them, [SP-296] Q8 did not.
- 2026-12-20 — [SP-297] live pass steps 1–7 ✅ (user, 2026-12-20: *"Live Pass Steps 1-7 all pass"*).
- 2026-12-21 — [SP-298] (S4b) created in 🔵 Planning (user, 2026-12-21: *"Plan S4b"*); Q1–Q10 to rule; [T-0916] filed.
- 2026-12-21 — [SP-297] ✅ Closed (user, 2026-12-20: *"Accept, close on green"*); deviations 1–4 accepted; CI green at `06c32e9e`; T-0911–T-0914 ✅ Verified.
- 2026-12-21 — [SP-298] Q1–Q10 ruled as recommended (user, 2026-12-21: *"As recommended"*).
- 2026-12-21 — [SP-298] → 🟡 Active (user, 2026-12-21: *"Activate and implement"*).
- 2026-12-21 — [SP-298] built: T-0915, T-0916 🟠 Implemented - Not Verified; Set Aside across scenes is the existing ⌘X cut, one undo.
- 2026-12-21 — [SP-298] live pass steps 1–6 ✅ (user, 2026-12-21: *"Live Pass Steps 1-6 all pass"*); finding 1: entries titled only by their work.
- 2026-12-21 — [SP-298] finding 1 🟠 fixed: chapter and scene titles kept with an entry; cards show place, work, opening line (user, 2026-12-21: *"Fix as proposed"*).
- 2026-12-21 — [SP-299] (S5) created in 🔵 Planning (user, 2026-12-21: *"Plan S5"*); Q1–Q12 to rule.
- 2026-12-21 — [SP-298] ✅ Closed (user, 2026-12-21: *"Pushed, close on green"*); CI green at `3adb5b52`; T-0915, T-0916 ✅ Verified.
- 2026-12-21 — [SP-299] Q1–Q12 ruled as recommended (user, 2026-12-21: *"As recommended"*).
- 2026-12-21 — [SP-299] → 🟡 Active (user, 2026-12-21: *"Activate and implement"*).
- 2026-12-21 — [SP-299] built: T-0917–T-0920 🟠 Implemented - Not Verified; live pass (7 steps) awaiting the user.
- 2026-12-21 — [SP-299] findings 1 (the command bar) and 2 fixed. ✅ **The Palimpsest is "the Spyglass" to the writer** (user, 2026-12-21: *"The Spyglass"*); Palimpsest stays the internal name.
- 2026-12-21 — [SP-300] (S6) created in 🔵 Planning (user, 2026-12-21: *"Plan S6"*); Q1–Q12 to rule; [T-0921]–[T-0925] filed.
- 2026-12-21 — [SP-300] Q1–Q12 ruled as recommended (user, 2026-12-21: *"As recommended"*).
- 2026-12-21 — [SP-300] → 🟡 Active (user, 2026-12-21: *"Activate and implement"*).
- 2026-12-21 — [SP-299] live pass 1–8 ✅ (user, 2026-12-21: *"Pushed.  Live Pass Steps 1-8 all pass, close"*); CI on `ec2af79c` red in one job (a leak in its own test, fixed): it closes on the next green push.
- 2026-12-21 — [SP-300] built: [T-0921]–[T-0925] 🟠 Implemented - Not Verified; live pass of 8 steps ready.
- 2026-12-21 — [SP-299] ✅ Closed (user, 2026-12-21: *"Pushed, close on green"*); CI green at `d41d67dc`; T-0917–T-0920 ✅ Verified.
- 2026-12-21 — [SP-300] finding 1 🟠 fixed: on the Mac the Scriptorium lay under the title bar (its inspector); the Mosaics button is whole. Step 9.
- 2026-12-21 — [SP-300] ✅ Closed (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*); finding 1 and T-0921–T-0925 ✅ Verified; CI green.
- 2026-12-21 — [SP-301] (S7) created in 🔵 Planning (user, 2026-12-21: *"Plan S7"*); Q1–Q12 to rule; [T-0926]–[T-0929] filed.
- 2026-12-21 — [SP-301] Q1–Q12 ruled as recommended (user, 2026-12-21: *"As recommended."*).
- 2026-12-21 — [SP-301] → 🟡 Active (user, 2026-12-21: *"Activate and implement"*).
- 2026-12-21 — [SP-301] → 🟠 Implemented - Not Verified; the live pass is next.
- 2026-12-21 — [SP-302] (S8) created in 🔵 Planning (user, 2026-12-21: *"Plan S8"*); Q1–Q12 to rule; [T-0930]–[T-0933] filed.
- 2026-12-21 — [SP-302] Q1–Q12 ruled as recommended (user, 2026-12-21: *"As recommended"*); its Q3 amends the Epic's Q14: a tile taken from several scenes keeps its scenes and chapters.
- 2026-12-21 — [SP-301] ✅ Closed (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*); T-0926–T-0929 ✅ Verified; CI green.
- 2026-12-21 — [SP-302] amended: notes become outlines, tags and To Dos carry over (Q13–Q15); [T-0934] filed (user, 2026-12-21: *"Keep all three.  We might as well also figure something out for To Do's as well."*); Q15 (To Dos) to confirm.
- 2026-12-21 — [SP-302] → 🟡 Active (user, 2026-12-21: *"Activate and implement"*); Q15 confirmed.
- 2026-12-21 — [SP-302] implemented; [T-0930]–[T-0934] 🟠 Implemented - Not Verified; live pass steps 1–11 written.
- 2026-12-22 — [SP-302] live pass steps 1–11 ✅ on all three platforms; finding 1 (a Mosaic left open did not show a passage added from the Spyglass) 🟠 fixed, step 12 to check.
- 2026-12-22 — [SP-302] step 12 and finding 1 ✅ Verified; awaiting green CI and the close.
- 2026-12-22 — [SP-303] (S9) created in 🔵 Planning (user, 2026-12-22: *"I'd actually like something that is more prominent and more integrated into, but still overlayed on, the ground of each target panel."*); Q1–Q12 to rule; [T-0935]–[T-0938] filed.
- 2026-12-22 — [SP-303] Q1–Q12 ruled as recommended (user, 2026-12-22: *"Q1-Q12 as recommended."*); Q13 added: the Trunk's and each Mosaic's Ground change as things are added (user, 2026-12-22: *"when a new item (i.e. World Object, Passage, Gathering, or Folio) is added it should change the ground similarly to how the Keep changes when a new project is added."*).
- 2026-12-22 — [SP-303] → 🟡 Active (user, 2026-12-22: *"notes also confirmed.  activate and implement."*); Q13 confirmed, notes included.
- 2026-12-22 — [SP-303] → 🟠 Implemented - Not Verified; live pass steps 1–10 written.
- 2026-12-22 — [SP-303] live pass steps 1–10 ✅; finding 1 (the Arcade's shadow) 🟠 fixed; step 11 to check.
- 2026-12-22 — [SP-303] step 11 ✅, finding 1 ✅ Verified (user, 2026-12-22: *"Step 11 passes"*).
- 2026-12-22 — [SP-302] ✅ Closed (user, 2026-12-22: *"Close SP-302"*); T-0930–T-0934 ✅ Verified; one Mac job of ScriviCore CI never ran, accepted.
- 2026-12-22 — [SP-303] ✅ Closed (user, 2026-12-22: *"Close on green"*); T-0935–T-0938 ✅ Verified; CI green.
- 2026-12-22 — Audit Check run; F-1–F-5 fixed; the last ScriviCore CI job passed on its fifth try. ✅ **EP-065 CLOSED** (user, 2026-12-22: *"Yes, close it"*).

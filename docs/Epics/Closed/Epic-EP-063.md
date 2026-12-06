# Epic EP-063 — CLOSED

## EP-063: `[Apple]` **The Hall** — the writer's bibliography: Tell this story, preserved editions, a tab and a tree per pen name

**Status:** ✅ **CLOSED** 2026-12-05 (user, 2026-12-05: *"Close when green"*) — H1–H14 met; CI green on `c20ecbd` (all three workflows). Active 2026-12-02 (user, 2026-12-02: *"As recommended, plan S1"*); S1 = [SP-260] ✅ Closed 2026-12-03; S2 = [SP-261] ✅ Closed 2026-12-03; S3a = [SP-262] ✅ Closed 2026-12-03; S3b = [SP-263] ✅ Closed 2026-12-04; S4 = [SP-264] ✅ Closed 2026-12-04; S5a = [SP-265] ✅ Closed 2026-12-05; S5b = [SP-266] ✅ Closed 2026-12-05 — every Sprint closed; ⏸ the Audit Check, then the Epic's close. Draft 2026-12-02 (user, 2026-12-02: *"As recommended"* — the Stage 0 inventory's Q1–Q11). Proposed 2026-11-28.
**Goal:** The writer's finished milestones have a home. When she decides a version is ready for another reader, she tells the story:
that edition — its text, title, authors, artwork — is preserved in the Hall, unchanged by anything she writes after. Each pen name
has its own bibliography and its own living tree, turning with the real seasons. She can read any edition, return to the working
manuscript, admit a work finished elsewhere, and arrange her bibliography as she likes.
**Date Created:** 2026-11-28 (Proposed) · 2026-12-02 (Draft)
**Target Close Date:** —
**Actual Close Date:** 2026-12-05
**Before:** [SP-228] (TestFlight) waits for it (user, 2026-11-28).

## Authority and rulings

- **Design:** `docs/Inkwyn_Revision_0.4/` — the Experience Design Architecture §4 (H01–H13), Interaction §1, §3, §7, the Shared
  Interface Architecture, Acceptance AC-H01–AC-H13, Roadmap stages 6 and 9.
- **Revision 0.4 rulings** (user, 2026-11-28): existing contracts unchanged, new ADDITIVE `scrivi_*` allowed, backend logic in
  ScriviCore (R1); literary state travels with the work, presentation stays on the device (R3); Apple first, Linux after (R4).
- **Stage 0:** [`../Scrivi_Hall_Integration_Inventory_v0_1.md`](../../Scrivi_Hall_Integration_Inventory_v0_1.md), its Q1–Q11 ✅ ruled as
  recommended (user, 2026-12-02: *"As recommended"*):
  - **I-Q1** the Bibliography World is one `.inkwynworld` in the app-support folder, opened without a project; Worldbuilder access is
    the existing world object views on it.
  - **I-Q2** one new world-scoped kind, `edition`; a work is the set of its editions. ⚠️ The kind-list rule applies (derive from
    `kAllStorableKinds` and `objectKindIsWorldScoped()` in every language).
  - **I-Q3** an edition is a COPY in the World: the structured Markdown text, title and subtitle, credited authors (name and pen-name
    ID), the committed artwork image, literary metadata, provenance. Not git, not a package copy. A Tell is one atomic core call.
  - **I-Q4** each pen name gains a stable ID in `pen-names.json` (additive); a Tell records which pen-name IDs the authors match.
  - **I-Q5** Read this Work is a read-only view of the edition's text in the Manuscript View's typography, its own saved position.
  - **I-Q6** Add a Completed Work… keeps the original file, reads it with the existing import, shows its `report`; PDF / EPUB kept and
    opened by the system viewer; a working copy through the existing import with `newProject`.
  - **I-Q7** Groups as overlapping covers in the grid; the radial carousel comes with the Arcade ([EP-064]).
  - **I-Q8** editions carry a visibility field; withdrawing arrives with the Trunk ([EP-065]).
  - **I-Q9** Yggdrasil is this Epic's last Sprints, a render study ruled first; until then the Weave over a plain Ground.
  - **I-Q10** the tree is made in the core (pen-name ID, date, hemisphere, detail → structure and season); renderers own motion.
  - **I-Q11** the Tell is quiet; the tree's awakening comes with the tree Sprints.

## Acceptance Criteria

Each cites the Revision 0.4 criterion it carries.

- [x] **H1 — The Bibliography World.** One World across pen names in the app-support folder, created on first use, browsable as a World
      (its `edition` objects in the world object views). The Arcade's World is separate (AC-H01). ✅ [SP-260], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H2 — Pen names have identities.** A stable ID per pen name; renaming keeps the ID, its tab and its tree; existing
      `pen-names.json` files gain IDs without loss (AC-H01, AC-H08). ✅ [SP-260], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H3 — Tell this story….** From the Keep's context menu and the manuscript: one atomic call preserves the text, title, credited
      authors, artwork and metadata as a new edition; no word-count or "readiness" gate; a failure writes nothing (AC-H04). ✅ [SP-260], [SP-261], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H4 — Editions are immutable.** Later working edits, artwork changes or renames never change an edition; a later Tell makes a
      second, distinct edition, never grouped automatically (AC-H04, AC-H05; Int §7). ✅ [SP-260], [SP-261], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H5 — A tab per pen name.** Each pen name's bibliography in its own tab, equal status; a coauthored edition appears in each credited
      pen name's tab as ONE edition, not a copy (AC-H01). ✅ [SP-261] (with [I-0392]), their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H6 — Read this Work.** Double-click reads an edition, read-only, in the Manuscript View's typography, its position remembered
      (AC-H05; I-Q5). ✅ [SP-261], [SP-262], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H7 — Return to Production….** Offered only when the edition's working project exists; opens it from the Keep; the edition is
      unchanged; an absent project is reported honestly (AC-H05). ✅ [SP-261], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H8 — Add a Completed Work….** The original kept unaltered and readable (or opened by the system viewer); what the reading keeps
      reported; Make a Working Copy creates a Keep work linked to it; provenance recorded; no fidelity promised (AC-H06; I-Q6). ✅ [SP-263], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H9 — Edition History…, Literary Information…, Export Work…, Export Bibliography….** A work's editions with provenance; its
      literary metadata; the existing exporters over an edition's frozen text (H10). ✅ [SP-262], [SP-263], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H10 — Arrangement.** A regular scrollable grid; drag reorders; Group with… makes an explicit Group of overlapping covers;
      Organize…; subtractive search (non-matches recede, nothing rearranged); every operation undoable; arrangement kept (AC-H02; I-Q7). ✅ [SP-264], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H11 — Ornament, not rank.** Authored editions a singular border, coauthored interwoven; artwork untouched; nothing grows with
      the number of collaborators; short works equal to long (AC-H03). ✅ [SP-264], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H12 — Yggdrasil.** A render study ruled first; a distinct, stable tree per pen name made in the core, whole and contained at
      every size and orientation; continuous seasons from the real date and the hemisphere setting; the breeze, flutter and detach;
      the Weave over it; a Tell briefly awakens it (AC-H08–AC-H11, AC-H13; I-Q9, I-Q10). ✅ [SP-265], [SP-266], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H13 — Settings ▸ Hall.** Tree Prominence, Botanical Detail, Ambient Activity, Rest, hemisphere, the Weave; immediate; scoped
      Restore Defaults; the calendar continues through Rest (AC-H12). ✅ [SP-265], [SP-266], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-05).
- [x] **H14 — Accessibility, motion, tests, CI.** Every gesture has a command; VoiceOver names editions and pen names; Reduce Motion
      shows final states; nothing drawn while hidden; core tests for every new endpoint; interop tests; live passes on the Mac, iPad
      and iPhone; CI green (AC-S04, AC-S08). ✅ CI green on `c20ecbd` (SP-266) — ScriviCore, Apple and Linux App; every Sprint's live passes, core and interop tests (Audit Check F-1, 2026-12-05).

## Questions to rule — ✅ Q1–Q6 as recommended (user, 2026-12-02: *"As recommended, plan S1"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Sprints.** | Five, from the inventory §4: **S1** the core — Bibliography World, `edition`, Tell, pen-name IDs, bindings (H1–H4 core side); **S2** the Hall surface — tabs, grid, Tell in the Keep and manuscript, Read this Work, Return to Production (H3–H7); **S3** Add a Completed Work…, Edition History…, Literary Information…, the exports (H8, H9); **S4** arrangement and ornaments (H10, H11); **S5** Yggdrasil, its study first, then Settings ▸ Hall (H12, H13). H14 in every Sprint. S5 may split, as the Keep's did. |
| **Q2** | **iPad and iPhone.** | The same Hall at every size, as the Keep: tabs become a pen-name picker at compact width; the grid reflows; long press for the context menu. Live passes on all three. |
| **Q3** | **visionOS.** | Out of this Epic, as it was out of the Keep's. |
| **Q4** | **Where Tell is offered.** | The Keep's Folio context menu (now shown) and the manuscript window's File menu; both confirm what will be preserved and under which pen names. |
| **Q5** | **The Hall's Weave seed (O-02, open).** | The bibliography's editions of the shown pen name, as the Keep's Weave is seeded by its works; settled in S5 with the tree. |
| **Q6** | **What a Tell's "text" is.** | The manuscript as the writer sees it — the Markdown export's structure (chapters, scenes, titles, the title page) — not scene sidecars, notes or World links. The working project keeps all of that. |

## Out of scope

The Arcade and its Reader, the radial carousel ([EP-064]); the Trunk, Set Aside and withdrawal ([EP-065]); edition comparison and
restoring an edition as a working branch (D-04, not approved); history retention ([EP-062]); the Linux Hall (its own Epic, R4);
visionOS; sync between devices.

## Sprints

| Sprint | Scope | Status |
|---|---|---|
| [SP-260] | S1 — the core: the Bibliography World, `edition`, Tell, pen-name IDs, the Swift bindings (H1–H4 core side) | ✅ Closed 2026-12-03 → [`../Sprints/Closed/Sprint-SP-260.md`](../../Sprints/Closed/Sprint-SP-260.md) |
| [SP-261] | S2 — the Hall surface: pen-name tabs, the grid, Tell this story…, Read this Work, Return to Production… (H3–H7) | ✅ Closed 2026-12-03 → [`../Sprints/Closed/Sprint-SP-261.md`](../../Sprints/Closed/Sprint-SP-261.md) |
| [SP-262] | S3a — the paginated reader (T-0775), the destination swipe (T-0778), Edition History… and Literary Information… (H9 part) | ✅ Closed 2026-12-03 → [`../Sprints/Closed/Sprint-SP-262.md`](../../Sprints/Closed/Sprint-SP-262.md) |
| [SP-263] | S3b — Add a Completed Work…, Make a Working Copy (H8), Export Work…, Export Bibliography… (H9) (T-0780–T-0782) | ✅ Closed 2026-12-04 → [`../Sprints/Closed/Sprint-SP-263.md`](../../Sprints/Closed/Sprint-SP-263.md) |
| [SP-264] | S4 — arrangement (H10): drag, Groups, Organize…, Find…, Undo; ornaments (H11) (T-0785–T-0788) | ✅ Closed 2026-12-04 → [`../Sprints/Closed/Sprint-SP-264.md`](../../Sprints/Closed/Sprint-SP-264.md) |
| [SP-265] | S5a — Yggdrasil: the tree and its season in the core, its render study, the Hall's Ground and Weave, Settings ▸ Hall (H12 without motion, H13) (T-0789–T-0792) | ✅ Closed 2026-12-05 → [`../Sprints/Closed/Sprint-SP-265.md`](../../Sprints/Closed/Sprint-SP-265.md) |
| [SP-266] | S5b — Yggdrasil in motion: the breeze, the fall (H12), the awakening on a Tell (AC-H10, AC-H11), the Hall's Weave answers the hand; Ambient Activity, Responsiveness (H13) (T-0793–T-0796) | ✅ Closed 2026-12-05 → [`../Sprints/Closed/Sprint-SP-266.md`](../../Sprints/Closed/Sprint-SP-266.md) |

## Scope Notes

- 2026-12-05 — ✅ **CLOSED** (user, 2026-12-05: *"Close when green"*): CI green on `c20ecbd`; H14 ticked; H1–H14 met. Linux follows as its own Epic (R4); [T-0784] stays a candidate in the backlog.
- 2026-12-05 — Audit Check ([`../Audits/Audit-Check-20261205-EP063.md`](../../Audits/Audit-Check-20261205-EP063.md)): F-1 – F-5 fixed as recommended (user, 2026-12-05: *"Fix as recommended"*); H1 – H13 ticked. ⏸ H14 and the close wait for a green CI on SP-266's commit; T-0783, T-0784 (O-2) to place.
- 2026-12-05 — [SP-266] (S5b) ✅ closed (user, 2026-12-05: *"Verify and close"*): Yggdrasil in motion — the breeze, leaves and petals falling from their sites, the awakening on a Tell, the Hall's Weave answering the hand, Ambient Activity and Responsiveness; T-0793–T-0796 ✅ Verified. ⚠️ CI not checked. EP-063's last Sprint: the Audit Check is next, before the Epic closes.
- 2026-12-05 — [SP-266] live pass complete (user, 2026-12-05: *"No crash now when switching pen names..  All Live Pass Steps pass."*): the breeze, the fall, the awakening and the Weave's answer on Mac, iPad and iPhone; T-0793–T-0796 🟠 await verification. EP-063's last Sprint — an Audit Check before the Epic closes.
- 2026-12-05 — [SP-266] Q1–Q12 ruled as recommended (user, 2026-12-05: *"As recommended"*): no core change; the breeze from elapsed visible time, Calm by default; loose leaves and petals fall in gusts; the awakening waits until its tree is seen; the Hall's Weave reuses the Keep's touch; frame cost measured first; judged in the app with `SCRIVI_HALL_BREEZE`.
- 2026-12-05 — S5b planned (user, 2026-12-05: *"Plan S5b"*): [SP-266] — the breeze, leaves and petals falling from their sites, the awakening on a Tell (it waits for the tree to be seen), the Hall's Weave answering the hand; no core change; judged in the app, not a study; Q1–Q12 to rule.
- 2026-12-05 — [SP-265] (S5a) ✅ closed (user, 2026-12-05: *"Verify and close only"*): Yggdrasil — each pen name's tree and its season made in the core, drawn behind the Hall's grid with the Weave over it, Settings ▸ Hall; live pass 1–16 on Mac, iPad and iPhone. S5b (the motion) is next to plan.
- 2026-12-05 — [SP-265]: the render study signed off (user, 2026-12-05: *"Signed off"*); T-0789–T-0792 built (🟠); live passes next.
- 2026-12-04 — [SP-265] activated (user, 2026-12-04: *"Implement SP-265"*).
- 2026-12-04 — [SP-265] Q1–Q13 ruled as recommended (user, 2026-12-04: *"As recommended"*): S5 splits (S5a = SP-265, S5b the motion and the awakening, planned after); the tree and its season made in the core; seeded by the pen-name ID, none for Uncredited; the tree the Hall's flat Ground, fixed under the grid; Northern by default; a render study you sign off first.
- 2026-12-04 — S5 planned (user, 2026-12-04: *"Plan S5"*): [SP-265] (S5a) — the tree and its season in the core, the render study (⏸ your sign-off before the Hall uses it), the Hall's Ground and Weave, Settings ▸ Hall; Q1–Q13 to rule. Q1 recommends S5b for the motion and the awakening.
- 2026-12-04 — [SP-264] (S4) ✅ closed (user, 2026-12-04: *"Verify and close"*): the Hall's arrangement (H10) — `hall.json`, drag, Groups, Organize…, Find…, the Hall's own Undo — and the authored / coauthored ornaments (H11); T-0785–T-0788 ✅ Verified. ⚠️ CI not yet run at the close. S5 (Yggdrasil, Settings ▸ Hall; H12, H13) next.
- 2026-12-04 — [SP-264] live pass complete (user, 2026-12-04: *"Steps 1-14 pass on the Mac, iPad, and iPhone."*): steps 1–14 on Mac, iPad and iPhone.
- 2026-12-04 — [SP-264] built (user, 2026-12-04: *"Please complete the implementation of SP-264"*): T-0785–T-0788 🟠; the live pass next.
- 2026-12-04 — [SP-264] activated (user, 2026-12-04: *"Implement SP-264"*) and paused mid-build (user: *"I'm interrupting the implementation because I need to reset the context.  Please set the Sprint in a state where we can come back to it later."*): the core (T-0785) done and tested; the views left.
- 2026-12-04 — [SP-264] Q1–Q14 ruled as recommended (user, 2026-12-04: *"As recommended"*): one Sprint; `hall.json` on the device; the tabs in the core; per-tab order and named Groups; the Hall's own undo stack; Find… recedes, never moves.
- 2026-12-04 — S4 planned as [SP-264] (user, 2026-12-04: *"Plan S4"*): H10 and H11 — `hall.json` (device-local, as `keep.json`), the tabs moved into the core, drag and named Groups, Organize…, Find…, the Hall's own undo stack, the ornaments; Q1–Q14 to rule.
- 2026-12-04 — [SP-263] (S3b) ✅ closed (user, 2026-12-04: *"Verify and close SP-263"*): Add a Completed Work… and Make a Working Copy (H8), Export Work… and Export Bibliography… (the rest of H9); I-0393 (an ePub without its cover art) found and fixed in it. T-0783, T-0784 (an ePub's cover; reading an ePub) filed to the backlog, unscheduled. ⚠️ CI not yet run at the close. S3 complete; S4 next.
- 2026-12-03 — [SP-263] built: T-0780–T-0782 🟠; ⏳ the live pass (Mac, iPad, iPhone), CI.
- 2026-12-03 — [SP-263] activated (user, 2026-12-03: *"Implement SP-263"*).
- 2026-12-03 — [SP-263] Q1–Q9 ruled as recommended (user, 2026-12-03: *"As recommended"*).
- 2026-12-03 — S3b planned as [SP-263] (user, 2026-12-03: *"Plan S3b"*): H8 and the rest of H9, shaped by SP-262 Q10–Q13; Q1–Q9 to rule.
- 2026-12-03 — [SP-262] (S3a) ✅ closed (user, 2026-12-03: *"Verify and close"*): the paginated reader (T-0775; a long work paginates in the background with a progress bar, the resize waits), the destination swipe (T-0778; Next / Previous Destination removed by the live pass's ruling — the destination list is its command), Edition History… and Literary Information… (T-0779) — H9 in part. ⚠️ CI not yet run at the close.
- 2026-12-03 — [SP-262] (S3a) 🟡 active and built (user, 2026-12-03: *"Implement SP-262"*): the paginated reader (T-0775), the destination swipe (T-0778), Edition History… and Literary Information… (T-0779); ⏳ the live passes.
- 2026-12-03 — [SP-262] Q1–Q13 ruled as recommended (user, 2026-12-03: *"As recommended"*): S3 splits — S3a = SP-262, S3b planned after it.
- 2026-12-03 — S3 planned as [SP-262] (user, 2026-12-03: *"Plan S3.  Include the two finger swipe (T-0778) and paginated reader (T-0775)."*): H8, H9 plus [T-0775] and [T-0778] from S2's live pass; Q1–Q13 to rule (Q1 recommends S3a / S3b).
- 2026-12-03 — [SP-261] (S2) ✅ closed (user, 2026-12-03: *"Yes, verify and close"*): the Hall surface (H3–H7), plus edition numbers (T-0776) and duplicate editions (T-0777) from the live pass; I-0391, I-0392 found and fixed in it. ⚠️ CI not yet run at the close.
- 2026-12-03 — [SP-261] (S2) 🟡 active and built (user, 2026-12-03: *"committed and pushed.  Implement SP-261."*); ⏳ the live passes.
- 2026-12-03 — [SP-260] (S1) ✅ closed (user, 2026-12-03: *"When the CI is green, mark the Tasks as verified and the Sprint as closed."*): the core of H1–H4 — the Bibliography World, `edition`, Tell/list/get, pen-name IDs, the Swift bindings. CI green.
- 2026-12-03 — S2 planned as [SP-261] (user, 2026-12-03: *"Then Plan S2"*); Q1–Q10 to rule.
- 2026-12-02 — 🟡 **ACTIVE** (user, 2026-12-02: *"As recommended, plan S1"*): Q1–Q6 ruled as recommended (five Sprints; the same Hall on iPad and iPhone; no visionOS; Tell in the Keep and the manuscript; the Weave seeded by the shown pen name's editions; an edition's text is the manuscript as the writer sees it). S1 planned as [SP-260].
- 2026-12-02 — 🔵 **Draft** (user, 2026-12-02: *"As recommended"*): the Stage 0 inventory's Q1–Q11 ruled; criteria H1–H14 written; Q1–Q6
  to rule before activation.
- 2026-12-02 — Stage 0 inventory written (user, 2026-12-02: *"Start the inventory"*).
- 2026-11-28 — 🔵 Proposed (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*).

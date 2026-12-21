---
sprint: SP-299
epic: EP-065
status: Planning
platform: Apple + ScriviCore
created: 2026-12-21
---

# SP-299 — `[Apple]` [EP-065] S5: the Palimpsest — a whole work at any revision, read-only

**Status:** 🔵 **PLANNING** — created 2026-12-21 (user, 2026-12-21: *"Plan S5"*); Q1–Q12 to rule.

**Epic:** [EP-065] → [`../../Epics/Epic-EP-065.md`](../../Epics/Epic-EP-065.md) · TR7 · AC-T13, AC-T14, AC-T20 · spec §6.5 ·
Interaction Specifications (Palimpsest) · Epic ruling Q9.
**Tasks:** [T-0917] the work at an event, and its revisions · [T-0918] the Palimpsest reader · [T-0919] revisions, branches
and comparison · [T-0920] sessions and opening from the Trunk.

## Goal

From the Trunk, open any work — a Folio, a passage set aside, a search occurrence — and read the **whole work as it stood at
that revision**, move to earlier and later revisions and other branches, find within it, set two revisions side by side,
and come back to the same place later. Nothing in it can be edited, and nothing it does changes the work or its branch.

## What reading the code found (2026-12-21, `main` at `3adb5b52`)

1. **The text at an event exists.** `scrivi_history_text_at(root, eventID, "")` ([SP-292], `scrivi.h:1469`) returns every
   scene's text as of an event, from the whole history (archive included), without opening it. `scrivi_history_walk`
   (`:1465`) pages through every event with `parentID`, `timestamp`, `sessionID`, `sceneID`, `kind`.
2. **The ORDER of scenes at an event is not recorded.** The history keeps scene texts and four structural kinds — `rangeCut`,
   `rangePaste`, `rangeRelabel`, `sceneDelete` — but not a scene's creation, a navigator move, or a chapter's title. So the
   exact manuscript order at an old revision **cannot be rebuilt in general**; only scenes still in the manuscript have a
   known place (today's).
3. **The reader exists.** The Hall's `PagedReader` (`HallView.swift:1043`ff, [SP-262]) pages one Markdown text with the
   work's typography (`EditionReaderText.attributed`, `ManuscriptTypography`); the Arcade's Reader ([SP-271],
   `ArcadeReaderView.swift`) adds Find, text size, a page label, one window per work on the Mac and full screen on iOS.
4. **There is no History comparison on Apple** to reuse (the spec: "where available") — nothing in `Inkwyn/Views` compares
   two revisions.
5. **Search already carries revisions.** A `TrunkResult` occurrence has its `eventID` and byte range; `Occurrences` lists its
   `branches`. A Trunk entry's provenance has its `eventID`.
6. **Opening a Trunk object does nothing today** — no double-click; the Fragment / Gathering menu has no Open.
7. **Mosaics do not exist yet** (S6), so the spec's "add to a Mosaic" from the Palimpsest has nowhere to go.

## Questions — recommendations

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The work at an event (finding 2).** | A core read `scrivi_trunk_work_at(projectRoot, eventID)` → the work as ONE Markdown text plus a map: scenes **still in the manuscript, in today's order, under today's chapter titles**, each with its text as of the event (a scene with no text yet at the event is left out); then the scenes the event had that the manuscript **no longer has**, under one honest heading *"No longer in the manuscript"*, in the order the history first wrote them. Map: `{scenes:[{sceneID, chapterID?, startUtf8, lengthUtf8, current: bool}]}`. **Alternative:** rebuild the order by undoing the recorded structural edits back to the event — exact for cuts and pastes only, wrong for moves and creations, much more code. |
| **Q2** | **Which works.** | Any work whose package can be reached: set aside (a Folio) or in the Keep. Its history is read, never opened or changed. A work that cannot be reached (deleted, moved, its drive away) says so — *"This work cannot be read now"* — and shows nothing invented (spec). |
| **Q3** | **The reader.** | The Hall's `PagedReader` with the work's manuscript typography, as a new `PalimpsestView`: on the Mac one window per work; on iPad and iPhone full screen, one at a time (as the Arcade's Q11). Header: the work, the revision's date and time, its branch when not the current one. Find… as the Arcade Reader's. |
| **Q4** | **Revisions to move through.** | **By writing session**, not by keystroke: a core read `scrivi_trunk_revisions(projectRoot)` → `{sessions:[{sessionID, firstAt, lastAt, lastEventID, branch}], current}` from the walk. **Earlier** / **Later** step to the previous / next session's last event on the same branch; a **Revisions** menu lists every session by date. |
| **Q5** | **Branches (no checkout).** | `scrivi_trunk_revisions` also returns `branches:[{tipEventID, lastAt, sessions}]` — every branch's last event (an event with no children), the current one marked. Choosing one reads its tip. The work's own current branch is never changed (`scrivi_history_select_branch` is never called). |
| **Q6** | **Comparison (finding 4).** | **Compare With…** opens a second revision beside the first — two `PalimpsestView`s side by side in one window on the Mac and iPad, a switch between them on iPhone — scrolled to the same scene. **No change marks** this Sprint. **Alternative:** word-level change marks between the two — a diff in the core and highlighting; its own Task. |
| **Q7** | **Opening (finding 6).** | Double-click / tap (and **Open in Palimpsest** on the menu): a Fragment or Gathering → its work at its `eventID`, at its passage, the passage marked; a search occurrence → its work at that occurrence's `eventID`, at it; a Folio → its latest revision, at the start. **Return to the Start** goes back to where it opened. A retained discovery likewise. |
| **Q8** | **Sessions (AC-T14).** | Device-local, per work: `{eventID, position (a character offset), opened-from}` in UserDefaults (as the Arcade's reading positions). Opening a work again resumes its session unless opened at a passage. Closing returns to the Trunk exactly as it was (its state is untouched while the Palimpsest is open). |
| **Q9** | **No editing (AC-T20).** | Read-only text; no edit, format or structure command is enabled in it; Set Aside / Send a Copy are not offered there. |
| **Q10** | **Add to a Mosaic (finding 7).** | **Deferred to S6** (Mosaics), which adds it to the Palimpsest. |
| **Q11** | **What is measured.** | `trunk_work_at` and `trunk_revisions` on a copy of the Dumas history (Release): if `work_at` passes ~1 s, it is read off the main thread with a progress view (it already must be) and the measurement decides whether a cache is needed — no cache unless it does. |
| **Q12** | **Tests and the live pass.** | Core: `work_at` — today's order, a later scene left out, a deleted scene under "No longer in the manuscript", an older text, a branch's text; `revisions` — sessions in order, two branches, the current marked; unreachable → error. Interop: open from an entry, Earlier / Later, a branch, the session restored, nothing written to the work. Live pass on the **Mac, iPad and iPhone** on a **copy** of dumas-prose-timelines-history (I-0150). |

## Endpoints (additive, R1)

- `scrivi_trunk_work_at(projectRootPath, eventID)` → `{text, scenes:[{sceneID, chapterID?, startUtf8, lengthUtf8, current}], at, branchTip?}` (Q1).
- `scrivi_trunk_revisions(projectRootPath)` → `{sessions:[…], branches:[…], current}` (Q4, Q5).

## Acceptance criteria

- [ ] **AC1 — The whole work at a revision (Q1, Q2, AC-T13).** Every scene's text as of that event, in today's order; scenes
      since removed under *"No longer in the manuscript"*; an unreachable work says so.
- [ ] **AC2 — Reading (Q3).** Paged, the work's typography, Find…, the revision and branch shown.
- [ ] **AC3 — Revisions and branches (Q4, Q5).** Earlier / Later by session, the Revisions menu, the Branches menu; the work's
      current branch unchanged.
- [ ] **AC4 — Compare With… (Q6).** Two revisions side by side (Mac, iPad), switchable (iPhone).
- [ ] **AC5 — Opening and returning (Q7, Q8, AC-T14).** From an entry, an occurrence, a Folio; Return to the Start; the
      session resumed after quitting; the Trunk as it was on closing.
- [ ] **AC6 — No editing (Q9, AC-T20).**
- [ ] **AC7 — Tests and passes (Q11, Q12).** Core and interop tests pass; measured on Dumas; the live pass on the Mac, iPad and
      iPhone; CI green.

## Build order

1. T-0917 — `trunk_work_at` and `trunk_revisions`, with tests; measured on Dumas.
2. T-0918 — bindings, `PalimpsestView` on the paged reader, Find…, the header.
3. T-0919 — Earlier / Later, Revisions, Branches, Compare With….
4. T-0920 — opening from the Trunk, Return to the Start, sessions.
5. Live pass.

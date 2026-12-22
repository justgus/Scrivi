---
sprint: SP-299
epic: EP-065
status: Closed
platform: Apple + ScriviCore
created: 2026-12-21
---

# SP-299 — `[Apple]` [EP-065] S5: the Palimpsest — a whole work at any revision, read-only

**Status:** ✅ **CLOSED** 2026-12-21 (user, 2026-12-21: *"Pushed, close on green"*); live pass steps 1–8 ✅ (user, 2026-12-21: *"Pushed.  Live Pass Steps 1-8 all pass, close"*); findings 1 and 2 ✅ Verified; CI green at `d41d67dc`: Scrivi Apple CI (run 50914724785), Scrivi Linux App CI (run 50914724853), ScriviCore CI (run 50914724715). Activated 2026-12-21 (user, 2026-12-21: *"Activate and implement"*) — created 2026-12-21 (user, 2026-12-21: *"Plan S5"*); Q1–Q12 ✅ ruled as recommended (user, 2026-12-21: *"As recommended"*) (Q1 = today's order; Q6 = side by side, no change marks).

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · TR7 · AC-T13, AC-T14, AC-T20 · spec §6.5 ·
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

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-21: *"As recommended"*)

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

- [x] **AC1 — The whole work at a revision (Q1, Q2, AC-T13).** Every scene's text as of that event, in today's order; scenes
      since removed under *"No longer in the manuscript"*; an unreachable work says so.
- [x] **AC2 — Reading (Q3).** Paged, the work's typography, Find…, the revision and branch shown.
- [x] **AC3 — Revisions and branches (Q4, Q5).** Earlier / Later by session, the Revisions menu, the Branches menu; the work's
      current branch unchanged.
- [x] **AC4 — Compare With… (Q6).** Two revisions side by side (Mac, iPad), switchable (iPhone).
- [x] **AC5 — Opening and returning (Q7, Q8, AC-T14).** From an entry, an occurrence, a Folio; Return to the Start; the
      session resumed after quitting; the Trunk as it was on closing.
- [x] **AC6 — No editing (Q9, AC-T20).**
- [x] **AC7 — Tests and passes (Q11, Q12).** Core and interop tests pass; measured on Dumas; the live pass on the Mac, iPad and
      iPhone; CI green.

## Implementation — 2026-12-21 (✅ T-0917–T-0920 Verified)

**Core (T-0917)** — `scrivi_c_api.cpp`, after `scrivi_trunk_discover`; documented in `scrivi.h`:
- `scrivi_trunk_work_at(projectRootPath, eventID)` → `{text, scenes:[{sceneID, chapterID?, startUtf8, lengthUtf8, current}], at}`.
  Today's order and chapter titles (an untitled chapter is *"Chapter N"*), each scene's text at the event, `* * *` between scenes;
  scenes the manuscript no longer has under *"No longer in the manuscript"*, in the order the history first wrote them (Q1).
- `scrivi_trunk_revisions(projectRootPath, {through?})` → `{sessions:[{sessionID, firstEventID, lastEventID, firstAt, lastAt}],
  tip, current, branches:[{tipEventID, lastAt, current?}]}` — the sessions along the branch through `through` (else the work's
  current event) to its tip; every branch's tip, newest first (Q4, Q5). Never opens, selects or writes anything.
- ⚠️ **Two things the interop test found, fixed in the core:**
  1. **The root event.** A passage taken before the work's first recorded edit names `evt_root`; both reads now accept it.
  2. **Scenes the history never wrote.** A scene not edited since the history began has no text in the history, so it was left
     out of every revision. It is now read from disk: unchanged since the history began, it is the same text.
     ⚠️ **Known limit** (marked `shortcut:` in the code): the history records no scene **creation**, so a scene created after a
     revision and never edited also shows in that revision. Fixing it needs a creation record in the history.
- `trunk_revisions` reads the history again when its files have changed (as search does), so a new session shows.

**Measured on a Dumas copy (Release, Q11):** `trunk_revisions` 341 ms the first time, 5 ms after (82 sessions, 458 branches);
`trunk_work_at` 53–55 ms (3.2 MB of text). No cache added.

**Apple (T-0918–T-0920)** — a new `Inkwyn/Views/PalimpsestView.swift` (added to all three app targets):
- `PalimpsestSession` reads off the main thread and lays the text out on the Hall's paged reader (`ReaderPager` / `PagerView`)
  with the work's own typography from its settings (read, never written). A passage is found on the page through the core's
  reading segments (`EditionReaderText.attributed(_ ReaderTextResult, _)`, split out of the existing function).
- Header: the revision's date and time, *"another branch"* when it is not the work's own; Find (the Arcade Reader's `find`).
- **Revisions** menu (⚠️ now a labelled bar — finding 1): Earlier, Later (by writing session), Return to the Start, Revisions (every session), Branches (every tip,
  the work's own marked), Compare With… (side by side on the Mac and iPad, a switch on iPhone, at the same scene).
- Opening (Q7): double-click / tap, and **Open in Palimpsest** on a Folio, Fragment or Gathering and on a search occurrence. An
  entry opens at its passage, marked; an occurrence at the words found; a Folio at its kept session, else the current revision.
  The Mac opens one window per work; iPad and iPhone full screen.
- Sessions (Q8): per work, on this device (`scrivi.trunk.palimpsest.v1`); a comparison's side is not kept.
- Read-only (Q9): no editing command exists in it.

**Tests:** core `[SP-299]` (today's order, a later scene, a deleted scene, an older text, a branch's text, sessions, two branches,
the root, the refusals); interop `palimpsest()` (open at an entry's passage, marked; the place mapped back to its scene; the
current revision; nothing written; the branch unmoved; the session kept). ⚠️ Earlier / Later, Branches and Compare With… are
covered by the core's session and branch tests, not by an interop test — the live pass covers them.

**Results:** core 1,064/1,064 (`[trunk]` 21/21, 1,386 assertions; the same on the Linux VM with GCC); Mac 491/491; iOS 41/41;
visionOS builds; the lint scripts clean; no warnings.

### The live pass — on the Mac, iPad and iPhone, on a **copy** of dumas-prose-timelines-history (I-0150)

Setup: the Dumas copy in the Keep, with a few passages sent to the Trunk from different chapters (Send a Copy is enough).

1. **Open an entry.** Double-click (tap) a passage's card in the Trunk. The Spyglass opens (a window on the Mac, full screen on
   iPad and iPhone) at that passage, marked in yellow, the whole work around it. The header gives the revision's date and time.
2. **Open from the menu, a Folio and a search.** *See It in the Spyglass* on a Gathering's menu opens at it. Search a word, choose
   the work, and *See It in the Spyglass* on an occurrence opens at the words found. Set the work aside and open its Folio (*Look Back Through the Spyglass*): the
   Spyglass opens where you last were in that work.
3. **Earlier and Later.** Earlier, in the bar above the page, steps back one writing session (the date in the header changes, the text with it);
   Later steps forward; each is disabled at the end. Revisions lists every session; choosing one reads it.
4. **Branches.** Branches lists every branch's last revision, the work's own marked. Choose another: the header says
   *"another branch"*. Then open the work in the Keep: it is still on its own branch, and its text unchanged.
5. **Compare With….** Compare With… and an older session: the two revisions side by side on the Mac and iPad, at the
   same scene; a *This revision / Compared* switch on iPhone. Close the comparison.
6. **Find and Return to the Start.** Find a word: the page goes to it, selected. Return to the Start goes back to the
   passage it opened at, marked.
7. **Read-only, and coming back.** Nothing can be typed or changed in it. Close it: the Trunk is as it was. Quit Inkwyn, reopen,
   and open the Folio again: it resumes at the same revision and page.

8. **The bar (finding 1).** Above the page, on the Mac and iPad: Earlier, Later, Revisions, Branches, Compare With… and Return to
   the Start, each with its name. Narrow the Mac window, and on iPhone: Earlier, Later and one Revisions menu holding the rest.

### Live pass findings

1. ✅ **The commands were hard to notice** (user, 2026-12-21: *"can we make the toolbar a little more obvious (it took me forever
   just to notice that it was there)? Especially when we have the screen real estate to do so?"*). All of them were inside one
   unlabelled toolbar icon. **Fix:** `PalimpsestView.commandBar` — a bar above the page, every command a labelled button; where
   they do not all fit, Earlier and Later stay out and the rest fold into one named Revisions menu. Step 8. Mac 491/491, iOS 41/41,
   visionOS builds, lint clean, no warnings.
2. ✅ **"Palimpsest" is not a name for writers** (user, 2026-12-21: *"the writer may not know what that is and the connotation would
   be that I am all 'hoidy toidy'"*). ✅ **Ruled: "The Spyglass"** (user, 2026-12-21). Outside: *Look Back Through the Spyglass*
   (a Folio), *See It in the Spyglass* (a passage, Gathering or search occurrence), the Mac window's subtitle *Spyglass*.
   ⚠️ Inside — code, docs, the spec — it stays the Palimpsest. ⛔ Never show "Palimpsest" to the writer.

### CI on `ec2af79c` — ⚠️ one job red; fixed, green at `d41d67dc`

Apple CI (50908363888) and Linux App CI (50908363718) ✅. ScriviCore CI (50908363731) ❌: *ubuntu-latest (sanitizers)*, 1 of 1,069.
**The test leaked, not the code:** `[SP-299] the work at an event` passed all 85 assertions but never freed the two refusals'
envelopes (598 bytes; LeakSanitizer, which the Mac does not have). Fixed in `TrunkSearchTests.cpp`; the close waited for a green push.

**On `d41d67dc` all is green.** ScriviCore CI took three attempts: GitHub had no macOS arm64 runner for *macos-latest (sanitizers)*
twice (cancelled after 15 minutes, no step run); it ran and passed on the third.

## Build order

1. T-0917 — `trunk_work_at` and `trunk_revisions`, with tests; measured on Dumas.
2. T-0918 — bindings, `PalimpsestView` on the paged reader, Find…, the header.
3. T-0919 — Earlier / Later, Revisions, Branches, Compare With….
4. T-0920 — opening from the Trunk, Return to the Start, sessions.
5. Live pass.

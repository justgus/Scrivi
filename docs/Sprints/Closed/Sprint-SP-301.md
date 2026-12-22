---
sprint: SP-301
epic: EP-065
status: Closed
platform: Apple + ScriviCore
created: 2026-12-21
---

# SP-301 — `[Apple]` [EP-065] S7: passages that follow their work, and World objects in Mosaics

**Status:** ✅ **CLOSED** 2026-12-21 (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*); live pass steps 1–9 ✅ on the Mac, iPad and iPhone; CI green at `4d4977da`: Scrivi Apple CI (run 50954059616), Scrivi Linux App CI (run 50954059831), ScriviCore CI (run 50954059568, attempt 2: the first had both Mac jobs cancelled before a step ran). Activated 2026-12-21 (user, 2026-12-21: *"Activate and implement"*) — created 2026-12-21 (user, 2026-12-21: *"Plan S7"*); Q1–Q12 ✅ ruled as recommended (user, 2026-12-21: *"As recommended."*) (Q2 = the passage's own branch; Q7 = objects tied to a scene; Q9 = never in the order).

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · TR8 · AC-T16, AC-T19 (AC-T18, AC-T20 kept) ·
spec §6.6 · Epic rulings Q11 (O-10), Q13 (C-02).
**Tasks:** [T-0926] following a passage, and the two new acts · [T-0927] Follow, Review and Adopt · [T-0928] World-object tiles ·
[T-0929] profiling with a representative World.

## Goal

A passage in a Mosaic stays exactly as it was chosen, unless the writer asks it to follow its work. A following passage says when
the work has a newer wording, shows both, and changes only when she adopts it. And a Mosaic can hold the characters, places and
other World objects a story is about: a tile that points to the object, never a copy of it.

## What reading the code found (2026-12-21, `main` at `21998c57`)

1. **Pinned is what exists.** A passage tile has its own `text` and its `provenance` (project, event, scene, offset, length;
   `scenes` for several). Historical, the spec's default, needs nothing new.
2. **The tracing exists.** `trunk/Replay` follows every written byte through each later edit of its scene, on every branch, for the
   search index. Following one span along one line of events is a small use of the same diffs. Matching text by search is not
   needed, except where a scene was rewritten whole (finding 3).
3. **Where it stops.** A structural act (split, merge, cut across scenes) rewrites its scenes whole (`sceneTexts`), so a trace
   starts over there. Text cut and pasted elsewhere is a new passage to the history.
4. **A Set Aside passage has nothing to follow:** setting it aside is the edit that removed it from its work.
5. **"The newest event" needs a branch.** The Epic's Q11 says the work's newest; the spec says *"no silent switch to current
   branch"*. Q2 settles it.
6. **World objects are already gathered.** `scrivi_trunk_work_profile` gives each work's tied objects (ID, kind, name, World,
   scenes), and the Trunk's criteria picker lists them. `scrivi_open_object` reads one through a project that uses its World.
   ⚠️ There is no way to read a World with no project at hand, so a tile must remember a work through which to read it.
7. **The detail sheet edits** (`ObjectDetailSheet`) and expects an open project. A Mosaic needs a read-only look (Q8).
8. **Acts and History need no change.** Two new ops and one new tile kind; every earlier state stays readable.

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-21: *"As recommended."*)

| Q | Subject | Recommendation |
|---|---|---|
| **Q1** | **Pinned or following.** | A passage tile is pinned, as now. **Follow Its Work** on the tile's menu turns following on, **Stop Following** turns it off; each is one act in the Mosaic's History. A following tile keeps its pinned text and shows a small *Following* mark. |
| **Q2** | **Which revision it follows (finding 5).** | The branch the passage is on. If the work is now on that branch, its current state; if not, the newest state of the passage's own branch, and the tile says *another branch*. It never moves to a branch the passage was not on. |
| **Q3** | **What counts as the same passage (O-10).** | The span is traced through each edit: words changed or added inside it belong to it; words added just before or after do not. Where a scene was rewritten whole (split, merge), the pinned words are looked for in the rewritten scenes: found exactly once, the trace goes on; otherwise it is *unresolved* (Q5). |
| **Q4** | **When it looks, and what it shows.** | When the Mosaic opens, and when the app returns to it; in the background, one read per work. If the words differ, the tile says *Newer revision*. Its own words do not change. Looking is never recorded. |
| **Q5** | **When it cannot tell.** | The tile keeps its pinned words and says which: *No longer in the work* · *Could not be traced* · *Work not available*. It goes on following, so it recovers by itself if the work comes back or an edit is undone. |
| **Q6** | **Review and Adopt.** | **Review…** on the tile's menu or its mark: the pinned words and the newer ones side by side (one above the other on iPhone), with their dates, no change marks, as the Spyglass's Compare. **Adopt** makes the newer words the tile's, with their new provenance: one act, so Undo and Earlier States keep the old ones. **Keep Mine** closes, and that revision is not signalled again (one act). **See It in the Spyglass** opens either. |
| **Q7** | **Adding World objects.** | **Add World Object…** in the Mosaic's bar: the criteria picker's list (every object tied to a scene of a work the Trunk holds or a Mosaic uses), filtered by name, grouped by kind. ⚠️ A World object tied to no scene is not offered in this Sprint. |
| **Q8** | **A World object's tile.** | Its kind's symbol, name and kind; a plainly different shape from a passage and a note. Only the reference is kept: object ID, kind, World ID, the last known name, and the work it is read through. Double-click (or **Look**): its picture and written details, read then, read-only. A renamed object shows its new name; one that cannot be reached keeps the last known name and says *Not available*. |
| **Q9** | **What else it can do.** | It is moved, connected, named in connections and removed like any tile. ⛔ It cannot be placed in the narrative order: the order is of literary text (S8 makes scenes of it). A connection to it says nothing to the World: no World edge is made or changed. No relationships are drawn from the World (Epic Q13). |
| **Q10** | **Works as tiles.** | A work's tile already names the work and always means it as it is now. No following mark: nothing to add. |
| **Q11** | **Profiling (C-02).** | A Mosaic of 200 tiles with 100 World objects from a copy of the Dumas Worlds, and 50 following passages: opening, panning, one look, and the whole newer-revision check, in Release and Debug. Targets: panning as smooth as SP-300's; the check never holds up the surface. If a target is missed, that part is deferred openly, as C-02 allows. |
| **Q12** | **Tests, size and live pass.** | Core tests for the trace (typing inside, before, after; deletion; split; merge; undo; two branches; several scenes), for both acts and for the new kind; interop tests for the menus' models. One Sprint of four tasks. Live pass on the Mac, iPad and iPhone, on a **copy** of the Dumas history (I-0150). |

**Not in this Sprint:** Begin a Story (S8); a World's relationships drawn or followed (Epic Q13); World objects tied to no scene
(Q7); any editing of a World object or of a passage's words (AC-T20); Linux (its own Epic).

## Endpoints (additive, R1)

- `scrivi_trunk_follow(projectRoot, passagesJSON {passages:[provenance…]})` → {passages:[{state: same | newer | gone | unresolved,
  otherBranch?, text?, provenance?, at?}…]}, in the order asked; one read of the history for all of a work's passages.
- `scrivi_mosaic_apply`: a tile kind `object` {objectID, objectKind, displayName, worldID, projectID}; op `follow` {id, on, seen?
  (the event of a revision kept away, Q6)}; op `adopt` {id, text, provenance}. `order` refuses an `object` tile (Q9).
- ⚠️ The object kinds are the core's (`kAllStorableKinds`, `objectKindIsWorldScoped()`), never listed again.

## Acceptance criteria

- [x] **AC1 — Pinned by default (Q1, AC-T19).** An existing Mosaic opens unchanged; no tile's words change unless adopted.
- [x] **AC2 — Following (Q2–Q4, AC-T19).** A change inside a followed passage is signalled; one outside it is not; never a silent
      change of branch.
- [x] **AC3 — Unresolved (Q5, AC-T19).** Removed, untraceable and unavailable are each said, with the pinned words kept.
- [x] **AC4 — Review and Adopt (Q6, AC-T18, AC-T19).** Both wordings shown; adopting is one act; every earlier state still shows the
      words it had.
- [x] **AC5 — World objects (Q7–Q9, AC-T16).** Added by reference, details read on demand, connected freely; no World changed;
      never in the order.
- [x] **AC6 — No prose editing (AC-T20), and accessible.** No command edits a passage; following, newer, unresolved and World
      tiles are spoken, and every command is on a menu.
- [x] **AC7 — Measured (Q11, C-02).** The figures recorded; anything deferred is said.
- [x] **AC8 — Tests and passes (Q12).** Core and interop tests pass; the live pass on all three; CI green.

## Build order

1. T-0926 — the trace and `scrivi_trunk_follow`; the `object` kind, `follow` and `adopt`; core tests.
2. T-0927 — the marks, the check, Review…, Adopt, Keep Mine.
3. T-0928 — Add World Object…, the tile, the read-only look.
4. T-0929 — measure; then the live pass.

## What was built (2026-12-21) — ✅ Verified

- **T-0926:** `trunk/Follow` walks the history once for each end (the work's current event, or another branch's tip) and carries every
  asked passage through each edit of its scenes; `scrivi_trunk_follow`; the `object` tile kind and the acts `follow` and `adopt`
  (`trunk/Mosaic.cpp`). A split or merge is followed where the passage's words stand once in the scenes it rewrote.
- **T-0927:** `MosaicModel` (`standings`, `checkFollowed`, `mark`, `adopt`, `keepMine`); Follow Its Work, Stop Following and Review… on
  the tile's menu and by name on the selection's bar; `FollowReview`.
- **T-0928:** Add World Object… (`WorldObjectChooser`, sharing `WorldObjectList` with the Trunk's criteria), the tile, `WorldObjectLook`.
- **T-0929 (Q11), nothing deferred:** Release, a copy of the Dumas history and Worlds (134 objects, 100 tied to scenes): 50 passages
  checked in 75 ms; every object's name 3 ms; one object opened 0.2 ms; Add World Object…'s first list 1.2 s (behind a progress view), then
  4 ms. Debug on the Mac, 200 tiles (100 objects, 50 following): first layout 104 ms, pan frame 15–16 ms (SP-300's: 13–14).
- **Tests:** core 1,072 (5 new); the Trunk's 30 under sanitizers with GCC on the Linux VM; Mac 498 (3 new), run from a separate copy of
  the app because Inkwyn was open; iOS 41; visionOS builds; lint clean; no warnings.

### Where it differs from the plan, or needed a choice

1. A passage cut and pasted elsewhere, word for word and in one place only, is still found (the plan had it untraceable). Edited first
   and then moved by cut and paste, it cannot be traced.
2. Words written across a passage's edge, over some of it and some of its neighbour, count as its own.
3. *Keep Mine* applies to that wording; a later change to the passage is signalled again.
4. In a middling window the Mosaic's bar takes two rows, so that every command keeps its name. On iPhone, Add World Object… is in More.
5. ⚠️ A new sentence written just before a passage that begins with the same word can also be read as written inside it; it is taken as
   before it.

## Live pass — on a COPY of the Dumas history (I-0150), Mac, iPad, iPhone

1. ✅ Open a Mosaic made before this Sprint. Nothing in it has changed and no tile has a mark.
2. ✅ Copy a passage from the manuscript to the Trunk, add it to a Mosaic, select it, choose **Follow Its Work**. It says *Following*.
3. ✅ In the manuscript, change a word inside that passage, and add a sentence just after it. Back in the Mosaic it says *Newer revision*,
   its own words unchanged. **Review…** shows both, dated; the added sentence is not in the newer one.
4. ✅ **Keep Mine**: the mark goes. Change the passage again: it returns. **Adopt**: the tile has the new words. **Undo**: the old ones.
5. ✅ In Review, **See It in the Spyglass** under each side opens the work at that wording.
6. ✅ Delete the passage in the manuscript: *No longer in the work*, its words kept. Undo the deletion: it recovers.
7. ✅ **Add World Object…** (iPhone: in More): find a character and a place by name. Each tile shows its symbol, name and kind. Double-click
   one: its picture and details, nothing to edit.
8. ✅ Connect a character to a passage and name the connection. **Add to the Order** is not offered for the character.
9. ✅ Rename the character in its work; back in the Mosaic it has the new name. Move its World away: *Not available*, the name kept.

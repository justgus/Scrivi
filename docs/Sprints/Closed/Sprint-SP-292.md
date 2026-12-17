---
sprint: SP-292
epic: EP-062
status: Closed
platform: ScriviCore
created: 2026-12-16
---

# SP-292 — `[ScriviCore]` [EP-062] S1: the archived history — kept at eviction, purge and compaction; the walk from first to last; the measurements

**Status:** ✅ **CLOSED** 2026-12-16 (user, 2026-12-16: *"Verify and Close SP-292 once the CI is green."*) — CI green at `11b81b5f`: ScriviCore (run 49964884901), Linux App (run 49964884978); Apple CI did not run — the push changed nothing under `Inkwyn/` (its path filter). T-0891–T-0893 ✅ Verified → [`../../Tasks/Verified/Task-verified-0891.md`](../../Tasks/Verified/Task-verified-0891.md).
**Epic:** [EP-062] → [`../../Epics/Closed/Epic-EP-062.md`](../../Epics/Closed/Epic-EP-062.md) — S1 (Epic Q8): **AC1–AC4**, and AC6's core part.
The platforms' controls, the bindings and the live passes are S2.
**Carries:** [T-0891] the archive: nothing housekeeping drops is lost; Delete Permanently in the core · [T-0892] the walk and the
text at an event · [T-0893] the 100,000-event history and the measurements.
**Reference:** [`../../Scrivi_History_Load_Design_v0_1.md`](../../Scrivi_History_Load_Design_v0_1.md) §2 (compaction, the order on
disk), [`../../Scrivi_UndoRedo_History_and_Copy_Buffers_Design_v0_1.md`](../../Scrivi_UndoRedo_History_and_Copy_Buffers_Design_v0_1.md)
§5 (capacity, purge), §11 (the performance envelope).
**Size:** M — core only: one store change, two additive read endpoints, one additive write endpoint, a measurement pass.

## What reading the code found (2026-12-16, `main` at `0079eeb8`)

1. **Three paths drop events, all through `HistoryService::eraseSubtree`** (`HistoryService.cpp:1154`): capacity eviction
   (`evictToCapacity`, `:1169`, which also erases the old root), a writer's purge (`purgeBranch`, `:847`), and **replay** of the
   log's own `ctl:evict` / `ctl:purge` records (`applyLoadedEviction`, `:1345`). A fourth, `pruneInconsistentNodes` (`:1411`),
   drops a subtree whose text disagrees with disk at open ([I-0110]).
2. **A dropped event stays on disk until the next compaction** — it is still in the active segment — and then leaves:
   `compact` (`HistoryStore.cpp:679`) writes only the live tree to `log-(N+1).jsonl`, and `resolveActiveSegment` (`:641`) removes
   the old segment at the next open. So the archive has a natural moment: **at compaction, before the new segment is written.**
3. **Open reads only the active segment** (`resolveActiveSegment`). Files in `history/archive/` are never read by an open,
   so AC3 holds by construction; the measurement confirms it.
4. **The compacted segment's floors are FOLDED** (step 2 writes `floorTexts()`, which eviction has advanced), and its promoted root
   has no parent (`ctl:root`). To reach the first word, the archive must keep each scene's floor **as it first entered history**
   and the evicted root chain with its parents.
5. **A log not yet compacted still holds what it dropped.** Replay throws those events away today; if replay's drops are kept
   (Q2), an existing project's FIRST compaction under this Sprint archives them — so some history from before this Epic is
   recovered, wherever the log was not yet compacted. (EP-062 AC4 said it stays gone; it partly doesn't. ✅ No promise either way.)
6. **The generator already takes a count:** `scrivi_make_test_history <src> <dest> <appSupport> [events] [sessions]`
   (`ScriviCore/tools/scrivi_make_test_history.cpp:8`). 100,000 is an argument, not new code.
7. **`scrivi_history_purge_branch` is called by both platforms** (`StaleBranchesSheet.swift`, Linux `EditorShell.cpp:3836`). Once it
   archives (EP-062 Q3), both platforms archive with no change of theirs; their wording ("Purge") is S2's.

## Questions — ✅ Q1–Q8 as recommended (user, 2026-12-16: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What an archive file holds.** (a) Only what was dropped: the dropped events with their original payloads, plus each scene's floor as it first entered history (the first time it is archived) and a `ctl:archived` record naming the live root those events lead to. (b) The whole old segment renamed into `history/archive/`: no new writer, but every archive file repeats the live tree of its day (~11.7 MB per compaction on the 25,000-event history). | **(a).** The disk grows by what was dropped, not by the live tree again at every compaction. |
| **Q2** | **Where dropped events wait for the compaction.** | **In memory, in a pending list every drop adds to** (eviction, purge, replay of `ctl:evict`/`ctl:purge`). Nothing new on disk: the active segment still holds them until the compaction, so a crash loses nothing and the next open's replay collects them again. ⚠️ A long session at capacity holds every evicted event here until it closes; typing events are small (≈0.2% of dumas's bytes). |
| **Q3** | **The file's name and its order on disk.** | **`arch-NNNNNN.jsonl` after the segment it drains** (`log-000007` → `arch-000007`), written atomically **before** the new segment (load design §2.2 gains a step 0). A crash before `state.json` moves repeats the compaction and writes the same file with the same events; never appended to afterwards (EP-062 Q4). |
| **Q4** | **Events dropped as inconsistent with disk** (`pruneInconsistentNodes`, [I-0110]). | **Archive them, marked `reason: "inconsistent"`.** They are edits the writer made that disk never kept; the walk shows them, marked. |
| **Q5** | **Delete Permanently, in the core** (EP-062 Q3). | **An additive `scrivi_history_delete_branch(projectRoot, branchRootEventID)`**: today's purge, writing `ctl:purge` with `permanent: true`, which replay does not add to the pending list. `scrivi_history_purge_branch` archives from this Sprint on. Neither touches events already archived. |
| **Q6** | **The walk's shape** (EP-062 AC2). | **`scrivi_history_walk(projectRoot, {afterEventID?, limit?})`** → `{events:[{eventID, parentID, timestamp, sessionID, sceneID, kind, archived, reason?}], next?}`: every event, archived and live, **parents before children**, from the earliest root; `limit` 500 by default. **`scrivi_history_text_at(projectRoot, eventID, sceneID?)`** → `{texts:{sceneID: text}}` as of that event. Built on demand by replaying the archive files and the live segment into a separate tree **with no eviction or purge applied** (the same replay code), kept until the archive or the log changes. |
| **Q7** | **What AC3's measurement is.** | On the generated **100,000-event** history and **dumas-prose-timelines-history** (25,000), each before this Sprint and after: `scrivi_history_open`'s time, the process's peak memory (`/usr/bin/time -l` on a small `scrivi_*` driver), `log-*.jsonl` and `archive/` bytes, and the first walk's time. **Pass:** open time and memory equal to before's (within 10%); the archive's size and the walk's time are recorded, not judged. |
| **Q8** | **Tests.** | Catch2: eviction, purge and replay each archive what they drop; Delete Permanently does not; a crash after each of the four steps on disk opens to the same tree and archives nothing twice; an old-shape log archives on its first compaction (finding 5); the walk visits every event once, parents first, across several archive files; `text_at` on an archived event equals the text the live tree gave when it was recorded; open never reads `archive/`. A Linux smoke over the three endpoints (bound in S2; the smoke calls the core directly). |

## Endpoints (additive, R1)

- `scrivi_history_walk(projectRootPath, optionsJSON)` (Q6).
- `scrivi_history_text_at(projectRootPath, eventID, sceneID)` (Q6).
- `scrivi_history_delete_branch(projectRootPath, branchRootEventID)` (Q5).
- `scrivi_history_purge_branch` — unchanged in shape; it archives (EP-062 Q3).

## Acceptance criteria

- [x] **AC1** — [T-0891] eviction, purge, replay's drops and inconsistent subtrees reach `history/archive/` at compaction (Q1–Q4);
      Delete Permanently does not (Q5); undo/redo and the live tree unchanged (the existing history tests pass untouched).
- [x] **AC2** — [T-0892] the walk and `text_at` as Q6, over archived and live events (EP-062 AC2's core part).
- [x] **AC3** — [T-0893] the measurements as Q7, recorded in this file; open time and memory pass (EP-062 AC3).
- [x] **AC4** — the tests as Q8; ctest green; ScriviCore CI green.

## Implementation (2026-12-16)

### 🟠 T-0891, T-0892 Implemented - Not Verified (AC1, AC2, AC4)
- **The archive** (`HistoryService.cpp`, `HistoryStore.cpp`): `eraseSubtree(id, reason)` keeps each dropped node; the new
  `promoteRoot` (eviction and its replay) keeps each scene's floor from before its first fold and the **link** from the promoted
  root to the root it replaced. ⚠️ Found while building it: `evictToCapacity` resets the promoted root's `parentID`, so without
  the link the archived chain would end at every compaction and never reach the first word. `HistoryStore::writeArchive` writes
  `archive/arch-<segment>.jsonl` (links, floors, events with `archivedReason`, `ctl:archived`) before the new segment.
- **Purge records say why** (`reason`: `evicted`, `purged`, `inconsistent`; `permanent: true` for Delete Permanently), and
  replay reads them; a purge record from before EP-062 archives as `purged`.
- **`scrivi_history_delete_branch`** (new); **`scrivi_history_purge_branch`** archives.
- **The walk** (`HistoryStore::loadWhole`, `scrivi_history_walk`, `scrivi_history_text_at`): every archive file, then the active
  segment; nothing evicted or purged except permanent deletes; the active segment's own drops already reported `archived`.
  `HistoryService::textsAt` is the head-cache walk for any node (`rebuildHeadCache` uses it).
- **Found by the measurement, fixed:** every archive file repeated the full floor of each scene it folded — **50 MB of archive
  after 36,000 generated events**, nearly all floors. A scene's floor is now archived once (`state.json` `archivedFloorScenes`);
  a compaction repeated after a crash rewrites them all, since it replaces the file that held them (the crash test caught that).
- The load design's §2.2 gains step 0 (the archive), and §2.1 no longer says dropped nodes "are gone".
- **Tests:** `[SP-292]` ×8 in `tests/integration/HistoryCApiTests.cpp` — eviction archived and the first words read back; purge
  archived, delete gone (before and after compaction); a repeated compaction archives nothing twice; an old log's drops archived at
  its first compaction; an inconsistent edit archived, marked; open never reads the archive; unknown events refused; floors once.
  Two mutations (links dropped; nodes not kept), each caught. ctest **1033/1034**: the one is `Bibliography: a readable work is
  admitted` under `ctest --parallel 8` only, which sees another endpoint's `inkwyn-scratch-` folder (`scrivi_c_api.cpp:4365`)
  mid-run; it passes alone and touches no history code.
- New tool `ScriviCore/tools/scrivi_history_probe.cpp`, built by CMake like the other tools.

### T-0893 — the measurements (AC3), Debug build, local disk, `scrivi_history_probe`
| History | | Log | Archive | `scrivi_history_open` | Peak memory | Walk (all) |
|---|---|---|---|---|---|---|
| dumas-prose-timelines-history (25,000 generated, grown since) | before | 36.5 MB | — | 0.69 s | 246 MB | — |
| | after | 36.5 MB | — (not compacted: under Q1's threshold) | 0.70 s | 246 MB | 0.72 s, 20,032 events (35 archived) |
| generated 100,000 events, 480 sessions | before | 14.9 MB | — | 0.33 s | 198 MB | — |
| | after | 14.9 MB (the same bytes) | **70 MB**, 99 files, 87,728 events | 0.33 s | 198 MB | **2.5 s**, 107,729 events; peak **649 MB** |
- Each open: three runs on a fresh copy, median. Memory: the process's peak (`getrusage`) after the open.
- ✅ **AC3's pass (Q7): open time and memory unchanged** on both histories (within 2%); the live segment is byte-identical.
  Generating the 100,000 events took 249 s against 243 s.
- 📏 **Recorded, not judged (Q7):** the archive keeps what was thrown away, ~800 bytes per event (the generator's Replace Alls,
  pastes and barriers, as the live log's). ⚠️ **The walk holds the whole history in memory: 649 MB peak** for 107,729 events.
  Fine for the core's tests; the Trunk ([EP-065]) reading it on a phone may want the walk streamed. Not changed here.

## Not in this Sprint

- The Swift and `ScriviBridge` bindings, the controls' wording, Delete Permanently on the sheet / dialog, the archive's size in
  Project Settings, the live passes (S2).
- The full-text index, the Palimpsest (the Trunk, [EP-065]).

## Build order

1. [T-0893]'s "before" figures first, on `main`, so the comparison is honest.
2. [T-0891] the pending list, the archive file at compaction, `delete_branch`.
3. [T-0892] the walk and `text_at`.
4. [T-0893]'s "after" figures, then the record.

*Last Updated: 2026-12-16 (✅ Closed (user, 2026-12-16: *"Verify and Close SP-292 once the CI is green."*).)*

*Last Updated: 2026-12-16 (close authorized once CI is green (user, 2026-12-16: *"Verify and Close SP-292 once the CI is green."*).)*

*Last Updated: 2026-12-16 (built: T-0891–T-0893 🟠; AC3 measured, open time and memory unchanged.)*

*Last Updated: 2026-12-16 (→ 🟡 Active (user, 2026-12-16: *"Activate and implement"*); T-0891–T-0893 → `Task-active.md`.)*

*Last Updated: 2026-12-16 (Q1–Q8 ruled as recommended (user, 2026-12-16: *"As recommended"*); still 🔵 Planning.)*

*Last Updated: 2026-12-16 (created in 🔵 Planning (user, 2026-12-16: *"Activate and plan S1"*); Q1–Q8 to rule.)*

---
sprint: SP-295
epic: EP-065
status: Closed
platform: ScriviCore
created: 2026-12-17
---



# SP-295 — `[ScriviCore]` [EP-065] S2: the index and the grammar — every passage ever written, found by the ruled grammar

**Status:** ✅ **CLOSED** 2026-12-17 (user, 2026-12-17: *"Verify and close"*) — CI green at `cedb0dc0` ("SP-295 second implementation"): Linux App (run 50215334703); ScriviCore (run 50215334983 — macOS and Ubuntu, with and without sanitizers); Apple CI not triggered (nothing under `Inkwyn/` changed). T-0902–T-0905 ✅ Verified → [`../../Tasks/Verified/Task-verified-0902.md`](../../Tasks/Verified/Task-verified-0902.md); [I-0424] ✅ Verified → [`../../Issues/Verified/Issue-verified-0421-0430.md`](../../Issues/Verified/Issue-verified-0421-0430.md). Created and activated 2026-12-17.

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · TR3, TR4 · AC-T05–AC-T10 · Epic rulings Q4–Q7.
**Tasks:** [T-0902] Unicode and the grammar · [T-0903] the index · [T-0904] search and results · [T-0905] fixtures and measurements.

## Goal

The core can answer a query over everything a work ever held — current text, deleted text, superseded revisions, inactive
branches, archived history — with **one result per passage that was written** and every place it survived as that result's
occurrences, cited as work › chapter › scene › position at an event. The query language is Epic Q6's, with errors at their
position. Core only: nothing a writer sees changes until S3 (the Scriptorium).

## What reading the code found (2026-12-17, `main` at `ab0227db`)

1. **The spike's tracker is the index's engine.** [SP-294]'s `tools/PassageTracker.hpp` already names every byte of every scene,
   at every event, by the passage that wrote it, in 0.69 s for Dumas and 3.6 s for 100,000 events. An index built on it never
   stores a scene's text per event (AC-T10's "no snapshot explosion"): it stores each passage's words once and **when it stops
   surviving** on each branch.
2. **There is no Unicode in the core.** No normalisation, no case folding beyond ASCII, no letter/digit classes (grep: nothing in
   `src/`). Epic Q6 needs all three; Q4 rules out a library. Python's own `unicodedata` here is **Unicode 17.0** — enough to
   generate the tables, no download.
3. **Only the app can open a work.** `keep.json` holds `lastPath` as a hint; Apple reaches a project through its security-scoped
   bookmark, which Swift resolves. So the core cannot search "every work in the Keep" by itself: it searches one work the app hands
   it, and the app lists any work it cannot reach as unavailable (Epic Q4).
4. **The history knows scenes, not chapters.** An event names its scene; which chapter a scene sat in at that event is not recorded
   (structural events carry texts, not the outline). A citation's chapter can only come from today's manuscript.
5. **`.scrivi-cache/` already exists** in every package (gitignored, never archived; the Keep's summaries live there), so the index
   has a home that is derived by definition.
6. **[I-0424] sits under this Sprint.** 4 archived events in the generated history carry a diff that does not match the text before
   them; `scrivi_history_text_at` there returns text that was never written. The index's phrase checks read text at an event, so
   they would inherit it. Dumas has none.

## Questions — ✅ Q1–Q10 as recommended (user, 2026-12-17: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What the index stores** (Epic Q4, Q5). | Per work, from the tracker: for each **passage** (the event that wrote it, its scene, its inserted text) its **words** (folded, Q2) with their offsets in that insertion, and for each surviving piece **where it ends** — the events on each branch that cut or delete it. A word lookup gives passages; a passage's occurrences are the events from its birth to its ends, computed, never listed. **Phrases, punctuation and AND's scope are checked against the text at the event** (`text_at`), never stored. Alternative: index each event's scene text — exact but grows with every edit, which AC-T10 rules out. |
| **Q2** | **How the core gets Unicode without a library** (Epic Q4, Q6). | **Generated tables, checked in**: a script (`tools/gen_unicode_tables.py`, Python's `unicodedata`, Unicode 17.0) writes one `src/trunk/UnicodeTables.cpp` with letters and digits, case folding (full, as `str.casefold`) and NFC (decomposition, composition, exclusions). The script's output is reproducible and a test checks a sample against known strings. Alternative: ask each platform to normalise and pass folded text — two implementations, and Linux would need ICU. |
| **Q3** | **When the index catches up** (Epic Q4). | **At search, in S2**: a search first adds any events the index has not seen. It saves the tracker's state at the last event it indexed; new events that descend from it continue from there; anything else (an undo then a new edit, an eviction) replays from the root. A **full rebuild gives the same index** (AC-T05's test). Background updates after a save, when the apps call this, are S3's to decide. |
| **Q4** | **Memory for a full build.** | **Accept the load's memory in S2, measured**: the build reads the whole history ([SP-292]: 617 MB for 100,000 events; Dumas 241 MB). If S3's iPhone live pass shows trouble, a streamed walk becomes its own Task. Alternative: stream the history now — new loading code before anything shows it is needed. |
| **Q5** | **The endpoints** (additive). | `scrivi_trunk_parse_query(queryJSON)` → the parsed query, or an error with its position (for the field as the writer types). `scrivi_trunk_search_work(projectRoot, queryJSON)` → one work's results, paged, bringing its index up to date first (Q3). `scrivi_trunk_search_entries(appSupportRoot, queryJSON)` → the Trunk World's entries, scanned, no index (they are few). `scrivi_trunk_index_status(projectRoot)` → built / behind / missing, its size. The app merges works and marks the ones it could not open (finding 3). |
| **Q6** | **What a result carries** (Epic Q5, AC-T09). | The passage (its event, scene), its **matched text with context** (a sentence either side, from `text_at`), **its occurrences** (count, first and last event, the branches — named by their root event — it survives on, whether it is in today's text), and its citation: **work › chapter › scene › position**, the chapter and scene titles **as they are now** (finding 4), *"scene no longer in the manuscript"* when it was deleted, plus the event's time. Ordered newest passage first. |
| **Q7** | **[I-0424].** | **Attach it to this Sprint and fix it first** — the index's phrase checks and AC-T09's deleted passages on archived branches read text at those events. |
| **Q8** | **The Hall's sources** (Epic Q4's coverage). | **A told work is searched through its own project**, like any other work in the Keep; its editions are not indexed separately (an edition is a revision already in that history). A told edition whose work is no longer in the Keep is listed as unavailable. |
| **Q9** | **What is measured** (AC-T05–T10). | On copies of Dumas and the generated 100,000: full build time, peak memory, index size on disk, one new event's catch-up, and the time of a word, a wildcard, a phrase and a nested boolean search. **Targets:** a search under 1 s on Dumas once built; one new event's catch-up under 100 ms. Recorded either way; a miss is a finding, not a silent pass. |
| **Q10** | **Passes.** | Core tests and CI; **no live pass** (nothing a writer sees changes), as [SP-294]. |

## Endpoints (additive, R1)

`scrivi_trunk_parse_query`, `scrivi_trunk_search_work`, `scrivi_trunk_search_entries`, `scrivi_trunk_index_status` (Q5). No
existing endpoint changes. The ones taking `projectRoot` are guarded like the others (`check-abi-project-guards.sh`).

## Acceptance criteria

- [x] **AC1 — Unicode and the grammar (T-0902, TR4).** NFC matching, case folding, words with inner `'` `’` `-`; AND / OR / NOT,
      precedence, adjacency, parentheses; quotes with punctuation, escapes; `?` and `*` within a word, results in a fixed order;
      every malformed query an error at its position. AC-T06 (without morphology), AC-T07, AC-T08.
- [x] **AC2 — The index (T-0903, TR3).** Built from the whole history, archive included, into `.scrivi-cache/`; caught up at search;
      a full rebuild equals the caught-up index after admitting, removing and changing text and after an interrupted build. AC-T05.
- [x] **AC3 — Results (T-0904, TR3).** A deleted passage on an inactive branch is found without naming its work or branch, cited
      correctly; text inherited through hundreds of events is one result with all its occurrences; the same words written twice are
      two. AC-T09, AC-T10. Searching changes nothing in the work.
- [x] **AC4 — Measured (T-0905).** Q9's figures on both histories, recorded in this record.
- [x] **AC5 — [I-0424] fixed** (Q7: attached), with a test.
- [x] CI green (`cedb0dc0`).

## Not in this Sprint

The Scriptorium and anything on screen (S3); background index updates (S3); Discovery's weights (S4); the Palimpsest (S5);
morphology (Epic Q7: not in this Epic); a streamed history walk (Q4).

## Build order

1. [I-0424] (Q7), so `text_at` is right before anything reads it.
2. T-0902 — tables and the parser, tested on their own.
3. T-0903 — the tracker moved from `tools/` into `src/trunk/`, the index's build, storage and catch-up.
4. T-0904 — the endpoints and results.
5. T-0905 — fixtures through the endpoints, then the measurements on copies.

## Implementation — 2026-12-17 (🟠 Implemented - Not Verified)

**Built** (all `ScriviCore/`, additive; ctest **1055/1055**, the `[SP-295]` tests also clean under ASan + UBSan; the guard check
passes for all 151 project endpoints):

- **T-0902** — `tools/gen_unicode_tables.py` → `src/trunk/UnicodeTables.cpp` (Unicode 17.0); `src/trunk/Unicode.*` (NFC, full
  case folding, the tokenizer with inner `'` `’` `-`; an ASCII fast path); `src/trunk/Query.*` (the parser and its errors).
  Tests: `tests/unit/TrunkQueryTests.cpp`.
- **T-0903** — `src/trunk/Replay.*`: one replay of the whole history (archive included, every branch), following each passage and
  every match (a word, or a phrase) from the event that wrote it to the events that ended it. A change ends a match it touches,
  or one within a character of it (a joined or split word); the text between the surviving matches is then read again.
  ⚠️ The SP-294 spike's `tools/PassageTracker.hpp` was not moved: the replay is new code (it carries matches as well as
  passages), and the spike stays as the measurement it was. `src/trunk/WordIndex.*`: every word ever in the text, **folded and
  exact** (exact for Match Case), with its passage, birth and deaths; kept in `.scrivi-cache/trunk-index.bin` (a version, the
  Unicode version and a trailer: a torn or foreign file is rebuilt). **Catch-up** (Q3): new events below the saved head are
  replayed alone; anything else (a fork from an older event, a deleted branch, a replaced history) builds again.
- **T-0904** — `src/trunk/Search.*` and the four endpoints in `scrivi.h` / `scrivi_c_api.cpp`. Where each word, phrase and the
  whole query hold is a set of events (runs of a depth-first order: a branch is one run), per scene; AND, OR and NOT are
  intersection, union and complement there (Epic Q5: within one scene, at one event). A phrase is followed by its own replay over
  only the scenes where all its words ever were. One result per passage (Q6), newest first, paged; shown where it first
  appeared, with a sentence of context (240 bytes at most each side). Overlapping repeats of a phrase count from the left.
- **Kept in memory between searches:** the last searched work's index; and the whole history is read again only when its files
  changed (SP-292's cache read it again on every walk's first page and every search). Both are dropped when the history closes;
  an index caught up since its file was written is saved then.
- **Delete Permanently** also removes the index file (through the project's write queue — the call itself writes no file), so the
  deleted words leave the disk with the branch.
- **T-0905** — `tests/integration/TrunkSearchTests.cpp` (6 cases) and `tools/scrivi_trunk_probe.cpp` (a measurement, not a test).

**Tests, by AC:**
- AC1: `TrunkQueryTests` (4 cases) and the parser endpoint.
- AC2: at **every event** of a 400-step random history with forks, the index's living words equal the words of the text there
  (a deliberately broken replay fails it); a caught-up index (beside an undone step) equals a full rebuild; a torn file reads
  "missing" and is rebuilt; Delete Permanently removes the file and the next search rebuilds without the branch.
- AC3: a passage left on another branch is found and cited with the scene's and chapter's titles as now; text carried through 303
  events is one result with 303 occurrences; the same words written again are a second result; two branches are named; a search
  leaves the history's files byte-for-byte as they were.
- AC5 ([I-0424]): see the Issue.

**AC4 — measured** (Q9), copies of both histories, the index removed first; `scrivi_trunk_probe`, local disk:

| | Dumas (20,032 events) Debug | Dumas Release | Generated (107,730) Debug | Generated Release |
|---|---|---|---|---|
| Full build (first search) | 6.5 s | **1.2 s** | 25.5 s | 5.1 s |
| Index on disk | 104 MB | 104 MB | 165 MB | 165 MB |
| Word instances indexed | 2.23 M | | 3.38 M | |
| Word (`horses`) | 391 ms | **88 ms** ✅ | 2.9 s | 415 ms |
| Wildcard (`batt*`) | 404 ms | **88 ms** ✅ | 2.9 s | 422 ms |
| Phrase (`"the sea looked like"`) | 3.4 s | **375 ms** ✅ | 23.6 s | 2.75 s |
| Nested boolean, with a phrase | 3.4 s | **360 ms** ✅ | 21.7 s | 2.5 s |
| Catch-up of one new event, alone | | **9 ms** ✅ | | 14 ms |
| A search after one new event | 983 ms | 389 ms | 2.9 s | 872 ms |
| Peak memory | 1.05 GB | 1.06 GB | 2.0 GB | 2.2 GB |

**Against Q9's targets:** ✅ every search on Dumas under 1 s (Release); ✅ one new event's catch-up 9 ms (under 100 ms). ⚠️ In
Debug, the phrase and boolean searches on Dumas miss (3.4 s).

**Findings (recorded, not fixed — Q9: "a miss is a finding"):**
1. ⚠️ **Memory: 1.06 GB on Dumas, 2.2 GB on the generated history**, against the history's own load of 241 MB / 194 MB. Q4
   accepted the load's memory; this is four to ten times it. On an iPhone it would be ended by the system. S3 puts search on
   screen, so this needs a ruling there: hits stored more compactly, the deaths read from the file instead of held, or the index
   not kept in memory between searches.
2. ⚠️ **A search after any new event pays the whole-history reload** (SP-292's `loadWhole`: 291 ms Dumas, 628 ms generated,
   Release) — the catch-up itself is 9–14 ms. Reading only the new events from the open history would remove it.
3. **The index is large on disk** — 104 MB / 165 MB, against the history's 35 MB / 85 MB. About half of the word instances are
   words beside an edit, ended and begun again (an edit at a word's edge changes the word).
4. **A fork from an older event builds again** (Q3 as ruled): 1.2 s Dumas, 5.1 s generated, Release.
5. **Phrases on the generated history** take 2.5–2.75 s (Release): a phrase replays every scene its words were ever in, and the
   generated text repeats its sentences, so that is every scene. No target was set for it.
6. Two defects of this Sprint's own, caught by the measurement and fixed: the catch-up rebuilt whenever the head had an undone
   step below it (21 s instead of 9 ms); and the index file was rewritten (104 MB) on every catch-up.


## Second pass — memory and the reload (2026-12-17, analysis only, nothing changed)

Asked by the user after Findings 1–2 (*"That goes against everything we've built so far in the core … find out if there are
any caching methods we can take advantage of"*). Measured with a scratch tool on the same copies, Release, **resident memory
after each stage** (not peaks), so each cost is separable:

| What is in memory | Dumas (20,032 events) | Generated (107,730) |
|---|---|---|
| The whole history (`loadWhole`, SP-292's cache) | **105 MB** — for 9.7 MB of changed text | **557 MB** — for 22.6 MB |
| The tree's numbering (`TreeView`) | 1.5 MB | 12 MB |
| The index as built (hits, deaths, head state, plus the build's leftovers) | 348 MB | 502 MB |
| — of which word instances (`hits`, 36 bytes each, with growth slack) | 144 MB (80 MB used) | 144 MB (122 MB used) |
| — of which the catch-up's head state | 15 MB | 34 MB |
| The lookups (`prepare`: one small vector per word instance) | 37 MB | 134 MB |
| **Settled total, this process** | **497 MB** | **1,211 MB** |
| Peak during the first build | 898 MB | 1,736 MB |

The app also holds a **second** copy of the live history (its own open `HistoryStore`) beside the whole-history cache.

**Why each cost is there, and what already exists to remove it:**

1. **The reload (Finding 2) is avoidable without reading any file.** The project's history is open in the same process
   (`byRoot`, `scrivi_c_api.cpp:413`) and every new event passes through it. Archive files never change once written; the active
   log only grows until a compaction, and a compaction writes nothing the cache does not already hold. So a search can **copy
   into the cache only the live events it lacks** (and the current event), and treat events that left the live tree since as
   archived — the rule `loadWhole` already applies to a live purge or eviction. Cost: one pass over the live tree's IDs (≈ms),
   then the catch-up already measured (9–14 ms). Files are read again only when the history is not open here, or after Delete
   Permanently (which already forgets the cache).
2. **The whole history costs ~5 KB per event in memory for ~0.2–0.5 KB of text.** Each `EventNode` carries ~15 strings and six
   maps whether used or not, in a `std::map` keyed by string. The Trunk uses only: parent, scene, kind, the diff and its hunks,
   barrier texts, the timestamp, and the floors. A **compact copy for the Trunk** (numbered events, interned scene IDs, the
   texts), built once from `loadWhole` after which the full copy is let go, is estimated at **20–35 MB / 40–60 MB**. The walk and
   `text_at` (SP-292) would load the full form only while they are used.
3. **Index slack and lookups.** `hits` keeps its growth slack (shrink once built: −64 MB / −22 MB); `prepare`'s per-instance
   vectors become flat arrays with offsets (≈ −30 MB / −100 MB).
4. **The build's peak** comes from the replay's per-branch copies of scene texts and from vector doubling. It is paid once per
   work (then the file is used), so it matters only on a phone. Bounding it is a separate, larger change.

**Estimated settled total after 1–3:** about **150 MB / 330 MB**, against 497 / 1,211 today, and a search after a new edit costs
the catch-up alone. ⚠️ Estimates, not measurements; each change would be measured as it lands.

**Not proposed:** compressing the file (Finding 3: it is read once per work, then held); dropping the index from memory between
searches (every search would pay the file read, tens to hundreds of ms).

### Second pass — implemented (2026-12-17, user: *"Yes, in SP-295"*) — 🟠 Not Verified

**What changed:**
1. **No reload after an edit.** While the work's history is open, a search takes the events it lacks from it in memory
   (`TreeView::addFrom`, `Replay.cpp`) and continues the index from there (`WordIndex::extend`). It holds the history registry's
   lock only for that copy (the order close and delete already take the two locks), so a search never holds up typing. Files
   are read again only when the history is not open and they changed, or after Delete Permanently.
2. **The Trunk keeps its own compact copy of the history** (`TrunkEvent`: kind, scene, diff, rewritten scenes, timestamp, plus
   the floors). The full history is read, copied and let go; `Replay`, `WordIndex` and `search` no longer take a
   `HistoryService`. `scrivi_trunk_index_status` no longer fills the walk's cache either (it read and kept the whole history).
3. **A tighter index:** word instances and deaths in deques (no doubling slack, at a catch-up either); the three lookups as flat
   arrays with offsets.
4. **A defect the new numbering exposed, fixed:** two edits in the same second were ordered by their position in the tree, and a
   tree grown from the open history numbers events differently from one read from files, so a warm and a cold search could
   show a different occurrence of one passage. Ties now break by event ID (`Search.cpp`). The new test failed 4 times in 30 with
   the old tie-break, 0 in 30 with the new.

**Tests:** a new case — edits on a fork, a new scene and a branch archived during the session, then a search — gives exactly the
results of a cold build from the files. Full ctest **1056/1056** (Debug); the Trunk and history tests clean under ASan+UBSan
(27 cases); guard check: 151/151.

**Measured** (Release, same copies; the code as pushed, `65338dd3`, built and run with the same probe for the "before"; the probe
now prints **footprint**, what iOS judges an app by, beside the peak):

| | Dumas before → after | Generated before → after |
|---|---|---|
| Search after one new edit | **394 → 58 ms** | **898 → 120 ms** |
| Word / wildcard search | 96 / 91 → 54 / 53 ms | 447 / 446 → 92 / 85 ms |
| Phrase / boolean | 383 / 365 → 348 / 357 ms | 2.83 / 2.55 → 2.43 / 2.43 s |
| First search, index read from its file | 468 → 422 ms | 1,232 → 872 ms |
| Footprint after that search (incl. the open history, 144 / 128 MB) | **502 → 273 MB** | **864 → 541 MB** |
| Footprint after a full build, then searching | 912 → 433 MB | 1,537 → 865 MB |
| Memory allocated by the Trunk once built (malloc's count) | — → 177 MB | — → 295 MB |

**What remains (findings, not fixed):**
- **The first build's leftovers.** After a full build the footprint stays ~250 MB (Dumas) / ~570 MB (generated) above what is
  in use: the build's temporary per-branch copies leave the heap fragmented, and asking the allocator to return free pages
  (`malloc_zone_pressure_relief`) gave nothing back. A build happens once per work, then the file is read; bounding it is
  change 4 of the analysis, not done.
- **`scrivi_trunk_index_status` reads the history and the whole index file on every call** (to say "behind" and count words). It
  no longer keeps them, but each call costs the read and leaves the heap larger. If S3 shows the index's state often, it
  should be answered from the index in memory.
- **Phrases on the generated history** stay at 2.4 s (Finding 5).

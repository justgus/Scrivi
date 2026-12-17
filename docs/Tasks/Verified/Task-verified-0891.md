# Verified Tasks — T-0891, T-0892, T-0893

**Sprint:** [SP-292] · **Epic:** [EP-062] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-16** on green CI (user, 2026-12-16: *"Verify and Close SP-292 once the CI is green."*); CI green at `11b81b5f`: ScriviCore (run 49964884901), Linux App (run 49964884978); Apple CI did not run — the push changed nothing under `Inkwyn/` (its path filter).
**Archived:** 2026-12-16, with [SP-292]'s close.

---

## ✅ T-0891 — `[ScriviCore]` EP-062 S1: The archived history: nothing housekeeping drops is lost; Delete Permanently in the core

**Epic:** [EP-062] · **Sprint:** [SP-292] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-292.md`](../Sprints/Closed/Sprint-SP-292.md) · **Status:** ✅ Verified · **Date Requested:** 2026-12-16 (user, 2026-12-16: *"Activate and plan S1"*)

**Scope:** Q1–Q5: a pending list every drop adds to (eviction, purge, replay of `ctl:evict`/`ctl:purge`, inconsistent subtrees marked); `history/archive/arch-NNNNNN.jsonl` written atomically at compaction, before the new segment; `scrivi_history_delete_branch` (`ctl:purge` `permanent: true`); `scrivi_history_purge_branch` archives. Code: `HistoryService.cpp` (`eraseSubtree`, `evictToCapacity`, `purgeBranch`, `applyLoadedEviction`, `pruneInconsistentNodes`), `HistoryStore.cpp` (`compact`), `scrivi_c_api.cpp`, `scrivi.h`.

**Implemented 2026-12-16 — 🟠 Not Verified.** `HistoryService` keeps an `ArchivePending` (`HistoryService.hpp`): `eraseSubtree(id, reason)` moves each dropped node into it; the new `promoteRoot` (eviction and its replay share it) keeps each scene's floor from before the first fold and the link from the promoted root to the root it replaced (`keep.parentID.reset()` would otherwise break the chain to the first word). `HistoryStore::writeArchive` writes it to `history/archive/arch-<segment>.jsonl` before the new segment (`HistoryStore::compact`). Purge records carry `reason` (`evicted`, `purged`, `inconsistent`) or `permanent: true`; replay reads them. `scrivi_history_delete_branch` (new); `scrivi_history_purge_branch` archives. Tests `[SP-292]` ×7 in `tests/integration/HistoryCApiTests.cpp`; two mutations (links dropped, nodes not kept) each caught.

---

## ✅ T-0892 — `[ScriviCore]` EP-062 S1: The walk and the text at an event — `scrivi_history_walk`, `scrivi_history_text_at`

**Epic:** [EP-062] · **Sprint:** [SP-292] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-292.md`](../Sprints/Closed/Sprint-SP-292.md) · **Status:** ✅ Verified · **Date Requested:** 2026-12-16 (user, 2026-12-16: *"Activate and plan S1"*)

**Scope:** Q6: every event, archived and live, parents first, paged; the text at any event; built on demand by replaying the archive and the live segment with no eviction or purge applied; never at open.

**Implemented 2026-12-16 — 🟠 Not Verified.** `HistoryStore::loadWhole` replays every `archive/arch-*.jsonl` in order, then the active segment, applying links and nothing evicted or purged except permanent deletes; the active segment's own drops are reported archived with their reason. `scrivi_history_walk` (paged, parents first, the anchor left out) and `scrivi_history_text_at` (`HistoryService::textsAt`, which `rebuildHeadCache` now uses) in `scrivi_c_api.cpp`, cached per project until a walk starts over. Waits for the write queue; holds no project lock (`SCRIVI_PROJECT_UNLOCKED`).

---

## ✅ T-0893 — `[ScriviCore]` EP-062 S1: The 100,000-event history and the measurements (EP-062 AC3)

**Epic:** [EP-062] · **Sprint:** [SP-292] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-292.md`](../Sprints/Closed/Sprint-SP-292.md) · **Status:** ✅ Verified · **Date Requested:** 2026-12-16 (user, 2026-12-16: *"Activate and plan S1"*)

**Scope:** Q7: `scrivi_make_test_history … 100000` and dumas-prose-timelines-history, before and after: open time, peak memory, log and archive bytes, the first walk's time; recorded in [SP-292].

**Implemented 2026-12-16 — 🟠 Not Verified.** `ScriviCore/tools/scrivi_history_probe.cpp` (new, CMake only). Open time and memory unchanged on both histories (0.69→0.70 s / 246 MB; 0.33→0.33 s / 198 MB); the 100,000-event archive 70 MB; the whole walk 2.5 s at a 649 MB peak. Figures in [SP-292].

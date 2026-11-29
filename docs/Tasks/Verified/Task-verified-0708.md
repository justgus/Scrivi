# Verified Task — T-0708

**Sprint:** [SP-245] · **Epic:** [EP-061] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-11-29** (user, 2026-11-29: *"yes.  please mark T-0707 to T-0711 as verified."*) — no live pass of its own: a core-only Sprint, exercised by [SP-246]'s live passes.
**Archived:** 2026-11-29.

---

## ✅ T-0708 — `[ScriviCore]` EP-061 S1: the project summary

**Epic:** [EP-061] · **Status:** ✅ Verified (user, 2026-11-29: *"yes.  please mark T-0707 to T-0711 as verified."*) · **Sprint:** [SP-245] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-245.md`](../../Sprints/Closed/Sprint-SP-245.md) · **Date Requested:** 2026-11-29

**Built:** `src/keep/ProjectSummary.{hpp,cpp}`; `scrivi_get_project_summary`; the derived cache `.scrivi-cache/summary.json` written where the manuscript index is built or kept (`withProjectIndex`, `ChapterRebuildGuard`, `RangeIndexGuard`), patched by each save (`scrivi_save_scene`), marked stale where the index is dropped (`invalidateProjectIndex`); per-scene counts in `ResolvedScene` / `SceneLocation`, `ProjectIndex::totals` / `patchWordCount` (Q3, Q4). **Tests:** `ScriviCore/tests/integration/KeepCApiTests.cpp` (`[keep]`).

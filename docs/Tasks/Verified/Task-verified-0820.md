# Verified Task — T-0820

**Sprint:** [SP-272] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-08** (ctest 993/993, Mac interop 452/452, iOS 41/41, visionOS builds, no warnings; the live pass on Mac, iPad and iPhone (every step), with I-0401–I-0404 verified) (user, 2026-12-08: *"Close SP-272"*).
**Archived:** 2026-12-08.

---

## ✅ T-0820 — `[Cross]` EP-064 S6: marks and the clustering rule in the core (`scrivi_arcade_marks`, `scrivi_arcade_mark_apply`, `scrivi_cluster_positions`)

**Epic:** [EP-064] · **Sprint:** [SP-272] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-272.md`](../../Sprints/Closed/Sprint-SP-272.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-272"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"Please plan S6"*)

**Scope:** `marks/<id>.json` with the five kinds and their locators (Q2–Q4), create / update / delete / restore with inverses and History (Q5), marks moved with their work on remove / restore and never exported (Q3); `scrivi_cluster_positions`, the timeline's ruled rule (Q5, Q13); core tests; `ScriviEngine` bindings, visionOS stubs, interop tests. AC1.

**Implemented:** `ScriviCore/src/arcade/ArcadeMarks.{hpp,cpp}` (`applyMarkOp`: create / update / delete / restore, refusals `notFound`, `invalidKind`, `missingLocator`, an excerpt kept to 1,000 characters); `ScriviCore/src/util/PositionClusters.{hpp,cpp}` (the timeline's rule: equal slices, the slice's centre, members in given order); `scrivi_arcade_marks`, `scrivi_arcade_mark_apply`, `scrivi_cluster_positions` in `scrivi_c_api.cpp` / `scrivi.h`; a work's marks move to `removed/<id>/marks/` and back. Fixed on the way: a History line with no changed field wrote `null` for `changes` (a work's remove / restore History did too) — it is now `{}`. `ScriviEngine.arcadeMarks` / `arcadeMarkApply` / `clusterPositions`, stubs, `ArcadeMark`, `ArcadeMarkOp`, `PositionCluster`; core tests `ArcadeCApiTests.cpp` ("Marks: the five kinds…", "Clustering…", "History: a line that changes no field…"); interop `ArcadeMarksInteropTests.bindings`.

# Verified Task — T-0823

**Sprint:** [SP-272] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-08** (ctest 993/993, Mac interop 452/452, iOS 41/41, visionOS builds, no warnings; the live pass on Mac, iPad and iPhone (every step), with I-0401–I-0404 verified) (user, 2026-12-08: *"Close SP-272"*).
**Archived:** 2026-12-08.

---

## ✅ T-0823 — `[Apple]` EP-064 S6: the timeline's dots clustered by the core

**Epic:** [EP-064] · **Sprint:** [SP-272] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-272.md`](../../Sprints/Closed/Sprint-SP-272.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-272"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"Please plan S6"*)

**Scope:** `TimelineStripView.buildClusters` asks `scrivi_cluster_positions` for the partition, its pitch, zoom and drawing unchanged; an interop test on a fixture project proves the clusters unchanged (Q13). Linux keeps its copy until the Linux Arcade (R4). AC4.


**Implemented:** `TimelineStripView.buildClusters` (`Inkwyn/Views/TimelineStripView.swift`) asks `engine.clusterPositions` for the partition; pitch, zoom and drawing unchanged. Interop `ArcadeMarksInteropTests.timelinePartitionUnchanged`: 40 random trials × 7 slice counts against the old loop — identical. Linux keeps its copy (R4).

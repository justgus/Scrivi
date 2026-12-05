# Verified Task — T-0790

**Sprint:** [SP-265] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-05** (the live pass complete on Mac, iPad and iPhone (steps 1–16); the render study signed off (round 3) and round 5 accepted; core 964 test cases, the Mac interop suite 422/422, iOS 41/41, no compiler warnings; ⚠️ CI not checked at the close (the live pass is committed as `2d504b6`; the close is not)) (user, 2026-12-05: *"Verify and close only"*)
**Archived:** 2026-12-05.

---

## ✅ T-0790 — `[Apple]` EP-063 S5a: Yggdrasil drawn — the renderer and its render study

**Epic:** [EP-063] · **Sprint:** [SP-265] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-265.md`](../../Sprints/Closed/Sprint-SP-265.md) · **Date Requested:** 2026-12-04 (user, 2026-12-04: *"Plan S5"*)

**Status:** ✅ **Verified** 2026-12-05 (user, 2026-12-05: *"Verify and close only"*); was 🟠 Implemented - Not Verified 2026-12-05 — ✅ the render study's round 3 signed off (user, 2026-12-05: *"Signed off"*) (AC3). Built: `Inkwyn/Views/HallTree.swift` (`TreeRenderer`), `treeStudy`; images in `build-study/SP-265-round3/` (git-ignored). Round 4 (2026-12-05, from your look at the Hall): one layer with the opacity applied once, less translucent, grain after all the wood, branches capped at their parent's width, stronger bark — `build-study/SP-265-round4/`. Round 5 (2026-12-05): each limb grows out of its parent as a strand, so the trunk becomes its roots and its branches; no straight lines — `build-study/SP-265-round5/`. ✅ Accepted (user, 2026-12-05: *"Looks right"*).

**What:** `Inkwyn/Views/HallTree.swift`: the tree drawn from the core's structure and season — tapering trunk and branches with bark, roots, leaves, buds and blossoms site by site, each leaf's own colour through autumn; aspect-fit whole; flat (the Ground); Tree Prominence × theme. The study (`treeStudy`, only with `SCRIVI_STUDY`): 3 pen names × 6 points in the year × light and dark × 3 details, at Mac window and iPhone portrait / landscape sizes, beside the reference image, and a year's time-lapse. ⏸ The writer's sign-off before the Hall uses it (H12; Sprint Q5, Q8, AC-H13, O-14).

**Where:** App: `Inkwyn/Views/HallTree.swift` (added to `project.pbxproj`); the study in `Inkwyn/Tests/ScriviInteropTests.swift`.

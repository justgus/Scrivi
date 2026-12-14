# Verified Task — T-0856

**Sprint:** [SP-282] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-13** (live pass steps 1–9 on Linux (user, 2026-12-13: *"SP-282 Live Pass passes all Steps (1-9)."*); all four seasons seen in the app (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*)).
**Archived:** 2026-12-13, with [SP-282]'s close (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*).

---

## ✅ T-0856 — `[Linux]` EP-068 S4: The Hall's Ground and Weave on Linux

**Epic:** [EP-068] · **Sprint:** [SP-282] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-282.md`](../../Sprints/Closed/Sprint-SP-282.md) · **Status:** ✅ **Verified** 2026-12-13 (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*); was 🟠 Implemented - Not Verified 2026-12-12 (🟡 Active 2026-12-12 (user, 2026-12-12: *"Activate and implement"*)) · **Date Requested:** 2026-12-12 (user, 2026-12-12: *"Plan S4"*)

**Scope:** The Ground painted in the grid's viewport under the covers, fixed while they scroll: the tree cached at the viewport's size, redrawn only on a season, size, style, detail, theme or tab change; the season from `hallSeason` (`SCRIVI_HALL_DATE`), re-read every ten minutes while seen; no tree for Uncredited; a tab change cross-fades (~0.4 s), a hemisphere change glides (~2 s), cut under Reduce Motion. The Hall's Weave: the Keep's `KeepWeave` seeded by the shown tab's edition IDs, its ambient motion, recomposition and the pointer's disturbance; its timer stopped whenever nothing would show or move (SP-282 Q1, Q4–Q6, Q8).

**Reference:** the Mac's Hall as [SP-265] left it, with [SP-266]'s settings (LH12 without motion, LH13).


**Implemented:** `HallGround.cpp` / `.hpp`, painted by `HallGrid` under the covers (no blit on scroll); the tree cached as a pixmap; the season at the Hall's clock; the Weave over the tab's editions, stirred by a click and held under a drag; frames only while seen and moving. `hall_smoke` §12; the grid as drawn in [`../Sprints/SP-282-render-study/`](../../Sprints/SP-282-render-study/README.md).

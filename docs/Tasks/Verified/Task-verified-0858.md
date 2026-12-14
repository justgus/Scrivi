# Verified Task — T-0858

**Sprint:** [SP-283] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-13** (live pass steps 1–9 on Linux (user, 2026-12-13: *"SP-283 Live Pass passes all Steps (1-9)."*); closed (user, 2026-12-13: *"Close now"*)).
**Archived:** 2026-12-13, with [SP-283]'s close (user, 2026-12-13: *"Close now"*).

---

## ✅ T-0858 — `[Linux]` EP-068 S5: The breeze, the flutter and the fall on Linux, with Ambient Activity

**Epic:** [EP-068] · **Sprint:** [SP-283] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-283.md`](../../Sprints/Closed/Sprint-SP-283.md) · **Status:** ✅ **Verified** 2026-12-13 (user, 2026-12-13: *"Close now"*); was 🟠 Implemented - Not Verified 2026-12-13 (🟡 Active 2026-12-13 (user, 2026-12-13: *"Activate and implement"*)) · **Date Requested:** 2026-12-13 (user, 2026-12-13: *"Plan S5"*)

**Scope:** `Breeze`, `TreeMotion` and the moving `draw` translated from `HallTree.swift` into `platforms/linux/src/HallTree.cpp` / `.hpp`; `Limb` reads `level`, `phase`, `flex`; the Ground's frames at 30 fps while the tree moves, the still pixmap re-cached without what fell; frame pressure drops the moving tree's detail; Settings ▸ Hall ▸ Tree ▸ Ambient Activity (`scrivi.hall.tree.activity.v1`), reset by Restore Hall Defaults; `SCRIVI_HALL_BREEZE=often` (SP-283 Q1–Q4, Q7–Q9).

**Reference:** the Mac's Hall as [SP-266] and [SP-280] left it (LH12's motion, LH13).

**Implemented:** `HallTree.cpp` / `.hpp`: `Breeze` and `Motion` (the Mac's `TreeMotion`), `frames` with a sway, `draw` with a motion and a time (the awakening's light, the flutter, what lets go and falls); `Limb` reads `level`, `phase`, `flex`. `HallGround`: a new `Motion` per showing, its breeze from Ambient Activity / Rest / Reduce Motion and the season, tomorrow's season read with today's; frames at 30 fps while the tree moves, none between gusts (a single-shot wakes it for the next); the still pixmap redrawn without what fell; frame pressure drops the moving tree a detail until the Hall is next shown. `KeepSettings`: Tree ▸ Ambient Activity (`scrivi.hall.tree.activity.v1`), in Restore Hall Defaults. `SCRIVI_HALL_BREEZE=often`.

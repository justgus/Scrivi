# Verified Tasks — T-0939, T-0940, T-0941, T-0942

**Sprint:** [SP-304] · **Epic:** [EP-070] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-23** (user, 2026-12-23: *"Step 1-12 passed"*; *"Step 13 passes"*; *"Verify and close"*): live pass steps 1–13 pass on Linux. CI green at `f8f94b7a`: Scrivi Linux App CI (run 51375586186); Scrivi Apple CI green at `21251be1` (run 51365236116), nothing under `Inkwyn/` having changed since. The core is unchanged, so ScriviCore CI did not run; ctest passed 1085/1085 on `scrivi-vm`.
**Archived:** 2026-12-23, with [SP-304]'s close.

---

## ✅ T-0939 — `[Linux]` EP-070 S1: the Trunk binding

**Epic:** [EP-070] · **Sprint:** [SP-304] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-304.md`](../../Sprints/Closed/Sprint-SP-304.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-22

**Scope:** All 27 `scrivi_trunk_*` and `scrivi_mosaic_*` endpoints through `ScriviBridge`, with `trunk_bridge_smoke` (Q1).

**Implemented:** 2026-12-22 — 27 methods in `ScriviBridge.cpp`; `trunk_bridge_smoke` in CI.

---

## ✅ T-0940 — `[Linux]` EP-070 S1: Set Aside… and Resume Production of a whole work

**Epic:** [EP-070] · **Sprint:** [SP-304] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-304.md`](../../Sprints/Closed/Sprint-SP-304.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-22

**Scope:** `setAsideAt` in the Linux Keep: the surface, Shelf, rummaging and Ground leave a set-aside work out; the command on the Keep, Shelf and Hall menus and its question; the Hall's edition follows undo, redo and resume (Q2, Q3).

**Implemented:** 2026-12-22 — `KeepModel::onSurface`/`setAside`/`resume`, `LandingWindow::setAsideWork`, `HallSurface::setWithdrawn` and `setAsideEdition`; `trunk_smoke` §1–§4, §8.

---

## ✅ T-0941 — `[Linux]` EP-070 S1: the Trunk's polygon Ground

**Epic:** [EP-070] · **Sprint:** [SP-304] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-304.md`](../../Sprints/Closed/Sprint-SP-304.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-22

**Scope:** The Mac's polygons in QPainter, seeded by what rests there, gliding on a change; its render study; Settings ▸ Trunk's Ground section (Q6–Q8).

**Implemented:** 2026-12-22 — `TrunkGround.cpp`, `TrunkSurface::updateGround`, `KeepSettings::trunkPane`; the study in `docs/Sprints/SP-304-render-study/`; `trunk_smoke` §7.

---

## ✅ T-0942 — `[Linux]` EP-070 S1: the Trunk's surface and camera

**Epic:** [EP-070] · **Sprint:** [SP-304] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-304.md`](../../Sprints/Closed/Sprint-SP-304.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-22

**Scope:** `TrunkSurface` in place of the placeholder: Folios, passages and gatherings in rows, three levels of detail, moving and zooming, Fit All / Focus Selection / Actual Size, keyboard and AT-SPI (Q4, Q5).

**Implemented:** 2026-12-22 — `TrunkSurface.cpp`, on `KeepSurface::paintFolio` shared out of the Keep; `trunk_smoke` §5, §6, §8.

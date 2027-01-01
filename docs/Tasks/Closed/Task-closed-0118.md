# Task-closed-0118: Scroll bar fidelity — per-scene character-ratio thumb

**Status:** ⚪ **Closed as OBE — 2027-01-01** (user, 2027-01-01: *"Close I-0318 as not reproducible.  Close T-0557 and T-0118 as OBE.  Then let's go setup the test flight."*)
**Date Closed:** 2027-01-01 · **Sprint Assigned:** none

**Why:** the whole manuscript is in memory since [T-0114], so the scroll bar already shows its full extent.

---

### T-0118 — Scroll bar fidelity — per-scene character-ratio thumb position and size

**Epic:** EP-011 · **Status:** 🔵 Backlog · **Component:** `ViewportSceneLoader`, scroll bar overlay (new)
**Priority:** Medium · **Date Requested:** 2026-06-08 · **Sprint Assigned:** **Not Assigned**

> ⚠️ **Folded in from `Task-0118.md` on 2026-08-19** (audit ruling **R-27**) — it was the only per-Task
> detail file outside `Verified/` and matched no documented pattern. **Content preserved verbatim.**
> ⚠️ **One correction:** the file recorded *"Sprint Assigned: SP-034"* — **SP-034 was cancelled**, so the
> Task is **Not Assigned**.

**Rationale:**
With the all-in-memory model (T-0114), the `NSScrollView` scroll bar will naturally reflect the full
manuscript extent — the primary fidelity problem from the old load/release model is resolved. This task
addresses residual fidelity issues and implements any remaining polish. Absorbs T-0096.

**Current Behavior:**
`NSScrollView` scroll bar thumb reflects only the loaded text buffer. With T-0114 complete this is largely
fixed, but character-count-based proportional sizing and positioning may still need tuning.

**Desired Behavior:**
- Scroll bar thumb position and size reflect the author's true proportional position in the full manuscript.
- Size ratio: `scene.charCount / manuscript.totalCharCount`
- Position offset: sum of size ratios of all preceding scenes

**Requirements:**
1. Scene character counts are available from `sceneStartMap` (T-0115) or `scene.meta.json`
2. Scroll bar thumb accurately reflects manuscript position for manuscripts with 2–20 scenes
3. Approach (custom `NSScroller` subclass vs. overlay) chosen and documented

**Design Approach:**
With T-0114 (all-in-memory), `NSScrollView` may handle this automatically. Evaluate first; only implement
custom logic if the native scroll bar is still inaccurate.

**Dependencies:** T-0114 and T-0115 must be complete.

**Test Steps:**
1. Open a 5-scene project; scroll to the midpoint of Scene 3
2. Confirm scroll bar thumb is near 50% (assuming equal-length scenes)
3. Open a project where Scene 1 is very long; confirm thumb starts large

**Notes:**
If T-0114 (all-in-memory) makes the native `NSScrollView` scroll bar accurate by default, this task may be
trivial to close. Evaluate before implementing custom logic.

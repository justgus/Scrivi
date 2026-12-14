# Verified Task — T-0861

**Sprint:** [SP-284] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-284 Live Pass passes all Steps (1-10)."*); closed (user, 2026-12-14: *"Close now"*)).
**Archived:** 2026-12-14, with [SP-284]'s close (user, 2026-12-14: *"Close now"*).

---

## ✅ T-0861 — `[Linux]` EP-069 S1: The Arcade surface — arches and Collections, read-only

**Epic:** [EP-069] · **Sprint:** [SP-284] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-284.md`](../../Sprints/Closed/Sprint-SP-284.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close now"*); was 🟠 Implemented - Not Verified 2026-12-13 (activated 2026-12-13, user: *"Activate and implement"*) · **Date Requested:** 2026-12-13 (user, 2026-12-13: *"Activate EP-069 and plan S1"*)

**Scope:** `ArcadeSurface`, one painted widget in a scroll area, replacing the placeholder: the arches in wrapping rows on one baseline (the Mac's `ArchMetrics`, `ArchShape`), a Collection's works side by side then overlapping evenly (no carousel until S3), plates, covers in their own proportions decoded once off the UI thread, generated covers from `artwork_generate`; the stone unlit, the Weave seeded by the works shown, the Ground fixed; AT-SPI children, selection and arrows; the empty Arcade's invitation (SP-284 Q3–Q5, Q8; LA3).

**Implementation (2026-12-13):** `platforms/linux/src/ArcadeSurface.hpp/.cpp` (new): one painted widget with its own scroll bar, so the Ground stays put; the Mac's `ArchMetrics` and `ArchShape`; rows wrap, bottoms aligned, centred; past `maxInner` covers overlap evenly (Q3); covers decoded once off the UI thread, generated covers drawn once per seed; the stone (0.80, 0.77, 0.70), its edge ×0.7; plates; the invitation when empty; click / Ctrl- / Shift-click, arrows, Shift+arrows, Escape, the menu key; drops; AT-SPI children named as Q5. The Ground is `HallGround` with new `kArcadeKeys` (its Weave and Rest from the Arcade's keys, no tree). `LandingWindow`: page 3, the Add a Story button, the Arcade's commands in the destination menu.

**Reference:** the finished Mac Arcade as EP-064 left it, and the rulings of [SP-267]–[SP-269] (LA3).

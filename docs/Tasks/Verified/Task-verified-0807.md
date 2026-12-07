# Verified Task — T-0807

**Sprint:** [SP-269] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0807 — `[Apple]` EP-064 S3: the shared Group presenter — side by side, overlap, the radial carousel, rotation

**Epic:** [EP-064] · **Sprint:** [SP-269] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-07 (user, 2026-12-07: *"Plan S3"*)

**What:** A new `GroupPresenter` view: covers side by side while they fit, overlapping past that, a slide-projector carousel (upright covers on an ellipse, the featured one in front, at most nine drawn) below 30 % exposed and back above 38 % (TU-20); turned by drag, scroll, click on a back cover and ← / →, snapping to a cover; one adjustable VoiceOver element; animated transitions, none under Reduce Motion (Sprint Q2–Q6; A5, AC-A02).

**Where:** App: new `Inkwyn/Views/GroupPresenter.swift` (in `project.pbxproj`, all three app targets).

**Built (2026-12-07):** `Inkwyn/Views/GroupPresenter.swift` (in `project.pbxproj`, all three app targets): `GroupTuning` (TU-20), the pure `GroupGeometry` (width, overlap step, exposed share, hysteresis, the ring), `GroupPresenter` and an `Animatable` `GroupRing` that blends line and ring so a turn goes round and the overlap↔carousel change is one motion; drag, Mac sideways scroll (`ScrollWheelTurner`, a local event monitor while hovering), a click on a back cover, ← / →, and the front cover's adjustable VoiceOver action with *"n of m"*. Interop: `GroupPresenterGeometryTests`.

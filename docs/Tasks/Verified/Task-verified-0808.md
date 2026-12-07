# Verified Task — T-0808

**Sprint:** [SP-269] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0808 — `[Apple]` EP-064 S3: the Arcade's arches through the presenter; Find… turns the carousel

**Epic:** [EP-064] · **Sprint:** [SP-269] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-07 (user, 2026-12-07: *"Plan S3"*)

**What:** `ArchView` hosts the presenter inside the arch; the arch's maximum width fits the surface; the featured work saved when a turn settles; a drop into a carousel goes after the front cover; Find… turns the carousel to a match and Escape turns it back (Sprint Q5, Q8–Q10; A5, A6, AC-A06).

**Where:** App: `ArcadeView.swift`, `ArcadeModel.swift`.

**Built (2026-12-07):** `ArchView` hosts the presenter; `ArchMetrics.maxInner` is capped by the surface's width (`ArcadeArches` measures it); `ArcadeModel.featured` / `feature` / `carousels` / `findFront`; a drop into a carousel goes after its front and is brought to the front in the same Undo (`fronting`); Find… turns a carousel and `endFind` turns it back. Interop: `collectionFront`.

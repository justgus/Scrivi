# Verified Task — T-0809

**Sprint:** [SP-269] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0809 — `[Apple]` EP-064 S3: the Hall's open Groups through the presenter

**Epic:** [EP-064] · **Sprint:** [SP-269] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-07 (user, 2026-12-07: *"Plan S3"*)

**What:** An open Group that would need more than one row opens as one band holding the presenter; a closed Group and a one-row Group unchanged (SP-264 Q5); drag-out, menus and Find… on the front cover; Find… turns it (Sprint Q11; A5, AC-H02).

**Where:** App: `HallView.swift`, `HallModel.swift`.

**Built (2026-12-07):** `HallSurface.grid` cuts the grid into `segments` after each open Group with more members than a row holds, and puts a `band` holding the presenter there; the edition cell's taps, menu and VoiceOver actions are shared with the band's covers (`editionInteractions`); `HallModel.featured` / `feature` / `findFront`. Interop: `hallGroupFront`.

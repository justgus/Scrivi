# Verified Task — T-0742

**Sprint:** [SP-254] · **Epic:** [EP-066] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-01** (live pass, `scrivi-vm`, steps 1–10) (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*)
**Archived:** 2026-12-01.

---

## ✅ T-0742 — `[Linux]` EP-066 S1: the Keep window and the four destinations

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-254] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-254.md`](../../Sprints/Closed/Sprint-SP-254.md) · **Date Requested:** 2026-12-01 (user, 2026-12-01: activate EP-066 and plan S1)

**What:** the Keep window and the four destinations — `LandingWindow` becomes the Keep, `KeepSurface` painted with `QPainter`, `Landing.qml` retired (AC2, Q2, Q5, Q6).

**Built:** `LandingWindow` hosts `KeepSurface` and the destination placeholder; the glyph-menu top-left; Begin a Story at the bottom centre; the open flow, its progress, the repair dialog and errors moved out of the QML; Window ▸ The Keep (`ScriviWindow::buildMenuBar`); hidden when a project window finishes loading (`AppEnvironment::projectWindowLoaded`). Retired: `Landing.qml`, `NewProjectDialog.qml`, `RecentsStore`, Qt Quick/QuickWidgets/Qml, `quit_smoke`. **Tests:** `keep_smoke` §3; `settings_smoke` §7 (Window ▸ The Keep live on the start window). ctest 933/933 and the Linux smokes green in Docker (Ubuntu 24.04, Qt 6.4); ✅ Live pass on `scrivi-vm`, steps 1–10 (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*).

---

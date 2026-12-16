# Verified Task — T-0876

**Sprint:** [SP-288] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–11 (user, 2026-12-15: *"Live Pass Steps 1-11 passed."*); Linux App CI green at `69428b90` (run 49672901153, the Reader smoke on Qt 6.4 included); closed (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*)).
**Archived:** 2026-12-15, with [SP-288]'s close (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*).

---

## ✅ T-0876 — `[Linux]` EP-069 S5: The Arcade's side — the ribbon, Read / Resume / Reference / Restart, Mark as Read, Open in Another App

**Epic:** [EP-069] · **Sprint:** [SP-288] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-288.md`](../../Sprints/Closed/Sprint-SP-288.md) · **Status:** ✅ Verified 2026-12-15 (was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15 (user, 2026-12-15: *"Installed; activate"*))) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Plan S5"*)

**Scope:** The ribbon and its AT-SPI names; a click on it resumes; double-click / Return reads; the work's menu as Q8 with the selection; the protected message; a missing document's commands disabled (Q8; LA9).

**Reference:** The Mac's `ArcadeView.swift:564–600`, `:689–695`, `ArcadeModel.swift:540–615`; [SP-271] Q12, Q13.

**Implementation (🟠 Implemented - Not Verified, 2026-12-15):** `ArcadeSurface.cpp:826` the ribbon (the Mac's: a 5 px band in the
accent colour, at least begun, full with a check when read; a 13 px target, `:886`, resumes); `:552` AT-SPI's *", n % read"* /
*", read"*; `:859` a double-click and `:1009` Return read; `:917` the menu — Read / Resume, Open for Reference, Restart once begun,
Mark as Read / Unread on the selection, Open in Another App — with Read and Reference disabled for a missing document.
`ArcadeReader.cpp:568` reading (a Reading window already open comes forward; a restart sets the place back first; an `external`
work goes to the desktop's default app), `:617` Mark as Read / Unread, `:645` the protected message with *Open in Another App*.
Tests: `arcade_smoke` §16.

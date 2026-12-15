# Verified Task — T-0867

**Sprint:** [SP-285] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-285 Live Pass passes all Steps (1-10)."*); Linux App CI green at `c4dc9a2a` (run 49371257226, both jobs); closed (user, 2026-12-14: *"Close when CI is green"*)).
**Archived:** 2026-12-14, with [SP-285]'s close (user, 2026-12-14: *"Close when CI is green"*).

---

## ✅ T-0867 — `[Linux]` EP-069 S2: Settings ▸ Arcade, without the sky

**Epic:** [EP-069] · **Sprint:** [SP-285] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-285.md`](../../Sprints/Closed/Sprint-SP-285.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*); was 🟠 Implemented - Not Verified 2026-12-14 (activated 2026-12-14, user: *"Activate and implement"*) · **Date Requested:** 2026-12-14 (user, 2026-12-14: *"Plan S2"*)

**Scope:** Weave (Activity, Density, Responsiveness), Arches (Spacing), Rest, Restore Arcade Defaults scoped to these; the Sky section is S7's (Q7; LA14 in part).

**Implementation (2026-12-14):** `KeepSettings::addArcadeSettings` and the Mac's keys (`kArcadeWeave*`, `kArcadeRest`; `HallGround::kArcadeKeys` now names them); `ArcadeSurface::settingsPane` adds Arches ▸ Spacing (the arrangement, not on the undo stack) and is Settings… ▸ Arcade (`ScriviWindow.cpp`). Restore Arcade Defaults clears the four and sets Balanced.

**Reference:** the finished Mac Arcade as EP-064 left it (`ArcadeModel.swift`, `ArcadeView.swift`), [SP-268] / [SP-269]; the Linux Hall's [SP-281] (`HallArrange.cpp`).

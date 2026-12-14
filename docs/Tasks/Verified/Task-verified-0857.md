# Verified Task — T-0857

**Sprint:** [SP-282] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-13** (live pass steps 1–9 on Linux (user, 2026-12-13: *"SP-282 Live Pass passes all Steps (1-9)."*); all four seasons seen in the app (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*)).
**Archived:** 2026-12-13, with [SP-282]'s close (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*).

---

## ✅ T-0857 — `[Linux]` EP-068 S4: Settings ▸ Hall on Linux

**Epic:** [EP-068] · **Sprint:** [SP-282] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-282.md`](../../Sprints/Closed/Sprint-SP-282.md) · **Status:** ✅ **Verified** 2026-12-13 (user, 2026-12-13: *"Ok, we've verified all four seasons in app.  The Live Test is complete.  SP-282 can be closed."*); was 🟠 Implemented - Not Verified 2026-12-12 (🟡 Active 2026-12-12 (user, 2026-12-12: *"Activate and implement"*)) · **Date Requested:** 2026-12-12 (user, 2026-12-12: *"Plan S4"*)

**Scope:** The Hall's Settings pane beneath the editions folder: Tree (Prominence, Botanical Detail, Hemisphere), Weave (Activity, Density, Responsiveness), Rest, Reduce Motion (the Keep's setting, shared), and Restore Hall Defaults, which resets only these. The Mac's `scrivi.hall.*.v1` keys, per device. The tree's Ambient Activity waits for S5's breeze (SP-282 Q7, Q8).

**Reference:** the Mac's Hall as [SP-265] left it, with [SP-266]'s settings (LH12 without motion, LH13).

**Implemented:** `KeepSettings::addHallSettings`, below the editions folder in `HallSurface::settingsPane`: Tree, Weave, Motion (Rest; the Keep\'s Reduce Motion), Restore Hall Defaults (the Hall\'s seven keys only); the Mac\'s keys in `keep-preferences.json`. `hall_smoke` §12.

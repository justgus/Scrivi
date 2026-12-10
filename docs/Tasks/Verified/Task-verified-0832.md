# Verified Task — T-0832

**Sprint:** [SP-275] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-09** (ctest 1005/1005, Mac interop 461/461, iOS 41/41, visionOS builds, `scripts/check-*.sh` clean; live pass steps 1–9 on Mac, iPad and iPhone (user, 2026-12-09: *"Steps 1-9 pass."*); the sky on the Hall's test clock (user, 2026-12-09: *"That works.  Confirmed."*)) (user, 2026-12-09: *"Close SP-275"*).
**Archived:** 2026-12-09.

---

## ✅ T-0832 — `[Apple]` EP-064 S8: Settings ▸ Arcade ▸ Sky and the reference picker

**Epic:** [EP-064] · **Sprint:** [SP-275] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-275.md`](../../Sprints/Closed/Sprint-SP-275.md) · **Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-275"*); was 🟠 Implemented - Not Verified 2026-12-09 (user, 2026-12-09: *"Implement SP-275"*) · **Date Requested:** 2026-12-09 (user, 2026-12-09: *"Please plan S8"*)

**Scope:** Celestial Environment, Geographic Reference (none / a place / coordinates; *Use <your time zone's city>*; the simplified note), Celestial Prominence, Illumination and Shadow Strength, Show Constellations, Rest, Restore Defaults (Q7, Q8). AC2.

**Implemented:** `ArcadeSkyReferencePicker` and `ArcadeSkySettings` (`ArcadeSky.swift`); the Sky and Rest sections in `ArcadeSettingsView` (`ArcadeView.swift`), in Restore Arcade Defaults. Celestial Environment shown as *Earth*, a value not a picker (one choice).

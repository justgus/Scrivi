# Verified Task — T-0831

**Sprint:** [SP-275] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-09** (ctest 1005/1005, Mac interop 461/461, iOS 41/41, visionOS builds, `scripts/check-*.sh` clean; live pass steps 1–9 on Mac, iPad and iPhone (user, 2026-12-09: *"Steps 1-9 pass."*); the sky on the Hall's test clock (user, 2026-12-09: *"That works.  Confirmed."*)) (user, 2026-12-09: *"Close SP-275"*).
**Archived:** 2026-12-09.

---

## ✅ T-0831 — `[Apple]` EP-064 S8: the sky as the Arcade's Ground, lighting the arches, covers and Weave

**Epic:** [EP-064] · **Sprint:** [SP-275] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-275.md`](../../Sprints/Closed/Sprint-SP-275.md) · **Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-275"*); was 🟠 Implemented - Not Verified 2026-12-09 (user, 2026-12-09: *"Implement SP-275"*) · **Date Requested:** 2026-12-09 (user, 2026-12-09: *"Please plan S8"*)

**Scope:** The sky fixed behind the scrolling arches, a low lit horizon, the bodies, stars and constellations (Q2, Q3); the stone lit by the sky with a floor, drop shadows away from the light, covers ≤ 15 % / ≥ 85 %, chrome by the theme (Q4); the Weave's palette by the sky (Q5); the minute clock, crossfade, twinkle, Rest, Reduce Motion, nothing drawn hidden (Q6); the sky as one VoiceOver element (Q10). AC1.

**Implemented:** `Inkwyn/Views/ArcadeSky.swift` (new): `ArcadeSkyLayer`, `SkyFrame`, `ArcadeLighting`, `SkyDescription`; `ArcadeModel.refreshSky()` / `sky` / `lighting` / `skyGeneration`, asked at `HallModel.clock()` (`SCRIVI_HALL_DATE`); `ArcadeView.swift`: the sky behind the arches, the lit stone and its shadows, covers and Weave by the sky, plates on the theme's background.

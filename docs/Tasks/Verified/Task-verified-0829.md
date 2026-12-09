# Verified Task — T-0829

**Sprint:** [SP-274] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-09** (ctest 1005/1005, Mac interop 457/457, iOS 41/41, visionOS builds, `scripts/check-*.sh` clean; the render study ruled (user, 2026-12-09: *"Looks right"*)) (user, 2026-12-09: *"Close SP-274"*).
**Archived:** 2026-12-09.

---

## ✅ T-0829 — `[Cross]` EP-064 S7: stars — the Yale Bright Star Catalogue if licensed, constellation lines only if licensed

**Epic:** [EP-064] · **Sprint:** [SP-274] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-274.md`](../../Sprints/Closed/Sprint-SP-274.md) · **Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-274"*); was 🟠 Implemented - Not Verified 2026-12-09 (user, 2026-12-09: *"Implement SP-274"*) · **Date Requested:** 2026-12-09 (user, 2026-12-09: *"Please plan S7"*)

**Scope:** The licence confirmed and recorded; ~900 stars to V ≈ 4.5 as a compiled table, precessed to date and placed for the reference; `stars: true` in `scrivi_arcade_sky`; constellation lines only with a permissive set, off by default; else no stars and the decision recorded (Q9). AC2.

**Implemented:** 904 stars to V 4.5 and 150 constellation polylines in `ArcadeSkyData.cpp`, precessed (Meeus ch. 21) and placed in `ArcadeSky.cpp` (`stars`, `constellations` on request). Licences in `third_party/README.md`, the BSD notice in `third_party/d3-celestial-LICENSE`. Tests: Meeus example 21.b within 0.0002°, Polaris at the latitude, stars only above the horizon. ⚠️ AC2's *"within 0.1° of Horizons for three bright stars"* could not be run as written: Horizons serves no catalogue stars.

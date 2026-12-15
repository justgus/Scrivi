# Verified Task — T-0868

**Sprint:** [SP-286] · **Epic:** [EP-069] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–13 on the Mac, iPad, iPhone and Linux (user, 2026-12-14: *"Live Pass Steps 1-11 pass."*; *"Live Pass Steps 12-13 pass."*); Linux App CI and Apple CI green at `0a4ca2d5` (Linux run 49450567272, both jobs); closed (user, 2026-12-14: *"Close when CI is green"*)).
**Archived:** 2026-12-14, with [SP-286]'s close (user, 2026-12-14: *"Close when CI is green"*).

---

## ✅ T-0868 — `[Cross]` EP-069 S3: The Group presenter's geometry in the core — `scrivi_group_geometry`, the Mac adopting it

**Epic:** [EP-069] · **Sprint:** [SP-286] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-286.md`](../../Sprints/Closed/Sprint-SP-286.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*); was 🟠 Implemented - Not Verified 2026-12-14 (activated 2026-12-14, user: *"Activate and implement"*) · **Date Requested:** 2026-12-14 (user, 2026-12-14: *"Verify and plan S3"*)

**Scope:** One additive endpoint with the decisions two platforms must agree on (width, step, line, carousel with hysteresis, radius, front, ring places); Catch2 tests carrying the Mac's; the Mac's `GroupGeometry` a decode of it, measured per frame (Q1, Q2; LA5).

**Reference:** the Mac's `GroupPresenter.swift:16–88` and its tests (`ScriviInteropTests.swift:11608–11633`); [EP-066] Q2.

**Implementation (🟠 Implemented - Not Verified, 2026-12-14):** `scrivi_group_geometry` (`ScriviCore/include/scrivi/scrivi.h:1039`,
`ScriviCore/src/public_api/scrivi_c_api.cpp:7339`) over `ScriviCore/src/arcade/GroupGeometry.cpp:20`: width, step, exposed, the
line's places, the carousel from a line (exposed < 0.30) and from a carousel (< 0.38), the ring's radius, and — given a rotation —
the front and each cover's offset round the ring. The Mac's `GroupGeometry` decodes it (`Inkwyn/Views/GroupPresenter.swift:36`,
`:63`; `ScriviEngine.swift:1206`, its visionOS stub `:2727`, which keeps the old values as fallbacks). **Q2 measured: one turning frame
of 20 covers costs 21 µs** (`ScriviInteropTests.swift:11636` `turnCost`), so the Mac asks the core every frame and keeps no copy.
Tests: `GroupGeometryCApiTests.cpp` (3 cases, 75 assertions); `ScriviCoreTests` all 1,013 green; the Mac's interop suite green; the
iOS tests (41 in 10 suites) green; `check-engine-stub-parity.sh` clean.

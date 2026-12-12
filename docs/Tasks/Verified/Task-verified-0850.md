# Verified Task — T-0850

**Sprint:** [SP-280] · **Epic:** [EP-068] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-12** (live pass steps 1–9 on Mac, iPad and iPhone) (user, 2026-12-12: *"All Live Pass Steps now pass."*).
**Archived:** 2026-12-12, with [SP-280]'s close (user, 2026-12-12: *"Close it"*).

---

## ✅ T-0850 — `[Apple]` The Arcade's Awakening: the Weave, and the sky rising from midnight

**Epic:** [EP-068] (appended, `[Cross]`) · **Sprint:** [SP-280] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-280.md`](../../Sprints/Closed/Sprint-SP-280.md) · **Status:** ✅ **Verified** 2026-12-12 (user, 2026-12-12: *"All Live Pass Steps now pass."*); was 🟠 Implemented - Not Verified 2026-12-12 (activated 2026-12-12) · **Date Requested:** 2026-12-12 (user, 2026-12-12: *"… on the Mac (which is finished for both the Hall and the Arcade) neither the Hall nor the Arcade have an \"Awakening\" animation. … So, perhaps the tree can \"shiver\" after it is drawn … And perhaps the Arcade \"sky\" can \"rise\" into place. Let's say it starts at mindnight, then the starry sky rotates through however many hours are between midnight and the current time.  All in 2 seconds. … This is a new Sprint, appended to the current Epic (which is now a cross)."*)

**Scope:** On the Arcade's first showing in a launch, the Weave drawn in (shared with T-0849) and the sky sweeping from today's midnight to now in 2 s (Q4), the covers' light with it. Mac reference: `ArcadeModel.refreshSky`, `ArcadeSkyLayer`, `SkyPainter`, `ArcadeLighting`.

**Implemented:** `ArcadeModel.arrive` (after the Arcade's load, `ArcadeView`), `arrival`, `arrivalDecided`; the Weave drawn in through the shared
  `DestinationWeaveLayer`. The sky: `sweepSky` asks the core for the sky at `sweepInstant(p)` — today's midnight (`midnight(before:longitude:)`:
  a reference place's local MEAN midnight from its longitude, as a reference stores no zone; else this device's) to now, easing out —
  every 1/30 s for 2 s, without a new generation (no crossfade a frame); the covers' light follows. Then now's sky. `refreshSky` waits
  while it sweeps; the sky layer waits for `arrivalDecided` so it never shows now's sky first.
  **After the first try (2026-12-12, [I-0411]):** covers decoded once, off the main thread, pre-loaded at launch (`ArcadeModel.coverArt`,
  `loadCovers`, `preload`); the arrival begins after the 0.35-s wipe; within midnight's first hour the rise starts at the midnight
  before (`sweepStart`).

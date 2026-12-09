# Verified Task — T-0827

**Sprint:** [SP-273] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-09** (ctest 997/997, iOS 41/41, visionOS builds, `scripts/check-*.sh` clean; the live pass on Mac, iPad and iPhone (every step)) (user, 2026-12-09: *"Close SP-273"*).
**Archived:** 2026-12-09.

---

## ✅ T-0827 — `[Apple]` EP-064 S6b: a Collection's plate shows its selected work's title, a carousel its front work's

**Epic:** [EP-064] · **Sprint:** [SP-273] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-273.md`](../../Sprints/Closed/Sprint-SP-273.md) · **Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-273"*); was 🟠 Implemented - Not Verified 2026-12-09 (the live pass is the user's) · **Date Requested:** 2026-12-09 (user, 2026-12-09: *"when I select an item in a collection the title of the selected work should appear either as a subtitle below the collection name or in the space between the keystone and the row or works or the carousel. In addition, a carousel should display the title of the frontmost work whether it is selected or not."*)

**Implemented:** `ArcadeView.swift` — `ArchView.shownTitle` under a Collection's name (carousel: its front; else the arch's most
recently selected work), `ArchMetrics.subtitle` so the plate keeps its height; hidden from VoiceOver.

**Scope:** `ArchView.plate` (`ArcadeView.swift`) gains a second, smaller line: a carousel's front work's title; otherwise the selected work of that arch (the most recently selected). Covers still show no titles. Q13. AC4.

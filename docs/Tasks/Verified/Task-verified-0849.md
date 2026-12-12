# Verified Task — T-0849

**Sprint:** [SP-280] · **Epic:** [EP-068] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-12** (live pass steps 1–9 on Mac, iPad and iPhone) (user, 2026-12-12: *"All Live Pass Steps now pass."*).
**Archived:** 2026-12-12, with [SP-280]'s close (user, 2026-12-12: *"Close it"*).

---

## ✅ T-0849 — `[Apple]` The Hall's Awakening: the tree and the Weave on its first showing

**Epic:** [EP-068] (appended, `[Cross]`) · **Sprint:** [SP-280] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-280.md`](../../Sprints/Closed/Sprint-SP-280.md) · **Status:** ✅ **Verified** 2026-12-12 (user, 2026-12-12: *"All Live Pass Steps now pass."*); was 🟠 Implemented - Not Verified 2026-12-12 (activated 2026-12-12) · **Date Requested:** 2026-12-12 (user, 2026-12-12: *"… on the Mac (which is finished for both the Hall and the Arcade) neither the Hall nor the Arcade have an \"Awakening\" animation. … So, perhaps the tree can \"shiver\" after it is drawn … And perhaps the Arcade \"sky\" can \"rise\" into place. Let's say it starts at mindnight, then the starry sky rotates through however many hours are between midnight and the current time.  All in 2 seconds. … This is a new Sprint, appended to the current Epic (which is now a cross)."*)

**Scope:** On the Hall's first showing in a launch, the tree's existing awakening (SP-266 Q6) and the Keep's Weave draw-in (SP-253), ~2 s; ended by a click, drag or key; none under Reduce Motion. Mac reference: `KeepModel.awaken`, `TreeMotion.awakenedAt`, `WeaveRenderer.draw(drawn:bloom:)`, `DestinationWeaveLayer`.

**Implemented:** `DestinationAwakening` (new, `Inkwyn/Views/HallTree.swift`, beside `WeaveSource`): once per launch, none under Reduce Motion,
  ended by a key, click or scroll (Mac: an event monitor) or a touch (iOS: `endsArrival`), 2.4 s. `HallModel.arrival`; `HallView`
  plays it after the Hall's load. `HallTreeLayer.run` starts the tree's existing awakening from it (a Tell's waiting awakening takes
  precedence — one plays, with its pulse); ended early, the tree is set at rest. `DestinationWeaveLayer` draws the Weave in with the
  Keep's timing (`DestinationAwakening.weave`), at 30 fps while arriving.

# Verified Task — T-0740

**Sprint:** [SP-252] · **Epic:** [EP-061] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"All steps pass on mac, ipad and iphone."*)
**Archived:** 2026-11-30.

---

## ✅ T-0740 — `[Apple]` EP-061 S6: the Awakening

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-252] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-252.md`](../../Sprints/Closed/Sprint-SP-252.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"Q1-Q11 as recommended, excluding Q10.  I need to know exactly what you mean by stand in animation.  I do want animation as the view loads.  That is explicitly specified in the Awakening\"."*)

**What:** the Keep's first presentation draws itself in — the Ground's lines drawing themselves, the Folios arriving — then rests;
later visits are quiet and emphasise what changed; input never waits; Reduce Motion shows the finished Keep (spec §3.1, S04, AC-S02).
In S6b the Weave's threads join it. ⚠️ Missing from the first S6 plan (a planning gap, caught by the user).

**Rulings:** SP-252 rounds 1–2.


**Built:** `KeepModel.awaken` / `endAwakening` / `arriving` / `loaded` — once per launch, after the Keep is read; the Ground's lines traced from the centre out over 1.6 s (`GroundRenderer` `awakening`, `trimmedPath`); the Folios arriving back to front (fade up, from 0.92 scale) from 0.35 s; ends itself at 2 s, or on a click, a drag (`select`, `beginDrag`, a tap on the Ground) or, on the Mac, a key; Reduce Motion: never plays. Tests `awakening`, `awakeningEndsAndReduceMotion`.
 ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).

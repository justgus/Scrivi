# Verified Task — T-0737

**Sprint:** [SP-253] · **Epic:** [EP-061] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"All steps pass on mac, ipad and iphone."*)
**Archived:** 2026-11-30.

---

## ✅ T-0737 — `[ScriviCore]` EP-061 S6: the Weave's network

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-253] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-253.md`](../../Sprints/Closed/Sprint-SP-253.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"Plan S6"*)

**What:** `scrivi_keep_weave` — membership-seeded (its own domain) paths of orthogonal and diagonal runs with occasional curves, mostly closed loops, some termini and offscreen continuations; junction NODES only where paths connect; each crossing with a stable over/under order (K20).

**Rulings:** SP-252 round 1 (Q2, Q7–Q9, Q11).

**Built:** `keep/KeepWeave.cpp`, `scrivi_keep_weave` — loops on a 16-cell lattice (plain, chamfered, rounded corners; most interlacing another loop), spurs (terminus, off-screen, bridge), nodes only where a spur joins, no thread along or touching another; a three-wave field ≤ 1.2 %. ctest `[weave]` 5 cases.
 ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).

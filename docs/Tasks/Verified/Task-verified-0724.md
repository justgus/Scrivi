# Verified Task — T-0724

**Sprint:** [SP-248] · **Epic:** [EP-061] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"I can verify this live pass on both platforms."*)
**Archived:** 2026-11-30.

---

## ✅ T-0724 — `[Apple]` EP-061 S3: Folios glide to where the Keep puts them

**Epic:** [EP-061] · **Status:** ✅ Verified (user, 2026-11-30: *"I can verify this live pass on both platforms."*) · **Sprint:** [SP-248] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-248.md`](../../Sprints/Closed/Sprint-SP-248.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"(a) as recommended, implement it"*)

**What:** a Folio moved by the Keep rather than a finger — a rummage push, undo / redo, Organize, a menu size or Z change — glides
there (0.25 s ease-out, no bounce); what follows a finger never lags; Reduce Motion shows the final state (AC13); admission is not
animated (Epic Q-E2).
**Built:** `KeepModel.glide` (bumped by `rummage`, `setScale` and each landed write; admission passes `glides: false`);
`KeepSurface`'s `.animation(_:value: keep.glide)`, the dragged Folio's offset exempt (`KeepView.swift`). **Tests:**
`ScriviInteropTests.swift` ("T-0722 (Q5)…" checks a push glides). ✅ Live passes on Mac, iPad and iPhone.

# Verified Tasks — T-0906, T-0907, T-0908, T-0909, T-0910

**Sprint:** [SP-296] · **Epic:** [EP-065] · **Platform:** `[Apple]` + `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-19** (user, 2026-12-19: *"Step 6 passes, close"*): live pass steps 1–6 pass on the Mac, iPad and iPhone; findings 1–5 ✅ Verified. CI green: Scrivi Apple CI at `d69a926b` (run 50578626699); ScriviCore (run 50497691058) and Linux App (run 50497691089) at `67e789fa` (not triggered by `d69a926b`).
**Archived:** 2026-12-19, with [SP-296]'s close.

---

## ✅ T-0906 — `[ScriviCore]` EP-065 S3: the polygon Ground

**Epic:** [EP-065] · **Sprint:** [SP-296] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-296.md`](../Sprints/Closed/Sprint-SP-296.md) · **Status:** ✅ Verified 2026-12-19 (user, 2026-12-19: *"Step 6 passes, close"*) · **Date Requested:** 2026-12-17

**Scope:** `scrivi_trunk_ground {seed, complexity}` → chamfered rectangles, triangles, pentagons and articulated derivatives with the Keep's drift, rotation and breathing fields; pure, deterministic; seed from the Trunk World's ID (a fixed seed before it exists) — Sprint Q7. Tests: determinism, kinds, bounds.

---

## ✅ T-0907 — `[Apple]` EP-065 S3: the corpus in the app — bindings, the Keep, search across works

**Epic:** [EP-065] · **Sprint:** [SP-296] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-296.md`](../Sprints/Closed/Sprint-SP-296.md) · **Status:** ✅ Verified 2026-12-19 (user, 2026-12-19: *"Step 6 passes, close"*) · **Date Requested:** 2026-12-17

**Scope:** Swift bindings for every `scrivi_trunk_*` endpoint, `KeepOp.setAside` / `.resume`, the Hall's `withdraw` / `unwithdraw`, `scrivi_trunk_ground`; the Keep leaves set-aside works out; search across works one at a time, streaming, cancelled by a newer query (Q1a); the core's word-list prefilter inside `scrivi_trunk_search_work` (Q1b, `[ScriviCore]`), measured; unreachable works named; a work with no index built on first need, one at a time (Q10). Interop tests.

---

## ✅ T-0908 — `[Apple]` EP-065 S3: the Scriptorium surface and camera

**Epic:** [EP-065] · **Sprint:** [SP-296] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-296.md`](../Sprints/Closed/Sprint-SP-296.md) · **Status:** ✅ Verified 2026-12-19 (user, 2026-12-19: *"Step 6 passes, close"*) · **Date Requested:** 2026-12-17

**Scope:** The Trunk built as a destination (`isBuilt`, the menu order, Discover a Story, the stationary search field); Folios for set-aside works, Fragments and Gatherings for entries, laid out chronologically by admission (Q3); pan and zoom on both axes, three levels of detail, Fit All / Focus Selection / Actual Size (Q6); the polygon Ground fixed in the viewport, no Weave, Settings ▸ Trunk (Q7); query and camera kept per device.

---

## ✅ T-0909 — `[Apple]` EP-065 S3: gathering results and occurrences

**Epic:** [EP-065] · **Sprint:** [SP-296] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-296.md`](../Sprints/Closed/Sprint-SP-296.md) · **Status:** ✅ Verified 2026-12-19 (user, 2026-12-19: *"Step 6 passes, close"*) · **Date Requested:** 2026-12-17

**Scope:** A query gathers one object per work with its occurrence count, packed by actual size, most occurrences first; non-matches recede and are not drawn while hidden; clearing restores the arrangement and camera; reduced motion cross-fades (Q4, Q5). Which matches show per work as Q2 rules. Occurrences expand to context and citation in the inspector; no Palimpsest link until S5.

---

## ✅ T-0910 — `[Apple]` EP-065 S3: admission — Set Aside…, Send a Copy…, Retain, Resume Production

**Epic:** [EP-065] · **Sprint:** [SP-296] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-296.md`](../Sprints/Closed/Sprint-SP-296.md) · **Status:** ✅ Verified 2026-12-19 (user, 2026-12-19: *"Step 6 passes, close"*) · **Date Requested:** 2026-12-17

**Scope:** Set Aside… of a whole work from a Keep tile or Shelf item, with the Hall question for a told work; Resume Production from a set-aside Folio (Q9). Set Aside… and Send a Copy… of a passage within one scene from the Manuscript — entry first, then the shared cut, one undo (Q8). Retain on a discovered occurrence; Remove from the Trunk for an entry. Undo as Epic Q15.

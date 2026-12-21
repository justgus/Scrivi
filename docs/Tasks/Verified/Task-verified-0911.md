# Verified Tasks — T-0911, T-0912, T-0913, T-0914

**Sprint:** [SP-297] · **Epic:** [EP-065] · **Platform:** `[Apple]` + `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-21** (user, 2026-12-20: *"Accept, close on green"*): live pass steps 1–7 pass on the Mac, iPad and iPhone (user, 2026-12-20: *"Live Pass Steps 1-7 all pass"*); the four deviations accepted as built. CI green at `06c32e9e`: Scrivi Apple CI (run 50806912055), Scrivi Linux App CI (run 50806911890), ScriviCore CI (run 50806911827 — its macos-latest job was cancelled with no steps run, a runner fault, and passed on rerun).
**Archived:** 2026-12-21, with [SP-297]'s close.

---

## ✅ T-0911 — `[ScriviCore]` EP-065 S4: each work's discovery profile and the scene filter

**Epic:** [EP-065] · **Sprint:** [SP-297] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-297.md`](../../Sprints/Closed/Sprint-SP-297.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-20: *"Accept, close on green"*) · **Date Requested:** 2026-12-19 (user, 2026-12-19: *"Plan S4"*)

**Scope:** `scrivi_trunk_work_profile(projectRoot)` → the work's World objects (ID, kind, name, World; kinds derived, never listed) with the scenes tied to each by edges, object-to-object edges not followed, and its ~300 most distinctive index words with counts, in one pass (Sprint Q1, Q2, Q8); `scrivi_trunk_search_work` request option `scenes?:[sceneID…]`, filtered before `total` and paging (Q6). Tests; measured on Dumas.

---

## ✅ T-0912 — `[ScriviCore]` EP-065 S4: the Discovery arrangement

**Epic:** [EP-065] · **Sprint:** [SP-297] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-297.md`](../../Sprints/Closed/Sprint-SP-297.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-20: *"Accept, close on green"*) · **Date Requested:** 2026-12-19 (user, 2026-12-19: *"Plan S4"*)

**Scope:** `scrivi_trunk_discover` — pure: relational affinity by shared object ID weighted by rarity, lexical by tf-idf cosine (entries tokenized by the Trunk's tokenizer), chance from a seed; returns the order (Q4a) or positions (Q4b) as ruled (Q1–Q4). Tests: deterministic per seed, new seed changes it, shared identity outranks shared name, an object sharing nothing still placed, weights at 0.

---

## ✅ T-0913 — `[Apple]` EP-065 S4: Organization, Recompose… and the weights

**Epic:** [EP-065] · **Sprint:** [SP-297] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-297.md`](../../Sprints/Closed/Sprint-SP-297.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-20: *"Accept, close on green"*) · **Date Requested:** 2026-12-19 (user, 2026-12-19: *"Plan S4"*)

**Scope:** Bindings for the profile, discover and the `scenes` option; profiles read one work at a time off the main thread, kept for the launch, refreshed when a work changes, an unreachable work said (Q8); Discovery (default), Chronological, Literary Origin in the View menu and on iOS; Recompose… (Q3, Q5); Settings ▸ Trunk's three weights, 50 / 30 / 20, in Restore Trunk Defaults (Q9); mode and seed per device, nothing undoable (Q10). Interop tests.

---

## ✅ T-0914 — `[Apple]` EP-065 S4: World criteria and Discover Related Material…

**Epic:** [EP-065] · **Sprint:** [SP-297] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-297.md`](../../Sprints/Closed/Sprint-SP-297.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-20: *"Accept, close on green"*) · **Date Requested:** 2026-12-19 (user, 2026-12-19: *"Plan S4"*)

**Scope:** The Criteria control beside the search field: World objects the surface references, by kind and World, as removable tokens; alone they narrow the surface (AND), with a query they restrict the search to their scenes (Q6). Discover Related Material… on a Folio's or entry's menu: only what shares World objects with it, most related first, a banner, Clear returns (Q7). Criteria and the related-to object persist per device (Q10). Interop tests.

---

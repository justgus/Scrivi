# Verified Task — T-0799

**Sprint:** [SP-267] · **Epic:** [EP-064] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-06** (ctest 974/974 (10 `[arcade]` cases), Mac interop 431/431 (4 `ArcadeInteropTests`), iOS 41/41; the four deviations accepted (user, 2026-12-06: *"Accept all four"*); ⚠️ Linux not built and CI not checked, nothing committed at the close; no UI yet (S2)) (user, 2026-12-06: *"Verify and close"*)
**Archived:** 2026-12-06.

---

## ✅ T-0799 — `[ScriviCore]` EP-064 S1: Collections — ops, inverses, History

**Epic:** [EP-064] · **Sprint:** [SP-267] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-267.md`](../../Sprints/Closed/Sprint-SP-267.md) · **Status:** ✅ **Verified** 2026-12-06 (user, 2026-12-06: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-05 (active 2026-12-05, user: *"Implement SP-267"*) · **Date Requested:** 2026-12-05 (user, 2026-12-05: *"As recommended, plan S1"*)

**What:** `scrivi_arcade_collections` and `scrivi_arcade_collection_apply(op)`, which returns the result plus `inverse`. The ops: create, rename, describe, add, removeMember, reorder, move (both memberships in one write), copy, delete (members untouched), restore and batch (all or nothing). A refused op writes nothing. Each op writes the Collection's History; ownership is `createdBy` (Sprint Q10; A4).

**Where:** Core: `src/arcade/` (a Collection store), `scrivi_c_api.cpp`, `scrivi.h`; core tests for every op, its inverse, and refusal.

**Built (2026-12-05):** `src/arcade/ArcadeCollections.{hpp,cpp}` (pure: every op with its inverse; `batch` all or nothing on a copy); `scrivi_arcade_collections`, `scrivi_arcade_collection_apply`; each changed Collection is written with a History line; `restore` of a removed work puts each membership back.

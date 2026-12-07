# Verified Task — T-0806

**Sprint:** [SP-269] · **Epic:** [EP-064] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-07** (ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0806 — `[ScriviCore]` EP-064 S3: the featured work in `arcade.json` and `hall.json` — `setFeatured`, normalization, inverses

**Epic:** [EP-064] · **Sprint:** [SP-269] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-07 (user, 2026-12-07: *"Plan S3"*)

**What:** Each Collection (in `arcade.json`) and each Hall Group (in `hall.json`) remembers its featured work, additively in the same schema versions; `setFeatured {group, work}` with its inverse; a featured work gone from its Group is replaced by its neighbour in order; Collection and Group ops' inverses restore it (Sprint Q7, Q8; A5).

**Where:** Core: `src/arcade/ArcadeArrangement.{hpp,cpp}`, `src/hall/HallStore.{hpp,cpp}`, `scrivi_c_api.cpp`, `scrivi.h` (the op lists); core tests in `ArcadeCApiTests.cpp` and the Hall's; the bindings in `ScriviEngine.swift`.

**Built (2026-12-07):** `HallGroup.featured` and `hall::refeatured` (`src/hall/HallStore.{hpp,cpp}`: carried by `tabJson`/`tabFrom`, so `restoreTab` inverses restore it; `setFeatured`; `removeFromGroup` and normalization hand the front on); `ArcadeState.featured` (`src/arcade/ArcadeArrangement.{hpp,cpp}`: parsed, written only when set, `setFeatured`, `restore {featured?}`, handed on after Collection ops, the inverse restores it, forgotten on read if not a member); the view's `featured`; contracts in `scrivi.h`. Swift: `HallArrangedTab.featured`, `HallOp.setFeatured`, `ArcadeArrangement.featured`, `ArcadeArrangeOp.setFeatured`. Core tests: one Hall, one Arcade case. ctest 982/982.

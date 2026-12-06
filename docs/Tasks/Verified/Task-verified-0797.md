# Verified Task — T-0797

**Sprint:** [SP-267] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-06** (ctest 974/974 (10 `[arcade]` cases), Mac interop 431/431 (4 `ArcadeInteropTests`), iOS 41/41; the four deviations accepted (user, 2026-12-06: *"Accept all four"*); ⚠️ Linux not built and CI not checked, nothing committed at the close; no UI yet (S2)) (user, 2026-12-06: *"Verify and close"*)
**Archived:** 2026-12-06.

---

## ✅ T-0797 — `[Cross]` EP-064 S1: the Arcade World, its kinds (`collected`, `collection`, `mark`), their home and their History

**Epic:** [EP-064] · **Sprint:** [SP-267] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-267.md`](../../Sprints/Closed/Sprint-SP-267.md) · **Status:** ✅ **Verified** 2026-12-06 (user, 2026-12-06: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-05 (active 2026-12-05, user: *"Implement SP-267"*) · **Date Requested:** 2026-12-05 (user, 2026-12-05: *"As recommended, plan S1"*)

**What:** `<appSupportRoot>/Arcade.inkwynworld` found or created on first use, under its own mutex. `objectKindHome()` (`any` | `bibliography` | `arcade`), an explicit enumeration, reported as `home` by `scrivi_list_object_kinds` beside `bibliographyOnly` (kept). The three kinds join `kAllStorableKinds`; skeletons and generic writes refuse any kind whose home is not `any`. An append-only History log per object, `history/<id>.jsonl`, and `scrivi_arcade_history`. Every app kind filter reads `home == "any"`: the Mac's `RelationTypeForm`, and Linux's Scene Inspector cards and relation types, which also fixes the `edition` leak there (Sprint Q1–Q4; A1, A2).

**Where:** Core: `ScriviCore/include/scrivi/ObjectTypes.hpp`, `src/worlds/WorldStore.cpp`, `src/objects/ObjectStore.cpp`, `src/public_api/scrivi_c_api.cpp`, `scrivi.h`. Apps: `Inkwyn/Views/Detail/RelationTypeForm.swift`, `Inkwyn/Engine/ScriviEngine.swift`, `platforms/linux/src/ObjectKindScope.*`, `SceneInspector.cpp`, `RelationTypes.cpp`.

**Built (2026-12-05):** `ObjectKindHome` / `objectKindHome()` / `objectKindHomeName` (`ObjectTypes.hpp`); `home` in `scrivi_list_object_kinds`; `WorldStore.cpp` and `ObjectStore.cpp` refuse any home but `any`; `arcadeWorld()` and `appendHistory()` (`scrivi_c_api.cpp`, the Arcade section); `scrivi_arcade_history`. The Mac filter and Linux's `ObjectKindScope` read `home == "any"`. Two older tests (`WorldTests.cpp`, `AssetCApiTests.cpp`) now read `home` too. ✅ Kinds are stored at `<World>/<subdir>/`, as the Bibliography's are, not `objects/<subdir>/` as Q2's text says — accepted (user, 2026-12-06). ⚠️ Linux not built here (CI or `scrivi-vm`).

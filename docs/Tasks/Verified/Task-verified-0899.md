# Verified Tasks — T-0899, T-0900, T-0901

**Sprint:** [SP-294] · **Epic:** [EP-065] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-17** (user, 2026-12-17: *"Verify and close"*): CI green at `ab0227db` ("SP-294 complete"): Linux App (run 50176567499); ScriviCore (run 50176567424, attempt 2 — its macOS jobs had not been given a runner); Apple CI not triggered (nothing under `Inkwyn/` changed).
**Archived:** 2026-12-17, with [SP-294]'s close.

---

## ✅ T-0899 — `[ScriviCore]` EP-065 S1: Set Aside and Resume a whole work; the Hall's withdrawal

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"Verify and close"*), on green CI.

**Epic:** [EP-065] · **Sprint:** [SP-294] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-294.md`](../Sprints/Closed/Sprint-SP-294.md) · **Status:** ✅ Verified · **Date Requested:** 2026-12-17 (user, 2026-12-17: *"Activate and plan S1"*)

**Scope:** Q1, Q2, Q7: `keep.json` `setAsideAt` and the ops `setAside` / `resume`; `hall.json` `withdrawn[]` and `withdraw` / `unwithdraw`; inverses; the reads show the new fields. Nothing in a project or edition changes. AC1.

**Implemented 2026-12-17 — 🟠 Not Verified.** `keep.json` `setAsideAt`, ops `setAside` / `resume` with exact inverses (from the surface or a Shelf slot); `hall.json` `withdrawn`, ops `withdraw` / `unwithdraw`, the inverse restoring every tab. `KeepStore`, `HallStore`, `scrivi.h`; tests `[SP-294]` in `KeepCApiTests.cpp` and `BibliographyCApiTests.cpp`. Detail: [SP-294] § Implementation.

---

## ✅ T-0900 — `[ScriviCore]` EP-065 S1: The Trunk World and `trunkEntry` — Set Aside a passage, Send a Copy, Retain

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"Verify and close"*), on green CI.

**Epic:** [EP-065] · **Sprint:** [SP-294] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-294.md`](../Sprints/Closed/Sprint-SP-294.md) · **Status:** ✅ Verified · **Date Requested:** 2026-12-17 (user, 2026-12-17: *"Activate and plan S1"*)

**Scope:** Q3–Q5, Q7: `<appSupport>/Trunk.inkwynworld` on first use; `ObjectKindHome::trunk`; `trunkEntry` with mode, provenance, text (none when retained), note; `scrivi_trunk_admit` / `_list` / `_get` / `_remove` / `_restore` / `_history`. AC2.

**Implemented 2026-12-17 — 🟠 Not Verified.** `trunkEntry` (home `trunk`), `<appSupport>/Trunk.inkwynworld`, `scrivi_trunk_admit` / `_list` / `_get` / `_remove` / `_restore` / `_history`; tests `TrunkCApiTests.cpp`. Detail: [SP-294] § Implementation.

---

## ✅ T-0901 — `[ScriviCore]` EP-065 S1: The spike — following a passage through later edits

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"Verify and close"*), on green CI.

**Epic:** [EP-065] · **Sprint:** [SP-294] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-294.md`](../Sprints/Closed/Sprint-SP-294.md) · **Status:** ✅ Verified · **Date Requested:** 2026-12-17 (user, 2026-12-17: *"Activate and plan S1"*)

**Scope:** Q6: a probe tool carries each insertion's span through its scene's later diffs on copies of the Dumas and 100,000-event histories; time, memory, how spans end; unit cases; the go / fallback decision for S2. AC3.

**Implemented 2026-12-17 — 🟠 Not Verified.** `tools/PassageTracker.hpp`, `tools/scrivi_passage_spike.cpp`, unit cases `PassageTrackerTests.cpp`. Dumas 0.69 s, 100,000 events 3.6 s, no memory beyond the load: **GO** for S2. Found [I-0424]. Detail: [SP-294] § Implementation.

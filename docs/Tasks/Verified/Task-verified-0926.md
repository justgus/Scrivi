# Verified Tasks — T-0926, T-0927, T-0928, T-0929

**Sprint:** [SP-301] · **Epic:** [EP-065] · **Platform:** `[Apple]` + `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-21** (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*): live pass steps 1–9 pass on the Mac, iPad and iPhone. CI green at `4d4977da`: Scrivi Apple CI (run 50954059616), Scrivi Linux App CI (run 50954059831), ScriviCore CI (run 50954059568, attempt 2: the first had both Mac jobs cancelled before a step ran).
**Archived:** 2026-12-21, with [SP-301]'s close.

---

## ✅ T-0926 — `[ScriviCore]` EP-065 S7: following a passage, and the Mosaic's two new acts

**Epic:** [EP-065] · **Sprint:** [SP-301] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-301.md`](../../Sprints/Closed/Sprint-SP-301.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S7"*)

**Scope:** `scrivi_trunk_follow(projectRoot, passages)`: each span traced through its scene's later edits along the passage's own branch, with `same`, `newer`, `gone` or `unresolved` (Sprint Q2, Q3, Q5), one read of the history for all; a tile kind `object`; ops `follow` and `adopt`; `order` refuses an `object` tile (Q9). Core tests: typing inside, before and after, deletion, split, merge, undo, two branches, several scenes.

---

## ✅ T-0927 — `[Apple]` EP-065 S7: follow, Review and Adopt

**Epic:** [EP-065] · **Sprint:** [SP-301] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-301.md`](../../Sprints/Closed/Sprint-SP-301.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S7"*)

**Scope:** Follow Its Work / Stop Following on a passage tile; the check when a Mosaic opens, in the background (Q4); the marks *Following*, *Newer revision*, *another branch* and the three unresolved ones (Q5); Review… with both wordings, Adopt and Keep Mine (Q6). Interop tests.

---

## ✅ T-0928 — `[Apple]` EP-065 S7: World-object tiles in Mosaics

**Epic:** [EP-065] · **Sprint:** [SP-301] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-301.md`](../../Sprints/Closed/Sprint-SP-301.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S7"*)

**Scope:** Add World Object… in the Mosaic's bar (Q7); the tile by reference, its read-only look, *Not available* (Q8); connected like any tile, never in the order, no World edge made (Q9). Kinds from the core's list, never restated. Interop tests.

---

## ✅ T-0929 — `[Apple]` EP-065 S7: profiling Mosaics with World objects (C-02)

**Epic:** [EP-065] · **Sprint:** [SP-301] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-301.md`](../../Sprints/Closed/Sprint-SP-301.md) · **Status:** ✅ Verified 2026-12-21 (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S7"*)

**Scope:** 200 tiles with 100 World objects from a copy of the Dumas Worlds and 50 following passages: opening, panning, a look, the newer-revision check, Release and Debug (Q11); the figures in the Sprint's record; anything too slow deferred openly.

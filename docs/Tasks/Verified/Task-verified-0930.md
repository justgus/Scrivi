# Verified Tasks — T-0930, T-0931, T-0932, T-0933, T-0934

**Sprint:** [SP-302] · **Epic:** [EP-065] · **Platform:** `[Apple]` + `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-22** (user, 2026-12-22: *"Live Pass Steps 1-11 all pass.  1 Finding"*; *"Step 12 is verified."*; *"Close SP-302"*): live pass steps 1–12 pass on the Mac, iPad and iPhone. CI at `42f8764e`: Scrivi Apple CI ✅ (run 51145030530); the core and Linux are unchanged since `7021b771`: Scrivi Linux App CI ✅ (run 51118450409), ScriviCore CI (run 51118450786) ✅ on both Ubuntu jobs and on macOS with sanitizers. ⚠️ Its plain macos-latest job never ran: GitHub cancelled it four times for want of a machine; closed without it by the user (✅ it passed later that day, run 51118450786 attempt 5).
**Archived:** 2026-12-22, with [SP-302]'s close.

---

## ✅ T-0930 — `[ScriviCore]` EP-065 S8: a new work from a Mosaic's order

**Epic:** [EP-065] · **Sprint:** [SP-302] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-302.md`](../../Sprints/Closed/Sprint-SP-302.md) · **Status:** ✅ Verified 2026-12-22 (user, 2026-12-22: *"Close SP-302"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S8"*)

**Scope:** `scrivi_mosaic_begin` (Sprint Q2–Q5, Q8, Q13–Q15): the ordered passages as scenes, notes as outlines, tags and To Dos, and chapters of a new project, World links carried by reference, a preview that writes nothing, and a failure that leaves nothing; `origin` on `scrivi.scene.v1`, carried through every rewrite (Q6); the History's first act. Core tests.

---

## ✅ T-0931 — `[Apple]` EP-065 S8: Begin a Story… and its sheet

**Epic:** [EP-065] · **Sprint:** [SP-302] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-302.md`](../../Sprints/Closed/Sprint-SP-302.md) · **Status:** ✅ Verified 2026-12-22 (user, 2026-12-22: *"Close SP-302"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S8"*)

**Scope:** Begin a Story… by name in the Mosaic's bar (Q1); New Project's sheet with the Mosaic's name, the counts and what is left out (Q7); access to the sources and Worlds; admission to the Keep without opening the manuscript (Q10); failure and skipped links told (Q5, Q8). Interop tests.

---

## ✅ T-0932 — `[Apple]` EP-065 S8: the ceremony from Mosaic to Folio

**Epic:** [EP-065] · **Sprint:** [SP-302] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-302.md`](../../Sprints/Closed/Sprint-SP-302.md) · **Status:** ✅ Verified 2026-12-22 (user, 2026-12-22: *"Close SP-302"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S8"*)

**Scope:** The approved choreography (T15): tiles apart and fading, the Keep, the tiles gathering in order and proportion, dissolving into the real Folio (Q9); ended by a click, tap or key; none under Reduce Motion (Q10).

---

## ✅ T-0933 — `[Apple]` EP-065 S8: where a scene came from

**Epic:** [EP-065] · **Sprint:** [SP-302] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-302.md`](../../Sprints/Closed/Sprint-SP-302.md) · **Status:** ✅ Verified 2026-12-22 (user, 2026-12-22: *"Close SP-302"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Plan S8"*)

**Scope:** One read-only line in the scene's Inspector from its `origin`, with See It in the Spyglass (Q6); a source that cannot be reached keeps the line and says so. Interop tests.

---

## ✅ T-0934 — `[Apple]` + `[ScriviCore]` EP-065 S8: tags and To Dos on a Mosaic's tiles

**Epic:** [EP-065] · **Sprint:** [SP-302] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-302.md`](../../Sprints/Closed/Sprint-SP-302.md) · **Status:** ✅ Verified 2026-12-22 (user, 2026-12-22: *"Close SP-302"*) · **Date Requested:** 2026-12-21 (user, 2026-12-21: *"Keep all three.  We might as well also figure something out for To Do's as well."*)

**Scope:** The op `annotate`, `tags` and `todo` on a passage or note tile (Sprint Q14, Q15); Tags and To Dos… on the tile's menu and the selection's bar, with the source scene's tags as suggestions; the marks on the tile. Carrying them, and notes as outlines (Q13), into the new work is [T-0930]'s. Core and interop tests.

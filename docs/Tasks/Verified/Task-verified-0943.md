# Verified Tasks — T-0943, T-0944, T-0945, T-0946

**Sprint:** [SP-305] · **Epic:** [EP-070] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-23** (user, 2026-12-23: *"Verify and close"*): the live pass passes on Linux. CI at `3bcd6188`: Linux App CI and both ubuntu jobs of ScriviCore CI are green; ⚠️ closed without waiting for its two macOS jobs (user: *"close without the Mac jobs"*): `macos-latest` passed after the close; `macos-latest (sanitizers)` got no machine and was cancelled. On the user's Mac: core tests 1082/1082 at `3bcd6188`; the Mac app suite 504/505 (Replace All, [T-0950]).
**Archived:** 2026-12-23, with [SP-305]'s close.

---

## ✅ T-0943 — `[Linux]` EP-070 S2: a selection to the Trunk from the manuscript

**Epic:** [EP-070] · **Sprint:** [SP-305] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** Set Aside to the Trunk and Send a Copy to the Trunk for a selection in one scene, across scenes and across chapters: one entry, saved first, then the cut, taken back if the cut fails; the Edit menu (Q1, Q2).

---

## ✅ T-0944 — `[Linux]` EP-070 S2: a Trunk entry follows Undo and Redo

**Epic:** [EP-070] · **Sprint:** [SP-305] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** The entry leaves the Trunk when the undo of its cut has landed, and returns with Redo; a refused undo changes neither (Q4).

---

## ✅ T-0945 — `[Linux]` EP-070 S2: whole scenes and chapters to the Trunk from the Navigator

**Epic:** [EP-070] · **Sprint:** [SP-305] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** Both commands on scene and chapter rows; the only scene or chapter: Set Aside refused with a message, Send a Copy works (Q2, Q5).

---

## ✅ T-0946 — `[Linux]` EP-070 S2: the manuscript's right-click menu

**Epic:** [EP-070] · **Sprint:** [SP-305] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md) · **Status:** ✅ Verified 2026-12-23 (user, 2026-12-23: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** Cut, Copy, Paste and Select All through the guarded commands in place of Qt's own menu, with the two Trunk commands; first, reproduce the unguarded Cut and Delete (Q3).

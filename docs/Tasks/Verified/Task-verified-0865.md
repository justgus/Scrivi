# Verified Task — T-0865

**Sprint:** [SP-285] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-285 Live Pass passes all Steps (1-10)."*); Linux App CI green at `c4dc9a2a` (run 49371257226, both jobs); closed (user, 2026-12-14: *"Close when CI is green"*)).
**Archived:** 2026-12-14, with [SP-285]'s close (user, 2026-12-14: *"Close when CI is green"*).

---

## ✅ T-0865 — `[Linux]` EP-069 S2: Dragging — Move / Copy / Cancel, reorder, an arch of its own, converging

**Epic:** [EP-069] · **Sprint:** [SP-285] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-285.md`](../../Sprints/Closed/Sprint-SP-285.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*); was 🟠 Implemented - Not Verified 2026-12-14 (activated 2026-12-14, user: *"Activate and implement"*) · **Date Requested:** 2026-12-14 (user, 2026-12-14: *"Plan S2"*)

**Scope:** A `QDrag` inside the Arcade with the Mac's zones, drawn while dragging; Move / Copy / Cancel; New Collection named on converging; Rename / Describe; one Undo each (Q3, Q4; LA4).

**Implementation (2026-12-14):** `ArcadeArrange.cpp`: a `QDrag` (`kArcadeMime`) from a press on a cover or plate; `targetAt` gives the Mac's zones (edges `max(18, 16 %)`, into by the members' mid-points, onto a work standing alone, below every arch), drawn by `paintHint` and spoken through the surface's accessible description; the Weave held under the target. `drop`: a reorder and an arch moved ask nothing; out of a Collection asks Move / Copy / Cancel (`askMoveCopy`); converging asks a name and description (`askNewCollection`, suggested from the target's title). Rename… / Describe… through `askText`.

**Reference:** the finished Mac Arcade as EP-064 left it (`ArcadeModel.swift`, `ArcadeView.swift`), [SP-268] / [SP-269]; the Linux Hall's [SP-281] (`HallArrange.cpp`).

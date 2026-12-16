# Verified Task — T-0879

**Sprint:** [SP-289] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–10 (user, 2026-12-15: *"Live Pass Steps 1-10 pass."*; step 11 dropped), the Mac/iPad/iPhone reader text and the drop shadow (user, 2026-12-15: *"tested and passed."*); CI green: Linux App at `69428b90` (run 49672901153), Apple at `342db8cb`, ScriviCore at `7d3c00be`; closed (user, 2026-12-15: *"Close SP-289"*)).
**Archived:** 2026-12-15, with [SP-289]'s close (user, 2026-12-15: *"Close SP-289"*).

---

## ✅ T-0879 — `[Linux]` EP-069 S6a: The marks in the Linux Reader — commands, popup with History, Undo, side tabs, Marks list

**Epic:** [EP-069] · **Sprint:** [SP-289] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-289.md`](../../Sprints/Closed/Sprint-SP-289.md) · **Status:** ✅ Verified 2026-12-15 — was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15, user: *"Activate and implement"*) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Plan S6"*)

**Scope:** The mark commands and shortcuts (right-click menu, a Marks toolbar button); the popup with kind, note, label, Copy Excerpt, Delete and History; Undo per window on the core's inverses; a mark shown in the work's other window; the side-tab strip on `scrivi_cluster_positions` (bound here); the Marks list; Next / Previous Mark; AT-SPI names (Q5–Q7; LA10, LA15).

**Reference:** The Mac's `ArcadeMarks.swift`; [SP-272] Q8–Q12, Q14.

**Implementation (🟠 Implemented - Not Verified, 2026-12-15)** (`ArcadeReader.cpp`): `markMenu` (`:1200`) from the right-click menu in every
host and a **Marks** toolbar button; the shortcuts of Q5; `make` (`:1082`, the same kind on the same passage is the one already
there); per-window `undoMark` / `redoMark` (`:1146`) on the core's inverses; `reloadMarks` (`:1045`) redraws every window of the
work; the popup `inspect` (`:1227`: kind at once, note and label kept on close, Copy Excerpt, History, Delete; a choice first when
several marks are there); the side tabs `MarkTabs` (`:603`: pitch 28, `scrivi_cluster_positions` on fractions × 10⁶, a cluster opens
a menu, each tab's accessible name the Mac's spoken text); the Marks list `showMarks` (`:1342`) with its kind filter; `stepMark`
(`:1169`). Tests: `arcade_smoke` §17, `arcade_reader_smoke` §6.

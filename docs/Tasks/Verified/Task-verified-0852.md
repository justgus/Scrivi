# Verified Task — T-0852

**Sprint:** [SP-281] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-12** (live pass steps 1–10 on Linux, Mac, iPad and iPhone) (user, 2026-12-12: *"Steps 7 and Step 9 now pass on Linux, Mac, iPad and iPhone.  All Steps pass on all platforms."*).
**Archived:** 2026-12-12, with [SP-281]'s close (user, 2026-12-12: *"Close it"*).

---

## ✅ T-0852 — `[Linux]` EP-068 S3: Drag and Groups in the Hall, with a command for every gesture

**Epic:** [EP-068] · **Sprint:** [SP-281] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-281.md`](../../Sprints/Closed/Sprint-SP-281.md) · **Status:** ✅ **Verified** 2026-12-12 (user, 2026-12-12: *"Steps 7 and Step 9 now pass on Linux, Mac, iPad and iPhone.  All Steps pass on all platforms."*); was 🟠 Implemented - Not Verified 2026-12-12 (🟡 Active 2026-12-12) · **Date Requested:** 2026-12-12 (user, 2026-12-12: *"plan S3"*)

**Scope:** Drag between / onto / out of an open Group on the `QListWidget` grid (its drop positions); naming on a drop and **Group with…**; the Group cell (up to three overlapping covers, name, "*n* editions") opened in place on a band; **Remove from Group**, **Move Earlier / Later** (Ctrl+Shift+Left / Right), **Open / Close Group**, **Rename Group…**, **Ungroup** on the context and destination menus; AT-SPI names (SP-281 Q1, Q3–Q5).

**Implemented:** `HallGrid` (`HallSurface.cpp`) drags a cell and draws the drop — a line between, a frame onto — from `HallSurface::zoneFor` (the Mac's `HallDrop`: outer quarters between, the middle onto; a member takes only onto; Groups never nest); `drop` reorders, asks a name and groups (the target's title, or the Group's name), or takes a member out where it lands; the naming runs after the drag ends. A Group is one cell (`groupCover`: up to three covers, the name, "*n* editions"); Return / double-click opens it in place, its members following on a faint band, each read "…, in *Group*". `addArrangeCommands`: Remove from Group; Open / Close Group, Rename Group…, Ungroup; Group with…; Move Earlier / Later (Ctrl+Shift+Left / Right, also as keys on the grid) — on a cover's and a Group's menu and in the destination menu.

**Reference:** the Mac's Hall as [SP-264] left it (LH10, LH11).

# Verified Task — T-0853

**Sprint:** [SP-281] · **Epic:** [EP-068] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-12** (live pass steps 1–10 on Linux, Mac, iPad and iPhone) (user, 2026-12-12: *"Steps 7 and Step 9 now pass on Linux, Mac, iPad and iPhone.  All Steps pass on all platforms."*).
**Archived:** 2026-12-12, with [SP-281]'s close (user, 2026-12-12: *"Close it"*).

---

## ✅ T-0853 — `[Cross]` EP-068 S3: Organize… and Find… in the Hall

**Epic:** [EP-068] · **Sprint:** [SP-281] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-281.md`](../../Sprints/Closed/Sprint-SP-281.md) · **Status:** ✅ **Verified** 2026-12-12 (user, 2026-12-12: *"Steps 7 and Step 9 now pass on Linux, Mac, iPad and iPhone.  All Steps pass on all platforms."*); was 🟠 Implemented - Not Verified 2026-12-12 (🟡 Active 2026-12-12) · **Date Requested:** 2026-12-12 (user, 2026-12-12: *"plan S3"*)

**Scope:** Organize… for the shown tab (Told, Title, Form, Length; direction; Spacing — the cover width and gap from the Mac's table), one Undo; the Find bar (Ctrl+F; Return / Ctrl+G, Shift+Return / Ctrl+Shift+G; Escape), non-matches receding, matching by `hallFind` (SP-281 Q6, Q7). **Added (Q9):** *Group each work's editions, the latest on top* — a `groupEditions` option on the core's `organize` (`workID` into `HallEdition`), its checkbox in Organize… on Linux and the Mac.

**Implemented:** Core — `HallEdition.workID` (from `workID` in the C ABI), `groupEditions(...)` in `HallStore.cpp`, called by `organize` when the op says `groupEditions`; a core test (three sections). Mac — `HallOp.organize(…, groupEditions:)`, `HallModel.organize(…, groupEditions:)`, the checkbox in `HallOrganizeSheet`; an interop test. Linux — Organize… (`askOrganize`: Order by, Order named for the key, the checkbox off each time, Spacing) as one batch with `setSpacing`; the grid's cover size and gap from the spacing (`coverSize` / `gapFor`: 130/150/180 wide, 18/28/44). **Q10–Q13 (2026-12-12, after live-pass steps 7 and 9 failed):** each tab remembers its Order by, direction and the box in the shared `hall.json`, and both platforms' Organize… open on them; *Manual* first (keeps the order); a hand arrangement turns the tab to Manual (Remove from Group / Ungroup also untick the box); the order stands for a new Tell; one Undo restores both. Find… — a bar above the grid (`hallFind`), the non-matches greyed, Next / Previous choosing and scrolling (Return, Shift+Return, Ctrl+G, Ctrl+Shift+G through Edit ▸ Find in the Hall), Escape or Done ends it; leaving the Hall ends it.

**Reference:** the Mac's Hall as [SP-264] left it (LH10, LH11).

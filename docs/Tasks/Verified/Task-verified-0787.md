# Verified Task — T-0787

**Sprint:** [SP-264] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-04** (the live pass complete on Mac, iPad and iPhone (steps 1–14); core 955 test cases, the Mac interop suite 419/419, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-04: *"Verify and close"*)
**Archived:** 2026-12-04.

---

## ✅ T-0787 — `[Apple]` EP-063 S4: Organize… and Find… in the Hall

**Epic:** [EP-063] · **Sprint:** [SP-264] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-264.md`](../../Sprints/Closed/Sprint-SP-264.md) · **Date Requested:** 2026-12-04 (user, 2026-12-04: *"Plan S4"*)

**Status:** ✅ **Verified** 2026-12-04 (user, 2026-12-04: *"Verify and close"*); implemented 2026-12-04 (user, 2026-12-04: *"Please complete the implementation of SP-264"*). Built: `HallOrganizeSheet` and `HallFindBar` in `Inkwyn/Views/HallView.swift`; ⌘F in `HallSurface`; Organize… and Find… in the destination menu (`KeepView.swift`). Ruled by SP-264 Q1–Q14 (as recommended).

**What:** Organize… (the shown tab's order by Told, Title, Form or Length, either direction; the spacing) as one undoable step. Find…:
a search field over the grid; non-matches recede, nothing moves; step through the matches; never saved (H10; Sprint Q9, Q10).

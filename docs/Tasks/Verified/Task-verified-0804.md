# Verified Task — T-0804

**Sprint:** [SP-268] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 980/980 (16 `[arcade]` cases), Mac interop 432/432, iOS 41/41; D1–D3 accepted and the live pass steps 1–15 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ visionOS fails on pre-existing errors outside the Arcade, Linux not built and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0804 — `[Apple]` EP-064 S2: Organize…, Find… and Settings ▸ Arcade

**Epic:** [EP-064] · **Sprint:** [SP-268] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-268.md`](../../Sprints/Closed/Sprint-SP-268.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-06 (active 2026-12-06, user: *"Implement SP-268"*) · **Date Requested:** 2026-12-06 (user, 2026-12-06: *"Plan S2"*)

**What:** Organize… orders the arches by Manual, Title, Author, Date Added or Size, ascending or descending, with three spacings, in one Undo; Find… (⌘F) recedes non-matches without moving anything and steps through the matches. Settings ▸ Arcade: Weave (Activity, Density, Responsiveness) and Arches (Spacing), with a scoped Restore Defaults (Sprint Q13, Q14; A6, A14 in part).

**Where:** App: `ArcadeModel.swift`, `ArcadeView.swift`, the Settings view beside `HallSettingsView` (`Inkwyn/Views/HallTree.swift`).

**Built (2026-12-06):** `ArcadeOrganizeSheet` (five keys, ascending/descending, spacing), `ArcadeFindBar` (⌘F, ⌘G / ⇧⌘G, non-matches recede, Escape), `ArcadeSettingsView` in Settings ▸ Arcade (`AuthorshipViews.swift`; the Mac Settings window 460 → 520 wide), with Restore Arcade Defaults.

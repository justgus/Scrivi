# Verified Task — T-0819

**Sprint:** [SP-271] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-08** (ctest 990/990, Mac interop 447/447, iOS 41/41, visionOS builds, no warnings; the live pass steps 1–12 on Mac, iPad and iPhone (user, 2026-12-08: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone. …"*), with I-0399 and I-0400 (user, 2026-12-08: *"Both fixes pass on Mac, iPad and iPhone"*); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-08: *"Close SP-271"*)
**Archived:** 2026-12-08.

---

## ✅ T-0819 — `[Apple]` EP-064 S5: the Arcade's side — the ribbon, Read / Resume / Restart / Mark as Read, Open for Reference, Last Accessed

**Epic:** [EP-064] · **Sprint:** [SP-271] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-271"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"We are working EP-064 and just closed SP-0270.  Next is planning for S5.  Please begin."*)

**Scope:** The ribbon (Q12) on every appearance; click to resume; double-click / Return to Read; the menu's Read / Resume, Open for Reference, Restart, Mark as Read / Unread (following the selection), Open in <app> (Q13); the protected sheet; Read disabled for a missing document; Organize…'s Last Accessed; VoiceOver. AC4. See [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md).

**Implemented 2026-12-08:** `ArcadeModel.swift` (`read`, `saveReading`, `mark`, `openExternally`, `externalName`, the ribbon's VoiceOver phrase), `ArcadeView.swift` (`ArcadeRibbon`, double-click and Return, the menu, the protected alert, Quick Look and the full-screen Reader on iOS, Organize…'s Last Accessed). See the Sprint's Progress.

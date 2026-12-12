# Verified Task — T-0845

**Sprint:** [SP-278] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-11** (live pass steps 1–14 on `scrivi-vm` (user, 2026-12-11: *"Live Pass Steps 1-13 pass."*; step 14: *"The additions show and are generated in the Hall."*); Linux smokes on `scrivi-vm`; CI green — Linux on `4de86fd` and `fcf106d`) (user, 2026-12-11: *"Close and plan"*).
**Archived:** 2026-12-11.

---

## ✅ T-0845 — `[Linux]` EP-068 S2: Edition History… and Literary Information…

**Epic:** [EP-068] · **Sprint:** [SP-278] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-278.md`](../../Sprints/Closed/Sprint-SP-278.md) · **Status:** ✅ **Verified** 2026-12-11 (user, 2026-12-11: *"Close and plan"*); was 🟠 Implemented - Not Verified 2026-12-11 (activated 2026-12-11; user: *"activate and implement SP-278"*) · **Date Requested:** 2026-12-11 (user, 2026-12-11: *"Plan S2"*)

**Scope:** Edition History…: the work's editions oldest first (ordinal, told/admitted date, source, words), Enter or double-click reads, and whether its project is on this device. Literary Information…: the edition's record, read-only, in the Mac's sections. Mac reference: `EditionHistorySheet`, `LiteraryInformationSheet`, `HallModel.history` / `ordinalEdition` / `toldVerb` / `words` / `formatName`.

**Implemented:** `EditionHistoryDialog`, `LiteraryInformationDialog` and the text helpers (`HallText`) in the new header-only `platforms/linux/src/HallDialogs.hpp`; `HallSurface::history` / `ordinalEdition` / `showHistory` / `showInformation`.

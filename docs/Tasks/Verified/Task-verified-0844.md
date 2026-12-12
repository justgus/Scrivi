# Verified Task — T-0844

**Sprint:** [SP-278] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-11** (live pass steps 1–14 on `scrivi-vm` (user, 2026-12-11: *"Live Pass Steps 1-13 pass."*; step 14: *"The additions show and are generated in the Hall."*); Linux smokes on `scrivi-vm`; CI green — Linux on `4de86fd` and `fcf106d`) (user, 2026-12-11: *"Close and plan"*).
**Archived:** 2026-12-11.

---

## ✅ T-0844 — `[Linux]` EP-068 S2: Add a Completed Work…, Make a Working Copy…, and reading a PDF or ePub original

**Epic:** [EP-068] · **Sprint:** [SP-278] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-278.md`](../../Sprints/Closed/Sprint-SP-278.md) · **Status:** ✅ **Verified** 2026-12-11 (user, 2026-12-11: *"Close and plan"*); was 🟠 Implemented - Not Verified 2026-12-11 (activated 2026-12-11; user: *"activate and implement SP-278"*) · **Date Requested:** 2026-12-11 (user, 2026-12-11: *"Plan S2"*)

**Scope:** The file (Q1: a first question — *A File…* / *A Scrivener Project Folder…*, as Import ▸ Scrivener Project…), then a dialog filled from `bibliographyAdmit(preview)`: Title, Subtitle, Authors (the default pen name first), Form, Words, *Make a working copy* for a read work; a PDF or ePub kept as it is; *Admit Again* for one already admitted; the notes after. *Make a Working Copy…* on a readable admitted cover with no project here. *Read this Work* on a PDF or ePub: a temporary copy in the desktop's viewer (Q5). Mac reference: `AdmitSheet`, `presentAddCompletedWork`, `makeWorkingCopy`, `readOriginal`.

**Implemented:** `HallSurface::addCompletedWork` / `admit` / `makeWorkingCopyOf` / `readOriginal` (`platforms/linux/src/HallSurface.cpp`); `AdmitDialog` (`HallDialogs.hpp`); the window opens a working copy on `workingCopyMade` (`LandingWindow.cpp`). Double-click or Return on a PDF/ePub cover now reads its original.

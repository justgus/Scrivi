# Verified Task — T-0846

**Sprint:** [SP-278] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-11** (live pass steps 1–14 on `scrivi-vm` (user, 2026-12-11: *"Live Pass Steps 1-13 pass."*; step 14: *"The additions show and are generated in the Hall."*); Linux smokes on `scrivi-vm`; CI green — Linux on `4de86fd` and `fcf106d`) (user, 2026-12-11: *"Close and plan"*).
**Archived:** 2026-12-11.

---

## ✅ T-0846 — `[Linux]` EP-068 S2: The shared export path, Export Work ▸ and Export Bibliography ▸

**Epic:** [EP-068] · **Sprint:** [SP-278] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-278.md`](../../Sprints/Closed/Sprint-SP-278.md) · **Status:** ✅ **Verified** 2026-12-11 (user, 2026-12-11: *"Close and plan"*); was 🟠 Implemented - Not Verified 2026-12-11 (activated 2026-12-11; user: *"activate and implement SP-278"*) · **Date Requested:** 2026-12-11 (user, 2026-12-11: *"Plan S2"*)

**Scope:** Q2: `EditorShell::exportManuscript`'s save dialog, format dispatch and PDF moved into one `exportDocument` that the manuscript, Export Work and Export Bibliography all call; Q3's delayed progress. Export Work ▸ — the five formats for a read edition, *The Original…* for an admitted one (only that for a PDF or ePub). Export Bibliography ▸ — the shown pen name, or all. Mac reference: `exportDocument`, `exportWork`, `exportOriginal`, `exportBibliography`.

**Implemented:** New header-only `platforms/linux/src/DocumentExport.hpp` (`exportDocument`, `exportExtension`, `exportFilter`, `progressAfterDelay`); `EditorShell::exportManuscript` now calls it; `HallSurface::exportWork` / `exportBibliography`. `importNotes` moved from `ScriviWindow.cpp` to `ImportNotes.hpp` so the Hall shares it.

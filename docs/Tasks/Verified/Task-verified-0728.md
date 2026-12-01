# Verified Task — T-0728

**Sprint:** [SP-250] · **Epic:** [EP-061] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"Steps 1-6 pass on the Mac, iPad and iPhone.  6 shows the glyph only where the folio has grown is correct."*)
**Archived:** 2026-11-30.

---

## ✅ T-0728 — `[ScriviCore]` EP-061 S5a: the artwork store and its History

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-250] (✅ Closed) →
[`../Sprints/Closed/Sprint-SP-250.md`](../Sprints/Closed/Sprint-SP-250.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"Plan S5"*)

**What:** `artwork/history.json` (`scrivi.artwork.v1`) and one PNG per entry in the package; additive `scrivi_artwork_commit` / `scrivi_artwork_restore` / `scrivi_artwork_history`; the project summary names the current image; each entry keeps its seed, generator version and its STROKES in stroke order (for SP-251's drawn-in appearance). Only commits create entries; a restore adds one and destroys none; travels in copies and archives (AC-K23, Epic Q4, R3).

**Rulings:** SP-250 round 1 (2026-11-30).


**Built:** `keep/ArtworkStore.cpp` — `artwork/history.json` (scrivi.artwork.v1) + `artwork/<entryID>.png`; `scrivi_artwork_history` / `_commit` / `_restore`; `project.json` `artwork` {entryID, image, mode, field, ink} → the summary's `artwork`. **Tests:** `ArtworkCApiTests.cpp` (commit, Another + restore destroys none, refusals change nothing, the archive round trip). ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).

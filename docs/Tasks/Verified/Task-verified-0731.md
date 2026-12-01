# Verified Task — T-0731

**Sprint:** [SP-251] · **Epic:** [EP-061] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"Steps 1-8 pass on the Mac, iPad and iPhone."*)
**Archived:** 2026-11-30.

---

## ✅ T-0731 — `[Apple]` EP-061 S5b: Generated Design and Cover Image

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-251] (✅ Closed) →
[`../Sprints/Closed/Sprint-SP-251.md`](../Sprints/Closed/Sprint-SP-251.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"Plan S5"*)

**What:** Generated Design — the Manuscript Identity (palette, border, sigil, texture; core describes, app draws); Cover Image — her own image, aspect-fill in the Folio's shape, title band at the foot, copied into the package. Both through Folio Artwork ▸, each change a History entry.

**Rulings:** SP-250 rounds 1–2 (2026-11-30).

**Built:** core — `scrivi_artwork_generate` style `design` (`ArtworkGlyph.cpp` `design()`: an accent border — frame, double frame, corners or a ring of dots — then a mirror-symmetric sigil; strokes carry `tone: accent`; `colour.accent`); project.json's `artwork.focus` for a cover. App — `KeepModel.newArtwork` / `commitCover` / `averageColour`, Another Symbol keeps the mode (a cover → a glyph); `FolioArtworkMenu` (D2); `CoverSheet` (Files everywhere, Photos on iPad/iPhone, drag to place the focus); a cover fills the Folio aspect-fill at its focus. **Tests:** ctest `[artwork]` (design: border first, never chosen unasked), interop `generatedDesign`, `coverImage`. ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).

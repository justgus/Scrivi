# Verified Task — T-0729

**Sprint:** [SP-250] · **Epic:** [EP-061] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"Steps 1-6 pass on the Mac, iPad and iPhone.  6 shows the glyph only where the folio has grown is correct."*)
**Archived:** 2026-11-30.

---

## ✅ T-0729 — `[ScriviCore]` EP-061 S5a: the character generator and its colour

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-250] (✅ Closed) →
[`../Sprints/Closed/Sprint-SP-250.md`](../Sprints/Closed/Sprint-SP-250.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"Plan S5"*)

**What:** `scrivi_artwork_generate` — a generated character resembling, never copying, Chinese characters / kanji: brush strokes assembled into components in CJK layouts, emitted IN STROKE ORDER, seeded in the artwork domain and versioned (same output on every platform); the colour farthest (OKLCH) from the colours of the works on this device's Keep and Shelf, readable on parchment and forest green. Opens with a 24-sample study for the user's eye. ✅ Round 3 (2026-11-30): three styles — Mixed, Kanji, Rune — at random or as the writer sets; a real-character check; quiet colours.

**Rulings:** SP-250 rounds 1–2 (2026-11-30).

**Built:** `keep/ArtworkGlyph.cpp`, `scrivi_artwork_generate` {seed, avoid?, style?}: Mixed / Kanji / Rune or random; strokes in stroke order with their outlines; the real-character table; the colour farthest (OKLab) in a quiet band. **Tests:** `ArtworkCApiTests.cpp` (determinism, bounds, colour, styles, real signatures); the three studies. ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).

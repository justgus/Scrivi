# Verified Task — T-0730

**Sprint:** [SP-250] · **Epic:** [EP-061] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-11-30** (live passes, Mac, iPad, iPhone) (user, 2026-11-30: *"Steps 1-6 pass on the Mac, iPad and iPhone.  6 shows the glyph only where the folio has grown is correct."*)
**Archived:** 2026-11-30.

---

## ✅ T-0730 — `[Apple]` EP-061 S5a: the automatic glyph, Another Symbol, drawn on the Folio; the artwork History

**Epic:** [EP-061] · **Status:** ✅ Verified · **Sprint:** [SP-250] (✅ Closed) →
[`../Sprints/Closed/Sprint-SP-250.md`](../Sprints/Closed/Sprint-SP-250.md) · **Date Requested:** 2026-11-30 (user, 2026-11-30: *"Plan S5"*)

**What:** A glyph is generated and committed at Begin a Story, at Add a Work, and once for works already on the Keep; Folio Artwork ▸ Another Symbol (commits, one History entry) and History… (Use This Design adds an entry); the art fills the Folio's cells, darker on volumes behind, a slice on the spine; Inkwyn Settings ▸ Keep ▸ Artwork ▸ Style (Any · Mixed · Kanji · Rune — round 3); title tiers readable. Mac, iPad, iPhone.

**Rulings:** SP-250 rounds 1–2 (2026-11-30).

**Built:** `KeepModel` art (`art`, `loadArt`, `giveGlyphs`, `anotherSymbol`, `restoreArtwork`, `ArtworkStyle`); `KeepArtwork.swift` (`GlyphArt` + its PNG, `FolioArtworkMenu`, `ArtworkHistorySheet`, `KeepSettingsView` / Style); the glyph on the Folio's grown cells, the volumes behind darker, the spine's slice; the title at the foot on a scrim (Q7). **Tests:** interop `automaticGlyph`, `anotherSymbolAndRestore`. ✅ Live passes: Mac, iPad, iPhone (user, 2026-11-30).

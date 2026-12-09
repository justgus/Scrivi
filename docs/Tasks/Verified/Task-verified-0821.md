# Verified Task — T-0821

**Sprint:** [SP-272] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-08** (ctest 993/993, Mac interop 452/452, iOS 41/41, visionOS builds, no warnings; the live pass on Mac, iPad and iPhone (every step), with I-0401–I-0404 verified) (user, 2026-12-08: *"Close SP-272"*).
**Archived:** 2026-12-08.

---

## ✅ T-0821 — `[Apple]` EP-064 S6: positions and highlights in the Reader's three hosts, and a selection for the readable formats

**Epic:** [EP-064] · **Sprint:** [SP-272] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-272.md`](../../Sprints/Closed/Sprint-SP-272.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-272"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"Please plan S6"*)

**Scope:** EPUB range CFIs made and resolved by the Reader's script, CSS Custom Highlights; PDF `{page, quads}` and in-memory `PDFAnnotation`s; selection in `ReaderPages` / `PagedReaderHost` (Mac drag, iOS long-press) with Find…'s match shown, highlights as a background (Q4, Q6, Q7). The original never altered. AC2.

**Implemented:** readable — `ReaderPages` / `ReaderPager` in `Inkwyn/Views/HallView.swift` gain a selection, `ReaderHighlight`s drawn behind the glyphs (a dotted underline when the mark has a note), hit-testing and VoiceOver's `spokenMarks`; `PagedReaderHost` selects by drag, double-click, Shift-click, ⌘C and a menu (Mac) and long-press-and-drag with an edit menu (iOS); a click or tap on a marked passage opens it; Find… shows its match selected. The Hall's reader gets selection and Copy only. PDF — `ArcadePDFView` and `ArcadePDFCoordinator` in `ArcadeReaderView.swift`: `{page, quads}` from the selection's lines, highlight (and underline for a noted mark) `PDFAnnotation`s in memory only, the menu, a click or tap on a mark. EPUB — `ArcadeEpubReader.swift`: the Reader's script makes and resolves range CFIs (`/6/{2(i+1)}!` + element and text steps), draws marks with CSS Custom Highlights, reports the selection as it changes (`ReaderMessages`), hit-tests marks; the menus (Mac `willOpenMenu`, iOS `buildMenu`). Interop: `ArcadeMarksInteropTests.pagerSelection`; `ArcadeReaderInteropTests.epub` extended (the CFI round trip, drawn, hit, gone to across chapters).

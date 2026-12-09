# Verified Task — T-0826

**Sprint:** [SP-273] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-09** (ctest 997/997, iOS 41/41, visionOS builds, `scripts/check-*.sh` clean; the live pass on Mac, iPad and iPhone (every step)) (user, 2026-12-09: *"Close SP-273"*).
**Archived:** 2026-12-09.

---

## ✅ T-0826 — `[Cross]` EP-064 S6b: links inside a document, underlined and followed in the Reader

**Epic:** [EP-064] · **Sprint:** [SP-273] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-273.md`](../../Sprints/Closed/Sprint-SP-273.md) · **Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-273"*); was 🟠 Implemented - Not Verified 2026-12-09 (the live pass is the user's) · **Date Requested:** 2026-12-09 (user, 2026-12-09: *"Hyperlinks in each format are shown, as in the browser, as underlined and active … External hyperlinks should open the computer's default browser. Internal hyperlinks should simply go to that id in the document."*)

**Implemented:** `ManuscriptDocx.cpp` (links and bookmarks behind `links`, set by `readOriginalText` only); `HallView.swift`
(`ReaderLinkScan`, `EditionReaderText`, `ReaderPager.link(at:)/follow`, Mac cursor and click, iOS tap, VoiceOver actions). Interop
`ArcadeMarksInteropTests.readerLinks`. EPUB unchanged (SP-271); PDF untouched, to be tried in the live pass (Q12).

**Scope:** The core keeps a `.docx`'s outside and inside links and its bookmarks in an Arcade work's `text.md` (`ManuscriptDocx.cpp:450`; Import ▸ Manuscript… unchanged). The shared paged reader (`EditionReaderText`, `HallView.swift:927`) draws links underlined and follows them: outside to the default browser, inside to the target's page; the Hall's reader too. EPUB (done in SP-271) and PDF (PDFKit) tried in the live pass. No contents menu or other surface. Q10–Q12. AC3.

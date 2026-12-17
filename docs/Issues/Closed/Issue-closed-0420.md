# Closed Issue (Not Verified) — I-0420

## I-0420: `[Cross]` In a PDF or an EPUB, a passage can be selected (and a PDF's link followed) only by the pointer

**Status:** ⚪ **CLOSED — Limit accepted (2026-12-16, user-directed)** (user, 2026-12-16: *"Accept the limit"*) — not fixed, on either platform. Was 🔴 Open, to rule: the Mac has the
same limit and its own sweep ([SP-275] Q11) did not count it. Archived with [SP-291]'s close.
**Found:** 2026-12-16, in [SP-291]'s LA15 sweep ([T-0890], Q9: gaps filed here and fixed).
**Cause:** the PDF reader selects by dragging only (`ArcadeReader.cpp`, `PdfHost::mouse`); the EPUB reader turns Shift+arrows into
page turns (`ArcadeEpub.cpp`, its key filter), and QtWebEngine has no caret browsing on. A selection is what Highlight, Note,
Quotation, Citation and Link to… act on. A PDF's links are clicked only. On the Mac, PDFKit and WebKit select by the pointer too.
**Ruling:** accepted (user, 2026-12-16: *"Accept the limit"*). Marks on a PDF or an EPUB passage are made with the pointer; every other Reader command has its keyboard way.
**Reason for Closure:** the user, 2026-12-16: *"Accept the limit"* — not a defect to fix; archived with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*).

**Sprint:** [SP-291] → [`../../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md)

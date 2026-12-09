# Verified Issues — I-0401 – I-0410

*Last Updated: 2026-12-08 — I-0401–I-0404 archived with [SP-272]'s close (user, 2026-12-08: *"Close SP-272"*).*

---

## I-0401: `[Apple]` iPhone: selecting in an EPUB turns back a page and loses the selection

**Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"I-0401, I-0403, and I-0404 are verified fixed.  I-0402 is not.  I apologize for the denial of capability.  The symptom is that, for callouts in the right hand column of a two column layout, the callout is appearing too far to the left.  I think you can avoid this problem if you put the callout at the point of the touch instead of trying to "center" it in the column."*) — was 🟠 Resolved - Not Verified 2026-12-08, in [SP-272]; [SP-272] closed (user, 2026-12-08: *"Close SP-272"*)
**Found:** 2026-12-08, [SP-272]'s live pass (user, 2026-12-08: *"1.  Sentence selection on iPhone retreats the page as soon as the selection is made and cancels the selection.  2. passes.  3. The Callout for highlighted text appears too low.  Callouts for elements found in the second column appear either in the gap or in over the wrong text.  If I create a Quotation twice over the same text it creates two quotations.  4. passes.  5. passes.  6. If you reopen a PDF that has been zoomed in, or out by at least one step (click the magnifying glass once), then an error occurs and the PDF is drawn at the farthes zoom level. [a console log] 7. passes.  8. passes.  9. passes.  10. passes.  11. passes.  12. passes."*)
**Cause (read, not seen):** the EPUB web view's swipe recognizers run alongside WebKit's own gestures, so dragging a selection's
handle to the right is also a right swipe, which turns back a page and the selection is lost. A tap at the left third while
text was selected turned back too.
**Fix:** `ArcadeEpubWebView` (iOS, `Inkwyn/Views/ArcadeEpubReader.swift`) asks `selecting` (the controller's selection is set)
and neither a swipe nor a side tap turns while text is selected; the tap only clears the selection (WebKit's own).
**Test:** none automated — a gesture on a device. The live pass.

---

## I-0402: `[Apple]` A mark's popover points below the passage, or into the column gap

**Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"jmfc.  I typed test when you popped up the new collection panel and nothing happened.  You ask for all this access that I don't want to give you and you still cannot do what you think you need to "discover" the problem,.  I-0402 passes on Mac, iPad and iPhone"*) — was 🟠 Resolved - Not Verified (third fix), in [SP-272]; [SP-272] closed (user, 2026-12-08: *"Close SP-272"*)
**Found:** 2026-12-08, [SP-272]'s live pass (user, 2026-12-08: *"1.  Sentence selection on iPhone retreats the page as soon as the selection is made and cancels the selection.  2. passes.  3. The Callout for highlighted text appears too low.  Callouts for elements found in the second column appear either in the gap or in over the wrong text.  If I create a Quotation twice over the same text it creates two quotations.  4. passes.  5. passes.  6. If you reopen a PDF that has been zoomed in, or out by at least one step (click the magnifying glass once), then an error occurs and the PDF is drawn at the farthes zoom level. [a console log] 7. passes.  8. passes.  9. passes.  10. passes.  11. passes.  12. passes."*)
**Cause:** the popover was anchored to the **whole** mark's box — every line of it united. A passage over several lines gives a
tall box, and the popover hangs from its bottom (*"too low"*); a passage running from one column into the next gives a box
spanning both, centred on the gap (*"in the gap or over the wrong text"*). The same in all three formats.
**Fix:** the popover points at **the line clicked or tapped** (EPUB `inkwyn.marksAt`; PDF the annotation under the point;
readable the character touched), and for a new mark (Add Note…, Citation…) at the selection's **first line** (`inkwyn.box`,
the PDF selection's first quad, `ReaderPager.box(for:)` — `Inkwyn/Views/HallView.swift`, which the iOS edit menu shares).
**Test:** the existing hit tests still open the mark from the selection's box (`ArcadeReaderInteropTests.epub`,
`ArcadeMarksInteropTests.pagerSelection`); where the popover lands is the live pass.

**Second fix (2026-12-08):** in the right column of two, the popover still came up **too far left** — the user's proposal
taken: a popover opened by a click or tap now points at **the point of the click or tap**, not at any box of the text (EPUB
`ArcadeEpubController.hit`; PDF `ArcadePDFCoordinator.hit`, flipped to top-left on the Mac; readable `PagedReaderHost`, Mac and
iOS). ⚠️ Not found: why the box was off in the right column — not seen. A popover opened from a **menu** (Add Note…, Citation…)
still points at the selection's first line, so it may still be off there; the live pass says.
**Test:** iOS 41/41; visionOS builds; Mac interop 452/452 (run after the debugged app was quit — user, 2026-12-08: *"Quit it, run tests"*).
**Cause, found (2026-12-08, third fix):** not where the highlights are — they were always drawn and hit in the right place. In
`ArcadeReaderView`'s popover overlay the `.popover` was applied **after** the `.padding` that places its anchor, so it attached to
the whole padded area, from the view's top-left corner to the passage, and its arrow pointed at the **middle** of that area:
about half the passage's distance from the left edge. In the left column that is close enough to pass; in the right it lands in the
gap or over the left column. The first two fixes changed the rect, never where the popover attached, so neither could work.
**Fix:** the `.popover` is applied to the anchor **before** the padding. This also places popovers opened from a menu (Add Note…,
Citation…). The anchor at the point touched (the second fix) is kept.
**Test:** iOS 41/41; Mac interop passes (0 failed of 452); visionOS builds. Where the popover lands is
not tested automatically — the live pass. ⚠️ Not seen by Claude: the Arcade opens a work on a double-click, which the background
screen tools cannot give. ⚠️ While Claude drove the Mac app (background accessibility presses on an arch and a cover; nothing typed),
a collection named "test" appeared — the user had typed it into the New Collection sheet Claude's press opened (user, 2026-12-08).
---

## I-0403: `[Apple]` The same kind of mark made twice on one passage makes two

**Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"I-0401, I-0403, and I-0404 are verified fixed.  I-0402 is not.  I apologize for the denial of capability.  The symptom is that, for callouts in the right hand column of a two column layout, the callout is appearing too far to the left.  I think you can avoid this problem if you put the callout at the point of the touch instead of trying to "center" it in the column."*) — was 🟠 Resolved - Not Verified 2026-12-08, in [SP-272]; [SP-272] closed (user, 2026-12-08: *"Close SP-272"*)
**Found:** 2026-12-08, [SP-272]'s live pass (user, 2026-12-08: *"1.  Sentence selection on iPhone retreats the page as soon as the selection is made and cancels the selection.  2. passes.  3. The Callout for highlighted text appears too low.  Callouts for elements found in the second column appear either in the gap or in over the wrong text.  If I create a Quotation twice over the same text it creates two quotations.  4. passes.  5. passes.  6. If you reopen a PDF that has been zoomed in, or out by at least one step (click the magnifying glass once), then an error occurs and the PDF is drawn at the farthes zoom level. [a console log] 7. passes.  8. passes.  9. passes.  10. passes.  11. passes.  12. passes."*)
**Fix:** `ArcadeReaderSession.make` (`Inkwyn/Views/ArcadeMarks.swift`): a mark of the same kind with the same locator already
there is opened instead of a second made. A different kind on the same passage is still a second mark (a highlight and a
quotation may share words).
**Test:** none added — the live pass.

---

## I-0404: `[Apple]` A PDF zoomed before it was closed reopens at the smallest zoom

**Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"I-0401, I-0403, and I-0404 are verified fixed.  I-0402 is not.  I apologize for the denial of capability.  The symptom is that, for callouts in the right hand column of a two column layout, the callout is appearing too far to the left.  I think you can avoid this problem if you put the callout at the point of the touch instead of trying to "center" it in the column."*) — was 🟠 Resolved - Not Verified 2026-12-08, in [SP-272]; [SP-272] closed (user, 2026-12-08: *"Close SP-272"*)
**Found:** 2026-12-08, [SP-272]'s live pass (user, 2026-12-08: *"1.  Sentence selection on iPhone retreats the page as soon as the selection is made and cancels the selection.  2. passes.  3. The Callout for highlighted text appears too low.  Callouts for elements found in the second column appear either in the gap or in over the wrong text.  If I create a Quotation twice over the same text it creates two quotations.  4. passes.  5. passes.  6. If you reopen a PDF that has been zoomed in, or out by at least one step (click the magnifying glass once), then an error occurs and the PDF is drawn at the farthes zoom level. [a console log] 7. passes.  8. passes.  9. passes.  10. passes.  11. passes.  12. passes."*)
**Cause:** the saved zoom is applied as the fit × the step, from `attach`, which runs while the view is still 0 × 0 — so the fit
is 0 and PDFKit clamps the scale to its smallest. The console's constraint messages are the window's toolbar title, not this.
**Fix:** `ArcadePDFCoordinator.zoom` (`Inkwyn/Views/ArcadeReaderView.swift`) keeps a zoom asked for before the view has a size,
and `ArcadePDFView` applies it at its first layout.
**Test:** `ArcadeReaderInteropTests.pdfZoomReopens` — a PDF opened at no size with 2× saved is at 2× the fit once laid out
(fails without the fix). Mac interop 452/452; iOS 41/41; visionOS builds.

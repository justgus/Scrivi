# Verified Issues — I-0401 – I-0410

*Last Updated: 2026-12-11 — I-0410 archived with [SP-278]'s close (user, 2026-12-11: *"Close and plan"*); the batch is full.*

*Last Updated: 2026-12-10 — I-0409 archived with [SP-276]'s close (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*).*

*Last Updated: 2026-12-09 — I-0405–I-0408 archived with [SP-275]'s close (user, 2026-12-09: *"Close SP-275"*).*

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

---

## I-0405: `[Apple]` The Arcade's sky kept drawing while its window was covered

**Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-275"*) — was 🟠 Resolved - Not Verified 2026-12-09, in [SP-275] (its A15 sweep, T-0834) (user, 2026-12-09: *"Implement SP-275"*).
**Found:** 2026-12-09, the A15 sweep of the new sky: `ArcadeSkyLayer` paused its twinkle and minute clock only on `scenePhase`, so a
Landing Page wholly covered or minimised on the Mac still redrew. The Hall's and the Keep's Grounds also watch `WindowOcclusion`.
**Fix:** `Inkwyn/Views/ArcadeSky.swift` — `seen` = scene active **and** the window visible (`WindowOcclusion`, Mac); the twinkle and
the minute's ask both wait on it; on return the present sky is asked at once (Q6).

---

## I-0406: `[Apple]` The Arcade's error message could be dismissed only by a tap

**Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-275"*) — was 🟠 Resolved - Not Verified 2026-12-09, in [SP-275] (its A15 sweep, T-0834) (user, 2026-12-09: *"Implement SP-275"*).
**Found:** 2026-12-09, A15 (*"every gesture has a command"*): the red message over the Arcade (`ArcadeView.swift`, overlay) was a
`Text` with `onTapGesture` — no keyboard or VoiceOver route to dismiss it.
**Fix:** a plain `Button` with the same look and the hint *"Dismisses the message"*.

---

## I-0407: `[Core]` The sky did not compile on Linux: `unix` is a predefined macro

**Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-275"*) — was 🟠 Resolved - Not Verified 2026-12-09, in [SP-275] (its A15 sweep: *"CI green"*) (user, 2026-12-09: *"Implement SP-275"*).
**Found:** 2026-12-09, ScriviCore CI and Linux App CI on `aae5f75` ("SP-0274 complete"): `ArcadeSky.cpp:50:49: expected ',' or '...'
before numeric constant`. GCC in its GNU modes predefines `unix` (and `linux`) as `1`; [SP-274] named a variable `unix`, in
`ArcadeSky.cpp` and in `ArcadeSkyCApiTests.cpp`. Apple Clang does not define it, so the Mac build, ctest and the Apple tests passed.
**Fix:** renamed to `unixSeconds` in both. ✅ Checked on the Mac by compiling both with `-Dunix=1 -Dlinux=1` (the old file fails
exactly as CI did; the new ones compile); ⚠️ verified at the close without a Linux run — CI on the next push confirms; reopen if it fails.

---

## I-0408: `[Linux]` The settings smoke restated the built-in relationship types' count

**Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-275"*) — was 🟠 Resolved - Not Verified 2026-12-09, in [SP-275] (its A15 sweep: *"CI green"*) (user, 2026-12-09: *"Implement SP-275"*).
**Found:** 2026-12-09, Linux App CI failing since `b8f83f5` ("SP-273 Live Pass"): §8 *"it lists the four built-in types (0)"*,
*"Save adds the type to the list"*, *"… the same type, not a second one"*. [SP-273] seeded a fifth built-in (`quotes`, Q2) and
updated the core's tests to derive the count, but `platforms/linux/tests/settings_smoke.cpp` still said 4 and 5 — the standing rule
(*a list must be derived, never restated*) broken in a test. ⚠️ The *(0)* was misleading: GCC evaluates the message argument before
the wait. The Linux app itself was right.
**Fix:** the count is read from the seeded `objects/relation-types.json` once the list has loaded (`builtIns`), and the message
reads the rows after the wait. ⚠️ Not run here (no Qt on the Mac; the VM unreachable) — verified at the close; CI on the next push confirms; reopen if it fails.

---

## I-0409: `[Cross]` Renaming a pen name in Settings makes it a new pen name — its Hall tab loses its covers

**Status:** ✅ **Verified** 2026-12-10 — [SP-276] live pass, step 10 (user, 2026-12-10: *"Step 10 passes.  T-0841 as recommended"*); archived when [SP-276] closes. Was 🟠 2026-12-10 — in [SP-276] (user, 2026-12-10: *"Step 9: the removal costs nothing since the project remains on disk and can be added again.  We should allow removals for any project on the keep or on the shelf.  Step 10: I can verify that it fails in practice as well as by analysis.  We should fix it."*)

**Found:** 2026-12-10, [SP-276]'s live pass, step 10 — by reading, then confirmed by the user in practice. Settings ▸ Pen Names
renamed by saving the WHOLE list (`put_pen_names`) on the Mac and iPad/iPhone (`AuthorshipViews.swift`, `rename`) and on Linux
(`AuthorshipDialogs.cpp`, `itemChanged`). The core keeps the ID only of a name a PUT keeps unchanged — *"a changed name is a new pen
name — use rename"* (`scrivi.h:752`) — so the renamed pen name got a new ID, and the editions crediting the old ID lost their tab.
`rename_pen_name` (SP-260 Q5) was bound on Apple but called by no view, and not bound on Linux.

**Fix:** a rename goes through `scrivi_rename_pen_name`, keeping the ID (and the default):
- Apple: `AppEnvironment.renamePenName(id:to:)` (`Inkwyn/App/AppEnvironment.swift:728`); the pane finds the ID in `entries`
  (`Inkwyn/Views/AuthorshipViews.swift:126`).
- Linux: `ScriviBridge::renamePenName` (`platforms/linux/src/ScriviBridge.cpp:984`); each row carries its ID
  (`AuthorshipDialogs.cpp`, `load`), and an edit renames it (`AuthorshipDialogs.cpp:160`).

**Tests:** `authorship_smoke` §5 types over a name in Settings ▸ Pen Names and checks its ID is kept (passes on `scrivi-vm`).
The Mac's engine-level rename is already tested (`ScriviInteropTests.swift:9395`); the view change is not under test.

**Second fix (2026-12-10)** (user, 2026-12-10: *"Step 9 passes.  Step 10 no change in behavior.  There dosen't appear to be an \"Ok\" button on the popup in Linux that would actually call the rename function.  Hitting \"Return\" does not seem to do anything except rename the pen name in the settings."*): the live pass on `86f4c0d` saw no change. The rename itself was right — `pen-names.json`
on `scrivi-vm` shows the IDs kept after 17:00 — but **neither Hall re-read its tabs until it was next shown**, so the tab still read
the old name. Now Linux reloads the Hall when Settings closes (`platforms/linux/src/ScriviWindow.cpp`, the Settings… action) and
the Mac/iPad/iPhone Hall reloads when the pen names change (`Inkwyn/Views/HallView.swift:64`). Return is the commit: the pane
saves each edit at once, as the Mac's does — there is no OK by design.
⚠️ **Damage the first bug already did is not repaired:** on `scrivi-vm`, *Aeolia* told at 16:06 credits Dopat Kura's ORIGINAL ID
(`…b75f-7e09…`), which the pre-fix rename at 16:24 replaced with a new one (`…d7-f041…`). That edition no longer meets Dopat Kura's
tab. ✅ **Mended** (user, 2026-12-10: *"Yes, mend it"*): a credit whose pen-name ID is no longer in the menu now meets a pen name by its name — one rule for the
Hall's tabs and Export Bibliography (`ScriviCore/src/public_api/scrivi_c_api.cpp:4383`, `credits`; the Hall's private copy of the
rule removed). Test: `BibliographyCApiTests.cpp:666` reproduces the old bug (Ada dropped and re-added, a new ID) and finds every
orphaned edition back in Ada's tab. Mac core suite 1006/1006 run serially (under `-j8` a different unrelated test fails each run).

**Verify:** rename a pen name that has editions — on the Mac, iPad, iPhone and Linux: its Hall tab is renamed and keeps its covers.

---

## I-0410: `[Linux]` The Hall does not show which edition a cover is — "2nd Edition" is only spoken

**Status:** ✅ **Verified** 2026-12-11 — [SP-278] live pass step 14 (user, 2026-12-11: *"The additions show and are generated in the Hall."*); archived with [SP-278]'s close (user, 2026-12-11: *"Close and plan"*). Was 🟠 Resolved - Not Verified 2026-12-11, in [SP-278] (user, 2026-12-11: *"Yes, file it and fix it in SP-278"*)
**Found:** 2026-12-11, after [SP-278]'s live pass (user, 2026-12-11: *"I notice we are not yet indicating which works are 2nd and 3rd editions of the same work.  Is that in a subsequent Sprint?"*)
**Cause:** T-0776 (SP-261) gave the Mac "2nd Edition · <date>" under a cover from the second edition on, and in the reader's
subtitle. [SP-276] (S1) ported the grid and the reader to Linux but carried it only into the AT-SPI name (`spokenLabel`): the caption
under a cover was the title and date (`HallSurface.cpp`, `load()`), and the reader's title the work's title (`HallReader.cpp`). No
later Sprint of [EP-068] covers it — a gap in S1, not a later scope.
**Fix:** `HallSurface::editionCaption` — "2nd Edition · <date>" from the second on, else the date — under each cover; the reader's
window title adds " — 2nd Edition" from the second on (`platforms/linux/src/HallSurface.cpp`, `HallSurface.hpp`, `HallReader.cpp`).
**Test:** `hall_smoke` §9 — every cover's caption is its title over `editionCaption`; a 2nd edition's caption reads
"2nd Edition · <date>", a first's only the date. (Each admission is its own work, so a real 2nd edition comes only from a Tell.)
**Verify:** on `scrivi-vm`, a work with two editions: the later cover reads "2nd Edition · <date>", the first only its date; Read this
Work on the later one: its window title ends "— 2nd Edition".

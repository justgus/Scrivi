# Verified Issues — I-0421 – I-0430

*Last Updated: 2026-12-16 — batch opened: I-0421, I-0422, I-0423 archived with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*).*

---

## I-0423: `[Cross]` A footnote link in an EPUB jumps to the note's own one-paragraph chapter

**Status:** ✅ **Verified** 2026-12-16, with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*); on the user's build `f8c17e4f`. Was 🟠 Resolved - Not Verified, in [SP-291] — (a) and (b) as recommended (user, 2026-12-16: *"As recommended"*). Live pass step 13 passes on `f8c17e4f` (user, 2026-12-16: *"Live Pass Steps 11-13 pass"*).
**Found:** 2026-12-16, by the user in *The Lord of the Rings One Volume*: a footnote opens "some kind of subscript reader in which the
page is referenced, but the text cannot be seen".
**Cause:** the book (a Calibre conversion) puts each of its 100 notes in its own spine item (`part0088_split_NNN.html`), linked
from a superscript (`<sup><a href="…#footnote_number_N">`), with no `epub:type`. The Reader follows it like any link. On
`scrivi-vm` a probe that clicked note 41 showed the note's text on page 1 of 1; why the text was not seen is not yet reproduced.
**User, 2026-12-16:** the note shows, but *"how do I get back to the regular text"* — it navigates away, and arrowing from a note
goes to the previous or next note. *"We will need to also provide a 'Back' or 'Return to Text' button that takes you back to the
main navigation."*
**Proposed, to rule:** (a) a note (marked `noteref`/`footnote`, or a link in a superscript) opens in a popup over the page, with
*Go to Note*; (b) any link followed inside the book (a link that is not a note, *Go to Note*, a contents entry) puts a *Back to
Page n* button in the Reader's bar, which returns to the page left; each Back undoes one link; it goes when the window closes.
**Fix:** the core's new `scrivi_arcade_epub_note` gives the note's text (its paragraph or aside, from the XHTML). The shared
script (`inkwyn-reader.js`) decides a link is a note and asks the host by the link's own address with `?inkwyn-note=x,y`; the
host shows the popup (Linux `ArcadeEpubHost::showNote`, Mac `showNote` → `ArcadeNotePopover`), or follows a note it cannot read.
Back: `back()` on each host and the bar's button (`arcadeReaderBack`; ⌘[ on the Mac).
**Live pass, Mac — a crash** (user, 2026-12-16: *"If, when the footnote is displayed you click the linked superscript (the \"3\") the app crashes"*). Two causes, both fixed: (1) the popover chose between two layouts by its own size, and each
choice changed the size, until AppKit ended the app (`NSGenericException`, too many constraint passes in `_NSPopoverWindow`) —
it now has one layout, its height measured once (`ArcadeNotePopover.height(of:)`, at most 320, then it scrolls); (2) a note's
own number, a superscript leading back to the text, was taken for a note and showed the text's paragraph — the core now refuses
`backLink` when text comes before the link's target in its paragraph (a note begins at its target; a link back lands mid-text),
so the link is followed. (A first try, matching the clicked link's id, refused real notes too: a note and its reference often
link to each other.) Tests: core (back link), `arcade_reader_smoke` §7, Mac `notesAndBack`.
**Not done:** a note marked only on its target (an `aside` reached by a link that is neither marked nor superscript) is followed,
with Back. The saved reading place still moves with a followed link.
**Test:** core `Reader: a note's text…`; `arcade_reader_smoke` §7; Mac `notesAndBack`. On `scrivi-vm`, the real book's note 41
opens in the popup.

---

**Sprint:** [SP-291] → [`../../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md)

---

## I-0422: `[Cross]` The EPUB Reader shows "Chapter c of n · page p of q", not "Page n of m" for the book

**Status:** ✅ **Verified** 2026-12-16, with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*); on the user's build `f8c17e4f`. Was 🟠 Resolved - Not Verified, in [SP-291] — ruled as recommended (user, 2026-12-16: *"As recommended"*). Live pass step 12 passes on `f8c17e4f` (user, 2026-12-16: *"Live Pass Steps 11-13 pass"*).
**Found:** 2026-12-16, by the user: "every other reader out there simply prints 'Page n of m'".
**Cause:** not a ruling. [SP-271] lays out only the chapter on screen (CSS columns), so its pages are the only ones the Reader can
count (`ArcadeEpubReader.swift:157`; `ArcadeEpub.cpp:278`). PDFs and readable works already show "Page n of m".
**Fix:** every chapter is laid out at the Reader's size and text size in a hidden view, in the background, and counted; the bar
says "Page n of m" for the whole book ("Counting pages…" until the chapters before this one are counted, "Page n" until all are).
A new size or text size counts again. Mac: `ArcadeEpubController.count()`; Linux: `ArcadeEpubHost::count()`.
**Test:** `arcade_reader_smoke` §7; Mac `ArcadeReaderInteropTests.notesAndBack`. The real book: 213 chapters in 16 s on `scrivi-vm`.

**Sprint:** [SP-291] → [`../../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md)

---

## I-0421: `[Cross]` Over a night sky, the Arcade's name in the destination menu is drawn dark and cannot be read

**Status:** ✅ **Verified** 2026-12-16, with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*); on the user's build `f8c17e4f`. Was 🟠 Resolved - Not Verified, in [SP-291]. Live pass step 11 passes on `f8c17e4f` (user, 2026-12-16: *"Live Pass Steps 11-13 pass"*).
**Found:** 2026-12-16, by the user on Linux in Light mode ("When the sky is displaying night, that text is very difficult to see";
"This is probably true on the Mac as well"). In Dark mode the name is white, which reads over a day sky too.
**Cause:** the destination menu (Mac: `DestinationMenu`, `KeepView.swift`; Linux: `destinationButton_`, `LandingWindow.cpp`) took
the system's palette while the Arcade's Weave already took the sky's ([SP-275] Q5).
**Fix:** over the Arcade's sky the name and its glyph take the sky's palette, as the Weave does: white on a dark sky, black on a
light one. Mac: `.environment(\.colorScheme, …)` from `arcade.lighting.skyDark` on `DestinationMenu`. Linux: `HallGround` signals
`skyChanged()`; `LandingWindow::tintDestination()` sets the button's text and glyph colour. Elsewhere, the system's palette.
**Test:** `arcade_smoke` §20 (the name's colour at a place on each side of the Earth); the Mac app builds.

**Sprint:** [SP-291] → [`../../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md)

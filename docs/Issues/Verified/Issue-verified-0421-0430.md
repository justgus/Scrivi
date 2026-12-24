# Verified Issues — I-0421 – I-0430

*Last Updated: 2026-12-24 — I-0425, I-0426, I-0429, I-0430 archived with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*).*
*Last Updated: 2026-12-23 — I-0427, I-0428 archived with [SP-305]'s close (user, 2026-12-23: *"Verify and close"*).*
*Last Updated: 2026-12-17 — I-0424 archived with [SP-295]'s close (user, 2026-12-17: *"Verify and close"*).*
*Last Updated: 2026-12-16 — batch opened: I-0421, I-0422, I-0423 archived with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*).*

---

## I-0430: `[Linux]` `[Apple]` Cutting a whole heading leaves its hidden `##` behind

**Found:** 2026-12-23, in [SP-305]'s live pass (step 7), by the user, on Linux.
**What:** a selection that starts at a heading's first visible letter starts after its hidden `## `. A cut, a copy or Set Aside of the whole heading then takes the
words and leaves the mark, so what follows it can turn into a heading, and the kept text is no longer one. The same for a list item's `- ` or `1. ` (checked in the
core with `- `). Bold and italic marks are not affected: the core removes the whole span. ⚠️ The Mac shares the core's rule and the caret's; not tried there.
**Fix direction:** needs a ruling. When a selection takes the whole of a heading's or list item's text, its mark goes with it, in every cut, copy and Set Aside,
on every platform. Typing over it keeps the mark.
**Severity:** Medium.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*). Resolved 2026-12-23: the mark goes with its text, on every platform (`Editing.cpp:575`), as ruled in [SP-306] Q1 and Q2.

---

## I-0429: `[Apple]` Cutting a whole chapter gives its title to the chapter after it; the Trunk's card counts a scene too many

**Found:** 2026-12-23, by reading the Mac's code after [I-0428]. ⚠️ Not reproduced.
**What:** (a) `ManuscriptStructure.cutAcrossScenes` (`Inkwyn/Views/ManuscriptStructure.swift:784`) builds the same Range Linux did, without
`dropsChapter`, so the core keeps the cut chapter's title for the next chapter: Cut, Delete, the buffers and Set Aside, on the Mac, iPad and iPhone.
(b) `TrunkModel.swift:24` counts the zero-length scene beside a whole scene's or chapter's cut: "and 17 more scenes" for a chapter of 17.
**Fix direction:** as [I-0428]: set `dropsChapter` when the run starts at its first chapter's first character and ends in a later chapter; count only spans
with length.
**Severity:** High.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*). Resolved 2026-12-23: `dropsChapter` (`ManuscriptStructure.swift:875`) and the count (`TrunkModel.swift:23`); reproduced first by `trunkWholeChapter`.

---

## I-0428: `[Linux]` `[ScriviCore]` Cutting a whole chapter gives its title to the chapter after it

**Found:** 2026-12-23, in [SP-305]'s live pass (step 9), by the user. On the Dumas copy, "The Fifth Chapter" was set aside from the filtered Navigator
and seemed to stay behind with other scenes in it; set aside again, the Trunk had two entries of that name.
**What:** both cuts took a whole chapter, and no text was lost. The first took the Fifth Chapter's 17 scenes; the next chapter's 33 scenes then stood
under **its** title, so the second took those, and the three left were the chapter after that. `RangeOperations::cut` always kept the START chapter,
though nothing of it was left, and deleted the end one, title and sidecar included. Any cut of a whole chapter did it (Ctrl+X, Delete, the buffers), against
[SP-188] Q1: a selection that covers the whole chapter removes the chapter. The filter played no part.
**Fix:** a Range may say `"dropsChapter": true` (additive, `scrivi.h`). The cut then removes the first chapter and the end scene stays in its own; the undo puts the
chapter back before it (`RangeOperations.cpp`). Linux sets it in `ManuscriptEditor::crossSceneCutRange`. ⚠️ It is said, not guessed: the undo of a paste at a
chapter's start is a cut of the same shape and needs the old rule. Histories already written undo and redo as before. The Mac's
`ScriviRange` carries it through, so a history written on Linux undoes there; the Mac does not set it yet → [I-0429].
**Also fixed from step 9:** the keyboard went to the manuscript only when the cut landed, so a Ctrl+Z before that edited the Navigator's search; and
the Trunk's card counted the untouched scene beside a cut ("33 more" for 33 scenes), on Linux.
**Test:** `[I-0428]` in `RangeOperationCApiTests.cpp`; `trunk_passages_smoke` §5; `trunk_smoke` §5.
**Severity:** High — the next chapter's own title is lost from the manuscript unless the cut is undone.
**Sprint:** [SP-305] → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md).
**Status:** ✅ **Verified** 2026-12-23, with [SP-305]'s close (user, 2026-12-23: *"Verify and close"*).

---

## I-0427: `[Linux]` The manuscript's right-click Cut and Delete break a scene boundary

**Found:** 2026-12-23, by reading the code to plan [SP-305] (finding 6); reproduced the same day.
**What:** the manuscript used Qt's own right-click menu, whose *Cut* and *Delete* skip the guard that Ctrl+X and the Delete key go through.
Reproduced with *Cut* (*Delete* by reading only): from "one." in scene 1 to "Bravo" in scene 2, it removed the break as text. The page showed one paragraph where the project
still had two scenes, and scene 1 was saved empty. Undo restored the files, but the page stayed wrong until the project was reopened.
**Fix:** `ManuscriptEditor::contextMenuEvent` (`platforms/linux/src/ManuscriptEditor.cpp`): the manuscript's own menu, through the Edit menu's guarded
commands ([SP-305] Q3, [T-0946]). *Delete* is no longer in the menu; the key still works.
**Test:** `trunk_passages_smoke` §1.
**Severity:** High — text and a scene boundary, by an everyday command.
**Sprint:** [SP-305] → [`../../Sprints/Closed/Sprint-SP-305.md`](../../Sprints/Closed/Sprint-SP-305.md).
**Status:** ✅ **Verified** 2026-12-23, with [SP-305]'s close (user, 2026-12-23: *"Verify and close"*).

---



## I-0426: `[Apple]` Send a Copy to the Trunk is refused for a manuscript's only scene or only chapter

**Found:** 2026-12-23, by reading the Mac's code to plan [SP-305]. ⚠️ Not reproduced.
**What:** from the Navigator, `ManuscriptStructure.sendScenesToTrunk` (`Inkwyn/Views/ManuscriptStructure.swift:1049`) needs a scene outside the chosen
ones to survive the cut, and refuses when there is none (`:1065`). The rule is right for Set Aside, but Send a Copy removes nothing and is refused too.
**Way round:** select the text in the manuscript and send that.
**Fix direction:** [SP-305] Q5: refuse only Set Aside.
**Severity:** Low.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*). Resolved 2026-12-23: only Set Aside is refused, with a message (`ManuscriptStructure.swift:1122`); test `trunkOnlyScene`.

---

## I-0425: `[Apple]` A refused undo of Set Aside to the Trunk leaves the passage in neither place

**Found:** 2026-12-23, by reading the Mac's code to plan [SP-305]. ⚠️ Not reproduced.
**What:** `ManuscriptStructure.apply(step:)` moves the Trunk entry (`followTrunkCuts`, `Inkwyn/Views/ManuscriptStructure.swift:159`) before the
structural undo runs. If the core refuses that undo, `stepBack` (`:255`) steps the history forward again without moving the entry back. The
passage is then still cut from the manuscript, and its entry is out of the Trunk. A refused redo is the reverse: the passage is in both.
Only a cut across scenes or chapters is affected; the Mac, iPad and iPhone share this code.
**Nothing is lost for good:** the entry waits in the Trunk World's `removed/`, but the app has no command that returns it.
**Fix direction:** [SP-305] Q4's rule: move the entry once the undo has landed, or have `stepBack` follow its own step.
**Severity:** Medium — needs a refused undo, which is rare, but the writer's text disappears from view.
**Sprint:** [SP-306] → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md).
**Status:** ✅ **Verified** 2026-12-24, with [SP-306]'s close (user, 2026-12-24: *"Verify and close"*). Resolved 2026-12-23: the entry moves only once the undo or redo has landed (`ManuscriptStructure.swift:108`); reproduced first by `trunkRefusedUndo`.

---

## I-0424: `[ScriviCore]` `scrivi_history_text_at` can be wrong at an archived (evicted) event: its diff does not match its parent's text

**Found:** 2026-12-17, by [SP-294]'s passage spike (T-0901) on the generated 100,000-event history (a copy, `fx/g100`); not on
dumas-prose-timelines-history (0 of 20,032).
**What:** 4 of the 87,728 archived events — all `archivedReason: evicted`, each one Replace All hunk — carry a diff whose
`removed` bytes are not at its offset in the text the core's own replay gives for its parent (`HistoryService::textsAt(parent)`
on `HistoryStore::loadWhole`). `applyForward` clamps such a diff silently, so **`scrivi_history_text_at` at those events, and at
every event after them on their branches, returns text that was never on the page.** IDs: `evt_01a19a6d-2bf3-72f0-…`,
`evt_01a19955-8333-7913-…`, `evt_01a281ed-36ee-7de8-…`, `evt_01a281ed-af7e-70ba-…`.
**Likely cause (not yet confirmed):** the eviction folds the root's diff into the floor and promotes a child ([SP-292]'s
`promoteRoot`); an evicted event whose parent's floor text was later rewritten (a barrier's `sceneTexts`, or a fold) is replayed
in the whole history against the newer floor. Load-time pruning (`pruneInconsistentNodes`, [I-0110]) checks the live tree, not the
archive.
**Next:** reproduce in a core test (evict past a barrier that rewrote the scene, then `text_at` an archived event), find where
the archive or `loadWhole` loses the parent's text, fix it there. `scrivi_passage_spike <copy>` prints the IDs and whether the
core's replay matches.
**Severity:** Medium — the Trunk's discovery and the Palimpsest ([EP-065] S2, S5) would show and index text that never existed;
nothing a writer sees today uses `text_at`.
**Sprint:** [SP-295] (🟡 Active) — attached by Q7 (user, 2026-12-17: *"As recommended"*).
**Cause (found 2026-12-17):** a barrier is stored as a change against the text before it (T-0644). When it is a compacted
segment's ROOT (promoted by eviction), `finalizeLoad`'s walk never expanded it — `walkWithTexts` starts below the root — so the
node held no text. The next compaction and the archive wrote it without one, and the whole history replayed the scene as if the
barrier had never set it. In the generated history it was an `externalChange` barrier (`evt_01a19385-7280-7f54-…`) that had put
back a capital "The": the 4 events after it removed text the replay no longer had.
**Fix:** `HistoryService::finalizeLoad` (`ScriviCore/src/history/HistoryService.cpp`, after the barrier walk): a root barrier's
texts come back from the floor, which its promotion set to them; its changes stay as written, against its old parent, so the
whole history (where it has that parent again) expands them correctly.
**Test:** `[I-0424]` in `HistoryCApiTests.cpp` — a structural barrier made the root, compacted, reopened, evicted into the
archive; `text_at` at it gives "Rewritten.". It failed before the fix (it gave the old text) and passes after; the history
suites pass (105 test cases).
⚠️ **An archive written before this fix keeps the gap**: the barrier's text is not in it, so nothing can bring it back. The
generated 100,000-event copy keeps its 4 mismatches; a real project is affected only if an archived barrier was a compacted root.
**Status:** ✅ **Verified** 2026-12-17, with [SP-295]'s close (user, 2026-12-17: *"Verify and close"*); CI green at `cedb0dc0` ("SP-295 second implementation"): Linux App (run 50215334703); ScriviCore (run 50215334983 — macOS and Ubuntu, with and without sanitizers); Apple CI not triggered (nothing under `Inkwyn/` changed). Was 🟠 Resolved - Not Verified, in [SP-295].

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

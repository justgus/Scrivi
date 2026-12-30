# Verified Issues: I-0391 – I-0400

Issues the user has VERIFIED, archived out of `Issue-active.md`.
⚠️ **A new decade.** ✅ **I-0381 and I-0382 are in [`Issue-verified-0381-0390.md`](Issue-verified-0381-0390.md).** ⚠️ **I-0383 – I-0390 were
skipped, never used** — the counter moved 383 → 393 at [SP-261]'s close (EP-063 Audit Check F-5, 2026-12-05).

| ID | Title | Severity | Sprint | Status |
| -- | ----- | -------- | ------ | ------ |
| **I-0391** | `[Apple]` **Closing a project opened from the Keep held its write queue for good** — its access was released before its last save | High | [SP-261] | ✅ **Verified** |
| **I-0392** | `[Core]` **A co-author missing from the pen-name menu got no Hall tab** — the Tell now adds them to the menu | Medium | [SP-261] | ✅ **Verified** |
| **I-0393** | `[Cross]` **An ePub left out the work's cover art** — the ePub writer had no cover; it now carries the work's artwork | Medium | [SP-263] | ✅ **Verified** |
| **I-0394** | `[Apple]` **The visionOS app did not build** — two engine stubs, iOS-only swipe and haptics, the Inspector column left out, one body split | Medium | [SP-269] | ✅ **Verified** |
| **I-0395** | `[Cross]` **A PNG or JPEG added to the Arcade was read as Markdown** — it is now an `image` work, its own cover, filled and clipped | Medium | [SP-269] | ✅ **Verified** |
| **I-0396** | `[Apple]` **Export Collection… for a chosen Collection shows no picker, and its title did not name the Collection** | Low | [SP-270] | ✅ **Verified** |
| **I-0397** | `[Apple]` **Remove from the Arcade acts on the clicked work only, not the selection** | Medium | [SP-270] | ✅ **Verified** |
| **I-0398** | `[Apple]` **Associate a File… does nothing after the file is chosen** | High | [SP-270] | ✅ **Verified** |
| **I-0399** | `[Apple]` **An EPUB's cover stretches to the Reader's shape** | — | [SP-271] | ✅ **Verified** |
| **I-0400** | `[Apple]` **In a Reader wider than tall, a line is too long to follow** | — | [SP-271] | ✅ **Verified** |

---

## I-0391: `[Apple]` Closing a project opened from the Keep holds its write queue for good

**Status:** ✅ **Verified** 2026-12-03 ([SP-261] live pass, (user, 2026-12-03: *"Yes, verify and close"*)) — found in SP-261's live pass (Sprint-SP-261.md, steps 4, 6, 9).

**Symptom:** after a project window closes, the project's Tell, Return to Production and open all fail with *"the project's
earlier writes have not landed yet"*, and the Keep dims the work. The user's console, both projects (*The River of Time*,
*The Brightness of Entropy*): `window closed …` → `stampWritingSurface QUEUED …` → `queued save FAILED … held=true`.

**Cause:** `ProjectSession.close()` released the project's security-scoped access (`deepLinkAccessURL` — set when a project is
opened through `ensureOpenAndShow`, i.e. from the Keep or the Hall) **before** `saveAllDirtyBlocking()` (added by [I-0328]).
The quit's resume-place stamp then failed with a permission error, which the write queue treats as an unreachable volume and
holds on (`WriteQueue.cpp`, [SP-195] Q1 (a)) — retrying a write that can never land, and refusing every later file call.

**Fix:** `Inkwyn/App/ProjectSession.swift` `close()` — the access is released last, after the saves, the history close and
`closeProject`. ⚠️ A queue already held in a running app stays held until the app quits; relaunch before re-testing.

**Verify:** open a project from the Keep, scroll, close its window; Tell it, and Return to Production: both work; the Keep does
not dim it; the console shows `queued save WROTE` after `window closed`, never `FAILED … held=true`.

## I-0392: `[Core]` A co-author missing from the pen-name menu gets no Hall tab

**Status:** ✅ **Verified** 2026-12-03 ([SP-261] live pass, (user, 2026-12-03: *"Yes, verify and close"*)) — found in SP-261's live pass (Sprint-SP-261.md, step 4).

**Symptom:** *The River of Time* (Mike Stoddard and Terence Strong) was told while Terence was not on the Mac's pen-name menu;
its editions show only in Mike's tab. The Hall makes a tab per pen name (Q1), and a name joins the menu only when typed as an
author on this Mac ([SP-210]) — Terence was made an author earlier, or on Linux, so he never joined it.

**Fix (user ruling 2026-12-03):** the Tell adds each named author the menu lacks to it, with a new ID (the first becomes the
default if there is none), and credits them by that ID — `scrivi_bibliography_tell`, `ScriviCore/src/public_api/scrivi_c_api.cpp`.
A failed menu save only costs the ID: the credit keeps its name, which Q2 still matches. The Tell sheet's "It will join"
names every credited author, and the app reads the menu again after a Tell (`Inkwyn/Views/HallView.swift`). Test:
`BibliographyCApiTests.cpp`, "Tell preserves …" — Ada is added, keeps the order and default, and a second Tell adds nothing.
⚠️ Editions told earlier are unchanged (they never change, AC4): they carry the co-author's name only, and join that pen name's
tab by name once it is on the menu.

**Verify:** with a co-author not on the pen-name menu, Tell the work: the sheet says it joins both; afterwards the co-author is
on the menu and has a tab holding the edition.

## I-0393: `[Cross]` An ePub left out the work's cover art

**Status:** ✅ **Verified** 2026-12-04 ([SP-263] live pass steps 13b and 16b, on Mac, iPad and iPhone; user: *"Steps 13b through 16b pass on Mac, iPad and iPhone."*; closed with the Sprint, user: *"Verify and close SP-263"*)
**Found:** 2026-12-04, [SP-263]'s live pass, step 13 (user: *"Live Pass Steps 1-12 passed, with one exception.  When I exported a work that had cover art image to an ePub, the cover art was not carried over to that format."*).
**Cause:** the ePub writer had no cover at all. `EpubMeta` carried no image and `exportEpub` wrote none, so neither File ▸ Export ▸
Manuscript ▸ ePub… (since [SP-213]) nor Export Work ▸ ePub… ([SP-263], whose scratch project had no artwork either) could carry one.
**Fix:**
- `EpubMeta.cover` (PNG bytes). `exportEpub` writes `OEBPS/cover.png` as the `cover-image` item, the EPUB 2 `<meta name="cover">`,
  and a `cover.xhtml` page first in the spine (`ScriviCore/src/manuscript/ManuscriptExport.cpp:671`, `:698`).
- `scrivi_export_manuscript` passes the project's current artwork (`project.json` `artwork.image`) as the cover
  (`epubCover`, `ScriviCore/src/public_api/scrivi_c_api.cpp:1295`, used at `:1407`).
- `scrivi_bibliography_export_edition` commits the edition's `artwork.png` to its scratch project before exporting (`:4932`).
**Test:** `Bibliography: an edition exports in every format from its frozen text (SP-263 AC5)` now unzips the ePub: `cover.png` is
the edition's image, the OPF has the `cover-image` item, and the spine opens on the cover
(`ScriviCore/tests/integration/BibliographyCApiTests.cpp:441`).
**Also changes:** a project's own ePub export now has a cover whenever the project has artwork.

## I-0394: `[Apple]` The visionOS app did not build

**Status:** ✅ **Verified** 2026-12-07 ([SP-269] live pass, Mac, iPad and iPhone; closed with the Sprint) (user, 2026-12-07: *"Verify and close"*)
**Found:** 2026-12-06, building every Apple target in [SP-268] and [SP-269]; fixed on request (user, 2026-12-07: *"Accept D1.  Fix the visionOS build.  Linux comes in another Epic.  Nothing was pushed yet, so CI hasn't run."*).
**Cause:** four defects, none from the Arcade, each from a change made for the Mac and iOS only:
- The visionOS `ScriviEngine` stub lacked two static functions the shared views call: `keepWeaveCrossings` (SP-259) and
  `markdownBalancedEditInScene` (`Inkwyn/Engine/ScriviEngine.swift`, the `#else` stub).
- `KeepView.swift`'s two-finger destination swipe (SP-262 Q6) used `UIGestureRecognizerRepresentable`, unavailable on visionOS.
- `ManuscriptUITextView.swift` sounded a refusal with `UINotificationFeedbackGenerator`, unavailable on visionOS (two places).
- `EditorView.swift`'s Inspector column (`.inspector`, `.inspectorColumnWidth`, [SP-136]) is unavailable on visionOS.
- Once those compiled, `KeepView.swift`'s Folio body was too large for the visionOS type-checker.
**Fix:**
- The two stubs added (an edit is never balanced; no crossings) — `ScriviEngine.swift`, beside `markdownBalancedEdit`.
- The swipe is `#elseif os(iOS)` in both places (`KeepView.swift:45`, `:199`); on visionOS the destination menu moves between
  destinations.
- The haptics are `#if os(iOS)` (`ManuscriptUITextView.swift:448`, `:616`).
- The Inspector column is `#if !os(visionOS)` around its one modifier (`EditorView.swift:590`); visionOS's Inspector waits for the
  visionOS layer.
- The Folio's writing moved into `scrimmedInfo` and `nascentInfo` (`KeepView.swift`), unchanged.
**Test:** `InkwynApp-visionOS` builds; Mac interop 436/436 and iOS 41/41 unchanged; `scripts/check-*.sh` all pass (including
`check-layout-convergence.sh`, which guards the Inspector column, and `check-engine-stub-parity.sh`).
⚠️ visionOS is built, not run: the stub engine throws on every call, as before.

## I-0395: `[Cross]` A PNG or JPEG added to the Arcade is read as Markdown

**Status:** ✅ **Verified** 2026-12-07 ([SP-269] live pass, Mac, iPad and iPhone; closed with the Sprint) (user, 2026-12-07: *"Verify and close"*)
**Found:** 2026-12-07, reading the code for [SP-269]'s live-pass finding (user, 2026-12-07: *"…I need to be able to bring in png or jpg as a single page document.  They may also be many many PDFs (say hundreds of files from a compiled sheet music library).  IT would be advantageous if I could do a \"bulk add\" and it would also be nice if I could add all the files in a particular add operation into a single group automatically."*).
**Cause:** `originalFormat` (`ScriviCore/src/public_api/scrivi_c_api.cpp:4212`) knows PDF, EPUB, Scrivener, .docx and text, and calls
everything else **Markdown**; `scrivi_arcade_admit` then imports the image's bytes as text. S1 Q10's *"or any file"* was never true of
an image.
**Fix (Q14):** `originalFormat` calls `.png`, `.jpg`, `.jpeg` and `.gif` **`image`**; a new `readsAsText(format)` (not PDF, EPUB or
image) gates the text import in both `scrivi_bibliography_admit` and `scrivi_arcade_admit`; `documentFacts` makes the image its own
cover (`coverImage`), refusing `"notImage"` if it cannot be read; the preview and the work record `pixelWidth` / `pixelHeight`
(`scrivi_c_api.cpp`; contract in `scrivi.h`). The Hall names the format *Image* (`HallModel.formatName`). One page when the Reader
comes (S5).
**Test:** `ArcadeCApiTests.cpp` "Arcade: a PNG or JPEG is an image work… (I-0395)"; `ArcadeBulkInteropTests.imageWork`.
**Live-pass finding (user, 2026-12-07: *"The aspect ratio of the image document varies widely.  The Arcade is intended to show a thumbnail of the cover art, so clipping (Aspect fill) would be acceptable (as opposed to aspect fit, which may make a very wide image too small to discern)."*):**
a wide or tall image spilled past its cover's frame: `ArcadeCoverArt`'s `scaledToFill` image took its own proportions, so its clip
clipped nothing (the Hall's live-pass step 5 defect, fixed there in SP-266). Fixed: the image now fills the frame it is given and is
clipped to it (`Inkwyn/Views/ArcadeView.swift`, `ArcadeCoverArt`). The frame keeps the cover's proportions, but no wider than
1.6 : 1 and no narrower than 1 : 2 (`ArcadeModel.aspect`). Mac, iOS and visionOS build. ✅ Live pass step 14 on Mac, iPad and iPhone (user, 2026-12-07: *"Live Pass steps 13-21 pass on Mac, iPad and iPhone."*).

---

## I-0396: `[Apple]` Export Collection… does not name the Collection it exports

**Status:** ✅ **Verified** 2026-12-07 ([SP-270] live pass on Mac, iPad and iPhone (user, 2026-12-07: *"When I said the steps pass I meant they pass for both Mac, iPad, and iPhone."*); closed (user, 2026-12-07: *"So let's log this as a backlog Epic and then close this Sprint."*)) — was 🟠 Resolved - Not Verified 2026-12-07, in [SP-270]
**Found:** 2026-12-07, [SP-270]'s live pass, step 1 (user, 2026-12-07: *"1.  When the Export Collection panel is displayed for a selected Collection, it does not display the Collection Picker.  In that case the name fo the Collection must appear in the title."*)
**Cause:** `ArcadeExportSheet` (`Inkwyn/Views/ArcadeView.swift`) shows its Collection picker only when Export Collection… is asked with
no Collection (Sprint Q14); from a Collection's menu, or with one chosen, there is no picker, and the title was always *Export
Collection*, so nothing said which Collection would be exported.
**Fix:** with no picker, the title is *Export “<name>”*; with the picker, it stays *Export Collection*.
**Test:** none automated (a title); the live pass, step 1. Mac interop 441/441; iOS and visionOS build; no warnings.

---
## I-0397: `[Apple]` Remove from the Arcade acts on the clicked work only, not the selection

**Status:** ✅ **Verified** 2026-12-07 ([SP-270] live pass on Mac, iPad and iPhone (user, 2026-12-07: *"When I said the steps pass I meant they pass for both Mac, iPad, and iPhone."*); closed (user, 2026-12-07: *"So let's log this as a backlog Epic and then close this Sprint."*)) — was 🟠 Resolved - Not Verified 2026-12-07, in [SP-270] (user, 2026-12-07: *"Fix I-0398 and I-0397"*)
**Found:** 2026-12-07, [SP-270]'s live pass, step 5 (user, 2026-12-07: *"Step 1-4 pass.  Step 5.  I am able to select multiple entries in the Arcade by using Cmd-Click.  Yet, when multiple items are selected and I select Remove from Archive, only the last item selected is removed."*)
**Cause (read, not tested):** the work's menu (`ArcadeActions.work`, `Inkwyn/Views/ArcadeView.swift`) calls
`arcade.remove(id)` with the right-clicked work's ID; `ArcadeModel.remove(_:)` takes one work. ⌘-click selection (S3 Q8) feeds
only Put in a Collection. Not SP-270's code: it dates from the work menu's first version.
**Fix:** `ArcadeModel.remove(_:)` takes the clicked occurrence: inside the selection it removes every selected work (a selected
Collection is skipped), outside it the clicked work alone — the Finder's way. Several removals are **one Undo**; each step carries
the arrangement from before any of them, so the last restore puts the arches back whole.
~~Only Remove follows the selection~~ — ✅ **ruled otherwise** (user, 2026-12-07: *"All Live Pass steps pass.  The default is incorrect.  Actions like Copy and Move on Multiple selections should apply to all selected objects."*): `ArcadeModel.actedOn(_:)` gives every
menu action its works — the selection when the clicked work is in it, else that work. **Move to / Copy to Collection** (an
existing one, or **New Collection…**), **Remove from Collection**, **Stand Alone** and **Remove from the Arcade** take them all,
each one Undo. Get Info…, Associate a File… and Move Earlier / Later stay on the clicked work (one work's sheet; a nudge of a
scattered selection has no one meaning).
**Test:** `ArcadeBulkInteropTests.removeSelection` and `menuFollowsSelection`. Mac interop 443/443 (one run of three lost 2
expectations in the older T-0739 Weave timing test, `ScriviInteropTests.swift:10636`/`10643` — the flake SP-270 met before;
clean on rerun); iOS 41/41; visionOS builds; no warnings.

---
## I-0398: `[Apple]` Associate a File… does nothing after the file is chosen

**Status:** ✅ **Verified** 2026-12-07 ([SP-270] live pass on Mac, iPad and iPhone (user, 2026-12-07: *"When I said the steps pass I meant they pass for both Mac, iPad, and iPhone."*); closed (user, 2026-12-07: *"So let's log this as a backlog Epic and then close this Sprint."*)) — was 🟠 Resolved - Not Verified 2026-12-07, in [SP-270] (user, 2026-12-07: *"Fix I-0398 and I-0397"*)
**Found:** 2026-12-07, [SP-270]'s live pass, step 6 (user, 2026-12-07: *"Step 6 did not appear to work.  Tried it twice."*)
**Likely cause (read, not tested):** the `.fileImporter` for it (`ArcadeView.swift`, in `.background`) is presented by a Binding
over `arcade.associating`, and its result closure reads `arcade.associating` again. SwiftUI sets `isPresented` false — so the
Binding's setter clears `associating` — before it calls the closure, which then finds nil and does nothing. The same path serves
Get Info…'s button. The interop tests call `arcadeAssociate` directly, so they never saw it.
**Fix:** the picker has its own flag, `ArcadeModel.choosingAssociation`, set with the work by `associateFile(for:)` (the work's
menu and Get Info… both call it); the result closure reads `associating`, then clears it.
**Test:** none automated (a system file picker); the live pass, step 6.

---
## I-0399: `[Apple]` An EPUB's cover stretches to the Reader's shape

**Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Both fixes pass on Mac, iPad and iPhone"*); [SP-271] closed (user, 2026-12-08: *"Close SP-271"*) — was 🟠 Resolved - Not Verified 2026-12-08, in [SP-271]
**Found:** 2026-12-08, [SP-271]'s live pass (user, 2026-12-08: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone.  I have a finding though.  First, the cover artwork is distorted for any reader that is not in the same aspect ratio as the original cover art.  I have verified this on ePub.  PDF and docx seem to be ok.  Now, when the reader is wider than it is tall (i.e. in a landscape orientation on the iPad or iPhone, or resized on the Mac, or in full screen on the Mac), the text becomes a bit difficult for the eyes to track.  Therefore I propose that the reader, when it detects this condition, shift to a two column layout."*)
**Cause (read, not seen — the book was not at hand):** many EPUB covers are an `<svg>` with `preserveAspectRatio="none"` (Calibre
writes one by default), which fills whatever box it is given. The Reader's stylesheet sizes that box to the page, so the cover takes
the page's proportions. `object-fit: contain` on `img` was set without `!important`, so a book's own rule could also win.
**Fix:** `inkwyn.layout` (`Inkwyn/Views/ArcadeEpubReader.swift`) turns any `preserveAspectRatio` of `none` on an `svg` or `image`
into `xMidYMid meet`, and `object-fit: contain` is now `!important`. Fixed-layout books were already scaled uniformly.
**Test:** `ArcadeReaderInteropTests.epub` — a chapter's `preserveAspectRatio="none"` SVG reads `xMidYMid meet` once laid out. Mac interop 447/447.

---
## I-0400: `[Apple]` In a Reader wider than tall, a line is too long to follow

**Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Both fixes pass on Mac, iPad and iPhone"*); [SP-271] closed (user, 2026-12-08: *"Close SP-271"*) — was 🟠 Resolved - Not Verified 2026-12-08, in [SP-271]
**Found:** 2026-12-08, [SP-271]'s live pass — the user's proposal (user, 2026-12-08: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone.  I have a finding though.  First, the cover artwork is distorted for any reader that is not in the same aspect ratio as the original cover art.  I have verified this on ePub.  PDF and docx seem to be ok.  Now, when the reader is wider than it is tall (i.e. in a landscape orientation on the iPad or iPhone, or resized on the Mac, or in full screen on the Mac), the text becomes a bit difficult for the eyes to track.  Therefore I propose that the reader, when it detects this condition, shift to a two column layout."*)
**Fix:** wider than tall, a page is **two columns**:
- EPUB (reflowable): `inkwyn.layout` sets the CSS column width to half the viewport less the margins; a page is still one
  viewport, so page turns, Find… and places are unchanged.
- Markdown and `.docx`: `ReaderPages` (`Inkwyn/Views/HallView.swift`) lays the text out one column wide (48 pt gutter) and makes
  each page two columns; the place is still a character, so rotating keeps it. ⚠️ **This is the Hall's reader too** — the same
  class, so an edition read in a wide window is in two columns as well. "Page 3 of 41" counts two-column pages.
- PDF and fixed-layout EPUB: unchanged — their pages are scaled whole, so a line never grows.
**Test:** `AuthorshipInteropTests.readerPages` (a wide page is two columns covering the text in order); `ArcadeReaderInteropTests.epub`
(a 1000 × 500 view lays out columns under half its width). Mac interop 447/447.

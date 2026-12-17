# Verified Issues — I-0411 – I-0420

*Last Updated: 2026-12-16 — I-0417, I-0418, I-0419 archived with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*). (I-0420 closed, not verified: `../Closed/Issue-closed-0420.md`.)*

*Last Updated: 2026-12-15 — I-0416 archived (user, 2026-12-15: *"I-0416 fix is verified."*).*

*Last Updated: 2026-12-15 — I-0415 archived with [SP-288]'s close (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*).*

*Last Updated: 2026-12-15 — I-0414 archived (user, 2026-12-15: *"Verify I-0414"*).*

*Last Updated: 2026-12-14 — I-0412, I-0413 archived (user, 2026-12-14: *"Verify and plan S3"*).*

*Last Updated: 2026-12-12 — batch opened: I-0411 archived with [SP-280]'s close (user, 2026-12-12: *"Close it"*).*

---

## I-0419: `[Linux]` Three endpoints the Reader uses had no ScriviBridge test

**Status:** ✅ **Verified** 2026-12-16, with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*); on the user's build `f8c17e4f`. Was 🟠 Resolved - Not Verified, in [SP-291].
**Found:** 2026-12-16, in [SP-291]'s LA15 sweep ([T-0890], Q9: gaps filed here and fixed).
**Cause:** `scrivi_list_scenes` (the Link to… picker), `scrivi_reader_text` (the text reader) and `scrivi_cluster_positions` (the
side tabs) were reached only through the UI or the timeline's smoke.
**Fix:** a direct check of each in `tests/arcade_bridge_smoke.cpp` (the scenes listed; the drawn words, a link and its anchor; two
clusters by slice).
**Test:** `arcade_bridge_smoke` on `scrivi-vm`.

**Sprint:** [SP-291] → [`../../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md)

---

## I-0418: `[Linux]` The PDF and EPUB reading views have no name for AT-SPI

**Status:** ✅ **Verified** 2026-12-16, with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*); on the user's build `f8c17e4f`. Was 🟠 Resolved - Not Verified, in [SP-291].
**Found:** 2026-12-16, in [SP-291]'s LA15 sweep ([T-0890], Q9: gaps filed here and fixed).
**Cause:** the text view is named "‹title›, the text" (`ArcadeReader.cpp`, `TextHost`); the PDF view and the EPUB view were not.
**Fix:** every reading view is named the same way once made (`ArcadeReader.cpp`, after the host is chosen).
**Test:** read in the live pass with Orca.

**Sprint:** [SP-291] → [`../../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md)

---

## I-0417: `[Linux]` The Reader: a mark's popup and a link in the text reachable only by the pointer

**Status:** ✅ **Verified** 2026-12-16, with [SP-291]'s close (user, 2026-12-16: *"Verify and close SP-291 when CI passes"*); on the user's build `f8c17e4f`. Was 🟠 Resolved - Not Verified, in [SP-291].
**Found:** 2026-12-16, in [SP-291]'s LA15 sweep ([T-0890], Q9: gaps filed here and fixed).
**Cause:** a mark's popup (kind, note, label, History, links, Delete) opened only from a click on its passage; the Marks list's
Return went to the mark and stopped (`ArcadeReader.cpp`, the list's `itemActivated`). A link in a Markdown, text or `.docx` work
was followed only by a click (`ReaderLinks.cpp`, a mouse filter).
**Fix:** Return (or a double-click) in the Marks list goes to the mark and opens its popup; Return in the text reader follows the
link at the caret (`ArcadeReader.cpp`, `TextHost::eventFilter`).
**Test:** `arcade_smoke` §17 (Return in the Marks list opens the popup), §18 (Return on a link follows it), on `scrivi-vm`.

**Sprint:** [SP-291] → [`../../Sprints/Closed/Sprint-SP-291.md`](../../Sprints/Closed/Sprint-SP-291.md)

---

## I-0416: `[Linux]` Clicking a link inside an EPUB crashes the app

**Status:** ✅ **Verified** 2026-12-15 (user, 2026-12-15: *"I-0416 fix is verified."*); on the user's build `791f84ad`. Was 🟠 Resolved - Not Verified, in [SP-290].

**Sprint:** [SP-290] → [`../../Sprints/Closed/Sprint-SP-290.md`](../../Sprints/Closed/Sprint-SP-290.md)

**Found:** 2026-12-15, in [SP-290]'s live pass (user, 2026-12-15: *"It's pretty clear that the app crashes when viewing an ePub with a TOC and I click one of the chapters in the TOC.  Actually clicking any of the internal links causes the app to crash."*). Present since [SP-288] (`ce2d2532`): its live pass and its smoke turned pages
and called `follow()` directly, never clicked a link. Nothing reached the journal; `arcade_reader_smoke` with a real click
(`element.click()` from the Reader's own world) reproduced it as **SIGTRAP**, exit 133, nothing printed.

**Root cause — two, at the same place** (`ReaderPage::acceptNavigationRequest`, `platforms/linux/src/ArcadeEpub.cpp`):
1. The clicked link was refused and `follow()` → `load()` → `QWebEnginePage::load()` ran **inside** the navigation check, which
   traps Chromium. That is the crash.
2. Deferring that load is not enough: the refused navigation's own `loadFinished(false)` arrives after the new load began, takes
   its completion, and reports *"This chapter could not be shown"*. The chapter number changes, the old page stays. Found by the
   same test once the crash was gone.

**Fix:** `ArcadeEpubHost::followClicked()` never loads. A link to another chapter of the spine is **accepted**, the host first made
ready for that load (`arm()`, split out of `load()`), so the engine's own navigation is the only load. A target in the chapter
shown is refused and shown a moment later (queued `follow()`), as before; a file outside the spine is refused.

**Test:** `arcade_reader_smoke` §1 now clicks a link in chapter one to `ch2.xhtml#far` and checks it lands in chapter two at a page
past the first. ❌ Before: SIGTRAP. ✅ After: 3 of 3 runs pass on `scrivi-vm`; `arcade_smoke` and the six guards pass.

---

## I-0415: `[Linux]` The AT-SPI accessibility smoke still expects the page before "End of chapter"

**Status:** ✅ **Verified** 2026-12-15 — archived with [SP-288]'s close (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*); the AT-SPI smoke among the 58 passing on `scrivi-vm`. Was 🟠 Resolved - Not Verified (the test's expectation fixed; the app unchanged).

**Sprint:** [SP-288] → [`../../Sprints/Closed/Sprint-SP-288.md`](../../Sprints/Closed/Sprint-SP-288.md)

**Found:** 2026-12-15, while testing [SP-288] on `scrivi-vm`. `platforms/linux/tests/accessibility_atspi.sh` (EP-050 S4, [SP-203],
T-0659; not run in CI) failed with `FAIL: character count 174 = the page's 160` and `FAIL: AT-SPI did not report atspi-ok`.
✅ The same on the user's committed build `1c3d1d26` (before SP-288), so SP-288 did not cause it.

**Root cause — the TEST is wrong, the app is right.** Over AT-SPI the manuscript reads `…Second scene.\nEnd of chapter\nChapter Two…`:
the divider closing a chapter is read as "End of chapter" ([SP-184] Q4, Apple's words; `ManuscriptFind.cpp:89`). [SP-184]'s live
pass (`1228d3b3`, 2026-11-06) updated the in-process smoke's page (`accessibility_smoke.cpp:118-120`) but not the AT-SPI checker's
copy, `PAGE` in `accessibility_atspi.py:16-17`, which still had `Second scene.\n\nChapter Two`. The 14 extra characters are
`End of chapter`. Every later check (lines, caret, typing) sits before that point and was not affected.

**Fix:** `accessibility_atspi.py:17` — `PAGE` now matches `accessibility_smoke.cpp`. ⚠️ The page is restated in two files; a
future change to what the page reads must edit both.

**Test:** ✅ `scrivi-vm`, the committed binary at `1c3d1d26` (`~/Dev/Scrivi/build-native/platforms/linux/scrivi_linux_accessibility_smoke`)
with the fixed scripts run from a temporary folder (the checkout left clean): `atspi-ok`, `PASS: over AT-SPI, Orca is given the page
the writer reads.`
- ⚠️ **Not verified by the user** — mark Verified only on the user's word.

---

## I-0411: `[Apple]` The Arcade freezes on its first showing — every cover reads its image file on the main thread, each redraw

**Status:** ✅ **Verified** 2026-12-12 — [SP-280] live pass step 3 (user, 2026-12-12: *"All Live Pass Steps now pass."*); archived with [SP-280]'s close (user, 2026-12-12: *"Close it"*). Was 🟠 Resolved - Not Verified 2026-12-12, in [SP-280] (user, 2026-12-12: *"As proposed"*)
**Found:** 2026-12-12, trying [SP-280]'s Arcade Awakening (user, 2026-12-12: *"… if the Arcade is displayed at midnight, or in a condition where there will be no actual animation.  Another thing we need to do is \"pre-load\" the Arcade's animation when the app starts.  When I transition from the Keep to the Arcade, or from the Hall to the Arcade, the app \"freezes\" while the skies are loaded and by the time the transition is complete, the Awakening animation has also already played."*)
**Cause (measured, then read):** not the sky — one `arcadeSky` costs ~1.5 ms in the core (406 stars, 150 constellation lines), the
2-s rise ~90 ms in all. `ArcadeCoverArt` (`Inkwyn/Views/ArcadeView.swift`) read each cover with `EditionCover.image(path)` —
`NSImage(contentsOfFile:)` — **in its body**, on the main thread, at every redraw: the first showing read every cover during the
transition, and SP-280's rise, re-lighting the covers 30× a second, read them all 30× a second. [SP-277] moved the Hall's covers off
the main thread and left the Arcade's. And the arrival's clock started when the Arcade was asked to show, so it played behind the wipe.
**Fix:** `ArcadeModel.coverArt` / `loadCovers` — each cover decoded once, off the main thread (ImageIO, a ≤ 720-px thumbnail decoded
before it is kept), for the launch; `setCover` reads a changed cover again (it rewrites the same `cover.<ext>`). `preload()` reads the
Arcade and its covers at launch (`DestinationShell`, `KeepView.swift`). `DestinationAwakening.play(after:)` begins 0.35 s on, once
the wipe is over (`HallTree.swift`; the tree's `busyUntil` counts an awakening still to begin).
**Second cause — the rise jerky** {F}: measured (a temporary test playing a real rise in a visible window, removed after): of the 60
steps, 26 landed with 60 works (median gap 42 ms), 23 with 200 (91 ms) — the cost grew with the Arcade. Each step changed
`ArcadeModel.lighting`, which `ArcadeSurface` itself reads (the Weave's tint), so every step rebuilt the whole Arcade. **Fix:** the sky
draws by `skyLighting`, moving with each step; `lighting` — the arches, the covers, the Weave's tint — is held through the rise and taken
once at its end, a 1-s animated change (none under Reduce Motion). And the loop is paced to each frame's time, not 1/30 s after the work.
Measured after: ~60 steps, median gap 33 ms (30 fps) with 60 and with 200 works. ⚠️ So the covers' light no longer follows the
rise step by step (Q4): it moves from midnight's to now's in one change at the end — the user's to rule in the live pass.
**Test:** the Mac interop suite (466); the arrival test checks it begins after the wipe. ⚠️ The frame measure was a temporary test — the live pass judges.
**Verify:** relaunch; go from the Keep or the Hall to the Arcade: no freeze, and the whole rise is seen after the wipe.

---

## I-0412: `[Linux]` Add a Work… orders a folder's files "Book 10" before "Book 2" in the C locale — CI red since [SP-284]

**Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Verify and plan S3"*), after Linux App CI green at `c4dc9a2a`. Was 🟠 Resolved - Not Verified 2026-12-14, in [SP-285] — found checking CI after the re-check (user, 2026-12-14: *"Both work"*).
**Found:** 2026-12-14, Linux App CI `ubuntu-24.04 (Qt 6.4)`, step *Arcade smoke test*, on every push since [SP-284]'s `adf0566d`
(`adf0566d`, `c817da3e`, `9d1d7d21`): `FAIL: §4 a folder: … numbers counted as numbers: …Book 10.md,…Book 2.md,…`.
⚠️ [SP-284] was closed before its CI finished (user, 2026-12-14: *"Close now"*); this is the failure it would have shown.
**Cause:** `ArcadeAdd::expand` (`platforms/linux/src/ArcadeAdd.cpp:146`) sorted with `QCollator` in numeric mode, built for the
session's locale. **Qt ignores numeric mode in the C locale**, and CI runs with no `LANG` (the C locale); `scrivi-vm` runs
`en_US.UTF-8`, so the smoke passed there and in the live pass. A user whose session is in the C locale would see the same order.
**Fix:** in the C locale the collator is built for English, where numeric mode works (`ArcadeAdd.cpp:146–148`).
**Test:** reproduced on `scrivi-vm` with `LC_ALL=C` (the old build fails §4 as CI did); with the fix, `arcade_smoke` passes under `LC_ALL=C`.
**Verify:** CI green on the push that carries this. ✅ CI green at `c4dc9a2a`, 2026-12-14 — yours to verify.

---

## I-0413: `[Linux]` The Hall smoke's §8 renames the shared folder away while the copy into it is still running (CI, once)

**Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Verify and plan S3"*), after Linux App CI green at `c4dc9a2a`. Was 🟠 Resolved - Not Verified 2026-12-14, in [SP-285] — found with I-0412.
**Found:** 2026-12-14, Linux App CI `ubuntu-24.04 (Qt 6.4)`, step *Hall smoke test*, on `59331d36` only (passed on the three other
pushes): `§8 the folder gone: the Hall says so`, `§8 Tell refused …; nothing made in the folder's place`, `§8 back: the Hall again`.
**Cause (read, not reproduced):** a test race, not an app defect. `scrivi_hall_folder_copy_in` copies one edition at a time
(`ScriviCore/src/public_api/scrivi_c_api.cpp:7089–7126`), so the first edition's file exists before the rest. §8 waited only for that
file (`platforms/linux/tests/hall_smoke.cpp:355`), then renamed the folder "unmounted"; on a slow runner the copy, still running,
made the folder again — so the Hall was not unavailable, Tell was not refused, and the rename back found the folder there. All
three failures follow from that one.
**Fix:** after the first edition lands, §8 calls the copy again: it waits on the running copy (the same lock) and must find nothing
left to copy, before the folder is renamed (`hall_smoke.cpp:355–358`).
**Test:** `hall_smoke` passes four times on `scrivi-vm` under `LC_ALL=C`. ⚠️ The race was never reproduced locally; CI over
later pushes is the check.
**Verify:** CI green on later pushes. ✅ CI green at `c4dc9a2a`, 2026-12-14 — yours to verify.

---

## I-0414: `[Cross]` Dragging a selection into a Collection takes only the cover dragged

**Status:** ✅ **Verified** 2026-12-15 (user, 2026-12-15: *"Verify I-0414"*), after [SP-286]'s live-pass steps 11–13 and Linux App CI and Apple CI green at `0a4ca2d5`. Was 🟠 Resolved - Not Verified 2026-12-14, in [SP-286].
**Found:** 2026-12-14, on Linux and the Mac (user, 2026-12-14: *"As with the Mac, I have the same problem here.  If I select multiple items in the Arcade and Drag the \"selecton\" into a collection, I only get the one I dragged into the collection, not all the selected works as expected."*).
**Cause:** a drop was built from the one cover dragged — `ArcadeModel.resolve` (`Inkwyn/App/ArcadeModel.swift:694`) and
`ArcadeSurface::drop` (`platforms/linux/src/ArcadeArrange.cpp:586`). I-0397 made a cover's MENU act on the whole selection
(`send`, `sendTo`); the drag was left out on both platforms.
**Fix:** a chosen cover dragged takes every chosen work, in the selection's order, one Undo, on both platforms:
- **into a Collection** — from the drop's place on; Move or Copy asked once, as Move to Collection does; a carousel brings the
  dragged cover to its front (`ArcadeModel.swift:704`, `ArcadeArrange.cpp:678`);
- **onto a work standing alone** — one Collection of the target and every chosen work, named as before; those standing alone move
  in, one chosen inside another Collection is copied, as New Collection from a selection does (Mac Q8) (`ArcadeModel.swift:772`,
  `ArcadeArrange.cpp:629`);
- **between arches** — each an arch of its own there, side by side; asked Move / Copy only when one comes from a Collection
  (`ArcadeModel.swift:686`, `:751` `spaceOps`; `ArcadeArrange.cpp:232`, `:652`).
The second and third were added after the first fix (user, 2026-12-14: *"Both, on both platforms"*).
**Test:** the Mac's `ArcadeBulkInteropTests` (`ScriviInteropTests.swift:11561`, `:11573`: into a Collection, onto a work, between
arches — each one Undo); `arcade_smoke` §10 (`arcade_smoke.cpp:497`: the same three, and between arches with a Collection's member
moved out) on `scrivi-vm`.
**Verify:** live-pass steps 11 and 12–13 of [SP-286] — ✅ all passed 2026-12-14 (user, 2026-12-14: *"Live Pass Steps 12-13 pass."*).

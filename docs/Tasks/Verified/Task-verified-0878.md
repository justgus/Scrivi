# Verified Task — T-0878

**Sprint:** [SP-289] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–10 (user, 2026-12-15: *"Live Pass Steps 1-10 pass."*; step 11 dropped), the Mac/iPad/iPhone reader text and the drop shadow (user, 2026-12-15: *"tested and passed."*); CI green: Linux App at `69428b90` (run 49672901153), Apple at `342db8cb`, ScriviCore at `7d3c00be`; closed (user, 2026-12-15: *"Close SP-289"*)).
**Archived:** 2026-12-15, with [SP-289]'s close (user, 2026-12-15: *"Close SP-289"*).

---

## ✅ T-0878 — `[Linux]` EP-069 S6a: Positions and highlights in the Linux Reader's three hosts

**Epic:** [EP-069] · **Sprint:** [SP-289] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-289.md`](../../Sprints/Closed/Sprint-SP-289.md) · **Status:** ✅ Verified 2026-12-15 — was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15, user: *"Activate and implement"*) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Plan S6"*)

**Scope:** A selection becomes `{locator, fraction, excerpt}` at the Mac's exact locator in each host — EPUB by the script's CFI (asked for, not posted), PDF by a new drag selection and PDFKit-space quads, readable by the drawn-text range through `scrivi_reader_text`; each host draws a list of marks; the script's fallback for WebEngine without CSS Custom Highlights (Q3, Q4; LA10).

**Reference:** The Mac's `ArcadeReaderView.swift:283–345`, `:480–545`; `inkwyn-reader.js:137–200`; [SP-272] Q4, Q7.

**Implementation (🟠 Implemented - Not Verified, 2026-12-15).** The host interface gains `target` / `bookmark` / `drawMarks` / `goTo` and
`marksHit` (`ArcadeReader.hpp`). **Readable** (`ArcadeReader.cpp:451`): positions cross `ScriviBridge::readerText` (`ScriviBridge.cpp:2179`,
`drawnAt` / `sourceAt` `:2196`, `:2207`); marks drawn as extra selections over the source's words. **PDF**: a drag selection of its
own (`mouse`, `:326`; Qt's view has none), trimmed of the space Qt takes in beside a word (`select`, `:203`); quads to the bottom-left
origin (`target`, `:166`); marks and the selection drawn on an overlay; ⚠️ the zoom is now always ours, never `FitInView`, so a page
point can be found on screen (`pageRect`, `:290`, as QPdfView lays out a page). **EPUB** (`ArcadeEpub.cpp:348–436`): the selection
asked of the script; ⚠️ **the chapter's spine step is now given to the script after each load (`:175`)** — without it every CFI
lacked `/6/N`; marks drawn through `drawMarks`, with **Q4's fallback** in the shared script (`inkwyn-reader.js:165–205`: boxes over
the ranges, in a layer after `<body>`, when `CSS.highlights` is missing). Tests: `arcade_reader_smoke` §6, `arcade_smoke` §17 — the
golden words land on the Mac's locators in all three (PDF quads within the fixture's tolerances, split X 2 pt / Y 5 pt: pdfium
measures glyph ink, PDFKit the advance and the line).

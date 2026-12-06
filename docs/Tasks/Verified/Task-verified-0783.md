# Verified Task — T-0783

**Sprint:** [SP-267] (absorbed by [T-0798]) · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-06** (ctest 974/974 (10 `[arcade]` cases), Mac interop 431/431 (4 `ArcadeInteropTests`), iOS 41/41; the four deviations accepted (user, 2026-12-06: *"Accept all four"*); ⚠️ Linux not built and CI not checked, nothing committed at the close; no UI yet (S2); ⚠️ an edition with a JPEG cover exports its ePub without the cover — the shortcut noted in the Sprint) (user, 2026-12-06: *"Verify and close"*)
**Archived:** 2026-12-06.

---

## ✅ T-0783 — `[Cross]` An admitted ePub's own cover becomes its Hall cover

**Epic:** [EP-064] — absorbed by [SP-267]'s [T-0798] (inventory I-Q3; Sprint Q11) (user, 2026-12-05: *"As recommended"*) · **Status:** ✅ **Verified** 2026-12-06 with [T-0798] (user, 2026-12-06: *"Verify and close"*); built there (the Hall's admit stores an EPUB's own cover as `artwork.<ext>`; Q1 = (a)) · **Date Requested:** 2026-12-04, after [SP-263]'s live pass
(user, 2026-12-04: *"What about import from an ePub?  Can the cover art be extended to the Keep and/or the Hall when a work is imported?  Or is that already done?"* — then *"File both as tasks"*).

**Today:** Add a Completed Work… keeps an ePub unread ([SP-262] Q10). Its edition has no `artwork`, so the Hall draws the plain
paper cover with the title and byline (`Inkwyn/Views/HallView.swift:189`); the book's own cover is never looked at.

**Shape (recommended):** at `scrivi_bibliography_admit` (`ScriviCore/src/public_api/scrivi_c_api.cpp:4693`), for an ePub: open the
zip (miniz, already in the core), read `META-INF/container.xml` → the OPF, find the cover — EPUB 3's `properties="cover-image"`
item, else EPUB 2's `<meta name="cover" content="…">` — and store it as the edition's artwork. No cover found: as today. A cover that
cannot be read never fails the admission. Nothing in the Hall's UI changes; the cover is drawn as any edition's art.

**Open question:**
- **Q1 — a JPEG cover.** Editions and the Keep store art as `artwork.png` (`editionView` names it, `scrivi_c_api.cpp:4059`), and
  most ePub covers are JPEG. (a) The core stores the image under its own extension and `artworkPath` follows it; (b) the app
  converts it to PNG before admitting, as the Keep's art already reaches the core as a PNG the app rendered. Recommended: (a),
  which keeps the reading in one place for every platform.

**Not in it:** a PDF's first page as its cover (a separate ruling); covers from Word or Scrivener files.

**Acceptance:** admitting an ePub with a cover shows that cover in the Hall, on Mac, iPad and iPhone; one without shows the paper
cover; a core test admits an ePub with a cover-image item and one with only the EPUB 2 meta.

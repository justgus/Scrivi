# Verified Task — T-0824

**Sprint:** [SP-273] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-09** (ctest 997/997, iOS 41/41, visionOS builds, `scripts/check-*.sh` clean; the live pass on Mac, iPad and iPhone (every step)) (user, 2026-12-09: *"Close SP-273"*).
**Archived:** 2026-12-09.

---

## ✅ T-0824 — `[Cross]` EP-064 S6b: a mark linked into a project in the core

**Epic:** [EP-064] · **Sprint:** [SP-273] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-273.md`](../../Sprints/Closed/Sprint-SP-273.md) · **Status:** ✅ **Verified** 2026-12-09 (user, 2026-12-09: *"Close SP-273"*); was 🟠 Implemented - Not Verified 2026-12-09 (the live pass is the user's) · **Date Requested:** 2026-12-09 (user, 2026-12-09: *"Yes, Plan 6b."*)

**Implemented:** `scrivi_arcade_link`, `scrivi_arcade_mark_links` (+ `projectID`), `scrivi_arcade_mark` (one mark and its work's title —
added for Open in Reader), `scrivi_arcade_quotation` (`ScriviCore/src/public_api/scrivi_c_api.cpp`, declared in `scrivi.h`);
`quotationText` (`src/arcade/ArcadeMarks.cpp`); `quotes` seeded (`src/objects/RelationTypes.cpp`); a mark's indexed name is now
“excerpt…” — *Work title*, label (`markName`), so every project list names it so (Q6). History `link` / `unlink` in History's
`{field: {before|after}}` shape. ⚠️ **Deviation:** a `cites` link is stored *mark → object*, as a source's citation is
(`ObjectSourcesSection`), so the object reads *documented by* the passage and the mark *cites* the object; `quotes` and every other
type run project → mark as ruled. Tests: `ArcadeCApiTests.cpp` (links, quotation, migration, `.docx` links); Swift bindings
(`ScriviEngine.swift`, `ScriviEngineGraph.swift`), visionOS stubs; interop `ArcadeMarksInteropTests.linkBindings`.

**Scope:** `scrivi_arcade_link` (create binds the Arcade World on the first link, then the edge; delete), `scrivi_arcade_mark_links` (a mark's links across the given projects, read-only), `scrivi_arcade_quotation` (“excerpt” — Author, *Title*, label), the seeded `quotes` type; the mark's History; core tests; bindings, visionOS stubs, interop tests. Q2–Q5, Q7. AC1.

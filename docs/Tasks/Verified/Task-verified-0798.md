# Verified Task — T-0798

**Sprint:** [SP-267] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-06** (ctest 974/974 (10 `[arcade]` cases), Mac interop 431/431 (4 `ArcadeInteropTests`), iOS 41/41; the four deviations accepted (user, 2026-12-06: *"Accept all four"*); ⚠️ Linux not built and CI not checked, nothing committed at the close; no UI yet (S2)) (user, 2026-12-06: *"Verify and close"*)
**Archived:** 2026-12-06.

---

## ✅ T-0798 — `[Cross]` EP-064 S1: Add a Work… — originals, metadata, covers, protected files (absorbs T-0783)

**Epic:** [EP-064] · **Sprint:** [SP-267] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-267.md`](../../Sprints/Closed/Sprint-SP-267.md) · **Status:** ✅ **Verified** 2026-12-06 (user, 2026-12-06: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-05 (active 2026-12-05, user: *"Implement SP-267"*) · **Date Requested:** 2026-12-05 (user, 2026-12-05: *"As recommended, plan S1"*)

**What:** `scrivi_arcade_admit` writes a `collected` into the Arcade World, with the original kept byte-identical and readable formats read as the Hall's admit does. It previews, and catches duplicates. Metadata comes from the EPUB OPF and .docx `core.xml` in the core, and from PDF options supplied by the platform; nothing absent is invented. Protected EPUBs and PDFs are flagged. Covers: the EPUB's own (EPUB 2 and 3), a PDF's first page from the platform, else generated from the seed. `list`, `get`, `update` (metadata, with History), `set_cover`, `remove`/`restore` (files to `removed/<id>/`, memberships kept for restore). The Hall's admit uses the same EPUB cover for the edition's artwork ([T-0783]) (Sprint Q4–Q9, Q11; A2).

**Where:** Core: `src/public_api/scrivi_c_api.cpp` (beside the bibliography admit), a new `src/arcade/` module for metadata and covers (added to `ScriviCore/CMakeLists.txt`), `scrivi.h`; core tests with EPUB 2, EPUB 3, .docx, PDF-option and protected fixtures.

**Built (2026-12-05):** `src/arcade/ArcadeDocuments.{hpp,cpp}` (EPUB OPF and covers, .docx `core.xml`, protection, image sizes); `scrivi_arcade_{admit, list, get, update, set_cover, remove, restore}`; the Hall's admit keeps an EPUB's own cover as `artwork.<ext>`, and an edition's artwork is now read by its stored name. ✅ Two deviations from Q7, accepted (user, 2026-12-06): a generated cover's seed is a **random value** (K24), not the work's ID; and an overriding image is `cover-<suffix>.<ext>`, so the cover it replaces stays for History. ⚠️ Shortcut: an edition with a JPEG cover exports its ePub without the cover (the exporter declares PNG).

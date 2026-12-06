# Verified Task — T-0800

**Sprint:** [SP-267] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-06** (ctest 974/974 (10 `[arcade]` cases), Mac interop 431/431 (4 `ArcadeInteropTests`), iOS 41/41; the four deviations accepted (user, 2026-12-06: *"Accept all four"*); ⚠️ Linux not built and CI not checked, nothing committed at the close; no UI yet (S2)) (user, 2026-12-06: *"Verify and close"*)
**Archived:** 2026-12-06.

---

## ✅ T-0800 — `[Apple]` EP-064 S1: the `ScriviEngine` bindings, the PDF reading for Add a Work…, interop tests

**Epic:** [EP-064] · **Sprint:** [SP-267] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-267.md`](../../Sprints/Closed/Sprint-SP-267.md) · **Status:** ✅ **Verified** 2026-12-06 (user, 2026-12-06: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-05 (active 2026-12-05, user: *"Implement SP-267"*) · **Date Requested:** 2026-12-05 (user, 2026-12-05: *"As recommended, plan S1"*)

**What:** Swift bindings for every `scrivi_arcade_*` endpoint and the `home` field. A helper reads a PDF's metadata, page count, encryption and first page with PDFKit and passes them to the admit. Interop tests for the admit, metadata, covers, Collections and History (Sprint Q6, Q7; A15).

**Where:** App: `Inkwyn/Engine/ScriviEngine.swift`, a new `Inkwyn/App/ArcadeDocuments.swift` (added to `project.pbxproj`), `Inkwyn/Tests/ScriviInteropTests.swift`.

**Built (2026-12-05):** `ScriviEngine` binds all ten `arcade*` endpoints (and the non-Apple stubs); `CollectedWork`, `ArcadeCollection`, `ArcadeCollectionOp`, `ArcadeHistoryEntry`, `ArcadePDFFacts`. `Inkwyn/App/ArcadeDocuments.swift` (`ArcadePDF.read`) — ✅ Core Graphics (`CGPDFDocument`), not PDFKit (accepted, user, 2026-12-06), so it is the same on every Apple platform; in `project.pbxproj` for the three app targets. `ArcadeInteropTests` (4 tests).

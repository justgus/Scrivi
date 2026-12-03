# Verified Task — T-0769

**Sprint:** [SP-260] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-03** (ctest 946/946 on `scrivi-vm`, the Mac interop suite 406/406, CI green on `e905d4d` (the macOS sanitizer job rerun after GitHub found no runner); the four departures accepted (user, 2026-12-03: *"Accept them"*)) (user, 2026-12-03: *"When the CI is green, mark the Tasks as verified and the Sprint as closed."*)
**Archived:** 2026-12-03.

---

## ✅ T-0769 — `[Apple]` EP-063 S1: the `ScriviEngine` bindings and interop tests

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-260] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-260.md`](../../Sprints/Closed/Sprint-SP-260.md) · **Date Requested:** 2026-12-02 (user, 2026-12-02: *"As recommended, plan S1"*)

**What:** every new endpoint bound in Swift, with interop tests; the Mac suite passes (AC6). Findings, questions and ACs: the Sprint.

**Built:** `ScriviEngine.swift` (`renamePenName`, `bibliographyTell`, `bibliographyListEditions`, `bibliographyGetEdition`, `Edition`, `PenNames.entries`, `ObjectKindInfo.bibliographyOnly`, visionOS stubs), `AppEnvironment.savePenNames` re-reads, `RelationTypeForm` filter. Interop tests: three `SP-260` tests in `ScriviInteropTests.swift`.

---

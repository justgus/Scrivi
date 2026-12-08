# Verified Task — T-0816

**Sprint:** [SP-271] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-08** (ctest 990/990, Mac interop 447/447, iOS 41/41, visionOS builds, no warnings; the live pass steps 1–12 on Mac, iPad and iPhone (user, 2026-12-08: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone. …"*), with I-0399 and I-0400 (user, 2026-12-08: *"Both fixes pass on Mac, iPad and iPhone"*); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-08: *"Close SP-271"*)
**Archived:** 2026-12-08.

---

## ✅ T-0816 — `[Cross]` EP-064 S5: reading state and *open* in the core (`scrivi_arcade_open`, `scrivi_arcade_set_reading`, Last Accessed)

**Epic:** [EP-064] · **Sprint:** [SP-271] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-271"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"We are working EP-064 and just closed SP-0270.  Next is planning for S5.  Please begin."*)

**Scope:** Reading state per `collected` work in `reading/<id>.json` (Q2–Q4), `scrivi_arcade_open` (the kind, the EPUB spine and layout, the unpacked cache, the refusals — Q5, Q6), `scrivi_arcade_set_reading`, `reading` on list / get, Organize… by Last Accessed (Q14); core tests; `ScriviEngine` bindings, visionOS stubs, interop tests. AC1. See [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md).

**Implemented 2026-12-08:** `ScriviCore/src/arcade/ArcadeDocuments.{hpp,cpp}` (`readEpubSpine`, `unpackEpub`), `scrivi_c_api.cpp` (`scrivi_arcade_open`, `scrivi_arcade_set_reading`, `reading/<id>.json`, `reading` on every work view, remove / restore carry it), `ArcadeArrangement.{hpp,cpp}` (`accessed`), `scrivi.h`; three core tests in `ArcadeCApiTests.cpp`; `ScriviEngine` `arcadeOpen` / `arcadeSetReading`, `ArcadeLocator`, `ArcadeReading`, `ArcadeOpened`, visionOS stubs. See the Sprint's Progress.

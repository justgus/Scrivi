# Verified Task — T-0772

**Sprint:** [SP-261] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–15; 15 on the Mac only — no duplicate was left to reach elsewhere); core 943 test cases, the Mac interop suite 411/411, the iOS app builds; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Yes, verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0772 — `[Apple]` EP-063 S2: Read this Work

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-261] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-261.md`](../../Sprints/Closed/Sprint-SP-261.md) · **Date Requested:** 2026-12-03 (user, 2026-12-03: *"Then Plan S2"*)

**What:** a read-only reader for an edition's Markdown in its typography, its position kept on the device (AC4; Q5, Q6). Findings, questions and ACs: the Sprint.

**Built:** `HallView.swift` (`EditionReaderText`, `EditionReaderView`, `ReaderTextView`, `EditionReaderWindows` — one AppKit window per edition on the Mac), `HallModel.readerPosition*` (UserDefaults, `scrivi.hall.readerPosition.v1.<editionID>`). ⚠️ iPad reads in a sheet, not a window (the iOS app is single-scene). Tests: `readerPosition`, `readerText`.

---

---

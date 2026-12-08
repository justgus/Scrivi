# Verified Task — T-0817

**Sprint:** [SP-271] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-08** (ctest 990/990, Mac interop 447/447, iOS 41/41, visionOS builds, no warnings; the live pass steps 1–12 on Mac, iPad and iPhone (user, 2026-12-08: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone. …"*), with I-0399 and I-0400 (user, 2026-12-08: *"Both fixes pass on Mac, iPad and iPhone"*); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-08: *"Close SP-271"*)
**Archived:** 2026-12-08.

---

## ✅ T-0817 — `[Apple]` EP-064 S5: the Reader for PDF and the readable formats — windows, Reading and Reference

**Epic:** [EP-064] · **Sprint:** [SP-271] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md) · **Status:** ✅ **Verified** 2026-12-08 (user, 2026-12-08: *"Close SP-271"*); was 🟠 Implemented - Not Verified · **Date Requested:** 2026-12-08 (user, 2026-12-08: *"We are working EP-064 and just closed SP-0270.  Next is planning for S5.  Please begin."*)

**Scope:** `ArcadeReaderView`: PDFKit's `PDFView`; the readable formats on `ReaderPages` / `PagedReader` freed from `Edition` (the Hall's reader unchanged); search, magnification, typography (Q8, Q9); Reading and Reference with Continue Reading from Here (Q10); one Reading window per work plus Reference windows on the Mac, full screen on iPad and iPhone (Q11). AC2. See [`../../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md).

**Implemented 2026-12-08:** `Inkwyn/Views/ArcadeReaderView.swift` (new): `ArcadeReaderSession` (modes, the debounced write, Continue Reading from Here), the toolbar, Find…, PDFKit host, the readable host on `ReaderPager` (its place now a closure — `HallView.swift`; the Hall's `UserDefaults` key unchanged), `ArcadeReaderWindows` (Mac), the full-screen cover (iOS). See the Sprint's Progress.

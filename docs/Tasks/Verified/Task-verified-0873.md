# Verified Task — T-0873

**Sprint:** [SP-288] · **Epic:** [EP-069] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–11 (user, 2026-12-15: *"Live Pass Steps 1-11 passed."*); Linux App CI green at `69428b90` (run 49672901153, the Reader smoke on Qt 6.4 included); closed (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*)).
**Archived:** 2026-12-15, with [SP-288]'s close (user, 2026-12-15: *"Verify and close SP-288 when CI passes"*).

---

## ✅ T-0873 — `[Cross]` EP-069 S5: The Reader's script shared — `Resources/Reader/inkwyn-reader.js`, the Mac adopting it, after the WebEngine spike

**Epic:** [EP-069] · **Sprint:** [SP-288] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-288.md`](../../Sprints/Closed/Sprint-SP-288.md) · **Status:** ✅ Verified 2026-12-15 (was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15 (user, 2026-12-15: *"Installed; activate"*))) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Plan S5"*)

**Scope:** The spike on `scrivi-vm` (Q2); the Mac's EPUB script moved whole into `Resources/Reader/inkwyn-reader.js`, its one `postMessage` through `inkwyn.post`; the Mac loads it from its bundle; its interop suite green (Q3).

**Reference:** `ArcadeEpubReader.swift:322–504`, `:464`; Epic Q3.

**Implementation (🟠 Implemented - Not Verified, 2026-12-15):** the spike first (Q2): passed on `scrivi-vm`, recorded in the Sprint.
`Resources/Reader/inkwyn-reader.js` is the Mac's script moved whole (the 180 lines of `ArcadeEpubReader.swift:322–504`, S6's
marks included); its one WebKit tie is now `inkwyn.post(body)`, a no-op the host replaces. The Mac loads it from its bundle
(`ArcadeEpubReader.swift:324`, `Reader` a folder reference in `Inkwyn.xcodeproj` for all three app targets, as `Fonts`) and points
`post` at WebKit's handler; a script missing from the bundle refuses to show the book (`:71`). Linux loads it from a Qt resource
(`scrivi_add_reader_script`, every Arcade target). The Mac, iOS and visionOS apps build; ⚠️ the Mac's interop suite has not run
(Inkwyn was open on the Mac).

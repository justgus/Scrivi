# Verified Task — T-0811

**Sprint:** [SP-269] · **Epic:** [EP-064] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-07** (ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0811 — `[Cross]` Add many works at once — one sheet for all, in the background, skipping duplicates

**Epic:** [EP-064] · **Sprint:** [SP-269] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified (Q13–Q19 ruled as recommended (user, 2026-12-07: *"As recommended"*)) · **Date Requested:** 2026-12-07 (user, 2026-12-07: *"…I need to be able to bring in png or jpg as a single page document.  They may also be many many PDFs (say hundreds of files from a compiled sheet music library).  IT would be advantageous if I could do a \"bulk add\" and it would also be nice if I could add all the files in a particular add operation into a single group automatically."*)

**What:** Choosing more than one file (or a folder) shows one sheet listing them all, with what each turned out to be, and adds them in the background with progress and Cancel (Sprint Q15, Q16, Q18, Q19).

**Where:** App only; the core is unchanged (one `scrivi_arcade_admit` per file). `Inkwyn/App/ArcadeModel.swift`: `admit(_:)` expands
folders (`expand`: recursive, hidden files skipped, a `.scriv` one work, natural order); one plain file keeps the old sheet, anything
more sets `bulk` (`ArcadeBulk`, `ArcadeBulkItem`) and `previewBulk` reads each in the background; `addBulk` admits them one at a time
off the main thread (a duplicate, with *Skip* on, returns the work already there; off, it is added again with `force`), reloads every
20 files, then `place`s them; `stopBulk`; the security-scoped URLs are held for the run. `Inkwyn/Views/ArcadeView.swift`:
`ArcadeBulkSheet`, the progress capsule with **Stop**, the failures alert, Add a Work… accepting folders, and a Finder / Files drop
on the Arcade (`dropDestination(for: URL.self)`, file URLs only).

**Built (2026-12-07):** as above. Tests: `ArcadeBulkInteropTests.expandFolders`, `.bulkIntoCollection`. ⚠️ Not seen on screen.

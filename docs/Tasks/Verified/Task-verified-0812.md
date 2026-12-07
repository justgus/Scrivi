# Verified Task — T-0812

**Sprint:** [SP-269] · **Epic:** [EP-064] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-07** (ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close) (user, 2026-12-07: *"Verify and close"*)
**Archived:** 2026-12-07.

---

## ✅ T-0812 — `[Apple]` Put everything one Add brings in into one Collection — a new one or an existing one

**Epic:** [EP-064] · **Sprint:** [SP-269] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) · **Status:** ✅ **Verified** 2026-12-07 (user, 2026-12-07: *"Verify and close"*); was 🟠 Implemented - Not Verified (Q13–Q19 ruled as recommended (user, 2026-12-07: *"As recommended"*)) · **Date Requested:** 2026-12-07 (user, 2026-12-07: *"…I need to be able to bring in png or jpg as a single page document.  They may also be many many PDFs (say hundreds of files from a compiled sheet music library).  IT would be advantageous if I could do a \"bulk add\" and it would also be nice if I could add all the files in a particular add operation into a single group automatically."*)

**What:** The bulk sheet offers *None* (each its own arch), *a new Collection* (named for the folder, or the first title), or *an existing Collection*, in file-name order, so an author's bibliography or a series arrives already organized; one Undo for the Collection (Sprint Q17, Q18).

**Where:** `Inkwyn/App/ArcadeModel.swift` (`ArcadeBulkTarget`, `place`: a new Collection is one `batch` of `create` at index 0 and
an `unstand` for each work standing alone; an existing one is a `batch` of adds and unstands — one Undo either way), the sheet's
**Put them in** in `ArcadeView.swift`; `scrivi_arcade_arrange` (S2) unchanged.

**Built (2026-12-07):** as above. Test: `ArcadeBulkInteropTests.bulkIntoCollection` (a new Collection named for the folder, in file
order, a skipped duplicate inside it, one Undo). ⚠️ Not seen on screen.

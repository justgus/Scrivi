# Verified Task — T-0862

**Sprint:** [SP-284] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–10 on Linux (user, 2026-12-14: *"SP-284 Live Pass passes all Steps (1-10)."*); closed (user, 2026-12-14: *"Close now"*)).
**Archived:** 2026-12-14, with [SP-284]'s close (user, 2026-12-14: *"Close now"*).

---

## ✅ T-0862 — `[Linux]` EP-069 S1: Add a Work… — one file and many, with Qt PDF

**Epic:** [EP-069] · **Sprint:** [SP-284] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-284.md`](../../Sprints/Closed/Sprint-SP-284.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close now"*); was 🟠 Implemented - Not Verified 2026-12-13 (activated 2026-12-13, user: *"Activate and implement"*) · **Date Requested:** 2026-12-13 (user, 2026-12-13: *"Activate EP-069 and plan S1"*)

**Scope:** The Add a Story button, files and folders dropped, the empty Arcade's invitation; one file → a preview dialog (title editable, what was found, *Protected*, *Already in the Arcade* → Add Again); many or a folder → one dialog for all (each previewed in turn, skip duplicates, their own arches / a new Collection / an existing one, Stop, failures listed). A PDF's facts and first page read with Qt PDF (`Qt6::Pdf`; `qt6-pdf-dev` in CI and the rig) (SP-284 Q2, Q6; LA2).

**Implementation (2026-12-13):** `platforms/linux/src/ArcadeAdd.hpp/.cpp` (new): `readPdf` with Qt PDF (title, author, subject, keywords, pages, locked; page 1 rendered white-backed at 1200 px), `expand` (recursive, hidden skipped, `.scriv` one work, natural order), `AdmitDialog` (preview off the UI thread, title editable, Protected, Add Again) and `BulkDialog` (each previewed, skip duplicates, their own arches / a new Collection named for the folder / an existing one, Stop keeps what was added, failures listed, placement one `arcade_arrange` batch). `Qt6::Pdf` linked in every target that hosts the Landing window; `qt6-pdf-dev` in both CI installs and the rig doc's package list; installed on `scrivi-vm` (6.10.2). ⚠️ shortcut: a PDF locked only by an owner password opens in Qt PDF and is not reported as encrypted (the Mac says it is).

**Reference:** the finished Mac Arcade as EP-064 left it, and the rulings of [SP-267]–[SP-269] (LA2).

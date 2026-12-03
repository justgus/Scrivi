# Verified Task — T-0777

**Sprint:** [SP-261] · **Epic:** [EP-063] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-03** (the live pass complete on Mac, iPad and iPhone (steps 1–15; 15 on the Mac only — no duplicate was left to reach elsewhere); core 943 test cases, the Mac interop suite 411/411, the iOS app builds; ⚠️ CI not yet run (nothing committed at the close)) (user, 2026-12-03: *"Yes, verify and close"*)
**Archived:** 2026-12-03.

---

## ✅ T-0777 — `[Cross]` EP-063 S2: a Tell that changes nothing makes no edition; duplicates can be removed

**Epic:** [EP-063] · **Status:** ✅ Verified · **Sprint:** [SP-261] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-261.md`](../../Sprints/Closed/Sprint-SP-261.md) · **Date Requested:** 2026-12-03 (live pass: *The River of Time*'s
two editions are byte-identical; *"Build in SP-261"*)

**What:** (1) the Tell compares itself with the work's latest edition — text, artwork, title, subtitle, the authors' names,
typography (not IDs, times or a credit's penNameID) — and when nothing differs makes none, answering `unchanged` with that
edition; the Tell sheet says *"Nothing in “…” has changed since it was last told, so no new edition was made."* (2) Two new
additive endpoints: `scrivi_bibliography_find_duplicate_editions` (each edition the same as the one told before it, with the
earliest it repeats) and `scrivi_bibliography_collapse_duplicate_editions` (DELETES each asked edition that is a duplicate
NOW — anything else asked is kept, so the earliest always stays). The destination menu offers **Remove Duplicate Editions…**
only while there are some; it asks first, naming each edition that goes and what it repeats ("This cannot be undone").
**Where:** `scrivi_c_api.cpp` (`readEditions`, `Telling`, `duplicateEditions`, the Tell, the two endpoints), `scrivi.h`,
`ScriviEngine.swift`, `HallModel.swift`, `HallView.swift`, `KeepView.swift`. **Tests:** `BibliographyCApiTests.cpp` "…a Tell that
changes nothing…" and "identical editions are found and collapsed to the earliest (T-0777)"; `ScriviInteropTests`
`editionNumbersAndUnchangedTell`.
⚠️ The ABI gains two endpoints (additive, as Revision 0.4 allows); Linux does not bind them yet.
**Verify:** Tell an unchanged work: the message, and no new cover. In the Hall, the destination menu ▸ Remove Duplicate
Editions…: the dialog names *The River of Time*'s later copy; Remove: one cover is left, and the menu item is gone.

---

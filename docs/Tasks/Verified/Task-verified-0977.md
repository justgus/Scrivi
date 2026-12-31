# Verified Tasks — T-0977–T-0980

**Sprint:** [SP-314] · **Epic:** none · **Platform:** Cross
✅ **USER-VERIFIED 2026-12-30** (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*): the live pass is complete on Linux, the Mac, iPad and iPhone; CI ✅ on `82224c00` (Linux app) and `5873ffd3` (core, Apple).
**Archived:** 2026-12-30, with [SP-314]'s close.

---

## ✅ T-0977 — `[Core]` two versions of one work: one in the Keep, others set aside

**Epic:** none · **Sprint:** [SP-314] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md) · **Status:** ✅ Verified 2026-12-30 (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*) · **Date Requested:** 2026-12-30

**Scope:** Two lists in `keep.json`, the Keep's and the Trunk's, in place of one with a mark; Set Aside and Resume Production move an entry between them; the Trunk's holds any number of versions; older files still open (Q1, Q3, Q9, Q10, Q13).

**Done 2026-12-30:** `keep.json` holds the Keep's list and `trunk`; core tests pass on both machines.

---

## ✅ T-0978 — `[Linux]` two versions of one work, in the Keep, Trunk, Mosaics and Spyglass

**Epic:** none · **Sprint:** [SP-314] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md) · **Status:** ✅ Verified 2026-12-30 (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*) · **Date Requested:** 2026-12-30

**Scope:** Add, set aside and resume as Q1, Q3, Q9, Q10; told apart as Q11; a passage finds its version as Q12. Fixes [I-0452] on Linux.

**Done 2026-12-30:** every Linux smoke passes, with the new `trunk_versions_smoke`.

---

## ✅ T-0979 — `[Apple]` two versions of one work, in the Keep, Trunk, Mosaics and Spyglass

**Epic:** none · **Sprint:** [SP-314] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md) · **Status:** ✅ Verified 2026-12-30 (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*) · **Date Requested:** 2026-12-30

**Scope:** The same on the Mac, iPad and iPhone, with a bookmark for each version. Fixes [I-0452] there.

**Done 2026-12-30:** the Mac's 515 and iOS's 47 tests pass, with a new one on the Mac for two versions.

---

## ✅ T-0980 — `[Cross]` the four destinations at the top of the destination menu

**Epic:** none · **Sprint:** [SP-314] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-314.md`](../../Sprints/Closed/Sprint-SP-314.md) · **Status:** ✅ Verified 2026-12-30 (user, 2026-12-30: *"M1-M6 pass on all platforms.  Close on Green."*) · **Date Requested:** 2026-12-30

**Scope:** The Keep, The Hall, The Arcade, The Trunk first, then a separator, then the rest (`LandingWindow::buildDestinationMenu`, `KeepView.menuItems`).

**Done 2026-12-30:** `LandingWindow::buildDestinationMenu`, `KeepView.menuItems`.

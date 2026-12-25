# Verified Tasks — T-0956, T-0957, T-0958

**Sprint:** [SP-308] · **Epic:** [EP-070] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-25** (user, 2026-12-25: *"all pass, verify and close on green"*): the live pass passes on `scrivi-vm`. Linux App CI and ScriviCore CI ✅ green at `8d2c7733`.
**Archived:** 2026-12-25, with [SP-308]'s close.

---

## ✅ T-0956 — `[Linux]` EP-070 S4: the Spyglass: reading a work as it stood

**Epic:** [EP-070] · **Sprint:** [SP-308] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-308.md`](../../Sprints/Closed/Sprint-SP-308.md) · **Status:** ✅ Verified 2026-12-25 (user, 2026-12-25: *"all pass, verify and close on green"*) · **Date Requested:** 2026-12-24

**Scope:** The window and its page, drawn as `HallReader` draws, from `trunkWorkAt` in the work's own typography; the header with the revision and Find over what is drawn; the Trunk's queue shared; a missing work refused; Q1's measurement first (Q1, Q4–Q6).

**Built:** `platforms/linux/src/Spyglass.cpp` (`SpyglassPage`), `HistoryGate.hpp` (the one queue, and the missing-work guard), used by `TrunkSearch.cpp` too.

---

## ✅ T-0957 — `[Linux]` EP-070 S4: the Spyglass: revisions, branches and comparison

**Epic:** [EP-070] · **Sprint:** [SP-308] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-308.md`](../../Sprints/Closed/Sprint-SP-308.md) · **Status:** ✅ Verified 2026-12-25 (user, 2026-12-25: *"all pass, verify and close on green"*) · **Date Requested:** 2026-12-24

**Scope:** The named bar; Earlier and Later by writing session; the lists of Revisions and Branches; Compare With… side by side at the same scene (Q3, Q6).

**Built:** `platforms/linux/src/Spyglass.cpp` (`Spyglass`: the bar, `choose`, `compareWith`).

---

## ✅ T-0958 — `[Linux]` EP-070 S4: the Spyglass: opening it and coming back

**Epic:** [EP-070] · **Sprint:** [SP-308] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-308.md`](../../Sprints/Closed/Sprint-SP-308.md) · **Status:** ✅ Verified 2026-12-25 (user, 2026-12-25: *"all pass, verify and close on green"*) · **Date Requested:** 2026-12-24

**Scope:** Double-click, Return and the menus from a passage, Gathering, Folio and a search's passage; the passage marked; Return to the Start; the revision and place kept per work on this device (Q2, Q7).

**Built:** `TrunkSurface::look` and `lookAt` (`TrunkSearch.cpp`), the menus and keys (`TrunkSurface.cpp`), `Spyglass::open` and `keep`.

---

# Verified Task — T-0716

**Sprint:** [SP-246] · **Epic:** [EP-061] · **Platform:** `[ScriviCore]` `[Apple]`
✅ **USER-VERIFIED 2026-11-29** (live passes, Mac, iPad, iPhone); closed (user, 2026-11-29: *"We should not hold the tasking as dependent on the CI pass.   I don't want to stop moving forward because the CI step hasn't completed yet."*)
**Archived:** 2026-11-29.

---

## ✅ T-0716 — `[ScriviCore]` `[Apple]` EP-061 S2: the works strewn across the Keep, not in rows

**Epic:** [EP-061] · **Status:** ✅ Verified (user, 2026-11-29: *"All of these pass."*; *"It's fine.  and this live pass is complete."*) · **Sprint:** [SP-246] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-246.md`](../../Sprints/Closed/Sprint-SP-246.md) · **Date Requested:** 2026-11-29

**Why:** the first-launch seed laid the works in a row — SP-245's Organize (T-0711) packed rows, against K22.7 (user, 2026-11-29: *"I object you your putting the pre-existing Keep Folios in a row at the top.  The Folio presentation is supposed to be organic."*).
**Built:** `ScriviCore/src/keep/KeepOrganize.cpp` — `strew` (seeded best-candidate placement per group band; overlap only when the works cannot lie apart), `rows` kept as the fallback; `KeepModel.phoneCardScale` (2× Folio on a phone), `KeepModel.organize()` and Organize… (confirmed) in `KeepView.swift`. **Tests:** `KeepCApiTests.cpp` ("Organize: strews works apart across the surface"); `ScriviInteropTests.swift` ("T-0716: Organize strews…"); `ScriviManuscriptTests-iOS.swift` (phone Folio size). ⏳ Live passes.

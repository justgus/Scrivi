# Verified Task — T-0791

**Sprint:** [SP-265] · **Epic:** [EP-063] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-05** (the live pass complete on Mac, iPad and iPhone (steps 1–16); the render study signed off (round 3) and round 5 accepted; core 964 test cases, the Mac interop suite 422/422, iOS 41/41, no compiler warnings; ⚠️ CI not checked at the close (the live pass is committed as `2d504b6`; the close is not)) (user, 2026-12-05: *"Verify and close only"*)
**Archived:** 2026-12-05.

---

## ✅ T-0791 — `[Apple]` EP-063 S5a: the Hall's Ground — the tree behind the grid, the Weave over it

**Epic:** [EP-063] · **Sprint:** [SP-265] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-265.md`](../../Sprints/Closed/Sprint-SP-265.md) · **Date Requested:** 2026-12-04 (user, 2026-12-04: *"Plan S5"*)

**Status:** ✅ **Verified** 2026-12-05 (user, 2026-12-05: *"Verify and close only"*); was 🟠 Implemented - Not Verified 2026-12-05 (after the sign-off, (user, 2026-12-05: *"Signed off"*)). Built: `HallGroundLayer` (with `TreeCanvas`, `HallWeaveLayer`) in `Inkwyn/Views/HallTree.swift`, behind `HallSurface`'s grid (`HallView.swift`); `HallModel` (`HallModel.swift`): `tree`, `weave`/`previousWeave`, `refreshGround()`, `season(at:hemisphere:)`, `localStamp` (Gregorian, so the season reads the right year's length whatever the writer's calendar). The Weave is `keepWeave` with the tab's edition IDs as its membership — no new endpoint. `WindowOcclusion` (`KeepGround.swift`) is now shared. Interop `hallLocalStamp`.

**What:** The shown pen name's tree behind the Hall's grid, fixed while the grid scrolls; the Weave between them (the Keep's engine and look, its own instance, seeded by the shown tab's edition IDs); Uncredited the Weave over the plain Ground; the season from today's date (or `SCRIVI_HALL_DATE`), refreshed every ten minutes; a hemisphere change glides; tab changes cross-fade; nothing drawn while hidden; Reduce Motion final states; decorative to VoiceOver. Mac, iPad, iPhone (H12; Sprint Q3, Q5–Q7, Q9, Q11–Q13, AC-H08, AC-H09).

**Where:** App: `Inkwyn/Views/HallView.swift`, `Inkwyn/App/HallModel.swift`; reuses `WeaveRenderer`, `GroundClock`.

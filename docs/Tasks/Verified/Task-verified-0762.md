# Verified Task — T-0762

**Sprint:** [SP-259] · **Epic:** [EP-066] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-02** (live pass, `scrivi-vm` light and Dark Mode, and the Mac) (user, 2026-12-02: *"Live pass done"*)
**Archived:** 2026-12-02.

---

## ✅ T-0762 — `[Cross]` EP-066 S5b: `scrivi_keep_weave_crossings`, and the Mac adopting it

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-259] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-259.md`](../../Sprints/Closed/Sprint-SP-259.md) · **Date Requested:** 2026-12-02 (user, 2026-12-02: *"Plan S5b"*)

**What:** the Weave's over-under crossing order moved from Swift into the core as one pure endpoint; the Mac takes its crossings from it, proven equal first, and its Swift order is deleted (AC1, AC2, Q1–Q3). Findings, questions and ACs: the Sprint.

**Built:** `scrivi_keep_weave_crossings` (`ScriviCore/src/keep/KeepWeave.cpp`, `-ffp-contract=off`), its tests in `ArtworkCApiTests.cpp`; `ScriviBridge::keepWeaveCrossings`; the Mac's `WeaveRenderer.crossings` calls it (765 frames, 10,995 crossings equal to the old Swift first); Swift order deleted; Mac suite 403/403. ✅ the live pass.

---

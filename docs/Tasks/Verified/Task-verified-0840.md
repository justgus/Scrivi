# Verified Task — T-0840

**Sprint:** [SP-276] · **Epic:** [EP-068] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-10** (live pass steps 1–11 on `scrivi-vm` (user, 2026-12-10: *"Live Pass Steps 1-8 pass."*, *"Step 9 passes"*, *"Step 10 passes"*); smokes on `scrivi-vm`; Mac ctest 1006/1006; CI green on `aac113b`) (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*).
**Archived:** 2026-12-10.

---

## ✅ T-0840 — `[Cross]` Remove from the Keep for any work, on the Keep and on the Shelf

**Epic:** [EP-068] · **Sprint:** [SP-276] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-276.md`](../../Sprints/Closed/Sprint-SP-276.md) · **Status:** ✅ **Verified** 2026-12-10 — [SP-276] live pass, step 9 (user, 2026-12-10: *"Step 9 passes."*) · **Date Requested:** 2026-12-10 (user, 2026-12-10: *"Step 9: the removal costs nothing since the project remains on disk and can be added again.  We should allow removals for any project on the keep or on the shelf.  Step 10: I can verify that it fails in practice as well as by analysis.  We should fix it."*)

**Was:** [SP-254] Q7 (amended) offered *Remove from the Keep* only on a dimmed Folio — a work that cannot be found — on every
platform, so a healthy work could not leave the Keep at all.

**Ruling:** removal costs nothing — the project stays on disk and can be added again — so any work may be removed, from the Keep
or from the Shelf. It stays undoable (SP-255 Q3).

**Implemented:**
- Apple (Mac, iPad, iPhone): the Folio's menu (`Inkwyn/Views/KeepView.swift:633`); the Shelf spine's menu (`:1021`) and its
  VoiceOver action (`:1009`).
- Linux: the Folio's menu (`platforms/linux/src/KeepSurface.cpp:1012`), its command list (`:882`, which also lets Delete remove
  any selected Folio, `:1111`); the Shelf spine's menu (`KeepShelf.cpp:587`); the model drops a removed work from the Shelf
  (`KeepModel.cpp:677`).
- `keep_smoke` §7 now expects an available Folio to offer it (passes on `scrivi-vm`).

**Verify:** on each platform, remove a healthy Folio and a shelved work; Undo puts each back where it was; Return to Production…
is no longer offered on their Hall covers.

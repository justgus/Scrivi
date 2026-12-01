# Verified Task — T-0744

**Sprint:** [SP-254] · **Epic:** [EP-066] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-01** (live pass, `scrivi-vm`, steps 1–10) (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*)
**Archived:** 2026-12-01.

---

## ✅ T-0744 — `[Linux]` EP-066 S1: the Folio, read-only

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-254] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-254.md`](../../Sprints/Closed/Sprint-SP-254.md) · **Date Requested:** 2026-12-01 (user, 2026-12-01: activate EP-066 and plan S1)

**What:** the Folio, read-only — summary off the UI thread, the construction drawn, its text, select / open, unreachable works, AT-SPI and keyboard (AC4, Q7).

**Built:** `KeepModel` (summaries, constructions and growth frames on a worker; growth shown at 33 ms a frame) and `KeepSurface` (the Mac's `FolioShape`: notches, frontier, volumes behind, the writing by tier; click / double-click / context menu; Tab, arrows, Return, Shift+F10; each Folio an AT-SPI child named by its title). **Tests:** `keep_smoke` §2, §5b. **Live-pass step 4 (2026-12-01):** growth was drawn but next to invisible; the unwritten cells now take their own tone and the Dark paper is lighter — on the Mac too (SP-254 progress log). ctest 933/933 and the Linux smokes green in Docker (Ubuntu 24.04, Qt 6.4); ✅ Live pass on `scrivi-vm`, steps 1–10 (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*).

---

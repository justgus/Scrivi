# Verified Task — T-0743

**Sprint:** [SP-254] · **Epic:** [EP-066] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-01** (live pass, `scrivi-vm`, steps 1–10) (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*)
**Archived:** 2026-12-01.

---

## ✅ T-0743 — `[Linux]` EP-066 S1: Begin a Story, Add a Work, and the first admission

**Epic:** [EP-066] · **Status:** ✅ Verified · **Sprint:** [SP-254] (✅ Closed) →
[`../../Sprints/Closed/Sprint-SP-254.md`](../../Sprints/Closed/Sprint-SP-254.md) · **Date Requested:** 2026-12-01 (user, 2026-12-01: activate EP-066 and plan S1)

**What:** Begin a Story, Add a Work, and the first admission — from the recents, after which no recents list exists (AC3, Q3, Q4).

**Built:** `BeginStoryDialog` (Title, Slug, Author, Form, Location); Begin a Story, Add a Work ▸ and File ▸ New / the imports admit, File ▸ Open and the restore do not (`LandingWindow::openPath`'s `admit`); admission at the centre through `scrivi_keep_make_room`; the first launch admits `recents.json`'s entries (an unreadable one as `recent:<path>`, dimmed, until it can be read) and deletes it (`KeepModel.cpp` `seedFromRecents`). **Tests:** `keep_smoke` §1, §4, §6; `persistence_smoke` and `lifecycle_smoke` persist and reopen through the Keep. ctest 933/933 and the Linux smokes green in Docker (Ubuntu 24.04, Qt 6.4); ✅ Live pass on `scrivi-vm`, steps 1–10 (user, 2026-12-01: *"the push completed.  yes.  step 4 is approved now."*).

---

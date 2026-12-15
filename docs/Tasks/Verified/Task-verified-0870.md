# Verified Task — T-0870

**Sprint:** [SP-286] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-14** (live pass steps 1–13 on the Mac, iPad, iPhone and Linux (user, 2026-12-14: *"Live Pass Steps 1-11 pass."*; *"Live Pass Steps 12-13 pass."*); Linux App CI and Apple CI green at `0a4ca2d5` (Linux run 49450567272, both jobs); closed (user, 2026-12-14: *"Close when CI is green"*)).
**Archived:** 2026-12-14, with [SP-286]'s close (user, 2026-12-14: *"Close when CI is green"*).

---

## ✅ T-0870 — `[Linux]` EP-069 S3: The Linux Hall's band — a large open Group through the presenter

**Epic:** [EP-069] · **Sprint:** [SP-286] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-286.md`](../../Sprints/Closed/Sprint-SP-286.md) · **Status:** ✅ **Verified** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*); was 🟠 Implemented - Not Verified 2026-12-14 (activated 2026-12-14, user: *"Activate and implement"*) · **Date Requested:** 2026-12-14 (user, 2026-12-14: *"Verify and plan S3"*)

**Scope:** An open Group needing more than one row opens as one full-width band through the presenter; the front reads, drags out and has a member's menu; the front kept by the Hall's `setFeatured` (Q5, Q7; LA5).

**Reference:** the Mac's `HallView.swift:126–160`, `:196–232`, `HallModel.swift:284–292`; [SP-269] Q11; the Linux Hall's [SP-281].

**Implementation (🟠 Implemented - Not Verified, 2026-12-14):** `HallSurface.cpp:207` `HallBand`, `:722` in `rebuildGrid`, `:821`
`bandTurned`: an open Group with more members than the grid's columns is one item the grid's width hosting the presenter. Its item
stands for the front cover (`Qt::UserRole`), so Return, the menu key, a drag and the Weave act on it as on a member's cell; screen
readers hear "…, in <Group>, n of m". ← / → turn a carousel band, or choose the next cover on one short of the onset. Turning keeps
the front with the Hall's `setFeatured`; Find… turns a band to its match and back (`HallArrange.cpp:460`). The grid's cells are now
sized by their items instead of one grid size, so a band can be wider than a cell; a resize re-bands after 120 ms. Tests:
`hall_smoke` §14 (two members in a wide grid stay cells; narrowed, one band the grid's width — overlapping, then a carousel past the
onset; keys; the front kept, not on the Undo stack; Find…; wide again, cells again); every earlier `hall_smoke` section still green.

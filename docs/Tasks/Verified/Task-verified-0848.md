# Verified Task — T-0848

**Sprint:** [SP-279] · **Epic:** [EP-068] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-12** (live pass steps 1–6 on Mac, iPad, iPhone and `scrivi-vm`; Apple CI green on `48df6d9`) (user, 2026-12-12: *"Live Pass Steps 1-6 pass.  YOu are authorized to close SP-279."*).
**Archived:** 2026-12-12.

---

## ✅ T-0848 — `[Cross]` After a Tell from the Keep, go to the Hall and show the new edition

**Epic:** [EP-068] (inserted, as [SP-277] was: Mac, iPad, iPhone and Linux) · **Sprint:** [SP-279] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-279.md`](../../Sprints/Closed/Sprint-SP-279.md) · **Status:** ✅ **Verified** 2026-12-12 (user, 2026-12-12: *"Live Pass Steps 1-6 pass.  YOu are authorized to close SP-279."*); was 🟠 Implemented - Not Verified 2026-12-11 (activated 2026-12-11; user: *"Activate and implement"*) · **Date Requested:** 2026-12-11 (user, 2026-12-11: *"When in the Keep and I \"Tell this Story\" I think once the item is closed and the app announces that the work can now be found in the Hall, the UI should automatically transition to Hall so that the work can be viewed, admired, castigated, whatever the writer wants to do to it."*)

**Reverses:** the "quiet" Tell — Hall inventory Q11 (`docs/Scrivi_Hall_Integration_Inventory_v0_1.md`), [SP-261] Q4 (Mac), [SP-276] Q5 (Linux):
"afterwards a short confirmation, no navigation". An admission ([SP-263] Q2) is unaffected — it begins in the Hall.

**Ruled 2026-12-11, every one as recommended** (user, 2026-12-11: *"As recommended"*):
- **Q1 — where.** Only a Tell begun in the Keep (the Folio's or a Shelf spine's menu). File ▸ Tell this Story… in a project window
  does not move — the Landing Page is never up beside a project window. The Hall's own *Tell a Story* is already in the Hall.
- **Q2 — when.** When the writer closes the confirmation, and only when a NEW edition was made: *nothing has changed* (`unchanged`)
  or a failure stays in the Keep.
- **Q3 — what it shows.** ⚠️ **Simplified 2026-12-11** (user, 2026-12-11: *"As recommended.  but maybe a little simpler.  …  You just need to display the Hall.  I'll accept the Tree glow animation and the side swipe.  But Q7 will not ever occur because the edition is new and not in a group."*): **just show the Hall** — no tab, cover or scroll chosen; the tree's
  awakening plays as it already does. (Was: the first credited pen name's tab, the new cover chosen and scrolled into view.) Q5–Q7: [SP-279].
- **Q4 — where it is built.** Its own Sprint, after [SP-278] closes (SP-278 is Linux-only and done).

**Touches (read, not yet changed):** the Mac/iPad/iPhone Tell sheet's Done and the Landing Page's destination; Linux `TellDialog` /
`LandingWindow::tellProject` and `setDestination(Hall)`. Tests that assert "no navigation" change: Linux `hall_smoke` §2
("§2 no navigation after a Tell"), and any Apple interop/UI test that says the same.

**Implemented (2026-12-11):**
- Apple (Mac, iPad, iPhone, visionOS — one code path): `TellSheet`'s `done` now says whether a NEW edition was made
  (`Inkwyn/Views/HallView.swift`, `madeEdition`; Cancel → false). The Keep's sheet (`Inkwyn/Views/KeepView.swift:57`) then calls
  `keep.goToDestination(1)` — the forward swipe's wipe to the Hall (Q5), none under Reduce Motion. The Hall's own Tell a Story
  (`KeepWorkChooser`) and File ▸ Tell this Story… (`EditorView.swift:132`) ignore it (Q1, Q6).
- Linux: `LandingWindow::tellProject` takes an `afterNewEdition` action run after the dialog closes when `TellDialog::told(false)`
  was emitted; only `tellWork` (the Folio's and the spine's Tell) passes one: `setDestination(Hall)` (`platforms/linux/src/LandingWindow.cpp`).
- Tests: `hall_smoke` §10 — the Keep's Tell (through `KeepSurface::tellRequested`): Cancel and an unchanged work stay in the Keep, a
  new edition shows the Hall; §2's File-menu path still does not move.

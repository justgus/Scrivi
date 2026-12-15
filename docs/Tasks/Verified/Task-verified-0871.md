# Verified Task — T-0871

**Sprint:** [SP-287] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–10 on `scrivi-vm`, step 10 with the Mac (user, 2026-12-15: *"committed, pushed, built, run.  Live Pass Steps 1-10 pass."*); Linux App CI green at `1c3d1d26` (run 49583489551); closed (user, 2026-12-15: *"Verify and close"*)).
**Archived:** 2026-12-15, with [SP-287]'s close (user, 2026-12-15: *"Verify and close"*).

---

## ✅ T-0871 — `[Linux]` EP-069 S4: Export Collection… — the dialog, its two choices, the save, off the UI thread

**Epic:** [EP-069] · **Sprint:** [SP-287] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-287.md`](../../Sprints/Closed/Sprint-SP-287.md) · **Status:** ✅ **Verified** 2026-12-15 (user, 2026-12-15: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15, user: *"Activate and implement"*) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Please begin planning S4."*)

**Scope:** Export Collection… on a Collection's plate menu and in the destination menu (a picker only when none is chosen); History and Documents, defaults *Current revision* and *References only*; the count left out (protected, missing) and the rights line; a save dialog for `<name>.inkwyncollection`; the call through `AsyncCall` with no timeout and a progress line; the result naming what was left out (SP-287 Q2–Q4; LA7).

**Reference:** the Mac's `ArcadeExportSheet` and [SP-270] Q2–Q5, Q14, [I-0396]; `scrivi_arcade_export_collection` (bound, `ScriviBridge.cpp:2456`).

**Implementation (🟠 Implemented - Not Verified, 2026-12-15):** `platforms/linux/src/ArcadeExchange.hpp/.cpp` (both in every
Arcade target's CMake list). `ArcadeExportDialog` (`ArcadeExchange.cpp:77`): the title names a Collection given, otherwise a picker on
the chosen work's Collection ([I-0396]); History and Documents, defaults *Current revision* / *References only*; with *Include
documents*, *"N will be left out: protected."* / *"… the document is not here."* from `ArcadeSurface::leftOut` (`:227`) and
*"Include only documents you may share."* (`:148`). Export… asks where (`<name>.inkwyncollection`, the suffix added), then writes off
the UI thread with **no timeout** and an indeterminate bar (`:162`); a refusal stays in the dialog. `ArcadeSurface::exportCollection`
(`:204`): a notice *Exported "file".*, or a message naming each work whose document was left out, and why. The commands
(`ArcadeSurface.cpp:865`): **Import Collection…** and **Export Collection…** in `addCommands`, so every menu built there — a cover's, a
plate's (that Collection, no picker), the empty space's, the destination menu — has each once; Export is disabled with no Collection.
Tests: `arcade_smoke` §15 (the menus, the dialog's title and defaults, the picker, the four combinations written and larger with
documents and History, what would be left out); ctest 1,019/1,019 and all 55 Linux smokes green on `scrivi-vm`.

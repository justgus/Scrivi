# Verified Task — T-0872

**Sprint:** [SP-287] · **Epic:** [EP-069] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-15** (live pass steps 1–10 on `scrivi-vm`, step 10 with the Mac (user, 2026-12-15: *"committed, pushed, built, run.  Live Pass Steps 1-10 pass."*); Linux App CI green at `1c3d1d26` (run 49583489551); closed (user, 2026-12-15: *"Verify and close"*)).
**Archived:** 2026-12-15, with [SP-287]'s close (user, 2026-12-15: *"Verify and close"*).

---

## ✅ T-0872 — `[Linux]` EP-069 S4: Import Collection… — the preview, one Undo, the refusals — and Associate a File…

**Epic:** [EP-069] · **Sprint:** [SP-287] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-287.md`](../../Sprints/Closed/Sprint-SP-287.md) · **Status:** ✅ **Verified** 2026-12-15 (user, 2026-12-15: *"Verify and close"*); was 🟠 Implemented - Not Verified 2026-12-15 (activated 2026-12-15, user: *"Activate and implement"*) · **Date Requested:** 2026-12-15 (user, 2026-12-15: *"Please begin planning S4."*)

**Scope:** Import Collection… in the destination and empty-space menus; the core's preview in a dialog shaped as Add a Folder…'s, with *Add copies instead*; the import off the UI thread, its arch at the front, one Undo through `recorded(inverse)`; notACollection, laterSchema and unsafeEntry refused in plain words; Associate a File… on a missing work's menu, asking before `force` (SP-287 Q4–Q6; LA7).

**Reference:** the Mac's `ArcadeImportSheet` and [SP-270] Q7–Q13, [I-0398]; `scrivi_arcade_import_collection`, `scrivi_arcade_associate` (bound, `ScriviBridge.cpp:2460–2464`); `ArcadeArrange.cpp:121`.

**Implementation (🟠 Implemented - Not Verified, 2026-12-15):** `ArcadeSurface::importCollection` (`ArcadeExchange.cpp:311`): the
file chosen, the core's preview off the UI thread, the refusals in plain words (`:39`: *This is not an Inkwyn Collection.* /
*… made by a later Inkwyn.* / *… not safe to open.*), then `ArcadeImportDialog` (`:242`): the name, description, the package's
choices, each work *New* / *Already in the Arcade* / *Document not included[: protected]*, and *Add copies instead* when any is
already here. The import is a new step in the Arcade's write queue (`ArcadeArrange.cpp:181`), so no Undo overtakes it, with **no
timeout** (`:160`); one Undo, *Import Collection*, deletes the Collection and leaves its works standing alone; Redo brings it back; the
Arcade scrolls to the top, where its arch is. `ArcadeSurface::associate` (`ArcadeExchange.cpp:344`): **Associate a File…** on a
missing work's menu only (`ArcadeSurface.cpp:857`); a different file asks *"This file is not the one that was exported. Use it
anyway?"* (Use It / Cancel) and only then sends `force`; not on the Undo list. The ghosted cover, *"…, document missing"* and Get
Info…'s *Imported from* were SP-284's and are now reached. Tests: `arcade_smoke` §15 (the preview's marks with and without copies,
the arch first with provenance and its missing name, Undo and Redo, Associate a File… asked / cancelled / whole / Use It, the three
refusals with nothing added — two of them from packages the test writes as stored zips); ctest 1,019/1,019 and all 55 Linux smokes green on `scrivi-vm`.

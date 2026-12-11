# Verified Task — T-0841

**Sprint:** [SP-277] · **Epic:** [EP-068] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-11** (live pass steps 1–10 on Mac, iPad, iPhone and `scrivi-vm` (user, 2026-12-11: *"1-5 pass"* … *"Step 8 passes."*, *"Step 10 passes"*); Mac ctest 1008/1008, interop 463/463, iOS 41/41, visionOS builds; Linux smokes on `scrivi-vm`; CI green — Apple on `8c06d23`, Linux on `8f2595e`) (user, 2026-12-11: *"Verify and close"*, after CI went green on `8f2595e` (user, 2026-12-11: *"After CI is Green."*)).
**Archived:** 2026-12-11.

---

## ✅ T-0841 — `[Cross]` A folder the writer chooses for the Hall's editions, shared between platforms

**Epic:** [EP-068] ([SP-277] Q1, ruled 2026-12-11) · **Sprint:** [SP-277] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-277.md`](../../Sprints/Closed/Sprint-SP-277.md) · **Status:** ✅ **Verified** 2026-12-11 (user, 2026-12-11: *"Verify and close"*, after CI went green on `8f2595e` (user, 2026-12-11: *"After CI is Green."*)); was 🟠 Implemented - Not Verified 2026-12-11 (core; the apps are T-0842 / T-0843) — ✅ Q1–Q8 ruled 2026-12-10 as recommended (user, 2026-12-10: *"Step 10 passes.  T-0841 as recommended"*); the Sprint's Q1–Q10 too · **Date Requested:** 2026-12-10 (user, 2026-12-10: *"Perhaps we can have a configurable folder where editions are kept and read.  Then the writer can maange that if she wants to have a unified platform.  Perhaps, when we first set up the Hall for the first time, we ask the writer where she wants to keep her editions.  Then, if she points the Hall at a folder that already has editions in it, we can load them and she can then share them between platforms."*)

**Found:** [SP-276]'s live pass, step 12 — the Linux Hall was empty beside the Mac's for the same projects. Editions live in each
device's `<appSupportRoot>/Bibliography.inkwynworld` ([EP-063] Hall inventory Q1), so each device has its own Hall. The user
rules out CloudKit (Apple only) and OneDrive-style sync as the answer, and does not want editions inside the project.

**Wanted:** the Hall reads and writes its editions in a folder the writer chooses, asked the first time the Hall is set up; a
folder that already holds editions is loaded, so pointing two platforms at one shared folder gives them one Hall.

**What reading the code found:**
- Every Bibliography endpoint takes `appSupportRoot` and derives the World from it (`scrivi.h:813`); the folder is not yet a
  parameter of its own.
- Three other things a shared Hall depends on are still per device: the pen names (`<appSupportRoot>/pen-names.json`, each with a
  device-made ID), the Hall's arrangement (`<appSupportRoot>/hall.json`: tab order, Groups, the tab last shown —
  `ScriviCore/src/hall/HallStore.hpp`), and each platform's reading place.
- An edition is a write-once folder; the mutable files are what a sync service would make conflict copies of.

**Questions** — ✅ all ruled as recommended (user, 2026-12-10: *"Step 10 passes.  T-0841 as recommended"*):
- **Q1 — What the setting names.** *Recommend:* the folder that holds `Bibliography.inkwynworld`, kept per device in the app's
  settings; unset = today's app-support folder, so nothing changes for a writer who never chooses.
- **Q2 — When she is asked.** *Recommend:* the first time the Hall is opened or a story is first told, a one-time choice: *Keep
  editions on this device* or *Choose a Folder…*; changeable afterwards in Settings.
- **Q3 — A folder that already holds editions.** *Recommend:* use it as it is — its editions appear in the Hall.
- **Q4 — Editions already on this device when she chooses a folder.** *Recommend:* offer to copy them in (editions are immutable,
  their IDs unique; the existing duplicate detection catches the same telling made twice); never delete the local ones.
- **Q5 — Pen names across devices.** Tabs are keyed by pen-name ID, and each device makes its own IDs, so "Jane Doe" on the Mac and
  on Linux are two tabs. *Recommend:* the pen-name list moves into the chosen folder with the editions (the writer's names travel
  with her works).
- **Q6 — The Hall's arrangement (`hall.json`).** *Recommend:* it moves into the folder too, so the tabs and Groups match on every
  platform; the tab last shown stays per device.
- **Q7 — The folder is unavailable** (unmounted, offline, permission lost). *Recommend:* the Hall says so and Tell refuses with the
  reason; nothing is written to the device instead.
- **Q8 — Sandboxing.** On the Mac and iPad/iPhone a folder outside the app's container needs a security-scoped bookmark, chosen
  through the system's folder picker. *Recommend:* accept that; on iPhone the folder must be one the Files app can reach.

**Sizing:** a core change (the World's location, Q5, Q6), every platform's Hall and Settings, and a sandbox bookmark on Apple.
Larger than a Task — likely a Sprint of its own, or an Epic once Q5/Q6 are ruled.

**Scope in [SP-277]:** `hall-folder.json` and the one resolving function (Q2); the 17 places through it; no parent folder created; pen-name fallback and refusal (Q3); the merge by name (Q4); the `hall.json` split (Q5); the copy (Q6); `scrivi_hall_folder_get` / `_set` / `_copy_in`; tests (AC1–AC3).

**Built (2026-12-11):**
- `ScriviCore/src/public_api/scrivi_c_api.cpp:3883` `hallPlace` — reads `<appSupportRoot>/hall-folder.json`; one `is_directory` check of a chosen folder; `availableHall` / `SCRIVI_HALL_PLACE` refuse with detail `hallFolderUnavailable` (R7).
- `:4008` `loadPenNames(place)` — the folder's list, the device's copy refreshed (Q3); while away, the device's copy. `:4016` `savePenNames(place)` refused while away.
- `:4133` `bibliographyPkg(place)`; `bibliographyWorld(place)` creates the app-support folder only, never a chosen one (finding 2). Every Bibliography and pen-name endpoint goes through the place.
- `:6886` `readHall(place)` / `writeHall` — the arrangement in the place's `hall.json`, `shownTab` in `<appSupportRoot>/hall-device.json` (Q5).
- `:7017` `scrivi_hall_folder_get`, `:7026` `_set` (the merge by name, Q4; the arrangement, Q5; `editionsToCopy`), `:7072` `_copy_in` (Q6: missing editions copied as Tell lands one, re-homed in the folder's World; work links merged). Declared at `ScriviCore/include/scrivi/scrivi.h:1020`.
- Tests: `ScriviCore/tests/integration/BibliographyCApiTests.cpp:719` (AC1, AC3: adopt, copy, a second device, per-device `shownTab`, a rename seen across) and `:769` (AC2: refused, nothing created, the pen-name fallback, back to This Device). ctest **1008/1008** (serial).

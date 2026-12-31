# Closed Issue (Not Verified) — I-0354

## I-0354: `[Cross]` Two copies of one project collide on one machine

**Reason for Closure:** (user, 2026-12-30: *"I think I-0354 has become OBE."*). Two copies of one work are never open together: opening the second brings the first's window forward (`ProjectWindowManager.swift:32`, `AppEnvironment.cpp`), the Keep holds one version at a time, and each version has its own bookmark ([SP-314]). ⚠️ What stays, and is accepted: versions of a work share one saved window position, one Linux session entry and one set of Spotlight items.

**Found:** 2026-11-06, planning [EP-054] (user: *"File the issue."*). Not from a failure seen in use; from reading the code.
**Ruled context (user, 2026-11-06):** a project ID identifies the **work**, not the folder — *"Project IDs exist so that we can
determine if two project folders are copies or versions of one another."* Two folders with the same ID are therefore legitimate:
an archive imported where the original still lives ([EP-054] Q4), or a `.scrivi` folder duplicated in Finder or a file manager.
**The defect:** state that belongs to a **folder** is stored under the **work's** ID, so the two copies share or overwrite it:
- **Mac:** the reopen bookmark (`ProjectBookmarkStore.swift:25`, `:48` — UserDefaults keyed by projectID: opening one copy
  overwrites the other's path); the launch set (`OpenSessionManifest.swift:15` — IDs only, resolved through that bookmark, so
  with both open only one comes back); window frames (`ProjectWindowFrameStore.swift:22`); Spotlight items, whose domain is
  the projectID (`SpotlightDonor.swift:58`), so removing one copy's items removes the other's and a hit may open the wrong copy.
- **Linux:** the session store's `[project/<projectID>]` groups (`SessionStore.cpp:9`, registered at `EditorShell.cpp:769`),
  ⚠️ keyed by ID under the earlier ruling [R-Q2] — that ruling is what this Issue revisits.
**Steps to reproduce (Mac):** duplicate a `.scrivi` folder in Finder; open both; quit; relaunch — one window returns.
**Expected:** each folder keeps its own reopen path, launch entry, window position and session; the shared ID still says
they are the same work.
**To rule at planning:** whether Spotlight follows the folder (two sets of entries) or the work (one set, opening one copy).
⚠️ Not yet checked: whether the core keys anything machine-wide by project ID (the index registry, [I-0233]).
**Status:** ⚪ **CLOSED — OBE** (2026-12-30, user-directed)
**Was:** 🔵 Open.

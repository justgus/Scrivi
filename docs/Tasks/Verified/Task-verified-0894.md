# Verified Tasks — T-0894, T-0895, T-0896, T-0897, T-0898, T-0663

**Sprint:** [SP-293] · **Epic:** [EP-062] · **Platform:** `[Cross]`
✅ **USER-VERIFIED 2026-12-17** (user, 2026-12-17: *"My word on 894-898 is verified."*; *"T-0663 is verified."*); closed on green CI (user, 2026-12-17: *"Yes, close on green"*): CI green at `1b2e9827` ("SP-293 complete"): Apple (run 50111989724), Linux App (run 50111989817); ScriviCore (run 50107062127, attempt 2 — its macOS jobs had not been given a runner; the push after it changed no ScriviCore file).
**Archived:** 2026-12-17, with [SP-293]'s close.

---

## ✅ T-0894 — `[Cross]` EP-062 S2: Bind the walk, the text at an event, Delete Permanently and the archive's size on Apple and Linux

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"My word on 894-898 is verified."*).

**Epic:** EP-062 · **Sprint:** [SP-293] (🟡 Active) · **Status:** 🟠 Implemented - Not Verified · **Created:** 2026-12-16

**Scope:** `archiveBytes` in `scrivi_history_get_settings` (kept in memory by `HistoryStore`: counted at open, grown at each archive write) and its core test; `ScriviEngine` + visionOS stub and `ScriviBridge` bindings for `scrivi_history_walk`, `scrivi_history_text_at`, `scrivi_history_delete_branch`, with Mac interop and Linux bridge tests ([SP-293] Q4, Q5, Q7).

**Implemented 2026-12-16 — 🟠 Not Verified.** `archiveBytes` in the core (`HistoryStore`, `scrivi_history_open`, `scrivi_history_get_settings`) with its Catch2 test; `ScriviEngine` + stub and `ScriviBridge` bindings for walk, text_at, delete_branch; Mac interop test and `branch_smoke` §6 through the bridge. Details in [SP-293].

---

## ✅ T-0895 — `[Apple]` EP-062 S2: Archive and Delete Permanently on the Mac, iPad and iPhone; Project Settings says where old edits go

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"My word on 894-898 is verified."*).

**Epic:** EP-062 · **Sprint:** [SP-293] (🟡 Active) · **Status:** 🟠 Implemented - Not Verified · **Created:** 2026-12-16

**Scope:** Project ▸ Stale History Branches… (renamed), `StaleBranchesSheet.swift`: Archive (no confirmation) and Delete Permanently… (the confirmation, now true); Project Settings ▸ Undo History: "Undo reaches back", its hint, and the read-only "Archived history" size ([SP-293] Q1–Q4). The iOS sheet test still renders.

**Implemented 2026-12-16 — 🟠 Not Verified.** `StaleBranchesSheet.swift` (Archive, Delete Permanently…, borderless), `ProjectSettingsSheet.swift` (Undo reaches back, Archived history), the menus in `ScriviApp.swift`, `ProjectToolbar.swift`, `HistoryCard.swift`. Mac and iOS build; iOS tests 41/41.

---

## ✅ T-0896 — `[Linux]` EP-062 S2: The same on Linux

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"My word on 894-898 is verified."*).

**Epic:** EP-062 · **Sprint:** [SP-293] (🟡 Active) · **Status:** 🟠 Implemented - Not Verified · **Created:** 2026-12-16

**Scope:** `EditorShell::purgeStaleBranches` and `ProjectSettingsDialog`, word for word with T-0895; `branch_smoke` §6 archives one branch and deletes another, reading the walk for both ([SP-293] Q1–Q4, Q7).

**Implemented 2026-12-16 — 🟠 Not Verified.** `EditorShell.cpp`, `ProjectSettingsDialog.cpp/.hpp`, `ScriviWindow.cpp`, `HistorySection.cpp`, `HistoryCapture.cpp/.hpp`; `toolbar_smoke`, `branch_smoke` §5–§6 (a deliberate break caught).

---

## ✅ T-0897 — `[Cross]` The Keep: a copy of a work already in the Keep

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"My word on 894-898 is verified."*).

**Epic:** EP-062 · **Sprint:** [SP-293] · **Status:** 🟡 Active (user, 2026-12-17: *"T-0897, T-0898:  Attach to this Sprint and execute."*) · **Date Requested:** 2026-12-17 (user, during [SP-293]'s live pass:
*"If I have dumas-prose-timelines-history already in the keep, and then select "Add Work..." and select "dumas-prose-timlines-hsotory copy" it opens and I can work on it.  But it does not get added to the Keep. … I'm inclined to want to allow the addition of a copy of a work, but only if all other copies are on the shelf (This, of course, implies that copies of a work should be able to be represented separately on the shelf; but only one copy may be on the Keep surface at a time)."*)

**What happens today:** a Finder copy of a package keeps the original's `projectID`. The Keep and the project bookmarks are
keyed by `projectID` (`ProjectBookmarkStore.swift:35`), so the copy opens but adds no entry: it IS the original's entry.
⚠️ To check first: `record(projectID:url:)` overwrites the map entry, so opening the copy may repoint the ORIGINAL's bookmark
at the copy's path.

**What the user prefers:** copies appear separately on the shelf; adding a copy is allowed only when every other copy of the
work is on the shelf; at most one copy of a work is on the Keep surface at a time. The alternative, if not: say plainly that
a copy of the work is already in the Keep, open it, and do not add it.

**Confirmed** 2026-12-17: the copy took the original's Keep tile and bookmark. **Built** 2026-12-17: a copy no longer does — it opens, is not admitted, and the Keep says so (Apple `AppEnvironment.originalOfCopy`, Linux `KeepModel::admit`). ✅ **Ruled (user, 2026-12-17: *"Keep the guard only"*):** the guard is the whole scope; copies as separate works are not built. **🟠 Implemented - Not Verified** 2026-12-17. Record: [SP-293].

**Open questions:** how the Keep tells copies apart (path? a per-package instance id?); what the shelf shows to distinguish
them; Linux parity.

---

## ✅ T-0898 — `[Cross]` Project Settings: side tabs

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"My word on 894-898 is verified."*).

**Epic:** EP-062 · **Sprint:** [SP-293] · **Status:** 🟡 Active (user, 2026-12-17: *"T-0897, T-0898:  Attach to this Sprint and execute."*) · **Date Requested:** 2026-12-17 (user, during [SP-293]'s live pass,
on Linux: *"The project settings dialog is now very tall (almost as tall as the screen), and very narrow.  Time for a redesign.  I suggest side tabs for "Authors", "Relationship Types", "Writing Surface", and "Undo History".  We might want to consider the same layout on the macOS and iOS as well."*)

**What:** Project Settings in side tabs — **Authors**, **Relationship Types**, **Writing Surface**, **Undo History** — on Linux
(`ProjectSettingsDialog.cpp`), and to be considered for the Mac and iOS (`ProjectSettingsSheet.swift`).

**✅ Ruled** (user, 2026-12-17: *"do the layout similar to how Settings is presented on each size class in iOS"*). **🟠 Implemented - Not Verified** 2026-12-17 — five pages (Project, Authors, Relationship Types, Writing Surface with Typography, Undo History): a sidebar beside the page on the Mac and iPad, a pushed list on iPhone; side tabs on Linux. Record: [SP-293].

**Open questions:** the same layout on the Mac and iOS, or the platform's own (a Mac settings window's top tabs; an iOS list
that pushes each section)? On iPhone, side tabs do not fit the width.

---

## ✅ T-0663 — `[Cross]` Properties tab: the project's file facts (folder, path, dates, size)

**Epic:** EP-062 · **Sprint:** [SP-293] · **Status:** 🟡 Active (user, 2026-12-17: *"Attach and build"*) · **Date Requested:** 2026-11-05 (user, during [SP-204]:
*"we need to add file information (project folder name, created/modified dates, approximate size, pathname etc.) to the
properties panel since we may be working with multiple files that contain similar data."*)

**✅ VERIFIED 2026-12-17** (user, 2026-12-17: *"Stpes 7, 8, and 9 pass.  The modal dialog is verified (On Linux the title runs off the dialog reducing its utility.  Perhaps the title shoudl simply be \"Project already in the Keep\").  T-0663 is verified."*). **🟠 Implemented - Not Verified** 2026-12-17: `scrivi_get_project_file_info`, read once per open on Apple and Linux; Properties ▸ Project shows Folder, Location, Created, Last modified before this session, Size; each World its Location. Record: [SP-293].

**Why:** two projects with similar contents (a copy, a backup, the rig's test copy) look identical in the Inspector today. The
writer needs to see which package is open.

**What the user asked for:**
- The project's **folder name**, **full path**, **created and modified dates**, and **approximate size**.
- These are **project facts, not scene facts**: they belong in the Properties tab's existing **Project** section
  ([T-0647]: `projectProperties`, `ScenePropertiesView.swift:125`; Linux `SceneInspector.cpp`), and do not change as the
  scene changes.
- **Read once, when the project opens.** The size may be slow, so it is computed on a **separate background thread** and
  shows a pending state until it is known.

**Shape (recommended):**
- A new core endpoint (for example `scrivi_get_project_file_info`), not new fields in `scrivi_get_project_metrics`. The
  metrics are re-read on every scene read, and a folder walk must not run that often. The walk is C++ (`std::filesystem`),
  so both platforms share it; each platform calls it off the main thread once per open and caches the result.
- Folder name and path are known at once; only the size (and the modified date, if it comes from the walk) waits.

**Rulings (user, 2026-11-05):**
1. **Created** is `project.json`'s `createdAt`, not the folder's filesystem date.
2. **Modified** is the newest file's mtime from the walk, labelled **"Last modified before this session"**: read once at
   open, so the writer's own autosaves do not count.
3. **Size** counts the **whole package**, `.git` snapshots and the undo-history log included ("≈ 48 MB on disk").
4. **Shared worlds:** each World section shows the world package's **path only** (no dates or size).
5. **A slow walk stops after a time limit** and the size (and modified date) show **"Unknown"**. The limit is **10 seconds**
   (user, 2026-11-05).

**Scope:** Apple (Mac and iOS) and Linux, the same shape (Linux adopts Apple's). The path is selectable for copying, like the
scene timestamps, and read-only.

**Partly done** 2026-12-17 in [SP-293] (T-0897): the **Location** row (the full path) is built on Apple and Linux. Still open:
folder name, created/modified dates, size, the worlds' paths.

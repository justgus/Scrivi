---
sprint: SP-293
epic: EP-062
status: Closed
platform: Cross
created: 2026-12-16
---

# SP-293 — `[Cross]` [EP-062] S2: the archived history on the Mac, iPad, iPhone and Linux — bindings, Archive and Delete Permanently, what the settings say

**Status:** ✅ **CLOSED** 2026-12-17 (user, 2026-12-17: *"Yes, close on green"*) — CI green at `1b2e9827` ("SP-293 complete"): Apple (run 50111989724), Linux App (run 50111989817); ScriviCore (run 50107062127, attempt 2 — its macOS jobs had not been given a runner; the push after it changed no ScriviCore file). Carried T-0894–T-0896, and T-0897, T-0898, T-0663 added during the live pass; all ✅ Verified.
**Epic:** [EP-062] → [`../../Epics/Closed/Epic-EP-062.md`](../../Epics/Closed/Epic-EP-062.md) — S2, the Epic's last (Epic Q8): **AC5**, AC2's
bindings, and **AC6**'s live passes. After [SP-292] (S1, the core).
**Carries:** [T-0894] the bindings: `walk`, `text_at`, `delete_branch` and the archive's size, in `ScriviEngine` and
`ScriviBridge`, with their tests · [T-0895] the Mac, iPad and iPhone: the stale-branches sheet and Project Settings · [T-0896]
Linux: the same.
**Size:** M — one small additive core field, two bindings, two sets of controls, live passes on four platforms.

## What reading the code found (2026-12-16, `main` at `11b81b5f`)

1. ⚠️ **The confirmation is wrong today, on both platforms.** Since [SP-292], `scrivi_history_purge_branch` archives, but the
   Mac's sheet (`StaleBranchesSheet.swift`) and Linux's dialog (`EditorShell.cpp`, `purgeStaleBranches`) still say *"This
   permanently discards the abandoned branch and its edits. It cannot be undone."* Fixing it is this Sprint's first job.
2. **The controls are the same on both platforms**, by EP-047's parity: menu **Project ▸ Purge Stale History Branches…**
   (`ScriviApp.swift:351`, `:597`; Linux `EditorShell`), a list of stale branches each with **Purge** and a confirmation; and
   Project Settings ▸ **Undo History**: *Maximum undo events* (*"Oldest edits fall off once this limit is reached. The current
   text is always kept."*) and *Stale after (days)* (`ProjectSettingsSheet.swift`, `ProjectSettingsDialog.cpp`).
3. **The sheet is shared SwiftUI**, so the Mac, iPad and iPhone change together (`ScriviManuscriptTests-iOS.swift:923` renders it).
4. **Neither platform binds the three new endpoints.** `ScriviEngine.swift` and `ScriviBridge` bind `purge_branch` only. The
   visionOS stub must gain each new method (`scripts/check-engine-stub-parity.sh`).
5. **The archive's size has no source.** `scrivi_history_get_settings` is a MEMORY call (`SCRIVI_PROJECT_MEMORY_READ`): it may
   not list a folder. The store can keep the size in memory: counted at open (a write call, which may read files) and grown by each
   archive it writes.
6. **Sizes are already shown with the platform formatters** (`ByteCountFormatter`, `ArcadeView.swift:1005`; Linux
   `QLocale::formattedDataSize`, `SceneInspector.cpp:1934`).
7. **A stale branch for the live pass exists:** dumas-prose-timelines-history's branches date from November, past 7 days.

## Questions — ✅ Q1–Q8 as recommended (user, 2026-12-16: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The menu item and the sheet's name.** "Purge" now means keep. | **Project ▸ Stale History Branches…**, the sheet / dialog titled **Stale History Branches**. The footer: *"Branches you undid away from and haven't touched for the "Stale after" days in Project Settings. Archiving keeps them in the project's history; deleting removes them for good."* |
| **Q2** | **What each branch offers.** | **Archive** — no confirmation: nothing is lost, and the branch leaves the redo choices. **Delete Permanently…** (destructive) — the confirmation that stands today, now true: *"This permanently discards the branch and its edits. It cannot be undone, and it will not be in the project's history."* |
| **Q3** | **The capacity row.** | **"Undo reaches back"** with the events as its value, and the hint *"Older edits leave undo but stay in the project's archived history. The current text is always kept."* `0` still means no limit. |
| **Q4** | **The archive's size** (EP-062 Q7). | `scrivi_history_get_settings` gains **`archiveBytes`** (additive), kept in memory by the store (finding 5). Project Settings ▸ Undo History shows a read-only row **"Archived history"** — *"70 MB"* by the platform's formatter, *"None"* at 0. No command to delete it (EP-062 Q7). |
| **Q5** | **The walk with no UI yet.** | **Bind `walk`, `text_at` and `delete_branch` now and test them** (EP-062 AC2: bound on Apple and Linux); the Trunk ([EP-065]) gives the walk its surface. Swift types `HistoryWalkPage`, `HistoryWalkEvent`. |
| **Q6** | **"Archive All"?** | **No.** One branch at a time, as today; nobody has asked for more. |
| **Q7** | **Tests.** | **Core:** `archiveBytes` after open, after an archive, 0 without one. **Mac:** interop tests for the three bindings and `archiveBytes` (a capacity-50 history past a compaction, as SP-292's). **iOS:** the sheet still renders (the existing iOS test). **Linux:** `branch_smoke` §6 archives one branch and deletes another, reading the walk for both; a `ScriviBridge` binding test for each new endpoint. |
| **Q8** | **Live pass.** | On a **copy** of dumas-prose-timelines-history: the Mac, iPad and iPhone from Xcode, Linux on `scrivi-vm` from your push. Archive one stale branch, delete another; Project Settings shows the new rows and a size that grows after a close. Then the Epic's Audit Check and close. |

## Endpoints (additive, R1)

- `scrivi_history_get_settings` — gains `archiveBytes` (Q4). No new call.
- Bound, not new: `scrivi_history_walk`, `scrivi_history_text_at`, `scrivi_history_delete_branch` ([SP-292]).

## Acceptance criteria

- [x] **AC1** — [T-0894] the three endpoints and `archiveBytes` bound and tested on Apple and Linux; the visionOS stub in step
      (EP-062 AC2).
- [x] **AC2** — [T-0895] the Mac, iPad and iPhone: the menu, the sheet (Archive, Delete Permanently…), Project Settings as Q1–Q4.
- [x] **AC3** — [T-0896] Linux: the same, word for word.
- [x] **AC4** — the live pass (Q8) on all four; CI green (EP-062 AC5, AC6).

## Implementation (2026-12-16)

### ✅ T-0894 — the bindings (AC1)
- **Core:** `scrivi_history_get_settings` returns `archiveBytes`. `HistoryStore::archiveBytes_` is set by `scrivi_history_open`
  (the size of `history/archive/`, 0 when there is none — ⚠️ `byteSize` gives −1 for a missing path, so the open checks first)
  and grown by `writeArchive`. A compaction repeated after a crash counts its file twice until the next open (a `shortcut:`
  comment says so). `scrivi.h` documents it. Test `[SP-293]` in `HistoryCApiTests.cpp`: 0, then the bytes on disk after reopening.
- **Apple:** `ScriviEngine.historyDeleteBranch`, `historyWalk` (`HistoryWalkPage`, `HistoryWalkEvent`), `historyTextAt`;
  `HistorySettingsResult.archiveBytes`; the visionOS stub in step (`check-engine-stub-parity.sh` clean). Interop test
  `historyWalkTextAtDeleteAndArchiveBytes` (`ScriviInteropTests.swift`).
- **Linux:** `ScriviBridge::historyDeleteBranch`, `historyWalk`, `historyTextAt`; `HistoryCapture::purgeBranch(id, permanently)`.

### ✅ T-0895 — the Mac, iPad and iPhone (AC2)
- **Project ▸ Stale History Branches…** (both menus in `ScriviApp.swift`, the toolbar's Tools menu, the History card's line).
- `StaleBranchesSheet.swift`: each branch has **Archive** and **Delete Permanently…**, both `.borderless` (two buttons in a Form
  row otherwise both fire on any tap on iOS); the confirmation is Delete's alone, in Q2's words; Q1's footer.
- `ProjectSettingsSheet.swift`: **Undo reaches back** with Q3's hint; the stale-days hint names the new menu item; the read-only
  **Archived history** row (`ByteCountFormatter`, "None" at 0).

### ✅ T-0896 — Linux (AC3)
- The same words: `ScriviWindow.cpp` (menu, Tools), `HistorySection.cpp`, `EditorShell::purgeStaleBranches` (**Archive**,
  **Delete Permanently…**, the confirmation `deleteConfirm`), `ProjectSettingsDialog` (**Undo reaches back**, **Archived
  history** via `QLocale::formattedDataSize`). `toolbar_smoke` expects the new item.
- `branch_smoke` §5 reads "None" for an archive not yet written; §6 deletes one stale branch (Cancel first, then Delete — never
  the default) and archives the rest, then reads the whole history through the bridge: the deleted branch is gone, each archived
  one is there marked `purged`, and `historyTextAt` reads it. A deliberate break (Archive deleting) failed four checks.

### Checks (2026-12-16)
- ctest **1035/1035** (Mac, Debug). Mac interop **479/479**. iOS **41/41** (iPhone 18 Pro, iOS 27.2). The Apple CI's lint
  scripts and `check-abi-project-guards.sh` clean.
- Linux on `scrivi-vm` (`~/Dev/Scrivi-wip`, my copy): ctest **1040/1040** (`-j6`); every smoke passes. ⚠️ The first full smoke
  loop failed `branch_smoke` because my deliberate break was still built in: restoring with `rsync -a` gave the source its older
  Mac timestamp, so the build skipped it. Rebuilt after a `touch`, `branch_smoke` and `toolbar_smoke` pass.
- ✅ **AC4: the live pass (Q8) and CI** — passed (steps 1–10; step 11 not observable), CI green at `1b2e9827`.

## Live pass (Q8) — on a COPY of dumas-prose-timelines-history

Its branches date from November, so several are stale at the default 7 days.

1. **Mac:** open the copy. **Project ▸ Stale History Branches…** — the item's new name; the sheet lists branches, each with
   **Archive** and **Delete Permanently…**, and the footer says what each does.
2. **Archive** one branch: no question; it leaves the list. **Rescan**: it stays gone.
3. **Delete Permanently…** another: the question reads *"This permanently discards the branch and its edits. It cannot be
   undone, and it will not be in the project's history."* **Cancel** keeps it; then **Delete N steps** removes it.
4. **Project ▸ Project Settings… ▸ Undo History:** **Undo reaches back** and its hint; **Archived history** reads a size or
   *None*. Close the project and open it again: the size is the same or larger, never smaller.
5. **iPad** and **iPhone** from Xcode: steps 1–4. On iPhone, tapping **Archive** archives without opening Delete's question.
6. **Linux** (`~/Dev/Scrivi`, after your push): steps 1–4 — Project ▸ Stale History Branches…, the dialog's Archive and
   Delete Permanently… buttons, Project Settings.

### Live pass result — 2026-12-17 (user)

CI green on `8895c8e4` ("SP-293 Live Pass"): Apple CI 49968854318, ScriviCore CI 49968854328, Linux App CI 49968855066.

| Step | Mac | iPad | iPhone | Linux |
|---|---|---|---|---|
| 1 | ✅ | ✅ | ✅ | ✅ |
| 2 | ✅ | ✅ | ✅ | ✅ |
| 3 | ✅ | ⚠️ | ⚠️ | ✅ |
| 4 | ✅ | ✅ | ✅ | ✅ (*"The project settings dialog is now very tall … and very narrow. Time for a redesign."* → [T-0898]) |
| 5 | — | ✅ | ✅ | — |
| 6 | — | — | — | ✅ |

⚠️ **Step 3 on iPad and iPhone:** *"No Cancel was presented. Tapping outside the popup dismissed it."* Nothing was deleted by
the dismissal. The code does supply `Button("Cancel", role: .cancel)` (`StaleBranchesSheet.swift:60`); iOS presents a
`confirmationDialog` as a popover anchored to its button and leaves the cancel-role button out, tapping outside being the
cancel. The app's other seven `confirmationDialog`s behave the same. ✅ **Ruled** (user, 2026-12-17: *"Step 3: Use an alert."*): the question is now an `.alert`, which always shows Cancel (`StaleBranchesSheet.swift:52`). ⏳ Step 3 again on iPad and iPhone.

Noted during step 1, not this Sprint's: a Finder copy of a work already in the Keep opens but is not added to the Keep → [T-0897].

## Added during the live pass — 2026-12-17

(user, 2026-12-17: *"T-0897, T-0898:  Attach to this Sprint and execute."*)

### T-0898 — Project Settings in pages — ✅ Verified

(user: *"do the layout similar to how Settings is presented on each size class in iOS"*)
- **Apple** (`ProjectSettingsSheet.swift`): a `NavigationSplitView` — a sidebar of pages beside the page where there is room
  (Mac, iPad), collapsing by itself to a list that pushes each page on iPhone, which opens on the list as Settings does.
  Pages: **Project**, **Authors**, **Relationship Types**, **Writing Surface** (with Typography: both are how the manuscript
  looks), **Undo History**. Done is on the list on iPhone, on the page elsewhere. The Mac sheet is 680×440 at least.
- **Linux** (`ProjectSettingsDialog.cpp`): the same five pages as side tabs — a list at the left, the page beside it. Every
  control is still built (the smokes reach them through the accessors), each on its page.
- ⚠️ **Project** and Typography were not in your list of four; Project is the first page, Typography sits in Writing Surface.

### T-0897 — a copy of a work in the Keep — ✅ Verified

**Confirmed** (the user: *"It looks like it did! The history is missing the items we deleted and archived during the first
live pass."*): opening a Finder copy repointed BOTH the Keep's tile (`setPath`) and the project's bookmark at the copy, so the
original's tile now opens the copy.

**Built — the copy no longer takes the original's place:**
- Apple (`AppEnvironment.swift`, `originalOfCopy`): when the bookmark for this projectID resolves somewhere else and the package
  there still holds the work, the open is a copy — its bookmark is not recorded and Add Work… does not admit it; the Keep says
  *"“X” is a copy of “Y”, which Inkwyn already knows. Inkwyn has opened it, but cannot add it to the Keep."* A work that has
  MOVED (nothing left at the old place) still has its bookmark and tile follow it.
- Linux (`KeepModel::admit`): the same rule on the Keep's `lastPath`, the same words. Test: `keep_smoke` §4.
- ⚠️ No Apple unit test: the rule lives in the app's open path with real bookmarks. Checked by the live pass.

**Changed after review** (user, 2026-12-17: *"I can't help but think that it would be better to announce the guard in a modal dialog before the project is opened, that way the writer can cancel the open if it is the wrong copy.  Also, your warning message is unreadable when the weave is displayed behind it.  Finally, I asked for an addition to the Manuscript View's properties panel.  I asked for that panel to show the project's file path."*)
- **Asked BEFORE the copy opens**, so the wrong copy can be cancelled: titled *"Project already in the Keep"* (shortened after round 2), naming the Keep's copy's full path, and that this one will not be added while that one is in the Keep — **Open the Copy** / **Cancel** (the default on
  Linux). Mac: an app-modal `NSAlert`; iOS: an alert from `iOSRootView` (`AppEnvironment.copyQuestion`); Linux: a
  `QMessageBox` in `LandingWindow::openPath`, the rule in `KeepModel::keptCopyOf`. Asked on ANY open on Apple (the bookmark is
  at stake), on any open from the Landing window on Linux. The after-the-fact Keep message is gone on Apple; Linux keeps it
  only as `admit`'s fallback.
- **Only while the work is in the Keep** (user, 2026-12-17: *"I should be able to add the original after removing the copy from the keep."*).
- **The Keep's message is readable over the weave:** on a material (Apple) or the window's colour (Linux), not bare red.
- **Properties ▸ Project ▸ Location:** the open package's full path, selectable, first in the section (`ScenePropertiesView.swift`
  `projectProperties`; Linux `SceneInspector::applyMetrics`). ⚠️ My omission: you asked for it on 2026-12-17 and I asked
  whether to attach [T-0663] instead of building it. The rest of T-0663 (dates, size, worlds' paths) stays in the backlog.

**Not built — copies as separate works** (your preference). The work's projectID is its identity in ~150 places on Apple alone:
the Keep and Shelf, bookmarks, the open-project registry (opening a copy while the original is open shows the ORIGINAL's
window today), window restoration, Spotlight, Hall editions, deep links (`scrivi://open?project=`), and Linux's equivalents.
Keying by "projectID + path" reaches all of them. ✅ **Ruled (user, 2026-12-17: *"Keep the guard only"*):** the guard is T-0897's whole scope; copies stay one work.

**Only while the work is in the Keep** (user, 2026-12-17: *"I absolutely do not want to delete the copy.  I should be able to add the original after removing the copy from the keep."*): removing a tile frees the work, so the next Add Work… of any copy admits it and
the bookmark follows. Apple loads the Keep first if the app opened straight into a project. Linux already went by the Keep.

**Your current state:** your tile and bookmark point at the copy. To put it right, keep the copy: **Remove from the Keep** the
tile, then **Add Work…** the original.

### Checks (2026-12-17)

Mac interop 479/479 (before the Keep-only change, which compiled; the tests could not launch while your Inkwyn was open); iOS 41/41 (iPhone 18 Pro, 27.2); Linux on `scrivi-vm` (`Scrivi-wip`): all 56 smokes pass, `keep_smoke`
§4 included — `accessibility_smoke`'s I-0346 timing ratio failed once while the Mac was building and passed alone. ScriviCore
unchanged since `8895c8e4`.

After the review changes (2026-12-17): iOS 41/41; the Mac app and its tests build (the tests could not launch while your
Inkwyn was open); Linux all 56 smokes pass, `keep_smoke` §4's copy question included.

### T-0663 — the project's file facts in Properties — ✅ Verified

(user, 2026-12-17: *"Attach and build"*). Filed 2026-11-05 (Q1–Q5 ruled) but never indexed, so never planned — its index row was added 2026-12-17.
- **Core:** `scrivi_get_project_file_info` → `{path, folderName, createdAt?, complete, sizeBytes?, lastModified?}`; one walk of the
  whole package (hidden files and `.git` included, Q3) by `util::walkPackage`, which gives up at 10 s (Q5: then size and
  modified are absent → "Unknown"). Created is `project.json`'s (Q1). `UNLOCKED`: a 10-second walk must not hold the
  project's lock against its own saves. `scrivi_get_project_metrics`' worlds gain `path` while available (Q4).
- **Read ONCE per open** (Q2: "Last modified before this session"): Apple `ProjectSession.readFileInfo()` from
  `AppEnvironment.loadProject`; Linux `SceneInspector::setContext` when the project changes. Off the main/GUI thread.
- **Properties ▸ Project:** Folder, Location, Created, Last modified before this session, Size ("≈ 48 MB on disk";
  "Reading…" until known), then the counts. Each **World** section: its Location.
- **Tests:** `[SP-293]` walk test (sizes, hidden files, newest mtime, a passed deadline) and C ABI test (path, folder,
  created, size equals the bytes on disk, timestamp shape); the metrics test checks a world's path; Swift interop
  `projectFileInfoCrossesTheBoundary`; Linux `inspector_stack_smoke` reads the rows.
- **Checks:** core (Mac) all pass, the endpoint guard check included; Linux core 1042/1042, all 56 smokes; iOS 41/41; the Mac
  app and its tests build — ⚠️ the Mac tests (the new Swift test included) did NOT run: your Inkwyn was open throughout.
- ⚠️ **Caught by the Linux run:** libstdc++'s file clock puts its zero in 2174, so a walk starting "newest" at `{}` never
  found a newer file and the date was always missing. It starts at `min()` now.

### Live pass, added steps

7. **iPad, iPhone:** step 3 again — the question is an alert with **Cancel** and **Delete N steps**.
8. **Project Settings**, all four platforms: Mac, iPad and Linux show a list of five pages beside the page; iPhone opens on
   the list and pushes each page, with Done on the list. Every setting is on its page and still takes effect.
9. **A copy**, Mac, iPad and Linux (after the repair above — remove the tile, Add Work… the original): with the original in the Keep, duplicate it in Finder/Files, then Add
   Work… the copy. Before it opens, a question names the Keep's copy's path: **Cancel** opens nothing; **Open the Copy** opens it,
   and the Keep is unchanged; the original's tile still opens the original. Then remove the tile and Add Work… the copy: it is admitted, and its tile opens the copy.

10. **Properties ▸ Project**, all four platforms: **Folder**, **Location** (the full path), **Created**, **Last modified before
    this session** (stays put while you write), **Size** ("≈ … on disk"); each World section shows its **Location**. Open the
    copy and see its own folder and path.
11. **The Keep's message** (any — e.g. a work that cannot be added) is readable over the weave.

### Live pass, round 2 — 2026-12-17

(user, 2026-12-17: *"Stpes 7, 8, and 9 pass.  The modal dialog is verified (On Linux the title runs off the dialog reducing its utility.  Perhaps the title shoudl simply be \"Project already in the Keep\").  T-0663 is verified."*)
- Steps **7, 8, 9** ✅ on their platforms; the question before a copy opens ✅.
- ⚠️ On Linux the question's title ran off the dialog → the title is now **"Project already in the Keep"** on every platform.
- **T-0663 ✅ Verified** (step 10).
- **T-0894–T-0898 ✅ Verified** (user, 2026-12-17: *"My word on 894-898 is verified."*).
- **CI on `1f424919`** ("SP-293 Live Pass 2"): Apple CI ✅ (run 50107062196), Linux App CI ✅ (50107062132); ScriviCore CI
  (50107062127): both Ubuntu jobs ✅ (sanitizers included), both macOS jobs ❌ **never ran** — *"The job was not acquired by
  Runner of type hosted even after multiple attempts"* (GitHub's macOS capacity). ⏳ The title change and these records are
  not pushed yet; their push re-runs CI.
- **Step 11 not observable** (user, 2026-12-17: *"I can't see the Keep's message as we moved it to a modal dialog"*): the copy
  notice is now the question, and the Keep's remaining messages (a work that cannot be added, an unreachable one) do not
  come up in ordinary use. The material/window-colour backing is in place but unseen.
- **Mac tests, round 2:** the first run crashed — Inkwyn was still open when it launched (user, 2026-12-17: *"Sorry, I told you
  Inkwyn was closed when it was not."*). Rerun: 478/480, the new `projectFileInfoCrossesTheBoundary` passing; the two issues
  were T-0735's fixed sleep for the Ground's recomposition under a full parallel run — its suite alone passes 55/55. After
  the title change: Mac and iOS build, Linux `keep_smoke` passes.

## Not in this Sprint

- Any surface for the walk: the Trunk's ([EP-065]). Deleting archived history (EP-062 Q7). An Archive All (Q6).

## Build order

1. [T-0894] `archiveBytes` in the core; the bindings and their tests.
2. [T-0895] and [T-0896], the confirmation's wording first (finding 1).
3. The live pass.

*Last Updated: 2026-12-17 (**✅ CLOSED** (user, 2026-12-17: *"Yes, close on green"*); CI green at `1b2e9827` ("SP-293 complete"): Apple (run 50111989724), Linux App (run 50111989817); ScriviCore (run 50107062127, attempt 2 — its macOS jobs had not been given a runner; the push after it changed no ScriviCore file).)*
*Last Updated: 2026-12-17 (**Close authorized on green CI** (user, 2026-12-17: *"Yes, close on green"*); ⏳ the push.)*
*Last Updated: 2026-12-17 (**T-0894–T-0898 ✅ Verified** (user, 2026-12-17: *"My word on 894-898 is verified."*); ⏳ CI on the push, then the close.)*
*Last Updated: 2026-12-17 (**T-0663 attached and built** (user, 2026-12-17: *"Attach and build"*).)*
*Last Updated: 2026-12-17 (**T-0897: asked before a copy opens; the Keep's message readable; Properties ▸ Location** (user, 2026-12-17: *"I can't help but think that it would be better to announce the guard in a modal dialog before the project is opened, that way the writer can cancel the open if it is the wrong copy.  Also, your warning message is unreadable when the weave is displayed behind it.  Finally, I asked for an addition to the Manuscript View's properties panel.  I asked for that panel to show the project's file path."*).)*
*Last Updated: 2026-12-17 (**T-0897: the guard only while the work is in the Keep** (user, 2026-12-17: *"I absolutely do not want to delete the copy.  I should be able to add the original after removing the copy from the keep."*).)*
*Last Updated: 2026-12-17 (**T-0897 → 🟠**: the guard only (user, 2026-12-17: *"Keep the guard only"*).)*
*Last Updated: 2026-12-17 (**step 3 → alert; T-0897 partly and T-0898 built** (user, 2026-12-17: *"Step 3: Use an alert.  T-0897, T-0898:  Attach to this Sprint and execute."*); T-0897's copies design awaits a ruling.)*
*Last Updated: 2026-12-17 (**live pass recorded**: all steps pass except step 3's missing Cancel on iPad/iPhone, awaiting ruling; CI green on `8895c8e4`.)*
*Last Updated: 2026-12-16 (built: T-0894–T-0896 🟠 Implemented - Not Verified; the live pass written.)*

*Last Updated: 2026-12-16 (→ 🟡 Active (user, 2026-12-16: *"Activate and implement"*); T-0894–T-0896 → `Task-active.md`.)*

*Last Updated: 2026-12-16 (Q1–Q8 ruled as recommended (user, 2026-12-16: *"As recommended"*); still 🔵 Planning.)*

*Last Updated: 2026-12-16 (created in 🔵 Planning (user, 2026-12-16: *"Plan S2"*); Q1–Q8 to rule.)*

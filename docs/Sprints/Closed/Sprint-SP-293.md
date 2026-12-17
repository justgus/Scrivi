---
sprint: SP-293
epic: EP-062
status: Active
platform: Cross
created: 2026-12-16
---

# SP-293 — `[Cross]` [EP-062] S2: the archived history on the Mac, iPad, iPhone and Linux — bindings, Archive and Delete Permanently, what the settings say

**Status:** 🟡 **ACTIVE** 2026-12-16 (user, 2026-12-16: *"Activate and implement"*) — **built**: T-0894–T-0896 🟠 Implemented - Not Verified; ⏳ the live pass and CI — created 2026-12-16 (user, 2026-12-16: *"Plan S2"*); ✅ **Q1–Q8 ruled as recommended** (user, 2026-12-16: *"As recommended"*).
**Epic:** [EP-062] → [`../../Epics/Epic-EP-062.md`](../../Epics/Epic-EP-062.md) — S2, the Epic's last (Epic Q8): **AC5**, AC2's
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

- [ ] **AC1** — [T-0894] the three endpoints and `archiveBytes` bound and tested on Apple and Linux; the visionOS stub in step
      (EP-062 AC2).
- [ ] **AC2** — [T-0895] the Mac, iPad and iPhone: the menu, the sheet (Archive, Delete Permanently…), Project Settings as Q1–Q4.
- [ ] **AC3** — [T-0896] Linux: the same, word for word.
- [ ] **AC4** — the live pass (Q8) on all four; CI green (EP-062 AC5, AC6).

## Implementation (2026-12-16)

### 🟠 T-0894 — the bindings (AC1)
- **Core:** `scrivi_history_get_settings` returns `archiveBytes`. `HistoryStore::archiveBytes_` is set by `scrivi_history_open`
  (the size of `history/archive/`, 0 when there is none — ⚠️ `byteSize` gives −1 for a missing path, so the open checks first)
  and grown by `writeArchive`. A compaction repeated after a crash counts its file twice until the next open (a `shortcut:`
  comment says so). `scrivi.h` documents it. Test `[SP-293]` in `HistoryCApiTests.cpp`: 0, then the bytes on disk after reopening.
- **Apple:** `ScriviEngine.historyDeleteBranch`, `historyWalk` (`HistoryWalkPage`, `HistoryWalkEvent`), `historyTextAt`;
  `HistorySettingsResult.archiveBytes`; the visionOS stub in step (`check-engine-stub-parity.sh` clean). Interop test
  `historyWalkTextAtDeleteAndArchiveBytes` (`ScriviInteropTests.swift`).
- **Linux:** `ScriviBridge::historyDeleteBranch`, `historyWalk`, `historyTextAt`; `HistoryCapture::purgeBranch(id, permanently)`.

### 🟠 T-0895 — the Mac, iPad and iPhone (AC2)
- **Project ▸ Stale History Branches…** (both menus in `ScriviApp.swift`, the toolbar's Tools menu, the History card's line).
- `StaleBranchesSheet.swift`: each branch has **Archive** and **Delete Permanently…**, both `.borderless` (two buttons in a Form
  row otherwise both fire on any tap on iOS); the confirmation is Delete's alone, in Q2's words; Q1's footer.
- `ProjectSettingsSheet.swift`: **Undo reaches back** with Q3's hint; the stale-days hint names the new menu item; the read-only
  **Archived history** row (`ByteCountFormatter`, "None" at 0).

### 🟠 T-0896 — Linux (AC3)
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
- ⏳ **AC4: the live pass (Q8) and CI** — yours.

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

## Not in this Sprint

- Any surface for the walk: the Trunk's ([EP-065]). Deleting archived history (EP-062 Q7). An Archive All (Q6).

## Build order

1. [T-0894] `archiveBytes` in the core; the bindings and their tests.
2. [T-0895] and [T-0896], the confirmation's wording first (finding 1).
3. The live pass.

*Last Updated: 2026-12-16 (built: T-0894–T-0896 🟠 Implemented - Not Verified; the live pass written.)*

*Last Updated: 2026-12-16 (→ 🟡 Active (user, 2026-12-16: *"Activate and implement"*); T-0894–T-0896 → `Task-active.md`.)*

*Last Updated: 2026-12-16 (Q1–Q8 ruled as recommended (user, 2026-12-16: *"As recommended"*); still 🔵 Planning.)*

*Last Updated: 2026-12-16 (created in 🔵 Planning (user, 2026-12-16: *"Plan S2"*); Q1–Q8 to rule.)*

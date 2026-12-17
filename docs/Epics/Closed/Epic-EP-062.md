# Epic EP-062 — CLOSED

## EP-062: `[ScriviCore]` **History Retention** — trace a project from its first word to its final edit

**Status:** ✅ **CLOSED** 2026-12-17 (user, 2026-12-17: *"Apply and close"*) — AC1–AC6 met through [SP-292] and [SP-293]; Apple CI and Linux App CI ✅ green on `1b2e9827` (runs 50111989724, 50111989817); ScriviCore CI ✅ green on `1f424919` (run 50107062127, attempt 2), and `1b2e9827` changed no ScriviCore file. Audit Check [`Audit-Check-20261217-EP062.md`](../../Audits/Audit-Check-20261217-EP062.md): F-1–F-4 applied.
Was 🔵 **DRAFT** 2026-12-16 (user, 2026-12-16: *"No current Sprint.  No current Epic.  Please Plan EP-062."*); ✅ **Q1–Q9 ruled 2026-12-16, every one as recommended** (user, 2026-12-16: *"As recommended"*). Was 🔵 Proposed 2026-11-28 (user, 2026-11-28: *"Yes, create a Proposed backlog Epic for the history-retention revisit."*).
**Date Created:** 2026-11-28 · **Target Close Date:** —
**Origin:** Revision 0.4 ruling R2 (user, 2026-11-28): *"we need to revisit history purge. I think it may be valuable to be
able to trace a project's history from its first word to its final edit."* The Trunk ([EP-065]) discovers
whatever history exists (Spec §6, *Discovery* of "removed/superseded historical material, including inactive branches"),
so what the history keeps decides what the Trunk can find.
**Goal:** No edit a writer made is lost to the history's housekeeping. From any project, the core can walk every event it
holds — every branch, purged or not — from the first text the history has to the latest edit, and give the manuscript's
text at any of them. Opening a project costs no more than it does today, however long the project's life.

### What exists (read 2026-12-16)

- **The cap:** 20,000 events per project (`HistoryStore.hpp:34`, `capacityEvents`; `0` = unlimited), set per project in
  Project Settings (`ProjectSettingsSheet.swift`, Linux `ProjectSettingsDialog.cpp`). Past it, `HistoryService::evictToCapacity`
  (`HistoryService.cpp:1169`) folds the oldest event into the floor text and **deletes every branch off the old root**.
- **The purge:** branches whose tip is older than 7 days (`staleBranchDays`) are listed by `scrivi_history_list_stale_branches`
  and deleted one at a time, with confirmation, by `scrivi_history_purge_branch` — **only when the writer asks** (a menu
  command opens `StaleBranchesSheet.swift`; Linux `EditorShell.cpp:3836`). Nothing purges on its own.
- **The compaction** (SP-200, [`../Scrivi_History_Load_Design_v0_1.md`](../../Scrivi_History_Load_Design_v0_1.md) §2): at open
  and close it rewrites the log as the LIVE tree only, so evicted and purged events, already gone from memory, **leave the disk
  too**. It is also why opening is cheap: dumas-prose-timelines-history (25,000 events) went 49 MB → 11.7 MB, 0.72 s → 0.33 s.
- The history design's own estimate (§11): 100k events ≈ 30–40 MB on disk, **50–100 MB in memory** — the reason for the 20,000 default.
- A project created before EP-019 starts its history at a **seed** of its text then, not its first word. Git snapshots
  (`scrivi_enable_git_snapshots`) are opt-in and hold files, not edits.
- `history/` travels inside an `.inkwynarchive` (`ProjectArchive::excluded` skips only caches, indexes and temp files).

So "first word to final edit" is two problems: **keeping** what eviction and purge delete today, and doing it **without**
replaying or holding it at every open.

### Acceptance Criteria (draft)

- [x] **AC1 — Nothing is deleted by housekeeping.** Eviction past the cap and a branch purge move events out of the live
      tree into the project's **archived history**; a compaction keeps them. Undo/redo, branching and the live tree behave
      exactly as today.
- [x] **AC2 — One walk, first to last.** An additive `scrivi_history_*` read gives the whole history — archived and live, every
      branch — in order from the earliest floor, and the manuscript's text at any event. Bound on Apple and Linux, boundary-tested.
- [x] **AC3 — The open costs what it costs today.** Opening replays only the live tree; the archive is read only when asked.
      Measured on dumas-prose-timelines-history and a generated 100,000-event history: open time and memory within SP-200's
      figures, whatever the archive's size; the figures recorded in the Sprint.
- [x] **AC4 — Existing projects adopt it at their next open**, rewriting nothing in place (the load design's ruling 1). What was
      evicted or purged before this Epic stays gone, and nothing says otherwise.
- [x] **AC5 — The writer's controls say what they now do**, on the Mac, iPad, iPhone and Linux alike: the capacity row and the
      stale-branches sheet / dialog (Q2, Q3); the archive's size where Q7 rules.
- [x] **AC6 — Safety and tests.** The archive is written through the write queue, crash- and pulled-drive-safe like a
      compaction (load design §2.2); round-trip, crash-point and old-log tests; a Linux smoke; live passes on all three Apple
      platforms and `scrivi-vm`; CI green.

### Questions (✅ ruled 2026-12-16, every one as recommended (user, 2026-12-16: *"As recommended"*))

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **How is everything kept?** (a) Unlimited live tree (`capacityEvents = 0`): simplest, but open time and memory grow with the project's whole life. (b) **Archive**: the live tree stays a working window; evicted events and purged branches go to read-only files beside the log. (c) As today. | **(b).** It keeps everything and keeps AC3, and it reuses the compaction: what compaction now drops, it writes to the archive first. |
| **Q2** | **What does the 20,000 become?** | **The size of the live window** (how far undo and the branch map reach), default unchanged. Relabelled on both platforms; `0` still means no window (everything live). |
| **Q3** | **What does purging a branch become?** | **It archives the branch** (it leaves the live tree and the branch map, and stays discoverable). ⚠️ A writer may need text truly gone (privacy): keep a separate, confirmed **Delete Permanently** on the same sheet / dialog, which today's purge becomes. |
| **Q4** | **The archive's form.** | `history/archive/arch-NNNNNN.jsonl`, the same record shapes the log uses (b1–b3), **append-only, never rewritten**, written at compaction before the log is. One file per compaction that archived something. It travels in `.inkwynarchive` already. |
| **Q5** | **How much reading does this Epic build?** | **The walk and the text at an event (AC2) only.** The full-text index over history (roadmap stage 11) and the Palimpsest are the Trunk's ([EP-065]); AC2 is what they stand on. |
| **Q6** | **Projects from before EP-019.** | **Accept the seed as their first word.** Their earlier text is not recoverable from history; the git snapshots are opt-in and not used. Said in the Epic, not in the app. |
| **Q7** | **Disk.** An archive grows forever (dumas: Replace All records are ~77% of its bytes). | **Show the archive's size** in Project Settings beside the capacity row; **no cap, no automatic deletion.** A "Delete Archived History…" command waits until a writer needs it. |
| **Q8** | **Sprints.** | **Two.** **S1** `[ScriviCore]`: the archive at eviction, purge and compaction; the walk (AC2); the 100,000-event generator and the measurements (AC1–AC4, AC6's core part). **S2**: the bindings and the controls on Apple and Linux, Delete Permanently, the archive's size, live passes (AC5, AC6). |
| **Q9** | **Order.** | **Next**, and before the Trunk ([EP-065]), which depends on it. Nothing else waits on it; [SP-228] waits on the Trunk. |

### Out of scope

The full-text index and discovery (the Trunk, [EP-065]); recovering history already evicted or purged; per-object histories
(World objects, the Arcade's metadata and marks); git snapshots; a size cap or automatic clean-up of the archive.

**Before:** the Trunk's discovery (Revision 0.4 roadmap stage 11).

### Sprints

| Sprint | Scope | Status |
|---|---|---|
| [SP-292] | S1 `[ScriviCore]`: the archive at eviction, purge and compaction; Delete Permanently in the core; the walk and the text at an event; the 100,000-event measurements (AC1–AC4, AC6's core part) ([T-0891]–[T-0893]) | ✅ Closed 2026-12-16 → [`../Sprints/Closed/Sprint-SP-292.md`](../../Sprints/Closed/Sprint-SP-292.md) |
| [SP-293] | S2 `[Cross]`: the bindings, Archive and Delete Permanently on the Mac, iPad, iPhone and Linux, the settings' wording, the archive's size, live passes (AC2's bindings, AC5, AC6) ([T-0894]–[T-0898], [T-0663]) | ✅ Closed 2026-12-17 → [`../Sprints/Closed/Sprint-SP-293.md`](../../Sprints/Closed/Sprint-SP-293.md) |

### Scope Notes

- 2026-11-28 — created 🔵 Proposed (Revision 0.4 R2).
- 2026-12-16 — 🔵 Draft; Q1–Q9 ruled as recommended.
- 2026-12-16 — 🟡 Active; S1 = [SP-292] planned (T-0891–T-0893) (user, 2026-12-16: *"Activate and plan S1"*).
- 2026-12-16 — ⚠️ [SP-292] finding 5: a log not yet compacted still holds what it dropped, so an existing project's first compaction archives it. AC4's "stays gone" is true only where the log was already compacted.
- 2026-12-16 — [SP-292] Q1–Q8 ruled as recommended (user, 2026-12-16: *"As recommended"*).
- 2026-12-16 — [SP-292] built; ⚠️ since then both apps' purge confirmation says "permanently discards", which is no longer true — [SP-293]'s first fix.
- 2026-12-16 — [SP-292] ✅ Closed on green CI (user, 2026-12-16: *"Verify and Close SP-292 once the CI is green."*).
- 2026-12-16 — S2 = [SP-293] planned (T-0894–T-0896) (user, 2026-12-16: *"Plan S2"*).
- 2026-12-16 — [SP-293] Q1–Q8 ruled as recommended (user, 2026-12-16: *"As recommended"*).
- 2026-12-17 — [SP-293] live pass: all but iOS step 3 pass; CI green on `8895c8e4`. Step 3 → an alert; T-0897 (a copy in the Keep) and T-0898 (Project Settings pages) attached (user, 2026-12-17: *"T-0897, T-0898:  Attach to this Sprint and execute."*).
- 2026-12-17 — [SP-293] ✅ Closed on green CI (user, 2026-12-17: *"Yes, close on green"*); T-0663 and T-0894–T-0898 ✅ Verified.
- 2026-12-17 — Audit Check: F-1–F-4, applied as recommended. ✅ **EP-062 CLOSED** (user, 2026-12-17: *"Apply and close"*).

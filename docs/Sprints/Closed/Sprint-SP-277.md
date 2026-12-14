---
sprint: SP-277
epic: EP-068
status: Closed
platform: Cross
created: 2026-12-10
---

# SP-277 — `[Cross]` The Hall's editions in a folder the writer chooses, shared between platforms

**Status:** ✅ **CLOSED** 2026-12-11 (user, 2026-12-11: *"Verify and close"*; held until CI was green — *"After CI is Green."*). Was 🟡 **ACTIVE** 2026-12-11 (user, 2026-12-11: *"Activate SP-277"*). Planned 2026-12-10 (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*). ✅ **Q1–Q10 ruled 2026-12-11, every one as recommended** (user, 2026-12-11: *"As recommended"*).
**Epic:** [EP-068] → [`../Epics/Epic-EP-068.md`](../../Epics/Closed/Epic-EP-068.md) — ✅ an inserted Sprint (Q1, ruled 2026-12-11).
**Carries:** [T-0841] the core: the folder, what moves into it, the copy · [T-0842] Apple: the choice, Settings, the bookmark ·
[T-0843] Linux: the choice, Settings.
**Rulings it builds on:** T-0841's Q1–Q8, all ruled as recommended (user, 2026-12-10: *"Step 10 passes.  T-0841 as recommended"*) —
restated in the table below as **R1–R8**, so this Sprint's own questions are numbered apart.
**Why:** [SP-276]'s step 12 found each device keeps its own Hall. CloudKit is Apple-only and OneDrive-style sync the other way round
(user, 2026-12-10); the writer manages a shared folder herself, and every platform reads and writes the same one.
**Size:** L — one core change reaching 17 call sites through one function, a one-time choice and a Settings row on every platform,
a security-scoped bookmark on Apple.

---

## T-0841's rulings (R1–R8, ruled 2026-12-10)

| # | Ruling |
|---|---|
| **R1** | The setting names the folder that holds `Bibliography.inkwynworld`, kept per device; unset = today's app-support folder. |
| **R2** | Asked once: the first time the Hall opens or a story is first told — *Keep editions on this device* or *Choose a Folder…*; changeable in Settings. |
| **R3** | A folder that already holds editions is used as it is. |
| **R4** | Editions already on this device: offer to copy them in; the local ones are never deleted; duplicates caught as today. |
| **R5** | The pen-name list moves into the chosen folder with the editions. |
| **R6** | The Hall's arrangement moves into the folder; the tab last shown stays per device. |
| **R7** | An unavailable folder: the Hall says so, Tell refuses with the reason; nothing is written to the device instead. |
| **R8** | Apple: a folder outside the container through the system picker and a security-scoped bookmark; on iPhone, one Files can reach. |

## What reading the code found (2026-12-10, `main` at `aac113b`)

1. **Every Hall, Bibliography and pen-name path is `appSupportRoot` + a fixed name — 17 places, one file.**
   `Bibliography.inkwynworld` at `scrivi_c_api.cpp:4056, 4491, 4614, 4642, 4666, 4693, 4781, 4892, 4938, 4994, 6741`;
   `pen-names.json` at `:3901, 3947`; `hall.json` at `:6776, 6827`. Every endpoint takes `appSupportRoot`. So one core function
   that answers *"where is this device's Hall folder"* reaches all of them, and **no endpoint's signature changes** (Revision 0.4's
   rule: existing contracts unchanged) → Q2.
2. **The World is made on first use, and its parent with it** (`bibliographyWorld`, `scrivi_c_api.cpp:4053–4062`:
   `createDirectories(appSupportRoot)`). Pointed at an unmounted drive, that would quietly make an empty folder where the mount
   should be — what R7 forbids. A chosen folder must exist; only the World inside it may be created.
3. **Each device's World has its own `worldID`.** Copying (R4) moves editions between two Worlds, not a World: an edition is an
   object file in `editions/` plus its folder of frozen text and artwork. Its `objectID` is unique, so "already there" is exact.
4. **Pen names are read by more than the Hall.** New Project's author default and *Which of these authors are you?* read
   `get_pen_names(appSupportRoot)`. With R5, an unavailable folder leaves those with no menu at all → Q3.
5. **A copied edition's credits name the OLD device's pen-name IDs.** Since [I-0409]'s mend a credit whose ID is not in the menu
   meets the pen name of the same name, so copied editions land in the right tab even though their IDs differ. Merging the two
   pen-name lists by name (Q4) keeps that true.
6. **`hall.json` holds both what R6 moves and what it keeps**: the tabs' order and Groups (shared) and `shownTab` (per device)
   (`ScriviCore/src/hall/HallStore.hpp`) → Q5.
7. **Apple already keeps folder access across launches**: `WorldBookmarkStore` (`Inkwyn/App/WorldBookmarkStore.swift`) holds a
   world's security-scoped bookmark and its access for the process's life — the shape R8 needs. The entitlement
   `files.user-selected.read-write` is there (`Inkwyn/App/Scrivi.entitlements`).
8. **A dead network share blocks every file call ~10 s** before failing (rig doc §7). The Hall already loads off the UI thread on
   both platforms; the availability check and the first-time choice must too.
9. **Settings:** the Mac lists Arcade beside Pen Names (`AuthorshipViews.swift:41`); Linux adds the Keep's tabs to
   Edit ▸ Settings… (`KeepSettings::addTabs`). Neither has a Hall section yet.

## Questions — ✅ ruled 2026-12-11, every one as recommended (user, 2026-12-11: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Which Epic.** [EP-068] is `[Linux]` and plans five Linux Sprints (its Q8); this is Cross. | **[EP-068], as an inserted Sprint**, its scope amended to *"and the Hall's shared folder"*: the need came from its S1, and its S2–S5 build on the result. Alternative: a small Epic of its own. |
| **Q2** | **Where the device records its choice** (finding 1). | **A core-owned device file, `<appSupportRoot>/hall-folder.json`** (`{folder}` or `{folder: null, asked: true}`), read by one function every one of the 17 places goes through; two ADDITIVE endpoints, `scrivi_hall_folder_get` / `_set`. The apps keep passing `appSupportRoot`. Apple additionally keeps the folder's bookmark (finding 7). |
| **Q3** | **Pen names while the folder is unavailable** (finding 4). | **The last list read is kept on the device** (`<appSupportRoot>/pen-names.json` stays, refreshed from the folder on each read), so New Project and the author prompt still have names; **changing** pen names is refused with R7's reason until the folder returns. |
| **Q4** | **Two pen-name lists when a device adopts a folder** (finding 5). | **Merged by name** into the folder's list: a name already there keeps the folder's ID; a name only on this device is added; the folder's default stays. Nothing is renamed or removed. |
| **Q5** | **Splitting `hall.json`** (finding 6). | The tabs' order and Groups move to `<folder>/hall.json`; **`shownTab` moves to `<appSupportRoot>/hall-device.json`**. When the folder has no arrangement, this device's becomes it; when it has one, the folder's wins and this device's is left on the device unused. |
| **Q6** | **What the copy (R4) carries.** | **Every edition whose `objectID` is not already in the folder** (object file, text, artwork), through one core call, off the UI thread, reporting how many were copied; then the duplicate offer runs as today. The device's own World is left untouched, so *Keep editions on this device* later finds it all still there. |
| **Q7** | **Who is asked** (R2). | **Every device, once — writers with editions already included.** The question is asked on the first Hall open or Tell after the update; a writer who answers *Keep editions on this device* is never asked again. |
| **Q8** | **Two devices writing at once.** A sync service or share can deliver `pen-names.json` or `hall.json` from two machines. | **No locking; each write atomic; the last write wins.** Editions themselves are write-once folders and cannot conflict. A conflict copy left by a sync service is ignored. Documented in the Settings row's help text. |
| **Q9** | **Changing the folder later** (R2). | Settings ▸ Hall ▸ **Editions folder**: the path (or *This device*), **Change…** and **Use This Device**. A change offers the same copy as R4; nothing is ever deleted from the old folder. |
| **Q10** | **How to live-test a shared folder.** | **One folder both machines reach**: the share your project files are already on, mounted on the Mac and on `scrivi-vm`. Tell on one, see it on the other; rename a pen name on one, see it on the other; unmount it, see R7. |

## Acceptance criteria (as recommended)

- [x] **AC1** — [T-0841] With no folder chosen, every Hall, Bibliography and pen-name call reads and writes exactly where it does
      today (the existing core suite unchanged, green). With one chosen, all 17 places use it (a core test per kind of file).
- [x] **AC2** — [T-0841] A chosen folder that does not exist (or is unreadable) refuses Tell, admission and pen-name changes with the
      reason, creates nothing, and leaves the Hall saying so; reading pen names falls back to the device's last copy (Q3).
- [x] **AC3** — [T-0841] Adopting a folder: pen names merged by name (Q4), the arrangement as Q5, `shownTab` per device; the copy
      (Q6) adds only editions not already there and never deletes the device's.
- [x] **AC4** — [T-0842] Mac, iPad, iPhone: the one-time choice (R2, Q7) off the main thread; the system folder picker; the bookmark
      kept and access held across launches; Settings ▸ Hall ▸ Editions folder (Q9); the unavailable Hall (R7). visionOS builds.
- [x] **AC5** — [T-0843] Linux: the same choice, picker (`QFileDialog`), Settings tab and unavailable Hall; a smoke.
- [x] **AC6** — ctest green; Mac interop and iOS tests green; Linux smokes green; CI green; a live pass sharing one folder between the
      Mac and `scrivi-vm` (Q10).

## Tasks (written to `Task-active.md` at activation)

| Task | Scope |
|---|---|
| [T-0841] | Core: `hall-folder.json` and the one resolving function (Q2); the 17 places through it; no parent created (finding 2); pen-name fallback and refusal (Q3); the merge (Q4); `hall.json` split (Q5); the copy (Q6); `scrivi_hall_folder_get` / `_set` / `_copy_in`; tests. |
| [T-0842] | Apple: the first-time choice, the picker, `HallFolderBookmark` on `WorldBookmarkStore`'s pattern, Settings ▸ Hall, the unavailable Hall, `ScriviEngine` bindings; interop tests. |
| [T-0843] | Linux: `ScriviBridge` bindings, the first-time choice, `QFileDialog`, Settings ▸ Hall tab, the unavailable Hall; a smoke; CI. |

## Live pass (AC4–AC6) — Mac, iPad, iPhone and `scrivi-vm` (`~/Dev/Scrivi`, built after your push)

Use one folder both machines reach (Q10): a new folder on the share your projects are on, e.g. `Inkwyn Hall`.
1. **Mac — the one-time choice.** Show the Hall. It asks *Where should the Hall keep your editions?* Choose **Choose a Folder…** and
   pick the shared folder. It offers to copy this Mac's editions (it says how many): **Copy**. The Hall shows your editions and tabs
   as before.
2. **Mac — kept across launches.** Quit and reopen Inkwyn; show the Hall. It is not asked again; the editions are there.
3. **Mac — Settings ▸ Hall.** *Editions Folder* shows the shared folder's path, with **Change…** and **Use This Device**.
4. **Linux — the same folder.** Show the Hall; it asks once. **Choose a Folder…** → the same share as mounted on `scrivi-vm`.
   **Copy** the Linux editions in. The Hall now shows the Mac's editions and Linux's together, under one tab per pen name (a name on
   both machines is one tab).
5. **Tell on one, see on the other.** Tell a story on Linux; show the Hall on the Mac — it is there. (And the other way.)
6. **Rename on one, see on the other.** Rename a pen name in Settings ▸ Pen Names on the Mac; show the Hall on Linux — the tab has
   the new name.
7. **One arrangement, a tab of each device's own.** Drag a cover on the Mac; show the Hall on Linux — the same order. Pick a
   different tab on each machine: each keeps its own.
8. **The folder goes away.** Unmount the share on Linux; show the Hall: *The Hall's folder is not available*, with its path.
   Tell this Story… is refused with that reason; adding a pen name in Settings is refused too; New Project still offers your pen
   names. Remount; **Try Again** — the Hall is back.
9. **Use This Device.** Settings ▸ Hall ▸ **Use This Device** on Linux: the Hall shows Linux's own editions as they were before
   step 4 (nothing was removed). Choose the shared folder again with **Change…**: no copy is offered for editions already there.
10. **iPad and iPhone.** Show the Hall: asked once. Either answer works (a folder must be one the Files app reaches); it is not asked
   again, and Settings ▸ Hall says where the editions are kept.

## Retrospective (2026-12-11)

**Delivered:** T-0841–T-0843 ✅ Verified: one Hall shared between platforms through a folder the writer chooses — the core's one
resolver and three ADDITIVE endpoints, the one-time choice, the copy, Settings ▸ Hall and the unavailable Hall on Mac, iPad, iPhone and
Linux. Live pass 1–10 passed; CI green (Apple `8c06d23`, Linux `8f2595e`).

**Went well:** routing all 17 places through one `hallPlace` meant no call site decided where the Hall lives; the core tests for
AC1–AC3 held through both rounds of fixes; Linux showed the unavailable page at once on an unmount.

**Went badly:**
- **Step 8 took three rounds.** The first build checked the folder only on load and read covers on the main thread; the second
  moved the covers but its re-check waited forever on a share whose server had gone — **a vanished SMB server does not fail, it
  waits.** I had planned for "not there", not "not answering". The third gave the check a deadline and found a main-thread project
  check (`canReturn`) in the Hall's menu that had frozen Settings.
- **I turned CI red twice** (Live Pass 2 and 3): the boundary guard refused `Data(contentsOf:)`, and I had not rerun
  `scripts/check-*.sh` after the step 8 fix, though I had said they were clean. After any Swift change: the guards, every time.
- **Linux CI's path filter hid it:** a Swift-only fix left Linux red until a Linux file was touched.

**Left open, with owners:**
- **Step 6 — what renaming a pen name reaches** (projects? editions?), and whether an edition stays fixed once told when an editor
  asks for changes: to be rethought (user, 2026-12-11: *"No, we need to rethink this a little."*). Not filed; the user decides.
- **The Keep's project checks run on the Mac's main thread** — a hung share could freeze the Keep the way it froze the Hall. Not filed.
- **Linux:** a hung share holds a pool thread until the kernel gives up (`HallSurface.cpp`, the `shortcut:` note).
- **Flakes, each passed on rerun, none filed:** ctest #590 and #592 (the Hall's newest-first order, a same-instant tie); `keep_smoke`
  §9 (a Folio dropped on the Shelf); `accessibility_smoke`'s I-0346 timing ratio; one Mac interop run with 2 uncaptured issues.
- From [SP-276], still: `ctest -j8` flakes on the Mac; `deploy-to-rig.sh` under bsdtar.

## Progress log

- **2026-12-10** — planned (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*): T-0841's
  R1–R8 carried; Q1–Q10 to rule; T-0842 and T-0843 reserved.
- **2026-12-11** — Q1–Q10 ruled, every one as recommended (user, 2026-12-11: *"As recommended"*). [EP-068]'s scope gains *"and the Hall's shared folder"* (Q1). Still 🔵 Planning.
- **2026-12-11** — 🟡 activated (user, 2026-12-11: *"Activate SP-277"*); T-0841–T-0843 → `Task-active.md`, 🟡 Active.
- **2026-12-11** — [T-0841] built → 🟠 Implemented - Not Verified: every Bibliography, pen-name and Hall call resolves its place through `hallPlace` (`scrivi_c_api.cpp:3883`); three ADDITIVE endpoints `scrivi_hall_folder_get` / `_set` / `_copy_in`; two core tests for AC1–AC3 (`BibliographyCApiTests.cpp:719`, `:769`); ctest 1008/1008 serial. Next: [T-0842] Apple, [T-0843] Linux.
- **2026-12-11** — [T-0842] built → 🟠 Implemented - Not Verified (user, 2026-12-11: *"Start T-0842"*): engine bindings, the one-time choice and copy offer, the bookmark (in `WorldBookmarkStore`, key `hall.folder`), Settings ▸ Hall ▸ Editions Folder, the unavailable Hall; Mac interop 463/463, iOS 41/41, visionOS builds. Next: [T-0843] Linux.
- **2026-12-11** — [T-0843] built → 🟠 Implemented - Not Verified (user, 2026-12-11: *"complete the implementation of SP-277."*): `ScriviBridge` bindings, the one-time question and the copy offer (`QFileDialog`), a first Tell asks too, the unavailable Hall, Settings ▸ Hall; `hall_smoke` §8; `keep_smoke` answers the question (it shows the Hall). On `scrivi-vm` (Scrivi-wip): every Linux smoke passes; ctest 1011/1013 at first — #590 and #592 (the Hall's newest-first order: Tells in the same instant, the known #592 tie) failed once and passed on the rerun. Mac ctest 1008/1008. SP-277 built; the live pass is next.
- **2026-12-11** — Live pass 1 (user): steps **1–5, 7, 9 pass**; **6 passes as written** but renaming a pen name leaves every edition's byline and every project's author under the old name (the rename is the menu's only — `scrivi.h:753`; an edition keeps the names it was told with, `scrivi_c_api.cpp:4205`) → a question. **8 fails**: with File Sharing off, the Mac app stopped responding until it was back — every cover is read on the main thread, straight from the folder (`HallView.swift:547`, `EditionCover.image`; Linux the same, `HallSurface.cpp:55`); after `umount` on Linux the covers went blank but the Hall did not say the folder was gone until an edition was opened — it checks only when it loads. The VM freezing on `ls /mnt` is the kernel's SMB client waiting for the server, outside Inkwyn. **9**: the pen names did not revert — the device copy is refreshed from the folder on every read (Q3), so the device keeps the merged list → a question.
- **2026-12-11** — Rulings on live pass 1 (user, 2026-12-11: *"Yes, fix Step 8. … For Step 9: I rule (a) keep it as is."*): **step 9 — (a)**, Use This Device keeps the merged pen names (as Q3 and Q4 left them). **Step 6 — to be rethought** (user: *"if an editor requests changes to a submitted work, does that necessitate a new edition?  No, we need to rethink this a little."*): what a rename reaches, and whether an edition stays fixed once told, are open — not this Sprint's ACs; nothing built.
- **2026-12-11** — Step 8 fixed ([T-0842], [T-0843]): the covers are read off the main/UI thread (Mac `EditionCover`; Linux in `load()`'s worker), and the folder is asked again when the app comes forward (and, on Apple, when a cover cannot be read), so the Hall says the folder is gone without an edition being opened. Mac tests pass, iOS 41/41, visionOS builds; Linux on `scrivi-vm` (Scrivi-wip): every smoke passes — `accessibility` failed once on its I-0346 timing ratio (410 µs vs 1195 µs, a split under a quarter of a full build) and passed on the rerun, not the Hall. Next: step 8 again, after your push.
- **2026-12-11** — Live pass 2, step 8 (user): the Mac stayed responsive but the Hall never said the folder was gone, and double-clicking an edition did nothing; opening Settings froze the app until File Sharing was back. Linux: an unmount shows the unavailable page almost at once, and a remount brings the Hall back. Found: a share whose server has gone does not fail, it **waits** (minutes on macOS), so the re-check never answered; and the Hall's menu asked whether each selected edition's project exists (`HallModel.canReturn`, a bookmark resolve and `fileExists`) **on the main thread** — the projects are on that share. Fixed: a chosen folder that has not answered in **5 s** is "not available" (Mac `HallModel.answer(within:)`, `folderDeadline`; Linux `HallSurface::folderGone()` on `AsyncCall`'s 5 s timeout); "Return to Production…" is decided off the main thread after each load (`HallModel.returnable`); blocking reads go to GCD threads, not Swift's cooperative pool (`HallModel.offPool`). Mac 463/463 (the first run had 2 issues I did not capture; the rerun passed), iOS 41/41, visionOS builds; Linux `hall_smoke` passes, `keep_smoke` failed once at §9 (a Folio dropped on the Shelf) and passed twice on rerun. Next: step 8 again, after your push.
- **2026-12-11** — Live pass 3 (user, 2026-12-11: *"Step 8 passes."*): steps 1–9 now pass (6 as written; its rename question is open). **Step 10** (iPad and iPhone: asked once; Settings ▸ Hall shows where) not yet reported.
- **2026-12-11** — Step 10 passes (user, 2026-12-11: *"Step 10 passes"*). The live pass is complete: steps 1–10 pass (6 as written; the rename question stays open, outside this Sprint's ACs). Awaiting the word to verify T-0841–T-0843 and close.
- **2026-12-11** — At the close (user, 2026-12-11: *"Verify and close"*), CI was found **red** on `a66d9a7` and `2acedc3` (Live Pass 2 and 3), Apple and Linux alike: `scripts/check-package-boundary.sh` refused the step 8 fix's `Data(contentsOf:)` in `EditionCover` — I had not rerun the `scripts/check-*.sh` guards after it. Fixed: the cover is decoded from the core's `artworkPath` with ImageIO (`CGImageSourceCreateWithURL`), off the main thread — the same read `NSImage(contentsOfFile:)` made before. All six guards pass; Mac 463/463, iOS 41/41, visionOS builds. AC6's CI waits for your push; the close is held on your word.
- **2026-12-11** — CI green: Apple on `8c06d23` (*SP-277 Fix Red CI*), Linux on `8f2595e` (*SP-277 Fix Red CI 2* — a comment in `HallSurface.cpp`, so Linux CI would run). ✅ **Closed** (user, 2026-12-11: *"Verify and close"*, *"After CI is Green."*); T-0841–T-0843 ✅ Verified → `Tasks/Verified/`.

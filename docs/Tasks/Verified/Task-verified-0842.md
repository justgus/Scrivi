# Verified Task — T-0842

**Sprint:** [SP-277] · **Epic:** [EP-068] · **Platform:** `[Apple]`
✅ **USER-VERIFIED 2026-12-11** (live pass steps 1–10 on Mac, iPad, iPhone and `scrivi-vm` (user, 2026-12-11: *"1-5 pass"* … *"Step 8 passes."*, *"Step 10 passes"*); Mac ctest 1008/1008, interop 463/463, iOS 41/41, visionOS builds; Linux smokes on `scrivi-vm`; CI green — Apple on `8c06d23`, Linux on `8f2595e`) (user, 2026-12-11: *"Verify and close"*, after CI went green on `8f2595e` (user, 2026-12-11: *"After CI is Green."*)).
**Archived:** 2026-12-11.

---

## ✅ T-0842 — `[Apple]` The Hall's editions folder on Mac, iPad and iPhone

**Epic:** [EP-068] · **Sprint:** [SP-277] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-277.md`](../../Sprints/Closed/Sprint-SP-277.md) · **Status:** ✅ **Verified** 2026-12-11 (user, 2026-12-11: *"Verify and close"*, after CI went green on `8f2595e` (user, 2026-12-11: *"After CI is Green."*)); was 🟠 Implemented - Not Verified 2026-12-11 (user, 2026-12-11: *"Start T-0842"*) · **Date Requested:** 2026-12-10 (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*)

**Scope:** the one-time choice (R2, Q7) off the main thread; the system folder picker; `HallFolderBookmark` on `WorldBookmarkStore`'s pattern, access held across launches; Settings ▸ Hall ▸ Editions folder (Q9); the unavailable Hall (R7); `ScriviEngine` bindings; interop tests; visionOS builds (AC4).

**Built (2026-12-11):**
- `Inkwyn/Engine/ScriviEngine.swift:1146` `hallFolderGet` / `hallFolderSet` / `hallFolderCopyIn`, `HallFolder` at `:3399`; visionOS stubs at `:2709` (parity check clean).
- `Inkwyn/App/HallModel.swift:134` — the folder, `choosingFolder` (R2, Q7: set by `load()` while the device has not been asked), `chooseFolder` (the picker's URL bookmarked in `WorldBookmarkStore` under `hall.folder`, access held for the process), `copyIn`; `load()` shows an unavailable folder (detail `hallFolderUnavailable`) as R7, not as an error.
- `Inkwyn/App/AppEnvironment.swift:259` — the bookmark activated, and the pen names read, off the main thread at launch.
- `Inkwyn/Views/HallView.swift:2221` `HallFolderChoice` (the one-time choice, then the copy offer), shown by the Hall (`:76`) and by a first Tell (`:851`); `:2279` `HallFolderUnavailable` (R7); `:2297` `HallFolderSettings` — Settings ▸ Hall ▸ Editions Folder: where, **Change…**, **Use This Device**, the copy offer (Q9), at `Inkwyn/Views/HallTree.swift:831`.
- Tests: `Inkwyn/Tests/ScriviInteropTests.swift:9497`, `:9526`. Mac interop **463/463** (one run had the T-0739 Weave timing test fail; it passed on the rerun, unrelated), iOS **41/41**, visionOS builds, `scripts/check-*.sh` clean.
- ⚠️ The tests choose folders through the engine, not `HallModel.chooseFolder`: that touches the host app's real bookmark store.

**Live pass 1, step 8 fix (2026-12-11, user: *"Yes, fix Step 8."*):** with File Sharing off the app stopped responding — every
cover was read on the main thread, from the folder. `EditionCover` (`Inkwyn/Views/HallView.swift`) now reads its art off the main
thread (the title card shows meanwhile) and, when it cannot, has the Hall ask again; `HallModel.recheckFolder()` asks, off the
main thread, when the app comes forward (`scenePhase`) and reads the Hall again only if the answer changed. Mac tests pass,
iOS 41/41, visionOS builds.

**Live pass 2, step 8 fix (2026-12-11):** a share whose server has gone waits instead of failing — so `HallModel.answer(within:)`
gives the folder check 5 s (`folderDeadline`), then shows R7 (`folderGone()`); `returnable` (found off the main thread after each
load) replaces `canReturn` in the Hall's menus, which resolved the project's bookmark on the main thread; `offPool` keeps blocking
reads off Swift's cooperative pool.

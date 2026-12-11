# Verified Task — T-0843

**Sprint:** [SP-277] · **Epic:** [EP-068] · **Platform:** `[Linux]`
✅ **USER-VERIFIED 2026-12-11** (live pass steps 1–10 on Mac, iPad, iPhone and `scrivi-vm` (user, 2026-12-11: *"1-5 pass"* … *"Step 8 passes."*, *"Step 10 passes"*); Mac ctest 1008/1008, interop 463/463, iOS 41/41, visionOS builds; Linux smokes on `scrivi-vm`; CI green — Apple on `8c06d23`, Linux on `8f2595e`) (user, 2026-12-11: *"Verify and close"*, after CI went green on `8f2595e` (user, 2026-12-11: *"After CI is Green."*)).
**Archived:** 2026-12-11.

---

## ✅ T-0843 — `[Linux]` The Hall's editions folder on Linux

**Epic:** [EP-068] · **Sprint:** [SP-277] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-277.md`](../../Sprints/Closed/Sprint-SP-277.md) · **Status:** ✅ **Verified** 2026-12-11 (user, 2026-12-11: *"Verify and close"*, after CI went green on `8f2595e` (user, 2026-12-11: *"After CI is Green."*)); was 🟠 Implemented - Not Verified 2026-12-11 (user, 2026-12-11: *"complete the implementation of SP-277."*) · **Date Requested:** 2026-12-10 (user, 2026-12-10: *"So let's wive it, close SP-276, and plan the next sprint with T-0841."*)

**Scope:** `ScriviBridge` bindings; the one-time choice; `QFileDialog`; a Settings ▸ Hall tab (Q9); the unavailable Hall (R7); a smoke; CI (AC5).

**Built (2026-12-11):**
- `platforms/linux/src/ScriviBridge.hpp:658` / `.cpp:2349` `hallFolderGet` / `hallFolderSet` / `hallFolderCopyIn`.
- `platforms/linux/src/HallSurface.cpp` — `load()` reads the folder first; an unavailable one (`hallFolderUnavailable`) shows the
  `hallUnavailable` page (R7, `:113`), not an error; `:301` `askWhere` (the one-time question, then `QFileDialog`; hook
  `askFolder`); `:319` `whenAsked` (a first Tell asks too, Q7 — `LandingWindow.cpp:497`); `:329` `chooseFolder` (off the UI
  thread; the copy offered through `confirmCopy`, R4); `:352` `settingsPane` — Settings ▸ Hall (Q9, `ScriviWindow.cpp:753`).
- `LandingWindow::showDestinationPage` shows the Hall page while its folder is unavailable.
- Tests: `platforms/linux/tests/hall_smoke.cpp:321` §8 (asked once; chosen, copied, Settings says where; gone: the page and Tell
  refused, nothing created; back; Use This Device). `keep_smoke` answers the question (it shows the Hall).

**Live pass 1, step 8 fix (2026-12-11):** covers are read and scaled in `load()`'s worker, not in `rebuildGrid` on the UI thread
(`HallSurface.cpp`, `art_`); `recheckFolder()` asks again when the app becomes active (`QGuiApplication::applicationStateChanged`),
so an unmounted folder shows the `hallUnavailable` page without waiting for an edition to be opened.
**Live pass 2 (2026-12-11):** a folder check or load that times out (`AsyncCall`'s 5 s) shows the page too (`folderGone()`).

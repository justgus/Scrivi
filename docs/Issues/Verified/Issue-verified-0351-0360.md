# Verified Issues: I-0351 – I-0360

Issues the user has VERIFIED, archived out of `Issue-active.md`.
⚠️ **A new decade.** ✅ **I-0341–I-0350 are in [`Issue-verified-0341-0350.md`](Issue-verified-0341-0350.md).**

| ID | Title | Severity | Sprint | Status |
| -- | ----- | -------- | ------ | ------ |
| **I-0351** | `[Linux]` **Every repaint of the manuscript walks the whole document: the scene-break rules ask Qt for each separator's geometry, then drop the off-screen ones** — ~95,000 `blockBoundingRect` calls per keystroke on 1,186 scenes. Found in [SP-183] step 0. → [details](#i-0351) | Medium | [SP-183] | ✅ **Verified 2026-11-05** (the user's live pass on scrivi-vm: no lag) |
| **I-0357** | `[Linux]` **Toggling "Show chapter titles in manuscript" styles the wrong lines until the project is reopened** | Medium | SP-207 | ✅ **Verified 2026-11-09** |
| **I-0358** | `[CI]` ScriviCore CI's **macOS sanitizers** job takes 3 to 56+ minutes, almost all of it in Build. **Cause** (the 51-min Build of run "SP-208 Live pass 2", 2026-11-10): `cmake --build build --parallel` with no count is an **unbounded `make -j`** under the Makefile generator, so all 267 compiles started within 8 s, then nothing finished for 39 min — sanitized compiles thrashing a 3-core runner's memory (the scrivi-vm OOM of 2026-11-11, again). The Linux CI uses Ninja and is bounded. Still running 30 min in on `c979b63`. **Fix:** `--parallel "$(getconf _NPROCESSORS_ONLN)"` (`.github/workflows/scrivi-core-ci.yml:57`). **Verify:** the macOS sanitizers Build step in single-digit minutes on the next pushes. **First run with the fix** (`98fe9cf`, 2026-11-12): all four jobs green; macOS sanitizers Build **66 s**, the whole job 3 min 20 s. **Second** (`1aaffb3`): macOS sanitizers job **4 min** in all, green. (The plain macOS job of that run was cancelled before any runner took it — no steps ran; green on re-run.) ⚠️ Earlier unfixed runs also had fast Builds, so this needs a few more pushes in a row. | Low | — | ✅ **Verified 2026-11-24** (user, 2026-11-24: *"I-0358: Verified."*) |
| **I-0353** | `[Cross]` **Every paragraph format (Heading 1–3, Bullet list, Numbered list, Body) is refused on an EMPTY line (the Mac flashes, Linux beeps): the writer must type the text first, then format it** (user, 2026-11-05, [SP-183] live pass). ✅ Ruled: what is typed next takes the format. → [details](#i-0353) | Medium | [SP-244] | ✅ **Verified 2026-11-24** |
| **I-0356** | `[Apple]` **The visionOS target does not build: `EditorView.swift` uses `.inspector(isPresented:)` and `.inspectorColumnWidth`, which visionOS does not have** | Medium | — | ✅ **Verified 2026-12-30** |
| **I-0359** | `[Linux]` **Heap corruption at exit: the indent smoke printed `indent-ok`, then died (`malloc_consolidate(): unaligned fastbin chunk detected`)** — Linux App CI x86_64 + Qt 6.4, **2 of 2 on `1aaffb3`**; clean on arm64 (scrivi-vm, Docker Qt 6.4) | High | — | ✅ **Verified 2026-12-30** |
| **I-0352** | `[ScriviCore]` An intermittent failure of `findByID performs NO directory scan on the happy path` → [details](#i-0352) | — | [SP-315] | ✅ **Verified 2027-01-01** |
| **I-0355** | `[ScriviCore]` Intermittent ctest failures — temp folders named only by the clock → [details](#i-0355) | — | [SP-315] | ✅ **Verified 2027-01-01** |
| **I-0360** | `[Linux]` `structural_baseline_smoke` fails once in four on its I-0348 on-screen check → [details](#i-0360) | — | [SP-315] | ✅ **Verified 2027-01-01** |

*Last Updated: 2026-11-24 (**I-0353** archived with [SP-244]'s close (user, 2026-11-24: *"close SP-244"*).)*

## I-0351: `[Linux]` Every repaint of the manuscript walks the whole document for the scene-break rules

**Found:** 2026-11-05, [SP-183] step 0 (`indent_probe`, a throwaway in a copy of the repo: the real `ManuscriptEditor` and
`ManuscriptPresenter` over 1,186 scenes, ~17,500 blocks, Docker, Qt 6.4.2 and 6.10.2, Debug).
**What:** `ManuscriptEditor::paintEvent` (`platforms/linux/src/ManuscriptEditor.cpp:1188–1205`) draws each scene-break rule by
calling `blockBoundingGeometry` for **every** separator in the manuscript, and only then skips the off-screen ones
(`:1204`). [SP-204] found that `blockBoundingGeometry` walks from the first visible block to the one asked for, laying out
every block between, so every paint walks the whole document.
**Measured** (a backtrace from inside the walk confirms `ManuscriptEditor::paintEvent` is the caller):

| | Today | Culled by block number first (probe only) |
|---|---|---|
| `blockBoundingRect` calls per keystroke | ~95,000 | ~180 |
| 20 keystrokes | 88 ms | 16 ms |
| Blocks laid out after the first show | 1,243 | 39 |

**Why it matters:** about 3.6 ms per keystroke on synthetic text, more on a real book. [SP-183]'s indent layout runs per laid-out
block, so with this walk in place a keystroke cost 18 ms instead of 1 ms; [SP-184] adds chapter dividers to the same loop.
**Fix (proposed):** the same as [SP-204]'s branch marks: cull each separator by block number against the visible range before
asking for its geometry. Tested by counting layout calls per keystroke, with a mutation that removes the cull.
**Fix (2026-11-05):** `ManuscriptEditor::paintEvent` culls each separator by block number before its geometry
(`platforms/linux/src/ManuscriptEditor.cpp:1207`), through `visibleBlockNumbers()`, now shared with [SP-204]'s branch marks.
**Evidence:** `indent_smoke` §5 (80 scenes): one keystroke asks for a bounded number of block rectangles; the mutation that
removes the cull is caught (3,772). On a dumas-sized manuscript (1,186 scenes), 20 keystrokes 88 → 21 ms (Qt 6.4.2, Docker).
**Status:** ✅ **Verified 2026-11-05** (user, 2026-11-05: *"all three re-test steps passed."* · *"C1, C2, C3, and C6 all passed."*; pass 1: *"But there was no lag"*).

---

## I-0357: `[Linux]` Toggling "Show chapter titles" styles the wrong lines until the project is reopened

**Reported:** 2026-11-09 by the user on scrivi-vm (build 1.0.367, `87fea0f`), during [SP-207]'s Linux live pass (unrelated to
it): *"when I change the project setting "Show Chapter Titles in Manuscript" the result is never correct. If I change the option
from checked to unchecked, the first sentence in many chapters (but not all) becomes the Chapter Title typeface. If the option
goes from unchecked to checked, the Chapter titles appear in body text format. This is only a display issue because if I
immeditely quit the app and reload, the chapter heading and first chapters are all properly displayed. In either direction."*
**Cause (read from the code, not yet proved by a test):** `EditorShell::applyChapterTitles` →
`SceneDocument::setShowChapterTitles` → `reflowAllChapterHeadings` → `reflowBoundaryAt(i)` for each chapter. Each call edits the
document (`cursor.insertText(desired)`) and only THEN shifts `segments_[i..].bodyStart` by the length change
(`SceneDocument.cpp`, `reflowBoundaryAt`). `QSyntaxHighlighter` restyles the edited blocks synchronously, inside `insertText`, and
`ManuscriptPresenter::highlightBlock` decides "chapter title" by `sceneOf(line) < 0`, which reads those not-yet-shifted
offsets (`sceneIndexForEditablePosition`). So the edited lines are classified against stale positions: a body's first line can
read as "outside any scene" (title face), and a new title can read as body text. Nothing restyles those blocks afterwards; a
reopen builds everything from correct offsets. "Many but not all" fits: whether a stale offset lands on the wrong side
depends on each boundary's length change.
**Fix direction:** restyle the boundary blocks once the offsets are current (after the reflow) — each chapter boundary's lines,
not the whole manuscript — and a test that toggles both ways and checks each line's format.
**Apple:** not reported; Apple rebuilds its storage on the toggle.
**Fixed 2026-11-09 (SP-207, user: *"fold I-0357 into SP-207 and fix it"*):** `SceneDocument::reflowBoundaryAt`
(`platforms/linux/src/SceneDocument.cpp`) now shifts the scene offsets BEFORE `insertText`, so the presenter restyles the edited
lines against current offsets. One function, so every title rewrite is covered: the toggle, a chapter rename, a new chapter,
a merge or paste that moves a boundary.
**Test:** `chapter_titles_smoke` gained `titleFaceRight` — the lines drawn in the title face must be exactly the titles shown —
at load, after titles off and after titles on. ✅ Red without the fix, on scrivi-vm: off → *"drawn: Alpha one. / Beta one. /
Gamma one. | expected: "*; on → *"drawn: Gamma one. | expected: The Abbé / Chapter 2 / Chapter 3"* (the user's two symptoms).
✅ Green with it.
**Status:** ✅ **Verified 2026-11-09** (user, 2026-11-09: *"I-0357 verified, close SP-207"*). Archived when [SP-207] closed.

---

## I-0353: `[Cross]` A paragraph format on an empty line is refused

**Reported:** the user, 2026-11-05, during [SP-183]'s live pass: *"On the mac, when I select "Format->Heading 1" with nothing
selected, the screen flashes at me. I have to type the text, and then select it, and then select heading 1."*
**Measured** (`scrivi_markdown_paragraph_edit`, macOS build, 2026-11-05): **every paragraph format** — `heading1`, `heading2`,
`heading3`, `bulletList`, `numberedList`, `body` — is `refused` on a blank line after a paragraph and in an empty scene. With the
caret INSIDE a paragraph and nothing selected, it works (`heading1` on `First.` → `# First.`): no selection is needed, only
text on the line. ✅ **Bold and Italic already behave as ruled:** on a blank line `word_range` finds no word, so the platform
inserts the PENDING pair and what is typed next is bold or italic.
**Where:** the core refuses (`ScriviCore/include/scrivi/scrivi.h:1248`, `paragraph_edit`); the Mac beeps on a refusal
(`ManuscriptTextView.swift:2626`, `NSSound.beep()`), Linux too (`ManuscriptEditor.cpp:1517`, `QApplication::beep()`).
✅ **RULED (user, 2026-11-05):** *"That is an excellent question. Your assumption of the scrivi functionality implies that it
should be so."* · ✅ **Widened (user, 2026-11-05):** *"I-0353 should apply to all the format options."* — every Format command on
an empty line applies to what is typed next, as word processors do, instead of refusing: Heading 1–3 and the two lists
start the line as that kind (Bold and Italic already do, through the pending pair). ⚠️ **Body**, on a line that is already
body, has nothing to change: under the ruling it succeeds silently rather than flashing — to confirm at planning. ⚠️ An empty `# ` line is stored Markdown, so it is a core change,
made the same way on both platforms.
**Fixed 2026-11-24 ([SP-244], Q2) in the core** (`paragraphEdit`, `markdown/Editing.cpp`), so the Mac, iOS and Linux all follow:
- a caret on an EMPTY line (or in an empty scene): Heading 1–3 and the lists start the line with the marker alone (`# `, `- `,
  `1. ` — numbered after an ordered list continues it); Body succeeds with nothing to change, and the hosts skip it (no
  flash, no history event: `FormatStep.unchanged`; Linux `applyFormat`).
- ➕ found on the way: a caret at the very END of a scene, after text, was refused too (no block starts there) — it now
  formats that last paragraph. 12 lines of the parity fixture were Apple's old refusals; they carry `why: "I-0353"`.
- a selection of blank lines is still refused.
**Tests:** `markdown ABI: [I-0353] …` (every format, empty scene and blank line, numbering, Body, the refused selection);
the parity fixture (165 recorded differences, was 153).
**Status:** ✅ **Verified 2026-11-24** (user, 2026-11-24: *"we alerady verified all this.  These all passed."*). Archived when [SP-244] closes.

---

## I-0356: `[Apple]` The visionOS target does not build — `.inspector` is unavailable there

**Seen:** 2026-11-06, building `ScriviApp-visionOS` during [SP-206] (`xcodebuild -workspace Scrivi.xcworkspace -scheme
ScriviApp-visionOS -destination 'generic/platform=visionOS Simulator' build`). The build fails with two errors, both in code
SP-206 did not touch:
- `EditorView.swift:563` — `'inspector(isPresented:content:)' is unavailable in visionOS`
- `EditorView.swift:570` — `'inspectorColumnWidth(min:ideal:max:)' is unavailable in visionOS`

SP-206's new files (`ProjectArchiveFlow.swift`, the engine stub entries) report no errors there.
**Likely cause (from the history, not bisected):** `b657410` ("SP-199 in progress") changed the modifier's comment from
"macOS:" to "iOS too, at width regular" (SP-199, EP-055). That change most likely moved `.inspector` out from under a
platform guard that had kept it off visionOS. `ScriviEngine`'s stub is `#else` for everything that is not macOS or iOS, so
this view code compiles for visionOS too.
⚠️ **Why it went unnoticed:** the same reason as [I-0253]. Nothing builds visionOS routinely: Apple CI is lint-only by ruling,
and `check-engine-stub-parity.sh` guards the engine stub only, not the views.
**To decide at planning:** what the visionOS editor shows in place of the Inspector column (none, a sheet, or the platform's own
ornament), and whether a routine visionOS build — or a check like the stub-parity one — should guard against a recurrence.
**Status:** ✅ **Verified** 2026-12-30 (user, 2026-12-30: *"I-0356 is verified fixed (even though the implementation is nothing more than a stub at this time)."*). `EditorView.swift` keeps `.inspector` off visionOS (`#if !os(visionOS)`), and its two errors are gone. ⚠️ The target does not build today for a DIFFERENT reason, new since 2026-12-23: filed as [I-0456].
**Was:** 🔵 Open.

---

## I-0359: `[Linux]` Heap corruption at exit in the indent smoke (CI, once)

**Status:** ✅ **Verified** 2026-12-30 (user, 2026-12-30: *"I-0359 is verified."*). Its temporary CI job, `indent-asan`, can now go: [T-0981].
**Was:** 🟠 **Resolved - Not Verified** 2026-11-30 — fixed in the core (user, 2026-11-30: *"Fix F-1 to F-7.  Execute I-359.  I am going AFK, so you have the authorization to access github.  Commit and push until you get a green CI.  When the CI is green, close EP-061."*).

**Found:** 2026-11-12, Linux App CI `ubuntu-24.04 (Qt 6.4)` on `1aaffb3` ("SP-213 live pass"), step *Indent smoke test*.
`platforms/linux/tests/indent_smoke.cpp` printed `indent-ok` — every check passed — and the process then died: glibc printed
`malloc_consolidate(): unaligned fastbin chunk detected` (17:09:34.18) and the script failed on the harness's exit status.
**Heap memory was overwritten**; glibc noticed at a later free.

**What the timing says:** the harness's stdout is a pipe (fully buffered), and an `abort()` does not flush it, yet
`indent-ok` reached the log. So `main` had returned and stdio had been flushed before the abort: **a thread still running
after `main`** (or a destructor that runs after stdio's cleanup) touched freed memory. The last work before it was §5: an
80-scene project opened, 11 keystrokes, `env.quitApplication()`, one `processEvents()`, return.
Candidates, not yet tested: the core's write-queue thread (`WriteQueue.cpp`, joined in a static's destructor while other
statics may already be gone); `DiagnosticLog`'s watchdog `g_watchdog` (a global `std::thread`); `InspectorLayoutStore`'s
`QThreadPool` of writes; an `AsyncCall` (`QtConcurrent::run`) still running at quit.

**Not reproduced:** scrivi-vm (arm64, Qt 6.x), the same source: 8 plain runs, 5 under AddressSanitizer + UBSan, 24 more four
at a time under load — all clean. Not seen in the previous 12 Linux App CI runs. The SP-213 change touched no thread (only
the Export Manuscript… prompt).

**Re-run (attempt 2, 17:39):** ⛔ **failed the same way** — `indent-ok`, then a non-zero exit (no glibc message this time,
so the damage lands differently). **2 of 2 on `1aaffb3`; the indent smoke passed on `c979b63`** (SP-212), so something in
`c979b63..1aaffb3` exposes it on x86_64. That range touches no Linux thread or the indent path: the SP-212 byline and SP-213
ePub in the core, `EditorShell::exportManuscript`, the bridge smoke, the core CI file — so the likeliest reading is a
latent memory error that a changed binary layout now trips, not a defect in the new code.
**Also clean:** scrivi-vm with CI's `SCRIVI_VERIFY_SCENE_TEXT=1` (3 runs); Docker `ubuntu:24.04` + Qt 6.4 on arm64 (the CI's
OS and Qt, not its CPU), 4 runs. **Only x86_64 CI fails.**

**Next:** the harness's exit status (abort 134 / segfault 139 / its own 1) printed by `indent_smoke.sh`; then the Linux smokes under ASan on **x86_64 with Qt
6.4** (the CI image, or the Docker image), where it happened; failing that, TSan on the quit path.

**2026-11-12 — diagnostics written (user: *"diagnostic steps will go on main"*), not yet pushed:**
`indent_smoke.sh` now prints the harness's exit status and signal (`FAIL: harness exited 134 (SIGABRT)`; checked on scrivi-vm
against a fake abort, a fake failed check and a pass). ⚠️ **TEMPORARY** CI job `indent-asan` in `scrivi-linux-ci.yml`: the
indent smoke built with `SCRIVI_ENABLE_SANITIZERS=ON` (ASan + UBSan, leaks off) on `ubuntu-24.04` x86_64, run three times
(capped at 150 min: under ASan with `SCRIVI_VERIFY_SCENE_TEXT` one run took over 15 min in Docker on arm64).
Remove it when I-0359 is resolved.

**2026-11-12 — first CI with the diagnostics (`577610b`, run 43320997652): ✅ clean everywhere.** `indent-asan` (x86_64,
Qt 6.4, ASan + UBSan on every target, `SCRIVI_VERIFY_SCENE_TEXT=1`) passed **5 of 5**, ~26 s each (the 15-min Docker figure
was arm64 only); the plain *Indent smoke test* passed too. So `577610b` does not reproduce it on x86_64 either: with the
2 of 2 on `1aaffb3`, it is intermittent or layout-dependent, and ASan has not caught it yet. **`51e608b` (run 43356759680, with SP-214): clean again** — `indent-asan` 3 of 3, the plain
indent smoke and the settings smoke (its §5 PDF included) passed. Next: watch the following runs.

**2026-11-29 — ⛔ CAUGHT by `indent-asan` on `ba837f9` (run 46315902636, [SP-246]'s push): a heap-use-after-free AT EXIT,
with both stacks.** The **write-queue thread** (`WriteQueue::loop`, `WriteQueue.cpp:207`) was running a queued
`scrivi_enqueue_save_scenes` → `scrivi_history_note_scene_persisted` (`scrivi_c_api.cpp:5004`) → `ProjectCallGuard` →
`projectLockEntry` (`ProjectLock.cpp:70`), and read the lock registry's hash table **after the main thread's `exit()` had run
`~ProjectLockRegistry` (`ProjectLock.cpp:23`)**. The entry was allocated by `scrivi_create_project` in `indent_smoke.cpp:83`.
So the first candidate above is the cause: **a static is destroyed while the write queue still has work** — the smoke's §5 quits
with keystrokes still queued. SP-246 touched no Linux or write-queue code; the change only moved the binary. ⚠️ **On a real
quit this is a crash after `main` with writes still queued** — whether those writes reach disk first is the question the fix must
answer (drain the queue before statics die, and make the registry outlive every thread).

**2026-11-30 — ✅ FIXED in the core (🟠 Resolved - Not Verified).** Both halves of the 2026-11-29 note:
- **The registry outlives every thread.** `ProjectLock.cpp` `registry()` and, in `scrivi_c_api.cpp`, `singleton()`,
  `historyRegistry()`, `projectIndexRegistry()`, `registrySceneLocator()` — every static a queued job reaches — are NEVER destroyed
  (`*new T`), so a job still landing during `exit()` cannot touch freed memory, whatever the teardown order. None of their
  destructors did work.
- **Queued writes land before the process ends.** The registry registers an exit handler, `drainAtExit`, that waits for every
  project's queue — up to 10 s each, and never on a held queue (an unreachable volume must not block the exit).
- **Test:** ctest `[I-0359]` — a forked child queues a save behind a held disk lock and calls `exit(0)`; it exits cleanly AND the
  save is on disk. ✅ Mutation-checked in a copy of the core: without the drain the save is lost and the test fails.
  ctest 928/928.
- **CI:** the `indent-asan` job (TEMPORARY, below) is the regression check on x86_64; remove it once this is verified.
- ⚠️ **Not verified by the user** — mark Verified only on the user's word.

---

## I-0352: `[ScriviCore]` An intermittent failure of `findByID performs NO directory scan on the happy path`

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Resolved 2026-12-30, [SP-315]; cause and fix: the Sprint record, "What was built").

**Found:** 2026-11-05, running the macOS ctest (Debug, `ctest --parallel 8`, 806 tests) for [SP-183], which changes no ScriviCore
code (`git diff ScriviCore` empty). **One** run reported test 396 failed (`ScriviCore/tests/integration/ObjectIndexTests.cpp:607`,
`[T-0372]`).
**Not reproduced:** passed alone; two more full parallel runs 806/806; the test 300 times in a row while a full parallel suite
ran alongside, 0 failures.
⚠️ **Which assertion failed is unknown:** the failing run's `LastTest.log` was overwritten by the single re-run (my mistake),
so its output is lost.
**Ruled out by reading:** the object index and store do no work off the calling thread (no queue or thread in
`src/objects/ObjectIndex.cpp`, `ObjectStore.cpp`); no test sweeps the shared temp folder. ⚠️ Possible, unproven: the fixture's
temp folder is named by `steady_clock` ticks only (`ObjectIndexTests.cpp:91`; 41 test files name theirs the same way,
`WriteQueueCApiTests.cpp:64` adds the process ID), so two parallel processes on one tick would share a project, and the
deterministic UUIDs would collide too. ctest starts processes milliseconds apart, so this is unlikely.
**Next:** keep each ctest run's output (`--output-on-failure` into a file) so a recurrence names the assertion.
**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md)
**Status:** ✅ Verified 2027-01-01.

---

## I-0355: `[ScriviCore]` Intermittent ctest failures — temp folders named only by the clock

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Resolved 2026-12-30, [SP-315]; cause and fix: the Sprint record, "What was built").

**Seen:** 2026-11-06, during [SP-205]: one `ctest --test-dir build-tests --parallel 8` run on macOS (813 cases) failed
`openProject - returns repairRequired when scene .meta.json is corrupt` (`OpenProjectTests.cpp`) and `applyRepair -
regenerateMetadata (scene) creates new .meta.json` (`ApplyRepairTests.cpp`). Both passed when re-run alone, and three more
full parallel runs were green. Neither test touches the archive code SP-205 added.
**Suspected cause (NOT proven):** both fixtures name their temp folder by `steady_clock::now().time_since_epoch().count()`
alone (`OpenProjectTests.cpp:28`, `ApplyRepairTests.cpp:34`). ctest runs each case in its own process, so two cases of the
same file starting together can take the same folder and remove or corrupt each other's files. **41** test files use that
naming. The newer fixtures add `getpid()` and a counter (`WriteQueueCApiTests.cpp`, `ArchiveCApiTests.cpp`).
⚠️ May be the same class as [I-0352] (`findByID performs NO directory scan on the happy path`, also intermittent under
`--parallel 8`). Check that one's fixture when this is planned.
**To do at planning:** reproduce first (repeat the parallel suite until a failure, and log the folder each fixture took);
only then change the naming, once, in a shared helper rather than in 41 places.
**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md)
**Status:** ✅ Verified 2027-01-01.

---

## I-0360: `[Linux]` `structural_baseline_smoke` fails once in four on its I-0348 on-screen check

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Resolved 2026-12-30, [SP-315]; cause and fix: the Sprint record, "What was built").

**Found:** 2026-11-13, during [SP-216]'s checks (Docker, `scrivi-linux-sp188` image, Qt 6.4.2, arm64, offscreen), in a full
sweep of every smoke run one after another after `ctest -j4`. Filed (user, 2026-11-13: *"file an Issue for the structural_baseline flake."*)
**What failed** (the run's only failures; every EP-053 baseline line before them was clean):
```
FAIL: I-0348: and on screen (caret at y=-53207, window 0–375)
FAIL: I-0348: the window shows that scene (it shows scene 40 of 40)
```
After a structural operation the caret's scene was not scrolled into view: the window showed the LAST scene and the caret sat
~53,000 px above it. **Re-runs:** 3 of 3 clean, same binary, same container. **Not this Sprint's code:** [SP-216] changed only
the menu bar's builder; this smoke never builds a start window, and its menus are wired exactly as before.
**Why it matters:** [I-0348] (✅ Verified) is "the caret goes off screen after a structural edit". A check for it that can fail
by timing either has a race in the test (it reads the scroll before a deferred scroll lands) or the fix has one (the scroll is
sometimes lost) — a writer would see the second.
**Next:** run the smoke in a loop (and under load, `stress`) to get the rate; when it fails, log the order of the scroll request
and the layout it waits on.
**Run again 2026-12-28** on `scrivi-vm`: 8 of 8 clean.
**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md)
**Status:** ✅ Verified 2027-01-01.

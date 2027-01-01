# Closed Issue (Not Verified) — I-0318

## I-0318

**Reason for Closure:** (user, 2027-01-01: *"Close I-0318 as not reproducible.  Close T-0557 and T-0118 as OBE.  Then let's go setup the test flight."*). The warning was logged once, 2026-10-23; `structural_baseline_smoke` has made the same cut in CI since 2026-10-24 and fails on any such warning, and none has come.

**Title:** Caret restored out of range after a large cross-scene cut
**Status:** ⚪ **CLOSED — Not reproducible** (2027-01-01, user-directed)
**Platform:** `[Linux]`
**Severity:** Low. Qt rejects the position and logs a warning; nothing visible broke.
**Sprint:** Not Assigned
**Date Identified:** 2026-10-23, from the rig log, [SP-188] live pass step 9 (the 49 s cut over most of
`dumas-prose-timelines`). Filed by user request (2026-10-24).

**What happened:** right after the cut's delta was applied, the log shows
`QTextCursor::setPosition: Position '1846043' out of range`. Something restored the caret (or a selection end) to its
pre-cut position, which no longer exists in the shortened document.

**User (2026-10-24):** *"I-0318 may have been me. I pasted the big text near or at the end of the document after the cut.
It warrants another test."* ✅ Added: `structural_baseline_smoke` cuts most of the document (selected forward, then
backward), pastes at its end, undoes both, and fails on any Qt `out of range` warning. ⚠️ It passes (2026-10-24, Docker, Qt 6.4): the warning does NOT reproduce on the smoke's 4-scene project, so the
cause is not yet caught. Next: the same steps on a large generated project.

**Next:** find the caller. ⏳ Not found yet: the reopen restore (`EditorShell.cpp:883–892`) is clamped; the unclamped
`setPosition` calls in `ManuscriptEditor.cpp` and `EditorShell.cpp:3064` are the candidates. Reproduce with a cut over most
of a large document in `structural_baseline_smoke`, with Qt warnings made fatal.

---

*Last Updated: 2026-11-02 (**I-0322 → ✅ Verified and archived** (built in SP-195; T-0648 passed); **I-0345 → ⚪ Closed** (user: *"don't speed up I-0345"*).)*

*Last Updated: 2026-10-24 — **I-0223** and **I-0192** moved here from `Issue-active.md` (user: kept in the backlog; not a major threat to data). Their records are in [EP-044]'s file.*

*Last Updated: 2026-10-24 — **I-0313** and **I-0202** assigned to [SP-193] (fix before the alpha, user) and moved to `Issue-active.md`.*

*Last Updated: 2026-10-24 — **I-0312 CLOSED — OBE** (user): no project uses the legacy undotted keys → `Closed/Issue-closed-0312.md`.*

*Last Updated: 2026-10-24 — **I-0317** and **I-0318** `[Linux]` filed (user) from [SP-188]'s rig live pass log: the autoscroll freeze and the out-of-range caret.*

*Last Updated: 2026-10-21 — **I-0315** moved to `Issue-active.md` (assigned to SP-191, user).*

*Last Updated: 2026-10-21 — **I-0315** `[Linux]` filed: a scene switch rewrites the previous scene's outline and to-do (found tracing [SP-191]'s GUI-thread calls).*

*Last Updated: 2026-10-21 — **I-0314** moved to `Issue-active.md` (assigned to SP-191).*

*Last Updated: 2026-10-21 — **I-0314** `[Apple]` filed: a Mac chapter split writes the scenes out of order on disk (found planning [SP-191]).*

*Last Updated: 2026-10-20 — **I-0313** `[Apple]` filed: typing into an empty scene before another empty one is credited to the next (found by [SP-187]'s test).*

*Last Updated: 2026-10-20 — **I-0312** `[ScriviCore]` filed: `keyBetween` mis-places a key next to an undotted legacy key (found testing [SP-186]).*

*Last Updated: 2026-10-12 — **I-0288 → active** (user: *"fix it inside SP-178"*; it left this file).*

*Last Updated: 2026-10-12 — **I-0288 filed** ([SP-178], measured through `scrivi_*`): after an outside edit, undo in a later session restores a mix of old and new text. Ruling owed.*

*Last Updated: 2026-10-11 — **I-0287 → active** (ruled: fix in [SP-178]; resolved, not verified — it left this file).*

*Last Updated: 2026-10-11 — **I-0287 filed** ([SP-178] `undo_smoke`): after a merge or split, undoing the next edit restores the pre-structural text (proven at the ABI).*

*Last Updated: 2026-10-08 — **I-0284 filed** ([SP-171] AC1 corpus test): a hard break in a paragraph switches off its emphasis rendering.*

*Last Updated: 2026-10-08 — **I-0277 → active** ([SP-171] activated; it left this file).*

*Last Updated: 2026-10-08 — **I-0283 → active** (ruled (a), fixed now; it left this file).*

*Last Updated: 2026-10-08 — **I-0283 filed** (user, reproduced): macOS Smart Quotes rewrite stored text outside the escape layer; ruling owed.*

*Last Updated: 2026-10-07 — **I-0281 filed** ([SP-165] L2): a first line indented 1–3 spaces shifts Apple's emphasis positions on the following lines.*

*Last Updated: 2026-10-05 — **I-0278 filed** (user): Title, Subtitle, Show chapter titles live in `UserDefaults` and do not travel with the project.*

*Last Updated: 2026-10-05 — **I-0277 filed** (user): VoiceOver reads the stored text (escapes, hidden `##`), found in SP-161 step 1.*

*Last Updated: 2026-10-03 — **stale I-0223 row and section DELETED (user)**: they carried the framing from before the 2026-09-25 rewrite (Medium, "resolve to a wrong location"), which contradicted the live record in `Issue-active.md` (Low, rewritten, [EP-044]). ✅ **I-0147 moved here** (accepted limitation). Prior note follows.*

*Last Updated: 2026-09-18 — **[I-0221] and [I-0222] user-VERIFIED and archived** to
`Verified/Issue-verified-0221-0230.md`; ⚠️ **the backlog is empty again.** ✅ **The drive-pull test that
produced I-0222 is complete.** Prior note follows.*

*2026-09-17 — **two Issues filed from ONE live pass** on a FAT32 USB volume.
✅ **[I-0221]** filed AND fixed the same day: AppleDouble `._*` sidecars
aborted project open, ⚠️ **and the sandbox's `com.apple.quarantine` stamp REGENERATED them on every
write**, so the failure recurred after any manual clean. ✅ **Fixed at the `listDirectory` chokepoint**
after the audit found ~20 scan callers, not the 3 first identified. ✅ **[I-0222]** filed AND fixed the same day:
pulling the volume reported `ScriviError 1` instead of naming the world. ✅ **`ScriviError` now conforms
to `LocalizedError`** (~15 call sites had been showing Foundation's type-name fallback) ✅ **and the two
`worldPending:`/`worldUnavailable:` spellings merged to ONE derived constant on the user's ruling.**
⚠️ **The cards emptying was ruled ACCEPTED, not a defect** — an away world's objects genuinely are not
available. ⛔ **Its first diagnosis was WRONG and the correction is kept in the record**: measurement
showed neither call in the card's load path fails at all. ✅ **The underlying pending behaviour was
CORRECT throughout: the manuscript stayed usable with the volume gone and everything restored on
reattach.**
⚠️ **Both Issues were invisible to a green suite** — fixtures build on APFS and hand-construct their
`detail` strings. Prior note follows.*

*Last Updated: 2026-09-07 — **I-0191 opened** on the user's report of an unexplained folder in the
repo root. ⚠️ **Three garbage-named, EMPTY app-support trees** (dated 2026-08-17) were deleted; ⚠️ **the
mechanism that creates them was NOT fixed.** ✅ **Root cause found by reading the code and REPRODUCED**:
`bootstrapAppSupport` validates `appSupportRoot` in no way, `AbsolutePath` is a bare `std::string`, and
the C ABI's `S()` turns NULL into `""`. ✅ **Test-suite audit (user-requested) came back CLEAN** — every
fixture cleans up via RAII and roots at an absolute `temp_directory_path()`, so ⚠️ **the suite is not the
source**; its real gap is that it can only see its OWN temp dir (AC4). ⚠️ **The exact call site that made
these three folders is NOT identified — recorded as an open question, not guessed.** Prior note follows.*

*Last Updated: 2026-08-20 Removed  references to I-0118 which is verified and does not belong here.  

2026-08-17, later same day (*\*I-0017 ✅ Verified and archived; I-0018 partly fixed and
RESCOPED\*\* — both on the user's report while reviewing this backlog. I-0017 had been fixed and confirmed long
ago and was never filed. I-0018's original complaint (no selection shown on load) is **fixed**; the remaining
behaviour — **the manuscript not scrolling to that selection** — is different from what was reported, so the
Issue is retitled and rescoped rather than left implying the whole thing is broken. ⚠️ It is flagged to be
scoped **together with I-0131 and I-0132**, which are the same underlying question — \*what does it mean to
"be at" a scene?\* — across load, click, and quit. **Backlog is now 1.** Prior note follows.)\*

\*2026-08-17 (**I-0121 and I-0122 ✅ Verified and archived** to
`Verified/Issue-verified-0121-0130.md` at the SP-106 close — both full entries removed from this file in the
same step, which is the discipline the 2026-08-16 note below says was missed twice. **Backlog is now 2:**
I-0017 and I-0018, both 🔴 Open and unassigned. Prior note follows.)\*

*2026-08-16, later same day (*\*I-0058 and I-0112 archived to `Verified/`; I-0121's code fix
applied.\*\* Both Issues had been Verified — 2026-07-09 and 2026-08-11 — and left sitting in this backlog.
⚠️ **The consistency audit earlier the same day did not catch them because it never opened this file**: it
audited `Issue-active.md`, `Issue-Documentation.md` and the `Verified/` archives, and only *grepped*
`Issue-backlog.md`. **An audit scoped to the files that usually go stale will miss the file nobody looks at**
— which is exactly where a Verified Issue goes to be forgotten. I-0121's `rebalancedKeys` guard is now applied
and proven RED-then-GREEN under UBSan (516/516); its CI and coverage halves remain open. Prior note follows.)\*

\*2026-08-16 (**I-0121 opened — ScriviCore CI has been red on every commit since 2026-07-30.**
`rebalancedKeys(1)` divides by zero (`OrderKey.cpp:179`): the ternary guards `n == 0` — already unreachable —
while the divisor is `n - 1`. ⚠️ **Invisible locally by hardware, not by luck**: arm64 returns 0 for integer
division by zero, x86-64 raises SIGFPE, so the developer Mac and the `macos-latest` runner are green while
`ubuntu-latest` crashes. Introduced by **1c42838**, confirmed by `git log -S`, matching the user's report to
the commit. **Assigned to EP-031, to be scoped at the next sprint's planning** (user ruling) together with
adding `-fsanitize=undefined` to CI, which may change the test configuration. Prior note follows.)\*

\*2026-08-11 (I-0112 opened, then **root cause corrected**. Filed as a suspected live-appearance-switch
staleness bug; the user disproved that within minutes — Dark Mode had been active for hours and the app was
launched minutes before the defect was seen, so no switch was involved. Confirmed cause is static: body-text
attribute dictionaries omit `.foregroundColor` (`:517`, `:296-298`) and `textColor` is never set, so AppKit
renders body runs as literal `NSColor.black` against an adaptive dark background. Manuscript-only, as the sole
AppKit text surface. Sprintless/unassigned. I-0017/I-0018/I-0058 unchanged.)\*

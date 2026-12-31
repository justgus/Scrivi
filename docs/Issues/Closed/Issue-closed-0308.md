# Closed Issue (Not Verified) — I-0308

## I-0308

**Reason for Closure:** (user, 2026-12-30: *"I-0308 is "closed.  not reproducible"."*). One crash, 2026-10-15; not reproduced in Docker under the sanitizers, nor on the rig since. Since [T-0612] the log records a crash's backtrace.

**Title:** Crash while typing in the Find bar
**Status:** ⚪ **CLOSED — Not reproducible** (2026-12-30, user-directed)
**Was:** ⚪ **Not reproducible** (user, 2026-10-22) — kept open in the backlog
**Platform:** `[Linux]`
**Severity:** High. The app closed with no warning; the writer's unsaved typing (if any) would be lost.
**Sprint:** Not Assigned (removed from [SP-185] 2026-10-22, user)
**Date Identified:** 2026-10-15, user, rig live pass (build 74 by its stamp; the code is commit `8ebb438`, SP-182 included)

**What happened (user):** *"Find opens with Replace row on Ctrl-Alt-F. App crashed while typing in the Find bar."*
- Before it, in the same session: a cross-scene Ctrl+C / Ctrl+V in dumas-prose-timelines (step 9), File ▸ Quit, reopen,
  and Ctrl+Z of the paste (step 10), so the manuscript had been rebuilt by two reloads.
- ⛔ No trace: `coredumpctl` is not installed on the rig and `/var/crash` is empty. The user: *"The app simply 'went away'."*
- The user, 2026-10-17: likely intermittent, *"it only occurs under certain circumstances that we haven't fully identified
  yet."*

**Next:** reproduce. Either the same steps on the rig under `gdb` (or with `coredumpctl` installed), or the same sequence in
Docker on a large generated project. Suspects, by reading only: the find bar's presented-text build after a reload, and
SP-182's presenter changes (chapter-title lines). ⏳ Not yet proven either way.

- **2026-10-17 — the Docker reproduction: NOT reproduced.** The real dumas-prose manuscript (1,153 scenes), Crimson Pro 18 pt,
  the rig pass's steps 7–11 through a real `EditorShell` under AddressSanitizer + UBSan (Qt 6.4.2, arm64, offscreen): the
  cross-scene copy and paste, a quit and reopen, the undo from the previous session, Ctrl+Alt+F, then 9 searches typed key by
  key (accented names, `e`, `the`), backspacing, and typing in the manuscript with the bar open. No memory error; the app
  survived.
- Ruled out in that setting: a use-after-free or overflow in the find bar's presented text or in SP-182's chapter-title
  drawing on this path. ⚠️ NOT ruled out: what Docker does not have — Qt 6.10.2 (the rig's), x86-64, Wayland and its primary
  selection, the network share's timing, the real dumas-prose-timelines (with timelines).
- Found on the way: [I-0309] and [I-0310], both crashes, both fixed. The diagnostic log ([T-0612]) now records a crash's
  backtrace on the rig.
- **2026-10-21 — did not recur; kept Open (user).** The rig pass on build 75 ran the same steps 9–11 without a crash. The
  user: *"keep I-0308 open. It is quite likely that the Find bar crash is related to background read collisions and will
  be taken care of in an upcoming Epic."* ⏳ No work now: the user opened a discussion of background task queuing and
  priorities (repeated gestures while an operation is pending; a Ctrl+Z queued behind the operation it undoes) and said
  *"let's not 'do' anything yet."*
- **2026-10-22 — not reproducible; removed from [SP-185] (user).** Not reproduced in Docker (2026-10-17) and not recurred on
  the rig (build 75, 2026-10-21). Moved to the backlog with no Sprint. The user's 2026-10-21 lead stands: background read
  collisions, for an upcoming Epic.

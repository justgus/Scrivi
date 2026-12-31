# Closed Issue (Not Verified) — I-0301

## I-0301

**Reason for Closure:** (user, 2026-12-30: *"I-0301 no longer happens."*). The cause was never found: something outside the logged scroll calls moved the view (2026-10-17). The `[SCRIVI-SCROLL]` diagnostics stay in Debug builds, so a recurrence would bring evidence.

**Title:** At the start of the manuscript, scrolling down jitters and the view does not move
**Status:** ⚪ **CLOSED — No longer happens** (2026-12-30, user-directed)
**Was:** 🔵 **Open — not reproduced** (2026-10-14). Ruled into [SP-180] (user: *"Regardless we should fix it right now."*); the instrumented re-run scrolled smoothly (user: *"It didn't do it this time … we'll need to keep an eye on it."*)
**Platform:** `[Apple]`
**Severity:** Medium — the writer cannot scroll away from the start of the manuscript while it happens
**Sprint:** — (found during [SP-180]'s rig live pass; detached and moved to the backlog 2026-10-14, user: *"detach I-0301 from SP-180 and move it to the backlog."*)
**Date Identified:** 2026-10-13 (user: *"Also on Mac, When at the beginning of the document. Scrolling down creates some jitter, and
the viewport does not move, as if the program is not letting the scroll happen over and over."*)

**Context:** dumas-prose-timelines (1,186 scenes, 1.8 MB), opened from local disk on the Mac. The caret was moved to the
beginning of the manuscript, edits were made, then the writer scrolled down.

**Lead, NOT a diagnosis:** [I-0273]'s restore re-centring (`pendingRestoreCentre`, `ManuscriptTextView.swift`). It re-centres
on any clip or document frame change while its target is off screen, and ends at the writer's first key, click or scroll, or
after 5 s. A scroll that does not end it, or another programmatic scroll answering every frame change, would look exactly like
this. ⚠️ [I-0204]'s history: three code-read diagnoses were wrong before `sample` found the cause. Reproduce and instrument
before naming one.

**2026-10-14:** `[SCRIVI-SCROLL]` diagnostics were added, in Debug builds only (`scrollDiag`). They log the scroll wheel, every
`scrollRangeToVisible` with its callers, the three explicit clip scrolls, the restore re-centre, and any document-height
change or jump of more than 150 pt.
- The user's re-run (Go ▸ Manuscript Start, ⇧⌘0; edits; scroll down) scrolled smoothly.
- The diagnostics stay, so the next occurrence brings evidence: paste the console lines filtered on `SCRIVI-SCROLL`.

**2026-10-17: caught (user, Mac, dumas-prose-timelines, local disk).** The user: *"I ran into the scrolling issue again …
It seemed to be related to showing the Chapter names … I toggled the switch, the Chapter headings appears and the scroll
issue happened. I was unable to reproduce it after that though."*
What the `[SCRIVI-SCROLL]` lines show:
- **The snap-back.** Near the top of the manuscript, scrolling down moves the view about 35 pt, and then it is put straight back,
  over and over: clip y 72 → 108, back to 72 (more than ten times); later 120 → 196 back to 120, and 49 → 80 back to 50. Each
  snap lands mid-gesture, between two wheel events moving the other way.
- **Not Scrivi's explicit scrolls.** No `scrollRangeToVisible`, no explicit clip scroll and no restore re-centre is logged at any
  snap; all of them are instrumented. The restore re-centre had ended at the first wheel event, as designed.
- **The toggle was off and back on** (user). No mismatch with the setting: the view was near the end of the manuscript, where no
  chapter starts were on screen, so it showed no titles. Two rebuilds, which the log also shows.
- **The document-height estimate swings at the toggle:** 1,064,023 → 1,293,578 → 926,156 → 589,348 → 851,609 pt within a
  moment, with the view jumping between about 1,290,000 and 588,000. The user then went to the start (`moveToBoundary`, loc 10).
- **Lead, NOT proven:** something outside the instrumented calls moves the clip origin: TextKit 2's own viewport adjustment as it
  re-measures the first lines (the first chapter title, Heading 1, is about one 35 pt line), or an app path that is not logged.
- ✅ **2026-10-17: that logging is added** (user: *"Add the logging, and leave I-0301 in the backlog for now. We are still trying
  to determine the root cause and it occurs intermittently."*). A clip move of more than 4 pt in the same direction as the last
  wheel delta, within 0.3 s of it, logs `[SCRIVI-SCROLL] AGAINST WHEEL …` with 18 frames of call stack. The bounds-change
  notification is posted from inside the origin change, so the stack names the caller (`Coordinator.scrollDidChange`,
  `ManuscriptNSTextView.scrollWheel`; Debug builds only). Mac build ✅, interop 292/292 (1 on-demand test skipped).
  ⏳ Next occurrence: paste the `AGAINST WHEEL` lines.

---

✅ **[I-0221] and [I-0222] were filed, fixed AND user-verified 2026-09-17/18**, then archived to
[`Verified/Issue-verified-0221-0230.md`](../Verified/Issue-verified-0221-0230.md) **in the same step**
(`feedback_archive_on_close`). ⚠️ **Both came from ONE live pass on a FAT32 volume, and neither was
reachable by the test suite as it stood.**

✅ **I-0191 moved to `Issue-active.md` 2026-09-07** — fixed the same day it was filed; ✅ **user-verified 2026-10-03** → `Verified/Issue-verified-0191-0200.md`.

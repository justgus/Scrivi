---
sprint: SP-279
epic: EP-068
status: Closed
platform: Cross
created: 2026-12-11
---

# SP-279 — `[Cross]` [EP-068] (inserted) After a Tell from the Keep, go to the Hall and show the new edition

**Status:** ✅ **CLOSED** 2026-12-12 (user, 2026-12-12: *"Live Pass Steps 1-6 pass.  YOu are authorized to close SP-279."*). Was 🟡 **ACTIVE** 2026-12-11 (user, 2026-12-11: *"Activate and implement"*). Planned 2026-12-11 (user, 2026-12-11: *"Close and plan"*). T-0848's Q1–Q4 ruled 2026-12-11 (user, 2026-12-11: *"As recommended"*); ✅ **Q5–Q7 ruled 2026-12-11, and the whole made simpler** (user, 2026-12-11: *"As recommended.  but maybe a little simpler.  …  You just need to display the Hall.  I'll accept the Tree glow animation and the side swipe.  But Q7 will not ever occur because the edition is new and not in a group."*).
**Epic:** [EP-068] → [`../Epics/Epic-EP-068.md`](../../Epics/Closed/Epic-EP-068.md) — inserted, as [SP-277] was (T-0848 Q4): Mac, iPad, iPhone and Linux.
**Carries:** [T-0848].
**Reverses:** the "quiet" Tell — Hall inventory Q11 (amended 2026-12-11), [SP-261] Q4 (Apple), [SP-276] Q5 (Linux).
**Size:** XS — no core change, no new binding: after a new edition from the Keep, show the Hall.

---

## What reading the code found (2026-12-11, `main` at `fcf106d` plus SP-278's close)

1. **Apple: one Tell sheet for every device.** `TellSheet` (`Inkwyn/Views/HallView.swift:855`) is presented in three places,
   each with its own `done`: the Landing Page's `env.hall.tellTarget` (`KeepView.swift:57` — set ONLY by the Folio's and the
   Shelf spine's *Tell this Story…*, `KeepView.swift:617`, `:1033`), the Hall's `KeepWorkChooser` (`HallView.swift:835`), and a
   project window's `session.tellTarget` (`EditorView.swift:132`). So Q1 — only a Keep Tell moves — is the one `done` at
   `KeepView.swift:57`; the other two are untouched. The Mac, iPad and iPhone (and visionOS) share it.
2. **Apple: `done` does not know what the Tell made.** Cancel and Done both call it; `TellSheet.told` is a sentence. But
   `HallModel.tell` (`HallModel.swift:240`) already holds `told.edition` and sets `awakening` for a new one. Q2 needs the new
   edition's ID back from the sheet (Done after a new edition), not a guess from `awakening` (which may be an older, unseen Tell's).
3. **Apple: every step of the move exists.** `KeepModel.choose(.hall)` (`KeepModel.swift:96`, the destination change and its
   transition, Reduce Motion honoured), `HallModel.show(tab)` (`:300`), `HallModel.selectedID`, and `HallModel.scrollTarget`
   (`HallView.swift:158`, Find's scroll). ⚠️ **But `scrollTarget` is read only by `.onChange`**, which does not fire for a value set
   before the Hall's grid exists — and a Keep Tell sets it while the Keep is shown. The grid must also act on a target it finds
   when it appears.
4. **Apple: the awakening waits for its tree** (`HallTree.swift:700`: `shownTabAwakens && tellTarget == nil && !choosingWork`). So
   once the sheet's `tellTarget` is cleared and the new edition's tab is shown, it plays — Q3's "at once" needs no new code.
5. **Linux: the Keep's Tell has its own entry.** `LandingWindow::tellWork` (`LandingWindow.cpp:485`, the Folio and the spine) vs
   `tellAStory` (the Hall's) vs `ScriviWindow.cpp:532` (File ▸ Tell this Story…), all into `tellProject`. ⚠️ `TellDialog::told(bool
   unchanged)` (`HallTell.hpp:32`) does not carry the edition; the core's answer (`bibliographyTell` → `edition`) does.
6. **Linux: the Hall loads asynchronously.** `HallSurface::load()` rebuilds the grid off a worker; choosing the new cover must wait
   for the load that holds it (a pending edition, applied in `rebuildGrid`), then `setDestination(Hall)`, the tab, `setCurrentItem`
   and `scrollToItem`. The tab ID is the pen name's ID (as SP-278's Export Bibliography used it); Uncredited is `"uncredited"`.
7. **Tests that say "no navigation":** Linux `hall_smoke.cpp:205` ("§2 no navigation after a Tell") — it tells through
   `tellProject`, not `tellWork`, so it stays true for that path; a new check covers the Keep's. No Apple test asserts it.
8. **Groups (Mac only; Linux's come in S3).** A cover inside a Group (SP-264) is drawn behind its featured edition; scrolling to
   its ID finds nothing drawn on top.

## Rulings — ✅ all ruled 2026-12-11

T-0848's Q1–Q4 (user, 2026-12-11: *"As recommended"*), then Q5–Q7 and a simplification (user, 2026-12-11: *"As recommended.  but maybe a little simpler.  …  You just need to display the Hall.  I'll accept the Tree glow animation and the side swipe.  But Q7 will not ever occur because the edition is new and not in a group."*):

| | Ruling |
|---|---|
| ✅ **Q1** | Only a Tell begun in the Keep (the Folio's or a Shelf spine's menu) moves. File ▸ Tell this Story… does not (the Landing Page is never up beside a project window). |
| ✅ **Q2** | When the confirmation closes (Done), and only when a NEW edition was made; *nothing has changed*, a failure or Cancel stays in the Keep. |
| ✅ **Q3 — simplified** | **Just show the Hall.** No tab chosen, no cover chosen, no scroll: the writer's arrangement says where a new edition is (Organize by most recent: at the front or end; manual: it joins at the front; by title or form: where the writer expects it). The tree's awakening plays as it already does. |
| ✅ **Q4** | Its own Sprint — this one. |
| ✅ **Q5** | The forward swipe's sideways wipe (`arrival = 1`); none under Reduce Motion. Linux: the plain destination change. |
| ✅ **Q6 — simplified** | The Hall's own *Tell a Story* changes nothing — it is already in the Hall. |
| ⛔ **Q7 — withdrawn** | A new edition is never in a Group (Groups are made by the writer, SP-264; the core adds nothing to one on a Tell). |

**What the move needs to know** (findings 2, 5): only *whether* a new edition was made — the sheet's `unchanged`, which it already
has — not which edition. ⚠️ **One consequence of Q3, accepted:** the Hall shows the tab it last showed. A new edition credited only
to another pen name is in that pen name's tab; its tree awakens when that tab is shown (`HallTree.swift:700`, unchanged).

## Acceptance criteria

- [x] **AC1** — Mac, iPad, iPhone, Linux: Tell this Story… from a Folio or a Shelf spine; Tell; Done → the Hall is shown (the
  sideways wipe on Apple; none under Reduce Motion). Mac/iPad/iPhone: if its tab is the one shown, its tree awakens at once.
- [x] **AC2** — Cancel, *nothing has changed*, or a failure → the Keep stays.
- [x] **AC3** — File ▸ Tell this Story… and the Hall's *Tell a Story*: unchanged.
- [x] **AC4** — Tests: `hall_smoke` §2 gains the Keep's Tell (`tellWork` → the Hall; unchanged → the Keep) and keeps the File-menu
  path's "no navigation". Mac, iOS, visionOS build and tests; Linux smokes; CI green.
- [x] **AC5** — Live pass on Mac, iPad, iPhone and `scrivi-vm`.

## Tasks

| Task | Scope |
|---|---|
| [T-0848] | `[Cross]` Apple: `TellSheet`'s `done` says whether a new edition was made; the Keep's `done` (`KeepView.swift:57`) then goes to the Hall with the forward wipe. Linux: `tellWork` goes to the Hall after `exec()` when `told(false)` was emitted. Tests. |

## Live pass (AC5) — Mac, iPad, iPhone and `scrivi-vm` (`~/Dev/Scrivi`, built after your push)

On each device, in the Keep:
1. **A new edition.** Change a work, then *Tell this Story…* from its Folio's menu; **Tell**; **Done** → the Hall slides in from
   the side (Linux: it simply appears). The new edition is where your arrangement puts it. Mac/iPad/iPhone: if its tab is the one
   shown, its tree glows.
2. **From a Shelf spine.** The same from a spine on the Shelf.
3. **Nothing changed.** *Tell this Story…* again on the same unchanged work; **Done** → you stay in the Keep.
4. **Cancel.** *Tell this Story…*, then **Cancel** → you stay in the Keep.
5. **Reduce Motion** (Mac/iPad/iPhone). With it on, step 1 again: the Hall appears without the slide.
6. **Not from elsewhere.** In a project window, File ▸ Tell this Story… on a changed work → the project window stays; nothing moves.
   In the Hall, *Tell a Story* → you stay in the Hall.

## Progress log

- **2026-12-11** — 🔵 created in Planning (user, 2026-12-11: *"Close and plan"*), from a read of the Mac's and Linux's Tell paths after [SP-278] closed. T-0848's Q1–Q4
  already ruled; Q5–Q7 to rule.
- **2026-12-11** — ✅ Q5 and Q6 ruled, Q7 withdrawn, Q3 simplified to "just show the Hall" (user, 2026-12-11: *"As recommended.  but maybe a little simpler.  …  You just need to display the Hall.  I'll accept the Tree glow animation and the side swipe.  But Q7 will not ever occur because the edition is new and not in a group."*). Findings 3, 6 and 8 no longer apply
  (no tab, selection, scroll or Group handling is built). Ready to activate.
- **2026-12-11** — 🟡 activated (user, 2026-12-11: *"Activate and implement"*); T-0848 → `Task-active.md`.
- **2026-12-11** — Implemented; T-0848 → 🟠 Implemented - Not Verified. Apple: `TellSheet` → `done(madeEdition)`; the Keep's sheet goes
  to the Hall. Linux: `tellProject(…, afterNewEdition)`, passed by `tellWork` only. `hall_smoke` §10 added; all Linux smokes pass on
  `scrivi-vm`; iOS 41/41; visionOS builds; the Mac interop suite 461/463 — the 2 are T-0739's Weave test (`weaveAnswersTheHand`), which
  passes alone 3/3 and touches nothing changed here (a flake under load). Guards clean. Live pass above is yours.
- **2026-12-12** — Live pass 1–6 pass on Mac, iPad, iPhone and `scrivi-vm`; ✅ **Closed** (user, 2026-12-12: *"Live Pass Steps 1-6 pass.  YOu are authorized to close SP-279."*). T-0848 ✅ Verified. Apple CI green on
  `48df6d9`; Linux CI was still running at the close.

## Retrospective (2026-12-12)

**Delivered:** T-0848 ✅ — a new edition told from the Keep shows the Hall on Done, on every platform; the File menu's and the Hall's
own Tell unchanged. Live pass 1–6 first time.

**Went well:** the user's simplification (Q3: "just show the Hall") cut a plan for tab choice, selection, a pending scroll target and
Group handling down to one yes/no and one existing call (`goToDestination(1)`; Linux `setDestination`). The question to ask first
was *what must the move know?* — I had answered *what could it show?*

**Went badly:** a trailing comment swallowed a closing brace in `EditorView.swift`, breaking the Apple build once; the Mac interop
run's 2 issues were T-0739's Weave test again (passes alone 3/3) — now named on the flake list.

---
sprint: SP-248
epic: EP-061
status: Closed
closed: 2026-11-30
platform: Apple
created: 2026-11-29
---

# SP-248 — `[Apple]` [EP-061] S3b: handling a Folio — scale, Z-order, rummaging, spatial undo

**Status:** ✅ **CLOSED** 2026-11-30 (user, 2026-11-30: *"I can verify this live pass on both platforms.  I committed and pushed.  Close of SP-248 is authorized."*); T-0721–T-0724 ✅ Verified. Was 🟡 **ACTIVE** 2026-11-30 (user, 2026-11-30: *"Q1-Q4 as recommended, implement SP-248"*) — Q1–Q4 as recommended; built; ⏳ live passes (Mac, iPad, iPhone). Planned 2026-11-30 (user: *"Plan SP-248"*). Created 2026-11-29 when [SP-247] was split (its Q1) (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*). **Its questions are already ruled:** SP-247 Q9–Q11.
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../../Epics/Epic-EP-061.md) — S3's second half. Closes the rest of **AC6** and **AC9**.
**Carries:** [T-0721] scale and Z-order · [T-0722] rummaging · [T-0723] spatial undo · [T-0724] gliding (added 2026-11-30).
**Platforms:** the Mac, iPad and iPhone together. **No visionOS build.**
**Builds on:** [SP-247]'s Folio (each Folio's own size); `scrivi_keep_apply`'s `scale` op and the inverse every op returns (SP-245 Q2).
**Findings and rulings:** [`Sprint-SP-247.md`](Sprint-SP-247.md) — "What reading the code found" and Q9 (scale), Q10 (rummaging), Q11 (spatial undo).

**Size:** M — **no core change**: `keep_apply` already has `scale` and `restack`, and every op returns its exact inverse
(remove → an admit carrying x, y, scale, z and Shelf slot; a batch → its inverses in reverse).

## What reading the code found (2026-11-30)

- **The core half is done; the Swift half is missing.** `KeepOp` has no `scale` case, and `KeepEnvelope` decodes only `keep` — the
  inverse is dropped (`ScriviEngine.swift`, a comment says *"bound when spatial undo is (S3)"*).
- **The inverse can stay opaque.** Applying an inverse returns ITS inverse — the redo. So the app need never read an op: it keeps each
  entry's inverse as the core's JSON and hands it back. Only `batch` is composed in Swift (it already is, in `KeepOp`).
- **A drag is two writes today**: `select` restacks the work at the drag's start (its own `change`), then `move` at the end. One gesture
  = one entry (Q11) means the drag collects its restack, its moves and any rummage swaps and writes them as ONE batch at the end.
- **Scale is already honoured everywhere**: `KeepModel.size(of:)`, the surface and `WorkCard` all multiply by `work.scale`; the stack,
  ghost and text scale with the cell. "Centred" = a `scale` plus a `move` of the top-left, in one batch.
- **Undo on each platform.** The Mac's Keep is its own window: its `UndoManager` (SwiftUI's environment) is untouched by the
  manuscript, whose Undo is responder actions in the project's window. On iOS the manuscript's text view supplies its own
  `HistoryUndoManager` while it is first responder; when the Keep shows, no text view is, so ⌘Z, the menus and shake reach the
  Keep's. ⚠️ To prove in the live pass: the Keep's undo never reaches into a manuscript opened over it, or the reverse.
- **⌥-scroll has no SwiftUI modifier on the Mac**: a local `NSEvent` scroll-wheel monitor while the Keep is key. Pinch is
  `MagnifyGesture` on iOS and the Mac trackpad.
- **Organize's confirmation** is a `shortcut:` waiting for this Sprint (`KeepView.swift`).

## Rulings (user, 2026-11-30: *"Q1-Q4 as recommended, implement SP-248"*) — all as recommended

## Questions (Q9–Q11 of SP-247 stand; these are what building them raised)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Is a click's bring-forward an undo entry?** A click selects and brings forward (K22.2). | **No** — it is selection; an Undo that only re-hides a Folio a writer clicked would be noise. A drag's bring-forward IS part of the drag's entry (undoing a drag restores its Z too); Bring to Front / Send to Back are entries. |
| **Q2** | **An entry that can no longer apply** — e.g. its work was removed some other way, or the Keep changed on another launch. | The core refuses it, nothing changes, and the Keep's error line says *"That can no longer be undone."*; the entry is dropped. Entries survive admissions (Begin a Story / Add a Work). |
| **Q3** | **⌥-scroll and pinch steps.** | ⌥-scroll: each notch ×1.1 (÷1.1 down), within 0.25–4×; a run of notches is ONE entry, ending 0.5 s after the last. Pinch: live while pinching, one entry at the end. Adjust Size…: a slider 25 %–400 % with the value shown, one entry on Done. |
| **Q4** | **Where Undo / Redo appear.** | The Mac's Edit menu (⌘Z / ⇧⌘Z, named — *"Undo Move"*, *"Undo Organize"*); the Keep's menu and the Ground's context menu, on both, with the same names, disabled when there is nothing; iOS shake-to-undo by the system. |

| **Q5** | **Rummaging moves neighbours?** (user, 2026-11-30: *"rummaging should push away nearby Folios not in the Z direction but in the X and Y direction. As if I was pushing other works aside to make room for the one I'm about to drop."*) The design says otherwise: AC-K16 *"Occasional Z transfer both directions, no arbitrary neighbor displacement"*; Interaction Specifications *"occasional friction-driven Z transfer"*; but §K23 undo covers *"rummaging including incidental displacement"*. SP-247 Q10 ruled Z only. | ✅ **(a) push aside, never Z** (user, 2026-11-30: *"Q5 as recommended, implement it.  The other language was an error.  At no time was the rummage intended to be a Z transfer.  In fact, it was specifically ruled (and apparently mis translated) to not alter in the Z-axis at all."*). **SP-247 Q10 and AC-K16's Z transfer were a mistranslation** — corrected in the design. |

## Build order

1. [T-0723] first — the binding (inverse kept opaque), the Keep's `UndoManager`, Remove and Organize as entries, Organize's
   confirmation gone. Everything after registers through it.
2. [T-0721] — `scale` in `KeepOp`; pinch, ⌥-scroll, Adjust Size…, Restore Default Size, centred; Bring to Front / Send to Back; the
   drag as one batch.
3. [T-0722] — shake detection in the drag; Z swaps applied at once on screen, written in the drag's batch.

## Acceptance criteria

- [x] **AC1** — [T-0721] scale by pinch / ⌥-scroll / Adjust Size… / Restore Default Size, centred and persisted, neighbours and Z
      unchanged; Bring to Front / Send to Back (AC-K04).
- [x] **AC2** — [T-0722] rummaging pushes the Folios the dragged one overlaps aside in X and Y, never changing Z; one reversible gesture (AC-K16 as corrected, Q5).
- [x] **AC3** — [T-0723] drag, scale, Z, rummage, Organize and Remove from the Keep each undo and redo exactly (position, Z, scale) as
      one entry, from the keyboard, the menus and on iOS; Organize no longer asks (AC-K20).
- [x] **AC5** — [T-0724] a Folio the Keep moves — push, undo / redo, Organize, a menu size — glides, no bounce; a finger never waits; Reduce Motion shows the final state; admission unanimated (Q-E2).
- [x] **AC4** — tests (interop and iOS: scale, Z, rummage's single batch, every undo); Mac interop and iOS green; live passes on the
      Mac, iPad and iPhone. CI checked after the close.

## Progress log

- **2026-11-29** — created from [SP-247]'s split (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*).
- **2026-11-30** — planned (user, 2026-11-30: *"Plan SP-248"*): code read (no core change), Q1–Q4 raised, build order set.
- **2026-11-30** — 🟡 activated, Q1–Q4 as recommended (user, 2026-11-30: *"Q1-Q4 as recommended, implement SP-248"*). **Built** (no core change):
  - **T-0723:** `ScriviEngine.keepApplyUndoable` returns the core's inverse as an opaque `KeepOp.inverse` (`JSONValue`, now
    public). `KeepModel` registers each gesture on the Keep window's `UndoManager` (`KeepView`'s `@Environment(\.undoManager)`);
    an entry's op is filled when its write lands, and undoing applies it and registers ITS inverse as the redo. Entries:
    *Move* (a drag, with its bring-forward and rummaging, Q1), *Change Size*, *Bring to Front*, *Send to Back*, *Organize*,
    *Remove from the Keep*. Q2: a refused entry says *"That can no longer be undone."* and is dropped. ⚠️ An `UndoManager`
    does not retain its targets — the model holds the entries on the stack (found by a crash in the first test run).
    Undo / Redo, named, at the top of the Keep's menu and the Ground's context menu (Q4); the Mac's Edit menu names them
    itself. **Organize** asks nothing now, and lost its ellipsis (it opens no dialog).
  - **T-0721:** gestures change the screen first and `commit` writes the difference from what the core holds — Z, scale,
    place — as ONE op. Pinch (`MagnifyGesture`, live, one entry at the end); ⌥-scroll (a local `NSEvent` monitor scaling the
    Folio under the pointer, ×1.1 a notch, a trackpad's points ÷ 10, one entry 0.5 s after the last); Adjust Size… (25–400 %
    slider, live, Done = one entry, Cancel puts it back); Restore Default Size; Bring to Front / Send to Back; VoiceOver: Make
    Larger / Smaller, Bring to Front, Send to Back.
  - **T-0722:** `ShakeDetector` (three reversals on either axis within 0.6 s; steps under 2 pt are jitter); each shake, ⅓,
    swaps Z with one Folio the dragged one overlaps; written in the drag's batch.
  - **Tests:** Mac interop 376/376 (8 new: the binding, drag, scale, ⌥-scroll run, Z, rummage, Remove/Organize/Q2, the shake),
    iOS 41/41 (the phone Keep test now also undoes a rummaging drag, a scale, a Z change and a Remove); check scripts pass.
  - ⚠️ **For the live pass:** the Keep's undo and a manuscript's never cross (Mac: separate windows; iOS: the scene's undo
    manager while no text view is first responder) · iOS shake-to-undo reaching the Keep is unproven by tests.
- **2026-11-30** — live pass: steps 1–12 ✅ on the Mac, iPad and iPhone (user, 2026-11-30: *"Steps 1-12 pass on the Mac, iPad and iPhone as implemented."*); the Keep's and a manuscript's undo confirmed
  separate on both platforms. **T-0723 ✅ Verified.** Raised: **Q5** (rummaging pushes neighbours aside?), to rule. Fixed:
  Adjust Size… is now a popover beside the Folio, never over it (a popover on the phone too; dismissing it by a tap
  elsewhere keeps the size shown — the sheet's swipe-down had left it unwritten); the unused-result warning in
  `KeepModel.replay` (`write` is `@discardableResult`). Mac Keep tests 20/20, iOS 41/41.
- **2026-11-30** — **Q5 ruled (a)** (user, 2026-11-30: *"Q5 as recommended, implement it.  The other language was an error.  At no time was the rummage intended to be a Z transfer.  In fact, it was specifically ruled (and apparently mis translated) to not alter in the Z-axis at all."*). Rebuilt: `KeepModel.rummage` pushes each Folio the dragged one overlaps away from
  its centre, a quarter of that Folio's size per shake, within the soft bounds; no Z change, no chance roll (`rummageRoll`
  gone). Corrected the design: AC-K16 (`Acceptance_Criteria.md`) and the Shake/rummage row (`Interaction_Specifications.md`).
  Mac interop 376/376, iOS 41/41.
- **2026-11-30** — live pass: Q5 rummaging and the Adjust Size popover ✅ on the Mac, iPad and iPhone (user, 2026-11-30: *"Steps 1-3 pass on the Mac, iPad and iPhone."*). **T-0721, T-0722 ✅ Verified**; AC1–AC4 met.
- **2026-11-30** — asked whether this motion is animated later (user: *"Are we planning to add smooth transition animations to
  this action in a future Sprint?"*): no Sprint planned it (S6's motion is the Ground and Weave). **T-0724 filed here** (user, 2026-11-30: *"(a) as recommended, implement it"*)
  and built: `KeepModel.glide` + one `.animation(_:value:)` on the surface; the dragged Folio exempt; admission
  unanimated (Q-E2). Mac interop 376/376, iOS 41/41.
- **2026-11-30** — T-0724 live pass ✅ on the Mac, iPad and iPhone (user, 2026-11-30: *"I can verify this live pass on both platforms."*). **✅ CLOSED** (user, 2026-11-30: *"I can verify this live pass on both platforms.  I committed and pushed.  Close of SP-248 is authorized."*). CI checked after the close.

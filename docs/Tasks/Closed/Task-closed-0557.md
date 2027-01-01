# Task-closed-0557: Copy Buffers palette visibility becomes per-session

**Status:** ⚪ **Closed as OBE — 2027-01-01** (user, 2027-01-01: *"Close I-0318 as not reproducible.  Close T-0557 and T-0118 as OBE.  Then let's go setup the test flight."*)
**Date Closed:** 2027-01-01 · **Sprint Assigned:** none

**Why:** the trap it was to remove was *Hide All* hiding the palette in every window. [T-0556] (Begin Focus) replaced *Hide All* and hides the palette itself.

---

## 🔵 T-0557 — `[Apple]` ⚠️ **Copy Buffers palette visibility becomes PER-SESSION**

**Status:** 🔵 **Backlog** — filed 2026-09-29 by user ruling. ⛔ **NO SPRINT.**
**Platform:** ⚠️ **`[Apple]` / macOS ONLY** — ✅ **the palette is `#if os(macOS)`
(`AppEnvironment.swift:92`, `:125`); ⛔ it does not exist on iOS, visionOS or Linux.**
**Sequenced with:** ✅ **[T-0556]** (Focus Mode) — ⚠️ **this removes T-0556's app-global trap.**

⚠️ **USER RULING 2026-09-29:** ✅ **make palette visibility per-session (per-project) rather than
app-global**, ⛔ **so `View ▸ Hide All` in one window does not hide the palette in every window.**

### ⛔ WHY THIS IS NOT A ONE-LINE MOVE

⚠️ **The palette is app-global BY DESIGN, not by accident** — ✅ **`AppEnvironment.swift:93-97` states
the reason: *"ONE panel that always mirrors the frontmost project's buffers — rather than one per
window, so switching projects (window or tab) re-points it at the front project's slots."*
⛔ **THAT DESIGN IS NOT BEING REVERSED.** ✅ **There is still ONE `BuffersPanelController` (`:98`).**
⚠️ **What moves is the VISIBILITY FLAG, not the panel.**

| | ✅ Today | ⚠️ After |
| - | ------- | -------- |
| ✅ **The panel object** | ⚠️ **ONE, on `AppEnvironment`** | ✅ **UNCHANGED — still one** |
| ⚠️ **The buffer DATA** | ✅ **per-session (`ProjectSession.bufferService`)** | ✅ **UNCHANGED** |
| ⛔ **The visibility flag** | ⛔ **`AppEnvironment.buffersPaletteVisible`** | ✅ **`ProjectSession.buffersPaletteVisible`** |

### ✅ THE MECHANISM ALREADY EXISTS — ⚠️ this is why the change is tractable

✅ **READ — `AppEnvironment.swift:88-90`:**

```swift
var frontmostSession: ProjectSession? {
    didSet { syncBuffersPalette() }   // re-point the palette at the new front project
}
```

✅ **FOCUS CHANGE ALREADY DRIVES `syncBuffersPalette()`.** ⚠️ **So per-session visibility hooks the
SAME path** — ⛔ **`syncBuffersPalette()` reads the flag off `frontmostSession` instead of off
`self`:**

```swift
guard frontmostSession?.buffersPaletteVisible == true,
      let service = frontmostSession?.bufferService else { buffersPanel.close(); return }
```

### ⚠️ THE BEHAVIOUR CHANGE THE USER IS ACCEPTING — ⛔ stated plainly

⛔ **THE PALETTE WILL APPEAR AND DISAPPEAR AS THE WRITER SWITCHES WINDOWS.** ⚠️ **Project A with the
palette open and Project B without it means the panel flicks in and out on every focus change** —
✅ **which is CORRECT per the ruling, ⛔ but it is a visible difference from today and must not be
mistaken for a defect later.**

✅ **THE EXISTING "no project in front" BEHAVIOUR IS THE PRECEDENT AND IT IS ALREADY THIS SHAPE:**
⚠️ **`AppEnvironment.swift:106-110` — *"when the front window has no project (Welcome) the panel hides
but the toggle state is kept, so returning to a project restores it."*** ✅ **Per-session visibility is
the same rule applied one level finer.**

### ⚠️ Call sites that must ALL move — ⛔ there are three and a stub

| Site | ⚠️ What it does |
| ---- | --------------- |
| ✅ **`AppEnvironment.swift:102-104`** | ⛔ **the flag + its `didSet`** — ⚠️ **moves to `ProjectSession`** |
| ✅ **`AppEnvironment.swift:112`** | ⚠️ **`syncBuffersPalette()`'s guard** — ⛔ **reads the front session's flag** |
| ✅ **`ScriviApp.swift:327`** | ⚠️ **`View ▸ Show Buffers` (`⌥⌘B`)** — ⛔ **binds `Bindable(session)`, ⚠️ and gains the `focusedSession == nil` disabled branch the other three toggles already have (`:329-341`)** |
| ✅ **`ProjectWindowManager.swift:417`** | ⚠️ **a second `Toggle` on `Bindable(env)`** — ⛔ **MUST move too** |
| ⚠️ **`AppEnvironment.swift:125-131`** | ✅ **the `#else` no-op stub for iOS/visionOS** — ⛔ **KEEP IT** |

⛔ **`ProjectWindowManager.swift:417` IS THE ONE THAT WILL BE MISSED.** ⚠️ **It is a SECOND binding to
the same flag in a different file; ✅ leaving it on `env` would give two toggles that disagree.**

### ⛔ Traps

- ⛔ **DO NOT create a second `BuffersPanelController`.** ⚠️ **`AppEnvironment.swift:96` says the single
  panel exists so it *"outlives any one window and follows focus"*** — ✅ **that stays true.**
- ⛔ **THE `#if os(macOS)` STUB MUST SURVIVE.** ✅ **`AppEnvironment.swift:126-129` records that removing
  it broke iOS/visionOS with *"Cannot find 'syncBuffersPalette' in scope"* (an EP-019/SP-056
  regression, fixed 2026-08-06)** — ⚠️ **and [I-0253] is the THIRD time the visionOS stub has drifted.**
  ✅ **`scripts/check-engine-stub-parity.sh` ([T-0555]) guards the ENGINE stub, ⛔ not this one.**
- ⚠️ **`AppEnvironment.swift:690`** (`if frontmostSession === session { frontmostSession = nil }`)
  ⛔ **runs on project close** — ✅ **confirm the panel closes cleanly when the last project goes.**
- ⚠️ **Persistence is NOT in scope.** ⛔ **The flag is in-memory today and stays in-memory** — ✅ **if it
  should survive a quit, that is [I-0255]'s ruling and [T-0556]'s question, not this Task's.**

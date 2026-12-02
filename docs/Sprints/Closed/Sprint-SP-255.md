---
sprint: SP-255
epic: EP-066
status: Closed
platform: Cross
created: 2026-12-01
---

# SP-255 — `[Cross]` [EP-066] S2: handling a Folio, and spatial undo

**Status:** ✅ **CLOSED** 2026-12-01 (user, 2026-12-01: *"Close SP-255"*) — AC1–AC4 met; AC5's CI checked after the close (Apple ✅ and Linux ✅ on `a10886b`; ScriviCore's only miss there was a macOS job GitHub never started; Linux on `c9da8ef` running at close). Live passes ✅ (user, 2026-12-01: *"committed pulled and built. 5.6b passes."*). Activated 2026-12-01 (user: *"Implement SP-255"*). Planned 2026-12-01 (user: *"Plan S2"*); Q1–Q6 ruled as recommended (user, 2026-12-01: *"As recommended"*). `[Cross]` by Q1: the rummage push moves into the core and the Mac adopts it.
**Epic:** [EP-066] → [`../Epics/Epic-EP-066.md`](../../Epics/Closed/Epic-EP-066.md) — S2 of 5 (Epic Q9). Closes **L6** and **L9**; feeds L13, L14.
**Carries:** [T-0746] spatial undo · [T-0747] dragging, rummaging and gliding · [T-0748] size and stacking · [T-0749] Remove from
the Keep.
**Reference:** the closed Apple Sprints [SP-247] (Q9–Q11) and [SP-248] (Q1–Q5, T-0721–T-0724) — Linux mirrors their FINISHED surface.
**Carries forward:** SP-254's amended Q7 (user, 2026-12-01: *"dimmed Folios are easily removed from the Keep, even when they cannot be
found"*).
**Size:** M — every op the Keep needs already exists in `scrivi_keep_apply` (move, scale, restack, remove, batch) and returns its
exact inverse; Q1 decides whether one small core endpoint comes now.

---

## What reading the code found (2026-12-01)

- **The Mac's handling** (`Inkwyn/App/KeepModel.swift`): a gesture changes the Folios ON SCREEN, then `commit` diffs each work against
  what the core holds and writes ONE op (a batch) = one undo entry. An entry is registered at once and filled with the core's inverse
  when the write lands; writes run in order, so a later undo waits for the earlier write. A refused undo says *"That can no longer be
  undone."* and is dropped (SP-248 Q2).
- **Rummaging** is app-side on the Mac: `ShakeDetector` (three direction reversals within 0.6 s, steps under 2 pt ignored) and
  `rummage` (each Folio the dragged one overlaps moves directly away from it by a quarter of its own shorter side; never Z — SP-248
  Q5). ⚠️ Epic Q2 moves the push into the core as `scrivi_keep_rummage`, and Epic Q9 put that in S5 → **Q1**.
- **Gliding** (SP-248 T-0724): a Folio the Keep moves — a push, an undo or redo, a size set from a menu — glides (0.25 s ease-out);
  what follows the pointer never lags. Not named in L6 → **Q2**.
- **Remove from the Keep** is in the Mac's context menu only for an UNAVAILABLE work, and is undoable (the inverse admits it back
  where it was).
- **Linux's Edit ▸ Undo / Redo** (`ScriviWindow::buildMenuBar`) belong to the manuscript's own history (EP-026), not `QUndoStack`;
  on the Keep window (no project) they are greyed for good (`settings_smoke` §7 asserts it). Epic Q5 ruled a `QUndoStack` owned by the
  Keep, in the Keep window only → the Keep window's Undo / Redo route to it (**Q5**).
- **L13's commands for every gesture:** the Mac gives VoiceOver Move Left / Right / Up / Down (40 units), Make Larger / Smaller
  (×1.1), Bring to Front, Send to Back. Linux has no equivalent yet → **Q4**.

## Questions — ✅ ruled 2026-12-01, all as recommended

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Rummaging's push: core now, or later.** Epic Q2 moves it into the core (`scrivi_keep_rummage`) so the Mac and Linux cannot drift; Epic Q9 placed that in S5. Linux needs it now. | **Now, in this Sprint** — a pure additive endpoint (the dragged work's rect + the surface works' rects → each pushed work's new place), the Mac adopting it in the same Sprint (its `rummage` becomes the call), the shake detection staying app-side (it is input). Otherwise Linux writes a copy S5 deletes. The Sprint becomes `[Cross]`. |
| **Q2** | **Gliding** (the Mac's T-0724). | **Yes** — a Folio the Keep moves glides 0.25 s (ease-out); what follows the pointer never animates. ⚠️ Reduce Motion is S5 (Epic Q3): until then it always glides (a `shortcut:` comment). |
| **Q3** | **Remove from the Keep** (the amended Q7). | **The context menu of a dimmed Folio, AND the Delete key on a selected dimmed Folio** (nothing for an available one, as the Mac); never resolves the work; forgets only its place; one undoable step. |
| **Q4** | **Keyboard and AT-SPI for the gestures** (L13). | On a selected Folio: **Ctrl+arrows** move it 40 units, **Ctrl+=** / **Ctrl+−** scale ×1.1, each one entry; the same as AT-SPI actions (Move Left … Make Smaller, Bring to Front, Send to Back), as the Mac's VoiceOver actions. |
| **Q5** | **Where Undo / Redo appear.** | **Edit ▸ Undo / Redo in the Keep window** (Ctrl+Z / Ctrl+Shift+Z, as the manuscript's), named — *Undo Move*, *Undo Change Size*, *Undo Remove from the Keep* — and greyed when there is nothing; **and at the top of the Keep's menu** (the glyph menu and the bare-Keep right-click), as the Mac. Never mixed with a manuscript's history; not kept across launches (SP-245 Q2). |
| **Q6** | **Size by wheel and pinch** (Epic Q6). | **Ctrl+wheel** over a Folio: each notch ×1.1 (a touchpad's pixel deltas pro rata), 0.25–4×, about its centre; a run of notches is ONE entry, 0.5 s after the last (SP-248 Q3). **Adjust Size…**: a slider 25 %–400 % beside the Folio, live, one entry on Done, Cancel restores. **Restore Default Size** (greyed at 1×). A pinch where Qt delivers one (`QNativeGestureEvent` Zoom) — never the only way. |

## Acceptance criteria

- [x] **AC1** — [T-0746] drag, size, Bring to Front / Send to Back, rummage and Remove from the Keep each undo and redo EXACTLY (place, Z,
      scale) as one entry, from Edit ▸ Undo / Redo (Ctrl+Z / Ctrl+Shift+Z) and the Keep's menu, named; a click's bring-forward is not an
      entry (SP-248 Q1); a refused entry says so, changes nothing and is dropped; a manuscript's Undo is untouched.
- [x] **AC2** — [T-0747] a drag moves the Folio under the pointer, brings it forward, keeps a quarter of it on the surface, and is one
      write; a shake while dragging pushes the Folios it overlaps aside in X and Y, never Z, in the same entry; Folios the Keep moves
      glide (Q2).
- [x] **AC3** — [T-0748] Ctrl+wheel, Adjust Size…, Restore Default Size and (where delivered) a pinch scale the Folio about its centre,
      0.25–4×, persisted, neighbours and Z unchanged; Bring to Front / Send to Back; the context menu never restacks; Q4's keys and
      AT-SPI actions.
- [x] **AC4** — [T-0749] a dimmed Folio is removed from its menu or with Delete, without its work being found; undo brings it back
      exactly; an available Folio offers neither.
- [ ] **AC5** — a smoke for each (offscreen, wrapped, in CI); ctest green; Mac interop green if Q1 changes the Mac; a live pass on
      `scrivi-vm` (and the Mac's rummage, if Q1); CI green.

## Progress log

- **2026-12-01** — planned (user, 2026-12-01: *"Plan S2"*). Q1–Q6 to rule.
- **2026-12-01** — Q1–Q6 ruled as recommended (user, 2026-12-01: *"As recommended"*); the Sprint is `[Cross]` (Q1).
- **2026-12-01** — 🟡 activated and **built** (user, 2026-12-01: *"Implement SP-255"*):
  - **Core (Q1):** `scrivi_keep_rummage` (`keep/KeepOrganize.cpp` `rummage`, `scrivi.h`): the Mac's rule moved unchanged — each
    work the dragged one overlaps goes straight away from its centre by a quarter of its own shorter side (dead centre: right),
    never Z, a quarter of that side kept on the surface. ctest `[keep]` +2 (`KeepCApiTests.cpp`): ctest **935/935**.
  - **Mac (Q1):** `ScriviEngine.keepRummage`; `KeepModel.rummage` now calls it (the shake stays app-side). Interop **399/399** (the
    existing T-0722 rummage test now runs through the core; `keepRummageBinding` new); iOS **41/41**.
  - **[T-0746]** `KeepModel`: every write to `keep.json` goes through ONE serial queue (the Mac's `lastChange` chain; `load` waits
    behind it); a gesture changes the Folios on screen, `commit` writes what changed as ONE op; a `QUndoStack` of the core's inverses
    (`KeepCommand`: one op that flips — the inverse after each write); a refused replay says *"That can no longer be undone."* and
    the entry is dropped when next reached. Edit ▸ Undo / Redo in the Keep window and at the top of the Keep's menu, named
    (`ScriviWindow::buildMenuBar`, `LandingWindow::buildDestinationMenu`).
  - **[T-0747]** `KeepSurface`: press → click (select on release, not an entry) or, past the drag distance, a drag (brought forward
    on screen, soft bounds, one write); the Mac's shake detector → `rummage`; Folios the Keep moves glide 0.25 s (ease out).
  - **[T-0748]** Ctrl+wheel (a run = one entry, 0.5 s after the last notch), Adjust Size… (25–400 %, live, beside the Folio),
    Restore Default Size, a pinch where Qt delivers one; Bring to Front / Send to Back; Ctrl+arrows / Ctrl+= / Ctrl+−; the same as
    AT-SPI actions.
  - **[T-0749]** Remove from the Keep on a dimmed Folio — its menu and Delete — by projectID only; undo admits it back exactly.
  - **Linux suite (Docker):** ctest **935/935**, smokes **51/51** — after `settings_smoke` §7 was updated: it asserted the Keep window's Edit ▸ Undo / Redo greyed for good, which Q5 changed (now the Keep's own: greyed in the open menu with nothing to undo, live for Ctrl+Z).
  - **Tests:** `keep_smoke` §7 (a click no entry; drag, rummage, Ctrl+wheel, Z, size, AT-SPI's Move Right, Delete — each one entry,
    undone and redone exactly, read back from `keep.json`; Edit ▸ Undo named) and `keep_bridge_smoke` (+ rummage). Mutation checks:
    a drag never written, and Remove offered on an available Folio, each fail §7.
  - ⚠️ **Found by §7, fixed:** an undo's write landing during a Ctrl+wheel run threw the unsaved size away (the screen took the
    core's state wholesale). Now a change not yet committed survives any write that lands. ⚠️ **The Mac's `KeepModel.apply` has the
    same shape** (`works = state.works`): ⌘Z then ⌥-scroll at once may lose the size there too — not reproduced on the Mac; noted,
    not changed here.
  - ⚠️ Reduce Motion (Epic Q3) still S5: the glide always runs (as the growth).
- **2026-12-01** — live pass round 1 on `scrivi-vm` (user, 2026-12-01: *"1. passes.  2. passes.  3.  I don't actually have a mouse so I can't test this one.  I don't know how to transfer the trackpad gestures to the VM through UTM.  Adjst Size works fine.  Restore Default Size passes as well.  4. passes.  5. You need to provide info in the test on how to start and test the Orca.  Otherwise I can't do it.  The assumption shouild be that I do not know anything about the test step \"As if I was a twelve year old\".  6. passes.  7. passes.  8. passes."*): 1, 2 (VM and Mac), 4, 6, 7, 8 ✅; 3 — Adjust Size… and Restore
  Default Size ✅, Ctrl+wheel not tried (no mouse); 5 — not run: the step assumed the writer knows Orca. Both rewritten below, step by
  step (Orca 50 on the VM: its actions list is Orca+Shift+A — `orca/action_presenter.py`; the Orca key on a Mac keyboard has to be
  Caps Lock, since there is no Insert).
- **2026-12-01** — round 2 (user, 2026-12-01: *"3 passes. 5 passes.  In Step 5.6 Shift-CapsLock-A showed the action menu. and pressing Return executed the selected action.  So the step passed.  But then typing Shift-CapsLock-A again did not bring up the Inkwyn ACtion menu.  Instead all I got was \"Set the Focus\".  I have to click in the Keep or tab to get the action list to reappear.  But the Keep's selection never actually changes until I do that.  All the other Step 5 steps pass."*): 3 ✅ (Ctrl + a two-finger slide), 5 ✅ — ⚠️ but after an action from Orca's list, the next
  Orca+Shift+A offered only *"Set the focus"* until the writer clicked or tabbed. **Cause, reproduced over a real AT-SPI bus:**
  when the window became active again, Qt announced focus on the Keep SURFACE after the Folio's announcement, so Orca's focus ended
  on the surface, whose only action is Qt's SetFocus. **Fixed** (`KeepSurface::focusInEvent`): the selected Folio is announced one
  event-loop turn later, after Qt's. **New test `tests/keep_atspi.sh`** (as `accessibility_atspi.sh`: its own D-Bus, Xvfb and
  app-support; not in CI — it needs at-spi): moves the X input focus away and back with libX11 through ctypes (Xvfb has no window
  manager), and checks the last focus event names the Folio. It FAILED on `a10886b` exactly as the writer saw (last focus *"The
  Keep"*, a filler) and passes with the fix (built in a scratch copy on `scrivi-vm`, since removed). Keep smokes green (Docker).
  ⏳ Step 5.6 again on a build with the fix.
- **2026-12-01** — 5.6b ✅ on `c9da8ef` (user, 2026-12-01: *"committed pulled and built. 5.6b passes."*): the live passes complete; T-0746–T-0749 → ✅ Verified; AC1–AC4 ticked.
  CI: on `a10886b` Apple ✅, Linux ✅; ScriviCore ✗ ONLY because GitHub never started its plain `macos-latest` job (*"not acquired by
  Runner of type hosted even after multiple attempts"* — macOS runner capacity) — its other three jobs ✅, `macos-latest
  (sanitizers)` among them (the core's tests on macOS). Linux on `c9da8ef` running at the time of writing. AC5 waits on CI.

## Live pass — `scrivi-vm` (✅ 2026-12-01), and the Mac (✅ step 2)

1. **Click and drag:** a click selects and brings a Folio forward; Edit ▸ Undo stays greyed (a click is not an entry). Drag a Folio:
   it follows the pointer and comes forward; it cannot be lost off the edge (a quarter stays on). Edit ▸ Undo reads *Undo Move* and
   puts it back, Z included; Redo moves it again.
2. **Rummage:** drag a Folio over another and shake it (three quick reversals): the one beneath is pushed aside, gliding, never
   changing which is in front. Let go; one Undo puts both back. **On the Mac too** — the push now comes from the core.
3. **Size:** Ctrl+wheel over a Folio grows / shrinks it about its centre; a run of notches is one *Undo Change Size*. Adjust Size…:
   the slider beside the Folio, live; Done keeps it, Cancel restores it. Restore Default Size (greyed at 100 %).
   **Without a mouse (the Mac's trackpad, through UTM):** UTM sends a two-finger slide on the trackpad to Linux as a mouse wheel.
   1. Point at a Folio.  2. Hold the **control** key (bottom-left, NOT ⌘).  3. Keeping it held, put two fingers on the trackpad and
   slide them up: the Folio grows; slide down: it shrinks.  4. Let go, wait a second, then open **Edit**: it reads *Undo Change
   Size* — one entry for the whole slide. If nothing at all happens, UTM is not passing the slide through; say so (`keep_smoke` §7
   tests it).
4. **Stacking:** Bring to Front / Send to Back from the Folio's menu; the menu itself never changes which is in front.
5. **Keys:** select a Folio; Ctrl+arrows move it, Ctrl+= / Ctrl+− size it, each one Undo.
   **Orca (the screen reader) — every step:**
   1. *Start Orca with its settings.* Open **Terminal** (⌘ on your Mac keyboard is Linux's "Super" key: press it, type
      `terminal`, press Return). In Terminal type `orca -s` and press Return. Orca starts and its **Preferences** window opens.
   2. *Give Orca a key you have.* Orca uses an "Orca key"; on a Mac keyboard it must be **Caps Lock**. In the Preferences window, on
      the **General** tab, set **Keyboard Layout** to **Laptop**. Press **Apply**, then **OK**. From now on "Orca+" means: hold
      Caps Lock and press the other key.
   3. *Listen.* If the VM has sound, Orca now talks as you move around. If it is silent, carry on — the next part shows on screen.
   4. *Reach a Folio.* If Inkwyn was already open, quit it (**File ▸ Quit**) and start it again, so it starts with Orca running.
      Click the Keep's window title so it is in front, then click an EMPTY part of the Keep. Press **Tab** until a
      Folio has a blue border. Orca should say its title, "button", then its pen name, words and form.
   5. *See its actions.* Press **Orca+Shift+A** (hold Caps Lock and Shift, press A). A small **Actions** list appears. It must list
      Press, ShowMenu, Move Left, Move Right, Move Up, Move Down, Make Larger, Make Smaller, Bring to Front, Send to Back — and, on a
      dimmed Folio only, Remove from the Keep.
   6. *Use one.* With the arrow keys pick **Move Right** and press **Return**: the Folio moves a little to the right. Open **Edit**:
      it reads *Undo Move*. Undo it.
   6b. *Again, straight away.* Press **Orca+Shift+A** again WITHOUT clicking or pressing Tab: the same Folio's Actions list must
      appear again (not *"Set the focus"*).
   7. *Turn Orca off.* Press **Orca+Q** (hold Caps Lock, press Q), or in Terminal press **control+C**.
6. **Remove from the Keep:** on a dimmed Folio — its menu, or select it and press Delete. It goes; Undo brings it back exactly where it
   was. An available Folio offers neither.
7. **The Keep's menu:** Undo / Redo at its top, named as in Edit; greyed when there is nothing.
8. **Apart from the manuscript:** open a project, type, close it — the Keep's Undo is untouched; a manuscript's Ctrl+Z never moves a
   Folio.
- **2026-12-01** — ✅ **closed** (user, 2026-12-01: *"Close SP-255"*). T-0746–T-0749 archived to `Tasks/Verified/`. AC5: CI on `c9da8ef` checked after.

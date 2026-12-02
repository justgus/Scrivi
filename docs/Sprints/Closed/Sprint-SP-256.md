---
sprint: SP-256
epic: EP-066
status: Closed
platform: Linux
created: 2026-12-01
---

# SP-256 — `[Linux]` [EP-066] S3: the Shelf and Organize…

**Status:** ✅ **CLOSED** 2026-12-02 (user, 2026-12-02: *"Close SP-256"*) — AC1–AC5 met; AC5 with one deviation accepted at close: `keep_atspi.sh` not extended to spines (its fixture holds one work), the spines' AT-SPI checked in-process (`keep_smoke` §9). CI on `112c1d6`: Apple ✅, Linux App ✅. Live pass ✅ (user, 2026-12-02: *"committed pulled and built. live pass passes all 11 steps."*). Activated 2026-12-01 (user: *"Implement SP-256"*). Planned 2026-12-01 (user: *"Plan S3"*); Q1–Q7 ruled as recommended (user, 2026-12-01: *"As recommended"*).
**Epic:** [EP-066] → [`../Epics/Epic-EP-066.md`](../../Epics/Closed/Epic-EP-066.md) — S3 of 5 (Epic Q9). Closes **L7** and **L8**; brings the
Shelf's moves into **L9**'s undo; feeds L13, L14.
**Carries:** [T-0750] the Shelf · [T-0751] onto, off and along the Shelf · [T-0752] Organize… · [T-0753] the Mac's undo race (Q7).
**Reference:** the closed Apple Sprint [SP-249] (Q1–Q14, as ruled and as built after its live passes) — Linux mirrors its FINISHED
surface: a bookshelf of spines, never hidden, OVER the Keep's edge (SP-249 Q9).
**Size:** L — **no core change**: `keep_apply` already has `shelve {index?, shelvedAt?}`, `unshelve`, `reorderShelf`, `setShelfSide`,
each with its exact inverse; `keep_organize` exists. One new painted widget (the Shelf) and the Organize dialog.

---

## What reading the code found (2026-12-01)

- **The Mac's finished Shelf** (`KeepView.swift` `ShelfView`, `SpineView`; `KeepModel.swift`'s Shelf section): a column of spines
  over the Keep's edge, **4 across collapsed** (about 8 % of the window, clamped 72–140 pt) and **10 across expanded**, in rows on
  planks; collapsed shows the count and only the rows that fit; expanded scrolls, with a **title search** (matching spines stay, the
  rest fade; Return clears) and **Arrange by…** (Title, Last Modified, Date Shelved, Extent, Form, Pen Name; ascending or descending
  — rewrites the order, one entry). A spine: the title down its length, the form's notches at its head, a band per volume past the
  first, the pen name at its foot when there is room.
- **Transfers** (SP-249 Q2–Q4, Q13, Q14): Place on Shelf (menu → the front; drag over the Shelf → it opens, a gap shows, drop commits
  there, leaving cancels); Return to the Keep (menu → where it was, in front; drag out → there); reorder by dragging within; each one
  undo entry. A shelved work's menu: Open Manuscript, Return to the Keep, Literary Form ▸, Change the Bar… — not size or Z.
- **Organize…** (SP-249 Q7): Order / Ascending–Descending / Group / Spacing, one entry, choices remembered on the device; never
  shelves or resizes; keeps clear the Shelf's strip (`shelfReserve`, 128 logical units).
- **Linux today:** shelved works are already left off the surface (`KeepModel::surfaceWorks`), but **their Folios still grow while
  shelved** — the Mac holds what the writer last saw and grows it visibly on return (AC-K21, `refreshSummaries`' shelved branch).
- **No Linux preference file for the Keep yet** — Organize's choices (and S5's Keep Settings) need one → Q5.
- **Found in [SP-255], open on the Mac:** `KeepModel.apply` replaces the on-screen works wholesale, so an undo landing during an
  ⌥-scroll run may throw the unsaved size away (fixed on Linux; not reproduced on the Mac) → Q7.

## Questions — ✅ ruled 2026-12-01, all as recommended

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The Shelf's shape on Linux.** | **As the Mac's finished one:** a painted widget over the Keep's chosen edge (never beside it); 4 spines across collapsed, 10 expanded, planks, the count when collapsed; expands on a click on it or Shelf ▸ Expand, collapses on its chevron, Escape or a click on the Keep. Spines drawn as `SpineView`, in the S2 paper tones (Dark Mode included). |
| **Q2** | **Dragging between the Keep and the Shelf.** | **The same in-window mouse tracking the Keep's drag uses (no Qt drag-and-drop):** a Folio dragged over the Shelf opens it and shows the gap; drop shelves it there; back off, it closes and nothing changes. A spine dragged out onto the Keep returns it there; within the Shelf, reorders. The dragged spine follows the pointer as a small floating image. |
| **Q3** | **The morph** (L7: *"the Folio morphs to a spine and back"*). | A 0.25 s travel (ease out, the glide's curve): the shape moves between the Folio's rect and the spine's slot, its outline turning from one to the other; the Shelf's others slide. ⚠️ Reduce Motion is S5: until then it always runs. |
| **Q4** | **Search and Arrange by…** | As the Mac: both in the EXPANDED Shelf's header; search by title only; Arrange by… one undo entry, unread works last. |
| **Q5** | **Where Organize's choices are remembered.** | `<appSupportRoot>/keep-preferences.json` — this device's Keep preferences, the file S5's Settings ▸ Keep will also use (Ground, Weave, Rest, Shelf side's mirror, Glyph Style). Not in `keep.json` (the core's arrangement), not in the project. |
| **Q6** | **Keyboard and AT-SPI for the Shelf** (L13). | Spines are AT-SPI buttons (title, words) with Open Manuscript, Return to the Keep, Move Up, Move Down; a Folio gains Place on Shelf. Keys: **Ctrl+Shift+S** expands / collapses the Shelf and takes focus there; arrows choose a spine, Return opens it, Ctrl+Up / Ctrl+Down reorder, Shift+F10 its menu, Escape back to the Keep. |
| **Q7** | **The Mac's undo race** (found in SP-255). | **In this Sprint, test first:** an interop test (⌥-scroll run, an undo landing mid-run); if it reproduces, the Mac's `apply` keeps a work's uncommitted change, as Linux's now does. If it does not, the Task closes on the test. `[Linux]` Sprint, one Apple Task. |

## Acceptance criteria

- [x] **AC1** — [T-0750] the Shelf on either side (Shelf ▸ On the Left / On the Right), never hidden; spines with title, notches,
      volume bands and pen name; 4 across collapsed with the count, 10 expanded; search and Arrange by…; Open Manuscript from a spine
      (it stays on the Shelf); a shelved work's growth held, then shown on return (AC-K21).
- [x] **AC2** — [T-0751] Place on Shelf (menu → the front; drag → where dropped; a cancelled drag changes nothing), Return to the Keep
      (menu → where it was, in front; drag → there), reorder within; the morph both ways; each ONE undo entry, undone and redone
      exactly (place, Z, scale, slot).
- [x] **AC3** — [T-0752] Organize… with order / direction / group / spacing, one undo entry, choices remembered (Q5); never shelves or
      resizes; clear of the Shelf's strip.
- [x] **AC4** — [T-0753] the Mac's race tested; fixed if it reproduces.
- [x] **AC5** — the Shelf's keys and AT-SPI (Q6); `keep_smoke` extended (and `keep_atspi.sh` for a spine's actions); ctest green; Mac
      interop green (Q7); a live pass on `scrivi-vm` in Dark Mode; CI green.

## Progress log

- **2026-12-01** — planned (user, 2026-12-01: *"Plan S3"*). Q1–Q7 to rule.
- **2026-12-01** — Q1–Q7 ruled as recommended (user, 2026-12-01: *"As recommended"*).
- **2026-12-01** — 🟡 activated and **built** (user, 2026-12-01: *"Implement SP-256"*):
  - **[T-0753] first (Q7): the Mac's race was REAL.** New interop test `undoDuringScrollRun` (an ⌥-scroll run in hand, an undo
    landing mid-run) FAILED both expectations; fixed in `KeepModel.apply` — a work with a change not yet written keeps it whatever
    write lands. Interop **400/400**, iOS **41/41**.
  - **[T-0750]** `KeepShelf` (new, painted; the Mac's `ShelfView` / `SpineView`): over the chosen edge below the destination menu;
    spines 4 across collapsed (the count, only the rows that fit) and 10 expanded (scrolling; a title search — Return clears; Arrange
    by… with Descending); spines with title, notches, volume bands, pen name; dimmed for an unavailable work. `KeepModel`: growth
    HELD while shelved (the Folio as last seen; the spine shows the change at once) and shown on return (AC-K21).
  - **[T-0751]** Place on Shelf (the Folio's menu and AT-SPI → the front; a Folio dragged over the Shelf opens it and shows the gap,
    dropped → there, dragged back off → nothing), Return to the Keep (menu, AT-SPI; a spine dragged out → there, centred under the
    pointer), reorder (drag along, Ctrl+arrows, Move Up / Down); each ONE entry through S2's queue. The morph: a 0.25 s travel between
    the Folio's rect and the spine's slot. A dragged Folio is drawn on its own layer ABOVE the Shelf (the Mac: never under it) —
    `KeepSurface::paintWork`, factored out of `paintEvent`. Ctrl+Shift+S opens the Shelf with the keyboard there; Escape returns it.
  - **[T-0752]** Organize… (order, direction, group, spacing) → one entry, clear of the Shelf's strip (128 units; past it when the
    Shelf is on the left); its choices in `<appSupportRoot>/keep-preferences.json` (Q5). Keep menu: Organize…, Shelf ▸ Expand /
    Collapse, On the Left / On the Right (the side is not an undo entry).
  - **Found while building, fixed:** with writes still queued, an older result put a just-returned spine back on screen for a moment
    (and the side, likewise) — the Shelf on screen now waits for the last queued write (`apply`).
  - **Tests:** `keep_smoke` §9 — Place / Return (menu, drag, a cancelled drag), undo and redo exact, held growth, reorder, Arrange by…,
    a spine's AT-SPI actions, Ctrl+Shift+S and Escape, the side, Organize (one entry, remembered, clear of the strip on a crowded
    Keep). Mutation checks: a drop never shelved, and Organize ignoring the strip, each fail §9. Rendered in Dark Mode, collapsed and
    open. ⚠️ `keep_atspi.sh` was not extended to spines (AC5 named it): its fixture has one work, which its Folio check needs; the
    spines' AT-SPI is checked in-process (§9).
  - **Linux suite (Docker):** ctest **935/935**, smokes **51/51**; then a click on the Keep now closes the open Shelf (SP-249 Q1) — §9 checks it; the Keep smokes rerun green.
  - ⚠️ Reduce Motion still S5: the morph always runs.
- **2026-12-02** — live pass ✅ on `112c1d6`, all 11 steps (user, 2026-12-02: *"committed pulled and built. live pass passes all 11 steps."*): T-0750–T-0753 → ✅ Verified; AC1–AC4 ticked. CI on `112c1d6`: Apple ✅, Linux App ✅ (ScriviCore CI not triggered — no core change). ⚠️ AC5 for the close: `keep_atspi.sh` was not extended to spines (checked in-process, `keep_smoke` §9).
- **2026-12-02** — ✅ **closed** (user, 2026-12-02: *"Close SP-256"*). T-0750–T-0753 archived to `Tasks/Verified/`. AC5 ticked with the `keep_atspi.sh` deviation above.

## Live pass — `scrivi-vm` (✅ 2026-12-02) — Dark Mode

1. **The Shelf at rest.** On the right edge of the Keep, below the Keep's menu: a narrow column with a number (how many works are on
   it) at the top. It is there even when empty.
2. **Place on Shelf.** Right-click a Folio → **Place on Shelf**. It travels to the Shelf and becomes a spine at the front (top-left);
   the number goes up. **Edit** reads *Undo Place on Shelf*; Undo brings it back exactly where it was.
3. **A spine.** Its title runs down it; a short story has two small notches at its top, a novella one, a novel none; the pen name is
   at its foot if the spine is long enough.
4. **Open the Shelf.** Click the Shelf (or the small arrow at its top). It widens to 10 spines across, with a **Search titles** box and
   a **⇅** button. Type part of a title: the other spines fade; press Return to clear. Press Escape (with a spine chosen) or click the
   Keep: it narrows again.
5. **Drag onto it.** Drag a Folio over the Shelf: it opens and a dashed gap shows where it will go; let go — it is there. Try again
   but drag back off before letting go: nothing changes and the Shelf narrows.
6. **Off the Shelf.** Right-click a spine → **Return to the Keep**: it travels back to where it was, in front. Or drag a spine out onto
   the Keep: it lands where you let go.
7. **Reorder.** Drag a spine along the open Shelf, or choose one and press **Ctrl+Up / Ctrl+Down**. **⇅ ▸ Title** (and Descending)
   rewrites the order. Each is one Undo.
8. **Growth while shelved.** Shelve a work; open it from its spine (double-click — it stays on the Shelf); write a paragraph; close it.
   The spine may change; return the work to the Keep: its Folio then grows, visibly.
9. **The side.** The Keep's menu (top-left) ▸ **Shelf ▸ On the Left**: the Shelf moves to the left edge. Edit ▸ Undo does NOT undo
   this (it is a preference). Put it back **On the Right**.
10. **Organize….** The Keep's menu ▸ **Organize…**: choose an Order (e.g. Title), Spacing (e.g. Spacious) → **Organize**. The Folios
    glide to new places, none under the Shelf; one Undo puts them all back. Open Organize… again: your choices are remembered.
11. **Keys and Orca.** Press **Ctrl+Shift+S**: the Shelf opens with a spine chosen (blue outline). Arrows choose another, Return opens
    it, Shift+F10 its menu, Escape back to the Keep. With Orca on (SP-255's steps 1–3), a spine reads its title and *On the Shelf, N
    words*, and Orca+Shift+A lists Return to the Keep, Move Up, Move Down. A Folio's list now includes Place on Shelf.

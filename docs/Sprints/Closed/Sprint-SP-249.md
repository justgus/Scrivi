---
sprint: SP-249
epic: EP-061
status: Closed
closed: 2026-11-30
platform: Apple
created: 2026-11-30
---

# SP-249 — `[Apple]` [EP-061] S4: the Shelf and Organize…

**Status:** ✅ **CLOSED** 2026-11-30 (user, 2026-11-30: *"checks 1-4 pass.  SP-249 closure is approved."*). Active 2026-11-30 (user, 2026-11-30: *"Q9: as an overlay.  approved.  Q14: as recommended."*) — Q1–Q14 ruled. Created and planned 2026-11-30 (user: *"Plan S4"*).
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../Epics/Epic-EP-061.md) — S4. Closes **AC7** (Shelf) and **AC8** (Organize…), and
brings the Shelf's transfer and reorder into **AC9**'s undo.
**Carries:** [T-0725] the Shelf · [T-0726] dragging to, from and within the Shelf · [T-0727] Organize… with its options.
**Platforms:** the Mac, iPad and iPhone together. **No visionOS build.**
**Design:** `Inkwyn_Design_Architecture_Specification.md` §3.6 (K23) and line 117 (the Organize dialog); `Interaction_Specifications.md`
(Shelf drag in/out, reorder; the Organize options); AC-K17, K18, K19, K21.

**Size:** L — **one small core addition** (Q11: when each work was shelved); otherwise `keep_apply` already has `shelve {index?}` (default the front: last in, first), `unshelve`,
`reorderShelf`, `setShelfSide`, each with its exact inverse; `keep_organize` already takes order / descending / group / spacing.

## What reading the code found (2026-11-30)

- **The core half is done; the app has none of it.** `KeepModel` reads `shelf` and leaves shelved works off the surface
  (`surfaceWorks`), and nothing else: no Shelf on screen, no shelve op in `KeepOp`.
- **A shelved work keeps its Keep place and scale** in `keep.json` (the Shelf is a list of IDs beside `works`), so "retrieval restores
  the prior scale" (AC-K19) is free; so is its old position.
- **Undo is ready.** Every Shelf op returns its inverse, so each Shelf gesture is one entry through SP-248's `commit` / `change`
  path. A transfer by drag = `shelve` (and nothing else: the Keep place stays the pre-drag one) — one batch, one entry.
- **Organize's options exist in the core but not in the binding**: `KeepSizedWork` carries only id and size. Each work needs
  title, lastModified, created, extent (its words), form and pen name — all already in `ProjectSummary`.
- **Two gestures cross containers** (Keep ↔ Shelf overlay). SwiftUI's `matchedGeometryEffect` carries a Folio's frame across them,
  which gives the animated transfer the spec asks for (§3.6: *"Animate transfer and accommodation, including scale"*).
- **Growth while shelved** (AC-K21): `refreshSummaries` grows every work it reads. A shelved Folio should instead keep the state the
  writer last saw and reconcile — grow or shred, visibly — when it is retrieved.
- ⚠️ **One more mistranslation, same as Q5's:** spec §K22.5–K22.6 (line 101) still reads *"Friction during intentional movement
  can occasionally transfer Z-order in either direction"*. Corrected under SP-248 Q5's ruling (see Q8).

## Questions to rule

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The Shelf at rest and open.** | Collapsed: a slim tab on the chosen edge, vertically centred, with the Shelf's count. Click / tap it (or Ground ▸ Shelf ▸ Show the Shelf) and it opens: a strip over the Keep along that edge, never reflowing it, about one Folio wide, scrolling vertically. Every Folio in it at one common display width (the nascent Folio's width ÷ 2 on Mac and iPad; ÷ 3 on the phone, whose Folios are doubled), drawn from its real construction (form, volumes). Closes on the tab, Escape, or a click / tap on the Keep. |
| **Q2** | **Putting a work on the Shelf.** | (a) Context menu **Place on Shelf** → the front (last in, first). (b) Drag a Folio toward the Shelf's edge: inside the drop region — the outer 10 % of the surface on that side (a tunable, not pixels) — the Shelf opens and a gap shows where it will go; **drop** commits there; dragging back out of the region closes it again and the drag is an ordinary move (no membership change on cancel). Either way ONE undo entry, *"Place on Shelf"*; its Keep place and scale are kept for its return. |
| **Q3** | **Taking a work off the Shelf.** | (a) Context menu on a shelved Folio **Return to the Keep** → back where it was, at its old scale, brought to front. (b) Drag it out of the open Shelf onto the Keep → there, at its old scale. One entry, *"Return to the Keep"*. A shelved Folio also offers Open Manuscript (and double-click opens it); no other Folio commands on the Shelf. |
| **Q4** | **Reordering.** | Drag within the open Shelf; the others make room. One entry, *"Reorder Shelf"*. VoiceOver: Move Up / Move Down on a shelved Folio. |
| **Q5** | **The Shelf's side and the Shelf submenu.** | Ground (and Keep menu) ▸ **Shelf ▸** Show / Hide the Shelf · On the Left · On the Right. The side is a preference, NOT an undo entry (it is in Keep Settings too, S6). Default right (the core's). |
| **Q6** | **Transfer animation.** | The Folio travels between the Keep and the Shelf, shrinking or growing to its new scale (`matchedGeometryEffect`, 0.25 s ease-out, T-0724's curve); the Shelf's others slide to make room. Reduce Motion: no travel, the final state. A shelved work reconciling its growth on return animates as growth does today. |
| **Q7** | **Organize….** | Organize… opens a small dialog (a popover from the menu on the Mac and iPad, a sheet on the phone): **Order** None / Title / Last Modified / Created / Extent (words), with Ascending / Descending; **Group** None / Form / Pen Name; **Spacing** Compact / Balanced / Spacious; **Organize** runs it as ONE undo entry. Choices remembered on the device; defaults None / None / Balanced (today's). Shelved works are never organized, and Organize never shelves or resizes (AC-K17). |
| **Q8** | **Spec line 101's Z-transfer wording.** | Corrected now, as SP-248 Q5 ruled: *"Friction during intentional movement pushes overlapped Folios aside in X and Y, never in Z"*. Confirm. |

## Rulings, round 1 (user, 2026-11-30: *"We need to adjust the philosophy here. …"*)

**The philosophy (Q1):** *"The Shelf is a place in the Keep where a writer can keep works she isn't currently working on. It is not
intended as a "drawer" which when closed removes its contents from view. Rather it is intended as a "shelf" in which all its contents
are somewhat visible to the writer."* Its works show as **book spines**, like a library shelf: collapsed, a minimal view keeps the
**most recent additions** visible — **4 across and as many rows down as fit**; pulled out (expanded) it shows the full Shelf, **10
across**. A shelved work can be **opened** (to examine or read it) before it is moved to the Keep or left on the Shelf.

| # | Ruling |
|---|---|
| Q1 | As above — spines, never hidden; collapsed 4 across, expanded 10 across. Open Manuscript from the Shelf. |
| Q2 | As recommended; when expanded, the writer drops the work **wherever** they want on the Shelf (it may or may not show collapsed). |
| Q3 | As recommended. |
| Q4 | Manual placement — AND organizing features for the Shelf (see Q7). |
| Q5 | The Shelf submenu says **Expand / Collapse** (the Shelf is never hidden); Left / Right. |
| Q6 | The Folio **morphs into a book spine** going onto the Shelf, and back into a Folio coming out. |
| Q7 | As recommended (Organize… for the Keep), with more organizing — **Last Modified**, **Date Shelved** — and **search by title** (no keyword search inside the works). |
| Q8 | ✅ Confirmed (spec line 101 corrected). |

## Rulings, round 2 (user, 2026-11-30: *"Q9: This is not intended as a separate window. … The Keep must retain its prominence. Q10: as recommended. Q11: as recommended. Q12: as recommended. Q13: as recommended. Q14: as recommended provided you explain Q9 better."*) — Q10–Q13 as recommended; Q14 as recommended once Q9 is explained.

## Rulings, round 3 (user, 2026-11-30: *"Q9: as an overlay.  approved.  Q14: as recommended."*) — Q9 over (an overlay), Q14 as recommended.

## Questions, round 2 (what the rulings raise)

| # | Question | Recommendation |
|---|---|---|
| **Q9** | **Does the collapsed Shelf lie OVER the Keep's edge, or BESIDE it?** Both are a sidebar in the Keep's own window. The Keep is a fixed 1600 × 1000 surface scaled to fit the window; on a 16:10 Mac window it fills it exactly. **Over:** the Keep keeps its full size; the Shelf covers its outer strip (≈ 8 % of the width), and a Folio left there sits under the spines. **Beside:** the Keep fits into the window less the strip — ≈ 8 % smaller — with thin empty bands above and below; nothing is ever covered. | ✅ **Over** — the Shelf lies over the Keep's edge (user, 2026-11-30: *"Q9: as an overlay.  approved.  Q14: as recommended."*). |
| **Q10** | **What a spine shows.** | A spine one width for every work (4 fill the collapsed column), in the Folio's paper tone, with: the **title** running top to bottom; the **form's notches** as small Vs at the head (two for a short story, one for a novella, none for a novel — the Folio's own discriminator); the **pen name** small at the foot when there is room; a thin band per volume past the first (the stack behind a Folio). Hover / VoiceOver: title, pen name, words. Artwork tints spines later (S5). |
| **Q11** | **Shelf organizing — a view or a rearrangement?** | **Arrange by…** (Title / Last Modified / Date Shelved / Extent / Form / Pen Name, ascending or descending) **rewrites the Shelf's order** as one undo entry, like Organize… on the Keep; manual drags after it are kept. Date Shelved needs a **core addition**: `shelve` records `shelvedAt` in `keep.json` (additive; its inverse restores it; boundary-tested). Default order stays last-in-first. |
| **Q12** | **Search.** | A title field at the top of the **expanded** Shelf: matching spines stay, the rest fade; Return clears it. The **Keep** gets one too? — recommend **not yet**: the Keep shows every work at once; Shelf only. |
| **Q13** | **Opening a shelved work.** | Double-click / tap a spine, or its menu's **Open Manuscript**: it opens as any work does, **staying on the Shelf**. Its menu: Open Manuscript · Return to the Keep · Literary Form · Change the Bar… (a spine shows them too). Not Adjust Size / Z (they are the Keep's). |
| **Q14** | **Dropping on the collapsed Shelf.** With a real column there is no edge "region": | Dragging a Folio over the collapsed Shelf **expands** it and shows the gap where it will go; dropping commits there; dragging back off collapses it and nothing changes. Place on Shelf (menu) → the front. |

## Build order

0. Core: `shelvedAt` on `shelve` (Q11), boundary-tested through `scrivi_keep_apply`.
1. [T-0725] — `KeepOp` shelf ops; the Shelf column of spines (collapsed 4 across / expanded 10 across), side, Expand / Collapse; Place
   on Shelf / Return to the Keep / Open Manuscript; Arrange by… and title search; growth held while shelved; undo entries.
2. [T-0726] — the drag in (expand, gap, cancel), out and within; the Folio ⇄ spine morph.
3. [T-0727] — `KeepSizedWork`'s fields; the Organize… dialog; remembered choices.

## Acceptance criteria

- [x] **AC1** — [T-0725] the Shelf on either side, never hidden: spines, the most recent 4 across collapsed, 10 across expanded,
      expanding over the Keep without reflow; Place on Shelf front-first; Return to the Keep restores the old place and scale; Open
      Manuscript from a spine; Arrange by… (incl. Date Shelved) and title search; growth while shelved reconciled visibly on return
      (AC-K19, AC-K21).
- [x] **AC2** — [T-0726] drag in commits only on drop, anywhere on the expanded Shelf; a cancelled drag changes no membership; drag
      out and reorder; the Folio morphs into a spine and back; Reduce Motion shows final states (AC-K18, AC-K19, AC13).
- [x] **AC3** — [T-0727] Organize… with order / group / spacing, one undo, choices remembered (AC-K17).
- [x] **AC4** — every Shelf transfer and reorder undoes and redoes exactly (position, Z, scale, slot) as one entry (AC-K20).
- [x] **AC5** — tests (ctest for `shelvedAt`; interop and iOS: the Shelf ops and their undo, the Organize input); Mac interop and iOS green; live passes
      on the Mac, iPad and iPhone. CI checked after the close.

✅ Ticked 2026-11-30 (EP-061 Audit Check F-2): T-0725–T-0727 ✅ Verified and the live passes (checks 1–4) passed at the close.

## Progress log

- **2026-11-30** — created and planned (user, 2026-11-30: *"Plan S4"*): code and design read (no core change), Q1–Q8 raised,
  build order set.
- **2026-11-30** — Q1–Q8 ruled with a change of philosophy (user, 2026-11-30: *"We need to adjust the philosophy here. …"*): the Shelf is a bookshelf of spines, never hidden. Q9–Q14 raised; the plan, ACs and build order revised (one core addition, Q11).
- **2026-11-30** — round 2 ruled (user, 2026-11-30: *"Q9: This is not intended as a separate window. … The Keep must retain its prominence. Q10: as recommended. Q11: as recommended. Q12: as recommended. Q13: as recommended. Q14: as recommended provided you explain Q9 better."*); Q9 re-asked with what "over" and "beside" mean.
- **2026-11-30** — 🟡 activated (user, 2026-11-30: *"Q9: as an overlay.  approved.  Q14: as recommended."*). **Built:**
  - **Core (Q11):** `KeepWork.shelvedAt` — `shelve` (and `admit` onto the Shelf) stamps it, from the op's `shelvedAt` or the C
    API's clock; `unshelve` clears it and its inverse restores it; `remove`'s inverse carries it. `keep.json` writes it only while
    shelved. `applyKeepOp` takes `now`. ctest 906/906 (1 new boundary test).
  - **T-0725:** `KeepOp` shelve / unshelve / reorderShelf / setShelfSide; `KeepModel` `placeOnShelf` / `returnToKeep` /
    `reorderShelf` / `arrangeShelf` / `setShelfSide`, each one undo entry (the side is not); a shelved Folio holds its last-seen
    state and reconciles on return (`refreshSummaries`). `ShelfView` + `SpineView` (`KeepView.swift`): over the Keep's edge,
    spines 4 across × the rows that fit, 10 across expanded with a title search and Arrange by…; spine menu (Q13); the Shelf
    submenu (Expand / Collapse, On the Left / Right). The spine width is 8 % of the window ÷ 4 (72–140 pt in all).
  - **T-0726:** a Folio dragged over the Shelf opens it and shows a dashed gap (`dragOverShelf`, `shelfSlot` from the spines'
    reported frames); dropped there it is shelved, its drag's own move dropped, pushes kept, one entry. A spine drags with the
    system's drag (a private type, `com.caposoft.scrivi.keep-work`, declared in both Info.plists so no text view accepts it)
    — onto the Keep (centred on the drop) or to another slot. The Folio ⇄ spine morph is `matchedGeometryEffect` in T-0724's
    glide; a dragged Folio is drawn above the Shelf.
  - **T-0727:** `OrganizeSheet` — order (+ direction), group, spacing; remembered (`scrivi.keep.organize.v1`); each work's title,
    dates, words, form and pen name sent; works kept clear of the Shelf's strip (`shelfReserve`, 128 logical units).
    `ProjectSummary` now binds `createdAt` / `modifiedAt`.
  - Arrange by… sorts in Swift (the summary's own fields; a display order, not core logic). ⚠️ For the live pass: Escape
    collapses the expanded Shelf on the Mac; a phone's spines are 18 pt wide.
  - **Tests:** Mac interop 382/382 (6 new: place/return, drop from a drag, return-at/reorder/slots, arrange, Organize options, growth
    held while shelved), iOS 41/41 (the phone test now shelves, organizes and returns, then undoes); check scripts pass.
- **2026-11-30 — Add a Work labels (user, during the iPad pass):** *"Open…"* read as any document and *"Manuscript…"* did not read
  as "not an Inkwyn project". Renamed to **Inkwyn Project…** and **External Document…** (`Inkwyn/Views/KeepView.swift:61-62`).
- **2026-11-30 — live pass (user, 2026-11-30: *"Steps 1-14 pass on the Mac, iPad and iPhone."*).** Found in it: [I-0376] (a spine
  kept its old form after a form change on the Shelf) → fixed in this Sprint, 🟠; [I-0377] (the iOS picker starts in a trashed folder)
  → the backlog, not this Sprint's.
- **2026-11-30 — ✅ CLOSED** (user, 2026-11-30: *"checks 1-4 pass.  SP-249 closure is approved."*). T-0725–T-0727 and I-0376 ✅ Verified, archived; I-0377 stays in the backlog.

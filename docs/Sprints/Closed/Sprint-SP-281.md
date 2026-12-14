---
sprint: SP-281
epic: EP-068
status: Closed
platform: Cross
created: 2026-12-12
---

# SP-281 — `[Cross]` [EP-068] S3: arrangement and ornaments — drag, Groups, Organize…, Find…, the Hall's Undo; the borders

**Status:** ✅ **CLOSED** 2026-12-12 (user, 2026-12-12: *"Close it"*); all 10 live-pass steps ✅ on Linux, Mac, iPad and iPhone. Was 🟡 **ACTIVE** 2026-12-12 (user, 2026-12-12: *"As recommended, activate"*). Planned 2026-12-12 (user, 2026-12-12: *"plan S3"*). ✅ **Q1–Q8 ruled as recommended** (user, 2026-12-12: *"As recommended.  At the risk of impeding performance I'd also like to add an \"Organize\" option that automatically groups Editions together, with the latest edition on top.  If \"Organize\" is in a subsequent Sprint (S4? S5?), then mark it as an AC in that Sprint and proceed as recommended."*). ✅ **Q9a–c ruled as recommended** (user, 2026-12-12: *"As recommended, activate"*).
**Epic:** [EP-068] → [`../Epics/Epic-EP-068.md`](../../Epics/Closed/Epic-EP-068.md) — S3 of five (Epic Q8). Closes **LH10, LH11**; LH14 for both.
**Carries:** [T-0851] the Hall's Undo · [T-0852] drag and Groups, with a command for every gesture · [T-0853] Organize… and Find… ·
[T-0854] the ornaments.
**Reference:** the Mac's Hall as [SP-264] (Q1–Q14) left it — `Inkwyn/Views/HallView.swift` (`HallDrop`, `HallGroupSheet`,
`HallRenameSheet`, `HallOrganizeSheet`, `HallFindBar`, `EditionOrnament`), `Inkwyn/App/HallModel.swift` (the ops, its own
`undoManager`). ⚠️ **Not** the Mac as [SP-269] left it: since then the Mac opens a Group through the shared carousel presenter;
Linux keeps SP-264's open-in-place band until [EP-069] builds the presenter for both (Epic Q5, ruled).
**Size:** M — one undo stack, drag-and-drop on the grid, three dialogs, a find bar, a border; and (Q9) one core option to `organize`,
with its checkbox in Organize… on Linux **and the Mac** — so the Sprint is `[Cross]`.

---

## What reading the code found (2026-12-12, `main` at `add10cd`)

1. **Every call S3 needs is bound and tested.** `ScriviBridge::hallApply` and `hallFind` (`ScriviBridge.hpp:654–655`) came with S1;
   the core's ops — `reorder`, `group`, `addToGroup`, `removeFromGroup`, `renameGroup`, `ungroup`, `organize`, `showTab`,
   `setSpacing`, `batch` — each return their inverse, as SP-264 built them. `setFeatured` (SP-269) is the carousel's and is not used.
2. **The grid is a `QListWidget` in icon mode, not a painted surface** (SP-276 D2): AT-SPI children, Tab / arrows, Return and the menu
   key come with it. It already reads each tab's `items`, and today lays a Group's members side by side as plain covers
   (`HallSurface.cpp:324`, *"S3 draws Groups"*). Covers are fixed at 120 × 180 (`kCoverW`, `kCoverH`) with a fixed grid size; the
   Mac's spacing is a range per setting — compact 130–190 pt, balanced 150–220, spacious 180–260, gaps 18 / 28 / 44
   (`HallView.swift:129`). `arrangement.spacing` is read nowhere on Linux.
3. **Qt gives the drop positions S3 needs.** `QAbstractItemView::dropIndicatorPosition()` distinguishes *above / below* an item
   (before / after) from *on* it, which is the Mac's `HallDrop` (outer quarters before / after, the middle onto) — so drag needs a
   `dropEvent` of its own, not a new view.
4. **⚠️ Edit ▸ Undo in the Landing window is always the KEEP's.** `ScriviWindow.cpp:567–575` wires Undo / Redo to
   `keep()->undoStack()` and names them from it, whatever destination is shown. The Mac's SP-264 Q11: the Hall has its own stack, and
   Undo acts on the destination shown. The destination menu has the Keep's Undo / Redo only (`LandingWindow.cpp:262`).
5. **The Keep is the pattern for a stack:** `KeepModel` keeps a `QUndoStack` whose `KeepCommand` applies an op and holds the core's
   inverse (`KeepModel.cpp:171`, `:462`). The Hall has no model class — `HallSurface` holds the tabs and calls the bridge itself.
6. **The ornament is one shape.** `EditionOrnament` (`HallView.swift:1974`): inset 5, a rule with four corner diamonds (2.5) for one
   or no author; for two or more, two strands `±2·sin(π·k·s/len)` per edge, `k = round(len / 24)` so they cross at the corners; one gilt
   tone, lighter in the dark. Linux paints its covers into a pixmap (`cover()`, `HallSurface.cpp:56`) with a plain 1-px edge.
7. **⚠️ Bookkeeping:** EP-068's LH1–LH7 are still unticked, though [SP-276] closed them with every Task verified. I have ticked them
   with this plan, citing SP-276's close.

## Questions — ✅ Q1–Q8 ruled as recommended (user, 2026-12-12: *"As recommended.  At the risk of impeding performance I'd also like to add an \"Organize\" option that automatically groups Editions together, with the latest edition on top.  If \"Organize\" is in a subsequent Sprint (S4? S5?), then mark it as an AC in that Sprint and proceed as recommended."*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The grid.** Keep the `QListWidget` (finding 2) or paint the grid, as Epic Q1 first said? | **Keep it.** It gives AT-SPI, the keyboard and the menu key for nothing, and its drop positions are the Mac's (finding 3). A Group is one item whose icon is its overlapping covers; S4's tree goes behind a transparent viewport. |
| **Q2** | **Undo** (finding 4). | **The Hall's own `QUndoStack`**, as the Keep's: each change one command holding the core's inverse; never saved. **Edit ▸ Undo / Redo and the destination menu's act on the destination shown**, named from its stack ("Undo Move"); the Keep's stack untouched by the Hall and the Hall's by the Keep. |
| **Q3** | **A Group in the grid**, before the carousel (Epic Q5). | As SP-264 Q5: **one cell** of up to three overlapping covers, each offset so its edge shows, its name and "*n* editions" below. **Double-click or Return opens it in place**: its members follow it on a faint band, the grid reflowing; again closes it. No nesting. |
| **Q4** | **Drag**, mouse and keyboard. | As SP-264 Q7: **between** covers reorders; **onto** a cover or Group asks for a name (the target's title filled in) and groups, Cancel changing nothing; a member dragged **out** of an open Group leaves it. A line shows where it will land, a frame round a target. Escape or a drop outside cancels. One drag, one Undo. |
| **Q5** | **Commands for every gesture** (LH14). | As SP-264 Q8, on a cover's context menu and in the destination menu for the chosen cover: **Group with…** (a dialog listing the tab's other covers and Groups), **Remove from Group**, **Move Earlier**, **Move Later**; a Group's **Open / Close Group**, **Rename Group…**, **Ungroup**. The destination menu also: **Organize…**, **Find…**. Keyboard: **Ctrl+Shift+Left / Right** move the chosen cover earlier / later. |
| **Q6** | **Organize…** and **spacing** (finding 2). | As SP-264 Q9: a dialog for the shown tab — **Told** (default), **Title**, **Form**, **Length**, ascending or descending — and **Spacing**, one Undo. Spacing sets the cover **width to the Mac's lower bound** — compact 130, balanced 150, spacious 180 (2:3) — and the gap 18 / 28 / 44. ⚠️ Today's 120-wide covers become 150 at the default. |
| **Q7** | **Find…** keys on Linux. | As SP-264 Q10, a bar above the grid: **Ctrl+F**; **Return / Ctrl+G** next, **Shift+Return / Ctrl+Shift+G** previous (GNOME's); **Escape** clears. Non-matches fade and grey, nothing moves; "*n* of *m*"; a closed Group stands for a matching member. Matching is the core's (`hallFind`). |
| **Q8** | **The ornaments** and a render study. | **Translate `EditionOrnament`** with its constants, painted on the cover's edge in the pixmap, the art inside untouched. **A small render study first**: an authored and a coauthored cover, light and dark, the Mac's beside Linux's, before it ships (Epic precedent). |

### Q9 — the user's addition: Organize… groups each work's editions, the latest on top — ✅ ruled as recommended (user, 2026-12-12: *"As recommended, activate"*)

Organize… is this Sprint's (S3), so the option is here, not in S4 or S5. **What the code says:** every edition records its `workID`
(the core numbers editions by it, `scrivi_c_api.cpp:4712`), but the Hall's `organize` is not given it (`HallEdition`,
`HallStore.hpp:23`). Grouping is one pass over the shown tab — cheap; the performance risk is nil.

| # | Question | Recommendation |
|---|---|---|
| **Q9a** | **Where it lives.** | An option on the core's `organize` op (`groupEditions: true`), so Linux and the Mac do the same thing; `workID` added to `HallEdition`. A checkbox in Organize… on **both** platforms: *Group each work's editions, the latest on top* — off by default, not remembered; the same one Undo as the order. |
| **Q9b** | **What it groups.** | Each work with **two or more editions in the shown tab** (an admitted work is its own work, so it never groups with another). The Group's **members newest first** (the newest on top of the overlap and first when opened); named with the newest edition's title. The Group then sorts by its newest edition, under the key chosen. |
| **Q9c** | **The writer's own Groups.** | **Untouched.** A Group the writer made keeps its members. A Group whose members are all editions of one work counts as **that work's Group**: the work's loose editions join it, and its members are put newest first. An edition the writer grouped with other works stays where she put it. |

## Acceptance criteria (as recommended)

- **AC1** — The Hall's own Undo stack: every arrangement change is one entry, named; Edit ▸ Undo / Redo and the destination menu act on
  the destination shown; the Keep's stack and the Hall's never touch (T-0851; Q2).
- **AC2** — Drag reorders; a drop onto a cover or Group asks for a name and groups; a member dragged out leaves its Group; a cancelled
  drag or naming changes nothing; Groups drawn and opened in place as Q3; every gesture has the commands of Q5, also reachable by
  keyboard and named to AT-SPI ("…, in *Group name*") (T-0852; Q1, Q3–Q5).
- **AC3** — Organize… reorders the shown tab and sets the spacing in one Undo; Find… recedes the non-matches without moving anything
  and steps through the matches (T-0853; Q6, Q7).
- **AC3a** — Organize…'s *Group each work's editions, the latest on top* (Q9): each work with two or more editions in the tab becomes
  one Group, newest first, named by the newest title; the writer's Groups untouched, a work's own Group joined; one Undo with the order;
  the same on Linux and the Mac; core tests for the option, its inverse and the writer's Groups (T-0853; Q9).
- **AC4** — Authored covers carry the single border, coauthored the interwoven one, the same for any number of authors and any length;
  the art unchanged; the render study beside the Mac's (T-0854; Q8).
- **AC5** — The arrangement, spacing and shown tab survive quitting; a Mac sharing the Hall's folder is unaffected (the arrangement is
  device-local, SP-264 Q2).
- **AC6** — Reduce Motion shows final states; `hall_smoke` sections for each op through the window, Undo routing, Find and Organize;
  the Linux smokes pass on `scrivi-vm`; a live pass there; CI green (LH14).

## Tasks (→ `Task-active.md` at activation)

| Task | Scope |
|---|---|
| [T-0851] | The Hall's `QUndoStack` and its command (`hallApply` with the inverse); Edit ▸ Undo / Redo and the destination menu by destination |
| [T-0852] | Drag between / onto / out; the Group cell and opening in place; the naming, Group with… and Rename dialogs; the commands and keys |
| [T-0853] | Organize… (with spacing applied to the grid), and its *Group each work's editions* option in the core and on both platforms (Q9); the Find bar |
| [T-0854] | The ornament translated; its render study |

## Build order

1. [T-0854] the ornament and its study (independent, small — the study can go to the user while the rest is built).
2. [T-0851] the stack and the Undo routing.
3. [T-0852] reorder, then Groups.
4. [T-0853] the core's `groupEditions` and its tests; Organize… on Linux with the option, the Mac's checkbox; then Find….
5. The smoke, the guards, a `scrivi-vm` run, the Mac suite; the live pass on `scrivi-vm`, and the Mac for Q9.

## Progress log

- **2026-12-12** — Planned (user, 2026-12-12: *"plan S3"*): findings 1–7, Q1–Q8, T-0851–T-0854 filed in the backlog.
- **2026-12-12** — ✅ Q1–Q8 ruled as recommended (user, 2026-12-12: *"As recommended.  At the risk of impeding performance I'd also like to add an \"Organize\" option that automatically groups Editions together, with the latest edition on top.  If \"Organize\" is in a subsequent Sprint (S4? S5?), then mark it as an AC in that Sprint and proceed as recommended."*). Q9 added: the option to group each work's editions — in this Sprint, as Organize… is S3's; it needs a core option and the Mac's checkbox, so the Sprint is now `[Cross]`. Q9a–c to rule.
- **2026-12-12** — ✅ Q9a–c ruled as recommended; 🟡 activated (user, 2026-12-12: *"As recommended, activate"*). T-0851–T-0854 → `Task-active.md`.
- **2026-12-12** — 🟠 **T-0851–T-0854 Implemented - Not Verified.** The core's `groupEditions` and the Mac's checkbox (with a core
  test and an interop test); on Linux, the new `platforms/linux/src/HallArrange.cpp` (the Hall's Undo, the commands, Organize…, Find…)
  and `HallSurface.cpp` (the grid's drag, the Group cell, covers sized by spacing, the ornament); Edit ▸ Undo / Redo / Find routed by
  destination (`ScriviWindow.cpp`, `LandingWindow.cpp`). T-0853 retagged `[Cross]`.
  - **Found while testing:** a Hall read that began before an arrangement write landed put the old order back (the grid showed it
    until the next read). `HallSurface::load` now reads again when a write landed meanwhile. Caught by `hall_smoke` §11, in code new
    to this Sprint — no Issue.
  - **A fixture flake fixed:** the core's `Told` fixture made three Tells within one millisecond under a parallel ctest, so "newest
    first" fell to the editions' UUIDv7 suffixes — it failed SP-264's own test as well as the new one. The fixture now spaces its Tells
    3 ms apart (`BibliographyCApiTests.cpp`); the Hall tests then passed 5 parallel runs of 5.
  - **The render study (Q8):** [`SP-281-render-study/`](../SP-281-render-study/README.md) — each platform's own code, authored and
    coauthored, light and dark; the pairs match.
  - **Tests:** core 1014 / 1014 on `scrivi-vm` (`ctest -j6`); every Linux smoke passes (53), with `hall_smoke` §11 new (Undo by
    destination, a move, the drop zones, a Group made, opened, renamed, a member out, ungrouped; Organize… with the editions grouped and
    compact spacing, one Undo; Find…; the ornament) and `settings_smoke` §7's start-window list given the Hall's Find…, Find Next, Find
    Previous (live at rest for their keys, as Undo / Redo); the Mac suite with the new test passing (only T-0739's known flake failing);
    iOS 41 / 41; visionOS builds; the guards clean. ⚠️ Drag itself is checked through `zoneFor` / `drop` — a real pointer drag cannot
    run offscreen, so the live pass is its first test.

- **2026-12-12** — **Live pass: steps 1–6, 8 and 10 ✅ PASS; 7 and 9 ❌** (user, 2026-12-12: *"Step 1-6 Pass.  Step 7. The Order By picker in the Organize Dialog does not get set to the currently selected order. … Also I think there should be a \"Manual\" choice there.  Also, Step 9. if I choose to group editions by checking the checkbox on Linux, then the Mac should also show that option as selected for the same Hall (shared Hall folder).  Step 8 and Step 10 pass."*). Cause: `hall.json` keeps each tab's order and Groups but not HOW it was organized, and Q9a ruled the checkbox "not remembered"; both platforms' Organize open on Told. Proposed as Q10–Q13; T-0853 stays 🟠 until ruled and rebuilt.

- **2026-12-12** — ✅ **Q10–Q13 ruled as recommended** (user, 2026-12-12: *"As recommended"*): **Q10** each pen name's tab remembers its Order by, direction and the editions checkbox in `hall.json` (shared), and Organize… opens on them on both platforms (reverses Q9a's "not remembered"). **Q11** *Manual* first in the list; choosing it keeps the order (with the checkbox, each work's editions grouped where its newest stands); a move, drag, Group with…, Remove from Group or Ungroup turns the tab to Manual, Rename does not. **Q12** the order STANDS: a newly told edition lands in its place (and, with the checkbox, joins its work's Group on top); under Manual, at the front. **Q13** one Undo restores the order AND how the tab was organized.

- **2026-12-12** — **Q10–Q13 built.** Core (`HallStore`): each tab keeps `order` / `ascending` / `groupEditions` in `hall.json` (so the
  shared folder carries it to every device) and in `restoreTab`'s state (so Undo restores it, Q13); `organize` takes `manual` (keeps
  the order) and records all three; reorder / group / addToGroup / removeFromGroup / ungroup turn the tab to Manual (Q11);
  `normalizeHall` puts a new edition in the standing order and, with the box, into its work's Group (Q12) — a Group it makes is named
  `hallgroup_<newest edition>`, so a read that saves nothing names it the same every time. ⚠️ **One call within the ruling:**
  Remove from Group and Ungroup also untick the box — taking a work's editions apart by hand would otherwise be undone by its next Tell.
  Mac: `HallArrangedTab` decodes the three; `HallOrganizeSheet` opens on them, Manual first, direction greyed under Manual. Linux:
  `organizeShown` passes the shown tab's three to the dialog, which opens on them; Manual first, direction greyed. Tests: core +2
  (Q10–Q13; the Group's stable name) — 1016/1016 on scrivi-vm; all Linux smokes (`hall_smoke` §11 checks Organize… opens on Manual
  then Length); Mac 467/467 (its Organize test reads the order back through a second `HallModel`); iOS 41/41; guards clean.
  Live-pass steps 7 and 9 rewritten for Q10–Q13.

- **2026-12-12** — **Live pass: all 10 steps ✅ PASS on Linux, Mac, iPad and iPhone** (user, 2026-12-12: *"Steps 7 and Step 9 now pass on Linux, Mac, iPad and iPhone.  All Steps pass on all platforms."*).

## Live pass (on `scrivi-vm` from your commit in `~/Dev/Scrivi`, step 9 on the Mac)

1. **Ornaments.** In the Hall, a cover with one credited name has a fine gilt rule inset from its edge with a small diamond at each
   corner; a cover with two or more names has two strands crossing along each edge. Switch the desktop to dark: the gilt is lighter.
2. **Drag to reorder.** Drag a cover toward the left or right edge of another: a line shows where it goes; drop — it moves there. Drag
   one and press Escape, or drop it outside the grid: nothing changes.
3. **Drag onto to group.** Drag a cover onto the middle of another: a frame shows; drop — you are asked to name the Group (the target's
   title filled in). Cancel: nothing changes. Again, and name it: one cell with up to three overlapping covers, its name, "2 editions".
4. **Open a Group.** Double-click it (or Return): its members follow it on a faint band. Drag a member out between two covers: it leaves
   the Group there. Double-click the Group again: it closes.
5. **The commands.** Right-click a cover: Group with…, Move Earlier / Later; a Group: Open / Close Group, Rename Group…, Ungroup; an open
   Group's member: Remove from Group. Choose a cover and press Ctrl+Shift+Left / Right: it moves. The destination menu has the chosen
   cell's commands too.
6. **Undo.** Edit ▸ Undo names the last change ("Undo Group", "Undo Move") and undoes it; Redo again. Go to the Keep: Edit ▸ Undo is
   the Keep's (the Hall's changes are not in it); back in the Hall, the Hall's.
7. **Organize….** Hall ▸ Organize…: Order by *Manual*, Told, Title, Form or Length (it opens on Manual for a tab never organized), the
   Order named for it (greyed under Manual), *Group each work's editions, the latest on top*, Spacing. Choose Length, Shortest First:
   the covers by length. Open Organize… again: it says Length, Shortest First (Q10). Tell a work again from the Keep: its new edition
   lands in its place by length, not at the front (Q12). Drag a cover: Organize… now opens on Manual (Q11); Edit ▸ Undo: the order
   and "Length" back (Q13). Choose Manual, tick the box, Compact: each work with two or more editions becomes one Group where it
   stood, the newest on top, nothing else moves; the covers smaller and closer. Edit ▸ Undo: the order, Groups, spacing as they were.
8. **Find….** Ctrl+F: a bar above the grid. Type part of a title: the other covers grey out, nothing moves, the first match is chosen;
   Return / Ctrl+G goes to the next, Shift+Return / Ctrl+Shift+G back. Escape ends it. Orca reads a Group as "*name*, a Group of *n*
   editions" and an open Group's member as "…, in *name*".
9. **The Mac (Q9, Q10).** With the Hall folder shared: organize a tab on Linux (say Length, the box ticked), then open Hall ▸
   Organize… on the Mac for the same pen name: it shows Length, Shortest First, the box ticked, and *Manual* first in the list. Back
   on the Mac, ticking the box with a work told twice or more groups its editions, the newest on top; one Undo.
10. **Quit and reopen** (Linux): the arrangement, the Groups and the spacing are as you left them.

## Retrospective (2026-12-12)

**Delivered:** T-0851 ✅, T-0852 ✅, T-0853 ✅, T-0854 ✅ — the Linux Hall has its own Undo (Edit ▸ Undo by destination), drag and
Groups with a command for every gesture, Organize… and Find…, and the singular and interwoven borders (the render study matches the
Mac's). Organize… gained, on both platforms, *Group each work's editions, the latest on top* (Q9) and — from the live pass — a
remembered, standing order with *Manual* first (Q10–Q13), kept in the shared `hall.json`. EP-068 LH10 and LH11 are met.

**What went well:** §11 of `hall_smoke` found a real race before the live pass — a Hall load begun before a write landed put the old
order back — and the fix (re-read when a write landed during the load) is general. The core fixture's same-millisecond Tells were
found by the same run and fixed for SP-264's test too.

**What to change:** Steps 7 and 9 failed because Organize… was built as a one-time sort and Q9a ruled the checkbox "not remembered";
the writer reads Organize… as how the Hall IS ordered. A dialog of choices that shape a standing view should open on the current
choices — ask that at planning (it was not asked at SP-264 either, so the Mac had the same gap). The smoke test replaces the real
Organize dialog with code, so the dialog's own opening values were checked only by the live pass.

**Carried over:** none. The Folio sizes on iPad and iPhone (raised at the close) are not SP-281's — Apple Keep, its own Task if wanted.


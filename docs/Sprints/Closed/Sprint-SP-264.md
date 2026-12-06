---
sprint: SP-264
epic: EP-063
status: Closed
platform: Cross
created: 2026-12-04
---

# SP-264 — `[Cross]` [EP-063] S4: arranging the Hall (drag, Groups, Organize…, Find…, Undo) and its ornaments

**Status:** ✅ **CLOSED** 2026-12-04 (user, 2026-12-04: *"Verify and close"*) — T-0785–T-0788 ✅ Verified; the live pass complete on Mac, iPad and iPhone (steps 1–14); core 955 test cases, the Mac interop suite 419/419, iOS 41/41, no compiler warnings; ⚠️ CI not yet run (nothing committed at the close). Was 🟡 **ACTIVE — live pass complete** 2026-12-04 (user, 2026-12-04: *"Steps 1-14 pass on the Mac, iPad, and iPhone."*): steps 1–14 pass on Mac, iPad and iPhone; awaiting verification and close. Built 2026-12-04 (user, 2026-12-04: *"Please complete the implementation of SP-264"*); activated 2026-12-04 (user, 2026-12-04: *"Implement SP-264"*), paused mid-build the same day (user: *"I'm interrupting the implementation because I need to reset the context.  Please set the Sprint in a state where we can come back to it later."*). Planned 2026-12-04 (user, 2026-12-04: *"Plan S4"*); ✅ Q1–Q14 ruled as recommended (user, 2026-12-04: *"As recommended"*).
**Epic:** [EP-063] → [`../Epics/Closed/Epic-EP-063.md`](../../Epics/Closed/Epic-EP-063.md) — S4 of five (Epic Q1): **H10** (arrangement) and **H11**
(ornament, not rank). Feeds H14.
**Carries:** [T-0785] the Hall's arrangement in the core · [T-0786] arranging the grid: drag, Groups, Undo · [T-0787] Organize… and
Find… · [T-0788] authored and coauthored ornaments.
**Authority:** Revision 0.4 — Design Architecture §4.1 (*"organized scrollable regular grid, with deliberate Groups optionally using
overlapping covers"*; *"subtractive search … explicit Organize"*; *"authored flourishes singular, coauthored interwoven, mainly
borders/corners"*), Interaction §3 and §7 (*"Aborted Shelf/Group drag returns exact pre-gesture state"*), Shared Interface
Architecture (*"Hall selected pen name/grid order"* persists), AC-H02, AC-H03, TU-19, O-06 (open: packing and thresholds). Epic
**I-Q7**: Groups as overlapping covers in the grid; the radial carousel comes with the Arcade ([EP-064]). Revision 0.4 R1 (ADDITIVE
`scrivi_*` only; backend logic in the core), R3 (presentation stays on the device).
**Size:** L — a new device-local store with ops and inverses, three endpoints, the grid's drag and Groups, two sheets, a search field,
an undo stack, the ornament. One Sprint (Q1).

## What reading the code found (2026-12-04, `main` + SP-263, uncommitted)

1. **The tabs and their order are made in Swift and kept nowhere.** `HallModel.tabs` (`Inkwyn/App/HallModel.swift:114`) orders the
   pen names (the default first, then the menu's order, "Uncredited" last) and each tab's editions **newest Tell first**; the shown
   tab is `tabID` (`:36`), in memory only. S2 Q3 deferred reordering, Groups and search to this Sprint.
2. **The Keep already has the pattern this needs.** `keep.json` (`ScriviCore/src/keep/KeepStore.hpp`) is a device-local
   arrangement changed only by ops; each op returns its inverse; `batch` is all or nothing; `scrivi_keep_get` / `scrivi_keep_apply`.
   The app's undo stack holds the inverses (`KeepModel.swift:1062`). The Hall's arrangement is the same kind of thing.
3. **The Hall shares the Keep's window — and so its `UndoManager`** (`KeepView.swift:307`). Registering Hall operations there would
   put them on one stack with the Keep's moves: Undo in the Hall could move a Folio on the hidden Keep.
4. **A coauthored edition is ONE object in several tabs** (S2 Q1). An arrangement keyed by edition ID can place it differently in each
   tab without copying it.
5. **Editions can disappear.** Remove Duplicate Editions… (T-0777) deletes editions; an arrangement must forget an ID it no longer
   finds — and a Group can lose members that way.
6. **The grid is a plain `LazyVGrid`** (`Inkwyn/Views/HallView.swift:96`: adaptive 150–220 pt, spacing 28): no drag, no Groups;
   selection is a stroke overlaid on the cover. `EditionCover` (`:181`) clips the art to a 4 pt rounded rectangle with a shadow — the
   ornament goes on that edge.
7. **`scrivi_keep_organize` is spatial** (it lays Folios out on the Ground) and does not fit a grid's order — but it sets the rule that
   Organize… is computed in the core.

## Questions — ✅ Q1–Q14 as recommended (user, 2026-12-04: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | **One.** The four Tasks share the new store (T-0785) and are tested together; the ornament (T-0788) is small and independent, so it can be built first or last without blocking. |
| **Q2** | **Where the arrangement lives.** | **`<appSupport>/hall.json`** (schema `scrivi.hall.v1`), device-local like `keep.json` (finding 2) — presentation, not literary record (R3; the Shared Interface Architecture lists *"Hall selected pen name/grid order"* as presentation). Groups live there too: making, renaming or ungrouping a Group never touches an edition. Not in the Bibliography World; if Groups are ever wanted in Worldbuilder or across devices, they can move there additively later. |
| **Q3** | **Who makes the tabs.** | **The core.** `scrivi_hall_get(appSupportRoot)` returns the tabs (Q1–Q2 of S2's rules, unchanged) with each tab's arranged items — editions and Groups — already resolved against the World's editions. `HallModel.tabs` becomes a decode (finding 1). The order depends on who is credited, which is the core's to know (R1), and the Linux Hall will need the same answer. |
| **Q4** | **What is arranged, and how far.** | **Each tab separately**: its own order and its own Groups (finding 4) — the Uncredited tab too. An edition never arranged (a new Tell, a new admission) goes to the **front** of each tab that credits it, as today's newest-first order would put it. |
| **Q5** | **A Group in the grid.** | **One cell**: up to three covers overlapping, each offset so its edge shows, the Group's name and "*n* editions" below. Double-click (tap on iPad and iPhone) **opens it in place**: its members follow it in the grid on a faint band, the rest of the grid reflows after them; again closes it. Groups do not nest. No carousel (I-Q7). Thresholds are TU-19 / O-06 tunables. |
| **Q6** | **Making a Group.** | **Deliberately, and named**: dropping a cover onto another cover (or onto a Group), or **Group with…** on a cover's menu, asks for a name — the target's title by default — before anything changes (Design Architecture §5.2's *"naming confirmation"*). Cancel leaves everything as it was. |
| **Q7** | **Drag.** | Dragging a cover **between** covers reorders the tab; **onto** a cover or Group, Q6; dragging a member **out** of an open Group removes it from the Group and places it where dropped. A cancelled drag changes nothing (Interaction §7). iPad and iPhone: lift with a long press and move (a long press without moving still shows the context menu). One drag is one operation, one Undo. |
| **Q8** | **Commands for every gesture (H14).** | A cover's context menu (and the destination menu, for the chosen cover): **Group with…** (a sheet listing the tab's other covers and Groups), **Remove from Group**, **Move Earlier**, **Move Later**. A Group's: **Open Group** / **Close Group**, **Rename Group…**, **Ungroup**. The Hall's destination menu: **Organize…**, **Find…**. Each is a VoiceOver action too. |
| **Q9** | **Organize….** | A sheet for **the shown tab**: order by **Told** (the default), **Title**, **Form**, or **Length** (words; "Not counted" last), ascending or descending; **Spacing** compact / balanced / spacious (this device, every tab). Groups move as units, sorted by their first member; their own order is untouched. One undoable operation; computed in the core (finding 7). |
| **Q10** | **Find….** | ⌘F on the Mac (Find… in the menu everywhere) shows a search field above the grid. It matches **title, subtitle, credited names, form, and the year told or admitted**, ignoring case and accents, every word required. Non-matches **recede** (faded, desaturated) and **nothing moves**; Return / ⌘G and ⇧⌘G step through the matches, scrolling to and selecting each; a Group matches when a member does. Escape clears it. Never saved. Matching in the core (`scrivi_hall_find`), as the Trunk's search will be. |
| **Q11** | **Undo and Redo.** | The Keep's pattern (finding 2) — every change is a core op whose inverse goes on the stack; one gesture or command, one entry; never saved. But **the Hall's own stack** (finding 3): Edit ▸ Undo / Redo act on the destination shown; the Keep's stack is untouched by the Hall and the Hall's by the Keep. |
| **Q12** | **The ornaments (H11).** | Drawn **on the cover's edge**, the art inside untouched. **Authored** (one credited name, or none): a single fine rule with a small mark at each corner. **Coauthored** (two or more): two strands interlacing along the edge and crossing at the corners — **the same for two authors or nine**. One gilt tone, adjusted for light and dark; the same weight for a short story and a novel. Drawn by the app as a shape over `EditionCover` (finding 6), its measures TU-19 tunables. In a Group's cell, each visible cover keeps its own. |
| **Q13** | **When editions disappear** (finding 5). | The arrangement forgets an ID it no longer finds, when it is next read. A Group left with **one** member dissolves into that member, in its place; with none, it goes. |
| **Q14** | **The shown tab.** | Kept in `hall.json` (this device), so the Hall reopens on the pen name last shown (the Shared Interface Architecture's *"selected pen name"*). |

## Acceptance criteria

- **AC1** — `hall.json` and `scrivi_hall_get` / `scrivi_hall_apply`: the tabs as S2 made them, each with its arranged items; ops
  `reorder`, `group` (named), `addToGroup`, `removeFromGroup`, `renameGroup`, `ungroup`, `organize` (key, direction), `setSpacing`,
  `showTab`, `batch`; each returns its inverse, a refused op changes nothing; new editions at the front; missing IDs forgotten and
  Groups dissolved as Q13 says; a file from a later schema refused, a damaged one reported, never overwritten silently (T-0785;
  Q2–Q4, Q9, Q13, Q14).
- **AC2** — `scrivi_hall_find`: the matching items of a tab, as Q10 says (T-0785; Q10).
- **AC3** — The grid: drag reorders; a drop onto a cover or Group asks for a name and groups; a member dragged out leaves its Group; a
  cancelled drag or naming changes nothing; Groups as Q5 says, opening and closing in place; every gesture has a command and a
  VoiceOver action; Undo / Redo on the Hall's own stack (T-0786; Q5–Q8, Q11).
- **AC4** — Organize… reorders the shown tab and sets the spacing in one undoable step; Find… recedes the non-matches without moving
  anything and steps through the matches (T-0787; Q9, Q10).
- **AC5** — An authored cover's border is singular, a coauthored one's interwoven, identical for any number of coauthors and any length
  of work; the art is unchanged (T-0788; Q12, AC-H03).
- **AC6** — The arrangement and the shown tab survive quitting; another device's Hall is unaffected (Q2, Q14).
- **AC7** — Reduce Motion shows final states; core tests for every op, its inverse and its refusals, Organize's keys and Find's
  matching; interop tests for the decode and an op round trip; the Mac suite passes; live passes on the Mac, iPad and iPhone; CI green
  (H14).

## Build order

1. [T-0785] `hall.json` — parse, serialize, ops with inverses — then the tabs moved into the core (`scrivi_hall_get`), then
   `organize` and `scrivi_hall_find`; tests; the Swift bindings, and `HallModel.tabs` replaced by the decode.
2. [T-0788] the ornament (independent; small).
3. [T-0786] the Hall's undo stack (finding 3), then reorder by drag and command, then Groups — making, opening in place, renaming,
   leaving, ungrouping.
4. [T-0787] Organize… and Find….
5. Live passes: Mac, iPad, iPhone.

## Built (2026-12-04)

- **[T-0785]** `ScriviCore/src/hall/HallStore.{hpp,cpp}` (in `ScriviCore/CMakeLists.txt`; the Xcode project builds the core through
  CMake, so `project.pbxproj` lists no core sources): `hall.json` parse / serialize, `normalizeHall` (Q4, Q13), the ops with
  whole-tab inverses, `organize`, `hallFind`, `foldForSearch` (Latin-1 and Latin Extended-A — a `shortcut:` comment says when to do
  more). `scrivi_hall_get` / `_apply` / `_find` (the tabs built by `hallTabs`, which replaces `HallModel.tabs`; locks pen names →
  Bibliography → hall). Six `"Hall: …"` core cases, the last covering what the deleted `hallTabs` interop test did (by ID after a
  rename, by trimmed name, Uncredited last and only when needed, a coauthored edition in both tabs).
- **[T-0786]** `HallModel`: the ops, the Hall's own `undoManager` (finding 3). `HallView.swift`: the grid from `tab.items`, an open
  Group's members after it on a faint band; a Group cell of up to three offset covers; drag (`onDrag` + `HallDrop`: the outer quarters
  of a cell are before / after, the middle onto; a member's cell takes only onto); `HallGroupSheet` (Group with… and a drop onto),
  `HallRenameSheet`; `HallActions.arrange` on the context menu, the destination menu (for the chosen cell) and as VoiceOver actions;
  `HallUndoResponder` (Mac: `undo:` / `redo:` and menu validation; iOS: `undoManager`) and the Hall's Undo / Redo in the destination
  menu (`KeepView.swift`). Spacing from `arrangement.spacing`.
- **[T-0787]** `HallOrganizeSheet` (key, direction named for it, spacing — one undo step); `HallFindBar` (Return / ⌘G, ⇧⌘G, Escape,
  "*n* of *m*"), ⌘F on `HallSurface`, Organize… and Find… in the destination menu; receding cells; the grid scrolls to a match.
- **[T-0788]** `EditionOrnament` over `EditionCover`: authored — an inset rule and four corner diamonds; coauthored — two strands
  `±a·sin(π·k·s/len)` per edge, `k` an integer so they cross at the corners; one gilt tone, lighter in the dark.
- Core 955 test cases (`[hall]` 6/6); the Mac interop suite 419/419 (new: `hallArrangement`, `hallModelUndo`); iOS 41/41; the Mac
  and iOS apps build with no warnings. ⚠️ One Mac run of six reported one failed test that did not recur in five re-runs — its name
  was not caught. ⏳ CI.
- ⚠️ **To check live:** that a click on the grid leaves the Hall's responder first (else Edit ▸ Undo acts on the Keep's stack); that
  ⌘F / ⌘G reach the Hall and not Edit ▸ Find (the view's shortcuts are offered before the menu bar's); a drag on iPhone.

## Live pass (Mac, iPad, iPhone)

✅ **Passed 2026-12-04** (user, 2026-12-04: *"Steps 1-14 pass on the Mac, iPad, and iPhone."*) — all 14 steps on Mac, iPad and iPhone, so the three "to check live" points above hold: the Hall keeps the responder after a click on the grid, ⌘F / ⌘G reach the Hall, and a drag works on iPhone.

| # | Step | Expected |
|---|---|---|
| 1 | Open the Hall on a pen name with three or more covers. | Each cover has a fine gilt border: one rule with corner diamonds for a single author; two interlacing strands for a coauthored work — the same for two or more authors, and for a short story and a novel. The art is unchanged. Light and dark. |
| 2 | Drag a cover to between two others (iPad / iPhone: long press, then move). | A bar shows where it will land; dropped, the tab is reordered. |
| 3 | Edit ▸ Undo (⌘Z), then Redo; then the destination menu's Undo / Redo. | The move is undone and redone; the items read "Undo Move" / "Redo Move". The Keep's stack is untouched (switch to the Keep: its Undo is as it was). |
| 4 | Start a drag and cancel it (Escape, or drop outside the grid). | Nothing changes; no Undo entry. |
| 5 | Drop a cover onto the middle of another. | A frame round the target; then "Name the Group", the target's title filled in. Cancel: nothing changes. Again, Group: one cell, overlapping covers, the name and "2 editions". |
| 6 | Double-click / tap the Group; again. | Its members follow it on a faint band, the grid reflowing; again closes it. |
| 7 | Drag a third cover onto the Group. | Its name is offered; Group adds it ("3 editions"). |
| 8 | Open the Group; drag a member out between two covers. | It leaves the Group and lands there. A Group left with one member becomes that cover in its place. |
| 9 | A cover's context menu: **Group with…**, **Move Earlier**, **Move Later**; a member's: **Remove from Group**; a Group's: **Open / Close Group**, **Rename Group…**, **Ungroup**. The same in the destination menu for the chosen cell. | Each does what it says, one Undo each. |
| 10 | Destination menu ▸ **Organize…**: Title, A to Z, Spacious. | The tab reorders (Groups as one, their order kept); the grid spreads out. One Undo restores both. |
| 11 | ⌘F (or Find… in the destination menu); type part of a title, then a pen name and a year. | Non-matches fade and grey; nothing moves; "1 of *n*". Return / ⌘G and ⇧⌘G step, scrolling to and choosing each; a closed Group stands for its matching member. Escape (or Done) clears it. |
| 12 | Quit and reopen; open the Hall. | The same tab shown, the same order, Groups and spacing. |
| 13 | VoiceOver: a cover's and a Group's actions. | Every command in step 9 is offered; a member reads "…, in *Group name*". |
| 14 | Reduce Motion on; steps 2 and 6. | Final states, no animation. |


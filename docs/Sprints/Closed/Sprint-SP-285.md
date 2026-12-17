---
sprint: SP-285
epic: EP-069
status: Closed
platform: Linux
created: 2026-12-14
---

# SP-285 — `[Linux]` [EP-069] S2: arranging the Arcade — Undo, dragging, Collections, Organize…, Find…, Settings ▸ Arcade

**Status:** ✅ **CLOSED** 2026-12-14 (user, 2026-12-14: *"Close when CI is green"*), after Linux App CI green at `c4dc9a2a` (run 49371257226, both jobs); all 10 live-pass steps ✅ on Linux (user, 2026-12-14: *"SP-285 Live Pass passes all Steps (1-10)."*). Was 🟡 **ACTIVE** 2026-12-14 (user, 2026-12-14: *"Activate and implement"*). Planned 2026-12-14 (user, 2026-12-14: *"Plan S2"*). ✅ **Q1–Q9 ruled as recommended** (user, 2026-12-14: *"As recommended"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S2 of seven (Epic Q9). Closes **LA4** and **LA6**
(less the carousel turning to a match, S3's); feeds LA14 (Settings ▸ Arcade without the sky) and LA15.
**Also:** [I-0412], [I-0413] (CI, found 2026-12-14).
**Carries:** [T-0864] the Arcade's own Undo and its arranging commands · [T-0865] dragging · [T-0866] Organize… and Find… ·
[T-0867] Settings ▸ Arcade, without the sky.
**Reference:** the finished Mac Arcade as EP-064 left it (`Inkwyn/App/ArcadeModel.swift:667–935`, `:1091–1180`;
`Inkwyn/Views/ArcadeView.swift:185–240`, `:600–680`, `:690–735`, `:1240–1340`, `:1388–1453`; `Inkwyn/Views/KeepView.swift:139–163`),
and the rulings of [SP-268] (arches, Collections, Undo) and [SP-269] (Find…, many at once).
**Precedent:** [SP-281], the Linux Hall's S3 — its own Undo, drag with a command for each gesture, Organize…, Find…
(`platforms/linux/src/HallArrange.cpp`).
**Size:** L — no core change (`arcade_arrange` returns each op's inverse; `organize` already takes all six keys).

---

## What reading the code found (2026-12-14, `main` at `94cd6640`)

1. **The core does the arranging.** `arcade_arrange` takes `place`, `standAlone`, `unstand`, `organize`, `setSpacing`, `restore`,
   `setFeatured`, `collection {collectionOp}` and `batch`, and returns the new arrangement **with its `inverse`**
   (`scrivi.h:911–925`). One gesture is one call and one Undo (Mac Q3, Q4). `organize` accepts **six** keys — manual, title,
   author, added, **accessed**, size (`ArcadeArrangement.cpp:117`); the header's comment lists five. All 26 endpoints are bound
   ([T-0860]).
2. **The Mac's Undo is the Arcade's own** (Mac Q14, `ArcadeModel.swift:1091–1180`): never the Keep's or the Hall's, never
   persisted. Changes are written one at a time, in order, off the main thread; each entry is filled with the inverses when its
   write lands. ⚠️ **An entry is a list of steps, not one op:** *Remove from the Arcade* is `arcade_remove` per work, undone by
   `arcade_restore` plus a `restore {arches, spacing}` of the arrangement before. The Linux Hall's entry holds one op
   (`HallArrange.cpp:33`), so the Arcade's needs its own small version of the same queue.
3. **The Mac's arranging commands** (`ArcadeView.swift:690–735`, `ArcadeModel.swift:671–845`), each one Undo, each acting on
   every selected work (I-0397):
   - a work: *Move to Collection ▸* and *Copy to Collection ▸* (each existing one, then *New Collection…*), *Stand Alone*,
     *Remove from Collection*, *Move Earlier* / *Later*, *Remove from the Arcade*;
   - a Collection's plate: *Rename…*, *Describe…*, *Move Earlier* / *Later*, *Delete Collection*;
   - the destination menu: *Undo* / *Redo* with the action's name, *New Collection…* from the selection, *Organize…*, *Find…*.
   *Remove from the Arcade* and *Delete Collection* ask nothing: a notice (*"Removed from the Arcade."*, *"Collection deleted."*)
   with an **Undo** button shows for six seconds (Mac Q12). [T-0805]'s *Open in Worldbuilder* stays out.
4. **The Mac's drop zones** (`ArcadeView.swift:614–680`): on an arch, the outer edges (`max(18, 16 %` of its width)) put the work
   **before** or **after** it as an arch of its own; inside a Collection's arch, **into** it among its members, by their mid-points;
   a work standing alone dropped **onto** another one standing alone asks for a Collection's **name**; below every arch, an arch of
   its own **at the end**. A Collection's plate only moves between arches. From a Collection to anywhere else, **Move / Copy /
   Cancel** is asked (Mac Q7). The Weave is held under the arch being dragged over.
5. **New Collection** (`ArcadeView.swift:1250–1265`): a name, suggested from the target's title when converging, and an optional
   description; *Create*. Rename and Describe are the same dialog with one field.
6. **Organize…** (`ArcadeView.swift:1305–1340`): *Order by* Manual, Title, Author, Date Added, Last Accessed, Size; a direction
   named for the key; *Spacing*; one Undo. A Collection sorts by its name for Title, its most recently opened work for Last Accessed,
   its first work otherwise. ⚠️ Nothing is opened before S5's Reader, so **Last Accessed** finds every work unopened until then.
7. **Find…** (`ArcadeModel.swift:873–918`, `ArcadeView.swift:1360–1380`): `arcade_find` matches every word in titles, subtitles,
   contributors and Collection names; what does not match **recedes**; *Next* / *Previous* (Ctrl+G / Ctrl+Shift+G) select and scroll
   to each match; **a carousel turns to it** (SP-269 Q9) — and Linux has no carousel until S3's presenter.
8. **Settings ▸ Arcade** (`ArcadeView.swift:1388–1453`): *Sky* (S7's), *Weave* — Activity, Density, Responsiveness — *Arches* —
   Spacing, which writes the arrangement and is not on the undo stack — *Rest*, and *Restore Arcade Defaults*, which resets only
   these. The Linux Weave already reads the Arcade's keys (`HallGround::kArcadeKeys`, `HallGround.hpp:51`) with defaults; nothing
   sets them yet. `KeepSettings::addHallSettings` (`KeepSettings.cpp:174`) is the pattern.
9. **Linux today** ([SP-284]): `ArcadeSurface` selects (click, Ctrl- and Shift-click, arrows), opens a cover's menu, and accepts
   dropped files; it has no internal drag and no undo. The bulk add puts works into a Collection as one batch with **no undo**,
   which SP-284 Q6 gave to this Sprint.

## Questions — ✅ ruled as recommended (user, 2026-12-14: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The Arcade's Undo** (findings 2, 9). | **Its own `QUndoStack`**, as the Mac's (Mac Q14) and the Linux Hall's ([SP-281] Q2): never the Keep's or the Hall's, never saved, cleared when the app quits. Writes go one at a time, in order, off the UI thread; an entry holds **a list of steps** and is filled with their inverses when the write lands, so an Undo made early waits for it. Ctrl+Z / Ctrl+Shift+Z while the Arcade is shown, and *Undo Move* / *Redo Move* in the destination menu. The **bulk add's placement** into a Collection is one entry (SP-284 Q6); adding itself stays not undoable (the Mac's words). |
| **Q2** | **The commands** (finding 3). | **All of the Mac's**, in the cover's and the plate's menus and, for the one selected, the destination menu; each acts on every selected work, one Undo. *Move Earlier* / *Later* on **Ctrl+Shift+Left / Right**, as the Hall's. *Remove from the Arcade* and *Delete Collection* ask nothing: the notice with **Undo**, six seconds, at the bottom centre where Add a Story sits. |
| **Q3** | **Dragging** (finding 4). | **A `QDrag` inside the Arcade with the Mac's zones**: before / after an arch, into a Collection among its members, onto a work standing alone, below every arch. The zone is **drawn** while dragging (a bar at the edge, a gap among the members, the target arch outlined). Escape cancels. The Weave is held under the arch dragged over and let go after. Dropping files from outside still adds them ([SP-284]). |
| **Q4** | **The dialogs** (findings 4, 5). | **Move / Copy / Cancel** as a three-button question, Move the default. **New Collection** with Name (suggested as the Mac's) and Description; Rename and Describe as one-field dialogs (Describe multi-line). An empty name cannot be created. |
| **Q5** | **Find… before the carousel** (finding 7). | **As the Mac, less the turn:** a bar ~~at the bottom~~ **at the top** (⚠️ amended by the live pass (user, 2026-12-14: *"They appear at the top on the Mac, so, if it isn't a idiomatic position for find I think I'd prefer to see them at the top."*)); works that do not match **recede** (drawn faint, as the Hall's); Ctrl+G / Ctrl+Shift+G select and scroll to the next and previous; Escape or *Done* ends it. A match inside a Collection whose covers overlap is **drawn on top** of its neighbours; S3's carousel turns to it instead. Run again after each change while open. |
| **Q6** | **Organize…** (finding 6). | **All six orders**, with the Mac's direction names and its footnote; *Spacing*; one Undo. **Last Accessed stays in**, as on the Mac: until S5 every work is unopened, which the core orders consistently. |
| **Q7** | **Settings ▸ Arcade before the sky** (finding 8). | **The Mac's pane less its *Sky* section** (S7 adds it): *Weave* (Activity, Density, Responsiveness), *Arches* (Spacing — writes the arrangement, not on the undo stack), *Rest*, and *Restore Arcade Defaults* (these only; the footnote as the Mac's). Stored per device under the Mac's keys in `keep-preferences.json`, as the Hall's. Rest's caption names only the Weave until S7. |
| **Q8** | **Spacing changed while shown.** | The arches **relayout at once**, keeping the selected arch in view. No animation. |
| **Q9** | **Accessibility and tests** (LA15). | Every gesture a menu command and a key; the drop target and the notice announced to AT-SPI. `arcade_smoke` grows a section per Task: each command and its Undo / Redo; a drag into, onto, before and after, with Move and Copy; Remove and its notice's Undo; Organize… by each key; Find… receding and stepping; Settings ▸ Arcade written and restored. In CI. |

## Acceptance criteria

- [x] **AC1** — [T-0864] the Arcade's own Undo as Q1; every command in Q2, each one Undo, acting on every selected work; Remove and
      Delete Collection with the notice's Undo; the bulk add's placement undoable (LA4).
- [x] **AC2** — [T-0865] dragging as Q3, with Q4's dialogs: Move / Copy / Cancel between arches, reorder within, an arch of its own
      on empty space, a name on converging; one Undo each (LA4).
- [x] **AC3** — [T-0866] Organize… by all six orders, both directions, three spacings, one Undo; Find… subtractive, stepping with
      Ctrl+G, Q5's match on top (LA6, less the carousel).
- [x] **AC4** — [T-0867] Settings ▸ Arcade as Q7; Restore Arcade Defaults resets only these (LA14 in part).
- [x] **AC5** — Q9's accessibility and smokes; ctest green on `scrivi-vm`; a live pass on `scrivi-vm`; CI green.

## Progress log

- **2026-12-14** — Planned (user, 2026-12-14: *"Plan S2"*): findings 1–9, Q1–Q9, T-0864–T-0867 filed in the backlog. IDs drawn
  through `next-id.py`.
- **2026-12-14** — ✅ Q1–Q9 ruled as recommended (user, 2026-12-14: *"As recommended"*).
- **2026-12-14** — 🟡 activated (user, 2026-12-14: *"Activate and implement"*); T-0864–T-0867 → `Task-active.md`.
- **2026-12-14** — 🟠 T-0864–T-0867 implemented, not verified. New: `ArcadeArrange.cpp` (the Arcade's Undo, commands, dragging,
  Organize…, Find…, Settings ▸ Arcade); `KeepSettings::addArcadeSettings`; the bulk add's placement on the Undo stack;
  `arcade_smoke` §9–§13. On `scrivi-vm` (`Scrivi-wip`): **all 55 Linux smokes pass**, guard scripts clean. ⚠️ Not done: the live
  pass, CI, and the Mac's ctest (no core or Apple code changed). The real mouse drag (`QDrag`) is not run offscreen: the smoke
  drives its zones and drops; step 5–6 of the live pass is its test.
- **2026-12-14** — ✅ **Live pass: all ten steps pass** on `scrivi-vm` (user, 2026-12-14: *"SP-285 Live Pass passes all Steps (1-10)."*).
- **2026-12-14** — **Find… moved to the top** (user, 2026-12-14: *"They appear at the top on the Mac, so, if it isn't a idiomatic position for find I think I'd prefer to see them at the top."*): on Ubuntu's own apps (GNOME) and on the Mac the find bar sits at the top, so
  the bottom was not idiomatic. `ArcadeSurface::placeOverlays`; `arcade_smoke` §11 checks its place; the Arcade smoke passes.
  ✅ **Re-checked** (user, 2026-12-14: *"Both work"*): live-pass step 9 with the bar at the top.
- **2026-12-14** — 🐞 **Ctrl+F did nothing in the Arcade** (user, 2026-12-14: *"The Find Bar is at the top.  But it only appears when I select find from the menu.  Ctrl-F does not seem to work."*). Cause: the window's own Edit ▸ Find ▸ Find… holds Ctrl+F (and
  Ctrl+G / Ctrl+Shift+G) and, in the Keep's window, sent Find only to the Hall (`ScriviWindow::buildMenuBar`, SP-281), so the
  Arcade's own key handling never saw it. Fixed: those items now go to the shown Hall OR Arcade, and leaving the Arcade ends its
  Find (`LandingWindow::setDestination`). `arcade_smoke` §11 now triggers the window's Ctrl+F action (the smoke had called
  `showFind()` directly, which is why it missed this). ✅ **Re-checked** (user, 2026-12-14: *"Both work"*): live-pass step 9 by Ctrl+F, and Ctrl+G / Ctrl+Shift+G.
- **2026-12-14** — 🐞 **Ctrl+F dead in the Hall after visiting the Arcade** (user, 2026-12-14: *"now Ctrl-F dosen't work on the hall or the keep.  C'mon!"*; *"Be advised that Ctrl-F worked on the Arcade last time, but not the Hall."*). My earlier fix was incomplete. Cause: the destination
  menu keeps its items after it closes, and the Arcade's *Find…* there carried Ctrl+F — so after you opened that menu in the Arcade
  (as you do to go to the Hall), the window held TWO live Ctrl+F actions and Qt fired neither ("Ambiguous shortcut overload").
  Fixed at the root: `LandingWindow::buildDestinationMenu` makes every shortcut in that menu a label only (the menu bar's and the
  surfaces' handle the keys). Second, Ctrl+G / Ctrl+Shift+G typed in the Arcade's find field: the field takes the key, so it now
  steps there itself (`ArcadeArrange.cpp`, the field's key filter), replacing the shortcuts that collided with Edit ▸ Find Next.
  `arcade_smoke` §11 now presses the real keys, going between destinations through the menu as you do: Ctrl+F in the Hall
  arriving from the Arcade, in the Arcade arriving from the Hall, and after opening the menu in the Arcade; Ctrl+G and
  Ctrl+Shift+G in the field. Run without the fix it reproduces the ambiguity; with it, it passes. The Keep has no Find (SP-281 Q7;
  the Mac's Keep has none), so Ctrl+F there does nothing, as before. ✅ **Re-checked** (user, 2026-12-14: *"Both work"*): Ctrl+F in the Hall and the Arcade, after moving
  between them through the destination menu; Ctrl+G / Ctrl+Shift+G in the Arcade's field.

- **2026-12-14** — ⚠️ **CI red since [SP-284]'s push, two causes, both fixed** (found checking CI after the re-check (user, 2026-12-14: *"Both work"*)):
  **[I-0412]** Add a Work… sorted a folder's "Book 10" before "Book 2" in the C locale, which CI runs in (`ArcadeAdd.cpp:146`);
  **[I-0413]** the Hall smoke's §8 renamed the shared folder away while the copy into it still ran (once, `59331d36`;
  `hall_smoke.cpp:355`). On `scrivi-vm` under `LC_ALL=C`: the old build reproduces I-0412; with both fixes `arcade_smoke` and
  `hall_smoke` (×4) pass. ⏳ CI on the push that carries them. `e86d3f7c` (without them) failed §4 again, as expected. **To close when that CI is green**
  (user, 2026-12-14: *"Close when CI is green"*).

- **2026-12-14** — ✅ **CI green** at `c4dc9a2a` (both jobs), with [I-0412] and [I-0413]'s fixes. ✅ **Closed** (user, 2026-12-14: *"Close when CI is green"*): T-0864–T-0867 ✅ Verified; LA4 and LA6 (less S3's carousel turn) ticked in [EP-069].

## Live pass — ✅ passed 2026-12-14 (on `scrivi-vm`, after your push: `~/Dev/Scrivi`, `build-native/platforms/linux/scrivi_linux`)

Start with an Arcade that has at least four works standing alone and one Collection (Add a Folder… on
`~/Dev/Scrivi/docs/Inkwyn_Revision_0.4/specification`, into a new Collection, gives you one; *Undo* is the destination menu's or
Ctrl+Z, *Redo* Ctrl+Shift+Z).

1. **Commands and Undo.** Right-click a work standing alone ▸ *Move to Collection* ▸ your Collection: it joins and its own arch
   goes. The destination menu says *Undo Move to Collection*; Ctrl+Z puts it back, Ctrl+Shift+Z moves it again.
2. **New Collection.** Ctrl-click two works standing alone; destination menu ▸ *New Collection…*: give a name and a description,
   *Create*. Both move into one new arch. Right-click its plate ▸ *Rename…*, then *Describe…*; each is one Ctrl+Z.
3. **Inside a Collection.** Right-click one of its covers ▸ *Stand Alone* (an arch of its own, still in the Collection), then
   *Remove from Collection*. Choose a cover in the Collection and press Ctrl+Shift+Right, then Ctrl+Shift+Left: it moves later,
   then earlier.
4. **Remove and its notice.** Right-click a work ▸ *Remove from the Arcade*: nothing is asked; *"Removed from the Arcade."* with
   an **Undo** button shows above Add a Story for about six seconds. Click Undo: the work is back where it was. Do the same with a
   plate ▸ *Delete Collection* (*"Collection deleted."*): its works stand alone; Undo brings the Collection back.
5. **Dragging out of a Collection.** Drag a cover from the Collection to the left edge of another arch: a bar shows there. Drop:
   *Move or copy?* — **Move** puts it in an arch of its own there, out of the Collection. Undo, then drag it again and choose
   **Copy** (it stays in the Collection too), then once more and choose **Cancel** (nothing changes).
6. **Other drops.** Drag a cover to another place inside its own Collection: it is reordered, nothing asked. Drag a work standing
   alone onto another one standing alone: the target is outlined; drop, and *New Collection* asks a name, suggested from the target's
   title. Drag a Collection's plate below every arch: its arch moves to the end. Start a drag and press Escape: nothing changes.
7. **The bulk add's Undo.** Add a Folder… (any small folder) into *A new Collection*. The destination menu says *Undo New
   Collection*; Ctrl+Z takes the Collection away and its works stay, each in its own arch.
8. **Organize….** Destination menu ▸ *Organize…*: *Title*, *A to Z*, *Compact* ▸ *Organize*. The arches are ordered by title and
   drawn closer; one Ctrl+Z restores both. Open it again and look through *Order by*: Manual, Title, Author, Date Added, Last
   Accessed, Size, each with its own directions (Manual has none).
9. **Find….** Ctrl+F (the bar opens at the top, above the arches), type a word from one title: everything else fades, the match is chosen and scrolled to; in a Collection whose
   covers overlap, the match is drawn on top. Type a word several titles share; Ctrl+G and Ctrl+Shift+G step through them.
   Escape ends it and nothing is faded.
10. **Settings ▸ Arcade.** Edit ▸ Settings… ▸ *Arcade*: Weave *Activity* Lively (the Weave moves more), *Rest* on (it stills),
    Arches *Spacing* Spacious (the arches spread; Ctrl+Z in the Arcade does not undo it). *Restore Arcade Defaults*: Calm, Normal,
    Gentle, Rest off, Balanced.

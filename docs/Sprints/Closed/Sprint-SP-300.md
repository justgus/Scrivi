---
sprint: SP-300
epic: EP-065
status: Closed
platform: Apple + ScriviCore
created: 2026-12-21
---

# SP-300 — `[Apple]` [EP-065] S6: Mosaics

**Status:** ✅ **CLOSED** 2026-12-21 (user, 2026-12-21: *"Live Pass Steps 1-9 all pass, close on green"*); live pass steps 1–9 ✅ on the Mac, iPad and iPhone; finding 1 ✅ Verified; CI green: Scrivi Apple CI at `21998c57` (run 50928238944); Scrivi Linux App CI (run 50914724853) and ScriviCore CI (run 50914724715) at `d41d67dc`, the last push that touched the core or Linux. Activated 2026-12-21 (user, 2026-12-21: *"Activate and implement"*) — created 2026-12-21 (user, 2026-12-21: *"Plan S6"*); Q1–Q12 ✅ ruled as recommended (user, 2026-12-21: *"As recommended"*) (Q1 = a tile keeps its own text; Q5 = in the Trunk, one at a time; Q11 = one Sprint).

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · TR8 · AC-T15, AC-T17, AC-T18, AC-T20, AC-T21 ·
spec §6.6–6.7 · Epic rulings Q10, Q15.
**Tasks:** [T-0921] the Mosaic object and its History · [T-0922] the Mosaic surface · [T-0923] adding material · [T-0924] notes and
connections · [T-0925] narrative order and earlier states.

## Goal

The writer gathers what she found into **Mosaics**: as many as she likes, named or not. In one she lays passages, Gatherings,
works and her own notes out freely, connects them as she sees fit, and gives some of them an order if she wants to. Every
change can be undone, and any earlier state can be returned to without losing what came later. Nothing in a Mosaic changes its
sources.

**Not in this Sprint:** Following references and World-object tiles (S7: AC-T16, AC-T19); Begin a Story (S8). Every reference
here is Historical: pinned to the text as it was when added.

## What reading the code found (2026-12-21, `main` at `ec2af79c`)

1. **No Mosaic exists**, only the Epic's ruling Q10: a `mosaic` object in the Trunk World with its own History tree on the
   existing engine, its whole state as one JSON "scene".
2. **The engine can be pointed at any folder.** `HistoryStore(historyDir, fs, clock)` (`HistoryStore.hpp:44`) and
   `HistoryService` give branching, undo / redo that survives a restart, forks, archive and compaction. Its default capacity is
   20,000 events, and what leaves the live tree is archived. The project history ABI is tied to a project package, so a Mosaic
   needs its own endpoints.
3. **Other Trunk objects have only a flat log** (`appendHistory` → `history/<id>.jsonl`, `scrivi_c_api.cpp:5199`): it cannot
   branch or restore. A Mosaic does not use it.
4. **Kinds are decided once.** `ObjectKind` / `objectKindHome` (`ObjectTypes.hpp`) are explicit switches: `mosaic` gets home
   `trunk`, and the apps read it from `scrivi_list_object_kinds`.
5. **The surface can share the Scriptorium's parts:** the camera, Fit All / Focus Selection / Actual Size, the stationary Ground,
   and the cards (`TrunkObjectView`). `TrunkModel.pack` already packs rows left to right, which is the ordered layout's shape.
6. **Undo needs care.** The other destinations' undo is an in-memory `UndoManager` behind `DestinationUndoResponder`
   (`HallView.swift:2112`). A Mosaic's undo is its History, so the responder must answer from the core instead.
7. **The Spyglass's selections can offer commands:** `ReaderPager.selectionCommands` (`HallView.swift:1271`) is how the Arcade
   adds its marks. `PalimpsestSession` maps page → scene at one point; a selection needs both ends, and may cross scenes.
8. **A retained discovery stores no text** (SP-294 Q4), so its text must be read from the work's history when it is added.

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-21: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What a tile holds.** | **Its own copy of the text and its provenance** (work, event, spans, where it was), so removing the Trunk entry, or the work going away, never breaks a Mosaic or an earlier state of it. A **work** (a Folio) is the exception: a reference by its ID, shown by its Folio, *"not available"* when it cannot be reached. **Alternative:** tiles point to Trunk entries — smaller, but Remove from the Trunk would then empty tiles in every Mosaic, and past states could not be rebuilt. |
| **Q2** | **The state.** | One JSON document per Mosaic: `{name, tiles:[{id, kind: passage \| gathering \| work \| note, x, y, …}], links:[…], order:[tileID…]}`. Position, links and order are three separate parts: changing one never changes another (spec). |
| **Q3** | **Its History.** | At `<Trunk World>/history/<mosaicID>/`, on the existing engine. **One event per act**: add, remove, move (when the drag ends; several tiles together are one), note edited (when editing ends), link, order, rename. Never recorded: zoom, pan, selection. |
| **Q4** | **Undo and earlier states.** | Edit ▸ Undo / Redo walk the Mosaic's own History, and still work after quitting. **Earlier States…** lists every state by date, on every branch; choosing one shows it, and an edit made there starts a new branch, the later states kept. |
| **Q5** | **Where a Mosaic opens.** | **In the Trunk, in place of the Scriptorium**, on all three devices, with a labelled way back; one shown at a time, each keeping its own zoom and position on this device. On the Mac the Spyglass is its own window, so reading beside a Mosaic works already; iPad and iPhone switch between them. **Alternative:** each Mosaic a window on the Mac — several at once, but a second kind of Trunk window. |
| **Q6** | **Finding and making them.** | A labelled **Mosaics** button on the Trunk: New Mosaic, and every Mosaic by name (unnamed: *"Untitled, 21 Dec"*). Rename…, Delete… (asked first; kept in the Trunk World's trash, one Undo brings it back). They do not lie among the Scriptorium's cards. |
| **Q7** | **Adding.** | **Add to Mosaic ▸** (New Mosaic, then each one) on a passage's, Gathering's, Folio's and search result's menu, and on a **selection in the Spyglass** (AC-T13's rest, deferred here by [SP-299] Q10). The same material may be in several, or twice in one. A new tile is placed in clear space beside the others. |
| **Q8** | **Notes.** | Add Note: a tile with the writer's own words, edited in place. Plainly unlike a passage, and it is the only text that can be edited in a Mosaic (AC-T20). |
| **Q9** | **Connections.** | Select two tiles ▸ Connect, or drag from a selected tile's handle to another. A line with no direction, one, or both; an optional name and note. No list of kinds to choose from. They attach to tiles, move with them, and differ from the order's threads by line style, not only colour. They never touch World objects or relationships. |
| **Q10** | **Order.** | A tile joins or leaves the order by its menu (Add to the Order, Move Earlier, Move Later, Remove from the Order) and shows its number. **Two arrangements** of the same Mosaic: **Free** (where she put things) and **In Order** (the ordered tiles in rows, left to right, wrapping, with fine threads between them; drag to reorder). Dragging in Free never changes the order; reordering never moves anything in Free. Notes and works need not join. |
| **Q11** | **The size of this Sprint.** | One Sprint, five tasks, in build order; the core and its tests first. **Alternative:** split it — S6a the object, surface and adding; S6b connections, order and earlier states — two live passes, each usable alone. I recommend one: half a Mosaic is hard to judge. |
| **Q12** | **Tests and the live pass.** | Core: each act; undo and redo after reopening; a fork keeping both branches; an earlier state exact; two Mosaics holding the same passage; sources byte-identical. Interop: add from an entry, a search result and a Spyglass selection across scenes. Measured: opening and dragging with 200 tiles. Live pass on the **Mac, iPad and iPhone** on a **copy** of the Dumas history (I-0150). |

## Endpoints (additive, R1)

- `scrivi_mosaic_list`, `_create`, `_get`, `_rename`, `_delete`, `_restore`.
- `scrivi_mosaic_apply(appSupportRoot, mosaicID, opsJSON)` — one act, checked and recorded as one event; returns the new state.
- `scrivi_mosaic_undo`, `_redo`, `_states` (every state, with its branch and date), `_state_at`, `_go_to(eventID)`.

## Acceptance criteria

- [x] **AC1 — Many, and lasting (Q1, Q6, Q7, AC-T15).** Several Mosaics, named or not; the same source in more than one; all there
      after quitting; every source unchanged.
- [x] **AC2 — Free layout (Q2, Q5).** Tiles stay where put; its own zoom and position; zooming out and in as the Scriptorium does.
- [x] **AC3 — Notes and connections (Q8, Q9, AC-T17).**
- [x] **AC4 — Order apart from layout (Q10, AC-T21).** Rows with threads, wrapping; neither arrangement disturbs the other.
- [x] **AC5 — History (Q3, Q4, AC-T18).** Undo after quitting; an earlier state restored; an edit there keeps both branches;
      zoom, pan and selection never recorded.
- [x] **AC6 — No prose editing (Q8, AC-T20).** No command changes a passage's words.
- [x] **AC7 — Accessible.** Tiles, notes, connections and order spoken; connecting, moving and ordering possible without dragging.
- [x] **AC8 — Tests and passes (Q12).** Core and interop tests pass; measured; the live pass on all three; CI green.

## What was built (2026-12-21) — ✅ Verified

- **Core.** Kind `mosaic` (home `trunk`); `src/trunk/Mosaic.{hpp,cpp}` — the state and its acts, pure; ten `scrivi_mosaic_*`
  endpoints (`scrivi.h`). The History is a `HistoryStore` at `history/<mosaicID>/` whose one "scene" is the state as JSON, one Mosaic
  open at a time. The object file repeats the current state: it lists Mosaics, and it is the floor if the History is lost.
- **App.** `Inkwyn/App/MosaicModel.swift`, `Inkwyn/Views/MosaicView.swift` (all three targets). `TrunkSurface` shows the Scriptorium or
  the open Mosaic. Add to Mosaic ▸ on every Trunk card, search occurrence and Spyglass selection.

**Where it differs from the plan, for you to accept or change (closed 2026-12-21 with no change asked):**
1. There is no `_rename` endpoint (a rename is an act, so Undo reaches it) and no `_state_at` (choosing an earlier state goes there).
2. A Gathering is not a kind of its own: a passage longer than 150 words is drawn as one, as in the Scriptorium.
3. **In Order also shows what has no place in the order**, in rows below it, so nothing seems lost and a tile can be dragged into it.
4. In Order's rows wrap at the width of the view: two or so a row on an iPhone, long rows on a Mac.
5. A note being typed is kept on the device at each keystroke, so quitting in mid-note loses nothing; it is one act when it ends.

**Tests.** Core 1,068/1,068; the Trunk and Mosaic tests also under GCC with the sanitizers on the Linux VM; Mac 495/495; iOS 41/41;
visionOS builds; lint clean; no warnings. *"a world package is created and round-trips"* (not this Sprint's code) failed once in
the first core run and has passed in every full run since.

**Measured, 200 tiles, 20 of them 18,000-character chapters:** Release core — a move 10 ms, opening from disk 5 ms. Debug, on the
Mac — a move 13 ms, first layout 110 ms, each frame of a pan 9 ms.

**Seen in the iPhone simulator** on a sample Mosaic: the bars, dragging a tile, reordering, connecting by the handle, typing a note,
Earlier States, the connection editor. Fixed there: cut-off labels, unlabelled icons on the selection bar, the note hidden under the
bar while typing, the first state's date. **Not seen:** the Mac, the iPad, Add to Mosaic from the Spyglass, and the right-click menus.

### The live pass — on the Mac, iPad and iPhone, on a **copy** of dumas-prose-timelines-history (I-0150)

1. **Make and add (AC1).** Trunk ▸ **Mosaics** ▸ New Mosaic, then **The Trunk** to go back. On a passage, a Gathering, a Folio and a
   search occurrence: **Add to Mosaic ▸** that one. *Open* on the notice goes there. Add one passage to a second Mosaic as well.
2. **From the Spyglass (AC1).** Select words, then a stretch that crosses two scenes ▸ **Add to Mosaic…**. Each tile holds exactly
   what was selected and says where it came from.
3. **Free layout (AC2).** Drag tiles; drag the empty Ground to move about; pinch to zoom. Go back to the Trunk and return, and quit
   and reopen: every tile, the zoom and the place are as you left them.
4. **Notes and connections (AC3, AC6).** **Add Note**, type, Done; double-click it to edit. Connect two tiles by the blue handle, and
   two more by **Select Several** ▸ Connect. Click a connection: give it a name and a direction, Reverse. No passage can be edited.
5. **Order (AC4).** Add four tiles to the order. **In Order**: rows with dashed threads; drag one to a new place; Move Earlier / Later
   in its menu. Back in **Free**, nothing has moved; drag there, and the order is unchanged.
6. **History (AC5).** Undo and Redo (⌘Z on the Mac) several times; quit, reopen, Undo again. **Earlier States…**: choose an old one,
   change something, then choose the state you came from — it is all still there, marked *another branch*.
7. **Rename, Delete, Undo (AC1).** More ▸ Rename…; More ▸ Delete…; then ⌘Z on the Mac, or Mosaics ▸ Undo Delete. It comes back whole.
8. **Sources and access (AC1, AC7).** The works, the passages and the Folios are as they were. With VoiceOver, a tile says what it is
   and its number in the order, and its menu moves, orders and connects it without dragging.
9. **The Trunk's top edge (finding 1), on the Mac.** In a window, not full screen: the Mosaics button is whole and level with
   *The Trunk*; the search field is a little lower than before. Resize, go full screen and back, and choose a search result with
   occurrences (the side panel opens): both stay clear of the title bar.

### Live pass findings

1. ✅ **The Mosaics button was cut off under the title bar on the Mac** (user, 2026-12-21: *"the mosaics pulldown is cut off by the top of the window on macos when the window is not maxiized."*). The Scriptorium's `.inspector` (the occurrences),
   even closed, lays its content out over the window's full height, so all of it sat 32 pt too high; the search field too, since
   [SP-297]. In full screen there is no title bar, so nothing showed. **Fix:** `Scriptorium` moves its content down by the overlap it
   measures. Measured in the running app: the button is 16 pt and the search 72 pt below the title bar at 1200 × 800, 700 × 480
   and 1500 × 850, with the panel open and closed. A Mosaic has no inspector. Mac 495/495, iOS 41/41, visionOS builds, lint clean. Step 9.

## Build order

1. T-0921 — the kind, the state, every act, the History; core tests.
2. T-0922 — bindings, the Mosaics button, the surface, moving tiles, Undo / Redo.
3. T-0923 — Add to Mosaic everywhere, the Spyglass's selection included.
4. T-0924 — notes and connections.
5. T-0925 — order, In Order, Earlier States….
6. Measure; live pass.

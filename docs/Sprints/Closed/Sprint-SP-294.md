---
sprint: SP-294
epic: EP-065
status: Closed
platform: ScriviCore
created: 2026-12-17
---

# SP-294 — `[ScriviCore]` [EP-065] S1: the corpus — Set Aside and Resume, the Trunk World, what one passage is

**Status:** ✅ **CLOSED** 2026-12-17 (user, 2026-12-17: *"Verify and close"*) — CI green at `ab0227db` ("SP-294 complete"): Linux App (run 50176567499); ScriviCore (run 50176567424, attempt 2 — its macOS jobs had not been given a runner); Apple CI not triggered (nothing under `Inkwyn/` changed). T-0899–T-0901 ✅ Verified → [`../../Tasks/Verified/Task-verified-0899.md`](../../Tasks/Verified/Task-verified-0899.md). Earlier: 🟡 Active 2026-12-17 (user, 2026-12-17: *"Activate and implement"*); created 2026-12-17 (user, 2026-12-17: *"Activate and plan S1"*); Q1–Q8 as recommended.
**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) — S1 (Epic Q1): TR1 and TR2 in the core, and
the spike that decides TR3's passage identity (Epic Q5). The surfaces, the Manuscript's commands and the bindings are S3.
**Carries:** [T-0899] whole works: Set Aside and Resume in `keep.json`, the Hall's withdrawal · [T-0900] the Trunk World and
`trunkEntry`: Set Aside a passage, Send a Copy, Retain · [T-0901] the spike: can the core follow a passage through later edits?
**Size:** M — two additive op sets on existing stores, one new app-level World on the Arcade's pattern, one measured spike.

## What reading the code found (2026-12-17, `main` at `f2837380`)

1. **The Keep's store already works by ops with inverses** (`ScriviCore/src/keep/KeepStore.hpp:38–44`): `shelve` / `unshelve`
   carry `shelvedAt`, and a refused op changes nothing. Set Aside and Resume fit as two more ops; their inverses give Q15's undo.
2. ⚠️ **Both apps derive the surface as "every work not on the Shelf"** (`KeepModel.swift:164`; Linux `KeepModel.cpp`). A work
   set aside would still show on the surface until the apps learn the new state. **Nothing can set a work aside before S3's
   command**, so S1 leaves the apps alone and S3 changes them with the command.
3. **`hall.json` is device-local presentation** (`ScriviCore/src/hall/HallStore.hpp`), and `normalizeHall` already forgets an
   edition that is gone. Editions themselves never change once told — withdrawal can only be a presentation flag there.
4. **The Arcade World is the pattern for a Trunk World:** `<appSupport>/Arcade.inkwynworld`, found or created on first use
   (`arcadePkg`, `scrivi_c_api.cpp:5165`), its kinds homed by `ObjectKindHome::arcade` (`ObjectTypes.hpp`), with `remove` /
   `restore` that keep the object, and its History per object (`scrivi_arcade_history`).
5. **An event records a scene's change as a `Diff`**: `removed` at `offsetUtf8` becomes `inserted`, plus further hunks for a
   Replace All (`HistoryService.hpp:47–56`). A passage's span can in principle be carried forward through each later diff of its
   scene — the spike measures whether that holds and what it costs on a real history.
6. **There is no branch ID**; a branch is named by its root event. A passage cited as (project, event, scene, span) needs nothing more.

## Questions — ✅ Q1–Q8 as recommended (user, 2026-12-17: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **How `keep.json` records a work set aside** (Epic Q2). | Each work gains **`setAsideAt`** (empty when not). New ops **`setAside {projectID, setAsideAt?}`** (from the surface or the Shelf) and **`resume {projectID, x?, y?}`** (to the surface). `setAside`'s inverse puts the work back where it was — its place on the surface, or its index on the Shelf. A work set aside leaves the `shelf[]` order. Nothing in the project changes. |
| **Q2** | **The Hall's withdrawal** (Epic Q2). | **`hall.json` gains `withdrawn[]`**, edition IDs, device-local like the rest of the Hall's presentation (R3). Ops **`withdraw {edition}`** and **`unwithdraw {edition}`**; `normalizeHall` keeps a withdrawn edition out of every tab, and `scrivi_hall_get` lists it apart. The edition and the Bibliography World are never touched. *Alternative:* record it in the Bibliography World so every device agrees — that makes a presentation choice travel, against R3. |
| **Q3** | **The Trunk World's kinds now.** | **`trunkEntry` only**, homed by a new `ObjectKindHome::trunk` and read by apps from `scrivi_list_object_kinds` (the derived-list rule). `mosaic` arrives with S6, when something uses it. |
| **Q4** | **What an entry holds.** | `mode` (`setAside` \| `copy` \| `retained`); **provenance**: projectID, the work's title then, eventID, sceneID, the span (UTF-8 offset and length at that event), `createdAt`; **text**: the passage itself for `setAside` and `copy`, **none for `retained`** — it is read through `scrivi_history_text_at` when shown (Epic Q3: a provenance, not a copy). Optional `note`. Its History is the World's object History. |
| **Q5** | **Endpoints** (additive, R1). | `scrivi_trunk_admit(appSupportRoot, entryJSON)`, `scrivi_trunk_list`, `scrivi_trunk_get`, `scrivi_trunk_remove`, `scrivi_trunk_restore`, `scrivi_trunk_history`; the Keep and Hall ops go through the existing `scrivi_keep_apply` and `scrivi_hall_apply`. For **Set Aside of a passage**, the app admits the entry **first** and then makes the edit, so a failed edit leaves a copy, never a loss; it removes the entry if the edit fails. |
| **Q6** | **The spike** (Epic Q5). | A probe tool, not product code: for every insertion in the Dumas 25,000-event history and the generated 100,000-event one, carry its span forward through each later diff of its scene, across branches and archived events. **Record** time, memory, and how spans end (kept whole, cut, split, deleted). **Unit cases:** typing in the middle, a deletion through it, Replace All hunks, cut and paste (a new passage), undo/redo across branches. **Decision for S2:** go if a full pass is under a minute and fits in memory on the 100,000-event history; otherwise the fallback (consolidate by scene and matched text). |
| **Q7** | **Undo** (Epic Q15). | Every Keep and Hall op returns its inverse, as today; `trunk_admit`'s undo is `trunk_remove`, whose undo is `trunk_restore`. Nothing in S1 is visible, so nothing is wired to a menu yet. |
| **Q8** | **Tests and passes.** | Core tests for each op and inverse (refused ops change nothing), for the World's creation, the kind's home, each endpoint, and the spike's unit cases; ctest green; ScriviCore CI green. **No live pass**: nothing in S1 is visible (the [SP-292] precedent). |

## Endpoints (additive, R1)

- New: `scrivi_trunk_admit`, `scrivi_trunk_list`, `scrivi_trunk_get`, `scrivi_trunk_remove`, `scrivi_trunk_restore`,
  `scrivi_trunk_history` (Q5).
- Extended: `scrivi_keep_apply` (`setAside`, `resume`), `scrivi_hall_apply` (`withdraw`, `unwithdraw`), `scrivi_keep_get` and
  `scrivi_hall_get` (the new fields).

## Acceptance criteria

- [x] **AC1** — [T-0899] `setAside` / `resume` and `withdraw` / `unwithdraw`, with inverses, as Q1–Q2; nothing in a project or
      edition changes (EP-065 TR1, core).
- [x] **AC2** — [T-0900] the Trunk World on first use, `trunkEntry` homed `trunk`, the six endpoints, the three modes as Q3–Q5
      (EP-065 TR2, core).
- [x] **AC3** — [T-0901] the spike's measurements and unit cases recorded here, and a go / fallback decision for S2 (Q6).
- [x] **AC4** — the tests as Q8; ctest green; ScriviCore CI green.

## Implementation (2026-12-17)

### ✅ T-0899 — whole works and the Hall (AC1)
- **Keep** (`ScriviCore/src/keep/KeepStore.hpp/.cpp`): `KeepWork::setAsideAt`; ops `setAside {projectID, setAsideAt?}` and
  `resume {projectID, x?, y?, shelfIndex?, shelvedAt?}`. From the Shelf a work leaves `shelf[]` and its `shelvedAt`, and
  `setAside`'s inverse (`resume` with `shelfIndex`) returns it to its slot with its stamp; from the surface the inverse keeps its
  place. `shelve` and `reorderShelf` refuse a work set aside; `remove`'s inverse restores `setAsideAt`; a `shelf[]` entry naming a
  set-aside work is dropped on read. `scrivi.h` documents it. Test `[SP-294]` in `KeepCApiTests.cpp`.
- **Hall** (`ScriviCore/src/hall/HallStore.hpp/.cpp`): `HallState::withdrawn`, in `hall.json` and `hall_get` (omitted when
  empty); ops `withdraw {edition}` / `unwithdraw {edition}` with no tab. `normalizeHall` keeps a withdrawn edition out of every
  tab (so out of Find too); `withdraw`'s inverse is a batch — `unwithdraw`, then `restoreTab` for each tab it stood in — so undo
  is exact, Groups included. Test `[SP-294]` in `BibliographyCApiTests.cpp`.
- ⚠️ **The apps are unchanged** (finding 2): nothing can set a work aside until S3's command, which changes both apps' surface.

### ✅ T-0900 — the Trunk World (AC2)
- **Kind** (`ObjectTypes.hpp`): `trunkEntry` in `kAllStorableKinds`, world-scoped, `ObjectKindHome::trunk` ("trunk" in
  `scrivi_list_object_kinds`), subdir `trunk-entries`; `TrunkEntryObject`; `ObjectStore` refuses it through the generic endpoints.
  Both apps offer only `home == "any"` kinds, so they need no change.
- **Endpoints** (`scrivi_c_api.cpp`, after the Arcade's, reusing its helpers): `scrivi_trunk_admit`, `_list`, `_get`, `_remove`,
  `_restore`, `_history`, as Q3–Q5 and Q7; `<appSupport>/Trunk.inkwynworld` on first use. A removed entry waits in `removed/`.
- **Tests** `TrunkCApiTests.cpp` (new): the World, each endpoint and inverse, the three modes, seven refusals that write nothing,
  the display name cut at a character, the kind refused in an ordinary world. `ArcadeCApiTests`' kind check learns `trunk`.

### ✅ T-0901 — the spike (AC3)
- **Code (not product):** `ScriviCore/tools/PassageTracker.hpp` follows every passage — the bytes one event inserted — through
  each later diff of its scene on every branch, archived events included, and checks each diff against the scene's text;
  `tools/scrivi_passage_spike.cpp` runs it on a project's whole history (`HistoryStore::loadWhole`, read-only). Unit cases
  `tests/unit/PassageTrackerTests.cpp`: typing inside (split), a deletion through (cut), an insertion at an edge (whole), a
  mismatching diff refused, Replace All's hunks, cut and paste (the paste is a NEW passage), a two-branch tree.
- **First run** held a copy of the state for every pending branch: **4.4 GB** peak on the 100,000-event history. Fixed in the
  spike: one saved copy per fork, the largest subtree walked last — at most 3–4 copies alive.

| History (copies, Debug) | Events | Load | Track | Peak | Passages | At the head: whole / cut / split / gone |
|---|---|---|---|---|---|---|
| dumas-prose-timelines-history | 20,032 (35 archived), 458 leaves | 0.57 s | **0.69 s** | 241 MB (= the load) | 338,947 | 8,149 / 273 / 1,307 / 205 |
| generated 100,000 | 107,730 (87,728 archived), 3,711 leaves | 1.7 s | **3.6 s** | 617 MB (= the load) | 93,071 | 57,531 / 8,254 / 7,411 / 4,939 |

- Every diff matched its text on the Dumas history and no segment list ever failed to cover its scene; at most 659 segments in one
  scene. ⚠️ **4 diffs did not match on the generated one** — all archived `evicted` events — and **the core's own replay does not
  match them either**: `scrivi_history_text_at` there gives text that was never written. Filed **[I-0424]** (backlog), not fixed
  here (outside this Sprint).
- ✅ **Decision (Q6): GO.** A full pass is 3.6 s, well under the minute, and adds nothing to the memory the whole history already
  takes. S2 identifies a result by the passage that wrote it. ⚠️ The memory is the load's, not the tracker's: 617 MB for the
  100,000-event history, as [SP-292] measured — the index S2 builds must not need the whole history held at once on a phone.

### Checks
- ctest **1045/1045** (`[SP-294]`, `[trunk]`, `[spike]` among them; `AbiProjectGuards` clean). Not run: the Apple and Linux
  app builds (no Swift or Qt changed) and CI.

## Build order

1. T-0899 (the stores) → 2. T-0900 (the World) → 3. T-0901 (the spike, on copies of the test histories, I-0150).

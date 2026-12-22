---
sprint: SP-298
epic: EP-065
status: Closed
platform: Apple + ScriviCore
created: 2026-12-21
---

# SP-298 — `[Apple]` [EP-065] S4b: whole scenes, several scenes and chapters to the Trunk

**Status:** ✅ **CLOSED** 2026-12-21 (user, 2026-12-21: *"Pushed, close on green"*); live pass steps 1–7 ✅ (user, 2026-12-21: *"Live Pass Step 7 passes, close"*); finding 1 ✅ Verified; CI green at `3adb5b52`: Scrivi Apple CI (run 50844675492), Scrivi Linux App CI (run 50844675380), ScriviCore CI (run 50844675535). Activated 2026-12-21 (user, 2026-12-21: *"Activate and implement"*) — created 2026-12-21 (user, 2026-12-21: *"Plan S4b"*); Q1–Q10 ✅ ruled as recommended (user, 2026-12-21: *"As recommended"*).

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · spec §6.1 (T01–T02: *"chapters, scenes,
substantial aggregates"*) · Epic rulings Q5, Q15 · [SP-296] Q8 (the one-scene limit this lifts).
**Tasks:** [T-0915] the manuscript side — Set Aside… / Send a Copy… across scenes, from the navigator, on iOS · [T-0916] the
core — an entry that spans several scenes.

## Goal

Set Aside… and Send a Copy… take any selection — across scene breaks and chapter breaks — and a whole scene or chapter from the
navigator. Set Aside of several scenes is ONE undo step that brings the scenes and chapters back exactly as they were.

## What reading the code found (2026-12-21, `main` at `06c32e9e`)

1. **The cut across scenes already exists.** `ManuscriptStructure.cutAcrossScenes(_:keeping:then:)`
   (`Inkwyn/Views/ManuscriptStructure.swift:781`) is ⌘X and ⌥N across scene breaks ([SP-188]): ONE `scrivi_range_cut`
   (`scrivi.h:1687`) that deletes the inner scenes and any chapter left empty, joins head to tail, keeps sidecars in the
   returned Range, and is ONE structural history step whose undo pastes the Range back under the same IDs. Its `keeping:` is
   `.nothing | .clipboard | .buffer(id)`. **S4b adds `.trunk`** — no new cut.
2. **The text to keep already exists.** `copiedRange(sel)` (`:745`) gives the selection's Markdown `source` with chapter
   headings — what a cross-scene copy puts in a buffer.
3. **The one-scene refusal is two guards:** `sendSelectionToTrunk` (`:933`, `run.count == 1`, the "Only a passage within one
   scene" notice) and on iOS `ManuscriptUITextView.crossesScene` (`:914`, `:928`).
4. **Undo follows the Trunk already.** `followTrunkCuts` (`:98`) removes / restores an entry when undo / redo lands on the
   event before / after its cut — it keys on history node IDs, so a structural cut works as an in-scene one does.
5. **The core holds one span.** `scrivi_trunk_admit` (`scrivi.h:1036`ff) takes `sceneID, offsetUtf8, length`. Discovery
   (`TrunkModel.worldObjects`, `TrunkModel.swift:181`) and `scrivi_trunk_search_entries`' scene filter read that ONE scene.
6. **The Scriptorium already has the kind.** An entry over 150 words is a Gathering (`TrunkModel.swift:29`).
7. **The navigator's Delete Scene / Delete Chapter** (`SceneNavigatorView.swift:847`, `:859`) are permanent and not undoable.
8. **Discovery still finds a cut scene's World objects:** `scrivi_range_cut` does not prune relationship edges (`scrivi.h:1681`).

## Questions — ✅ Q1–Q10 as recommended (user, 2026-12-21: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One entry or one per scene?** | **One entry** for the whole selection — a chapter is one thing; the Scriptorium shows it as a Gathering (finding 6). **Alternative:** one per scene, grouped — more objects, a group the Trunk does not have. |
| **Q2** | **Provenance of several scenes.** | Additive: `provenance.scenes:[{sceneID, offsetUtf8, length}]` in reading order, all at the same `eventID`; `sceneID / offsetUtf8 / length` stay the FIRST span, so every existing reader keeps working. A one-scene entry is unchanged (no `scenes`). |
| **Q3** | **Its text.** | `copiedRange(sel).source` — the selection's Markdown with its chapter headings (`# Title`), scenes separated as a cross-scene copy separates them. The heading is KEPT when the selection includes the chapter's start. |
| **Q4** | **Starting or ending mid-scene.** | Allowed — the Range already allows the first and last scene to be partial. |
| **Q5** | **Set Aside order (Epic Q5).** | As today: admit FIRST at the current event, then `cutAcrossScenes(…, keeping: .trunk)`; if the cut is refused or fails, the entry is removed. `cutAcrossScenes` gets an `else:` (today it reports success only). |
| **Q6** | **Undo (Epic Q15).** | ONE step — the structural cut's; `followTrunkCuts` removes and restores the entry as for a passage. Redo the same. |
| **Q7** | **From the navigator.** | **Set Aside…** and **Send a Copy…** on a scene row and a chapter row, beside Delete — the same as selecting the whole scene or chapter. No multi-row selection (several scenes: select the text). |
| **Q8** | **How it comes back.** | Undo only, this Sprint (Epic Q15). A later "Restore to the Manuscript" is NOT built — say if you want it filed. |
| **Q9** | **Discovery and search.** | An entry's World objects are every span's scene's (`TrunkModel.worldObjects`); `trunk_search_entries`' `scenes` filter matches ANY span. |
| **Q10** | **Tests and the live pass.** | Core: admit with `scenes` (validated: same work, non-empty, in order, lengths ≥ 0), list/get return it, the scene filter on any span, a one-scene entry unchanged. Interop: cross-scene Set Aside → one entry, scenes gone, Undo → scenes and chapter back and the entry removed, Redo → removed again; Send a Copy leaves the manuscript unchanged; navigator chapter Set Aside. Live pass on the **Mac, iPad and iPhone** on a **copy** of dumas-prose-timelines-history (I-0150). |

## Endpoints (additive, R1)

- `scrivi_trunk_admit`: entry option `scenes?:[{sceneID, offsetUtf8, length}]` (Q2). `trunk_list` / `trunk_get` return it.
- `scrivi_trunk_search_entries`: the `scenes` filter matches any span (Q9).

## Acceptance criteria

- [x] **AC1 — Across scenes (Q1–Q4).** A selection across scene or chapter breaks goes to the Trunk as ONE entry holding its
      text with its chapter headings; the refusal notice is gone on the Mac and iOS.
- [x] **AC2 — Set Aside (Q5, Q6).** The scenes and emptied chapters leave the manuscript; ONE Undo brings them back exactly
      (IDs, titles, sidecars) and removes the entry; Redo sets them aside again.
- [x] **AC3 — Send a Copy.** The manuscript is unchanged; the entry is made.
- [x] **AC4 — Navigator (Q7).** Set Aside… and Send a Copy… on scene and chapter rows.
- [x] **AC5 — Discovery and search (Q9).** The entry's World objects come from all its scenes; criteria find it by any of them.
- [x] **AC6 — Tests and passes (Q10).** Core and interop tests pass; the live pass on the Mac, iPad and iPhone; CI green.

## Build order

1. T-0916 — `scenes` on admit, list, get and the search filter, with tests.
2. T-0915 — `.trunk` keeping, the guards lifted, navigator items, `worldObjects` over all spans, interop tests.
3. Live pass.

## Implemented — 2026-12-21 (🟠 Not Verified)

**Core ([T-0916]):** `trunkEntryFrom` (`ScriviCore/src/public_api/scrivi_c_api.cpp`) takes `scenes` — two or more spans, each
scene once, the first equal to the entry's own `sceneID / offsetUtf8 / length`, else refused — and keeps it as
`provenance.scenes`; `scrivi_trunk_search_entries`' `scenes` filter matches any span. `scrivi.h` documents both. Test
`[SP-298]` in `tests/integration/TrunkCApiTests.cpp`: spans kept and returned, a one-scene entry without `scenes`, the filter
by the second span, four refusals writing nothing.

**Apple ([T-0915]):**
- `ManuscriptStructure.sendSelectionToTrunk` (`Inkwyn/Views/ManuscriptStructure.swift`) hands a selection of more than one
  scene to the new `sendRunToTrunk`: every span, the text as the balanced source pieces joined by a blank line, `# Title` before
  a piece that starts a chapter at its first character (Q3); admitted FIRST, then for Set Aside `cutAcrossScenes(…, keeping:
  .trunk)` — the existing ⌘X cut, one structural history step — with the entry taken back if the text moved, the cut is
  refused, or it fails (Q5, a new `failed:` through `cut` to `runStructuralEdit`). `trunkCuts` records it, so Undo / Redo
  remove and restore the entry as for a passage (Q6). The "Only a passage within one scene" notice is gone.
- `sendScenesToTrunk(_:setAside:)`: the navigator's whole scenes — the range from their first character to the start of the
  scene after (which survives), else from the end of the scene before; accepted only when `selectionRun` takes them whole
  (Q7). `ProjectSession.sendScenesToTrunk`, installed by both editors; **Set Aside to the Trunk** / **Send a Copy to the
  Trunk** on the navigator's scene and chapter rows (a chapter: ALL its scenes, never only those a filter shows).
- `TrunkEntry.Provenance.scenes` / `sceneIDs`, `TrunkSpan`, `TrunkAdmission(…spans:text:)` (`ScriviEngine.swift`);
  `TrunkModel.worldObjects` over every span (Q9).
- `ManuscriptStructure.trunkRoot` (default the app's support folder) so the tests use their own Trunk World.
- Interop (`StructuralCutTests`): across scenes — Send a Copy changes nothing and holds three spans; Set Aside leaves
  "Alpha Echo", ONE Undo restores every scene and takes the entry out, Redo sets it aside again; the navigator's whole first
  scene (with its chapter heading if titled) and the last scene's copy.

**Correction to finding 3:** the iOS `crossesScene` guards are on copy and cut, not on the Trunk — iOS goes through the same
shared `sendSelectionToTrunk`; nothing there needed lifting.

**Checks:** core 1,062/1,062 (`[trunk]` 20/20, also on the Linux VM with GCC, no warnings); Mac 490/490; iOS 41/41; visionOS
builds; no warnings; `scripts/check-*.sh` all clean.

**Not covered by a test:** a selection that opens a SECOND chapter (its heading mid-text) and a navigator chapter row — the live
pass's steps 3 and 4.

**The live pass** — on the Mac, iPad and iPhone, on a **copy** of dumas-prose-timelines-history (I-0150):
1. Select from the middle of one scene into the middle of the next → **Set Aside to the Trunk**. The two scenes join; the
   Trunk shows one entry (a Gathering if over 150 words) with both pieces.
2. **Undo** once → both scenes back as they were, the entry gone from the Trunk. **Redo** → set aside again.
3. Select from inside the last scene of a chapter to inside the first scene of the next → **Send a Copy to the Trunk**. The
   manuscript is unchanged; the entry's text has the second chapter's `# Title` between the pieces.
4. In the navigator, a **chapter** row → **Set Aside to the Trunk**. The chapter and its scenes leave the manuscript; the entry
   begins with its title. **Undo** → the chapter is back, titled, in place.
5. A **scene** row → **Send a Copy to the Trunk**; then another → **Set Aside to the Trunk**. The first stays; the second goes.
6. In the Trunk, **Discover Related Material…** on the step-4 entry shows passages sharing its scenes' World objects.

**Live pass — ✅ steps 1–6 pass on the Mac, iPad and iPhone** (user, 2026-12-21: *"Live Pass Steps 1-6 all pass"*).

**Finding 1 (live pass, user 2026-12-21):** *"I now have a whole bunch of passages and groupings entitled 'The France of
Alexandre Dumas'. I can't tell them apart."* A Fragment's or Gathering's card is titled by its work alone
(`TrunkObject.title = provenance.workTitle`, `TrunkModel.swift`); its text shows only at full detail (`TrunkView.swift`).
✅ **Verified** 2026-12-21 (user, 2026-12-21: *"Live Pass Step 7 passes, close"*) — fixed 2026-12-21 (user, 2026-12-21: *"Fix as proposed"*):
- **Core:** `scrivi_trunk_admit` keeps `chapterTitle` / `sceneTitle` in `provenance` when given (additive; `scrivi.h`); test in
  `TrunkCApiTests.cpp` (kept when given, absent when not).
- **Saved at admission:** `ManuscriptStructure.trunkPlace(of:)` — the first scene's chapter title, and its name as the
  navigator shows it (title, else first line, else "Scene N"); both Trunk paths pass them. A retained discovery has none.
- **The card** (`TrunkView.swift`): its title line is the place — *"Chapter · Scene"*, *"… and N more scenes"* across scenes
  (`TrunkObject.place`) — with the work's title in a smaller line under it; at the middle zoom its **opening line**
  (`TrunkObject.opening`, a heading skipped); at full detail *"Set aside / Copied / Retained <day>"* and the text. VoiceOver
  reads the place and the opening too.
- ⚠️ **Entries made before this** have no place: their card shows the work's title and the opening line.
- Interop: the cross-scene test checks the titles and *"… and 2 more scenes"*, and `opening` skipping a heading.
- **Also:** `groundFollowsMembership` (Keep) failed 3 full runs in a row — a fixed 0.3 s after a 1.2 s timer that the
  loaded main actor fires late; it passes alone. It now waits for the Ground to settle (up to 3 s). Test-only.
- **Checks:** core 1,062/1,062 (`[trunk]` also on the Linux VM, GCC, no warnings); Mac 490/490 twice; iOS 41/41; visionOS
  builds; no warnings; lint clean.
- **Live pass step 7:** set aside or copy two passages from one chapter (one across scenes) → each card's title says its
  chapter and scene (*"… and 1 more scene"* on the second); the work's title under it; at the middle zoom each shows its own
  first line; zoomed in, *"Set aside"* or *"Copied"* and the day. An entry from before shows the work and its first line.

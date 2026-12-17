# The Trunk — Integration Inventory (Revision 0.4, roadmap Stage 0)

**v0.1 — 2026-12-17 · Q1–Q16 ✅ ruled as recommended (user, 2026-12-17: *"As recommended"*), read-only.** It changes no code and no contract. It checks the Trunk requirements of
`docs/Inkwyn_Revision_0.4/` against the code on `main` (`f2837380`) and lists what each gap needs. The requirements come from:
the Experience Design Architecture §6 (T01–T15); Interaction Specifications §5; Acceptance AC-T01–AC-T25; Roadmap stages 11–15;
Decision Register C-02, O-02, O-08–O-11, O-15; Tunables TU-24, TU-27–TU-29. This inventory is the input to [EP-065], not the
Epic. Requested by the user, 2026-12-17: *"Plan EP-065"*.

**Carried rulings** (the Keep's inventory §1, the Hall's §3, the Arcade's §3):
- **R1:** existing contracts unchanged; new ADDITIVE `scrivi_*` allowed; backend logic in ScriviCore.
- **R3:** literary state travels with the work; presentation stays on the device.
- **R4:** Apple first, Linux after.
- **[EP-062]:** nothing housekeeping drops is lost. `scrivi_history_walk` and `scrivi_history_text_at` read the whole history,
  archived branches included, and were built for the Trunk (EP-062 Q5).

## 1. What exists today

- **The Trunk** is a skeleton: `Destination.trunk` has its name, *"Discover a Story"* and its glyph, and is the one destination
  with `isBuilt == false` (`Inkwyn/App/KeepModel.swift:31`). The menu lists it; `neighbour()` skips it; `KeepView.swift:39`
  shows `SkeletonSurface`. Linux: `LandingWindow.cpp:56`, `:126`. Two tests assert it is unbuilt (`ScriviInteropTests.swift:9708`).
- **The Shelf** exists, the Trunk's dormancy does not. `KeepStore` keeps `shelvedAt` per work and an ordered `shelf[]`
  (`ScriviCore/src/keep/KeepStore.hpp:24–43`). **Nothing is "set aside"**, and a Hall edition cannot be withdrawn: editions never
  change once made, and `scrivi_hall_apply` only arranges and groups them.
- **Search:** there is **no word index and no search over manuscript text in the core**.
  - Find/Replace runs in each platform over the open manuscript (`ManuscriptFind.swift`, Linux `FindBar.cpp`): Contains, Starts
    With, Whole Word, Ignore Case. No quotes, wildcards or Boolean.
  - `scrivi_extract_searchable_text` / `_scenes` feed Spotlight one record per project, scene and object — the current text only.
  - `scrivi_hall_find` and `scrivi_arcade_find` match titles and metadata, every word, ignoring case and accents.
- **History:** every event carries `eventID, parentID, timestamp, sessionID, sceneID, kind, archived, reason`
  (`scrivi_history_walk`); `scrivi_history_text_at(eventID, sceneID?)` gives the text as of any event. **A branch has no ID of its
  own** — it is named by its root event — and positions are scene-local UTF-8 offsets inside the core. Walk and text-at are bound in
  Swift and Linux but called only by tests.
- **History for other documents:** `EventNode` is built around scenes and text diffs (`HistoryService.hpp:59–110`), but the tree,
  branching, sessions and archive are generic, and `Structural` events carry an opaque JSON payload.
- **Ground:** `KeepGround` builds circles and their variants (segmented, arc, orbit, radial…) as a string `kind`
  (`ScriviCore/src/keep/KeepGround.hpp`); every renderer switches on it (`KeepGround.swift:84`, Linux `KeepGround.cpp`). **No polygon.**
  The Weave is separate (`KeepWeave`), so leaving it out is easy.
- **Folios:** `FolioConstruction` computes form, notches, the seeded pixel frontier and volumes from a work's state
  (`scrivi_folio_construction`), drawn by `KeepView.swift:671` and Linux `KeepSurface.cpp`.
- **Reading:** the Hall's paged reader (`ReaderPager`, `HallView.swift:1235`; Linux `HallReader.cpp`) reads Markdown text in the
  manuscript's typography. The Arcade Reader adds Reading/Reference modes and a saved place (`scrivi_arcade_set_reading`). **Nothing
  reads a work at a past revision.**
- **Creating a work from text:** `scrivi_import_manuscript` with `newProject` builds a project from Markdown in order (`#` a chapter,
  `* * *` a scene) and takes `sceneMeta` seeds — from a file path.
- **World objects:** linked to scenes only by explicit edges (`scrivi_list_edges_for`, `scrivi_load_scene_inspector`). No mention
  detection, and no single call for everything a project references.
- **App-level Worlds:** the Bibliography World and the Arcade World are found or created under `<appSupportRoot>` on first use and
  opened without a project — the pattern for a Trunk World.

## 2. Requirement by requirement

✅ exists · 🟡 partly · ❌ missing. "Core" = ScriviCore + `scrivi_*` (R1); "App" = Swift now, Qt after (R4).

| Requirement (spec ref) | Today | Gap → what it needs |
|---|---|---|
| The fourth destination, Discover a Story (T01, Interaction §5) | 🟡 skeleton | App: the surface; `isBuilt` true. |
| Set Aside… a whole work: dormant, retrieved with identity, art, construction, target, History, World links (T01, AC-T01) | 🟡 the Shelf | Core: a dormant disposition in `keep.json`; Resume Production. **Q2.** |
| Hall work set aside: retain or withdraw its edition presentation, history kept (T01.2) | ❌ | Core: a reversible presentation flag on the Hall entry, never the edition. **Q2.** |
| Set Aside a passage (removed via History) / Send a Copy (source unchanged) / retain a discovery, each a persistent entry with provenance (T01–T02, AC-T02) | ❌ | Core: a Trunk World with entries. **Q3.** |
| Full-text index: current, deleted, superseded, inactive-branch text of every accessible work; derived, rebuildable, incremental, unavailable sources explicit (T05, AC-T05, AC-T09) | ❌ (EP-062 gives the reads) | Core: the index. **Q4, Q5.** |
| The grammar: terms, quoted phrases with punctuation, `?`, `*`, AND/OR/NOT, grouping, escapes, clear errors; optional morphology (T05.1, AC-T06–T08) | ❌ | Core: a parser and matcher, no regex. **Q6, Q7.** O-08. |
| Results: parent objects with occurrences; inherited text consolidated, independent text kept apart; provenance work/revision/branch/span (T05.2, T11.3, AC-T03, AC-T10) | ❌ (no branch ID, offsets internal) | Core: occurrence identity and a citable location. **Q5.** O-09. |
| Scriptorium: unbounded, pan/zoom, auto-gathered results, nonmatches recede, semantic zoom (T03.3–T04, T14, AC-T04, AC-T25) | ❌ | App: the surface and camera (TU-27). **Q12.** |
| Discovery: relational (World identity) / lexical / chance weights; Chronological, Literary Origin, Recompose…; World criteria with a query (T06, AC-T11, AC-T12) | 🟡 edges exist | Core: per-work World references from edges; the weighting. **Q8.** |
| Polygonal Ground, viewport-fixed, no Weave (T07, TU-24) | 🟡 circles only | Core + App: a polygon family in `KeepGround`. **Q12.** O-02 (seed). |
| Palimpsest: read a whole work at a revision and branch, navigate, compare, sessions, no editing (T12–T13, AC-T13–T14, AC-T20) | 🟡 a reader, no revisions | Core: the work at an event, in manuscript order; App: the reader. **Q9.** |
| Mosaics: many, persistent, free layout, notes, links, sequence apart from layout (T08–T10, AC-T15, AC-T17, AC-T21) | ❌ | Core: a Mosaic object. **Q10.** |
| Mosaic full branching History; Historical and Following references (T10.2–T10.3, AC-T18–T19) | 🟡 generic tree, scene-shaped | Core: Mosaic History on the engine. **Q10, Q11.** O-10. |
| World objects as Mosaic constituents, if performance allows (C-02, AC-T16) | ❌ | **Q13.** |
| Begin a Story from a Mosaic: ordered text, provenance, World links, Mosaic unchanged (T09.5, AC-T22, AC-T24) | 🟡 the import builds a project | Core: create from a sequence with provenance. **Q14.** O-11. |
| The creation ceremony to the Keep; reduced motion; no phantom Folio (T15, AC-T23–T24, TU-29) | 🟡 Folios drawn | App. **Q14.** |
| Menu: Recompose…, Organization, Discover Related Material…, Find…, Undo/Redo, Settings ▸ Trunk (T08, Interaction §5) | ❌ | App; placement O-15. |

## 3. Questions for the Trunk Epic — ✅ Q1–Q16 as recommended (user, 2026-12-17: *"As recommended"*) → [EP-065](Epics/Epic-backlog.md)

- **Q1 — One Epic or several.** The Trunk is five roadmap stages and 25 ACs, more than the Arcade's three and sixteen.
  *Recommend:* **one Epic, built stage by stage**, its Sprints each ending in something the writer can use: the corpus and
  search (11), the Scriptorium (12), the Palimpsest (13), Mosaics (14), Begin a Story (15). Alternative: two Epics — discovery
  (11–13) and Mosaics (14–15) — so TestFlight ([SP-228]) is not held by the Mosaic work. *That alternative changes what SP-228
  waits for, which is yours to rule.*
- **Q2 — Whole works set aside.** *Recommend:* a third place for a work in `keep.json` beside the surface and the Shelf: **in the
  Trunk**, with `setAsideAt`. Nothing about the work is copied or changed: its package, History, artwork and construction stay as
  they are, and its Folio is drawn from them in the Trunk. **Resume Production** returns it to the Keep's surface. For a told work,
  Set Aside… asks once: keep its edition in the Hall, or withdraw it — a reversible `withdrawn` flag on the Hall's entry; the
  edition itself never changes.
- **Q3 — Where partial entries live.** *Recommend:* a **Trunk World**, `<appSupportRoot>/Trunk.inkwynworld`, found or created on
  first use as the Arcade's is, with two Trunk-only kinds:
  - `trunkEntry` — a passage set aside, sent as a copy, or a retained discovery: its text, its provenance (work, event, scene,
    span, when) and how it came;
  - `mosaic` — Q10.

  Set Aside of a passage = an ordinary edit in the Manuscript (so the History records the removal) **plus** an entry; Send a Copy =
  the entry only. Retaining a discovery records the provenance, not a second copy of the history. The derived-list rule holds:
  `objectKindIsTrunkOnly`, read from `scrivi_list_object_kinds`, never restated.
- **Q4 — Where the index lives and what it covers.** *Recommend:*
  - **per work**, in its package's `.scrivi-cache/` (derived, never archived, rebuilt if missing), plus one for the Trunk World;
  - built in the core from the walk and text-at; brought up to date after each save, after compaction, and when a work is set aside;
    a full rebuild equals the incremental one (AC-T05);
  - **coverage:** every work in the Keep (surface, Shelf and Trunk) and the Hall's sources; a work that cannot be reached is
    listed as unavailable, never silently missing;
  - **no library**: an inverted index of words with positions, in our own format behind the `Json`-style wrapper.
- **Q5 — What one result is (O-09).** *Recommend:* a **passage is identified by where it was written**: the event that inserted it,
  its scene and its span. Text inherited unchanged through later events is the same passage — one result, with each event it
  survives in as its occurrences — and identical words written separately are separate results (AC-T10). A branch is named by its
  root event (there is no branch ID today, and none is needed). A location the writer can cite is work › chapter › scene ›
  position at that event, computed from the event. ⚠️ This needs the core to track an insertion's span through later edits; a
  spike in S1 decides it, and the fallback is to consolidate by scene and matched text.
- **Q6 — The grammar (O-08).** *Recommend:*
  - **Case:** ignored by default, a Match Case setting; **quoted phrases follow the same setting**.
  - **Unicode:** NFC-normalised for matching, never for display; a word is a run of letters and digits, keeping inner `'` `’` and
    `-` (`don't`, `well-being`).
  - **Whitespace:** any run of spaces matches any run inside a quoted phrase; line breaks too.
  - **Operators:** `AND`, `OR`, `NOT` in capitals; precedence NOT > AND > OR; adjacent terms mean AND; parentheses group.
  - **Quotes and escapes:** inside quotes, `?` and `*` are literal and `\"` is a quote; outside, `\?`, `\*`, `\\`. Straight and
    curly quotes are not made equal unless a setting says so.
  - **Malformed queries:** an error naming the position and what was expected — never a guess.
  - **Scope of AND:** the same scene at the same event.
- **Q7 — Morphology.** *Recommend:* **off, and not built in this Epic** — the spec makes it optional, and wildcards cover most of
  what it gives. It can come later as a setting.
- **Q8 — Discovery's three influences.** *Recommend:* **relational** = World objects shared through scene edges (identity, never
  names); **lexical** = shared index words, weighted by rarity; **chance** = a seed, changed by Recompose…. Three weights in
  Settings ▸ Trunk. All of it presentation: nothing written, no History.
- **Q9 — The Palimpsest.** *Recommend:* a core read that returns **a whole work at an event**, scenes in manuscript order with
  chapter headings, from text-at; the app shows it in the Hall's paged reader with the manuscript's typography. Branches are other
  events, chosen from the walk; comparison reuses the History comparison. Sessions (work, event, position) are device-local, as
  the Arcade's reading positions are. No editing control at all.
- **Q10 — Mosaics and their History.** *Recommend:* each Mosaic is one `mosaic` object in the Trunk World (constituents, layout,
  links, notes, sequence) with its **own History tree on the existing engine**, its whole state as a JSON "scene" so each edit is
  a text diff. Branching, restore and archive then come with it. Viewport, selection and motion are never recorded.
- **Q11 — Following references (O-10).** *Recommend:* **Historical** pins the passage at its event (the default). **Following**
  re-reads the passage at the work's newest event when the Mosaic opens; if it changed, the tile says *"newer revision"* and
  offers Review and Adopt, which is a Mosaic edit. If the scene is gone or the passage cannot be found, it says so and keeps the
  pinned text.
- **Q12 — The Scriptorium surface and Ground.** *Recommend:* a polygon family (chamfered rectangles, triangles, pentagons) added
  to `KeepGround` as new kinds, drawn by the same renderers, fixed to the viewport, no Weave; the seed from the Trunk World's ID
  (O-02). The camera, semantic zoom and Fit All / Focus Selection / Actual Size per TU-27.
- **Q13 — World objects in Mosaics (C-02).** *Recommend:* **references only** in this Epic — a tile with the object's name and
  kind, details read when opened, no relationship expansion — and a profiling task with a representative World before anything
  richer.
- **Q14 — Begin a Story (O-11).** *Recommend:* the sequenced text only, in order, each tile **one scene** in a single chapter (the
  writer restructures in the Manuscript); a repeated span is placed twice; unsequenced material stays in the Mosaic; the title comes
  from the existing new-work flow. The core builds the project with `import_manuscript`'s path, records each scene's provenance, and
  carries edges to World objects without copying them. The Folio appears only after the project is committed; a failure leaves
  nothing behind.
- **Q15 — Undo in the Trunk.** *Recommend:* Set Aside, Send a Copy, Retain, Resume and Mosaic edits are undoable; search,
  Recompose…, scrolling and zoom are not.
- **Q16 — Live passes and Linux.** *Recommend:* each Sprint's live pass on the Mac, iPad and iPhone on a **copy** of the Dumas test
  history (I-0150); the Linux Trunk is its own Epic after this one (R4).

## 4. Proposed shape (for the Epic, after the rulings)

1. **S1 — the corpus (core):** Set Aside / Send a Copy / Resume (Q2, Q3); the Trunk World; the passage identity spike (Q5).
2. **S2 — the index and the grammar (core):** Q4, Q6; AC-T05–T10 against fixtures, the Dumas history among them.
3. **S3 — the Scriptorium:** the surface, the polygon Ground, gathering results, occurrences, the camera; Set Aside… and Send a
   Copy… in the Manuscript; Resume Production (Q12).
4. **S4 — Discovery:** the three influences, World criteria, Organization, Recompose… (Q8).
5. **S5 — the Palimpsest:** the work at an event, branches, comparison, sessions (Q9).
6. **S6 — Mosaics:** objects, layout, notes, links, sequence, History (Q10, Q15).
7. **S7 — references and World tiles:** Historical and Following (Q11); C-02's references and profiling (Q13).
8. **S8 — Begin a Story and its ceremony** (Q14).

Each Sprint ends with a live pass; the Linux port follows as its own Epic (R4).

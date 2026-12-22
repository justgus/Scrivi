---
sprint: SP-297
epic: EP-065
status: Closed
platform: Apple + ScriviCore
created: 2026-12-19
---

# SP-297 — `[Apple]` [EP-065] S4: Discovery — the three influences, World criteria, Organization, Recompose…

**Status:** ✅ **CLOSED** 2026-12-21 (user, 2026-12-20: *"Accept, close on green"*); CI green at `06c32e9e`: Scrivi Apple CI (run 50806912055), Scrivi Linux App CI (run 50806911890), ScriviCore CI (run 50806911827 — its macos-latest job was cancelled with no steps run, a runner fault, and passed on rerun). Activated 2026-12-20 (user, 2026-12-20: *"Activate and implement"*) — Q1–Q11 ✅ ruled as recommended (user, 2026-12-20: *"As recommended"*) (Q4 = (a), the order); created 2026-12-19 (user, 2026-12-19: *"Plan S4"*).

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · TR6 · AC-T11, AC-T12 · Epic rulings Q8, Q15, Q16.
**Tasks:** [T-0911] each work's discovery profile and the scene filter · [T-0912] the Discovery arrangement · [T-0913]
Organization, Recompose… and the weights · [T-0914] World criteria and Discover Related Material….

## Goal

At rest, the Scriptorium is no longer a list by date. Its default organization is **Discovery**: what rests in the Trunk is laid
out so that things that belong together sit together — because they share characters, places, timelines or other World objects
(by identity, never by name), because they share unusual words, and partly by chance. Recompose… deals the surface again. She
can switch to Chronological or Literary Origin. She can pick World objects as criteria, alone or with a query, and ask for
material related to what she has selected. None of it writes anything: it is presentation only.

**Not yet:** the Palimpsest an occurrence opens into (S5), Mosaics (S6–S7), Begin a Story (S8), the Linux Trunk (its own Epic, R4).

## What reading the code found (2026-12-19, `main` at `d69a926b`)

1. **The resting surface is ordered by date only.** `TrunkModel.resting` sorts set-aside works and entries newest admission first
   (`Inkwyn/App/TrunkModel.swift:123`), and `TrunkModel.pack` lays them in rows at `rowWidth` 1600
   (`TrunkModel.swift:142`). That is S3's interim Q3; S4 replaces it as the default.
2. **The relational evidence exists, but no endpoint gathers it per work.** Scenes are tied to World objects by edges
   (`objects/relationships.jsonl`): the Dumas history has **7,041 scene edges** of its 7,414 (`appears-in` 5,204, `located-at`
   1,245, `set-in` 592, …). The only read is `scrivi_list_edges_for(project, endpoint)` (`scrivi.h:357`), one endpoint at a time —
   1,158 calls for one work. A new additive read is needed.
3. **The lexical evidence exists in each work's index.** `WordIndex` holds the work's words and where they occur
   (`ScriviCore/src/trunk/WordIndex.hpp:30`); [SP-296]'s Q1(b) already keeps each searched work's word list in memory
   (`couldMatch`, `trunk/Search.hpp:48`). Entries carry their own text (`trunk_list`).
4. **An entry's World objects are its source scene's.** An entry's provenance names `projectID` and `sceneID` (`scrivi.h:1042`), so
   its relational evidence is read from its source work — which may be in the Keep, not the Trunk. Only the app can reach a work
   (security-scoped bookmarks; [SP-295] finding 3).
5. **A search cannot be narrowed to scenes today.** `trunk_search_work`'s request has `goneOnly` ([SP-296]) but no scene filter, so
   "this character AND this query" (AC-T12) has nowhere to intersect.
6. **Nothing of Discovery is in the app**: no Organization, no Recompose…, no criteria, no Discover Related Material…; Settings ▸
   Trunk has Ground controls only (`TrunkView.swift`).

## Questions — ✅ Q1–Q11 as recommended (user, 2026-12-20: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Relational evidence** (finding 2, spec §6.3: "shared object identity is stronger evidence than identical names"). | Two objects on the surface are related through the **World objects their scenes are tied to by edges**, compared by **object ID only** — two characters both named "John" in different Worlds are unrelated. A work's set is every object any of its scenes has an edge to; an entry's set is its source scene's. Every relation type counts (appears-in, located-at, set-in, …); object-to-object edges (sibling-of) are **not** followed (bounded, AC-T16's spirit). Each shared object counts by its **rarity** across the surface (an object everything shares says little). Every World-scoped kind, derived from `kAllStorableKinds` — never a list. |
| **Q2** | **Lexical evidence** (finding 3). | Shared **words weighted by rarity** (tf-idf, cosine): a work's words from its **index** (its whole history, as search sees it), its ~300 most distinctive kept; an entry's from its text, through the Trunk's own tokenizer and folding. Words in nearly everything weigh nothing, so no stop-word list. |
| **Q3** | **Chance** (Epic Q8). | A **seed**, kept per device; **Recompose…** draws a new one. Chance adds a seeded random affinity to each pair and chooses where the arrangement starts. The same seed and the same Trunk give the same surface. |
| **Q4** | **The arrangement — how affinity becomes places.** | **(a)** The core returns an **order**: a chain that starts at a seeded object and always steps to the most related one left; the app packs it into rows as S3 does, so neighbours are related. Smallest change; a relation can break across a row's end. **Alternative (b):** the core places objects in **2-D** (a deterministic force layout with their actual sizes and no overlap), so related material clusters in every direction, mind-map-like. More code and more to tune; recommended only if (a) reads as a list in the live pass. |
| **Q5** | **Organization** (spec §6.3, Interaction §5). | Three modes: **Discovery** (default), **Chronological** (by admission, newest first — S3's order), **Literary Origin** (grouped by the manuscript each came from: the work's Folio, if set aside, then its entries oldest first; groups by title). In the **View** menu on the Mac and iPad keyboard, and a menu by the search field on iPhone and iPad. A query supersedes the mode while it is active (spec); clearing returns to it. Recompose… is enabled in Discovery only. |
| **Q6** | **World criteria** (AC-T12). | A **Criteria** control beside the search field lists the World objects the surface's objects reference (grouped by kind, with their World), searchable. **Alone**, criteria narrow the surface to the objects tied to every chosen World object (AND). **With a query**, the search runs as today across every work, **restricted to the scenes tied to the chosen objects** — a new `scenes` request option (finding 5), filtered before `total` and paging like `goneOnly`. Criteria show as removable tokens; Clear removes them with the query. |
| **Q7** | **Discover Related Material…** (spec: "focuses known associations"). | On a Folio's or an entry's menu: the surface shows **only the objects sharing World objects with it**, most related first, the chosen one first, with a banner naming it; Clear returns. **Trunk objects only** — reaching into Keep works' deleted text is what a query (with criteria) is for. Alternative: include those works' passages in scenes tied to its objects. |
| **Q8** | **Where profiles come from and what they cost** (finding 4). | A new endpoint `scrivi_trunk_work_profile(projectRoot)` → its World objects (ID, kind, name, World) with the scenes tied to each, and its distinctive words with counts — read in one pass over the edge store and the index's word table. The app asks once per work it needs (set-aside works, and the source works of entries), **one at a time off the main thread**, keeps the answer for the launch, and asks again when the work's files change (the check [SP-296]'s skip uses). Not stored on disk. A work it cannot reach places its objects by words and chance only, and says so. Measured on Dumas as it lands. |
| **Q9** | **The weights** (Epic Q8). | Three sliders in **Settings ▸ Trunk**: Relationships, Words, Chance, 0–100, defaults **50 / 30 / 20**, in Restore Trunk Defaults. Changing one rearranges at once (animated; cross-fade under Reduce Motion). All three at 0 falls back to Chronological. |
| **Q10** | **Persistence and undo** (spec S05, Epic Q15). | The mode, the seed, the criteria and the related-to object persist **per device** with the query and camera, and come back on return and relaunch. None of them is undoable: presentation, no History, nothing written. |
| **Q11** | **Tests and the live pass** (Epic Q16, AC-T11). | Core tests: the profile (objects by ID, scenes, words; an object-to-object edge not followed); the arrangement (deterministic per seed, a new seed changes it, a shared character outranks a shared name, a work sharing nothing still placed, weights at 0); the scene filter. Swift interop tests for the bindings and the modes. Live pass on the **Mac, iPad and iPhone** on **copies** of dumas-prose-timelines-history (I-0150) — two works sharing its Worlds, set aside, with entries from each. |

## Endpoints (additive, R1)

- `scrivi_trunk_work_profile(projectRootPath)` — Q8.
- `scrivi_trunk_discover(inputJSON)` — pure, no I/O: `{objects:[{id, size, objects:[objectID…], words:{word:count}? | text?}],
  weights:{relational, lexical, chance}, seed}` → `{order:[id…]}` (Q4a) or positions (Q4b).
- `scrivi_trunk_search_work`: request option `scenes?:[sceneID…]` — Q6.

## Acceptance criteria

- [x] **AC1 — Discovery by default (Q1–Q4, AC-T11).** With no query, the surface is arranged by relational, lexical and chance
      affinity; objects sharing a World object sit nearer than objects sharing only a name; the same seed gives the same surface.
- [x] **AC2 — Organization and Recompose… (Q5).** Discovery, Chronological and Literary Origin, from the View menu and on iOS;
      Recompose… changes the arrangement and nothing else; a query supersedes the mode and clearing returns to it.
- [x] **AC3 — World criteria (Q6, AC-T12).** Criteria alone narrow the surface; with a quoted query they give the intersection —
      only passages in scenes tied to the chosen objects; criteria and query restored on return.
- [x] **AC4 — Discover Related Material… (Q7).** Shows what shares World objects with the chosen object, most related first.
- [x] **AC5 — Weights (Q9).** Settings ▸ Trunk's three weights rearrange the surface at once; Restore Trunk Defaults resets them.
- [x] **AC6 — Presentation only (Q10).** No work, entry or World changes; no History event; nothing undoable is added.
- [x] **AC7 — Tests and passes (Q11).** Core and interop tests pass; the live pass on the Mac, iPad and iPhone; CI green.

## Build order

1. T-0911 — the profile endpoint and the `scenes` filter, with their tests; measured on Dumas.
2. T-0912 — `scrivi_trunk_discover`, with its tests.
3. T-0913 — bindings, profiles in the app, Organization, Recompose…, the weights.
4. T-0914 — World criteria and Discover Related Material….
5. Live pass.

## Implemented — 2026-12-20 (🟠 Not Verified)

**Core** (`ScriviCore/`):
- **T-0911** `scrivi_trunk_work_profile` (`scrivi_c_api.cpp:10493`): every edge with a scene at one end and a World object at the
  other, resolved by ID once each (`EndpointResolver`, a binding cache); world-scoped kinds only (`objectKindIsWorldScoped`, no
  list); object-to-object edges skipped (Q1). A pending object (its World away) is kept, with its cached name. Words: each
  folded word's hits in the work's index, the 1,000 most used. Kept per work in memory, by its history files and its edge
  log, so asking again is cheap (Q8). The `scenes` option on `trunk_search_work` (`trunk/Search.cpp`, before `total` and
  paging, as `goneOnly`) and on `trunk_search_entries` (an entry's source scene) (Q6).
- **T-0912** `trunk/Discover.hpp/.cpp`, `scrivi_trunk_discover` — pure: World objects and words each weighted by rarity
  (smoothed idf), compared by cosine, **scaled to [0, 1] across the pairs** (so what everything shares moves nothing); chance
  per pair from the seed (`keep/Seed.hpp`, integers only); the chain from a seeded start to the most related object left (Q4a).
  `criteria` (every one) and `related` (it first, then what shares a World object, most related first). All weights 0: the
  order given.
- Tests (`TrunkSearchTests.cpp`, `[SP-297]`): the profile (John by ID, not his namesake or his sister; words counted; asked
  again, the same; a new edge seen); the scenes filter (one scene; none); Discovery (a shared character beats a namesake for
  four seeds; shared words pair two passages for three seeds; the same seed the same order, another seed another; weights 0;
  criteria; related; refused input). Core **1061/1061**; the Trunk's 19 also on the Linux VM (GCC, **no warnings**).

**Apple** (`Inkwyn/`; no new files):
- **T-0913** bindings `trunkWorkProfile`, `trunkDiscover`, `TrunkQuery.scenes` (visionOS stubs matched). `TrunkModel`:
  profiles of the set-aside works and the works entries came from, one at a time off the main thread, asked whenever the Trunk
  is shown or what rests changes (`loadProfiles`, `TrunkModel.swift:156`); an entry's World objects are its source scene's
  (`worldObjects(of:)`); `arrange()` asks the core with the chronological order as input. **Organization** — Discovery (default),
  Chronological, Literary Origin (`resting`, `TrunkModel.swift:231`) — and **Recompose…** in the View menu
  (`ScriviApp.swift:510`) and, on iPhone and iPad, a menu by the field (`TrunkOrganizationCommands`). Settings ▸ Trunk ▸
  Discovery: Relationships / Words / Chance, 50 / 30 / 20, in Restore Trunk Defaults (Q9). Mode, seed, criteria and the
  related object persist per device (Q10).
- **T-0914** the **World Criteria** button beside the field: a popover listing what the surface references, by kind, with a
  find field; chosen ones show as tokens under the field (`TrunkCriteriaPicker`). Alone they narrow the surface; with a query
  each work is searched only in its scenes tied to every criterion, a work with none passed by, a work whose objects cannot
  be read named rather than searched unnarrowed. **Discover Related Material…** on a Folio's and an entry's menu, with a
  "Related to …" banner and Show All. Clear removes the query, the criteria and the related view.
- Tests (`KeepShellTests`): `trunkDiscoverBinding`; `trunkDiscovery` — a profile by ID, an entry's objects, Literary Origin,
  criteria alone and with two queries (one inside John's scenes, one outside), Clear, related, Recompose…, weights 0 =
  Chronological, **keep.json and the Trunk World unchanged throughout**, the choices back on a new model. **Mac 488/488**,
  **iOS 41/41**; `InkwynApp-visionOS` builds; the Mac, iOS and visionOS builds show **no warnings**. Lint scripts all clean.

**Measured** (Release, a copy of dumas-prose-timelines-history; its Worlds away, so all 100 objects pending, named from the
cache): the profile **425–520 ms** the first time (its index already built), **2 ms** asked again; 100 World objects
(63 characters, 20 locations, 17 buildings), d'Artagnan in 583 scenes; 1,000 words. `trunk_discover` on 200 objects **19 ms**.

**Live pass — ✅ steps 1–7 pass on the Mac, iPad and iPhone** (user, 2026-12-20: *"Live Pass Steps 1-7 all pass"*). ⚠️ Not yet committed, so CI has not run on it; close waits for CI green and your word.

**Done otherwise — ✅ accepted as built (user, 2026-12-20: *"Accept, close on green"*):**
1. **Q2 said ~300 "most distinctive" words per work; the profile gives the 1,000 most used.** Distinctiveness needs every object
   on the surface, which only `trunk_discover` sees — it weighs rarity there and scales away what everything shares.
2. **Q8's "asks again when the work's files change"** is done in the core: the app asks every time; an unchanged work answers
   from memory. ⚠️ A World object **renamed in its World** keeps its old name in the criteria list until the work itself
   changes (code `shortcut:`).
3. **Recompose… opens nothing** — it is the spec's name; it deals again at once. Disabled outside Discovery, while a query is
   active, and in the related view.
4. **The related view shows only the chosen object** when it shares no World object with anything.

**The live pass** — on the Mac, iPad and iPhone, with **one copy** of dumas-prose-timelines-history (I-0150) and **one other
work** in the Keep (any test work; it needs no World). ⚠️ *Revised 2026-12-20 (user: "It will only let me have one!"): the Keep
knows a work by the `projectID` in its package, so a Finder copy is the same work; the plan's "two copies" could not be set
up.* First, from the Dumas Manuscript, **Send a Copy** to the Trunk of four or five passages — two or three from scenes with
d'Artagnan, the others from scenes without him (Athos, Monte-Cristo); from the other work, two passages. Then **Set Aside…**
the Dumas work.
1. The Trunk opens in **Discovery** (View ▸ Discovery checked; on iPhone and iPad the grid menu by the field): passages that
   share characters or places sit side by side. **Recompose…** deals it again and changes nothing else; leaving and returning
   keeps the arrangement.
2. **Chronological**: newest admission first. **Literary Origin**: the Dumas Folio, then its passages; then the other work's
   passages.
   Recompose… is disabled outside Discovery.
3. Settings ▸ Trunk ▸ Discovery: Chance at 100 and the others at 0 rearranges at once; all three at 0 arranges by date;
   **Restore Trunk Defaults** puts back 50 / 30 / 20.
4. **World Criteria** (the people button by the field): the characters, locations and buildings the Trunk's objects are tied
   to, found by typing. Choose d'Artagnan: only what is tied to him stays; add a second: fewer; remove a token: back.
5. With d'Artagnan chosen, search a word in one of his passages and in one of the others: only the one in a scene tied to him
   is found. **Clear** removes the query and the criteria.
6. On a Folio or a passage, **Discover Related Material…**: it first, then what shares World objects with it, and the banner;
   **Show All** returns.
7. Quit and relaunch: the organization and the criteria come back. Edit ▸ Undo offers none of this (presentation only).

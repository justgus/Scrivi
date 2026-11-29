---
sprint: SP-245
epic: EP-061
status: Closed
platform: ScriviCore
created: 2026-11-29
---

# SP-245 — `[ScriviCore]` [EP-061] S1: the Keep's core

**Status:** ✅ **CLOSED** 2026-11-29 (user, 2026-11-29: *"If CI passes, close the Sprint"*) — AC1–AC6 met; CI ✅ on `45a8de8`. Activated 2026-11-29 (user: *"Q1-Q9 as recommended, implement SP-245"*). Created 2026-11-29 (user: *"Activate EP-061.  Plan S1"*).
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../Epics/Epic-EP-061.md) — S1 of 6. Feeds AC2–AC5, AC8, AC9; closes none alone
(each AC needs its surface, S2–S4).
**Carries:** [T-0707] the Keep store · [T-0708] the project summary · [T-0709] form, bar and suggestion · [T-0710] the Folio
construction function · [T-0711] Organize.
**Design:** Revision 0.4 §3 (K01–K24), Tunables §1, Decision Register O-01/O-03; the inventory
[`../Scrivi_Keep_Integration_Inventory_v0_1.md`](../Scrivi_Keep_Integration_Inventory_v0_1.md) (R1–R5, Q1–Q8).
**Size:** L — five additive endpoints and one schema, all core, all boundary-tested. **No UI** (S2 builds the first).

---

## What reading the code found (2026-11-29)

- **App-support state already has a home:** `scrivi_get_pen_names(appSupportRoot)` keeps `<appSupportRoot>/pen-names.json`
  (`scrivi.h:735`). The Keep store follows it: `<appSupportRoot>/keep.json` (R3: device-local; Q2: the core owns it).
- **Word counts live per scene** (`SceneMetaJson.hpp:47`) and are written in **nine places**: `SceneWriter.cpp:73,92`,
  `RangeOperations.cpp:134,154,794`, `SceneCreator.cpp:143`, `ChapterCreator.cpp:122`, `ProjectCreator.cpp:194`,
  `RepairHandlers.cpp:439` — plus deletions and merges that drop scenes. ⚠️ **A running total kept in step with all of them would
  drift.** So the total is a DERIVED cache (Q3), not a second source of truth.
- **No project word total, no summary for a closed project:** `scrivi_get_project_metrics` needs an open project and counts no
  words. Opening the largest test project costs ~14,000 file reads (SP-244, I-0323's investigation).
- **Stable identity:** `projectID` (UUIDv7) seeds the construction (K21.10, "seeded by stable work identity"); `util/Hash` exists.
- ⚠️ **The Folio studies are lost.** The Source Register (`Inkwyn_Revision_0.4/sources/Source_and_Study_Register.md:45`) lists the
  notch, frontier, envelope, volume and pixel-dimension studies as *"Original source missing."* The spec gives the counts (2/1/0)
  and aspect ratios, but **not where a notch sits or its shape** → Q6.

## Questions to rule

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The Keep store's shape.** | `<appSupportRoot>/keep.json`, schema `scrivi.keep.v1`: per work `{projectID, lastPath, x, y, z, scale}` or `{…, shelf: slot}`; plus `shelfSide`. Positions in **logical Keep units** (a fixed reference surface the app maps to its window), so an arrangement survives a resize (K01). `lastPath` is a hint; Apple still resolves through its bookmark. Two endpoints: `scrivi_keep_get(appSupportRoot)` and `scrivi_keep_apply(appSupportRoot, opJSON)`, where an op is admit / remove / move / scale / restack / shelve / unshelve / reorder-shelf / arrange (many moves) / set-shelf-side. |
| **Q2** | **Spatial undo (AC9).** | `scrivi_keep_apply` returns the new state **and the inverse op**; the app keeps the undo stack (Apple's `UndoManager`, Qt's later) — the pattern T-0356 uses for structural undo. One gesture = one op = one inverse. Not persisted across launches (the spec asks for none). |
| **Q3** | **The word total for a closed project.** | A derived cache `.scrivi-cache/summary.json` `{wordCount, sceneCount, chapterCount, modifiedAt}` written by the OPEN project after its scene writes (through the EP-052 write queue, coalesced) and at close. The summary endpoint reads `project.json`, the personas and that cache: **a fixed number of reads**, guarded by a read-count test. No cache (an old project) → it sums the scene sidecars once and says `wordCountSource: "scan"`; it writes nothing. |
| **Q4** | **The summary's contents.** | `scrivi_get_project_summary(projectRootPath)` → `{projectID, title, penNames (ordered authors' personas), wordCount, wordCountSource, sceneCount, chapterCount, createdAt, modifiedAt, form, bar, suggestion}`. Read-only; never opens the project or its history. |
| **Q5** | **Form for a project that has none.** | Existing projects read as **Novel** until the writer changes it; Begin a Story (S2) asks, defaulting to Novel. The bar defaults by form (5k / 30k / 50k) unless set. |
| **Q6** | **Where the notches are, and their shape** (the lost studies). | **Cut into the TOP edge**, so the irregular growth frontier stays the bottom edge (K21.2: "accreting lower frontier"); V-shaped, depth ⅛ of the Folio's width; the novella's one at the centre, the short story's two at ⅓ and ⅔. ⚠️ Your memory of the studies outranks this. |
| **Q7** | **The construction function (O-01).** | `scrivi_folio_construction({projectID, form, words, bar})` → `{volumes:[{envelope, outline, filledCells}], anticipatoryNotches}` on a **logical grid of 24 × 36 cells** at maturity (2:3). The envelope grows from 24 × 16 (3:2) to 24 × 36 as words go 0 → bar; cells fill in a seeded order biased top to bottom, so the lower edge is irregular and shrinking removes them in reverse. Pure — no I/O. |
| **Q8** | **Additional volumes: how many words each holds** (O-01; the spec says not to invent equal increments without approval). | **Each further volume holds one more bar** — the rule a writer can predict ("every 50,000 words, another volume"). Its anticipatory notch shows the next form (short → novella: 1; otherwise 0). Ruled now, or this Task builds the primary volume only and leaves volumes to S3. |
| **Q9** | **Organize (AC8).** | `scrivi_keep_organize({works:[{projectID, w, h}], order, group, spacing, surface})` → positions; rows packed from the works' actual sizes, with seeded small offsets so it reads as organic, not a grid; overflow overlaps rather than shrinks (K22.7). The app applies the result as ONE `arrange` op (one undo). Orders: None / Title / Last Modified / Created / Extent; groups: None / Form / Pen Name; spacing: Compact / Balanced / Spacious. |

## Acceptance criteria

- [x] **AC1** — [T-0707] `scrivi_keep_get` / `scrivi_keep_apply`: every op round-trips through `keep.json`; each returns its inverse,
      and applying the inverse restores the exact prior state (position, z, scale, slot); a bad op is refused and changes nothing.
- [x] **AC2** — [T-0708] `scrivi_get_project_summary` on a closed project returns Q4's fields; with the cache it costs a **fixed
      number of file reads, independent of scene count** (CountingFileSystem); without one it scans and writes nothing; the open
      project refreshes the cache after scene writes and at close.
- [x] **AC3** — [T-0709] form, bar and suggestion dismissal persist in `project.json` (additive fields) and travel with the
      project; suggestions at 17.5k (short → novella) and 50k (novella → novel); a dismissal holds until the form changes; never
      changes the form itself.
- [x] **AC4** — [T-0710] the construction function is deterministic (same inputs → same cells on every run and platform); growth
      then shrink to the same words gives the same state; notches 2/1/0 per Q6; envelopes 3:2 → 2:3; volumes per Q8.
- [x] **AC5** — [T-0711] Organize uses actual sizes, honours order / group / spacing, overlaps rather than shrinks when space runs
      out, and is deterministic for the same inputs.
- [x] **AC6** — Boundary tests through `scrivi_*` for every endpoint (never the facade alone); ctest green on the Mac and on
      `scrivi-vm`; the ABI-binding gap audit and the boundary check updated for the new endpoints; CI green.

## Progress log

- **2026-11-29** — planned. Q1–Q9 to rule.
- **2026-11-29** — 🟡 activated, Q1–Q9 as recommended (user, 2026-11-29: *"Q1-Q9 as recommended, implement SP-245"*). **Built** (all core, no UI):
  - six endpoints in `scrivi.h` — `scrivi_keep_get`, `scrivi_keep_apply`, `scrivi_get_project_summary`,
    `scrivi_set_project_literary`, `scrivi_folio_construction`, `scrivi_keep_organize` — over a new `src/keep/` module
    (`KeepStore`, `ProjectSummary`, `FolioConstruction`, `KeepOrganize`, `Seed.hpp`, `KeepTunables.hpp`);
  - the summary cache rides on the manuscript index (Q3): `ResolvedScene` / `SceneLocation` carry each scene's word count;
    the cache is written where an index enters the registry, patched by `scrivi_save_scene`, marked stale in
    `invalidateProjectIndex` and when a write takes the index. ⚠️ A scene a range operation inserts carries no count, so the
    index reports no totals and the cache goes stale until the next build — exact, never guessed.
  - **Tests:** `KeepCApiTests.cpp` `[keep]`, 16 cases. ctest **Mac 901/901**, **scrivi-vm 906/906** (Linux, GCC; its one
    warning is the old `ManuscriptExport.cpp:655` format-truncation, not this Sprint's). Mac app builds. Mutation checks in a
    scratch copy: saves skipping the cache → 3 failures; a dropped index left fresh → 3 failures.
  - ⚠️ **AC6, two notes.** The project-guard check runs in ctest (`AbiProjectGuards`, ✅). The ABI gap audit is NOT edited:
    it calls itself a dated snapshot to be regenerated, not maintained (§7). The six endpoints are **unbound on Apple until S2**
    and on Linux until the Linux Keep Epic. ⏳ CI on the push.
- **2026-11-29** — AC6 ✅: CI green on `45a8de8` — ScriviCore CI and Scrivi Linux App CI (both jobs). Apple CI did not run: no
  path under `Inkwyn/` changed (its path filter). All ACs met.
- **2026-11-29** — ✅ **CLOSED** (user, 2026-11-29: *"If CI passes, close the Sprint"*). T-0707–T-0711 stay 🟠 Implemented - Not
  Verified in `Task-unverified.md` (no user verification yet); the endpoints get their first surface in S2.

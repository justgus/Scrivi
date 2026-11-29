# The Keep — Integration Inventory (Revision 0.4, roadmap Stage 0)

**v0.1 — 2026-11-28 · DRAFT, read-only.** Changes no code and no contract. Checks the Keep requirements of
`docs/Inkwyn_Revision_0.4/` (the Experience Design Architecture, §3, §7; Interaction Specifications §2, §6) against the code
as it stands on `main` (`b91ef1f`), and lists what each gap needs. It is the input to the Keep Epic, not the Epic.

## 1. Rulings on Revision 0.4 (user, 2026-11-28)

| # | Question | Ruling |
|---|---|---|
| R1 | The spec's "no new backend contract" | **Existing contracts stay unchanged; new ADDITIVE `scrivi_*` endpoints and schema fields are allowed.** Backend logic stays in ScriviCore (CLAUDE.md). |
| R2 | Trunk discovery vs the history purge | **Discovery uses whatever history exists. The purge is to be revisited:** *"it may be valuable to be able to trace a project's history from its first word to its final edit."* → §5. |
| R3 | Where Keep state lives | **A Folio's form, bar and artwork travel IN the project; its position, scale, Z-order and Shelf slot stay on the device.** |
| R4 | Platforms | **Apple first; Linux adopts each Epic's shape after it.** |
| R5 | Scope before TestFlight | **The Keep is the launch panel. The Hall, the Arcade and the Trunk are SKELETONS** — reachable through the destination menu, not built out. |

## 2. What exists today

- **The landing** is a title and three buttons (Open Project…, New Project…, Import…) plus the load's progress bar —
  `Inkwyn/Views/LandingView.swift`; Linux `platforms/linux/src/LandingWindow.cpp` (its own window, no menu bar). **No project
  is listed anywhere** except macOS's own Recent Projects.
- **Projects the device knows:** Apple `ProjectBookmarkStore` (projectID → security-scoped bookmark, UserDefaults; macOS
  only, `:24`); Linux `RecentsStore` (`recents.json`, `{path, title, lastOpened}`, newest first). Neither has a position.
- **Project metadata** (`project.json`): `projectID`, `title`, `slug`, `createdAt`, `createdBy`, identities / personas (the pen
  name, EP-058). **No** form, genre, target, artwork or status.
- **Word count:** per scene, in each scene's sidecar (`SceneMetaJson.hpp:47`). There is **no project total** and no way to read
  one without opening the project — `scrivi_get_project_metrics` needs the project open and counts scenes, links and worlds,
  not words. Opening the largest test project costs ~14,000 file reads.
- **Assets:** `scrivi_import_asset` / `scrivi_list_assets` / `scrivi_remove_asset` store object images. Nothing is the
  project's own image.
- **Startup:** Apple `OpenSessionManifest` reopens the project windows that were open; Linux `session.ini` (EP-043).
- **Glyphs:** EP-060's Runic Whimsy set (`Inkwyn/Views/Glyph.swift`). **No destination glyphs** (the spec's D-06: provisional).
- **History:** a branching tree per project (EP-019) — see §5.

## 3. Requirement by requirement

✅ exists · 🟡 partly · ❌ missing. "Core" = ScriviCore + `scrivi_*` (R1); "App" = Swift now, Qt after (R4).

| Requirement (spec ref) | Today | Gap → what it needs |
|---|---|---|
| Four destinations, glyph menu, no strip (UX-03, S01–S03) | ❌ | App: a navigation shell around the landing. Hall / Arcade / Trunk as skeleton surfaces (R5). Provisional destination glyphs (D-06). |
| Begin a Story = create and admit (K24, Int §2) | 🟡 New Project… | App: route creation into Keep membership. Core unchanged (`scrivi_create_project`). |
| Add a Work = admit an existing work (UX-04) | 🟡 Open / Import | App: route open and the three imports into Keep membership; no disk scan. |
| Keep membership, position, Z, scale, Shelf slot (K01–K18, K22–K23; R3) | 🟡 bookmarks / recents list projects, no placement | Core: a device-local Keep store (file under the app-support folder the app names), so Apple and Linux share one implementation. **Question Q2.** |
| A Folio for a CLOSED project: title, pen name, word count, scenes/chapters, dates (K24) | ❌ | Core: a cheap project-summary endpoint. Needs a project word total kept current at save time, or the Keep costs a full open per Folio (the read-amplification class). **Question Q3.** |
| Literary form, the bar, suggestion dismissal (K21.1–K21.9; R3) | ❌ | Core: additive `project.json` fields + read/write endpoints. Defaults 5k/30k/50k, suggestions 17.5k/50k (Tunables §1). |
| Deterministic construction frontier, volumes, shredding (K21.10–K21.15) | ❌ | Core: a pure function of (projectID-derived seed, form, words, bar) → frontier and volume state, so Apple and Linux draw the same Folio. Open item O-01 must be settled first. |
| Artwork: Generated / Glyph / Cover, candidates, commit, artwork History (K24; R3) | 🟡 the asset store | Core: project artwork + its History in the package; a committed design must survive generator changes (store the rendered result, or the generator version). **Question Q4.** |
| Circular Ground + Weave, seeded by membership, ambient + responsive (K19–K20) | ❌ | Geometry generator + renderer. Crossing fidelity needs its own study (K20). **Question Q5.** |
| Spatial undo, separate from manuscript History (K23) | ❌ | App or core: its own undo stack for Keep gestures; never in `scrivi.history.v1`. Follows Q2. |
| Organize… (order / group / spacing, organic) (K22.7, K24) | ❌ | Core: the arrangement algorithm (shared by both platforms). |
| Shelf overlay, left/right, drag-in commit (K23) | ❌ | App (gesture, overlay) + the Keep store (slot). |
| Startup: Resume previous workspace (default) / previous destination / Keep (S05) | 🟡 window restore | App: extend the session restore with the destination; a Settings ▸ General choice. |
| Settings sections, scoped Restore Defaults (S06) | 🟡 a Settings window exists | App: Keep section (Ground, Weave, responsiveness, complexity, rest, Shelf side). |
| Tell this story…, Set Aside (Keep context menu) (K22.5) | ❌ needs Hall editions, Trunk | **Question Q6** (skeleton behaviour). |
| Reduced motion, keyboard, accessibility (S08) | 🟡 platform support | App: every gesture has a command; reduced-motion shows the final state. |
| Rendering suspends when hidden; input never waits (S04) | — | App: render only while visible; ambient work off the main thread where it is not drawing (memory: main thread is for UI). |

## 4. Questions for the Keep Epic — ✅ Q1–Q8 as recommended (user, 2026-11-28: *"Q1-Q8 as recommended, draft the Keep Epic."*) → [EP-061](Epics/Epic-EP-061.md)

- **Q1 — Window model.** The Mac opens each project in its own window (EP-018). *Recommend:* the Keep IS the landing window;
  double-click opens the project window as today; the Keep stays open behind it. iOS: the Keep is the root, the manuscript is
  pushed over it, as the landing is today.
- **Q2 — Who owns the Keep store.** *Recommend:* core (one file, one implementation, Linux adopts it); the app passes the folder.
  Alternative: each platform's own store, as bookmarks and recents are today.
- **Q3 — Word total for a closed project.** *Recommend:* the core keeps a total in the manuscript metadata, updated when a scene
  is saved, and the summary endpoint reads that one file. Projects without it get it on their next open.
- **Q4 — Committed artwork.** *Recommend:* store the committed design as a rendered image asset in the package (plus the
  generator's inputs, for regeneration), so it never changes when the generator does.
- **Q5 — Ground and Weave: how much before TestFlight.** It is the riskiest piece (the crossing studies failed). *Recommend:*
  Folios, arrangement, Shelf and artwork first (roadmap stages 1–4); the Ground and the Weave as the Epic's last Sprint, with
  a crossing-fidelity study you rule on before it is built.
- **Q6 — The skeletons.** *Recommend:* each of the Hall, Arcade and Trunk shows its name, its invitation ("Tell this story", "Add a
  Story", "Discover a Story") and a plain empty surface, nothing that pretends to work. The Keep's Tell this story… and Set
  Aside… are not shown until those destinations are built.
- **Q7 — iPhone.** A finite, non-scrolling free surface at a compact width. *Recommend:* same model; Folios at a smaller default
  scale, Organize on first admission past what fits; no Duo-specific code (memory: size classes and system defaults only).
- **Q8 — Membership seed.** On first launch of the new Keep, *recommend* admitting the projects this device already knows
  (bookmarks / recents), placed by Organize. Spec UX-04 allows it: they were explicitly opened before.

## 5. The history purge (R2) — what exists, for the revisit

- Every project's history is capped at **20,000 events** by default (`HistoryStore.hpp:34`, `capacityEvents`; `0` = unlimited).
  Past the cap the oldest event is folded into a floor text and **every branch hanging off the old root is deleted**
  (`HistoryService::evictToCapacity`, `HistoryService.cpp:1169`).
- Branches older than **7 days** are offered for purging (`staleBranchDays`, `HistoryStore.hpp:35`;
  `scrivi_history_list_stale_branches` / `scrivi_history_purge_branch`; `StaleBranchesSheet.swift`, Linux `EditorShell.cpp`).
- A project imported or created before EP-019 begins its history at a **seed** of its then-current text, not at its first word.
- ⚠️ "First word to final edit" means no eviction and no auto-purge: the log grows without bound. The load cost of a large log
  was EP-052 / SP-200's subject (36 MB for one day of passes on a large test project). The revisit must decide retention
  together with that cost — likely its own Epic, before the Trunk is built.

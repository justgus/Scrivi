# The Hall — Integration Inventory (Revision 0.4, roadmap Stage 0)

**v0.1 — 2026-12-02 · Q1–Q11 ✅ ruled as recommended (user, 2026-12-02: *"As recommended"*), read-only.** Changes no code and no contract. Checks the Hall requirements of
`docs/Inkwyn_Revision_0.4/` (the Experience Design Architecture §4, H01–H13; Interaction Specifications §1, §3, §7; Shared
Interface Architecture; Acceptance AC-H01–AC-H13; Roadmap stages 6 and 9) against the code on `main` (`6c5ca90`), and lists
what each gap needs. It is the input to [EP-063], not the Epic. Requested by the user, 2026-12-02: *"Start the inventory"*.

**Carried rulings** (the Keep's inventory, `Scrivi_Keep_Integration_Inventory_v0_1.md` §1): R1 existing contracts unchanged,
new ADDITIVE `scrivi_*` allowed, backend logic in ScriviCore · R3 literary state travels with the work, presentation stays on
the device · R4 Apple first, Linux after.

## 1. What exists today

- **The Hall** is a skeleton: the destination menu reaches it; it shows its glyph, name, invitation and an empty surface
  (`Inkwyn/Views/KeepView.swift:9`, the Keep's Q6). The Keep does not offer Tell this story… (same ruling).
- **Pen names** are the writer's menu, `<appSupportRoot>/pen-names.json` (`scrivi.penNames.v1`): **bare strings** and a default
  (`scrivi_get_pen_names` / `scrivi_put_pen_names`, `scrivi_c_api.cpp:3840`). **No stable ID** — rename a pen name and nothing
  links the old spelling to the new.
- **Authors** of a work are personas in its package (`identities/project-personas.json`), ordered, each with its own
  `personaID` and `displayName` (`scrivi_get_authors` / `scrivi_set_authors`, EP-058). A persona is **not linked** to a pen
  name — they match only by spelling. Coauthors exist (several authors, byline "A, B and C").
- **Worlds** are `.inkwynworld` packages, but a world is created only **through a project** (`scrivi_create_world(projectRootPath,
  …)`) and reached through that project's `binding.json`. **No world exists at the app level**, and there is no Worldbuilder
  outside a project window (no such surface in `Inkwyn/`).
- **World objects** come in eleven storable kinds (`kAllStorableKinds`, `ObjectTypes.hpp:73`): character … faction. **No kind
  for a literary work or an edition.**
- **Ways to freeze a work today:**
  - the undo history (EP-019) — a branching tree of events inside the project; it changes as the writer works and is capped
    (EP-062);
  - git snapshots (`scrivi_enable_git_snapshots`, `scrivi_create_snapshot`) — optional per project, inside the project;
  - the archive (`scrivi_export_archive`) — a zip of the whole package, history and `.git/` included;
  - the exports (`scrivi_export_manuscript`: Markdown, HTML page/body/print, .docx, EPUB) — the text as the writer sees it,
    with the byline; they read a **project**, not anything else.
- **Artwork:** each work's committed artwork is an image in its package with its own History (`scrivi_artwork_commit` /
  `_history` / `_restore`), returned by `scrivi_get_project_summary` — already what an edition must freeze.
- **Reading:** the Manuscript View edits; the only read-only rendering is the PDF export's print page (`ManuscriptPDF.swift`).
  **No reader.**
- **Admitting a finished work from elsewhere:** `scrivi_import_manuscript` reads Markdown, text, .docx and Scrivener, reports
  what it cannot keep (`report`), and can create a project from it — that is the spec's *optional conversion*. Nothing keeps
  the **original file**.
- **Ground and Weave:** the core makes the Keep's Ground (`scrivi_keep_ground`) and Weave (`scrivi_keep_weave`,
  `scrivi_keep_weave_crossings`); the Mac and Linux draw them. Reusable over a tree (T07). **No tree generator**, no date-driven
  season, no hemisphere setting. The accepted study is `studies/yggdrasil_articulated_botanical_study.html` (with refinement
  notes; O-14 open).
- **Groups, a grid, a radial carousel:** none (the Keep is free placement).

## 2. Requirement by requirement

✅ exists · 🟡 partly · ❌ missing. "Core" = ScriviCore + `scrivi_*` (R1); "App" = Swift now, Qt after (R4).

| Requirement (spec ref) | Today | Gap → what it needs |
|---|---|---|
| One Bibliography World across pen names, Worldbuilder-accessible (H08, AC-H01) | ❌ worlds only through a project | Core: an app-level world the core opens without a project. App: a way to browse it as a World. **Q1.** |
| A work / an edition as World objects, coauthored once (H01, H08) | ❌ no kind | Core: a new storable kind — and with it the kind-list rule (derive from `kAllStorableKinds`, every language). **Q2.** |
| Tell this story… preserves content, title, credited authors, artwork, metadata (H09, AC-H04) | ❌ | Core: an edition commit that copies these out of the project, immutable after. **Q3.** |
| Later working edits never change an edition (Int §7, AC-H04/H05) | — | Follows Q3: a COPY, not a pointer into the project's history or git. |
| A tab per pen name; equal status; a work in each credited bibliography (H01, AC-H01) | 🟡 pen names + authors, unlinked | Core: a stable pen-name identity and the link from an edition's authors to it. **Q4.** |
| Return to Production… — only for a work with a working project (H09, AC-H05) | 🟡 the Keep opens works | App: the edition records its source `projectID`; open it in the Keep if present, report honestly if not. |
| A later Tell → a distinct edition, never auto-grouped (H09, AC-H05) | — | Follows Q3; Groups are explicit (Q7). |
| Read this Work — the read-only edition reader (H10, Int §1) | ❌ | App: a read-only reading view of an edition's text. **Q5.** |
| Edition History…, Literary Information… (H10) | ❌ | Core: list a work's editions with provenance; metadata on the edition object. Follows Q2/Q3. |
| Add a Completed Work… — original kept and readable, optional conversion, provenance, no fidelity claim (H12, AC-H06) | 🟡 import converts; original not kept | Core: store the original file with the edition; conversion = the existing import with `newProject`, then the Keep admits it. **Q6.** |
| Regular scrollable grid; drag rearranges; Groups (overlap, radial carousel, shared with the Arcade) (H02, H10, AC-H02) | ❌ | App: grid + Groups; Core: the order and Groups, kept (Shared Arch.: "Hall selected pen name / grid order" persist). **Q7.** O-06 open. |
| Authored singular / coauthored interwoven ornaments; no prestige by count (H11, AC-H03) | ❌ | App: border/corner treatment over the committed artwork. TU-19. |
| Subtractive search; explicit Organize…; Undo/Redo (H10, AC-H02) | ❌ | App + core; the Keep's spatial-undo pattern. |
| Export Work…, Export Bibliography… (H10) | 🟡 exports read a project | Core: the exporters reading an edition's frozen text (additive). |
| Set Aside retain / withdraw Hall editions; reversible; no new edition (T01, AC-H07) | ❌ Trunk not built | **Q8.** |
| Yggdrasil: a stable, distinct tree per pen name, whole and contained (H13.1–H13.4, AC-H08) | ❌ | Generator (seeded by the stable pen-name identity, Q4). **Q9, Q10.** |
| Seasons from the real date; hemisphere; leap and year continuity; rest reconciles (H13, AC-H09, AC-H12) | ❌ | A pure function of (date, hemisphere) → seasonal state; Settings ▸ Hall ▸ hemisphere. |
| Breeze: hierarchical sway, flutter, detach sites, intermittent stillness (H13.5–H13.8, AC-H10) | ❌ | Renderer (the elapsed-presentation clock, separate from the date). |
| A Tell briefly awakens the tree (H13, AC-H11) | ❌ | Renderer event; O-04 open. **Q11.** |
| The Weave over the tree (T07, AC-S03) | 🟡 the Keep's engine | Reuse; the Hall's seed membership is O-02 (open). |
| Settings ▸ Hall: Tree Prominence, Botanical Detail, Ambient Activity, Rest; hemisphere; Weave (H13.15, Tunables) | ❌ | App: a Hall section, scoped Restore Defaults (the Keep's pattern). |
| Botanical fidelity signed off by the writer (H13.9–H13.14, AC-H13) | ❌ | A render study ruled before it is built (as the Keep's Weave). O-14 open. |
| Reduced motion, keyboard, accessibility, nothing drawn while hidden (S04, S08) | 🟡 the Keep's patterns | Reuse them. |

## 3. Questions for the Hall Epic — ✅ Q1–Q11 as recommended (user, 2026-12-02: *"As recommended"*) → [EP-063](Epics/Closed/Epic-EP-063.md)

- **Q1 — Where the Bibliography World lives.** *Recommend:* one `.inkwynworld` package in the app-support folder the app already
  names (`<appSupportRoot>/Bibliography.inkwynworld`), created on first use; additive endpoints open it by its root without a
  project (the authorship endpoints already take a world root). Worldbuilder access = the existing world object views on that
  world, opened from the Hall's menu. Alternative: a folder the writer chooses (portable, but one more thing to lose).
- **Q2 — What the World holds.** *Recommend:* ONE new world-scoped kind, `edition` — a work is the set of its editions (they
  share a source `projectID`, or an admission ID for an external work). Fewer kinds, fewer lists to keep derived. Alternative:
  two kinds, `work` and `edition`.
- **Q3 — What an edition freezes, and where.** *Recommend:* inside the edition, in the World package: the manuscript's text as
  the structured Markdown the export writes (chapters, scenes, titles), the title and subtitle, the credited authors by name and
  pen-name ID, the committed artwork image, the literary metadata, and provenance (source `projectID`, the time, the history
  position). NOT a git snapshot (the spec forbids imposing git; git is optional per project) and NOT a package copy (history and
  `.git/` would multiply). A Tell is one core call, atomic.
- **Q4 — A pen name's identity.** Pen names are bare strings today, so the tree (stable "independent of mutable spelling") and the
  tabs have nothing to hold on to. *Recommend:* give each pen name a stable ID in `pen-names.json` (additive), keep renames on the
  ID, and at a Tell record which pen-name IDs the work's authors match (by name, as the byline does); a coauthor who is not one of
  your pen names is credited by name only and gets no tab.
- **Q5 — The reader.** *Recommend:* a read-only view of the edition's frozen text in the Manuscript View's typography, with its own
  saved position; nothing else in this Epic. The Arcade's Reader (EP-064) is the full one; the Hall's adopts it later.
- **Q6 — Add a Completed Work….** *Recommend:* copy the original file into the edition (kept, never altered), read its text with
  the existing import (Markdown, text, .docx, Scrivener) for the reader, and show the import's `report` as the honest "what this
  reading keeps". Formats the import cannot read (PDF, EPUB) are kept and opened with the system's viewer. "Make a Working Copy"
  = the existing import with `newProject`, admitted to the Keep, linked back to the edition.
- **Q7 — Groups.** O-06 is open and the presenter is shared with the Arcade. *Recommend:* the Hall's grid with deliberate
  Groups shown as overlapping covers, opened in place; the radial carousel built with the Arcade (EP-064), which then serves both.
- **Q8 — Set Aside (retain / withdraw).** The Trunk is EP-065. *Recommend:* the edition carries a visibility field from the start;
  the choice itself arrives with the Trunk. Nothing in this Epic withdraws.
- **Q9 — Yggdrasil in this Epic, or its own.** It is roadmap stage 9 (stage 6 is the bibliography), the riskiest piece, and O-14 is
  open. *Recommend:* this Epic, as its last Sprints, with a render study you rule on before it is built — the Keep's Q5 pattern.
  Until then the Hall shows its Weave over a plain Ground. Alternative: its own Epic after the Arcade.
- **Q10 — Where the tree is made.** *Recommend:* the core — a pure function of (pen-name ID, date, hemisphere, detail) → the tree's
  structure and seasonal state, so Linux draws the same tree (SP-259's lesson: the Weave's crossings had to move into the core
  later). The renderers own motion (breeze, flutter) only.
- **Q11 — The Tell ceremony (O-04).** *Recommend:* quiet: the confirmation names what is preserved; the edition appears in its
  bibliography; the tree's awakening comes with the tree Sprints. No Keep-to-Hall transformation animation in this Epic.
  ⚠️ **Amended 2026-12-11** (user, 2026-12-11: *"As recommended"*): after a NEW edition told from the Keep, the Landing Page goes to the Hall when the confirmation
  closes — [T-0848] Q1–Q4. Still no transformation animation; the Tell stays quiet otherwise.

## 4. Proposed shape (for the Epic, after the rulings)

1. **S1** — the core: the Bibliography World (Q1), `edition` (Q2), Tell (Q3), pen-name IDs (Q4); `ScriviEngine` bindings.
2. **S2** — the Hall surface: tabs per pen name, the grid, Tell this story… in the Keep, Read this Work (Q5), Return to Production.
3. **S3** — Add a Completed Work… (Q6), Edition History…, Literary Information…, Export Work… / Export Bibliography….
4. **S4** — arrangement: drag, Groups (Q7), Organize…, search, undo; authored/coauthored ornaments.
5. **S5** — Yggdrasil: the render study first (Q9), then the core's tree (Q10), seasons and hemisphere, the breeze, the Weave
   over it, Settings ▸ Hall, the awakening (Q11).

Linux adopts it as its own Epic after (R4), as EP-066 did for the Keep.

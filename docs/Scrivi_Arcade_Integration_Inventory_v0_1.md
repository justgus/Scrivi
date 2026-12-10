# The Arcade — Integration Inventory (Revision 0.4, roadmap Stage 0)

**v0.1 — 2026-12-05 · Q1–Q14 ✅ ruled as recommended (user, 2026-12-05: *"As recommended"*), read-only.** It changes no code and no contract. It checks the Arcade requirements of
`docs/Inkwyn_Revision_0.4/` against the code on `main` (`c20ecbd`) and lists what each gap needs. The requirements come from:
the Experience Design Architecture §5 (H03–H08, A01–A03) and §7 (S01–S08); Interaction Specifications §4; Shared Interface
Architecture; Acceptance AC-A01–AC-A16; Roadmap stages 7, 8 and 10; Decision Register C-01, C-03, D-01, O-06, O-07, O-12; and
Tunables TU-20–TU-23. This inventory is the input to [EP-064], not the Epic. Requested by the user, 2026-12-05: *"Plan EP-064"*.

**Carried rulings** (the Keep's inventory §1, the Hall's §3):
- **R1:** existing contracts unchanged; new ADDITIVE `scrivi_*` allowed; backend logic in ScriviCore.
- **R3:** literary state travels with the work; presentation stays on the device.
- **R4:** Apple first, Linux after.
- **Hall Q5:** the Arcade's Reader is the full one, and the Hall's adopts it later.
- **Hall Q7:** the radial carousel is built with the Arcade, which then serves both.

## 1. What exists today

- **The Arcade** is a skeleton: the destination menu reaches it, and it shows its glyph, name, invitation and an empty surface
  (`Inkwyn/Views/KeepView.swift:9`, the Keep's Q3).
- **An app-level World** exists once: the Bibliography World, `<appSupportRoot>/Bibliography.inkwynworld`, found or created
  on first use (`scrivi_c_api.cpp:4041`) and browsable as a World (EP-063 S1). That is the pattern for the Arcade World.
- **Kinds:** twelve storable kinds, one of them, `edition`, Bibliography-only (`objectKindIsBibliographyOnly`,
  `ObjectTypes.hpp:197`). Apps read it from `scrivi_list_object_kinds`. **There is no kind for a collected work, a Collection or
  a reading mark.**
- **`source`** is the one project-scoped kind: a citation of a real-world publication, attached to objects by `cites` edges
  that cross partitions (`ObjectTypes.hpp:150–168`). It is **not** a document the writer holds, and it has no position inside one.
- **Admitting a file:** `scrivi_bibliography_admit` copies an original unaltered into the Bibliography World. It reads Markdown,
  text, .docx and Scrivener through the import, and keeps PDF and EPUB **unread**, opened by the system's viewer
  (`scrivi_c_api.cpp:4708`). miniz is in the core (zip read and write), so EPUB's OPF metadata and cover are within reach.
  **Nothing reads EPUB or PDF metadata, or an EPUB's cover** ([T-0783] and [T-0784] are in the backlog, marked EP-063 candidates).
- **Reading:** `EditionReaderView`, `ReaderPages`, `ReaderPager` and `PagedReader` (`HallView.swift:898–1340`) make a paginated,
  read-only reader of an edition's Markdown, Mac and iOS, with a remembered position (SP-262). **There is no EPUB rendering and no
  PDF reader view.** PDFKit is linked (`ManuscriptPDF.swift`). **There are no marks, highlights, annotations or Reading/Reference modes.**
- **Groups:** the Hall's grid makes Groups of overlapping covers, with Organize…, Find… and an Undo whose ops return their
  inverses. It is device-local in `hall.json` (`scrivi_hall_get` / `_apply` / `_find`, `HallStore.hpp`). **There are no arches,
  no radial carousel and no portable Collection.**
- **Dot aggregation:** the timeline clusters its dots in **Swift** (`TimelineStripView.swift:840–905`). The clustering ruling
  (`Scrivi_Timeline_Clustering_Design_v0_1.md`, I-0208) is still a draft, and nothing is in the core for Linux to share.
- **Artwork:** each work has committed artwork with a History. `scrivi_artwork_generate` makes a glyph from a seed ("Another
  Symbol"), so the cover chain's *"generated metadata artwork"* has a generator.
- **Ground and Weave:** the Weave engine is in the core and drawn by both platforms; the Hall reuses it over its tree (SP-265). The
  Hall's tree (`HallTree.cpp`) is the precedent for a date-driven Ground made in the core, drawn by renderers that own the motion.
  **There is no astronomy:** no sun, moon, twilight, geographic reference or star data.
- **Geography:** `/usr/share/zoneinfo/zone.tab` (IANA, public domain) gives a city and coordinates for each time zone on the Mac
  and Linux. ⚠️ It is not readable on iOS, so the core would carry its own copy.

## 2. Requirement by requirement

✅ exists · 🟡 partly · ❌ missing. "Core" = ScriviCore + `scrivi_*` (R1); "App" = Swift now, Qt after (R4).

| Requirement (spec ref) | Today | Gap → what it needs |
|---|---|---|
| A separate full internal Arcade World, Worldbuilder-accessible, linkable to other Worlds (H07–H08, §5.1) | 🟡 the Bibliography World's pattern | Core: `<appSupportRoot>/Arcade.inkwynworld` on first use. **Q1.** |
| Collected work / edition / document distinguished; Collections as portable objects, not Worlds; marks as objects (H05–H06) | ❌ no kinds | Core: new Arcade-only kinds under the derived-list rule. **Q2.** |
| Add a Work… — the original kept read-only, metadata extracted where it can be, editable, unknown fields allowed, metadata History (H05, AC-A07) | 🟡 the admit copies and reads some formats | Core: admit into the Arcade World; EPUB OPF and .docx core-properties metadata; edits with History. App: PDF metadata. **Q3.** |
| Cover chain: own cover → first page → generated; original proportions; override (H05, AC-A07) | 🟡 the generator exists | EPUB cover (T-0783's work), PDF first page (platform), else `scrivi_artwork_generate`. **Q3.** |
| No automatic grouping or suggestions by resemblance (H05, AC-A07) | — | A rule, not code: nothing compares metadata. |
| Default one-work arch; arches in the scrolling Group layer, upright, non-overlapping, shared baseline (A01, AC-A01) | ❌ | App: the arch layout (TU-20); device-local arrangement (`arcade.json`, the `hall.json` pattern). **Q5.** |
| Collections: identity, description, membership, order, ownership, History, device-independent (H03) | ❌ | Core: a Collection object in the Arcade World with its History. **Q2, Q4.** |
| Overlap → radial carousel as a Group grows; deliberate rotation; foreground kept; thresholds adapt (H03, AC-A02) | ❌ (Hall: overlap only) | App: the shared Group presenter. **Q6.** O-06 open. |
| Drag between arches → Move / Copy / Cancel; reorder within; drop on empty → new arch; converge → named Collection; one undoable transaction (H04, AC-A03, AC-A04) | 🟡 the Hall's ops-with-inverses | Core: Collection ops with inverses and History. **Q4.** |
| Organize… (existing/manual, title, author, date added, last accessed, size; asc/desc; spacing) (H04, AC-A04) | 🟡 the Hall's Organize | Reuse the pattern; adds *last accessed* and *size*. |
| Subtractive Find… over title/author/collection; rotate the carousel to a match (H04, AC-A06) | 🟡 `scrivi_hall_find` | Core: an Arcade find. App: reveal in a carousel. |
| Export Collection… with two independent choices (current revision / full History × references / distributable documents); Import as an independent copy with provenance; missing documents explicit (H03, AC-A05) | ❌ | Core: a Collection package format, export and import. **Q7.** |
| The Reader: supported originals, read-only; multiple works; independent windows where the platform allows; search, magnification, typography (H06, AC-A11) | 🟡 the Hall's paginated Markdown reader | App: EPUB and PDF views beside the Markdown reader. **Q8.** C-03. |
| DRM and access respected, never bypassed; unsupported formats explicit (H06, C-03) | ❌ | Detect encryption (EPUB `encryption.xml` / `rights.xml`; PDF permissions); say so plainly. **Q8.** |
| Reading progress ribbon; resume; restart; explicit read/unread (H05, AC-A08) | 🟡 the Hall keeps a position | Core: a reading state per collected work. **Q9.** |
| Reading vs Reference; Continue Reading from Here; one reading state shared by every appearance of a work (H06, AC-A10) | ❌ | Follows Q9: Reference never writes the position. |
| Bookmarks, highlights, annotations, citations, quotations at exact positions, with History; side tabs proportional to position, clustered like the timeline (H05–H06, AC-A09, AC-A11) | ❌ (timeline clustering in Swift) | Core: marks as objects with a format-specific locator. Clustering in the core. **Q10.** |
| Marked passages reusable across manuscripts and Worlds; citation navigation both ways (H06) | 🟡 `cites` edges cross partitions | Relationships between a mark and any object. **Q10.** |
| Celestial Ground: actual Sun and Moon positions, phases, twilight from date/time and an optional reference; offline; a simplified, labelled fallback (A01–A02.3, AC-A12, AC-A13) | ❌ | Core: a pure astronomy function with fixtures. **Q11, Q12.** O-07 open. |
| Stars and constellations only if a cheap existing catalogue exists (A02.5, C-01, AC-A14) | ❌ | **Q13.** |
| A generalized multi-body provider; custom skies deferred (A02.6–8, D-01, AC-A15) | — | Core: the sky as a list of bodies, so Earth is one provider. **Q11.** |
| Illumination: continuous dawn/day/dusk/night, warm and cool light, soft shadows on the arches; readable covers; independent of light/dark mode (A03, AC-A16) | ❌ | App: the renderer, after a render study. **Q14.** |
| Settings ▸ Arcade: Celestial Environment, Geographic Reference, Celestial Prominence, Illumination, Shadows, Show Constellations (C), Rest; the Weave and Groups (A03, S06) | ❌ | App: an Arcade section; scoped Restore Defaults (the Keep's and Hall's pattern). |
| The Weave over the sky, below the arches; ambient and responsive (T07) | 🟡 the engine | Reuse. The Arcade's seed membership is O-02; recommended: the shown works' IDs, as the Hall's (Epic Q5). |
| Reduce Motion, keyboard, VoiceOver, nothing drawn while hidden; the astronomy advances while hidden (S04, S08) | 🟡 the Keep's and Hall's patterns | Reuse them. |

## 3. Questions for the Arcade Epic — ✅ Q1–Q14 as recommended (user, 2026-12-05: *"As recommended"*) → [EP-064](Epics/Closed/Epic-EP-064.md)

- **Q1 — Where the Arcade World lives.** *Recommend:* `<appSupportRoot>/Arcade.inkwynworld`, found or created on first use, as the
  Bibliography World is. Additive endpoints open it by its root without a project. Worldbuilder reaches it from the Arcade's menu.
- **Q2 — What the Arcade World holds.** *Recommend:* three new **Arcade-only** kinds:
  - `collected` — one held edition: its documents (originals, unaltered), metadata, cover and reading state;
  - `collection` — name, description, ordered members (IDs, never copies), ownership;
  - `mark` — one bookmark, highlight, annotation, citation or quotation at a position in one document.

  The literary *work* is a relationship between `collected` editions, made only by the writer (H05: never automatic). The
  derived-list rule holds: `objectKindIsArcadeOnly` is an explicit enumeration beside `objectKindIsBibliographyOnly`, read by apps
  from `scrivi_list_object_kinds`, never restated. Each kind keeps its History through the world's existing object History.
  Alternative: reuse `edition` across both Worlds. That mixes the writer's own preserved editions with what she collects.
- **Q3 — Add a Work…: formats, metadata, covers.** *Recommend:*
  - **Formats:** Markdown, text, .docx and Scrivener read through the import (as the Hall's admit does); EPUB rendered as itself
    (Q8); PDF as itself. Anything else is kept and opened by the system's viewer, and the Arcade says so.
  - **Metadata in the core:** EPUB's OPF (title, creators, contributors, publisher, date, identifiers, language) and .docx
    core properties.
  - **PDF on the platform:** its document info and first-page image are read with PDFKit (QtPdf on Linux) and passed into
    the admit as options. A PDF parser in the core is not worth a dependency.
  - **Cover:** the EPUB's own cover (this absorbs [T-0783]'s extraction), else the first page, else `scrivi_artwork_generate`;
    the writer may override.
- **Q4 — Collection operations and undo.** *Recommend:* every Collection change is a core op that returns its inverse, as
  `hall.json`'s are: add, remove, reorder, move (one call changes both memberships), copy, create from convergence, rename. Unlike the
  Hall's ops, each also writes the Collection's object History, because membership is literary state (Shared Arch.: *"Collection
  membership and History"*). The Arcade's Undo replays inverses, so one drag is one Undo.
- **Q5 — What is device-local.** *Recommend:* `arcade.json` holds the arrangement only: the arch order and placement, spacing,
  carousel rotation, and scroll. Collections, their membership and order, metadata, marks and reading state are in the World.
  Cross-device reconciliation beyond that is O-12 and out of this Epic.
- **Q6 — The shared Group presenter.** *Recommend:* build the overlap → radial carousel presenter as one view that takes a
  layout, with the arch as the Arcade's frame around it, and **give the Hall's Groups the carousel in the same Sprint** (Hall Q7).
  Thresholds are tunables (TU-20), first set in the live pass, then adapted to width and settings.
- **Q7 — The Collection package.** *Recommend:*
  - **Format:** a `.inkwyncollection` file, a zip written with miniz. It holds the Collection, its `collected` objects and
    their metadata, with optional History (choice 1) and optional documents (choice 2).
  - **Rights:** a document goes in only if it is not DRM-protected. Excluded ones are listed in the package as *"not included"*
    with the reason.
  - **Import:** an independent copy with its provenance kept. A member whose document is absent stays identifiable, with a ghosted
    cover and an Associate a File… action. The exact look is P, ruled in the live pass.
  - **Never exported:** reading state, marks and arrangement.
- **Q8 — The Reader.** *Recommend:*
  - **Formats:** EPUB in a WebKit view over the unzipped package, paginated with CSS columns; PDF in PDFKit's view; the readable
    formats in the existing paged reader.
  - **Protected files:** DRM-protected EPUBs and access-restricted PDFs open nowhere in Inkwyn. The Arcade says why, and offers
    the system's viewer.
  - **Windows:** one Reader window per document on the Mac; on iPad and iPhone, a full-screen Reader with the platform's scene
    support. **No Google Docs and no reflow of fixed layouts** (C-03).
- **Q9 — Reading state.** *Recommend:* one reading state per `collected` object: position, read/unread, last opened. It is shared
  by every appearance of that work, because Collections hold IDs. Reading mode writes it; Reference mode never does; Continue
  Reading from Here writes it once. It stays in the Arcade World and is excluded from Collection export.
- **Q10 — Marks and their positions.** *Recommend:*
  - **The object:** a `mark` holds its kind, its text excerpt, and a **format-specific locator**: an EPUB CFI (the EPUB standard
    for pointing at a place in a book), a PDF page and quads, or a Markdown character range.
  - **Side tabs:** placed in proportion to position, clustered by a **core** aggregation function so Linux matches. This moves the
    timeline's rule into the core and settles I-0208's capacity-based design for both.
  - **Links:** a mark links to any object (a scene, a character, a `source`) through the existing relationship graph, with the
    `cites` edge for citations.
- **Q11 — Where the sky is made.** *Recommend:* the core, as the Hall's tree is. A pure function of (date-time, observer or none)
  returns the sky: each body's altitude, azimuth, phase and illumination, plus the twilight state. Earth's provider gives the Sun
  and Moon; the interface is a list of bodies, so D-01's custom skies need no new contract later. The renderers own appearance and
  motion. **Fixtures:** reference positions from a trusted ephemeris (JPL Horizons, the US Naval Observatory), recorded in the
  tests with the tolerances ruled (Q12).
- **Q12 — Accuracy, observer and time (O-07).** *Recommend:*
  - **Model:** the standard low-precision series (Meeus, *Astronomical Algorithms*): the Sun to about 0.01°, the Moon to about
    0.3°, phases to about an hour. That is ample for a painted sky, and it is formulas, not an orbital-mechanics engine.
  - **Observer:** the writer picks a city (the IANA zone table, which the core carries) or enters coordinates. Civil time comes
    from the device's time zone, so DST follows it. Polar day and night are shown as they are.
  - **Without a reference:** an explicitly *simplified* cycle, sunrise and sunset at local 06:00 and 18:00 with the Moon's real
    phase, and Settings says it is simplified.
  - **Location permission:** never asked.
- **Q13 — Stars (C-01).** *Recommend:* the stars to magnitude about 4.5 (roughly 900) from the Yale Bright Star Catalogue, which is
  freely redistributable (to confirm in the Sprint), as a few kilobytes of data in the core, positioned by the same observer.
  Constellation lines and names only if a permissively licensed set is found; otherwise none, and nothing claims accuracy it
  lacks. Off by default (Tunables).
- **Q14 — Order and size.** The Arcade is three roadmap stages: 7 (Collections), 8 (the Reader) and 10 (the sky). That is more
  than the Hall. *Recommend:* one Epic in eight Sprints (§4), Linux after as its own Epic (R4). The sky's look gets a **render
  study ruled first**, as the Weave's and the tree's did. Until the sky Sprints, the Arcade shows its Weave over a plain Ground.
  Alternative: the sky as its own Epic after the Trunk, so TestFlight ([SP-228]) waits less on astronomy.

## 4. Proposed shape (for the Epic, after the rulings)

1. **S1 — the core:** the Arcade World (Q1); `collected`, `collection`, `mark` (Q2); Add a Work… with metadata and covers (Q3);
   Collection ops (Q4); the bindings.
2. **S2 — the Arcade surface:** arches, single works, Collections, drag Move / Copy / Cancel, New Collection…, Organize…, Find…,
   Undo; `arcade.json` (Q5); Settings ▸ Arcade (the Weave, Groups).
3. **S3 — the shared Group presenter:** the radial carousel, in the Arcade and the Hall (Q6).
4. **S4 — Export Collection… and Import Collection…** (Q7).
5. **S5 — the Reader:** EPUB, PDF and the readable formats; protected files; windows (Q8); the ribbon, read/unread, Reading and
   Reference (Q9).
6. **S6 — marks:** bookmarks, highlights, annotations, citations, quotations; side tabs and the core's clustering; links (Q10).
7. **S7 — the sky in the core:** the astronomy and its fixtures (Q11, Q12), stars (Q13), and the render study.
8. **S8 — the celestial Ground drawn:** illumination and shadows on the arches, Settings ▸ Arcade's sky controls, Rest.

The Linux port follows as its own Epic (R4), as EP-066 did for the Keep. [T-0783] folds into S1 (Q3), and [T-0784] stays an
EP-063 candidate.

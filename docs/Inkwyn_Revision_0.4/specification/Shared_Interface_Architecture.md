# Shared Interface Architecture
**Inkwyn · Revision 0.4 · Companion to the controlling specification**

This document describes logical responsibilities at the presentation boundary, not C++/Swift API signatures, storage schemas, additional backend services or language/library choices. Reuse existing implementations wherever possible. The Manuscript View remains unchanged. S01–S08 govern this document; implementation partitioning is recommended, not an independently approved module hierarchy.

## 1. Surface composition

| Coordinate space / subsystem | Keep | Hall | Arcade | Trunk |
|---|---|---|---|---|
| Ground (viewport fixed) | Circular primitives | Articulated botanical tree | Celestial environment | Polygonal primitives |
| Weave (viewport fixed) | Independent seed; responsive | Independent; responsive | Independent; responsive | Absent |
| Literary scene | Finite freely positioned Folios | Scrollable ordered grid/Groups | Scrollable arch Groups | Automatically arranged Scriptorium; individually arranged Mosaics |
| Group decoration | None | No arches | Arches attached to Groups | Semantic links attached to Mosaic constituents |
| Folio construction | Active length/target | Frozen committed presentation | Edition cover, not manuscript construction | Preserve dormant manuscript state |
| Reading workspace | Existing Manuscript View | Preserved edition reader | Reader | Palimpsest |
| Commands | Viewport fixed | Viewport fixed | Viewport fixed | Viewport fixed |

A shared scene compositor may consume device-independent geometry, theme, opacity, ordering and transforms. Do not require a particular GPU API or implement the whole interface in a bespoke canvas. Platform adapters remain responsible for native semantics, focus, text layout, pointer/touch/spatial input, accessibility and scheduling. Environment is noninteractive except through explicit controls. The literary scene owns hit regions. Actual shadow/occlusion order must reflect elevation, including shadows of upper Threads on lower Threads at crossings.

## 2. Logical responsibilities and invariants

| Responsibility | Inputs | Outputs / invariants |
|---|---|---|
| Navigation coordinator | Destination glyph selection, startup preference, prior state | Exactly one principal destination per workspace; appropriate auxiliary workspace; preserves independent destination contexts |
| Presentation coordinator | Visibility, viewport, appearance, preferences, elapsed/calendar time, literary scene changes | Reconciled visual state; suspend hidden work; no mutations of literary domain |
| Ground providers | Destination family, stable identity/membership where specified, viewport and settings, time | Independent geometry/material state; no literary semantics; tree/sky use real date/time independently of elapsed motion |
| Weave engine | Domain-separated seed, viewport, configuration, bounded input disturbances | Elevated connected network, over-under crossings and node positions; responsive and ambient deformation; no Folio motion |
| Folio presentation | Artwork identity, literary form, extent, maturity target, construction state, presentation scale | Deterministic boundary and volume geometry, visual identity continuity, adaptive readable metadata; no literary form inference |
| Spatial arrangement | Actual object bounds, current arrangement, chosen ordering/grouping, viewport | Keep organic finite placement, Hall regular grid, Arcade adaptive arch packing, Trunk automatic or deliberate layout; each has different persistence and overlap rules |
| Group presenter | Membership/order, cover proportions, available width, user carousel state | Overlap or radial carousel; arch only in Arcade; no document duplication |
| Read-only reading presentation | Source edition/revision and location, session mode, typography and navigation | Correct source text and context, independent saved positions, annotations only where authorized; no manuscript editing |
| Discovery presentation | Keyword expressions, selected World identities, index results, History provenance, discovery weighting | Gathered objects/occurrences, association-based arrangements; read-only results with traceable branch context |
| Mosaic presentation | Persistent composition state, optional narrative sequence, references, notes, viewport | Free layout and/or row-major ordered arrangement, semantic links, History-aware operations; no prose rewriting |
| Literary transition coordinator | Committed literary changes and pre/post presentation state | Interruptible visual ceremonies; no data commit from animation completion |
| Settings and accessibility | Application defaults, writer preferences, platform capabilities | Immediate feedback, scoped resets, equivalent non-motion/non-color controls; adaptive overrides are temporary |

These are separable responsibilities, not necessarily independent libraries or processes. Geometry generation need not use generative AI. Domain data remains authoritative. Never infer literary facts from visual positions, geometry, animation or names alone.

## 3. State ownership and persistence

| State category | Examples | Treatment |
|---|---|---|
| Authoritative literary | Working manuscript, revision/branch, committed edition, Collection membership and History, Mosaic composition and History, source marks, artwork commits | Existing mechanisms own durability, identity, provenance, rights and transactions. Preserve sources; no new storage contract. |
| Deliberate presentation | Keep position/Z/scale, Shelf slot, Hall selected pen name/grid order, Arcade layout/carousel, Mosaic free layout and explicit order | Persist; spatial undo where specified; Mosaic deliberate layout and sequence participate in its full branching History. Distinguish presentation preferences from transferable Collection content. |
| Session restoration | Prior destination/workspace, search/criteria, Scriptorium arrangement, viewport, open work sessions, edition/revision positions | Persist sufficient information to resume; restore unavailable source state honestly; no implied cross-device storage beyond approved behavior. |
| Derived | Word index, match counts, deterministic construction frontier, generated Ground and Weave base, current celestial state, seasonal leaf state | Rebuildable; never authoritative. Need not persist individual pixels, paths, leaves or frame history. Preserve stable seed/identity and actual committed artwork as required. |
| Transient | Hover, menus, focus animation, in-flight displacement, intermediate frames | No durability requirement; gesture cancellation reconciles to last committed state. |

Seed domains are independent: Keep Ground membership; Keep Weave topology; per-pen-name stable tree; Folio deterministic construction identity; independent artwork seed. Hall/Arcade Weave and Trunk Ground seed policies beyond stable/independent presentation remain open. Use existing stable identifiers; do not change their implementation. Random timing need not be deterministically identical to base geometry. An explicit user action that changes artwork is not a seed change in Ground or construction. Persist appearance as committed, not merely a seed whose future generator may produce different art.

## 4. Event / reconciliation model

Recommended presentation sequence: receive current authoritative state; compare prior visual snapshot; compute target geometry; schedule optional interpolation; accept input at all times; reconcile interruptions to latest state. Logical state is not advanced by animation completion. On a failed literary operation, do not claim success visually. A canceled drag never changes membership or seeds. Group move updates both memberships coherently; no intermediate apparent lost/duplicated document. Keep spatial undo restores before/after position, Z, scale, Shelf slot and incidental rummage effects. Derived updates are not separate literary edits.

| Event | State consequence | Visual consequence |
|---|---|---|
| First presentation | Restore/derive initial state | Appropriate Awakening, no compulsory wait |
| Navigate away / hide / background | Persist working context; stop unnecessary processing | Suspend hidden animations; preserve logical time |
| Return / resume | Reconcile changed content, calendar, current sky | Brief transition, visible construction where appropriate |
| Folio extent/target/form change | Re-evaluate construction | Deterministic accrete/shred and volume transitions; no automatic form change |
| Explicit shelf/unshelf | Commit membership only after successful action | Recompose Keep environmental base and transfer scale/position |
| Ordinary selection/drag | Deliberate presentation changes only | Responsive bounded Weave disturbance; no semantic relationship |
| Tell | Commit distinct preserved Hall edition | Accomplishment event, season-respecting tree awakening |
| Trunk query | Read-only query and presentation | Auto-converge results, nonmatches depart; Ground unaffected |
| Mosaic edit | Branching composition History | Tiles/links update; source remains immutable |
| Mosaic creation | New work and provenance committed | Disassembly → Keep → reform → constitute → settle |
| Reduced motion or rest | Preferences only | Minimal motion / ambient suspended; all operations still work |

## 5. Calendar, ambient and display clocks

Use three conceptual clocks: actual date/time (Hall season, Arcade positions); elapsed visible presentation time (breeze, ambient deformation); event animation progress (deliberate transitions). Do not conflate them. A hidden destination need not continuously simulate. Reconstruct from current time/identity and reconcile on return. Rest does not freeze actual time; reduced motion still presents correct final state. Hall hemisphere explicit, no local weather dependence. Arcade optional observer reference; real positions require geographic coordinates/date/time model, simplified fallback clearly identified. Exact astronomical conventions and dependency feasibility must be evaluated before claiming fidelity.

## 6. Performance and accessibility strategy

Priority order approved: (1) interaction responsiveness; (2) legibility/literary rendering; (3) meaningful literary animation; (4) ambient motion; (5) decorative detail. Calibrate against actual supported device workloads. Candidate techniques: cull/virtualize literary objects and links; cache stable geometry and art; instance botanical primitives; limit visible animation complexity; coalesce/reconcile rapid search requests; index incrementally; bound graph traversal; defer work when hidden. These are implementation options, not prescribed backend changes. Maintain stable identity when detail changes; temporary reduction must not modify persisted settings. Do not degrade exact search correctness or source provenance to make frame-rate targets.

Keyboard, touch, pointer and spatial equivalents shall expose selection, opening, context commands, ordering, Shelf access, search, Mosaic editing, zoom and navigation. Accessible object descriptions reflect type/title/state and actual semantics. Distinguish order/relationship/state without color alone. Provide readable alternatives to dense spatial arrangements. Reduced-motion/rest preferences preserve functionality and correct final geometry. Contrast must be sufficient through day/night transitions and both appearance modes.

## 7. Integration checkpoints (not new backend contracts)

Before implementing any adapter that depends on project/History/World semantics, inspect existing code and confirm support for: stable working and committed-edition identity; exact historical branch and span reading; retained deleted text; World object links at historical revision; document source access; reliable content extent; provenance of Mosaic incorporation; transaction/undo boundaries; settings and presentation persistence. Raise gaps through the project's established engineering process rather than editing backend contracts under this spec. No claim that the current code provides these facilities was verified in this handoff.

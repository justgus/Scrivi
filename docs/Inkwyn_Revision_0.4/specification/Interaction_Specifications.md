# Interaction and Command Specifications
**Inkwyn · Revision 0.4**

Behavior is normative where the controlling specification approves it. Menu inventories consolidate the discussion; placement of additional lifecycle commands and exact keyboard accelerators beyond approved undo conventions remain implementation/UI-review items. Ellipses denote commands that may require choices, not mandatory modal dialogs. No destructive operation implied by withdrawal, reference removal or search. Existing Manuscript View commands are not redesigned.

## 1. Shared conventions

| Input | Expected behavior |
|---|---|
| Single click/tap | Select; Keep foregrounds selected Folio; other surfaces preserve their own layout/selection policy. |
| Double click/tap | Keep → existing Manuscript View; Hall → preserved edition; Arcade → Reader; Trunk → Palimpsest or appropriate Mosaic/inspection. Dormant work reading is not resuming production. |
| Secondary click / long press | Contextual commands, no Keep Z-order mutation merely for opening menu. |
| Drag | Keep free positioning; Hall/Arcade deliberate arrangement/group operations; Mosaic free layout; Scriptorium automatically arranged, no requirement for persistent manual placement. |
| Pinch / modifier-scroll | Keep individual Folio presentation scale; Trunk entire literary surface magnification; Reader magnification as appropriate. Do not confuse gesture scopes. |
| Menu Expansion (» glyph) | Destination-specific menu; not navigation between destinations. |
| Destination glyph | Menu of all four; selecting current dismisses; selecting another preserves context and navigates. |
| Undo/Redo | Cmd-Z/Shift-Cmd-Z or Ctrl equivalents, discoverable touch actions; domain-appropriate transactions. |

Menus are stationary. Search, pan and drag do not alter Ground hit regions. Provide accessible keyboard and non-gesture equivalents. Avoid accidental drag from click, zoom from scroll, or Shelf membership from edge proximity without a committed drop. Exact gesture thresholds tunable.

## 2. Keep

Persistent Begin a Story; destination glyph; Shelf tab at selected edge; Menu Expansion. Global/context on exposed Ground: Begin a Story…, Add a Work…, Organize…, Undo, Redo, Shelf submenu, Appearance submenu, Inkwyn Settings…. Begin creates and admits a new project via existing creation; Add introduces existing accessible work; no filesystem-wide automatic discovery. Cancel new-work/import dialog leaves arrangement unchanged. Birth/Arrival choreography exact for wholly new stories remains proposed, not a blocking contract.

Folio context: title and word count; Open Manuscript; Tell this story…; Literary Form (Short Story/Novella/Novel); Change the Bar…; Folio Artwork (Generated/Glyph/Cover, regenerate/candidate gallery/history); Adjust Size…; Restore Default Size; Bring to Front; Send to Back; Place on Shelf; reclassification suggestion Accept/Dismiss as applicable. Deliberate Set Aside to Trunk must be available through appropriate lifecycle control (menu label/placement P). No destructive action included. Tell always available independently of maturity; actual commit preserves edition. Context menu opens without foregrounding.

| Gesture / command | Commit boundary and expected outcome |
|---|---|
| Select | Bring forward; if deliberate Z operation reversible, preserve prior ordering. |
| Drag | One undoable before/after placement; partial clipping allowed, total viewport loss prevented. |
| Shake/rummage | Rapid reversals; overlapped Folios pushed aside in X and Y, never in Z (corrected 2026-11-30, SP-248 Q5: "Z transfer" was a mistranslation); one transaction including incidental changes. No spring rebound. |
| Scale | Centered continuous persistent presentation scale; no neighboring relocation or construction change. |
| Shelf drag in/out | Auto-expand/auto-collapse designated overlay; commit successful drop only; restore state on cancel. |
| Shelf reorder | Persistent manual slot; default most-recently-shelved first; one undoable operation. |
| Organize | Explicit preview/options as applicable; actual dimensions, organic compact arrangement; one transaction, no resize/shelve. |
| Change the Bar | Re-evaluate actual frontier and all volumes, not literary form or readiness; no forced reclassification. |
| Artwork selection | Preview candidate batch, commit or cancel; commit adds artwork History; restore old design as new commit. |

Organize options order None/Title/Last Modified/Created/Extent; group None/Form/Pen Name; spacing Compact/Balanced/Spacious. Shelf side selectable. Transfer undo restores original position/Z/scale/slot. Ambient activity, manuscript edits, artwork History and Keep spatial undo remain distinct domains; exact cross-domain routing follows existing History implementation.

## 3. Hall

Persistent Tell this story (context-sensitive literary commitment), pen-name tabs, destination glyph and Menu Expansion; search/Find access. Global menu: Add a Pen Name…, Add a Completed Work…, Organize…, Find…, Undo/Redo, Export Bibliography…, Inkwyn Settings…. Context: Read this Work; Return to Production… only if associated working project; Literary Information…; Edition History…; Group with…; Export Work…. Menus proposed in H12 and consolidated by closed functional gate; exact wording/availability review with real implementation.

Select/open preserved edition; drag reorganizes or deliberately groups editions; explicit group operation never rewrites source. Search preserves layout and subdues nonmatches. Pen-name switching changes bibliography/Tree identity, not scroll between works. Commit Tell freezes content/art/metadata; returning to production does not change edition. A later Tell makes new edition, not automatically grouped. Direct admission of external completed work preserves original; optional native conversion creates associated working project. Set Aside whole working manuscript to Trunk offers retain or withdraw visible Hall editions; historical record retained in either choice. Restoration does not create edition.

## 4. Arcade

Persistent Add a Story invitation, stationary bibliographic search, destination glyph, Menu Expansion. Menu: Add a Work…, New Collection…, Import Collection…, Export Collection…, Organize…, Find…, Undo/Redo, Inkwyn Settings…. Context for work/Group exposes read/resume/restart, explicit read/unread, metadata/edition and collection operations; exact inventory P. No automatic grouping or suggestion by metadata resemblance.

| Interaction | Expected result |
|---|---|
| Add work | Default one-work Group; select metadata/cover when known; missing fields allowed. |
| Drag within arch | Reorder internal work membership; preserves source. |
| Drag between arches | Move / Copy / Cancel. Copy membership only; move coherent both memberships. |
| Drag onto empty area | New individual Group/arch. |
| Deliberately converge single works | Offer named Collection/group confirmation; cancel retains prior layout. |
| Carousel manipulation | Rotate deliberately; upright covers, remember featured work. |
| Search result selection | Reveal occurrence including rotating carousel as needed; no automatic layout replacement. |
| Organize | Existing/manual/title/author/date added/last accessed/size; asc/desc; compact/balanced/spacious. Separate from internal order. |
| Export Collection | Current revision or full History independently of references only or distributable documents included. |
| Import Collection | Editable independent copy with provenance; unavailable document explicitly represented. |

Reader: open saved position or start unread. Click primary ribbon resumes. Explicit restart/read/unread. Side tabs proportionate, aggregate close marks, expand/inspect exact locations. Reading mode updates progress; Reference mode does not; Continue Reading from Here updates explicit position. Independent sessions and multiple windows where supported. Annotate, highlight, bookmark, quote/capture with exact provenance, search within source; never alter original. Reader formatting subject to source format. Citation navigation to/from appropriate source mark where supported, no manuscript editor changes.

## 5. Trunk

Persistent Discover a Story, stationary full-text search, World criteria controls, destination glyph and expansion. Menu Recompose…, Organization (Discovery/Chronological/Literary Origin), Discover Related Material…, Find…, Undo/Redo, Inkwyn Settings…. Additional required actions exposed contextually: Set Aside…, Send a Copy to the Trunk…, Retain discovery, Resume Production, Add to Mosaic (one or multiple/new), create/open/name Mosaics; exact wording and placement P. Whole-work resume preserves identity/History. Read-only exploration does not resume production. Search index update required for changed corpus; no direct storage prescription.

Scriptorium query edits auto-gather matching literary objects; nonmatches recede; clear restores default organization. Search occurrence indicators expose contextual passages; choose one to enter exact Palimpsest source state. Discovery criteria combine World identity and textual query. Recompose changes presentation not source. Pan X/Y and zoom independently of stationary Ground; semantic detail adjusts. Fit All/Focus Selection/Actual Size candidate commands for navigation. Search/criteria and working context persist. No permanent manual placement requirement in Scriptorium.

Palimpsest: open at selected occurrence/revision; read whole revision backward/forward; navigate scenes/chapters, search, compare, switch historical branches without checkout, return initial position. Select exact material and add to one/more Mosaics; view association and provenance. Multiple sessions, preserve revision and reading position, return to originating workspace. No rewrite. Large displays adjacent Mosaic, small displays switch without loss.

Mosaic: multiple persistent optionally named compositions. Click select, double inspect, drag rearrange; independent two-axis pan/zoom. Create Connection, Add Note, Remove (from Mosaic only), undo/redo/branch History. Freely define directional/bidirectional links/labels/annotations. Historical default pins exact revision; Following explicitly allows review/adopt newer revision; earlier states reproducible. World constituents conditional on performance. Ordered arrangement row-major with fine directional threads; optional narrative sequence independent of free spatial placement. No prose editing. Explicit **Begin a Story** from Mosaic starts new project with sequenced text and provenance. Mosaic remains usable and can produce further works. On successful creation disassemble, fade, transition to Keep, reform proportional tiles, resolve Folio, settle; no automatic opening of Manuscript View. Reduced-motion route directly presents correct committed Folio. If creation fails, retain original Mosaic/source, report failure, do not present phantom Folio.

## 6. Settings, navigation and lifecycle

Invoking Inkwyn Settings… opens relevant section immediately; other sections accessible; visual changes immediate; scoped Restore Defaults leaves literary and layout/artwork state alone. Navigation menu includes all four destinations and current indicator. Quiet ordinary transition; preserve workspace state and suspend hidden rendering. Startup preferences Resume previous workspace (default), Return to previous destination, Always begin in Keep. Full Awakening initial presentation only; meaningful events separate. Rest affects ambient, not clock or user operations. Reduced motion preserves functional equivalence.

## 7. Transaction and cancellation checklist

- No logical state change solely because animation finished, search changed, or environment moved.
- Aborted Shelf/Group drag returns exact pre-gesture state. Canceled form/artwork preview does not commit.
- Keep spatial gestures/Organize one reversible transaction; no manuscript History pollution.
- Hall preserved edition never overwritten by working edits. Withdraw visibility reversible, not deletion.
- Mosaic History preserves all branches. Following reference adoption cannot retroactively change old state.
- Source remains intact when copy, mark, export reference, inspect or recompose. Set Aside partial text intentionally removes it only through existing editing mechanisms.
- On inaccessible source or failed operation, show actual condition; no false source reconstruction or implied ownership.

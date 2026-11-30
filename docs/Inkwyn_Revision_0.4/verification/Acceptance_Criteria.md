# Acceptance Criteria
**Inkwyn · Revision 0.4 · Verification plan, not test results**

Every criterion below is an observable future application check. None is marked passed by the design handoff. IDs map to ruling families in the specification and Decision Register. Tests use synthetic or appropriately authorized actual project fixtures; no user source project changes required. Calibrate numerical rendering/latency limits on representative supported devices before sign-off; do not confuse design demonstrations with measured application performance. C = conditional feature gate; O = blocked by unresolved implementation detail until resolved.

## 1. Shared experience

| ID / ruling | Scenario | Pass condition |
|---|---|---|
| AC-S01 / UX-02, S02 | Navigate from each of four destination glyphs | Menu contains all four names/glyphs, current indicated; choosing another changes destination without permanent strip or context loss. |
| AC-S02 / S03–04 | First presentation, navigate away/back, return after literary change | Initial Awakening only when appropriate; ordinary visits quiet; changes reconcile; all input remains available. |
| AC-S03 / VIS-03,T07 | Inspect layers in each destination | Keep circles, Hall tree, Arcade celestial Ground; Weave above each and below Folios/arches; Trunk polygons without Weave. Ground stationary and flat. |
| AC-S04 / S04 | Hide/background then resume after clock/date change | No unnecessary hidden rendering/animation; season and celestial positions current; no forced replay. |
| AC-S05 / S04 | Simulate constrained rendering workload | Decorative detail and ambient activity yield before input/readability; persisted preferences and stable identity unchanged. |
| AC-S06 / S05 | Terminate and relaunch with each startup preference | Resume exact prior auxiliary workspace default; prior destination or Keep when selected; each independent state restored. |
| AC-S07 / S06 | Change destination setting, inspect other sections, Restore Defaults | Immediate relevant feedback; scoped reset; no artwork regeneration, layout alteration or manuscript/World/History mutation. |
| AC-S08 / S07–08 | Reduced motion, keyboard-only, touch, pointer, supported spatial input | All literary actions accessible; correct final state; color/animation not sole cue; readable contrast and accessible names. |
| AC-S09 / VIS | Light/dark across actual content and narrow/wide viewports | Runic Whimsy identity; text bounded; no environment intercepts literary hit targets; art not overwritten. |
| AC-S10 / UX-05 | Inspect existing Manuscript View behavior before/after feature integration | Existing writing behavior unchanged; no unauthorized source/storage/backend contract redesign. |

## 2. Keep and common Weave

| ID / ruling | Scenario | Pass condition |
|---|---|---|
| AC-K01 / K01–18 | Admit new and existing works, manually arrange | Finite non-scrolling Keep; local accommodation; no mandatory grid, forced shrink or automatic Shelf. |
| AC-K02 / K22 | Drag partly offscreen, overlap fully, resize window | Partial clipping and overlap permitted; complete viewport loss prevented; relative arrangement preserved where feasible; no bounce. |
| AC-K03 / K22 | Single click, double click, secondary/long press | Select foreground; open Manuscript View; context alone leaves Z-order unchanged. |
| AC-K04 / K22 | Pinch/scale one Folio | Centered independent persisted presentation scale; neighboring placement, construction, form and Z unchanged. |
| AC-K05 / K19 | Same membership in different order and coordinates | Same deterministic Ground base, not per-Folio anchors; ambient motion separate. |
| AC-K06 / K19 | Shelf/admit/retrieve, cancel transfer | Only committed membership changes recompose; canceled transfer preserves base; empty profile distinct; smooth transformations. |
| AC-K07 / K19 | Resize viewport, observe drift/rotation/breathing over time | Circular integrity, independent articulated elements, bounded seeded tether, intermittent rest. |
| AC-K08 / K20 | Inspect Weave network at intersections, both themes | Actual nodes distinct from crossings; mostly loops, occasional termini; stable over-under and upper-on-lower localized shadows; uniform theme teal/magenta. Writer visual sign-off required, not prior failed demo. |
| AC-K09 / K20,T07 | Select/drag/rummage/release in Keep, Hall, Arcade | Localized disturbance, coherent graceful propagation and attenuation; no spring rebound, resting Folio displacement, or semantic association. |
| AC-K10 / K21 | Create works in all three forms | Notches 2/1/0; nascent 3:2; target geometric maturity 2:3, clean mature edge; completion independent of literary readiness. |
| AC-K11 / K21 | Cross 5k/30k/50k target, separately cross suggestion thresholds | Default maturity correct; suggest novella at 17.5k, novel at 50k; never automatically change form; Tell always available. |
| AC-K12 / K21 | Dismiss suggestion, change intended form, change maturity target | Dismissal persists until classification changes; target change reconciles frontier/volumes, does not implicitly classify. Exact volume mapping O-01. |
| AC-K13 / K21 | Grow, shrink, revisit same extent on different device scales | Same deterministic logical pixel sequence; reverse shredding, no dependence on physical pixels; same end state regardless of intermediate animation. |
| AC-K14 / K21 | Exceed mature envelope, grow and then shrink additional volume | Darker foreground accretion, slight downward offset preserving top edge/horizontal alignment, anticipatory notch, completed volume retires behind; reverse brings layer forward; one selectable Folio. O-01. |
| AC-K15 / K21 | Large edits across multiple Folios, interrupt return animation | Concurrent bounded reconciliation; input available; final frontier reflects actual content; reduced motion equivalent. |
| AC-K16 / K22 | Rummage overlapping objects | Overlapped Folios pushed aside in X and Y to make room — **never a Z change** (corrected 2026-11-30, SP-248 Q5: "Z transfer" was a mistranslation); one reversible gesture; no rigid spring physics. |
| AC-K17 / K22,K24 | Organize varied scales/count with order/group/spacing options | Organic compact arrangement using actual bounds; minimizes overlap, allows overflow overlap; no auto resize/shelf; one undo transaction. |
| AC-K18 / K23 | Select left/right Shelf, drag near designated region, cancel then commit | Overlay expands/collapses without reflow, no membership on cancel, successful transfer changes membership only once. |
| AC-K19 / K23 | Shelf multiple, reorder, scroll, retrieve earlier work | Most recent placement first by default, persistent manual order, common nominal scale, all retrievable; actual maturity/art retained; previous Keep scale restored. |
| AC-K20 / K23 | Undo/redo drag, scale, Z, Shelf transfer/reorder, rummage and Organize | Exact before/after position/Z/scale/slot and incidental effects; one gesture transaction; manuscript History unaffected. |
| AC-K21 / K23 | Change shelved content externally through supported mechanism, retrieve | Reconcile actual growth visibly upon retrieval, no loss of identity. |
| AC-K22 / K24 | Scale title/art across tiers | Title within boundary, art dominant, pen name/word count/chapters/scenes appropriate; other info through inspection. |
| AC-K23 / K24 | Generated/Glyph/Cover modes, preview cancel/commit, restore historical art after generator update | Only commits recorded; canceled unchanged; restore new entry; actual committed appearance preserved; independent artwork seed; travels with work. |

## 3. Hall

| ID / ruling | Scenario | Pass condition |
|---|---|---|
| AC-H01 / H01,H08 | Switch pen names, inspect coauthored work | One Bibliography World, distinct tabs/tree identities, no duplicate underlying work, equal status. Arcade World separate and Worldbuilder-accessible. |
| AC-H02 / H10–12 | Scroll bibliography, group editions, search and organize | Regular layout, deliberate groups/overlap/carousel, no arches or attached fruit; tree/Weave fixed; search preserves organization. |
| AC-H03 / H11 | Authored and coauthored short/long works | Distinct singular/interwoven edge/corner ornaments, no merit ranking or collaborator-count complexity, central art unchanged. |
| AC-H04 / H09 | Tell geometrically immature work, then revise working manuscript | Hall edition preserves exact original content/title/art/credited metadata; no publication or readiness tied to word count. |
| AC-H05 / H09 | Return to Production, Tell again, group explicitly | Same working manuscript History; second distinct preserved edition; no auto overwrite or grouping; read original. |
| AC-H06 / H12 | Directly admit completed external work, optionally convert later | Original remains independently readable; associated working project created only on conversion; provenance; no unsupported fidelity claim. |
| AC-H07 / T01.2 | Set Aside previously told work twice (retain/withdraw options) | Both choices preserve committed record; visibility reversible without new edition. |
| AC-H08 / H13 | Generate trees for distinct pen names, rename, add works, resize portrait/landscape | Stable distinct identity independent of mutable title/membership; whole silhouette incl. roots, no distortion/clipping; no requirement for knotwork. |
| AC-H09 / H13 | Advance simulated test date through year and change hemisphere | Continuous bud/bloom/leaf development, full canopy, individual varied autumn changes/fall, dormant winter, actual clock reconciliation. No productivity dependence. |
| AC-H10 / H13 | Observe periodic breeze in each season | Hierarchical branch movement, attached foliage follows, independent flutter, actual detach sites, winter sway/shiver, coherent attenuation and stillness; not perpetual oscillation. |
| AC-H11 / H13 | Tell contribution in each season | Brief appropriate root→branches→foliage awakening then rest; underlying structure unchanged. |
| AC-H12 / H13.15 | Adjust prominence/detail/activity/rest, return after elapsed dates | Immediate feedback; tree stays recognizable; calendar evolution continues through rest; Folios readable. |
| AC-H13 / H13.14 | Review visual rendering with writer | Natural detailed tree, taper, bark, intricate roots/foliage, individually articulated primitives. Prior procedural study accepted only with refinements. |

## 4. Arcade and shared reading

| ID / ruling | Scenario | Pass condition |
|---|---|---|
| AC-A01 / H03,A01 | Import single work; group many; scroll | Default single-work arch; arches scroll with Groups, stay upright/nonoverlapping; Ground/Weave fixed. No independent arch drift. |
| AC-A02 / H03 | Grow/shrink Group beyond width/exposure threshold | Graceful overlap↔radial carousel; upright covers, deliberate rotation; foreground restored; thresholds device adaptive. |
| AC-A03 / H04 | Drag between arches, choose Move/Copy/Cancel; reorder within | Correct memberships and coherent History; no underlying duplicate/delete; cancel unchanged. |
| AC-A04 / H04 | Create named collection by deliberate convergence; drag to empty area; organize | Name confirmation as applicable; new single-work arch; explicit reflow/order/spacing; persistent arrangement. |
| AC-A05 / H03 | Export all four combinations of two independent choices, import independently | Current/full history and reference/include documents independent; independently editable copy, provenance, rights respected, no dependency; missing documents explicit. |
| AC-A06 / H04 | Search author/title/collection, choose off-front match | Nonmatches subdued, arrangement retained, carousel rotates to relevant occurrence. Reader full-text search distinct. |
| AC-A07 / H05–06 | Import cover, no cover, landscape cover, similar metadata/translation | Fallback cover→page→generated metadata; original proportions; editable metadata, unknown fields allowed; no automatic grouping/suggestion. |
| AC-A08 / H05 | Unread, read, resume, restart, toggle read/unread | Appropriate progress ribbon or absence; resume exact saved position, explicit restart. Completion ribbon treatment P. |
| AC-A09 / H05 | Add bookmarks/highlight/annotation/citation near same location | Proportional tabs aggregate and expand, exact individual marks and sources retained. |
| AC-A10 / H05–06 | Open same work in two occurrences, read vs reference, Continue Reading from Here | Shared personal reading state for same edition; independent session nav; Reference preserves progress until explicit promotion. Not ordinary collection export. |
| AC-A11 / H06 | Open several supported documents, annotate and navigate to marked passages | Read-only sources unchanged; persistent annotations/History, correct source links; multiple sessions/windows as supported; explicit unavailable/unsupported access. |
| AC-A12 / A02 | Validate Sun/Moon using reference dates/coordinates and trusted ephemeris fixtures | Accurate actual positions/phases/horizon and seasonal dawn/dusk to agreed tolerances; offline computation. O-07; no demo slider accuracy claim. |
| AC-A13 / A02 | Test midnight, twilight, daytime Moon, Moon below horizon, polar and DST cases | Coherent celestial state and illumination; no fixed 6–18 assumption; fallback explicitly simplified without reference. |
| AC-A14 / A02.5 | Evaluate existing star catalogue/library | C-01: include only if inexpensive; otherwise omit accurate constellation claim; no new astronomy app scope. |
| AC-A15 / A02.6–8 | Exercise generalized renderer with test multi-body environment | Can represent several bodies/illumination without assuming Earth-only interface. World authoring/real alien astronomy deferred. |
| AC-A16 / A03 | Toggle dark/light at noon/midnight, illumination/shadow/rest | Theme independent, covers/text readable, lighting direction coherent; rest resumes current celestial state. |

## 5. Trunk, search, Palimpsest and Mosaic

| ID / ruling | Scenario | Pass condition |
|---|---|---|
| AC-T01 / T01–02 | Set Aside complete and unfinished works, retrieve | Both admissible; identity, art, construction, target, History, World links preserved; no deletion or new identity. |
| AC-T02 / T02 | Set Aside passage vs Send Copy vs discover removed text | Intentional removal via existing History; copy leaves source; read-only discovery; deliberate persistent entries, no massive duplicate objects. |
| AC-T03 / T03 | Search multiple phrases within one substantial Folio | One parent object with distinct occurrence contexts; preserve frontier, not one representative quotation. |
| AC-T04 / T04,T14 | Pan/zoom independently, query matching offscreen content | Entire corpus searched, matches automatically gather, nonmatches depart; Ground fixed, no Weave, no source mutation. |
| AC-T05 / T05 | Admit/remove/modify known text, interrupt/rebuild index | Current searchable corpus equivalent after incremental/full rebuild; stale or inaccessible sources explicit; derived index not authority. |
| AC-T06 / T05.1 | Keyword fixture with garden/gardens, woman/women, color/colour | Ordinary, optional morphology, `?` one char and `*` zero/more within word work; wildcard results deterministic; no regex dependency. |
| AC-T07 / T05.1 | Quote fixtures `No, thank you.` / `No thank you.` / `Why?` / `don't` / `well-being` | Punctuation-sensitive quoted match; no silently discarded punctuation; literal/operator distinction per finalized grammar (O-08). |
| AC-T08 / T05.1 | Boolean AND/OR/NOT and nested parentheses, invalid input | Correct combinations and scope, clear parse errors under finalized grammar; no silent reinterpretation. |
| AC-T09 / T11 | Deleted passage on inactive branch of active, shelved, dormant and told projects | Discover without source name or branch activation; correct original work/revision/branch/span and context. |
| AC-T10 / T11.3 | Identical inherited passage across hundreds of states, independently written identical words, variants | Consolidate ancestral duplicates with all provenance; distinguish independent text and meaningful alternatives; no snapshot explosion. |
| AC-T11 / T06 | Default Discovery, chronological/origin/recompose, shared character/location/timeline and unrelated name collisions | Weighted relational/lexical/chance exploration; actual identity not names; no new World relationships; presentation only. |
| AC-T12 / T06.3 | Combine World object criterion with quoted keyword expression | Correct intersection, independent selectable criteria; preserve query/session. |
| AC-T13 / T12 | Open historical occurrence; read backward/forward through chapters/full revision; compare branches | Correct complete revision context, return initial discovery position, no branch checkout or rewrite. |
| AC-T14 / T12–13 | Read several works for long session, switch among multiple Mosaics, reopen app | Each revision/position preserved; large display side-by-side, small display switching; origin search/context intact. |
| AC-T15 / T08–10 | Accumulate candidates across searches and sessions into multiple named/unnamed Mosaics | Persistent independently usable compositions; same source in multiple, original unchanged. |
| AC-T16 / T08.3 | Add World constituents with representative graph size | C-02: maintain responsive interaction; reference, lazy details, bounded traversal; if not feasible defer rich integration explicitly. |
| AC-T17 / T10 | Move tiles, add notes and directional/bidirectional named/unnamed links | Persistent free layout, no predefined taxonomy; conceptual relationships don't modify World canon or prose. |
| AC-T18 / T10.2 | Edit composition, restore earlier state and branch | Full branching History, retain both branches; creation link to exact state; pan/zoom/selection/ambient not historical edits. |
| AC-T19 / T10.3 | Rewrite source in Manuscript View after adding historical/following references | Historical pinned, following offers newer revision review/adoption, previous Mosaic states reproducible; unavailable/ambiguous continuity surfaced. |
| AC-T20 / T09.1 | Attempt editing prose in Trunk, Palimpsest and Mosaic | No prose rewriting controls; resume/create in Keep then Manuscript View; conceptual annotations allowed. |
| AC-T21 / T09.3,T15 | Order tiles in irregular rows, reorder sequence, move free layout independently | Fine directional threads including row wrap; explicit order independent of spatial proximity; relative tile extent retained. |
| AC-T22 / T09.5 | Begin a Story from sequenced Mosaic, repeat to create another | New independent manuscripts in specified order; original Mosaic/source unchanged; original chronology plus new incorporation/provenance and History; relevant World links without duplication. |
| AC-T23 / T15 | Observe successful creation transition, interrupt, enable reduced motion | Disassemble/fade → Keep reveal → reform proportional ordered tiles → actual construction frontier/art/notches/volumes → settle; correct final state and no compulsory wait. |
| AC-T24 / T15 | Simulate commit failure/cancel | No phantom Folio or damage to source/Mosaic; report failure; existing transaction recovery verified. |
| AC-T25 / T14 | Zoom through overview/normal/detail, pan two axes, switch Mosaics | Ground/controls unaffected, semantic links move with tiles, readable level of detail, independent viewport restoration and accessible controls. |

## 6. Test fixtures and evidence expectations

Minimum fixture matrix: empty surface; single work; heavily overlapping/overflow Keep; three forms at below/at/above maturity and reclassification thresholds; multiple volume layers; multiple pen names/coauthored editions; external completed source; Arcade Groups from one through carousel transition; missing/access-restricted source; several independent reading sessions; Trunk full-text punctuation/wildcard/Boolean corpus; common-ancestry and independently identical historical paragraphs; abandoned branches; multiple Mosaics sharing references, with source edits and branching Mosaic History. Use representative project sizes and large histories, not just toy datasets. Validate compact phone, tablet, desktop and other supported platform classes with actual supported input, both themes and reduced motion. Record actual measurements (input latency, frame pacing, memory/index build/query costs, long-session behavior) and agreed limits before declaring acceptance. Conditional C-01/C-02 explicitly pass or defer with evidence. Archive failures and remediation; never mark a prototype screenshot as a production acceptance test.

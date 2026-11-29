# Developer Tunable Register
**Inkwyn · Revision 0.4**

Approved design calls for tunability, not an exposed slider for every constant. Only explicit numeric defaults below are approved. Prototype numerical values are illustrative and not production defaults. Suggested writer-facing controls derive from approved settings; exact granularity, UI labels, limits and factory defaults must be calibrated on devices. No persistence schema is prescribed.

## 1. Configuration levels and approved numeric values

Application defaults define initial behavior; writer preferences override exposed choices persistently; developer tunables calibrate implementation; temporary adaptation does not overwrite preferences. Restore Defaults is scoped to a section, does not regenerate artwork or alter literary/arrangement/History state. Settings take effect immediately where visual feedback is possible.

| Parameter | Default / rule | Exposure |
|---|---|---|
| Short story maturity target | 5,000 words | Per-work Change the Bar… |
| Novella maturity target | 30,000 words | Per-work Change the Bar… |
| Novel maturity target | 50,000 words | Per-work Change the Bar… |
| Short → novella suggestion | 17,500 words | Application-defined, not writer's bar |
| Novella → novel suggestion | 50,000 words | Application-defined |
| Nascent aspect | 3:2 landscape | Fixed design intent |
| Mature aspect | 2:3 portrait | Fixed design intent |
| Form notches | Short 2; novella 1 centered; novel 0 | Derived from explicit form |
| Startup | Resume previous workspace | General |
| Trunk default organization | Discovery | Trunk |
| Reference default | Historical | Mosaic per-reference choice |
| Constellation lines/names | Off, conditional availability | Arcade |

## 2. Shared and destination settings

| Section | Writer-facing approved controls / choices |
|---|---|
| General | Startup behavior: resume previous workspace / previous destination / Keep. |
| Appearance | Light/dark/system appearance, shared visual styling. |
| Accessibility | Reduced motion, contrast, magnification/interaction accommodations. |
| Keep | Ground and Weave activity, responsiveness, complexity, rest; relevant construction/presentation/Shelf preferences; Shelf side; independent Folio form, target, art and scale commands. |
| Hall | Tree prominence, botanical detail, ambient activity, rest; hemisphere; independent Weave and bibliography presentation controls. |
| Arcade | Celestial environment, geographic reference, prominence, illumination strength, shadow strength, conditional show constellations, rest; Weave and Group thresholds/presentation. |
| Trunk | Ground prominence, complexity, ambient activity, responsiveness, rest; discovery relational/lexical/random weights; search preferences including optional morphology; Mosaic presentation. |

## 3. Calibration catalogue

| ID | Domain | Parameters (range/default TBD unless §1) | Invariant |
|---|---|---|---|
| TU-01 | Common appearance | Theme colors, stroke widths, shadows (offset/softness/opacity), contrast, art optical layouts | Legible; consistent light; title bounded |
| TU-02 | Lifecycle | Awakening, ordinary transition, return reconciliation, event timing, easing, concurrency, interruption thresholds | Nonblocking; no clock freeze; reduced motion |
| TU-03 | Keep Ground | Primitive mix, weighted radii, size range, distribution/density, nested/radial detail, empty profile, line contrast | Stable membership base; independent of Folio coordinates |
| TU-04 | Ground motion | Drift tether/range, angular/radial rates/phases, breathing, rest frequency/duration, recomposition pacing | Bounded, graceful; preserve circular geometry |
| TU-05 | Weave grammar | Path length/area, density, turns/curve balance, loop/terminus/offscreen ratios, junction/cross frequency, stroke/node sizes, empty profile | No literary semantics; nodes only connections |
| TU-06 | Weave layering | Elevation, crossing order stability, localized shadow shape/offset, theme-specific teal/magenta | Over-under continuous paths; no mottling |
| TU-07 | Weave disturbance | Selection/drag/shake/release/accretion/maturation amplitudes, locality, speed/attenuation, response frequency, topology evolution | No rebound; no Folio displacement; ambient distinct |
| TU-08 | Folio logical grid | Grid dimensions, construction sequence, frontier shape, aspect interpolation, word→area mapping | Folio-relative pixels, deterministic and reversible |
| TU-09 | Construction animation | Pixel pace/concurrency by magnitude, duration bounds, stochastic timing, reconcile interruption | Actual final extent; hidden/reduced motion valid |
| TU-10 | Volume layers | Layer capacity/extent mapping (O-01), darkening, vertical offset, close-layer spacing, shadows, retire/reverse pace | Front accretion; completed behind; one selectable work |
| TU-11 | Keep arrangement | Margin/soft bounds, local admission displacement, organic spacing tiers, overlap penalty, overflow handling | No auto shelf/scale; preserve relations |
| TU-12 | Keep input | Click/double/drag thresholds, shake reversals, friction frequency, Z-transfer magnitude/propagation, scale min/max/default | Context no Z-change; one gesture transaction |
| TU-13 | Shelf | Tab/overlay width, drop zone, auto-expansion/collapse, nominal scale, stack offsets, scroll/overflow | Commit successful transfer only; exact undo |
| TU-14 | Folio details/art | Title/pen name/word count/chapters/scenes optical tiers, candidate gallery batch size, art generation parameter family | Committed appearance preserved; no semantic/environment coupling |
| TU-15 | Hall tree generator | Root/trunk/branch taper, irregularity, depth, branch angles/length, bark linework, root distribution, canopy envelope, detail LOD | Stable tree identity; whole roots/canopy contained |
| TU-16 | Seasonal schedules | Bud/blossom/leaf growth phases, density, palette paths, detachment timing, dormancy, hemisphere | Continuous date-driven; no productivity or weather |
| TU-17 | Botanical ambient | Breeze frequency/duration/direction/intensity, hierarchical flexibility, leaf flutter/shiver, petal/leaf dynamics, rest | Coherent periodic motion; actual attachment origins |
| TU-18 | Hall response | Contribution pulse stages, duration, amplitude, season-specific behavior | No permanent tree mutation or productivity score |
| TU-19 | Bibliography | Grid spacing, cover sizes, authored/coauthored border optical treatment, group overlap thresholds | Equal status; central artwork intact |
| TU-20 | Arcade Group layout | Arch width/baseline, spacing, min exposed cover area, overlap/rotation thresholds, carousel scale/orientation/easing | Arches scroll with Groups; upright covers |
| TU-21 | Reader | Ribbon/mark dimensions, clustering distance, typography/width/spacing/magnification bounds | Exact mark positions, source format respected |
| TU-22 | Celestial rendering | Sun/Moon appearance/size, projection, twilight ramp, background contrast, star visibility, shadow softness/strength | Accurate modeled state; appearance independent; no fast decorative orbit |
| TU-23 | Astronomy | Coordinate/time model and validated tolerances (O-07), fallback cycle parameters, optional catalogue LOD | No fixed sunrise claim; no network dependency |
| TU-24 | Trunk polygons | Shape weights, dimensions/nested articulations, contrast, drift/rotation/breathing/rest and optional internal convergence | Viewport-fixed, no Weave, nonsemantic |
| TU-25 | Discovery | Relative relation/lexical/random weights, candidate diversity/sampling, recompose cadence, result packing/spacing/easing | No new canon; query gathers; deterministic matching |
| TU-26 | Search performance | Index update batches, query cancellation/debounce, context window/aggregation, visible result virtualization, morphology options | Correct full-text and historical scope; no false matches |
| TU-27 | Trunk camera | Zoom limits/rates, anchor, pan behavior, fit/focus margins, semantic zoom thresholds | Ground fixed; accessible controls; independent sessions |
| TU-28 | Mosaic | Tile size mapping, row heights/packing, link routing/line style, notes/World LOD, bounded relation expansion | Sequence separate from free layout; freely defined links |
| TU-29 | Mosaic transition | Disperse distance/fade, phase duration, keep reveal, proportional reform, final constitution/settlement | Actual extent/frontier; source unchanged; nonblocking |
| TU-30 | Adaptive performance | Device detail tiers, visible work budgets, suspension thresholds, culling, profiling targets | Interaction/readability first; preferences unchanged |

## 4. Calibration process

Use real content in both appearances and compact/large viewports. Profile representative object counts and branching histories; tune responsiveness before ambient detail; evaluate reduced motion and long reading sessions. Verify actual visual result with writer before marking final artwork accepted. Record measured ranges and defaults in project engineering artifacts, not by copying demo constants. Treat performance-contingent stars/World Mosaic integration as explicit go/no-go evaluations.

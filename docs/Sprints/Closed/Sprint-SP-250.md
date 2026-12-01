---
sprint: SP-250
epic: EP-061
status: Closed
closed: 2026-11-30
platform: Apple
created: 2026-11-30
---

# SP-250 — `[Cross]` [EP-061] S5a: the Folio's glyph

**Status:** ✅ **CLOSED** 2026-11-30 (user, 2026-11-30: *"Close SP-250.  Implement SP-251"*). Active 2026-11-30 (user, 2026-11-30: *"implement SP-250.  Lets do the study."*) — Q1–Q12 and R2-Q1–R2-Q6 ruled. Planned 2026-11-30 (user: *"Plan S5"*).
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../Epics/Epic-EP-061.md) — S5. Closes **AC10** (artwork: Generated / Glyph / Cover;
candidate batches, commit or cancel; an artwork History that restores by adding an entry; a committed design survives a generator
change; artwork travels with the project — AC-K23).
**Carries:** [T-0728] the artwork store and its History (core) · [T-0729] the character generator and its colour (core; opens with
the study) · [T-0730] the automatic glyph, Another Symbol, drawing on the Folio / volumes / spine, the History browser (app).
⏩ **[SP-251] (S5b)** carries Generated Design, Cover Image ([T-0731]) and the drawn-in appearance ([T-0732]).
**Platforms:** the Mac, iPad and iPhone together. **No visionOS build.**
**Design:** `Inkwyn_Design_Architecture_Specification.md` §3.7 (K24, line 115), K21.13 (volumes share the artwork), VIS-01/VIS-02;
`Interaction_Specifications.md` (*"Artwork selection: preview candidate batch, commit or cancel; commit adds artwork History; restore
old design as new commit"*); AC-K23/K24; Tunables TU-14 (candidate batch size, art generation parameter family); Epic **Q4** (a committed
artwork is stored as a rendered image, plus its inputs); **R3** (artwork travels in the project).

**Size:** XL — the first Sprint since S1 with real core work (a new store and a generator), and a new app surface.

## What reading the code and the spec found (2026-11-30)

- **No artwork exists anywhere.** A Folio is "one quiet paper shape" (`KeepView.swift:436`, SP-247 Q3: *"the Folio before artwork
  (S5)"*). `project.json` has `literary` (form, bar) and nothing for art. The asset store (`scrivi_import_asset`) is for world-object
  images (categories, identities, personas) — not the project's own picture.
- **The seed machinery is ready.** `keep/Seed.hpp` names a DOMAIN per use *"so the construction, the arrangement and (later) the
  artwork never share a seed (K24)"*; integer-only SplitMix64, so the Mac and Linux would generate the same design.
- **An `artwork/` folder in the package travels for free.** `ProjectArchive::excluded` drops only `.cache`, `indexes` and temp
  files, so an archive carries it; a copied package carries it.
- **The spec says WHAT, not what it LOOKS LIKE.** K24 names three modes and the commit/History rules. ⚠️ It never says what a Generated
  design or a Glyph design looks like. The nearest thing in the record is Revision 0.3's *"Manuscript Identity"* — a palette, a
  genre-inspired ornamental border, a typographic treatment, a central sigil, an optional texture, optional author artwork — *"distinct
  from cover artwork … the visual identity of the creative project itself"*. ⚠️ That is design direction from a discussion, not a
  ruling — hence Q1 and Q2.
- **The Epic's own words set the default:** *"artwork she chooses when she is ready"* (Epic line 5). A work with no committed artwork
  keeps today's paper Folio (Q8).
- **Two separate undo domains are already ruled:** *"manuscript edits, artwork History and Keep spatial undo remain distinct
  domains"* (Interaction spec). So artwork is NOT on the Keep's ⌘Z (Q6).

## Questions to rule

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What a Generated design is.** | A *Manuscript Identity*: a palette (ground, ink, accent — light and dark variants), an ornamental border from a small family (ruled frame, corner flourishes, knot corners, dotted ring…), a central geometric sigil built from Runic Whimsy strokes, and an optional faint texture. The **core** turns (seed, generator version) into a design DESCRIPTION (JSON: colours, border kind, sigil strokes); the app draws it. Linux will draw the same design from the same JSON. Not illustration, not characters (VIS-02: no game-like treatment). |
| **Q2** | **What a Glyph design is.** | The writer picks ONE glyph from Inkwyn's Runic Whimsy set (EP-060's `inkwyn.*` glyphs, plus the Wyn), drawn large as the sigil; the generator supplies the palette and border around it. A candidate batch is that glyph in several palettes/borders. ⚠️ Today's set is UI glyphs (actions); if you want literary glyphs drawn for this, that is artwork for later (D-06's class) — this Sprint uses what exists. |
| **Q3** | **Cover Artwork.** | The writer supplies an image (Mac: a file panel or a drop onto the Folio Artwork… window; iPad/iPhone: Files or Photos). It fills the Folio's shape, aspect-fill and centred, never stretched; she can nudge its focus (drag) before committing. The title stays readable on a band at the foot (K24: *"title always present"*); nothing is drawn over the image itself (VIS-02). The image is copied into the package. |
| **Q4** | **The chooser.** | Folio context menu ▸ **Folio Artwork…** (already in K22.5's list) opens a panel: a Generated / Glyph / Cover switch; a batch of **6** candidates (TU-14, a tunable); **More Like These** and **New Batch**; tapping one previews it ON the Folio in the Keep; **Commit** or **Cancel**. Cancel leaves everything as it was (AC-K23). Mac/iPad: a popover beside the Folio (like Adjust Size…); iPhone: a sheet. |
| **Q5** | **Where artwork lives.** | In the package (R3): `artwork/history.json` (schema `scrivi.artwork.v1`: entries `{entryID, committedAt, mode, inputs: {seed, generatorVersion, glyph?, coverSource?}, image}`, plus `current`) and one PNG per entry, `artwork/<entryID>.png`. New ADDITIVE endpoints (R1): `scrivi_artwork_generate` (mode, seed, count → designs), `scrivi_artwork_commit` (the rendered PNG + its inputs → a new entry), `scrivi_artwork_restore` (entryID → a NEW entry copying it), `scrivi_artwork_history` (read). The project summary gains the current image's path, so a closed work's Folio needs no extra read. |
| **Q6** | **Undo.** | Commit is NOT on the Keep's ⌘Z: artwork has its own domain (ruled in the spec). Going back = the History: pick an earlier design ▸ **Use This Design** → a new entry. Inside the open chooser, ⌘Z steps back through previews (nothing committed yet). |
| **Q7** | **How art sits on a Folio.** | The art fills the Folio's CELLS — clipped by its notches and its unfinished frontier, so the construction stays legible over it; the empty envelope stays faint paper. Behind volumes show the same art, darker (K21.13). Title, pen name and word count keep their tiers over a soft scrim at the foot. |
| **Q8** | **A work with no committed art.** | Stays the paper Folio of today — no auto-generated art, no History entry. *"Artwork she chooses when she is ready"* (Epic). |
| **Q9** | **The seed.** | A fresh random seed per candidate (never the projectID — K24 *"independent of project ID"*), kept in the committed entry's inputs with the generator version. |
| **Q10** | **Surviving a generator change.** | The committed PNG is what is drawn — always. The inputs are kept so a future "regenerate in the new style" can be offered, never applied silently. A test changes the generator version and proves the Folio is unchanged. |
| **Q11** | **The spine.** | The spine takes the art: a vertical slice through the design's centre (a cover's too), title over a scrim as now. A work with no art keeps today's paper spine. |
| **Q12** | **One Sprint or two.** | One, built core-first: T-0728 + T-0729 (core, ctest), then T-0730 + T-0731 (app). If the generator's look needs more than one round of your eye, the chooser can ship with Cover + a first Generated family, and further border/sigil families go to a follow-up Task. |

## Rulings, round 1 (user, 2026-11-30: *"Q2: the current set of Runic Whimsy Glyphs speak to functions of the manuscript.  They are not appropriate for a default cover art glyph.  In this I was thinking more along the lines of a generated character, resembling, but not exactly the same as, chinese characters or japanese kanji.  Q4:  I don't want to \"choose from a fixed set\".  I don;t want the writer to choose at all.  I would prefer it if the rune auto generated and you provided the writer with the ability to change it to another randomly generated symbol.  Also the color would be randomly selected and sa unique as possible.  Q8: again, I'd like to auto generate some glyph.  Q12:  I think with these modifications you are going to need at least two sprints.  The ones I didn't mention here are accepted as recommended."*)

- **Q1, Q3, Q5, Q6, Q7, Q9, Q10, Q11 — as recommended.**
- **Q2 — Glyph is a GENERATED CHARACTER**, resembling but never exactly Chinese characters or Japanese kanji. ⛔ Not the Runic
  Whimsy set: those glyphs speak to functions of the manuscript.
- **Q4 — no chooser and no candidate batch: the writer does not choose from a set.** The symbol is generated automatically; she can
  change it to **another randomly generated symbol**. Its **colour is chosen at random, as unique as possible.** ⚠️ This departs from
  K24 / AC-K23's *"preview candidate batches"* — recorded as an Epic amendment, like SP-246's.
- **Q8 — a work gets a generated glyph automatically** (not the paper Folio).
- **Q12 — at least two Sprints** (see R2-Q6).

## Questions, round 2 (what the rulings raise)

| # | Question | Recommendation |
|---|---|---|
| **R2-Q1** | **How the character is made.** | In the core, from CJK's own grammar: a vocabulary of brush strokes (horizontal, vertical, left/right falling, dot, turn, hook), assembled into COMPONENTS, arranged in the real layouts (left–right, top–bottom, enclosure, three-part) on a square grid with balanced density. Output: stroke paths (deterministic per seed and version); the app draws them as tapered brush strokes. ⚠️ It cannot be *proven* never to match a real character (no practical check against all of Unicode); the random component mix makes a match unlikely. **First step: a study** — 24 rendered samples for your eye before anything is wired in. |
| **R2-Q2** | **"Another symbol" — is each one kept?** | Yes: each change COMMITS at once and adds a History entry (only commits create entries — K24), so a symbol skipped past is never lost; the History browser's **Use This Design** brings one back (a new entry). No preview, no Cancel — nothing to choose. |
| **R2-Q3** | **"As unique as possible" — among what?** | Among the works on this device's Keep and Shelf at the moment it is generated: the new colour is the one FARTHEST from theirs in a perceptual colour space (OKLCH), within a band that reads well in both light (parchment) and dark (forest green). The colour then travels with the work, so another device may already hold a near one; it is never changed behind her back. |
| **R2-Q4** | **When the automatic glyph is made.** | At **Begin a Story** and at **Add a Work** for a work with no artwork; and, once, for every work already on the Keep the first time this build sees it. It is written into the package as the work's first History entry. |
| **R2-Q5** | **The commands.** | Folio (and spine) context menu ▸ **Folio Artwork ▸** Another Symbol · Generated Design · Cover Image… · History…. Another Symbol keeps the mode it is in (in Generated Design it makes another design). No panel. |
| **R2-Q6** | **The split.** | **SP-250 = S5a, the glyph:** T-0728 the store and History (core); T-0729 the character generator and the colour (core, opening with the study); T-0730 the app — automatic glyph, Another Symbol, drawing on the Folio / volumes / spine, the History browser. **SP-251 = S5b, the other modes:** T-0731 Generated Design (Manuscript Identity) and Cover Image. |

## Rulings, round 2 (user, 2026-11-30: *"R2-Q1 through R2-Q6 as recommended.  Another consideration is the appearance animation.  It should appear as if it is being drawn.  .25s.  Add this to SP-251.  We may also need another core function to keep the stroke sequence in with the design seed."*)

- **R2-Q1–R2-Q6 — as recommended.** The character is built from CJK's stroke grammar in the core, opening with a 24-sample study;
  each Another Symbol commits and adds a History entry; the colour is the farthest from this device's works (OKLCH); the glyph is
  made at Begin a Story, at Add a Work, and once for works already on the Keep; Folio Artwork ▸ Another Symbol · Generated Design ·
  Cover Image… · History…; S5 split — SP-250 (this) and [SP-251].
- **The appearance animation → [SP-251]** ([T-0732]): the glyph appears as if being drawn, stroke by stroke, in 0.25 s.
- **What THIS Sprint does for it (the user's "another core function"):** the generator emits its strokes IN STROKE ORDER (CJK's
  rules: top before bottom, left before right, horizontal before a crossing vertical, enclosure closed last), and each History entry
  keeps that stroke sequence beside its seed and version — so the animation replays the COMMITTED strokes even after the generator
  changes (Q10). SP-251 adds only the read of it, if `scrivi_artwork_history` does not already return it.

## Rulings, round 3 — the studies (user, 2026-11-30: *"all three, with all suggested modifications.  chosen at random or specified by the writer in app settings (generation options)."*)

- **Three styles, all kept:** **Mixed** (study 1), **Kanji** (study 2), **Rune** (study 3, bind-rune dense). A work's style is chosen
  **at random** from its seed, or the writer sets one in **Inkwyn Settings ▸ Keep ▸ Artwork ▸ Style** (Any · Mixed · Kanji · Rune;
  default Any) → T-0730.
- **With every suggested modification:** a real-character check (Kanji and Mixed redraw any character whose components assemble a
  listed real one — hand-listed, ~85 signatures; ⚠️ no IDS data set, whose licences are GPL — see the report); Kanji: one flat
  radical, never three layers stacked; Rune: branches never cross or touch on a side, no two-stave M; quieter colours (a binding,
  not an icon: OKLCH L 0.48–0.66, C 0.05–0.11).

## Build order (once ruled)

1. **T-0728 core store:** `artwork/history.json`, commit / restore / history endpoints, the summary's current image; ctest through
   `scrivi_*` (feedback: test the boundary, not the facade), including restore-adds-an-entry and the archive round-trip.
2. **T-0729 core generator:** seeded design descriptions for Generated and Glyph; deterministic across platforms (same JSON from the
   same seed and version); a version number.
0. **The study (T-0729):** 24 generated characters in assorted colours, rendered at real Folio size — ⏸ your eye before step 3.
3. **T-0730 app:** the automatic glyph (Begin a Story, Add a Work, once for existing works), Folio Artwork ▸ Another Symbol / History…,
   drawing on the Folio (cells), its volumes and its spine; the History browser with Use This Design; Swift binding with stub parity.
5. Renders checked at real size (`ImageRenderer` PNGs) before the live pass — memory: render visual changes at real size.

## Acceptance criteria

- [x] **AC1 (T-0729/T-0730):** every work has a generated character — new, added, and already on the Keep; it resembles CJK but is
      generated; its colour is the farthest from this device's works and reads on both appearances.
- [x] **AC2 (T-0730):** Another Symbol replaces it at once and adds exactly one History entry; the strokes are stored in stroke order.
- [x] **AC3 (T-0728):** the History lists every commit across modes; Use This Design adds a new entry and destroys none.
- [x] **AC4 (T-0728/T-0729):** a committed design is drawn the same after the generator version changes (test).
- [x] **AC5 (T-0728):** artwork travels with the project: a copied package and an exported/imported archive show the same art.
- [x] **AC6 (T-0730):** the art fills the Folio's cells, behind volumes darker; the title stays readable; the spine shows the art.
- [x] **AC7:** Mac, iPad and iPhone; VoiceOver names the artwork and Another Symbol; Reduce Motion respected.

✅ Ticked 2026-11-30 (EP-061 Audit Check F-2): T-0728–T-0730, I-0378, I-0379 ✅ Verified; live passes (steps 1–6) on the Mac, iPad, iPhone.

## Progress log

- **2026-11-30 — planned** (user, 2026-11-30: *"Plan S5"*). T-0728–T-0731 filed; Q1–Q12 to rule.
- **2026-11-30 — round 1 ruled** (user, 2026-11-30: *"Q2: the current set of Runic Whimsy Glyphs speak to functions of the manuscript.  They are not appropriate for a default cover art glyph.  In this I was thinking more along the lines of a generated character, resembling, but not exactly the same as, chinese characters or japanese kanji.  Q4:  I don't want to \"choose from a fixed set\".  I don;t want the writer to choose at all.  I would prefer it if the rune auto generated and you provided the writer with the ability to change it to another randomly generated symbol.  Also the color would be randomly selected and sa unique as possible.  Q8: again, I'd like to auto generate some glyph.  Q12:  I think with these modifications you are going to need at least two sprints.  The ones I didn't mention here are accepted as recommended."*): Q2 a generated CJK-like character; Q4 no chooser — automatic, change to another, unique colour; Q8 automatic; Q12 two Sprints; the rest as recommended. R2-Q1–R2-Q6 raised.
- **2026-11-30 — round 2 ruled** (user, 2026-11-30: *"R2-Q1 through R2-Q6 as recommended.  Another consideration is the appearance animation.  It should appear as if it is being drawn.  .25s.  Add this to SP-251.  We may also need another core function to keep the stroke sequence in with the design seed."*). T-0731 → [SP-251]; T-0732 (the drawn-in appearance) filed there; the stroke sequence is kept with each entry here.
- **2026-11-30 — 🟡 ACTIVE** (user, 2026-11-30: *"implement SP-250.  Lets do the study."*). **Step 0, the study (T-0729):** `scrivi_artwork_generate` built — `keep/ArtworkGlyph.cpp`
  (strokes, components, CJK layouts, the brush outline, the OKLab colour) and `JsonDoc::setDoubleArray`; ctest `ArtworkCApiTests.cpp`
  (4 cases) + the hidden `[.artstudy]` dump. Three rounds before showing it: (1) real characters (汪 圭 林 目) and serif-like flared
  ends; (2) INVENTED lattice components, no lone component at the top, never one component twice side by side, a pressed stop
  instead of flared ends, round ends, no samples at a turn (the corner specks); (3) no two strokes on one line, teardrop dots, parts
  split only while ≥ 0.5 of the square. ⚠️ Real characters still appear now and then (休 in the study) — see the report.
- **2026-11-30 — studies 2 and 3** (user, 2026-11-30: *"Ok, lets continue the study with characters closer to kanji.  Then more
  like (but not quite) runes."*). `scrivi_artwork_generate` takes `style`: **"kanji"** — 7–18 strokes, radical-led (adds 扌 言 月 心
  火 刂), more parts; ⚠️ real characters come out more often (明, 肛, 信-like). **"rune"** — straight even cuts; first pass gave real
  runes (ᚠ ᚦ ᛒ ᚲ), so it became bind-rune dense: one stave with 3–5 branches on both sides, or two staves joined. ctest 4/4.
- **2026-11-30 — round 3** (user, 2026-11-30: *"all three, with all suggested modifications.  chosen at random or specified by the writer in app settings (generation options)."*). Built: `style` mixed / kanji / rune or random (its own seed domain, `artwork.style`); component
  labels → layout signatures → the real-character table (`kRealSignatures`; `+d` and the narrow 木 normalised — 休 and 肛 had slipped
  through); kanji: one flat radical, no third stacked layer (a branch bug let a flat part stack anyway — fixed); runes: per-side marks,
  no M; quiet colour band. ctest `[artwork]` 5/5 (new: each style when asked, all three unasked, none of the listed real signatures,
  runes straight). The three studies re-rendered.
- **2026-11-30 — built** (user, 2026-11-30: *"continue with T-0728 and SP-250"*). T-0728: the store (`ArtworkStore.cpp`, 3 endpoints, project.json's `artwork` → the summary).
  T-0730: the automatic glyph for every work without one (new, added, and once for those already on the Keep), Folio Artwork ▸
  Another Symbol / History… on Folio and spine menus (Use This Design), Settings ▸ Keep ▸ Artwork ▸ Glyph Style, the glyph on the
  Folio's grown cells (so it is revealed as the work grows, K24), volumes behind in the field darker, the spine's centre slice, the
  title at the foot on a scrim (Q7). Package-boundary check: the temp PNG handed to the core is marked `boundary-ok`.
  **Tests:** ctest 915/915; Mac interop 384/384 (×6 runs; one earlier run reported 2 issues I could not catch — not reproduced in 5
  more); iOS 41/41; check scripts clean. Folios rendered at real size (a temporary ImageRenderer, reverted).
- **2026-11-30 — live pass, first round** (user, 2026-11-30: *"On the iPad the text in the title area doesn't quite track with the rounded rectangle that is supposed to contain it.  when you change the size of the folio it \"jumps around\" sometimes putting the title outside the box entirely.  On the mac, the glyphs do not render as all."*): [I-0378] (iPad: the title out of its scrim) and [I-0379] (Mac: no glyph drawn) filed
  and fixed, 🟠. Also: entry IDs take their own prefix (`art_…`; the object provider's said `character_`). ⚠️ That change first went in
  as a self-call (a find-and-replace hit its own body) and crashed the test host on every commit — caught because the Mac run showed 2
  tests where there are 384 (a crash restart), and because `build/` had been reset to tests OFF by the Xcode build, so ctest had been
  running an 18:32 binary. Rebuilt with tests ON: ctest 915/915 (`[artwork]` 101,706 assertions — the new prefix check included),
  Mac 384/384 and iOS 41/41, no restarts.
- **2026-11-30 — re-check passed** (user, 2026-11-30: *"Steps 1-3 pass on the Mac, iPad and iPhone."*): I-0378, I-0379 ✅ Verified.
- **2026-11-30 — live pass complete** (user, 2026-11-30: *"Steps 1-6 pass on the Mac, iPad and iPhone.  6 shows the glyph only where the folio has grown is correct."*): T-0728–T-0730 ✅ Verified. **Ruled:** the glyph shows only where the Folio has grown (K24) — correct as built.
- **2026-11-30 — ✅ CLOSED** (user, 2026-11-30: *"Close SP-250.  Implement SP-251"*). T-0728–T-0730 and I-0378, I-0379 ✅ Verified, archived.

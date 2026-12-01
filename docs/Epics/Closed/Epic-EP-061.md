# Epic EP-061 — CLOSED

## EP-061: `[Apple]` **The Keep** — the launch panel: the writer's works as Folios, and the four destinations

**Status:** ✅ **CLOSED** 2026-11-30 (user, 2026-11-30: *"Fix F-1 to F-7.  Execute I-359.  I am going AFK, so you have the authorization to access github.  Commit and push until you get a green CI.  When the CI is green, close EP-061."*). Active 2026-11-29 (user, 2026-11-29: *"Activate EP-061.  Plan S1"*); S1 = [SP-245] (✅ Closed 2026-11-29); S2 = [SP-246] (✅ Closed 2026-11-29); S3 = [SP-247] (✅ Closed 2026-11-30) + [SP-248] (✅ Closed 2026-11-30); S4 = [SP-249] (✅ Closed 2026-11-30); S5 = [SP-250] (✅ Closed 2026-11-30) + [SP-251] (✅ Closed 2026-11-30); S6 = [SP-252] (✅ Closed 2026-11-30) + [SP-253] (✅ Closed 2026-11-30). Created 2026-11-28 (user: *"Q1-Q8 as recommended, draft the Keep Epic."*).
**Goal:** The first thing a writer sees is the Keep: every work she is writing, as a Folio whose shape shows its form and how
far it has grown, freely arranged, with a Shelf to rest works on and artwork she chooses when she is ready. From it she
begins a story, adds an existing one, opens any work in the Manuscript View, and reaches the Hall, the Arcade and the Trunk
(skeletons in this Epic). It is beautiful, quiet, and never in the way of writing.
**Date Created:** 2026-11-28
**Target Close Date:** — ([SP-228]'s TestFlight archive waits for it, Q-E1)
**Actual Close Date:** 2026-11-30

## Authority and rulings

- **Design:** `docs/Inkwyn_Revision_0.4/` — the Experience Design Architecture §1–3, §7; Interaction Specifications §1–2, §6;
  the Decision Register; the Tunables; Acceptance Criteria §1–2. The spec's AC IDs are cited as `AC-Kxx` / `AC-Sxx`.
- **Integration inventory:** [`../Scrivi_Keep_Integration_Inventory_v0_1.md`](../../Scrivi_Keep_Integration_Inventory_v0_1.md)
  — what exists, what is missing, and rulings R1–R5 and Q1–Q8 (user, 2026-11-28), in short:
  - **R1** existing contracts unchanged; new additive `scrivi_*` endpoints and schema fields allowed. **R3** form, bar and
    artwork travel in the project; position, scale, Z and Shelf slot stay on the device. **R4** Apple first, Linux adopts
    after (its own Epic). **R5** the Keep is the launch panel; Hall, Arcade and Trunk are skeletons.
  - **Q1** the Keep is the landing window; projects open in their own windows (Mac) / over it (iOS). **Q2** the core owns the
    Keep store. **Q3** the core keeps a project word total. **Q4** a committed artwork is stored as a rendered image (plus
    its inputs). **Q5** Ground and Weave last, after a crossing-fidelity study the user rules on. **Q6** skeletons show name,
    invitation and an empty surface; no Tell / Set Aside in the Keep yet. **Q7** iPhone: the same model at a smaller scale.
    **Q8** the first launch admits the projects this device already knows, placed by Organize.
- **Unchanged:** the Manuscript View (AC-S10), package identity, existing schemas and endpoints.

## Acceptance Criteria

Mac, iPad and iPhone unless a criterion says otherwise.

- [x] **AC1 — Destinations.** The current destination's glyph opens a menu of all four (Keep, Hall, Arcade, Trunk), the current
      one marked; choosing another navigates; no permanent strip (AC-S01). The Hall, Arcade and Trunk are skeletons per Q6.
      Destination glyphs are provisional (D-06). ✅ [SP-246] AC1, T-0712 (Audit Check F-1, 2026-11-30).
- [x] **AC2 — The Keep is the launch panel.** It replaces today's landing on every Apple platform; Begin a Story creates and
      admits a work; Add a Work… opens or imports one (Open, Manuscript, Scrivener, Archive); cancelling leaves the Keep
      unchanged. The first launch admits the device's known projects (Q8). No disk scan (UX-04). ✅ [SP-246] AC2, AC3, T-0713, T-0714 (F-1).
- [x] **AC3 — A Folio for every work, without opening it.** Title (always within its boundary), pen name, word count and, at
      larger scales, chapters and scenes — read through one cheap core call per project (Q3), measured by file reads
      (AC-K22).
- [x] **AC4 — Form and the bar.** Short story / novella / novel chosen by the writer: notches 2/1/0, nascent 3:2 → mature 2:3;
      default bars 5k/30k/50k; suggestions at 17.5k/50k, dismissible, never applied; Change the Bar… (AC-K10–K12).
- [x] **AC5 — Growth.** The Folio's frontier is a deterministic function of the work's identity, form, words and bar — the
      same on every device and scale; growth accretes and shrinking shreds; additional volumes beyond maturity per K21.13–15
      (AC-K13–K15). O-01 settled in the Sprint that builds it.
- [x] **AC6 — Manipulation.** Select brings forward; double-click opens the Manuscript View; secondary click / long press opens
      the context menu without changing Z; drag (soft bounds, no bounce); per-Folio scale (pinch / modifier-scroll, Adjust
      Size…, Restore Default Size); Bring to Front / Send to Back; rummage (AC-K02–K04, AC-K16).
- [x] **AC7 — Shelf.** Left or right, collapsed tab / overlay that does not reflow; drag-in commits only on drop; last-in
      first; manual order; retrieval restores the prior scale; growth while shelved reconciles on retrieval (AC-K18, K19, K21).
      ✅ [SP-249] T-0725, T-0726; [I-0376] (F-1).
- [x] **AC8 — Organize….** Order / group / spacing; an organic compact arrangement from actual bounds; one undo (AC-K17). ✅ [SP-249] T-0727; strewn, not rows: T-0716 (F-1).
- [x] **AC9 — Spatial undo.** Every deliberate Keep operation is one undoable, redoable transaction, separate from manuscript
      History (AC-K20). ✅ [SP-248] — every operation that exists; the Shelf's transfer and reorder register with it when S4 builds them.
- [x] **AC10 — Artwork.** Generated / Glyph / Cover; candidate batches, commit or cancel; an artwork History that restores by
      adding an entry; a committed design survives a generator change; artwork travels with the project (AC-K23).
      ✅ **Amended 2026-11-30 ([SP-250] round 1):** no candidate batch and no chooser — the artwork is generated automatically and
      the writer may change it to another (Another Symbol); Glyph is a generated CJK-like or rune-like character. Met: [SP-250], [SP-251].
- [x] **AC11 — Ground and Weave.** The membership-seeded circular Ground and the elevated Weave, ambient and responsive, per
      K19–K20, after a crossing-fidelity study the user signs off (Q5; AC-K05–K09).
- [x] **AC12 — Startup and Settings.** Resume previous workspace (default) / previous destination / always the Keep; a Keep
      Settings section (Ground, Weave, responsiveness, complexity, rest, Shelf side) with its own Restore Defaults
      (AC-S06, S07).
- [x] **AC13 — Accessibility and motion.** Every gesture has a command; keyboard reachable; reduced motion shows final states;
      rendering stops while hidden; input never waits for an animation (AC-S02, S04, S08).
      ✅ Met across the Sprints (Audit Check F-3): a command for each gesture — the context menu's Bring to Front / Send to Back /
      Adjust Size… / Place on Shelf beside drag, pinch and rummage ([SP-248], [SP-249]); Reduce Motion shows final states — glide,
      Shelf morph, glyph draw-in, Awakening, Ground and Weave ([SP-248]–[SP-253]); nothing drawn while hidden ([SP-252] T-0736);
      input never waits — the Awakening ends on a click, drag or key ([SP-252] T-0740); VoiceOver names the artwork ([SP-250] AC7).
- [x] **AC14 — Tests and CI.** Boundary tests through `scrivi_*` for every new endpoint (ctest), interop and iOS tests for the
      Keep model, live passes on Mac, iPad and iPhone; CI green.
      ✅ Every Sprint's ctest, Mac interop and iOS runs and live passes; CI green on `11b1a77`: ScriviCore CI run 46564819036 (4/4 jobs, sanitizers included), Scrivi Linux App CI run 46564819124 (2/2, the I-0359 ASan indent smoke included); Scrivi Apple CI green on the SP-253 push (run 46563632406; path-filtered on `11b1a77`).

## Sprints (S1–S6 created)

| # | Sprint | Carries | Notes |
|---|---|---|---|
| S1 = [SP-245] ✅ Closed | `[ScriviCore]` The Keep's core | the Keep store (device-local, Q2), the project summary with a kept word total (Q3), form / bar / suggestion fields, the Folio construction function (O-01), the Organize algorithm | All boundary-tested; no UI. |
| S2 = [SP-246] ✅ Closed | `[Apple]` The shell | AC1, AC2, AC12 (startup): the four destinations, the skeletons, the Keep replacing the landing, Begin a Story / Add a Work, Q8; AC6's drag and AC8's arrangement brought forward (T-0716, T-0717) | Static Folio placeholders allowed until S3. |
| S3 = [SP-247] ✅ Closed + [SP-248] ✅ Closed | `[Apple]` Folios | AC3–AC5 (SP-247); AC6's rest, AC9 (SP-248) | Split (SP-247 Q1): the Folio itself, then handling it — scale, Z, rummage, spatial undo. |
| S4 = [SP-249] ✅ Closed | `[Apple]` Shelf and Organize | AC7, AC8; the Shelf's entries in AC9 | No core change: the Shelf ops and Organize's options exist (SP-245). |
| S5 = [SP-250] ✅ Closed + [SP-251] ✅ Closed | `[Cross]` Artwork | AC10 (amended 2026-11-30) | SP-250: the generated character (automatic, Another Symbol, unique colour), artwork store + History. SP-251: Generated Design, Cover Image, the glyph drawn in (0.25 s). |
| S6 = [SP-252] ✅ Closed + [SP-253] ✅ Closed | `[Cross]` Ground and Weave | AC11, AC12 (Keep Settings), AC13 | SP-252: the crossing study (Q5), the Ground, the Awakening (T-0740), Keep Settings. SP-253: the Weave. The Birth ceremony (O-04): open past EP-061 (SP-252 Q10 (b)). |

Each Apple Sprint covers the Mac and iOS together, as EP-055/EP-060 did. AC13 and AC14 run through every Sprint.

## Questions for the user

- **Q-E1 — TestFlight. ✅ Ruled:** the testers get the WHOLE app — every panel and all its artwork — and judge its look, feel
  and appeal as well as its features (user, 2026-11-28: *"Actually, my goal is to present the whole app with all the artwork and all the other panels to the "testers".  They will be evaluating both the features of Inkwyn and its look and feel and appeal."*). [SP-228] waits for this Epic, S6 included. ⚠️ **"All the other panels"
  reaches past R5 (Hall, Arcade, Trunk as skeletons) — see Q-E3.**
- **Q-E2 — Folio birth. ✅ Ruled:** no interim animation (user, 2026-11-28: *"there is no "for now" let's not spend effort on an animation that we will not use."*). Until the real Birth ceremony (O-04) is designed and
  built — with the Weave, in S6, since the spec draws it from the Weave — a new Folio simply appears.
- **Q-E3 — ✅ Ruled: built out, not skeletons** (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*). **R5 amended:** the Keep is still the launch panel, and
  this Epic still builds the four-destination shell (AC1) — but the Hall, the Arcade and the Trunk are each built out in their
  own Epic, [EP-063], [EP-064], [EP-065], and [SP-228] waits for all four. Until each is built, its destination shows the
  Q6 placeholder (name, invitation, empty surface).

## Out of scope

The Hall ([EP-063]), the Arcade ([EP-064]) and the Trunk ([EP-065]) beyond the shell; Tell this story / editions; Set Aside;
Bibliography and Arcade Worlds; the history-retention revisit (R2, its own Epic); the Linux Keep (its own `[Linux]` Epic, R4).

## Scope Notes

- 2026-11-28 — drafted from Revision 0.4 and the integration inventory.
- 2026-11-28 — Q-E1 and Q-E2 ruled; Q-E3 raised. The history retention revisit → [EP-062] (backlog).
- 2026-11-28 — Q-E3 ruled: the other three destinations are built out in EP-063–EP-065; SP-228 waits for all four.
- 2026-11-29 — 🟡 Active; S1 = [SP-245] planned (T-0707–T-0711).
- 2026-11-29 — S1 [SP-245] ✅ Closed (CI ✅ on `45a8de8`); T-0707–T-0711 🟠 Not Verified. Next: S2.
- 2026-11-29 — S2 = [SP-246] planned (T-0712–T-0715) (user, 2026-11-29: *"Plan S2"*).
- 2026-11-29 — [SP-246] rulings that amend this Epic: **Q1 amended** — the Mac's Keep need not stay open behind a project window (today's lifecycle, unless that impedes performance); **the destination glyph is the Menu Expansion** and the four destinations are items in it (departs from Interaction §1 / UX-03); **only Begin a Story and Add a Work… admit** — opening a work does not (user, 2026-11-29).
- 2026-11-29 — S2 = [SP-246] 🟡 Active and built; Q11 investigated — rummaging (K22.6) moves no neighbour, so admission uses TU-11's "local admission displacement" instead (a capped jostle).
- 2026-11-29 — [SP-246] live passes ✅ (steps 1–11); the seeded rows rejected as a grid (K22.7). **Organize now strews** the works across the surface, overlapping only when they cannot lie apart ([T-0716], amends SP-245 Q9 / T-0711); **dragging** brought forward from S3 ([T-0717]; its undo stays S3); a phone's default Folio is 2× (user, 2026-11-29).
- 2026-11-29 — S2 [SP-246] ✅ Closed (user, 2026-11-29: *"We should not hold the tasking as dependent on the CI pass.   I don't want to stop moving forward because the CI step hasn't completed yet."*); T-0712–T-0717 ✅ Verified. Next: S3.
- 2026-11-29 — T-0707–T-0711 ✅ Verified (user, 2026-11-29: *"yes.  please mark T-0707 to T-0711 as verified.  Start planning S3"*). S3 = [SP-247] planned (T-0718–T-0723); its Q1 proposes splitting it in two.
- 2026-11-29 — [SP-247] 🟡 Active and built, Q1–Q11 as recommended (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*); **S3 split** (Q1): [SP-248] carries scale, Z, rummaging and spatial undo (T-0721–T-0723).
- 2026-11-30 — [SP-247] live passes amended the Folio (user, 2026-11-29/30): notches drawn as clean Vs; **the grid is 48 × 72, nascent 48 × 32** (amends SP-245 Q7); further volumes stand **behind** the primary in the work's own form, each **two cells** right and down (departs from K21.13's horizontal alignment), growing one at a time, **at most six**, past six the middle shown as an **ellipsis** and the hindmost always the last volume, building in a cycle (amends SP-245 Q8); a suggestion is a **ghost apart from the work**, gone when dismissed; *"N × its bar"* in the menu. The faint 3:2 envelope of an empty work accepted.
- 2026-11-30 — S3a [SP-247] ✅ Closed (user, 2026-11-30: *"I accept the faintly drawn 3:2 shape for a work with no words.  I committed and pushed.  You can close SP-247."*); T-0718–T-0720 ✅ Verified; AC3–AC5 met. Next: S3b [SP-248].
- 2026-11-30 — S3b [SP-248] 🟡 Active and built, Q1–Q4 as recommended (user, 2026-11-30: *"Q1-Q4 as recommended, implement SP-248"*): scale, Z, rummaging and spatial undo; ⏳ live passes.
- 2026-11-30 — [SP-248] Q5: **rummaging pushes neighbours aside in X and Y, never Z** (user, 2026-11-30: *"Q5 as recommended, implement it.  The other language was an error.  At no time was the rummage intended to be a Z transfer.  In fact, it was specifically ruled (and apparently mis translated) to not alter in the Z-axis at all."*); AC-K16 corrected in the design. T-0723 ✅ Verified.
- 2026-11-30 — [SP-248] T-0721–T-0723 ✅ Verified; **T-0724 filed** — Folios glide to where the Keep puts them (user, 2026-11-30: *"(a) as recommended, implement it"*).
- 2026-11-30 — S3b [SP-248] ✅ Closed (user, 2026-11-30: *"I can verify this live pass on both platforms.  I committed and pushed.  Close of SP-248 is authorized."*); T-0721–T-0724 ✅ Verified; AC6 and AC9 met. **S3 complete.** Next: S4 (Shelf and Organize).
- 2026-11-30 — S4 = [SP-249] planned (user, 2026-11-30: *"Plan S4"*) (T-0725–T-0727); Q1–Q8 to rule.
- 2026-11-30 — S4 [SP-249] ruled (the Shelf is a bookshelf of spines over the Keep's edge, never hidden) and 🟡 Active (user, 2026-11-30: *"Q9: as an overlay.  approved.  Q14: as recommended."*); built — one core addition, `shelvedAt`.
- 2026-11-30 — S4 [SP-249] ✅ Closed (user, 2026-11-30: *"checks 1-4 pass.  SP-249 closure is approved."*); T-0725–T-0727 ✅ Verified (Mac, iPad, iPhone); [I-0376] found and fixed in it; [I-0377] to the backlog.
- 2026-11-30 — S5 = [SP-250] planned (user, 2026-11-30: *"Plan S5"*) (T-0728–T-0731); Q1–Q12 to rule.
- 2026-11-30 — [SP-250] round 1 ruled; **amends AC10 / K24**: no candidate batch and no chooser — the artwork is generated automatically and the writer may change it to another; Glyph is a generated CJK-like character (not the Runic Whimsy set); a unique random colour; S5 becomes two Sprints.
- 2026-11-30 — [SP-250] round 2 ruled (user, 2026-11-30: *"R2-Q1 through R2-Q6 as recommended.  Another consideration is the appearance animation.  It should appear as if it is being drawn.  .25s.  Add this to SP-251.  We may also need another core function to keep the stroke sequence in with the design seed."*); **S5 split**: [SP-251] (S5b) created in Planning with T-0731 and T-0732 (the drawn-in appearance).
- 2026-11-30 — S5a [SP-250] 🟡 Active (user, 2026-11-30: *"implement SP-250.  Lets do the study."*); the glyph study first.
- 2026-11-30 — S5a [SP-250] ✅ Closed (user, 2026-11-30: *"Close SP-250.  Implement SP-251"*); T-0728–T-0730 ✅ Verified (Mac, iPad, iPhone); I-0378, I-0379 found and fixed in it.
- 2026-11-30 — S5b [SP-251] ✅ Closed (user, 2026-11-30: *"close SP-251"*); T-0731, T-0732 ✅ Verified (Mac, iPad, iPhone). **AC10 met** (as amended 2026-11-30). S6 (Ground and Weave) remains.
- 2026-11-30 — S6 = [SP-252] planned (user, 2026-11-30: *"Plan S6"*) (T-0733–T-0739); Q1–Q11 to rule.
- 2026-11-30 — [SP-252] round 1 (user, 2026-11-30: *"Q1-Q11 as recommended, excluding Q10.  I need to know exactly what you mean by stand in animation.  I do want animation as the view loads.  That is explicitly specified in the Awakening\"."*): Q1–Q9, Q11 as recommended; Q10 held. **The Awakening was missing from the S6 plan** → T-0740; S6 split → [SP-253] (the Weave).
- 2026-11-30 — S6a [SP-252] 🟡 Active (user, 2026-11-30: *"R2-Q1, R2-Q2 Q10 as recommended.  Begin SP-252"*); **Birth (O-04) left open past EP-061** (Q10 (b)).
- 2026-11-30 — S6a [SP-252] ✅ Closed (user, 2026-11-30: *"Close SP-252"*); T-0733–T-0736, T-0740 ✅ Verified (Mac, iPad, iPhone): the crossing signed off, the Ground, Keep Settings, the Awakening. AC11, AC12 (Keep Settings) and AC13 complete with the Weave in [SP-253].
- 2026-11-30 — S6b [SP-253] 🟡 Active (user, 2026-11-30: *"committed and pushed.  Scrivi CI is reporting failures.  Begin SP-253"*); Q1–Q8 to rule.
- 2026-11-30 — S6b [SP-253] live passes ✅ (user, 2026-11-30: *"All steps pass on mac, ipad and iphone."*); T-0737–T-0739 ✅ Verified. **AC11 met** ([SP-252] + [SP-253]); **AC12 met** (startup [SP-246], Keep Settings [SP-252] + [SP-253]).
- 2026-11-30 — S6b [SP-253] ✅ Closed (user, 2026-11-30: *"Close SP-253.  Run the Audit Check for EP-061."*); T-0737–T-0739 archived. Every planned Sprint of EP-061 is closed; Audit Check run before the Epic close.
- 2026-11-30 — Audit Check run ([`Audit-Check-20261130-EP061.md`](../../Audits/Audit-Check-20261130-EP061.md)): F-1–F-7, ruled "fix" (user, 2026-11-30: *"Fix F-1 to F-7.  Execute I-359.  I am going AFK, so you have the authorization to access github.  Commit and push until you get a green CI.  When the CI is green, close EP-061."*). AC1, AC2, AC7, AC8 ticked on their Sprints' evidence; AC13 on the Sprint evidence; [I-0359] fixed in the core (🟠 Resolved - Not Verified) and CI's configure retries its downloads; then **AC14 met** — CI green on `11b1a77`: ScriviCore CI run 46564819036 (4/4 jobs, sanitizers included), Scrivi Linux App CI run 46564819124 (2/2, the I-0359 ASan indent smoke included); Scrivi Apple CI green on the SP-253 push (run 46563632406; path-filtered on `11b1a77`).
- 2026-11-30 — ✅ **CLOSED** (user, 2026-11-30: *"Fix F-1 to F-7.  Execute I-359.  I am going AFK, so you have the authorization to access github.  Commit and push until you get a green CI.  When the CI is green, close EP-061."*). AC1–AC14 met. Carried out: the Birth ceremony (O-04, open past this Epic — SP-252 Q10 (b)); [I-0377] in the Issue backlog; [I-0359] awaits the user's verification; the Linux Keep (its own Epic, R4); the Hall, Arcade, Trunk ([EP-063]–[EP-065]); [SP-228] waits for those.

# Epic EP-064 — CLOSED

## EP-064: `[Apple]` **The Arcade** — reading, collecting and research: Collections in arches under a real sky

**Status:** ✅ **CLOSED** 2026-12-09 (user, 2026-12-09: *"Close EP-064 when CI is green"*) — A1–A15 met (A1 amended: Worldbuilder browsing is T-0805, out); CI ✅ green on `64bbe3e` (runs 48463181217 Linux App, 48463180860 ScriviCore, 48463181107 Apple). Complete 2026-12-09. Was 🟡 **ACTIVE** 2026-12-05 (user, 2026-12-05: *"As recommended, plan S1"*); S1 = [SP-267] ✅ Closed 2026-12-06; S2 = [SP-268] ✅ Closed 2026-12-07; S3 = [SP-269] ✅ Closed 2026-12-07; S4 = [SP-270] ✅ Closed 2026-12-07; S5 = [SP-271] ✅ Closed 2026-12-08; S6 = [SP-272] ✅ Closed 2026-12-08; S6b = [SP-273] ✅ Closed 2026-12-09; S7 = [SP-274] ✅ Closed 2026-12-09; S8 = [SP-275] ✅ Closed 2026-12-09. Draft 2026-12-05 (user, 2026-12-05: *"As recommended"* — the Stage 0
inventory's Q1–Q14). Proposed 2026-11-28.
**Goal:** The writer's reading has a home beside her writing. She adds the works she reads and studies, whatever she holds:
EPUB, PDF, a manuscript. Each is kept as it came, with its cover and what can be known of it. She gathers them into Collections
under arches, which she can give to someone else. She reads them in the Arcade's Reader, which remembers her place and keeps her
marks, highlights, notes and quotations, each linkable to her own work. Over it all is the actual sky of her day and place: the
Sun and Moon where they are.
**Date Created:** 2026-11-28 (Proposed) · 2026-12-05 (Draft)
**Target Close Date:** —
**Actual Close Date:** —
**Before:** [SP-228] (TestFlight) waits for it (user, 2026-11-28).

## Authority and rulings

- **Design:** `docs/Inkwyn_Revision_0.4/`:
  - the Experience Design Architecture §5 (H03–H08, A01–A03) and §7 (S01–S08);
  - Interaction §4; the Shared Interface Architecture;
  - Acceptance AC-A01–AC-A16; Roadmap stages 7, 8 and 10;
  - Decision Register C-01, C-03, D-01, O-02, O-06, O-07, O-12; Tunables TU-20–TU-23.
- **Revision 0.4 rulings** (user, 2026-11-28):
  - **R1:** existing contracts unchanged, new ADDITIVE `scrivi_*` allowed, backend logic in ScriviCore.
  - **R3:** literary state travels with the work; presentation stays on the device.
  - **R4:** Apple first, Linux after.
- **Carried from [EP-063]:**
  - Hall Q5: the Arcade's Reader is the full one, and the Hall's adopts it later.
  - Hall Q7: the radial carousel is built with the Arcade and serves both.
- **Stage 0:** [`../Scrivi_Arcade_Integration_Inventory_v0_1.md`](../../Scrivi_Arcade_Integration_Inventory_v0_1.md), its Q1–Q14 ✅
  ruled as recommended (user, 2026-12-05: *"As recommended"*):
  - **I-Q1** The Arcade World is `<appSupportRoot>/Arcade.inkwynworld`, found or created on first use, opened without a project.
    Worldbuilder reaches it from the Arcade's menu.
  - **I-Q2** Three new Arcade-only kinds: `collected` (one held edition: its documents unaltered, metadata, cover, reading state),
    `collection` (name, description, ordered member IDs, ownership) and `mark` (a bookmark, highlight, annotation, citation or
    quotation at a position in one document). A literary *work* is a relationship between editions, made only by the writer.
    ⚠️ The kind-list rule applies: `objectKindIsArcadeOnly` is an explicit enumeration read from `scrivi_list_object_kinds`, never
    restated in any language.
  - **I-Q3** Add a Work…:
    - Markdown, text, .docx and Scrivener are read through the import; EPUB and PDF are rendered as themselves; other formats are
      kept and opened by the system's viewer.
    - EPUB and .docx metadata are read in the core; PDF metadata and its first page on the platform (PDFKit), passed to the admit.
    - Cover: the book's own, else its first page, else `scrivi_artwork_generate`; the writer may override. [T-0783]'s extraction
      is absorbed here.
  - **I-Q4** Collection changes are core ops that return their inverses and write the Collection's History. A move is one call;
    one drag is one Undo.
  - **I-Q5** `arcade.json` holds the arrangement only. Collections, metadata, marks and reading state are in the World. O-12
    (cross-device reconciliation) is out.
  - **I-Q6** One shared Group presenter (overlap → radial carousel). The Hall's Groups get the carousel in the same Sprint.
    Thresholds are TU-20, set first in the live pass.
  - **I-Q7** `.inkwyncollection` (a zip) with two independent choices: current revision or full History, and references only or
    documents included. DRM-protected documents are never included and are listed with the reason. Import makes an independent copy
    with provenance; a missing document stays identifiable. Reading state, marks and arrangement are never exported.
  - **I-Q8** The Reader: EPUB in a WebKit view, paginated; PDF in PDFKit; the readable formats in the existing paged reader.
    Protected files are refused, with the reason. One window per document on the Mac; full screen on iPad and iPhone. No Google Docs,
    no reflow of fixed layouts (C-03).
  - **I-Q9** One reading state per `collected` work, shared by every appearance of it. Reading mode writes it, Reference mode never
    does, and Continue Reading from Here writes it once. Never exported.
  - **I-Q10** A `mark` carries a format-specific locator: an EPUB CFI, a PDF page and quads, or a Markdown range. Side tabs are
    clustered by a core aggregation function, which also settles I-0208's capacity-based design. Marks link to any object through
    the relationship graph (`cites` for citations).
  - **I-Q11** The sky is made in the core: (date-time, observer or none) → bodies (altitude, azimuth, phase, illumination) and the
    twilight state. Earth's provider gives the Sun and Moon; the list-of-bodies interface leaves D-01 open without a new contract.
    It is tested against fixtures from a trusted ephemeris.
  - **I-Q12** The model is Meeus's low-precision series: the Sun to about 0.01°, the Moon to about 0.3°, phases to about an hour.
    The observer is a city from the IANA zone table (carried in the core) or entered coordinates. Civil time is the device's.
    Without a reference, a cycle labelled *simplified*. Location permission is never asked.
  - **I-Q13** Stars to magnitude about 4.5 from the Yale Bright Star Catalogue (its licence confirmed in the Sprint). Constellation
    lines and names only if a permissively licensed set exists. Off by default (C-01).
  - **I-Q14** One Epic in eight Sprints; the sky's render study is ruled first. Until then, the Weave over a plain Ground. Linux is
    its own Epic after (R4).

## Acceptance Criteria

Each cites the Revision 0.4 criterion it carries.

- [x] **A1 — The Arcade World.** One World in the app-support folder, separate from the Bibliography World, created on first use,
      browsable as a World; its objects can be related to other Worlds' (H07, H08; I-Q1, I-Q2). ⚠️ **Amended 2026-12-09** (user, 2026-12-09: *"Move it out of EP-064"*): *browsable as a World* is out of this Epic. It is [T-0805], unbuilt, in the backlog with no Epic. ✅ The rest by [SP-267], its Tasks verified and live passes on the Mac, iPad and iPhone. (Ticked in error at the Audit Check's F-1, unticked, then ticked as amended.)
- [x] **A2 — Add a Work….** The original is kept unaltered. Metadata is read where the format has it, and every field is editable,
      with History; unknown fields are allowed and nothing is invented. The cover chain is the book's own, then its first page, then
      a generated cover, in its own proportions, and the writer can override it. Nothing is grouped or suggested by resemblance
      (H05, AC-A07; I-Q3). ✅ [SP-267], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A3 — Arches.** A new work has its own arch. Arches scroll with their Groups, upright, never overlapping, on a shared
      baseline; the Ground and Weave stay fixed (A01, AC-A01; I-Q5). ✅ [SP-268], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A4 — Collections.** Named, described and ordered, with History. Dragging between arches offers Move / Copy / Cancel;
      dragging within one reorders it; dropping on empty space makes a new arch; converging two works asks for a name. Nothing is
      silently duplicated or deleted, and each operation is one Undo (H03, H04, AC-A03, AC-A04; I-Q4). ✅ [SP-267] (core) and [SP-268], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A5 — The Group presenter.** Covers overlap, then a Group becomes a radial carousel as it grows, and back as it shrinks. Covers
      stay upright, rotation is deliberate, and the foreground work is kept. The same presenter serves the Hall's Groups (H03,
      AC-A02; I-Q6). ✅ [SP-269], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A6 — Organize… and Find….** Organize… orders by manual, title, author, date added, last accessed or size, ascending or
      descending, with three spacings, separate from the order inside a Collection. Find… is subtractive: non-matches recede, nothing
      moves, and a carousel turns to the chosen match (H04, AC-A04, AC-A06). ✅ [SP-268]; the carousel turn [SP-269], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A7 — Export Collection… and Import Collection….** All four combinations of the two choices; an independent copy with
      provenance; rights respected; missing documents shown as missing (H03, AC-A05; I-Q7). ✅ [SP-270], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A8 — The Reader.** EPUB, PDF and the readable formats, read-only, with search, magnification and typography where the format
      allows. Several works open at once, in their own windows where the platform has them. Protected or unsupported files are
      refused, with the reason (H06, AC-A11; I-Q8; C-03). ✅ [SP-271], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A9 — Reading state.** A progress ribbon, or none if unread. Resume, restart, and explicit read/unread. One state for every
      appearance of a work. Reference mode keeps it, and Continue Reading from Here updates it (H05, H06, AC-A08, AC-A10; I-Q9). ✅ [SP-271], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A10 — Marks.** Bookmarks, highlights, annotations, citations and quotations at exact positions, with History. Side tabs sit in
      proportion to position and cluster like the timeline's dots, expanding to each exact mark. A mark links to any object, and its
      source is never altered (H05, H06, AC-A09, AC-A11; I-Q10). ✅ [SP-272] and [SP-273] (links), their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A11 — The actual sky.** The Sun's and Moon's positions, phases and twilight from the date, time and an optional reference,
      offline and to the agreed tolerances against ephemeris fixtures. Midnight, twilight, the Moon by day and below the horizon,
      polar and DST cases are coherent. Without a reference, the cycle is labelled *simplified*. The renderer can draw several bodies
      (A02, AC-A12, AC-A13, AC-A15; I-Q11, I-Q12). ✅ [SP-274], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A12 — Stars, if cheap.** Bright stars from a free catalogue, or none and no claim of accuracy. Constellation lines only with
      a licensed set. Off by default (A02.5, C-01, AC-A14; I-Q13). ✅ [SP-274], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A13 — The celestial Ground drawn.** A render study is ruled first. Light changes continuously from dawn to day, dusk and night,
      with soft shadows on the arches, independent of light/dark mode. Covers and text stay readable. Rest stops the animation but not
      the astronomy (A03, AC-A16; I-Q14). ✅ [SP-274] (the render study) and [SP-275], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A14 — Settings ▸ Arcade.** Celestial Environment, Geographic Reference, Celestial Prominence, Illumination, Shadows, Show
      Constellations (when available) and Rest, plus the Weave's and Groups' settings. Changes apply immediately, and Restore Defaults
      is scoped to the section (A03, S06). ✅ [SP-268] and [SP-275], their Tasks verified and live passes on the Mac, iPad and iPhone (Audit Check F-1, 2026-12-09).
- [x] **A15 — Accessibility, motion, tests, CI.** Every gesture has a command. VoiceOver names works, Collections and marks. Reduce
      Motion shows final states. Nothing is drawn while hidden, and the astronomy advances regardless. Core tests for every new
      endpoint, interop tests, live passes on the Mac, iPad and iPhone, and CI green (S04, S08). ✅ every Sprint's live passes, core and interop tests, and [SP-275]'s sweep; CI ✅ green on `64bbe3e` (runs 48463181217 Linux App, 48463180860 ScriviCore, 48463181107 Apple) (Audit Check F-1, 2026-12-09).

## Questions to rule — ✅ Q1–Q5 as recommended (user, 2026-12-05: *"As recommended, plan S1"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **Sprints.** | Eight, from the inventory §4: **S1** the core (the Arcade World, the three kinds, Add a Work…, Collection ops, bindings; A1, A2, A4 core side); **S2** the Arcade surface (arches, Collections, drag, Organize…, Find…, Undo, `arcade.json`; A3, A4, A6); **S3** the shared Group presenter, in the Arcade and the Hall (A5); **S4** Export and Import Collection… (A7); **S5** the Reader and reading state (A8, A9); **S6** marks (A10); **S7** the sky in the core, stars, and the render study (A11, A12); **S8** the celestial Ground drawn, and Settings ▸ Arcade's sky (A13, A14). Each may split, as the Keep's and Hall's did. |
| **Q2** | **iPad and iPhone.** | The same Arcade at every size, as the Keep and Hall: arches reflow to the width (one per row on a phone); long press for the context menu; the Reader full screen. Live passes on all three. |
| **Q3** | **visionOS.** | Out of this Epic, as it was out of the Keep's and Hall's. |
| **Q4** | **The Arcade's Weave seed (O-02).** | The shown works' IDs, as the Hall's Weave is seeded by its editions. |
| **Q5** | **The Hall's reader.** | It stays as it is in this Epic. Adopting the Arcade's Reader is a later Task, filed when the Reader is verified. |

## Out of scope

Custom skies authored in Worlds (D-01); weather; a planetarium or orbital-mechanics engine; DRM removal, Google Docs, and reflowing
fixed layouts (C-03); cross-device reconciliation beyond the World (O-12); the Trunk and the Palimpsest ([EP-065]); [T-0784]
(reading an ePub as a manuscript; it stays an [EP-063] candidate); the Linux Arcade (its own Epic, R4); visionOS; sync between devices.

## Sprints

| Sprint | Scope | Status |
|---|---|---|
| [SP-267] | S1 — the core: the Arcade World, `collected` / `collection` / `mark`, Add a Work…, Collections, the bindings (A1, A2, A4 core side) (T-0797–T-0800) | ✅ Closed 2026-12-06 → [`../Sprints/Closed/Sprint-SP-267.md`](../../Sprints/Closed/Sprint-SP-267.md) |
| [SP-268] | S2 — the Arcade surface: arches, Collections, drag Move / Copy / Cancel, New Collection…, Organize…, Find…, Undo, Settings ▸ Arcade (A3, A4, A6) (T-0801–T-0804) | ✅ Closed 2026-12-07 → [`../Sprints/Closed/Sprint-SP-268.md`](../../Sprints/Closed/Sprint-SP-268.md) |
| [SP-269] | S3 — the shared Group presenter: overlap to radial carousel, in the Arcade and the Hall (A5; A6's carousel turn) (T-0806–T-0809) | ✅ Closed 2026-12-07 → [`../Sprints/Closed/Sprint-SP-269.md`](../../Sprints/Closed/Sprint-SP-269.md) |
| [SP-270] | S4 — Export Collection… and Import Collection… (A7) (T-0813–T-0815) | ✅ Closed 2026-12-07 → [`../Sprints/Closed/Sprint-SP-270.md`](../../Sprints/Closed/Sprint-SP-270.md) |
| [SP-271] | S5 — the Reader and reading state: EPUB, PDF and the readable formats, Reading and Reference, the ribbon, *Last Accessed* (A8, A9) (T-0816–T-0819) | ✅ Closed 2026-12-08 → [`../Sprints/Closed/Sprint-SP-271.md`](../../Sprints/Closed/Sprint-SP-271.md) |
| [SP-272] | S6 — marks in the Reader: the five kinds, their positions and History, side tabs, the core's clustering (A10 without links, which are S6b) (T-0820–T-0823) | ✅ Closed 2026-12-08 → [`../Sprints/Closed/Sprint-SP-272.md`](../../Sprints/Closed/Sprint-SP-272.md) |
| [SP-273] | S6b — links: a mark linked into a project (the Arcade World bound), seen from both ends, *Copy as Quotation*, a citation's locator on its edge (T-0459); links inside a document followed in the Reader; a Collection's selected or front title (T-0824–T-0827) | ✅ Closed 2026-12-09 → [`../Sprints/Closed/Sprint-SP-273.md`](../../Sprints/Closed/Sprint-SP-273.md) |
| [SP-274] | S7 — the sky in the core: the Sun, the Moon, twilight, the key light, reference places; stars if licensed; the render study (A11, A12, A13's study) (T-0828–T-0830) | ✅ Closed 2026-12-09 → [`../Sprints/Closed/Sprint-SP-274.md`](../../Sprints/Closed/Sprint-SP-274.md) |
| [SP-275] | S8 — the celestial Ground drawn: the sky in the Arcade, its light on the arches, Settings ▸ Arcade's sky, the acknowledgements, the A15 sweep (A13, A14, A15) (T-0831–T-0834) | ✅ Closed 2026-12-09 → [`../Sprints/Closed/Sprint-SP-275.md`](../../Sprints/Closed/Sprint-SP-275.md) |

## Scope Notes

- 2026-12-09 — ✅ **CLOSED** (user, 2026-12-09: *"Close EP-064 when CI is green"*) → `Closed/Epic-EP-064.md`. A15 ticked: CI ✅ green on `64bbe3e` (runs 48463181217 Linux App, 48463180860 ScriviCore, 48463181107 Apple). 🟠 Complete and closed together.
- 2026-12-09 — [T-0805] (open the Arcade World and the Bibliography World in Worldbuilder) **moved out of EP-064** (user, 2026-12-09: *"Move it out of EP-064"*); A1 amended and ticked. Only A15 remains: CI at `64bbe3e`.
- 2026-12-09 — Audit Check ([`../Audits/Audit-Check-20261209-EP064.md`](../../Audits/Audit-Check-20261209-EP064.md)) findings fixed as recommended (user, 2026-12-09: *"Fix as recommended"*): A2 – A14 ticked (A1 ticked in error, unticked: its *browsable* part is T-0805, unbuilt); A15 waits on ScriviCore CI and Linux App CI at `64bbe3e` (Apple ✅). T-0805 still to settle.
- 2026-12-09 — [SP-275] ✅ Closed (user, 2026-12-09: *"Close SP-275"*); T-0831–T-0834, I-0405–I-0408 ✅ Verified. ⚠️ I-0407, I-0408 rest on CI at the next push. All eight Sprints (and S6b) closed: the Audit Check, then the acceptance criteria, before 🟠 Complete.
- 2026-12-09 — [SP-275] built (T-0831–T-0834 🟠; I-0405–I-0408 🟠, two of them CI's Linux failures) (user, 2026-12-09: *"Implement SP-275"*); the live pass next.
- 2026-12-09 — [SP-275] activated (user, 2026-12-09: *"Implement SP-275"*).
- 2026-12-09 — [SP-275] Q1–Q12 ruled as recommended (user, 2026-12-09: *"As recommended"*).
- 2026-12-09 — S8 = [SP-275] created in 🔵 Planning (user, 2026-12-09: *"Please plan S8"*); Q1–Q12 to rule.
- 2026-12-09 — [SP-274] ✅ Closed (user, 2026-12-09: *"Close SP-274"*); T-0828–T-0830 ✅ Verified.
- 2026-12-09 — [SP-274]'s render study ruled (user, 2026-12-09: *"Looks right"*).
- 2026-12-09 — [SP-274] built (T-0828–T-0830 🟠); ⏸ the render study for your eye.
- 2026-12-09 — [SP-274] activated (user, 2026-12-09: *"Implement SP-274"*).
- 2026-12-09 — [SP-274] Q1–Q12 ruled as recommended (user, 2026-12-09: *"As recommended"*).
- 2026-12-09 — S7 = [SP-274] created in 🔵 Planning (user, 2026-12-09: *"Please plan S7"*); Q1–Q12 to rule.
- 2026-12-09 — [SP-273] ✅ Closed (user, 2026-12-09: *"Close SP-273"*); T-0824–T-0827, T-0459 ✅ Verified.
- 2026-12-09 — [SP-273] implemented, not verified (T-0824–T-0827, T-0459 🟠); the live pass is the user's.
- 2026-12-09 — [SP-273] activated (user, 2026-12-09: *"Implement SP-273"*).
- 2026-12-09 — [SP-273] Q1–Q14 ruled as recommended (user, 2026-12-09: *"As recommended"*): one Sprint; T-0805 stays in the backlog (amends SP-272 Q1).
- 2026-12-09 — S6b = [SP-273] created in 🔵 Planning (user, 2026-12-09: *"Yes, Plan 6b."*); two requests added (user, 2026-12-09): links inside a document followed in the Reader (no contents menu), and a Collection's selected or front work's title. Q1–Q14 to rule; its Q9 recommends leaving T-0805 in the backlog (amends SP-272 Q1).
- 2026-12-08 — [SP-272] ✅ Closed (user, 2026-12-08: *"Close SP-272"*); T-0820–T-0823, I-0401–I-0404 ✅ Verified.
- 2026-12-08 — [SP-272] live pass on Mac, iPad and iPhone; I-0401 (iPhone selection turned the page), I-0402 (the popover attached after its padding), I-0403 (the same mark twice), I-0404 (a saved PDF zoom applied at 0 × 0) found, fixed and verified.
- 2026-12-08 — [SP-272] built (user, 2026-12-08: *"Implement SP-272"*): T-0820–T-0823 🟠 Implemented - Not Verified; ctest **993/993**, Mac interop **451/451**, iOS **41/41**, visionOS builds, no warnings, `scripts/check-*.sh` pass. ⏳ The live pass.
- 2026-12-08 — [SP-272] activated (user, 2026-12-08: *"Implement SP-272"*).
- 2026-12-08 — [SP-272] Q1–Q14 ruled as recommended (user, 2026-12-08: *"As recommended"*): **S6 splits** — marks in the Reader now, links in **S6b** after; the Epic is now **nine Sprints** (amends Q1). The Mac's timeline moves onto the core's clustering in S6; Linux's at the Linux Arcade.
- 2026-12-08 — S6 = [SP-272] created in 🔵 Planning (user, 2026-12-08: *"Please plan S6"*); Q1–Q14 to rule. Its Q1 recommends splitting S6: marks now, links (S6b) after.
- 2026-12-08 — [SP-271] ✅ Closed (user, 2026-12-08: *"Close SP-271"*); T-0816–T-0819, I-0399, I-0400 ✅ Verified.
- 2026-12-08 — [SP-271] live pass steps 1–12 on Mac, iPad and iPhone; I-0399 (an EPUB cover stretched) and I-0400 (two columns when wider than tall) found, fixed and verified.
- 2026-12-08 — [SP-271] D1 and D2 ✅ accepted (user, 2026-12-08: *"Accept both"*).
- 2026-12-08 — [SP-271] built (user, 2026-12-08: *"Implement SP-271"*); T-0816–T-0819 🟠; two deviations (D1 no new core file, D2 a Collection's Last Accessed is its latest work's) and the live pass next.
- 2026-12-08 — [SP-271] activated (user, 2026-12-08: *"Implement SP-271"*).
- 2026-12-08 — [SP-271] Q1–Q14 ruled as recommended (user, 2026-12-08: *"As recommended"*): one Sprint, four Tasks; reading state per work in the World, no History, never exported; `{href, progression}` for EPUB, CFIs in S6; book scripts off and no network; Reading and Reference with Continue Reading from Here; Reference windows beside the Reading one on the Mac, full screen on iPad and iPhone; Last Accessed in Organize….
- 2026-12-08 — S5 = [SP-271] created in 🔵 Planning (user, 2026-12-08: *"We are working EP-064 and just closed SP-0270.  Next is planning for S5.  Please begin."*); Q1–Q14 to rule.
- 2026-12-07 — [SP-270] ✅ Closed (user, 2026-12-07: *"So let's log this as a backlog Epic and then close this Sprint."*); T-0813–T-0815, I-0396–I-0398 ✅ Verified. The iPhone Duo's layouts, raised at the close, are the backlog Epic [EP-067].
- 2026-12-07 — [SP-270] live pass steps 1–10 on Mac, iPad and iPhone (user, 2026-12-07: *"When I said the steps pass I meant they pass for both Mac, iPad, and iPhone."*); I-0396 (the Export sheet's title), I-0397 (the work menu follows the selection), I-0398 (Associate a File…) found and fixed.
- 2026-12-07 — [SP-270] built (user, 2026-12-07: *"Implement SP-270"*); T-0813–T-0815 🟠; the live pass next.
- 2026-12-07 — [SP-270] activated (user, 2026-12-07: *"Implement SP-270"*).
- 2026-12-07 — [SP-270] Q1–Q14 ruled as recommended (user, 2026-12-07: *"As recommended"*): one Collection per package, covers always; Current revision and References only by default; protected documents never included; nothing personal exported; import as new IDs with provenance, joined by SHA-256; a missing document ghosted, Associate a File…; one Undo removes the Collection.
- 2026-12-07 — S4 = [SP-270] created in 🔵 Planning (user, 2026-12-07: *"Please plan S4"*); Q1–Q14 to rule.
- 2026-12-07 — [SP-269] ✅ Closed (user, 2026-12-07: *"Verify and close"*); T-0806–T-0812, I-0394, I-0395 ✅ Verified.
- 2026-12-07 — [SP-269] live pass steps 13–21 on Mac, iPad and iPhone (user, 2026-12-07: *"Live Pass steps 13-21 pass on Mac, iPad and iPhone."*).
- 2026-12-07 — [SP-269] live-pass findings built (Q13–Q19 as recommended): the swipe wipes (T-0810), images as works (I-0395), bulk add (T-0811) into one Collection (T-0812).
- 2026-12-07 — [SP-269] live pass steps 1–12 on Mac, iPad and iPhone (user, 2026-12-07: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone."*); TU-20 kept as built.
- 2026-12-07 — [SP-269] built (user, 2026-12-07: *"Implement SP-269"*); one deviation from Q7 — ✅ D1 accepted 2026-12-07.
- 2026-12-07 — [SP-269] Q1–Q12 ruled as recommended (user, 2026-12-07: *"As recommended"*): one shared `GroupPresenter`; the carousel by exposed width (30 % on, 38 % off); the featured work saved per Group, rotation not undoable; Find… turns it temporarily; the Hall's open Groups beyond one row.
- 2026-12-07 — S3 = [SP-269] created in 🔵 Planning (user, 2026-12-07: *"Plan S3"*); Q1–Q12 to rule.
- 2026-12-07 — [SP-268] ✅ closed (user, 2026-12-07: *"Verify and close"*): T-0801–T-0804 ✅ Verified; D1–D3 accepted. S3 next.
- 2026-12-06 — [SP-268] built (user, 2026-12-06: *"Implement SP-268"*); three deviations from Q4, Q5 and Q13 — ✅ accepted 2026-12-07; live pass steps 1–15 on Mac, iPad and iPhone.
- 2026-12-06 — [SP-268] Q1–Q14 ruled as recommended (user, 2026-12-06: *"As recommended"*): one Sprint; an arch is a Collection or a standalone work; `arcade.json` on the device; one core call per drag across both stores; the study's arch; Move / Copy / Cancel; Organize… without Last Accessed until S5; Worldbuilder access deferred.
- 2026-12-06 — [SP-268] planned (user, 2026-12-06: *"Plan S2"*): S2, the Arcade surface; Q1–Q14 to rule.
- 2026-12-06 — [SP-267] ✅ closed (user, 2026-12-06: *"Verify and close"*): T-0797–T-0800 and T-0783 ✅ Verified; its four deviations accepted. S2 next.
- 2026-12-05 — [SP-267] activated (user, 2026-12-05: *"Implement SP-267"*).
- 2026-12-05 — [SP-267] Q1–Q11 ruled as recommended (user, 2026-12-05: *"As recommended"*): a derived `home` for kinds (fixing Linux's `edition` leak); `collected`, `collection`, `mark`; a History log per object; `scrivi_arcade_*` endpoints; metadata from EPUB, .docx and the platform's PDF; covers own → first page → generated; protected files flagged; removal undoable; Collection ops with inverses; T-0783 closes with S1.
- 2026-12-05 — [SP-267] built: T-0797–T-0800 🟠 Implemented - Not Verified (ctest, Mac interop and iOS green; Linux by CI).
- 2026-12-05 — 🟡 **ACTIVE** (user, 2026-12-05: *"As recommended, plan S1"*): Q1–Q5 ruled as recommended (eight Sprints; the same Arcade on iPad and iPhone; no visionOS; the Weave seeded by the shown works; the Hall's reader unchanged). S1 = [SP-267] planned; its Q1–Q11 to rule.
- 2026-12-05 — 🔵 **Draft** (user, 2026-12-05: *"As recommended"*): the Stage 0 inventory's Q1–Q14 ruled; criteria A1–A15 written;
  Q1–Q5 to rule before activation.
- 2026-12-05 — Stage 0 inventory written (user, 2026-12-05: *"Plan EP-064"*).
- 2026-11-28 — 🔵 Proposed (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*).

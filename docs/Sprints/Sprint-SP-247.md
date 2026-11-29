---
sprint: SP-247
epic: EP-061
status: Active
platform: Apple
created: 2026-11-29
---

# SP-247 — `[Apple]` [EP-061] S3a: the Folio

**Status:** 🟡 **ACTIVE** 2026-11-29 (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*) — Q1–Q11 ruled; built; ⏳ live passes (Mac, iPad, iPhone). Created 2026-11-29 (user: *"yes.  please mark T-0707 to T-0711 as verified.  Start planning S3"*).
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../Epics/Epic-EP-061.md) — S3 of 6, its first half (Q1). Closes **AC3**, **AC4**, **AC5**.
Feeds AC13, AC14. **The second half — scale and Z, rummaging, spatial undo (AC6's rest, AC9) — is [SP-248]** (Q1).
**Carries:** [T-0718] the Folio drawn from its construction · [T-0719] form and the bar · [T-0720] growth and volumes.
**Platforms:** the Mac, iPad and iPhone together. Linux adopts in its own Epic (R4). **No visionOS build.**
**Builds on:** [SP-245]'s `scrivi_folio_construction`, `scrivi_set_project_literary`, the summary's `form` / `bar` / `suggestion`;
[SP-246]'s shell, `KeepModel`, `WorkCard`.
**Design:** Revision 0.4 — Architecture §3.1, §3.4 (K21), §3.7 (K24); Tunables TU-08, TU-09, TU-14; Acceptance AC-K10–K15,
AC-K22; Decision Register O-01.
**Size:** L — no core change.

---

## What reading the code found (2026-11-29)

- **Every work is the same 240 × 160 card** (`KeepModel.baseCardWidth/Height`, 2× on a phone — T-0716) with a `shortcut:` comment
  pointing here. A Folio's real size comes from its construction: the grid is **24 cells wide, 16 high when nascent (3:2), 36 at
  maturity (2:3)** (`KeepTunables.hpp`), so a work grows TALLER as it is written. Organize, `make_room` and the drag's soft bounds
  all take sizes from `KeepModel` — they must take each Folio's own.
- **`scrivi_folio_construction` gives cells, not a picture**: per volume `{envelopeHeight, filledCells, usableCells, notches, rows}`,
  a row being `#` filled, `.` empty, ` ` cut by a notch; `rows` omitted when the volume is complete. It is pure and cheap — no I/O.
- **The summary already carries `form`, `bar`, `barIsDefault`, `suggestion`, `sceneCount`, `chapterCount`** (SP-245); `ProjectSummary`
  in Swift decodes only title, authors and the three counts.
- **Begin a Story does not ask for a form.** SP-245 Q5 said it would ("defaulting to Novel"); S2 did not build it → Q5.
- **Spatial undo has its half in the core**: every `keep_apply` returns `{keep, inverse}` (SP-245 Q2), but `ScriviEngine.keepApply`
  decodes only `keep` and drops the inverse. No `UndoManager` is attached to the Keep.
- **Organize… asks for confirmation** only because nothing can be undone (`KeepView.swift`, a `shortcut:` comment) — T-0723 removes it.
- **Growth happens while the Keep is hidden**: the writer writes in a project window, then returns. `KeepSurface`'s `.task` reloads
  every summary on each appearance, so the old and new word counts are both in hand at that moment — the place to animate (K21.10).
- **No artwork until S5.** A Folio in S3 is its construction, its title, pen name and words — nothing in its place stands in for art.

## Rulings (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*) — all as recommended; Q9–Q11 carried by [SP-248]

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two?** Six Tasks, three of them new drawing and animation. | **Two.** SP-247 = the Folio itself: T-0718, T-0719, T-0720 (AC3–AC5). A new SP-248 = handling it: T-0721, T-0722, T-0723 (AC6's rest, AC9). Each gets its own live pass; spatial undo then covers every operation built before it. |
| **Q2** | **A Folio's size on the Keep.** | Width fixed per device (240 desk / 480 phone, as today); height = width × envelope height ÷ 24, so **160 nascent → 360 mature**. The **top-left stays put** and the Folio grows downward, as its frontier does (K21.2). Organize, admission and soft bounds use each Folio's own size. |
| **Q3** | **What a Folio looks like before artwork (S5).** | The filled cells drawn as one quiet paper-toned shape (the notches cut from its top, the irregular frontier at its bottom), a hairline edge and a soft shadow; **no stand-in art**. The empty cells of the envelope are not drawn. The writing sits on the paper. |
| **Q4** | **Information tiers (K24, AC-K22, TU-14)** — by the Folio's width on screen. | **Under 100 pt:** title only. **100–200 pt:** + pen name and words. **200 pt and over:** + chapters and scenes. The title always fits inside (as today: wraps, then scales down). Tunable constants, one place. |
| **Q5** | **Begin a Story asks for the form** (SP-245 Q5, not built in S2). | A Short Story / Novella / Novel picker in the new-project sheet, **default Novel**, written with `scrivi_set_project_literary` right after creation. |
| **Q6** | **Form, the bar and suggestions in the UI** (K22.5, AC-K11/K12). | The Folio's context menu gains **Literary Form ▸** (three, current checked), **Change the Bar…** (a sheet: a whole number of words, and *Use the Default*), and — only while there is a suggestion — **Make It a Novella / Make It a Novel** and **Dismiss the Suggestion**. Nothing on the Folio itself announces a suggestion (quiet, K24); at the largest tier the information line may say *"could be a novella"*. |
| **Q7** | **Growth and shredding (K21.10–12, TU-09, AC-K13/K15).** | When the Keep appears and a work's words changed, its cells accrete (or shred) **in the construction's own order** from the old state to the new, over **0.3–1.5 s scaled by the size of the change**, all changed Folios at once; input never waits; interrupted → it continues from what is on screen; **Reduce Motion → the final state at once**. The last-seen word count is kept per work in memory and in `UserDefaults` (device-local, not the project). A work seen for the first time appears complete (Q-E2: no Birth yet). |
| **Q8** | **Additional volumes (K21.13–15, AC-K14).** | The growing volume drawn **in front of** the primary, a darker paper, **offset down by one cell**, same width and top alignment, with its anticipatory notch; each completed one retires **behind** the primary as a sliver one cell lower (at most three slivers drawn; the count is in the information line). Shredding reverses it. Still one selectable Folio. |
| **Q9** | **Scale (K22.1–4, AC-K04, TU-12).** | Pinch (iOS, Mac trackpad) and ⌥-scroll (Mac) scale **the Folio under the pointer**, centred, the core's range **0.25–4×**; context menu **Adjust Size…** (a slider sheet) and **Restore Default Size** (1×); no Z change; neighbours never move. **Bring to Front / Send to Back** in the context menu. |
| **Q10** | **Rummaging (K22.6, AC-K16).** | While dragging over overlapped Folios, **three direction reversals within 0.6 s** is a shake; each shake, with a ⅓ chance, swaps the dragged Folio's Z with ONE overlapped neighbour — up or down; nothing else moves. App-side (Z ops only); the whole drag, its moves and its Z transfers are **one** batch = one undo. |
| **Q11** | **Spatial undo (AC9, AC-K20).** | The Keep's window gets its own `UndoManager` stack of the core's inverses: **drag, scale, Bring to Front / Send to Back, rummage, Organize and Remove from the Keep** are undoable, one gesture = one entry; ⌘Z / ⇧⌘Z on the Mac, **Undo / Redo** in the Keep's menu and the Ground's context menu (iOS and Mac, K24), plus iOS's shake-to-undo. Not persisted across launches (SP-245 Q2). Admission is **not** undoable here (it rides on creating or adding a project). Organize's confirmation goes. Manuscript History untouched. |

## Acceptance criteria

- [ ] **AC1** — [T-0718] every work is drawn from `scrivi_folio_construction` at its own size (Q2, Q3): nascent 3:2 → mature 2:3, notches
      2/1/0 by form, irregular frontier; the title always within its boundary; pen name, words, chapters and scenes by tier (Q4);
      Organize, admission and the drag's soft bounds use each Folio's size; the summary still read once per work, off the main thread.
- [ ] **AC2** — [T-0719] Begin a Story asks the form (Q5); Literary Form ▸, Change the Bar… and the suggestion commands (Q6) write
      through `scrivi_set_project_literary`, redraw the Folio, and never change the form by themselves; a dismissal holds until the form
      changes (AC-K11, AC-K12).
- [ ] **AC3** — [T-0720] after writing in a work and returning, its Folio grows (or shreds) visibly in the construction's order, many at
      once, interruptible, input never blocked; Reduce Motion shows the end state; additional volumes per Q8 (AC-K13–K15).
- [ ] **AC4** — tests: interop and iOS tests for the bindings, the Folio size and tiers, form/bar writes, growth's end state; ctest, Mac interop and iOS green; live passes on the Mac, iPad and iPhone. CI is checked
      after the close, not waited for (user, 2026-11-29).

## Progress log

- **2026-11-29** — planned (user, 2026-11-29: *"yes.  please mark T-0707 to T-0711 as verified.  Start planning S3"*). Q1–Q11 to rule.
- **2026-11-29** — 🟡 activated, Q1–Q11 as recommended (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*). **Q1: split** — T-0721–T-0723 → [SP-248] (🔵 Planning). **Built:**
  - **Engine:** `folioConstruction` (`FolioConstruction`, `Volume.cell(row:col:)` — a complete volume carries no rows, so its cells are drawn from its notches), `setProjectLiterary` (`LiteraryForm`, `ProjectLiterary`), the summary's `form` / `bar` / `barIsDefault` / `suggestion`; visionOS stubs (parity ✅).
  - **[T-0718]** `KeepModel.size(of:)` / `rowSpan` (Q2: the device's width; 16 rows nascent → 36 mature, + a cell for a volume in front or up to three retired behind) used by the surface, Organize, admission and the drag's bounds; `FolioShape` (`KeepView.swift`) draws the cells (Q3) with the envelope's outline (the selection's accent); `WorkCard`'s tiers at 100 / 200 pt (Q4); the writing sits in the nascent 3:2 area, below any notch.
  - **[T-0719]** the Form picker in New Project (Q5; written after creation, only when not a Novel); the Folio's menu: its title and words, Literary Form ▸, Change the Bar… (`BarSheet`), Make It a … / Dismiss the Suggestion (Q6); `KeepModel.setLiterary`, off the main thread.
  - **[T-0720]** `KeepModel.growthFrames` — the construction at words (and bar) stepped evenly from what the Keep last showed (`scrivi.keep.seen.v1`, device-local) to now, 0.3–1.5 s at 30 fps; a work seen first, or a change of form, shows its end state at once; interrupted → continues from the frame on screen; Reduce Motion → the end state (Q7). Volumes per Q8.
  - ⚠️ **One departure from Q3, for your ruling:** the envelope's EMPTY cells are drawn faintly (paper at 45%), not left undrawn — undrawn, a work with no words yet had no Folio at all, only its title.
  - **Seen rendered** (an `ImageRenderer` snapshot, removed after): nascent, growing (selected), a mature novella, a short story growing, a short story with a further volume in front, a novel with four retired volumes. A stray line — the front volume's empty envelope outlined across the Folio — was fixed (a front volume outlines only its filled cells).
  - **Tests:** Mac interop **368/368** (+4: the construction binding, form and the bar, growth frames, growth on return); iOS **41/41** (the phone Folio); check scripts ✅; the Mac and iOS builds ✅. No core change: ctest not re-run.

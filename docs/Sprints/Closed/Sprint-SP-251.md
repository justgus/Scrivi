---
sprint: SP-251
epic: EP-061
status: Closed
closed: 2026-11-30
platform: Cross
created: 2026-11-30
---

# SP-251 — `[Cross]` [EP-061] S5b: Generated Design, Cover Image, and the glyph drawn in

**Status:** ✅ **CLOSED** 2026-11-30 (user, 2026-11-30: *"close SP-251"*). Active 2026-11-30 (user, 2026-11-30: *"Close SP-250.  Implement SP-251"*). Planned 2026-11-30 — split from [SP-250] (R2-Q6) (user, 2026-11-30: *"R2-Q1 through R2-Q6 as recommended.  Another consideration is the appearance animation.  It should appear as if it is being drawn.  .25s.  Add this to SP-251.  We may also need another core function to keep the stroke sequence in with the design seed."*). Its questions are raised when it is planned, after SP-250.
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../Epics/Epic-EP-061.md) — S5b; with [SP-250] closes **AC10** (as amended 2026-11-30).
**Carries:** [T-0731] Generated Design (the Manuscript Identity) and Cover Image · [T-0732] the glyph appears as if being drawn.
**Platforms:** the Mac, iPad and iPhone together. **No visionOS build.**

## Already ruled (in SP-250)

- **Generated Design (Q1):** a Manuscript Identity — palette, ornamental border, a central sigil, optional texture; the core describes,
  the app draws. Another Symbol in this mode makes another design (R2-Q5), each a History entry (R2-Q2).
- **Cover Image (Q3):** her own image fills the Folio's shape, aspect-fill, never stretched; the title on a band at the foot; nothing
  drawn over the image; copied into the package.
- **The drawn-in appearance (round 2):** the glyph appears stroke by stroke, in stroke order, as if being drawn — **0.25 s** in all.
  It replays the strokes stored with the committed entry ([SP-250] keeps them), so a generator change does not alter it. Reduce
  Motion: it simply appears. ⚠️ To settle when planned: whether a Generated Design draws in the same way, and where it plays (a new
  symbol, a work's first appearance, the Keep's launch).

## Defaults taken (implemented without a planning round, (user, 2026-11-30: *"Close SP-250.  Implement SP-251"*)) — each can be overturned at the live pass

- **D1 — How a Generated Design is drawn.** The core describes it as STROKES, like a glyph: a border (in an ACCENT colour — ruled
  frame, double frame, corner flourishes, or a ring of dots) and a mirror-symmetric SIGIL (a stave, paired branches, perhaps a ring or a
  lozenge, in ink) — so one renderer and one drawn-in animation serve both. No texture (Q1's "optional").
- **D2 — The commands.** Folio Artwork ▸ **Another Symbol** (the same mode again; from a cover, a glyph) · **Glyph** · **Generated
  Design** · **Cover Image…** · **History…** — the mode it is in is not offered.
- **D3 — A cover.** Chosen from Files (every platform; also Photos on iPad/iPhone), shown in a sheet in the Folio's mature shape, dragged
  to place its focus, then Use This Cover / Cancel. It is stored as a PNG (≤ 1600 px), its focus and its average colour (the field, which
  the volumes and the spine and the next glyph's "unique colour" use) in the design. Not a drop onto the Folio (Q3 named it for the Mac —
  left for later).
- **D4 — When the drawn-in appearance plays.** When a NEW design arrives on a Folio (Another Symbol, a mode change, Use This Design, the
  automatic glyph) — not each time the Keep opens. A glyph and a Generated Design draw stroke by stroke in 0.25 s; a cover simply
  appears. Reduce Motion: appears.

## Acceptance criteria

This Sprint carried no criteria list of its own: its Tasks' acceptance and its live-pass steps were the criteria — T-0731, T-0732 ✅ Verified on the Mac, iPad and iPhone (recorded 2026-11-30, EP-061 Audit Check F-2).

## Progress log

- **2026-11-30 — created in Planning** (SP-250 R2-Q6) (user, 2026-11-30: *"R2-Q1 through R2-Q6 as recommended.  Another consideration is the appearance animation.  It should appear as if it is being drawn.  .25s.  Add this to SP-251.  We may also need another core function to keep the stroke sequence in with the design seed."*). T-0731 moved here; T-0732 filed.
- **2026-11-30 — 🟡 ACTIVE and built** (user, 2026-11-30: *"Close SP-250.  Implement SP-251"*). D1–D4 taken (above). The design generator took three passes on its own study: a ring
  round the stave read as ☮ (removed — and no ankh), the bar and lozenge crossed the branches (a lozenge keeps the middle; the bar
  became a base), the accent was loud (now the field's hue turned 40°, chroma ≤ 0.07); and one fall direction per sigil.
  **Tests:** ctest 916/916 (fresh binary — `build/` reconfigured with tests ON); Mac interop 387/387 (+3), iOS 41/41, no restarts;
  check scripts clean. Folios rendered at real size (design, cover at its focus, a glyph half drawn in) — a temporary render, reverted.
- **2026-11-30 — live pass complete** (user, 2026-11-30: *"Steps 1-8 pass on the Mac, iPad and iPhone."*): T-0731, T-0732 ✅ Verified. D1–D4 stand as built (not overturned). ⏳ Close approval.
- **2026-11-30 — ✅ CLOSED** (user, 2026-11-30: *"close SP-251"*). T-0731, T-0732 ✅ Verified, archived. With [SP-250], EP-061 S5 (AC10, as amended) is done.

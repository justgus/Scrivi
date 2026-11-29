---
sprint: SP-248
epic: EP-061
status: Planning
platform: Apple
created: 2026-11-29
---

# SP-248 — `[Apple]` [EP-061] S3b: handling a Folio — scale, Z-order, rummaging, spatial undo

**Status:** 🔵 **PLANNING** — created 2026-11-29 when [SP-247] was split (its Q1) (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*). **Its questions are already ruled:** SP-247 Q9–Q11.
**Epic:** [EP-061] → [`../Epics/Epic-EP-061.md`](../Epics/Epic-EP-061.md) — S3's second half. Closes the rest of **AC6** and **AC9**.
**Carries:** [T-0721] scale and Z-order · [T-0722] rummaging · [T-0723] spatial undo.
**Platforms:** the Mac, iPad and iPhone together. **No visionOS build.**
**Builds on:** [SP-247]'s Folio (each Folio's own size); `scrivi_keep_apply`'s `scale` op and the inverse every op returns (SP-245 Q2).
**Findings and rulings:** [`Sprint-SP-247.md`](Sprint-SP-247.md) — "What reading the code found" and Q9 (scale), Q10 (rummaging), Q11 (spatial undo).

## Acceptance criteria

- [ ] **AC1** — [T-0721] scale by pinch / ⌥-scroll / Adjust Size… / Restore Default Size, centred and persisted, neighbours and Z
      unchanged; Bring to Front / Send to Back (AC-K04).
- [ ] **AC2** — [T-0722] rummaging transfers Z occasionally, in either direction, moving no neighbour; one reversible gesture (AC-K16).
- [ ] **AC3** — [T-0723] drag, scale, Z, rummage, Organize and Remove from the Keep each undo and redo exactly (position, Z, scale) as
      one entry, from the keyboard, the menus and on iOS; Organize no longer asks (AC-K20).
- [ ] **AC4** — tests (interop and iOS: scale, Z, rummage's single batch, every undo); Mac interop and iOS green; live passes on the
      Mac, iPad and iPhone. CI checked after the close.

## Progress log

- **2026-11-29** — created from [SP-247]'s split (user, 2026-11-29: *"Q1-Q11 as recommended, implement SP-247"*).

# Audit Check — 2026-12-13 — before the [EP-068] close

**Scope:** EP-068 `[Cross]` The Linux Hall — Sprints SP-276 – SP-283; Tasks T-0835 – T-0859; Issues I-0409 – I-0411 (filed in its
Sprints). Plus the ID counter, which check 7 needs.
**Method:** the seven mechanical checks of [`Audit-Guidelines.md`](Audit-Guidelines.md) § The Audit Check — greps and counts.
⚠️ **Read-only. This Check changed nothing**; its findings are ruled as part of the Epic close. Working tree on `7efa6296` ("SP-283
Live Pass") plus the uncommitted SP-283 close. (user, 2026-12-13: *"Run the Audit Check for EP-068"*)

## Results

| # | Check | Result |
| - | ----- | ------ |
| 1 | AC status agreement | ⚠️ **F-1** — the record ticks LH1 – LH13, LH14 open; but its own **Status** line, `Epic-active.md`'s and `Epic-Documentation.md`'s row all stop at S1 / SP-277 (or S2) |
| 2 | Evidence exists (archive entries) | ✅ T-0835 – T-0859: each in `Tasks/Verified/`, one index row, none left in active / backlog / unverified. ✅ I-0409, I-0410 in `Issue-verified-0401-0410.md`; I-0411 in `-0411-0420.md` |
| 3 | Sprint status agreement | ✅ SP-276 – SP-283: front matter `Closed`, ✅ CLOSED status lines, Closed in `Sprint-Documentation.md` and the record, absent from `Sprint-backlog.md`, no loose top-level file |
| 4 | Counts, re-derived | ✅ no restated statistic touches EP-068's work |
| 5 | Table/entry parity | ✅ batch 41: 10 rows, 10 entries. ✅ batch 42: 1 row, 1 entry |
| 6 | Orphan files | ⚠️ **F-3** — `Sprints/SP-281-render-study/` and `Sprints/SP-282-render-study/` are not named by `Sprint-GUIDELINES.md` |
| 7 | ID continuity (SP-276 – SP-283, T-0835 – T-0859, I-0409 – I-0411) | ✅ every ID has a home; nothing skipped. ⚠️ **F-2** — `next-id.py --peek` → **SP-282, T-0855**: both already used |

## Findings

- **F-1** **Three status lines stop early.** The record's AC list is current (LH1 – LH13 ticked; see LH14 below), but:
  - `Epic-EP-068.md` **Status:** names S1, SP-277 and S2 only.
  - `Epic-active.md` § EP-068 **Status:** names S1 and SP-277 only.
  - `Epic-Documentation.md` row: *"(S1 = SP-276 ✅ Closed; SP-277 ✅ Closed)"*.

  **Recommend:** rewrite all three at the close to the close itself (✅ Closed, SP-276 – SP-283), as EP-064's were.

  **LH14** waits only for CI: **Scrivi Linux App CI at `7efa6296` is still running** (SP-282's run at `cdb1f7bf` ✅ green). Apple
  CI and ScriviCore CI last ran at `b18a0fe5`, ✅ green, and nothing under `ScriviCore/`, `Inkwyn/` or the root `CMakeLists.txt`
  has changed since, so those stand. **Recommend:** tick LH14 and close when the Linux run is green; if it is red, file an Issue.
- **F-2** **The ID counter is stale again:** `next-ids.json` reads sprint **282**, task **855** (`_updated` 2026-12-10), but SP-282,
  SP-283 and T-0855 – T-0859 were assigned by hand. The next Sprint or Task drawn through `next-id.py` would reuse a live ID — the
  same defect as EP-061 F-7 and EP-063's correction. Epic (70) and Issue (412) are right. **Recommend:** set sprint → 284, task →
  860, and allocate through `next-id.py` from here.
- **F-3** **Two render-study folders sit loose in `docs/Sprints/`.** Each holds a README and the Mac / Linux images the user signed
  off (SP-281's borders, SP-282's tree); the closed Sprint files link to them. The guideline says nothing else belongs there.
  **Recommend:** name them in `Sprint-GUIDELINES.md` (`SP-XXX-render-study/`: a Sprint's signed-off visual evidence, kept beside
  the Sprint index), since moving them breaks the closed Sprints' links and the evidence has no other home.

## Observations (no action proposed unless ruled)

- **O-1** `Sprint-Documentation.md`'s rows for SP-282 and SP-283 say *"✅ Closed"* without the *"→ [`Closed/…`]"* link SP-276 –
  SP-281's rows carry. Cosmetic; the files are where the rows say.
- **O-2** SP-283 was closed while its CI was running (its Status line says so). Covered by F-1's LH14.

⚠️ **No systemic finding.** F-2 is a recurrence of a known, mechanical slip, not grounds for a full Audit. F-1 waits only on CI.

## Rulings (user, 2026-12-13: *"Fix as recommended"*)

- **F-1: fixed as recommended**, 2026-12-13. The Status in `Epic-EP-068.md`, `Epic-active.md` § EP-068 and the
  `Epic-Documentation.md` row now name all eight Sprints closed, LH1 – LH13 ticked and LH14 awaiting Linux App CI at `7efa6296`.
  They say ACTIVE, not Closed: the Epic closes on your word once that run is green. In passing, the `Last Updated` lines this
  session had prepended above the page heading in `Epic-active.md`, `Epic-Documentation.md`, `Task-active.md` and
  `Task-Documentation.md` were moved under it, where each file keeps them.
- **F-2: fixed as recommended**, 2026-12-13. `next-ids.json` → sprint 284, task 860 (`_updated` 2026-12-13, noted in `_reserved`);
  `next-id.py --peek` → EP-070, SP-284, T-0860, I-0412.
- **F-3: fixed as recommended**, 2026-12-13. `Sprint-GUIDELINES.md` names `SP-XXX-render-study/` (a Sprint's signed-off visual
  evidence, kept beside the index) and counts it among what belongs in `docs/Sprints/`.
- **O-1, O-2:** no action.
- **F-1, LH14:** Linux App CI ✅ **green** at `7efa6296` (run 49200469688, both jobs), 2026-12-13. LH14 ticked; every criterion met.

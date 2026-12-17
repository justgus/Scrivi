# Audit Check — 2026-12-16 — before the [EP-069] close

**Scope:** EP-069 `[Linux]` The Linux Arcade — Sprints SP-284 – SP-291; Tasks T-0860 – T-0890; Issues I-0412 – I-0423 (filed in its
Sprints). Plus the ID counter, which check 7 needs.
**Method:** the seven mechanical checks of [`Audit-Guidelines.md`](Audit-Guidelines.md) § The Audit Check — greps and counts.
⚠️ **Read-only. This Check changed nothing**; its findings are ruled as part of the Epic close. Working tree on `bb934b47` ("SP-291
Closed"), clean. (user, 2026-12-16: *"Run the Audit Check"*)

## Results

| # | Check | Result |
| - | ----- | ------ |
| 1 | AC status agreement | ✅ the record ticks LA1 – LA15; its Status line, `Epic-active.md` § EP-069 and the `Epic-Documentation.md` row all name S1 – S7 closed and every LA met. ⚠️ **F-1** — one Sprint's own ACs disagree |
| 2 | Evidence exists (archive entries) | ✅ T-0860 – T-0890: each in `Tasks/Verified/`, one index row reading ✅ Verified, none left in active / backlog / unverified. ✅ I-0412 – I-0419 in `Issue-verified-0411-0420.md`; I-0421 – I-0423 in `-0421-0430.md`; I-0420 in `Closed/Issue-closed-0420.md` with its Closed-table row |
| 3 | Sprint status agreement | ✅ SP-284 – SP-291: front matter `Closed`, ✅ CLOSED status lines, ✅ Closed in `Sprint-Documentation.md` and the record's Sprint table, absent from `Sprint-backlog.md`, no loose top-level file |
| 4 | Counts, re-derived | ⚠️ **F-3** — batch 42's count |
| 5 | Table/entry parity | ⚠️ **F-3** — batch 42: table says 7, file holds 9. ✅ batch 43: 3 rows, 3 entries. ⚠️ **F-2** — the Active Issues table |
| 6 | Orphan files | ✅ nothing new: `SP-291-render-study/` is named by `Sprint-GUIDELINES.md` (EP-068 F-3). `Rig-Live-Pass-Held.md`, `Sprint-SP-228.md` and `Tasks/Closed/` predate EP-069 |
| 7 | ID continuity (SP-284 – SP-291, T-0860 – T-0890, I-0412 – I-0423) | ✅ every ID has a home; nothing skipped. ✅ `next-id.py --peek` → EP-070, SP-292, T-0891, I-0424: each one past the highest used |

## Findings

- **F-1** **SP-284's AC1 – AC5 are unticked**, the only closed EP-069 Sprint so. It closed while CI on `adf0566d` was running (its
  Status says so); that run then **failed** — Add a Work… ordered a folder's files wrongly in the C locale — and the failure was filed
  as [I-0412], fixed in [SP-285] and verified. AC1 – AC4 rest on the live pass (all ten steps) and the verified T-0860 – T-0863.
  **Recommend:** tick AC1 – AC4, and AC5 with a note that its CI was met through I-0412's fix in SP-285.
- **F-2** **`Issue-Documentation.md`'s Active Issues table still lists I-0415 – I-0423** (nine rows), every one archived or closed.
  The index's own practice is that an archived Issue leaves that table — I-0405 – I-0414 have no row there. **Recommend:** delete
  the nine rows; I-0420 keeps its row in the Closed Issues table, the rest their batch files.
- **F-3** **Batch 42's count is wrong:** the batch table says **7**; `Issue-verified-0411-0420.md` holds **9** (I-0411 – I-0419). The
  Last Updated lines show where: 4 after I-0414, and I-0415, I-0416 were never added to the count. **Recommend:** 7 → 9.
- **F-4** **`Last Updated` lines are back above the page heading** in `Epic-active.md` (1 line) and `Issue-Documentation.md`
  (7 lines) — the placement EP-068 F-1's ruling moved under the heading. (`Sprint-active.md` and `Issue-active.md` already carried
  lines above their heading at EP-068's close; not counted.) **Recommend:** move them under the heading.

## Observations (no action proposed unless ruled)

- **O-1** `Sprint-Documentation.md`'s row for SP-289 names T-0877 – T-0880; T-0881 joined that Sprint after it was planned. The
  record and the Task index both have it.
- **O-2** `next-ids.json` still reads `_updated` 2026-12-13, though its values are right.
- **O-3** The Sprint index rows for SP-284 – SP-291 carry no `→ Closed/…` link (as EP-068's O-1). The files are where the rows say.

⚠️ **No systemic finding.** F-1 – F-4 are mechanical slips in four files, not grounds for a full Audit.

## Rulings (user, 2026-12-16: *"Fix as recommended"*)

- **F-1: fixed as recommended**, 2026-12-16. `Closed/Sprint-SP-284.md` ticks AC1 – AC5; AC5 carries a note that its CI was met
  through [I-0412]'s fix in [SP-285].
- **F-2: fixed as recommended**, 2026-12-16. The nine rows I-0415 – I-0423 are gone from `Issue-Documentation.md`'s Active Issues
  table, which now holds I-0171 and I-0147 only; I-0420 keeps its Closed Issues row.
- **F-3: fixed as recommended**, 2026-12-16. Batch 42's count reads 9.
- **F-4: fixed as recommended**, 2026-12-16. The `Last Updated` lines in `Epic-active.md` and `Issue-Documentation.md` sit under
  the page heading again.
- **O-1 – O-3:** no action.

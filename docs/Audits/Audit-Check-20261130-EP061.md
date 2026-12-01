# Audit Check — 2026-11-30 — before the [EP-061] close

**Scope:** EP-061 `[Apple]` The Keep — Sprints SP-245 – SP-253; Tasks T-0707 – T-0740; Issues I-0376 – I-0379 (filed in its
Sprints; I-0375 and I-0359 are referenced in passing). Plus the ID counter, which check 7 needs.
**Method:** the seven mechanical checks of [`Audit-Guidelines.md`](Audit-Guidelines.md) § The Audit Check — greps and counts.
⚠️ **Read-only. This Check changed nothing**; its findings are ruled as part of the Epic close. Tree at `3ca5661` (clean).
(user, 2026-11-30: *"Close SP-253.  Run the Audit Check for EP-061."*)

## Results

| # | Check | Result |
| - | ----- | ------ |
| 1 | AC status agreement | ⚠️ **F-1, F-2, F-3** — `Epic-active.md` and `Epic-Documentation.md` defer to the record ([`Epic-EP-061.md`](../Epics/Epic-EP-061.md)), so the comparison is record ⇄ the Sprint records beneath it: four ACs are met below but unticked above; two are open in fact |
| 2 | Evidence exists (archive entries) | ✅ T-0707 – T-0740: all 34 in `Tasks/Verified/`, each with its index row pointing there. ✅ I-0376 has its entry. ⚠️ **F-4** — I-0378, I-0379 have table rows but no entries |
| 3 | Sprint status agreement | ✅ SP-245 – SP-253: `Closed` in every front matter, ✅ CLOSED in `Sprint-Documentation.md`, absent from `Sprint-backlog.md` and `Sprint-active.md`, ✅ Closed in both Epic files. ⚠️ **F-5** — two closed records' own status lines still read ACTIVE |
| 4 | Counts, re-derived | ⚠️ **F-6** — `Issue-Documentation.md` batch 38 states **4**; derived **7**. ✅ no other restated statistic (removed under R-15) |
| 5 | Table/entry parity | ⚠️ **F-4** (as check 2) for EP-061's Issues; ⚠️ **O-1** pre-existing in the same file |
| 6 | Orphan files | ✅ every top-level file is one the guidelines name (`Epic-EP-044.md`, EP-044's draft; `Epic-EP-061.md`, this record; `Sprint-SP-228.md`, Planning; `Rig-Live-Pass-Held.md`, EP-057) |
| 7 | ID continuity (SP-245 – SP-253, T-0707 – T-0740, I-0376 – I-0379) | ✅ every ID has a home (closed record, verified archive, or `Issue-backlog.md` for I-0377). ⛔ **F-7** — the ID counter is behind the IDs in use |

## Findings

- **F-1** **AC1, AC2, AC7, AC8 are met below but unticked in the record.** AC1 and AC2: [SP-246]'s AC1, AC2 are ticked, with T-0712,
  T-0713 verified. AC7 and AC8: T-0725 – T-0727 verified ([SP-249]), but see F-2: that record ticks nothing. **Recommend:** tick
  them in the close, each citing its Sprint and Tasks.
- **F-2** **Closed Sprint records with no ticked acceptance criteria:** [SP-249] (5 open, its Tasks all verified), [SP-250]
  (7 open, likewise), and [SP-246]'s **AC6** (tests) open while the other seven are ticked. [SP-251] and [SP-253] carry **no
  acceptance-criteria list at all**; their scope sat in their Tasks and live-pass steps. **Recommend:** tick the criteria the
  verified Tasks and live passes meet; for SP-251 and SP-253, record in each that the Tasks' live passes were its criteria.
- **F-3** **AC13 and AC14 are open IN FACT, not just unticked** — they run through every Sprint and were never assessed as a
  whole. AC14 requires *"CI green"*, and CI is **red**:
  - ScriviCore CI has failed on four pushes (SP-247, SP-249, SP-250, SP-251), all on infrastructure: dependency downloads from
    GitHub (HTTP 618) and macOS runners never assigned.
  - Linux App CI failed on SP-246 and SP-251, on **[I-0359]** — a real defect (queued writes racing static teardown at exit),
    in the backlog, unfixed.

  AC13's parts (a command for every gesture, keyboard reach, Reduce Motion, nothing drawn while hidden, input never waiting) are
  met piecemeal in SP-248 – SP-253, but no Sprint checks the whole. **Ruling needed:** whether AC13 is met on the Sprint
  evidence, and whether AC14 waits for CI (fix I-0359; re-run or harden the dependency downloads) or is amended.
- **F-4** **I-0378 and I-0379** (both found and fixed in [SP-250]'s live pass, ✅ Verified) have rows in
  `Verified/Issue-verified-0371-0380.md` but **no `## I-0378` / `## I-0379` entries** — a P4 breach: the row claims a record
  that does not exist. Their cause and fix survive in [SP-250]'s closed record. **Recommend:** write the two entries from it.
- **F-5** The `**Status:**` lines of [`Closed/Sprint-SP-249.md`](../Sprints/Closed/Sprint-SP-249.md) and
  [`Closed/Sprint-SP-250.md`](../Sprints/Closed/Sprint-SP-250.md) still begin 🟡 **ACTIVE** (SP-250's also contains "✅ CLOSED"
  later in the line); their front matter, the index and the Epic say Closed. **Recommend:** rewrite both to ✅ CLOSED with the
  user's closing quote, as the other seven read.
- **F-6** `Issue-Documentation.md` batch 38 (`I-0371 – I-0380`) states **4**; the file holds **7** (I-0371 – I-0374, I-0376,
  I-0378, I-0379). **Recommend:** correct to 7 (or 9 once F-4 and O-1 give every row its entry; the count is of Issues, not
  entries, so 7).
- **F-7** ⛔ **`docs/tools/next-ids.json` is stale since `cb0e7c7` (SP-247):** sprint **249**, task **724**, issue **376** — but
  SP-249 – SP-253, T-0724 – T-0740 and I-0376 – I-0379 are all in use (IDs were assigned by hand in these Sprints, without
  `next-id.py`). The next use of the tool would **re-issue an ID that already exists**. Systemic, but one file. **Recommend:**
  set it to sprint 254, task 741, issue 380 in the close, and allocate through `next-id.py` from now on.

## Observations (no action proposed)

- **O-1** Pre-existing, not EP-061's: in the same batch file, I-0371 – I-0373 (EP-060) also have rows without entries.
  The same P4 breach, older; fix them when F-4 is fixed if the close allows.
- **O-2** [I-0377] (the import dialog's default folder, found in SP-249's live pass) is in `Issue-backlog.md`, assigned to no Sprint.
  It belongs to EP-061's surface; the close should say whether it carries to another Epic or holds this one.
- **O-3** The Birth ceremony (O-04) was ruled open past EP-061 ([SP-252] Q10 (b)); the record's Sprint table says so. Nothing to fix.

⚠️ **One systemic finding (F-7)**, but it is one file and mechanical to fix — **not grounds for a full Audit.** F-3 is a real gap
in the Epic, not in the documents.

## Rulings (user, 2026-11-30: *"Fix F-1 to F-7.  Execute I-359.  I am going AFK, so you have the authorization to access github.  Commit and push until you get a green CI.  When the CI is green, close EP-061."*)

- **F-1 – F-7: fix as recommended.** F-3: AC13 ticked on the Sprint evidence; AC14 waits for a green CI — [I-0359] fixed in the core,
  and CI's configure steps retry the dependency downloads. SP-246's AC6 (whose criteria include "CI green") is ticked with it.
- **EP-061 closes when CI is green.**

# Audit Check — 2026-12-05 — before the [EP-063] close

**Scope:** EP-063 `[Apple]` The Hall — Sprints SP-260 – SP-266; Tasks T-0766 – T-0796; Issues I-0391 – I-0393 (filed in its
Sprints). Plus the ID counter, which check 7 needs.
**Method:** the seven mechanical checks of [`Audit-Guidelines.md`](Audit-Guidelines.md) § The Audit Check — greps and counts.
⚠️ **Read-only. This Check changed nothing**; its findings are ruled as part of the Epic close. Tree at `99c5c4e` plus SP-266's
uncommitted work and close. (user, 2026-12-05: *"Run the Audit Check"*)

## Results

| # | Check | Result |
| - | ----- | ------ |
| 1 | AC status agreement | ⚠️ **F-1** — `Epic-active.md` and `Epic-Documentation.md` defer to the record ([`Epic-EP-063.md`](../Epics/Closed/Epic-EP-063.md)), and agree it is 🟡 ACTIVE. The record ticks **none** of H1 – H14; the Sprints beneath meet H1 – H13, and H14 all but CI |
| 2 | Evidence exists (archive entries) | ✅ T-0766 – T-0782, T-0785 – T-0796: all 29 in `Tasks/Verified/`. ✅ I-0391 – I-0393: row and entry each. ⚠️ **F-3** — no Task index row for any of them |
| 3 | Sprint status agreement | ✅ SP-260 – SP-266: ✅ CLOSED status lines, Closed in `Sprint-Documentation.md` and both Epic files, absent from `Sprint-backlog.md`. ⚠️ **F-2** — one front matter still reads Active |
| 4 | Counts, re-derived | ⚠️ **F-4** — `Issue-Documentation.md`'s batch table stops at batch 38; batch 40 (EP-063's three Issues) has no row. ✅ no other restated statistic |
| 5 | Table/entry parity | ✅ `Issue-verified-0391-0400.md`: 3 rows, 3 entries |
| 6 | Orphan files | ✅ every top-level file is one the guidelines name (`Epic-EP-044.md`, EP-044's draft; `Epic-EP-063.md`, this record; `Sprint-SP-228.md`, Planning; `Rig-Live-Pass-Held.md`, EP-057) |
| 7 | ID continuity (SP-260 – SP-266, T-0766 – T-0796, I-0391 – I-0393) | ✅ every Sprint and Task ID has a home (T-0783, T-0784 in `Task-backlog.md`). ⚠️ **F-5** — fifteen Issue IDs skipped, eight unrecorded and seven recorded falsely |

## Findings

- **F-1** **The record ticks none of H1 – H14.** The Sprints beneath meet them, each with its Tasks verified and its live pass on
  the Mac, iPad and iPhone:

  | AC | Met by |
  |---|---|
  | H1 – H4 | [SP-260] (core: the Bibliography World, `edition`, Tell, pen-name IDs) and [SP-261] (the Tell from the app) |
  | H5 – H7 | [SP-261] (tabs, Read this Work, Return to Production…); H6's paginated reader [SP-262] |
  | H8, H9 | [SP-262] (Edition History…, Literary Information…), [SP-263] (Add a Completed Work…, Make a Working Copy, the exports) |
  | H10, H11 | [SP-264] |
  | H12, H13 | [SP-265] (the tree, the season, the render study signed off, Settings ▸ Hall) and [SP-266] (the motion, Ambient Activity, Responsiveness) |
  | H14 | every Sprint's live passes, core and interop tests — **but "CI green"**: CI is green at `99c5c4e` (SP-265 complete; all three workflows), and **SP-266 is not committed, so CI has not run on it** |

  **Recommend:** tick H1 – H13 in the close, each citing its Sprints. H14 is ticked when CI is green on SP-266's commit.
- **F-2** [`Closed/Sprint-SP-265.md`](../Sprints/Closed/Sprint-SP-265.md)'s front matter reads `status: Active`; its status line,
  the index and the Epic say Closed. **Recommend:** `status: Closed`.
- **F-3** **`Task-Documentation.md` stops at T-0740** (last touched at `3ca5661`, SP-253's close). None of EP-063's 31 Task IDs
  (T-0766 – T-0796) has a row. **Recommend:** add the 31 rows: 29 ✅ Verified pointing at `Verified/`, and T-0783, T-0784 🔵 Backlog.
- **F-4** **`Issue-Documentation.md`'s batch table has no row for batch 40** (`I-0391 – I-0400`, [`Issue-verified-0391-0400.md`](../Issues/Verified/Issue-verified-0391-0400.md)),
  which holds 3 Issues (I-0391 – I-0393). **Recommend:** add the row with **3**.
- **F-5** **Fifteen Issue IDs were skipped, none of them used:**
  - **I-0383 – I-0390** — SP-261's close (`3b10489`) moved the counter 383 → 393 while issuing only I-0391 and I-0392, and recorded
    nothing. [`Issue-verified-0391-0400.md`](../Issues/Verified/Issue-verified-0391-0400.md) line 4 says *"I-0381–I-0390 are in"*
    the previous batch, which holds only I-0381 and I-0382.
  - **I-0394 – I-0400** — **my error, at SP-266's planning:** I moved the counter 394 → 401, and both
    [`next-ids.json`](../tools/next-ids.json)'s `_reserved` note and [`Closed/Sprint-SP-266.md`](../Sprints/Closed/Sprint-SP-266.md)
    (Progress, the planning entry) say they were *"assigned by hand"*. They never were; no file anywhere uses them.

  Nothing was issued twice; the harm is a record that states a falsehood. **Recommend:** set the issue counter back to **394**
  (nothing at or above it was ever issued); correct both notes; record I-0383 – I-0390 as skipped, never used, in the batch file
  that names them.

## Observations (no action proposed)

- **O-1** Pre-existing, not EP-063's: the Task index also lacks T-0741 – T-0765, and the Issue batch table lacks batch 39
  (I-0381 – I-0390: 2 Issues). The same gaps as F-3 and F-4, older; fix them with F-3 and F-4 if the close allows.
- **O-2** [T-0783] (an admitted ePub's cover becomes its Hall cover) and [T-0784] (read an ePub as a manuscript) sit in the backlog
  marked *"an [EP-063] candidate"*, assigned to no Sprint. The close should say whether they carry to another Epic or hold this one.
- **O-3** EP-063's Sprint records list their acceptance criteria without checkboxes (SP-260 – SP-266 alike), so they carry no
  ticked state to compare; each was met through its verified Tasks and live pass. Consistent across the Epic; nothing to fix.
- **O-4** T-0731's cover-image interop test failed once on `keep.drawingIn` during SP-266 and passed on two reruns: a flaky test,
  tracked nowhere.
- **O-5** The shared schemes `InkwynApp` and `InkwynApp-iOS` carry the SP-266 tuning variables, enabled
  (`SCRIVI_HALL_BREEZE=often`, a fixed `SCRIVI_HALL_DATE`, and one empty variable in the Mac scheme). They should not be committed
  enabled: anyone running from the shared scheme would get a gust every 8 s on a fixed date.

⚠️ **No systemic finding.** F-3 and F-4 repeat a known pattern: the indexes fall behind when nothing in a Sprint's close touches
them. Both are mechanical, one file each. **This is not grounds for a full Audit.** F-1 waits only on CI.

## Rulings (user, 2026-12-05: *"Fix as recommended"*)

- **F-1 – F-5: fixed as recommended**, 2026-12-05:
  - **F-1:** H1 – H13 ticked in [`Epic-EP-063.md`](../Epics/Closed/Epic-EP-063.md), each citing its Sprints. H14 is noted ⏸, to be
    ticked when CI is green on SP-266's commit. **EP-063 closes then.**
  - **F-2:** `Closed/Sprint-SP-265.md` front matter → `status: Closed`.
  - **F-3:** T-0766 – T-0796 indexed in `Task-Documentation.md` (29 ✅ Verified, T-0783 and T-0784 🔵 Backlog).
  - **F-4:** batch 40 added to `Issue-Documentation.md` with 3.
  - **F-5:** the issue counter set back to 394 (`next-id.py --peek` → I-0394). The false note was corrected in `next-ids.json`
    and `Closed/Sprint-SP-266.md`. I-0383 – I-0390 are recorded as skipped in both batch files.
- **O-1 – O-5:** no action, as proposed. O-2 (T-0783, T-0784) and O-5 (the scheme variables) are still to settle before the close.
- **2026-12-05:** CI green on `c20ecbd` (ScriviCore, Apple, Linux App); H14 ticked; **EP-063 closed** (user, 2026-12-05: *"Close when green"*).

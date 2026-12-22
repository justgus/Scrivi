# Audit Check — 2026-12-22 — before the [EP-065] close

**Scope:** EP-065 `[Apple]` The Trunk — Sprints SP-294 – SP-303; Tasks T-0899 – T-0938; the one Issue its Sprints filed (I-0424).
Plus the ID counter (check 7), and the spec's tests AC-T01 – AC-T25 against the Sprints that cite them.
**Method:** the seven mechanical checks of [`Audit-Guidelines.md`](Audit-Guidelines.md) § The Audit Check — greps and counts.
⚠️ **Read-only. This Check changed nothing** but adding this file; its findings are ruled as part of the Epic close. Working tree on
`99ad079c` ("SP-303 complete") plus the uncommitted closes of SP-302 and SP-303. (user, 2026-12-22: *"Run the check"*)

## Results

| # | Check | Result |
| - | ----- | ------ |
| 1 | AC status agreement | ⚠️ **F-1** — the record leaves TR1 – TR10 unticked. ⚠️ **F-2** — SP-296 closed with its six ACs unticked. The other nine Sprints tick every AC |
| 2 | Evidence exists (archive entries) | ✅ T-0899 – T-0938: 40 Tasks, one index row and one archive entry each, none left in active or backlog. ✅ I-0424 archived |
| 3 | Sprint status agreement | ✅ SP-294 – SP-303: front matter, status line, Sprint index and the Epic's Sprint table all say Closed. ⚠️ **F-3** — the Epic's own status lines |
| 4 | Counts, re-derived | ✅ no count of Sprints or Tasks is restated |
| 5 | Table/entry parity | ✅ the ten archive files hold 40 entries, matching their index rows |
| 6 | Orphan files | ✅ none. `Task-verified-0930.md` and `Task-verified-0935.md` are new, names the guidelines give; uncommitted |
| 7 | ID continuity | ✅ every ID has a home. ⚠️ **F-4** — the counter |
| + | The spec's AC-T01 – AC-T25 | ✅ each is cited by at least one closed Sprint. SP-296 is the only one to cite AC-T01 – AC-T04 and AC-T25 (see F-2) |

## Findings

- **F-1** `Epic-EP-065.md` ticks none of **TR1 – TR10**. Evidence: TR1, TR2 — SP-294, SP-296, SP-298; TR3, TR4 — SP-295; TR5 — SP-296;
  TR6 — SP-297; TR7 — SP-299; TR8 — SP-300, SP-301; TR9 — SP-302; TR10 — each Sprint, with F-6. **Recommend:** tick them, citing the Sprints.
- **F-2** `Sprint-SP-296.md` closed 2026-12-19 with **AC1 – AC6 unticked**. Its status line records live pass steps 1–6, findings 1–5 verified and CI
  green, and its Tasks T-0906 – T-0910 are verified. **Recommend:** tick them on that evidence.
- **F-3** Stale Epic text: the `Epic-Documentation.md` row and `Epic-EP-065.md`'s status line both read *"S1 = [SP-294] 🟡 Active"*; the
  record's sprint plan line stops at S8. **Recommend:** correct all three at the close.
- **F-4** `tools/next-ids.json` reads sprint **297**, task **911**: SP-297 – SP-303 and T-0911 – T-0938 were assigned by hand, the same slip as
  EP-061 F-7, EP-062 F-4, EP-063 F-5 and EP-068 F-2. `next-id.py` would re-issue them. **Recommend:** sprint 304, task 939, a note. Issue 425 is right.
- **F-5** `CLAUDE.md` lists the Keep's, Hall's and Arcade's inventories but not the Trunk's (`Scrivi_Trunk_Integration_Inventory_v0_1.md`).
  **Recommend:** add its line.
- **F-6** **TR10 asks for green CI, and ScriviCore CI's run on `7021b771` (51118450786) shows red.** Nothing failed. Each push builds and tests the core four ways:
  macOS and Ubuntu, each with and without sanitizers (extra checks for memory errors). Three passed. The fourth, `macos-latest` without sanitizers, waited 15
  minutes for a GitHub Mac and was cancelled before its first step, four times: *"The job was not acquired by Runner of type hosted"*. `7021b771` is the last
  push that changed the core. The same build and tests, run on the user's Mac on the same core code, pass: 1080 of 1080. The job was started a fifth time
  2026-12-22 (user: *"Retry the Job."*). **Recommend:** if GitHub gives it no Mac again, accept TR10 on the local run.
- **F-7** Older build headings still read *"🟠 Not Verified"* inside closed records (SP-295 – SP-298, `Task-verified-0899.md`,
  `Task-verified-0902.md`), under status lines that say Closed or Verified. They date what was true when written. **Recommend:** leave them.

**Known limits the Sprints recorded, for the close to accept (no action proposed):**
- SP-295: after a work's first index build, memory stays about 250 MB above use on Dumas; a phrase search on the generated history takes 2.4 s.
- SP-299: the history records no scene creation (its "Known limit").
- SP-298 Q8: no "Restore to the Manuscript" for a passage; Undo only.

⚠️ **No systemic finding.** F-1 – F-5 are mechanical slips, not grounds for a full Audit. F-4 has now recurred at five Epic closes.

## Rulings

(user, 2026-12-22: *"Yes, close it"*)

- **F-1 – F-5: fixed as recommended**, 2026-12-22.
- **F-6: met.** The fifth try got a Mac and passed (1080 of 1080); all four jobs of run 51118450786 are green.
- **F-7: left as is.** The known limits are accepted with the close.

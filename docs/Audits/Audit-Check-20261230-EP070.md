# Audit Check — 2026-12-30 — before the [EP-070] close

**Scope:** EP-070 `[Linux]` The Linux Trunk — Sprints SP-304 – SP-313; Tasks T-0939 – T-0976; Issues I-0425 – I-0451, with I-0380. Plus the ID counter
(check 7), and LT10's endpoints, smokes and CI against the code.
**Method:** the seven mechanical checks of [`Audit-Guidelines.md`](Audit-Guidelines.md) § The Audit Check — greps and counts.
⚠️ **Read-only. This Check changed nothing** but adding this file; its findings are ruled as part of the Epic close. Working tree on `adaaf809`
("SP-313 closed"), clean. (user, 2026-12-30: *"Run the check"*)

## Results

| # | Check | Result |
| - | ----- | ------ |
| 1 | AC status agreement | ✅ LT1 – LT11 all ticked; the Sprint table names the Sprint that met each. The ten Sprints leave no criterion unticked. No other file restates them |
| 2 | Evidence exists (archive entries) | ✅ T-0939 – T-0976: 38 Tasks, one index row and one archive entry each. ✅ Every Issue in scope has one home: 23 archived, 5 in the backlog (below) |
| 3 | Sprint status agreement | ✅ SP-304 – SP-313: front matter, status line, Sprint index and the Epic's table all say Closed. **F-1** — what the close itself must change |
| 4 | Counts, re-derived | ✅ the Issue index's counts for batches 43 – 45 are right (10, 10, 6). **F-3** — LT10's endpoint count |
| 5 | Table/entry parity | ✅ in the Epic's own archives. **F-4** — one older batch |
| 6 | Orphan files | ✅ none |
| 7 | ID continuity | ✅ every ID has a home; the counter is right (SP-314, T-0977, I-0452, EP-071): the slip of five earlier closes did not recur |
| + | LT10 against the code | ✅ every `scrivi_trunk_*` and `scrivi_mosaic_*` endpoint is bound, and named in a Linux test and in a core test. ✅ All nine Trunk smokes are in CI |
| + | CI | ✅ ScriviCore (four jobs) and Linux App (two) green on `32acf186`; only documents changed since. Apple green on `253a3275`, the last push that changed the app |

## Findings

- **F-1** To change at the close, all still saying *Active* or *waits*: the EP-070 row in `Epic-Documentation.md`; its section in `Epic-active.md`; **[EP-056]** (the `.deb`), in `Epic-backlog.md` and its index
  row, which waited for the Linux Trunk last of all; **[SP-228]** (TestFlight), which waited for this Epic. **Recommend:** correct them with the close; both are then free to start.
- **F-2** `Epic-EP-070.md`'s log has one line out of order: SP-310's close (2026-12-25) stands after SP-311's lines of 2026-12-27. **Recommend:** move it.
- **F-3** LT10 asks for a binding test for *"each of the 27 endpoints"*. There are now 30, all tested. **Recommend:** say so beside the criterion.
- **F-4** Older than this Epic: `Issue-verified-0391-0400.md` holds ten entries and eight table rows (I-0399 and I-0400 have none), and I-0424 in `Issue-verified-0421-0430.md` (line 122) still calls [SP-295] *🟡 Active*. **Recommend:** add the two rows; correct the line.
- **F-5** [SP-311] closed without ScriviCore CI's plain macOS job, which GitHub gave no machine. The same job has since passed on `253a3275` and `32acf186`, which hold that code. **Recommend:** nothing to do; LT10's green CI is met.

**Open Issues the Epic filed, for the close to accept as not blocking (no criterion depends on them):** I-0444 (readers show hidden backslashes, core and Apple, Medium) · I-0445 (the Arcade Reader's Find, Linux, Medium) · I-0446 and I-0447
(the Mac's Spyglass and Mosaic, Low) · I-0451 (the Arcade Reader's smoke on a busy machine, Low; it could turn a CI run red).

**Known limits the Sprints recorded, for the close to accept:**
- SP-306: dragging a whole heading with the mouse on the Mac leaves its mark behind; a list is not renumbered after a cut.
- SP-308: a scene made after a revision and never edited also shows in that revision, as on the Mac. A revision that changed several scenes goes to one of them; several changes in one scene are marked as one run.
- SP-312: a story being made cannot be cancelled; no bar inside a project's own window.

⚠️ **No systemic finding.** No full Audit is recommended.

## Rulings

(user, 2026-12-30: *"Close EP-070"*)

- **F-1 – F-4: fixed as recommended**, 2026-12-30. **F-5:** nothing to do.
- The five open Issues and the known limits are accepted with the close.

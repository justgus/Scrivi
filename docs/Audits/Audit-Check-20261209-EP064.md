# Audit Check — 2026-12-09 — before the [EP-064] close

**Scope:** EP-064 `[Apple]` The Arcade — Sprints SP-267 – SP-275; Tasks T-0797 – T-0834 and T-0459 (carried by SP-273); Issues
I-0394 – I-0408 (filed in its Sprints). Plus the ID counter, which check 7 needs.
**Method:** the seven mechanical checks of [`Audit-Guidelines.md`](Audit-Guidelines.md) § The Audit Check — greps and counts.
⚠️ **Read-only. This Check changed nothing**; its findings are ruled as part of the Epic close. Tree at `64bbe3e` ("SP-0275
complete"). (user, 2026-12-09: *"Run the audit check."*)

## Results

| # | Check | Result |
| - | ----- | ------ |
| 1 | AC status agreement | ⚠️ **F-1** — `Epic-active.md` and `Epic-Documentation.md` agree EP-064 is 🟡 ACTIVE and defer to the record ([`Epic-EP-064.md`](../Epics/Closed/Epic-EP-064.md)). The record ticks **none** of A1 – A15; the Sprints beneath meet A1 – A14, and A15 all but CI |
| 2 | Evidence exists (archive entries) | ✅ T-0797 – T-0804, T-0806 – T-0834, T-0459: every one in `Tasks/Verified/` with one index row. ✅ T-0805: 🔵 in `Task-backlog.md`, with its index row. ✅ I-0394 – I-0408: an entry each in `Issue-verified-0391-0400.md` / `-0401-0410.md` |
| 3 | Sprint status agreement | ✅ SP-267 – SP-275: front matter `Closed`, ✅ CLOSED status lines, Closed in `Sprint-Documentation.md` and both Epic files, absent from `Sprint-backlog.md` |
| 4 | Counts, re-derived | ⚠️ **F-2** — `Issue-Documentation.md` says *"Currently: **129 verified Issues**"*; the batch files hold **273** |
| 5 | Table/entry parity | ✅ batch 40: 10 rows, 10 entries. ✅ batch 41: 8 rows, 8 entries |
| 6 | Orphan files | ✅ every top-level file is one the guidelines name (`Epic-EP-044.md`, EP-044's draft; `Epic-EP-064.md`, this record; `Sprint-SP-228.md`, Planning; `Rig-Live-Pass-Held.md`, EP-057) |
| 7 | ID continuity (SP-267 – SP-275, T-0797 – T-0834, I-0394 – I-0408) | ✅ every ID has a home; nothing skipped. `next-id.py --peek` → SP-276, T-0835, I-0409, EP-068: one past the last issued of each |

## Findings

- **F-1** **The record ticks none of A1 – A15.** The Sprints beneath meet them, each with its Tasks verified and its live pass on
  the Mac, iPad and iPhone:

  | AC | Met by |
  |---|---|
  | A1, A2 | [SP-267] (the Arcade World, the three kinds, Add a Work…, the cover chain) |
  | A3, A4, A6 | [SP-268] (arches, Collections, Move / Copy / Cancel, Organize…, Find…, Undo); A6's carousel turn [SP-269] |
  | A5 | [SP-269] (the shared Group presenter, in the Arcade and the Hall) |
  | A7 | [SP-270] |
  | A8, A9 | [SP-271] |
  | A10 | [SP-272] (the five marks, side tabs, clustering) and [SP-273] (links) |
  | A11, A12 | [SP-274] (the sky in the core; stars and licensed constellation lines, off by default) |
  | A13 | [SP-274] (the render study, ruled *"Looks right"*) and [SP-275] (the sky drawn) |
  | A14 | [SP-268] (the Weave's and Groups' settings) and [SP-275] (Settings ▸ Arcade ▸ Sky, Rest) |
  | A15 | every Sprint's live passes, core and interop tests, and [SP-275]'s sweep (I-0405, I-0406) — **but "CI green"**: at `64bbe3e` Apple CI is ✅ green; **ScriviCore CI and Linux App CI were still running** when this Check was written. They were red at `aae5f75` and `6605ed4` (I-0407, I-0408); this is their first run with the fixes |

  **Recommend:** tick A1 – A14 in the close, each citing its Sprints. Tick A15 when ScriviCore CI and Linux App CI are green at
  `64bbe3e`. If either is red, reopen I-0407 or I-0408.
- **F-2** **`Issue-Documentation.md` § Verified Issues restates a count 144 short:** *"129 verified Issues"* (last set at
  `910ccff`, August), against **273** `## I-0` entries across `Issues/Verified/`. Not EP-064's doing, but it is the kind of
  restated figure check 4 exists for. ⚠️ EP-063's Check reported *"no other restated statistic"* and missed it. **Recommend:**
  replace the figure with a pointer to the batch table. A restated count goes stale again at the next close; a derived one does not.

## Observations (no action proposed unless ruled)

- **O-1** **The shared iOS scheme still ships EP-063's tuning variables enabled:** `SCRIVI_HALL_DATE=2027-11-15`,
  `SCRIVI_HALL_BREEZE=often`, and one empty variable (`InkwynApp-iOS.xcscheme`, committed at `64bbe3e`). EP-063's Check raised
  this as its O-5, *"still to settle before the close"*, and it was not settled. ⚠️ Since SP-275 it matters more: the date now sets
  the Arcade's sky too, so the iOS Arcade shows the night of 15 November 2027. **Recommend:** switch all three off (`isEnabled =
  "NO"`), keeping them in the scheme for the next study.
- **O-2** [T-0805] (open the Arcade World and the Bibliography World in Worldbuilder) is 🔵 in the backlog as *"EP-064
  (unscheduled)"*, kept there by [SP-273] Q14. The close should say whether it carries to another Epic or stays unowned.
- **O-3** Pre-existing, not EP-064's: `Issue-Documentation.md`'s batch table still has no row for batch 39 (`I-0381 – I-0390`:
  I-0381 and I-0382). This is EP-063's O-1, which was ruled no action.
- **O-4** `next-ids.json`'s `_updated` still reads `2026-12-05`, though its counters have moved since. Harmless: `next-id.py`
  reads the counters, not the date.

⚠️ **No systemic finding.** F-2 is one stale figure, older than this Epic. **This is not grounds for a full Audit.** F-1 waits only
on CI.

## Rulings (user, 2026-12-09: *"Fix as recommended"*)

- **F-1: fixed as recommended**, 2026-12-09, with one correction. A2 – A14 are ticked. ⚠️ **A1 was ticked in error and then unticked:** its *"browsable as a World"* is T-0805 (open the Arcade World in Worldbuilder), which was deferred to the backlog at SP-268 and never built. This Check's F-1 table credited A1 to SP-267 without reading T-0805, so O-2 was really part of F-1. The others are ticked in [`Epic-EP-064.md`](../Epics/Closed/Epic-EP-064.md), each citing its
  Sprints. A15 is noted ⏸, to be ticked when ScriviCore CI and Linux App CI are green at `64bbe3e`; **EP-064 closes then**, on your
  word. While the fixes were made, ScriviCore CI's `ubuntu-latest` job got past **Build** with ✅, so I-0407's fix compiles under
  GCC. Its tests and the Linux App run were still going.
- **F-2: fixed as recommended**, 2026-12-09. `Issue-Documentation.md` § Verified Issues no longer states a total; it points to the
  batch table. ⚠️ **This Check's own figure, 273, was wrong too:** a naive `^## I-0` count. The archives use two formats (headings,
  and table rows in older files), so it undercounts. The batch table sums to **325**, plus batch 39's 2, which has no row (O-3).
  No hand-stated total replaces it.
- **O-1: fixed as recommended**, 2026-12-09. `InkwynApp-iOS.xcscheme`'s `SCRIVI_HALL_DATE`, `SCRIVI_HALL_BREEZE` and the empty
  variable are now `isEnabled = "NO"`, kept for the next study. (The Mac scheme's `SCRIVI_DIAG_TIMING=1`, enabled, was not raised by
  this Check and is unchanged.)
- **O-2 – O-4:** no action. O-2 (T-0805) had no recommendation; it is still to settle at the close.
- **O-2 / A1, settled 2026-12-09** (user, 2026-12-09: *"Move it out of EP-064"*): T-0805 is out of EP-064, unowned in the backlog; A1 amended to drop *browsable as a World* and ticked.

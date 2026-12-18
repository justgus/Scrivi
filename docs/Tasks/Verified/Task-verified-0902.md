# Verified Tasks — T-0902, T-0903, T-0904, T-0905

**Sprint:** [SP-295] · **Epic:** [EP-065] · **Platform:** `[ScriviCore]`
✅ **USER-VERIFIED 2026-12-17** (user, 2026-12-17: *"Verify and close"*): CI green at `cedb0dc0` ("SP-295 second implementation"): Linux App (run 50215334703); ScriviCore (run 50215334983 — macOS and Ubuntu, with and without sanitizers); Apple CI not triggered (nothing under `Inkwyn/` changed).
**Archived:** 2026-12-17, with [SP-295]'s close.

---

## ✅ T-0902 — `[ScriviCore]` EP-065 S2: Unicode tables and the search grammar

**Epic:** [EP-065] · **Sprint:** [SP-295] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-295.md`](../Sprints/Closed/Sprint-SP-295.md) · **Status:** ✅ Verified 2026-12-17 (user, 2026-12-17: *"Verify and close"*) · **Date Requested:** 2026-12-17 (user, 2026-12-17: *"Plan S2"*)

**Scope:** Q2, Epic Q6: `tools/gen_unicode_tables.py` → `src/trunk/UnicodeTables.cpp` (Unicode 17.0: letters and digits, case folding, NFC); the tokenizer (inner `'` `’` `-`); the query parser — AND / OR / NOT, precedence NOT > AND > OR, adjacency, parentheses, quotes, escapes, `?` and `*` within a word — with errors at their position. AC1.

**Implemented 2026-12-17 (🟠 Not Verified):** `tools/gen_unicode_tables.py`, `src/trunk/UnicodeTables.*`, `src/trunk/Unicode.*`, `src/trunk/Query.*`; `tests/unit/TrunkQueryTests.cpp`. See [SP-295] Implementation.

---

## ✅ T-0903 — `[ScriviCore]` EP-065 S2: The passage index — build, store, catch up

> **2026-12-17, second pass** (user: *"Yes, in SP-295"*): the index no longer re-reads the history files after an edit (it takes new events from the open history), keeps its own compact copy of the history, and stores its lists flat. Search after an edit 394 → 58 ms (Dumas); footprint after the first search 502 → 273 MB. 🟠 Not Verified. Details: [SP-295] "Second pass — implemented".

**Epic:** [EP-065] · **Sprint:** [SP-295] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-295.md`](../Sprints/Closed/Sprint-SP-295.md) · **Status:** ✅ Verified 2026-12-17 (user, 2026-12-17: *"Verify and close"*) · **Date Requested:** 2026-12-17 (user, 2026-12-17: *"Plan S2"*)

**Scope:** Q1, Q3, Q4: the tracker moved from `tools/` into `src/trunk/`; per work, passages, their folded words and where each piece stops surviving, in `.scrivi-cache/`; caught up at search from the saved state, replayed from the root otherwise; a full rebuild equals it. AC2.

**Implemented 2026-12-17 (🟠 Not Verified):** `src/trunk/Replay.*`, `src/trunk/WordIndex.*` — a new replay, not the spike's tracker moved; words folded AND exact (Match Case). The index is exact at every event of a forked random history; catch-up equals a rebuild. See [SP-295] Implementation and findings 1–4.

---

## ✅ T-0904 — `[ScriviCore]` EP-065 S2: Search endpoints and results

**Epic:** [EP-065] · **Sprint:** [SP-295] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-295.md`](../Sprints/Closed/Sprint-SP-295.md) · **Status:** ✅ Verified 2026-12-17 (user, 2026-12-17: *"Verify and close"*) · **Date Requested:** 2026-12-17 (user, 2026-12-17: *"Plan S2"*)

**Scope:** Q5, Q6, Q8: `scrivi_trunk_parse_query`, `_search_work`, `_search_entries`, `_index_status`; one result per passage with its occurrences, context and citation (work › chapter › scene › position at an event, titles as now). AC3.

**Implemented 2026-12-17 (🟠 Not Verified):** `src/trunk/Search.*`; `scrivi_trunk_parse_query`, `_search_work`, `_search_entries`, `_index_status` (`scrivi.h`). Delete Permanently also removes the index file. See [SP-295] Implementation.

---

## ✅ T-0905 — `[ScriviCore]` EP-065 S2: Search fixtures and measurements

**Epic:** [EP-065] · **Sprint:** [SP-295] (✅ Closed) → [`../Sprints/Closed/Sprint-SP-295.md`](../Sprints/Closed/Sprint-SP-295.md) · **Status:** ✅ Verified 2026-12-17 (user, 2026-12-17: *"Verify and close"*) · **Date Requested:** 2026-12-17 (user, 2026-12-17: *"Plan S2"*)

**Scope:** Q9: AC-T05–AC-T10 fixtures through the endpoints; on copies of Dumas and the generated 100,000: build time, memory, size, catch-up, search times, against the targets. AC4.

**Implemented 2026-12-17 (🟠 Not Verified):** `tests/integration/TrunkSearchTests.cpp`, `tools/scrivi_trunk_probe.cpp`; the figures and findings are in [SP-295]. ✅ Dumas targets met in Release; ⚠️ memory 1.06 GB / 2.2 GB (finding 1).

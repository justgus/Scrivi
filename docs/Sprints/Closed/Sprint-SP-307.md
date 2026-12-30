---
sprint: SP-307
epic: EP-070
status: Closed
platform: Linux
created: 2026-12-24
---

# SP-307 — `[Linux]` [EP-070] S3: search everything written, and Discovery

**Status:** ✅ **CLOSED** 2026-12-24 (user, 2026-12-24: *"R1 passes, close on green."*); live pass complete on Linux. CI: Linux App CI ✅ at `2a51ba9f`, both jobs (Qt 6.4); no core or Apple code changed, so no other workflow ran. Active 2026-12-24 (user, 2026-12-24: *"Activate and build"*). Was 🔵 Planning 2026-12-24 (user, 2026-12-24: *"Next in EP-070 is S3.  Please plan it."*) — Q1–Q9 ✅ ruled as recommended (user, 2026-12-24: *"As recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — S3 of eight. Closes **LT3**, **LT4** and **LT6**.
**Carries:** [T-0952] the search · [T-0953] its results · [T-0954] Discovery and Organization · [T-0955] World criteria and Discover Related Material….
**Reference:** the finished Mac (`Inkwyn/App/TrunkModel.swift`, `Inkwyn/Views/TrunkView.swift`), with [SP-296]'s and [SP-297]'s rulings.
**Size:** L — no core change planned; the Mac took a Sprint and a half for the same. It all lands on `TrunkSurface`, with one new panel.

## Goal

In the Trunk, the writer types a word and finds it in everything she has ever written, deleted text and other branches included, and keeps
what she finds. With nothing typed, what rests there is arranged by what belongs together, not by date. She can narrow it to the characters
and places she chooses, and ask what is related to one thing. Nothing searched or arranged is changed.

**Not yet:** *See It in the Spyglass* (S4), *Add to a Mosaic* (S5). Neither is shown until it works.

## What reading the code found (2026-12-24, `main` at `89da2efb`)

1. **The core and the binding are done.** `trunkSearchWork`, `trunkSearchEntries`, `trunkWorkProfile` and `trunkDiscover` are on `ScriviBridge`
   (`ScriviBridge.hpp:717–722`) and tested ([T-0939]). Nothing in the app calls them.
2. **The surface knows one order.** `TrunkSurface::arrange` (`TrunkSurface.cpp:287`) sorts by date and packs rows. It has no found work, no count of passages, and
   its objects drop the entry's `projectID` and scenes, which Discovery and Literary Origin need.
3. **⚠️ The Ground would change with every search.** Its seed is made from the objects *shown* (`updateGround`, `:538`). The Mac's is made from what *rests* there
   (`TrunkModel.held`). Linux must do the same before the shown list can be narrowed.
4. **⚠️ Two of these calls at once can hold up opening a project** (by reading). A search takes the history registry's lock, then waits for the lock another
   search or profile holds while it builds an index (`scrivi_c_api.cpp:10508`, `:10628`); opening a project needs the first of those locks. On Linux they must go **one at a
   time through one queue**. The Mac starts a search and the profiles together (`TrunkModel.load`), so it can happen there.
5. **⚠️ The app's usual 5-second limit would end an honest first index.** `AsyncCall::kDefaultTimeoutMs` suits a dead share; a first index took 1.1 s on the Mac for Dumas and is
   not yet measured on the VM. A call already running cannot be stopped, only its answer dropped.
6. **⚠️ A retained passage shows no text on the Mac** (by reading). Retain stores where the passage is, not its words ([SP-294] Q4), to be *"read … when shown"*;
   nothing in the Mac's Trunk reads them, so the card has a title and a date only. → [I-0442] (Q7).
7. **Ctrl+F does nothing in the Trunk.** The Landing window sends it to the Hall's or the Arcade's Find… only (`ScriviWindow.cpp:655`).
8. **Settings ▸ Trunk lacks Discovery's half** (`KeepSettings.cpp:461`), left for this Sprint by [SP-304] Q7.
9. **The Ground is slow to draw on the VM** ([I-0433], open: about 400 ms a frame in the Landing window). Typing in a field over it may lag.

## Questions — ✅ ruled as recommended (user, 2026-12-24: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint, or two?** | **One**, as the Epic has it, with search built and tested before Discovery is begun. *Alternative:* split it after [T-0953], so you get search sooner, at the price of a second live pass. |
| **Q2** | **The search field.** | **As the Mac:** always at the top of the Trunk, *Search everything ever written*, with **Aa** (Match Case), **World Criteria** and **Clear**. **Return** searches; **Ctrl+F** goes to the field; **Esc** in it clears. A mistake in the query is said under the field with its place, and the cursor is put there. |
| **Q3** | **What a search looks at, and what it shows.** | **As the Mac:** every work the Keep knows, one at a time, results appearing as they come. A work in the Trunk shows every match; any other shows only text **no longer in it**. One Folio per work with its count, most first, and the resting passages that match. Works that could not be searched are named. |
| **Q4** | **Stopping it** (findings 4, 5). | One queue for searches and profiles, never two at once, with no 5-second limit. *Searching "title"…* has a **Cancel**. A new query, Cancel, leaving the Trunk or opening a project drops every work still waiting; the one being read finishes unseen. |
| **Q5** | **A found work's passages.** | **A panel at the right of the Trunk**, as the Mac's inspector: each passage with the words found marked, its chapter and scene, when it was written, and whether it is no longer in the work. **Retain in the Trunk** on each one's menu. |
| **Q6** | **Discovery's commands.** | In **the Trunk's menu**: **Organization ▸** Discovery (the default), Chronological, Literary Origin; and **Recompose…**. **Discover Related Material…** on an object's menu, with a *Related to …* line and **Show All**. **Settings ▸ Trunk** gains Relationships, Words and Chance (50 / 30 / 20). All of it is remembered on this device; none of it is undoable. |
| **Q7** | **A retained passage's words** (finding 6). | **On Linux, show them:** read from the work's history through the same queue, with the words around them; if the work cannot be read, the card says so. **File the Mac's as an Issue** and fix it after this Sprint. *Alternative:* fix the Mac here, with a Mac, iPad and iPhone pass added. |
| **Q8** | **A large history on the VM** (Epic Q8). | **Measure first**, on a copy of Dumas on `scrivi-vm`: the first index, a second search, the memory at its peak, and typing over the moving Ground (finding 9). The figures go in this record. If typing lags, I bring you [I-0433] as a choice rather than fixing it unasked. |
| **Q9** | **Tests and the live pass.** | A new `trunk_search_smoke`, in CI: deleted text and another branch found; a query's mistake; an unreachable work named; Cancel and a newer query; the Ground unchanged by a search; Retain; each Organization; criteria with and without a query; related; a restart. The live pass on `scrivi-vm`, on a **copy** of Dumas (I-0150). |

## Acceptance criteria

- [x] **AC1** — [T-0952] a query finds text in every reachable work the Keep knows, deleted text and other branches included; unreachable works are named; no work's own files
      change (only its derived index in `.scrivi-cache`).
- [x] **AC2** — [T-0952] the core's grammar, its mistakes shown at their place; never two whole-history calls at once; Cancel, a newer query, leaving the Trunk and opening a
      project each drop what is waiting; the window goes on responding throughout.
- [x] **AC3** — [T-0953] one Folio per work with its count and place, and the matching passages; the panel's passages and citations as the Mac's; Clear restores the
      arrangement and the camera; the Ground does not change with a search.
- [x] **AC4** — [T-0953] Retain keeps a passage in the Trunk, its words shown (Q7).
- [x] **AC5** — [T-0954] Discovery by default: the same seed gives the same surface, Recompose… another; Chronological and Literary Origin; the three weights act at once, and all at 0
      arranges by date; Restore Trunk Defaults resets them.
- [x] **AC6** — [T-0955] criteria alone narrow the surface; with a query only passages in scenes tied to every chosen object are found; Discover Related Material… shows what
      shares World objects, most related first. A work whose objects cannot be read is named.
- [x] **AC7** — every action in a menu and by keyboard; the field, tokens, found works and the panel's passages named to AT-SPI; the query, organization, criteria and related view
      return after a restart; nothing here is undoable or writes to a work.
- [x] **AC8** — Q8's figures recorded; the smoke in CI; every Linux smoke and ctest green on `scrivi-vm`; the live pass; CI green.

## Build order

1. Q8's measurement on `scrivi-vm`, before the queue's behaviour is settled. 2. The Ground's seed (finding 3), then T-0952. 3. T-0953 and Retain.
4. T-0954, with Settings. 5. T-0955. 6. Every Linux smoke, then the live pass, its steps written against what was built.

## Q8 — measured on `scrivi-vm`, 2026-12-24

On a copy of Dumas (56 MB) on the VM's own disk, a Debug build; removed afterwards.

| What | Figure |
|---|---|
| The first index (first search ever) | 7.1 s; peak memory 440 MB in the core alone |
| The same work after a restart, its index on disk | 1.5 s |
| A second search | 0.06 s for a rare word, about 1 s for *the*, about 2.8 s for the phrase *"said the"* |
| The whole app at its peak | 567 MB, in a 1600 × 1000 window |
| Typing in the field **while the first index is built** | 0.9 ms at worst: it does not lag |
| Typing in the field **over the moving Ground** | the key itself 0.1 ms, but one frame of the Trunk takes about 67 ms and one is asked for every 50 ms, so a letter can wait up to about 70 ms to show |

⚠️ The last row is [I-0433] (the slow Ground), not the search. Not fixed: the user's choice (Q8). Offscreen figures; the live pass is what shows how it feels.

## What was built that the rulings did not say

- **A work whose file is gone is never handed to the core.** For a missing path the core answers "ok" and **makes a folder there** for its index, which then
  blocks the work's return (found by `trunk_smoke`). The Mac's `withProjectPath` already guards it; Linux now does too. The core's half → [I-0443].
- **A hidden Trunk reads nothing.** Otherwise setting a work aside in the Keep would have indexed it at once.
- **A work whose file is gone may not be named** when the core knows from this session that its words cannot match: nothing was missed. It is named whenever they could.
- **A search shows its results from the top left**, wherever the camera was; Clear returns the camera. After a restart the resting camera returns too.
- **Discover Related Material…** used during a search ends the search, which would hide what it shows.

## Live pass — Linux, on a COPY (I-0150)

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, then pull and build `~/Dev/Scrivi`. The copy is
`/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name).
The Trunk is never up beside a project: close the project's window first, then choose **The Trunk** in the Landing window's destination menu.

1. **A deleted word.** In the Keep, open the copy. In its manuscript, type a sentence with the word *marigold* in it, wait a few seconds, delete the sentence, and
   close the project's window. In the Trunk, press **Ctrl+F**, type `marigold`, press **Return**. *Searching "…"…* shows, then the copy's Folio with its count and where it
   is now. The window goes on responding meanwhile.
2. **Its passages, in the Trunk.** Click that Folio (or choose it with the arrows and press **Return**). At the right: the sentence, *marigold* marked, its chapter and scene,
   when it was written, *no longer in the work*.
3. **Retain, in the Trunk.** Right-click that passage ▸ **Retain in the Trunk**. Press **Clear**. A card rests in the Trunk with the sentence on it.
4. **A mistake, in the Trunk's field.** Type `(lantern` and press **Return**: the mistake and its place are said under the field, the cursor is there.
5. **Cancel, in the Trunk.** Search for `"said the"` and press **Cancel** while it runs: it stops at once and names what was not searched.
6. **Opening a project during a search.** In the Trunk, search for `the`; at once go to **The Keep** and open another work. It opens.
7. **Organization, in the Trunk.** Set two or more works aside in the Keep first (each work's menu ▸ **Set Aside…**). In the Trunk's destination menu choose
   **Organization ▸** *Chronological*, *Literary Origin*, then *Discovery*; then **Recompose…**.
8. **Settings ▸ Trunk.** Move **Relationships**, **Words** and **Chance** to zero: the Trunk arranges by date. **Restore Trunk Defaults** puts them back.
9. **World Criteria, in the Trunk.** With the Dumas copy set aside, press **World Criteria**, choose a character. The Trunk narrows; its name stands under the field. Search
   for a word: only passages in that character's scenes. **Clear** removes both.
10. **Related, in the Trunk.** Right-click a card ▸ **Discover Related Material…**: *Related to …* shows, that card first. **Show All** returns.
11. **A restart.** Leave a search in the Trunk's field, quit Inkwyn, start it, go to the Trunk: the search is there and its results come back.
12. **How it looks and feels.** Typing in the Trunk's field while the Ground moves: does it lag (I-0433)? Try it in Light and in Dark.
13. **By ear, if Orca is on.** The field, *Match Case*, *World Criteria*, a found Folio (*"title, N passages"*) and each passage are read out.

### Result — 2026-12-24 (user), at `65cb9cfa`

**Passed:** 1–13 (user: *"other than the above 1-13 all pass"*), with two findings.

- **Step 5 → fixed here.** *"What was not searched is a longer list than can show completely in the message box under the Search field."* The bar took its height from the
  text before (34 px of the 68 needed, reproduced in `trunk_search_smoke`); it now lays itself out first (`placeOverlays`). ✅ **R1** passes (user, 2026-12-24).
- **Step 12 → [I-0433], not changed.** The Ground's movement is *"jerky (i.e. not smooth)"* but *"does not appear to cause lag in the UI"*.

**R1. The list, in the Trunk.** On `scrivi-vm`, with the fix pulled and built: in the Trunk search for `"said the"` and press **Cancel** while it runs. Every work not searched
is named under the field, none cut off.

## Progress log

- 2026-12-24 — 🔵 Planned (user, 2026-12-24: *"Next in EP-070 is S3.  Please plan it."*): findings 1–9, Q1–Q9, T-0952–T-0955 filed. Nothing is built or measured yet.
- 2026-12-24 — ✅ Q1–Q9 ruled as recommended (user, 2026-12-24: *"As recommended"*). I-0442 (Mac) filed (Q7). Still 🔵 Planning.
- 2026-12-24 — 🟡 Activated (user, 2026-12-24: *"Activate and build"*).
- 2026-12-24 — 🟠 T-0952–T-0955 built. On `scrivi-vm`: `trunk_search_smoke` new and in CI; all 60 Linux smokes in CI's list pass; ctest 1092/1092; the full Linux build has no
  warnings; the six `scripts/check-*.sh` pass. No core or Apple code changed, so the Mac's and iOS's tests were not run. I-0443 filed. ⏳ The live pass and CI are left.
- 2026-12-24 — Live pass (user): 1–13 pass; step 5's cut-off list fixed; step 12's jerky Ground recorded on [I-0433]. The three Trunk smokes pass. ⏳ R1 and CI.
- 2026-12-24 — ⚠️ CI at `65cb9cfa`: Linux App CI failed before building anything (the Ubuntu mirrors timed out installing Qt), so [SP-307] is not yet compiled on Qt 6.4. The next push runs it again.
- 2026-12-24 — ✅ **Closed** (user, 2026-12-24: *"R1 passes, close on green."*). CI: Linux App CI ✅ at `2a51ba9f`, both jobs (Qt 6.4); no core or Apple code changed, so no other workflow ran.

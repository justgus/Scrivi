---
sprint: SP-306
epic: EP-070
status: Planning
platform: All
created: 2026-12-23
---

# SP-306 — `[ScriviCore]` `[Linux]` `[Apple]` What a cut takes with it: heading marks, a later undo, and the Mac's Trunk faults

**Status:** 🔵 **PLANNING** 2026-12-23 (user, 2026-12-23: *"Yes, plan it"*) — Q1–Q9 to rule. It starts after [SP-305] closes.
**Epic:** [EP-070] → [`../Epics/Epic-EP-070.md`](../Epics/Epic-EP-070.md) — an extra Sprint between S2 and S3; S3–S8 keep their numbers (Q8).
**Carries:** [T-0947] a heading's and list item's mark goes with it ([I-0430]) · [T-0948] a Trunk entry remembers its cut · [T-0949] the entry follows an undo after the
project is reopened, and only one that landed ([I-0425]) · [T-0950] the Apple chapter title, count, Send a Copy and focus ([I-0429], [I-0426]).
**Reference:** [SP-305]'s live pass (steps 5, 7, 9) and its fix of [I-0428]; [SP-296] Q8; [SP-298]; [SP-162] Q1.
**Size:** M–L — a small core addition, then Linux and the shared Apple code; live passes on Linux, Mac, iPad and iPhone.

## Goal

What the writer cuts, copies or sets aside is whole: a heading goes with its mark, and a chapter with its own title. An undo takes the entry out of the Trunk
whether it is made at once or after the project has been closed and opened again. The Mac, iPad and iPhone do what Linux does.

## What reading the code found (2026-12-23, `main` at `eac437bd`)

⚠️ None of the Apple faults has been reproduced; each is reproduced by a test before it is fixed.

1. **The heading mark** ([I-0430]). The caret can only rest after a hidden `## `, so a selection of the whole heading never holds it. Each command then acts on that
   selection as it is: `balancedEdit` and `balancedCopy` (`ScriviCore/src/markdown/Editing.cpp:501`, `:552`), and the raw stored text for a Set Aside within one scene. So the
   selection has to be widened **once, before** the command, or the kept text and the cut will disagree.
2. **⚠️ A mark that travels can land in the wrong place.** Copy a whole heading and paste it into the middle of a sentence: the `## ` would show there as plain text. Today it
   cannot happen, because the mark never leaves (Q2).
3. **The later undo.** The link between a cut and its entry is kept in memory only (`ManuscriptStructure.trunkCuts`, `:89`; Linux's `trunkCuts_`). The entry on disk
   has the event **before** the cut, but not the cut's own event, and `trunk_list` does not list removed entries. Undo could be followed from what is stored; Redo could not.
4. **⚠️ A copy of a work has the same project ID and the same history events** (T-0897). Matched by those alone, undoing a Set Aside in the copy would take the **original's** entry
   out of the Trunk, while the original still lacks the passage.
5. **A Mosaic is safe.** A passage tile has its own copy of the text (`scrivi.h:1118`), so an entry that leaves the Trunk empties nothing.
6. **The refused undo** ([I-0425]). `apply(step:)` moves the entry (`ManuscriptStructure.swift:159`) before the structural undo runs. Linux moves it once the undo has landed.
7. **The chapter's title** ([I-0429]). `cutAcrossScenes` (`:784`) does not set `dropsChapter`. The core's half and the Swift field are already in ([I-0428]).
8. **The count** ([I-0429]). `TrunkObject.place` (`TrunkModel.swift:24`) counts the zero-length scene beside a whole scene or chapter.
9. **Send a Copy of the only scene or chapter** ([I-0426]) is refused at `ManuscriptStructure.swift:1068`, with no explanation for Set Aside either.
10. **Where Undo goes after a Navigator command.** On Linux the keyboard stayed in the search field until the cut landed. `sendScenesToTrunk` (`:1049`) does not move the focus on
    Apple; what happens there has not been tried.
11. **The intermittent Mac test.** *Replace All writes only the matched scenes…* (`ScriviInteropTests.swift:8040`) leaves an unmatched scene unsaved and expects that no one writes
    it. The likely cause is its own 1-second autosave firing when the full suite runs slowly. It fails without this work too, and Apple CI passed on `eac437bd`.

## Questions — ⏳ to rule

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **When does a mark go with its text?** | **When the selection takes all the visible text of a heading or list item, its mark goes too**, in Cut, Copy, Delete, the copy buffers and both Trunk commands, on every platform. Part of a heading leaves the mark. **Typing or pasting over it keeps the mark**, so a heading can be retitled. *Alternative:* the Delete key keeps the mark, as word processors do; the text after a selection can then become a heading, as you saw. |
| **Q2** | **Pasting one back** (finding 2). | **The mark is kept only when the paste starts a paragraph;** inside a line, the words alone go in. Other apps get the words without marks, as now. |
| **Q3** | **Undo after the project was closed.** | **The entry follows, as in the same session:** Undo takes it out of the Trunk, Redo puts it back, with nothing shown. The question before undoing an earlier session's change stays. This replaces [SP-305] Q4's limit. |
| **Q4** | **How it is remembered.** | **The entry stores its cut's event and where the work's package was.** Two additive core calls: one records that, one lists a work's cuts when it opens, removed entries included. Both platforms fill the list they already have from it. |
| **Q5** | **Copies and moved works** (finding 4). | **It follows only while the package is where it was when the cut was made.** In a copy, or a work since moved or renamed, the entry stays, as today. The safe mistake is a passage in both places, never in neither. ⚠️ On iPad and iPhone an app update may count as a move. *Alternative:* follow in moved works too, and accept that a copy can take the original's entry. |
| **Q6** | **Entries set aside before this Sprint.** | **Left as they are:** they do not say which cut made them. *Remove from the Trunk* takes one out. |
| **Q7** | **The Apple faults.** | **Exactly Linux's rules:** the entry moves when the undo has landed; a whole chapter takes its own title; only scenes with text are counted; Set Aside of the only scene or chapter says why not, and Send a Copy works; the keyboard goes to the manuscript when the command is chosen, if finding 10 proves real. |
| **Q8** | **Where this Sprint belongs.** | **[EP-070], as an extra Sprint before S3**, since [EP-065] is closed and [SP-305] raised all of it. *Alternative:* an Epic of its own, for one Sprint. |
| **Q9** | **Tests, and the Mac test of finding 11.** | Core tests for the mark and the cut list; `trunk_passages_smoke` extended; Apple tests in the shared code, run on macOS and the iOS simulator. **Fix finding 11's test here too**, by keeping the autosave out of it. Live passes on Linux, Mac, iPad and iPhone, on **copies** (I-0150). |

## Acceptance criteria

- [ ] **AC1** — [T-0947] a whole heading or list item cut, copied, deleted, put in a buffer or sent to the Trunk takes its mark, within a scene and across scenes; part of one does not; typing over it keeps the mark.
- [ ] **AC2** — [T-0947] pasted at the start of a paragraph it is a heading or list item again; pasted inside a line, no mark shows. One Undo restores the text exactly.
- [ ] **AC3** — [T-0948], [T-0949] set aside, close, reopen, Undo: the text returns and the entry leaves the Trunk; Redo reverses both. Within one scene, across scenes, and for a chapter.
- [ ] **AC4** — [T-0949] an undo in a copy, or in a moved work, never takes an entry out; nor does it touch a Send a Copy entry or a Mosaic's passage.
- [ ] **AC5** — [T-0949] on Apple, a refused undo or redo moves neither the text nor the entry ([I-0425]).
- [ ] **AC6** — [T-0950] on Apple, a whole chapter's cut leaves the next chapter its own title, one Undo restores both, and the card counts only scenes with text ([I-0429]).
- [ ] **AC7** — [T-0950] on Apple, the only scene or chapter: Send a Copy works, Set Aside says why not ([I-0426]); Undo straight after a Navigator command goes to the manuscript.
- [ ] **AC8** — ctest and every Linux smoke on `scrivi-vm`; the macOS and iOS suites, finding 11's test included; the live passes; CI green.

## Build order

1. Tests that show findings 6–10 on the Mac. 2. T-0950, whose core half is already in. 3. T-0947: the core rule, then Linux, then Apple. 4. T-0948, then T-0949 on both.
5. Every check, then the live passes.

## Live pass — outline (written in full when built)

On copies only, each step naming the window and the folder. **Linux:** steps for AC1–AC4. **Mac:** AC1–AC7. **iPad and iPhone:** AC1, AC3, AC6 and AC7.

## Out of scope

"Restore to the Manuscript" ([SP-298] Q8); quotations and any other Markdown block; repairing chapter titles that an earlier cut already changed; search in the Trunk (S3).

## Progress log

- 2026-12-23 — 🔵 Planned (user, 2026-12-23: *"Yes, plan it"*): findings 1–11, Q1–Q9, T-0947–T-0950 filed; I-0425, I-0426, I-0429 and I-0430 attached.

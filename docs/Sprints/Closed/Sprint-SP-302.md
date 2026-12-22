---
sprint: SP-302
epic: EP-065
status: Closed
platform: Apple + ScriviCore
created: 2026-12-21
---

# SP-302 — `[Apple]` [EP-065] S8: Begin a Story from a Mosaic, and its ceremony

**Status:** ✅ **CLOSED** 2026-12-22 (user, 2026-12-22: *"Close SP-302"*); CI at `42f8764e`: Scrivi Apple CI ✅ (run 51145030530); the core and Linux are unchanged since `7021b771`: Scrivi Linux App CI ✅ (run 51118450409), ScriviCore CI (run 51118450786) ✅ on both Ubuntu jobs and on macOS with sanitizers. ⚠️ Its plain macos-latest job never ran: GitHub cancelled it four times for want of a machine; closed without it by the user (✅ it passed later that day, run 51118450786 attempt 5). Live pass steps 1–11 ✅ on the Mac, iPad and iPhone (user, 2026-12-22: *"Live Pass Steps 1-11 all pass.  1 Finding"*); step 12 and finding 1 ✅ Verified (user, 2026-12-22: *"Step 12 is verified."*). Activated 2026-12-21 (user, 2026-12-21: *"Activate and implement"*) — created 2026-12-21 (user, 2026-12-21: *"Plan S8"*); Q1–Q12 ✅ ruled as recommended (user, 2026-12-21: *"As recommended"*) (Q3 = a tile of several scenes keeps its scenes and chapters, amending the Epic's Q14); amended: notes, outlines and tags carry into the new work (Q2, Q13, Q14) (user, 2026-12-21: *"Keep all three.  We might as well also figure something out for To Do's as well."*); To Dos (Q15) confirmed with the activation.

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · TR9 · AC-T22, AC-T23, AC-T24 ·
spec §6.7 (T09.5, T15) · Epic ruling Q14 (O-11).
**Tasks:** [T-0930] the new work from a Mosaic's order (core) · [T-0931] Begin a Story… and its sheet · [T-0932] the ceremony ·
[T-0933] where a scene came from · [T-0934] tags and To Dos on a Mosaic's tiles.

## Goal

The writer puts passages in order in a Mosaic, chooses **Begin a Story…**, and has a new work in the Keep: her passages as its
scenes, in that order, tied to the same World objects, each remembering where it came from, with the outlines, tags and To Dos she
gave them in the Mosaic. The Mosaic and every source stay as they
were, so the same Mosaic can begin another. The tiles come apart, and come together again as the new Folio.

## What reading the code found (2026-12-21, `main` at `4d4977da`)

1. **The import builds a work from parts.** `scrivi_import_manuscript` with `newProject` creates the project and pastes scenes and
   chapters into it, and refuses a folder already there. ⚠️ A failure half-way leaves the half-made package behind; AC-T24 needs it gone.
2. **The order may hold more than passages.** The core refuses only World objects, so notes and works can be in it (Q2).
3. **A tile may come from several scenes** (chapters set aside, SP-298): its text is those scenes joined by a blank line, with
   `# Title` where a chapter began, and its provenance lists each scene's span. The Epic's Q14 ("each tile one scene, a single
   chapter") was ruled before that existed (Q3).
4. **A scene has no place for its origin.** The scene's sidecar has a fixed set of fields and is rewritten on every save, so an origin
   must be a real, additive field of it (Q6).
5. **World links are edges in the source work,** scene to object, and need the World added to the new work first
   (`scrivi_add_world`). A World that cannot be reached refuses new edges. The app already keeps its access to each World it knows.
6. **New Project's sheet** has the title, author, form and location; its Create opens the manuscript, where the spec wants the Keep.
   `KeepModel.admit` places a Folio without opening the work.
7. **The Keep's animation is there to build on:** the Folio's construction by words and form, the Awakening (interruptible, none under
   Reduce Motion), and the destination change. A work seen for the first time simply appears: there is no birth yet.
8. **A scene already has all three places:** `outline`, `tags` and `todo` ({text, done}), shown in the Inspector's Outline, Tags and
   To Do cards. The import's scene seed fills outline and tags; To Dos need adding to it. A Mosaic's tiles have none of these yet.

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-21: *"As recommended"*)

| Q | Subject | Recommendation |
|---|---|---|
| **Q1** | **Where the command is.** | **Begin a Story…** by name in the Mosaic's bar, on every screen size; on iPhone it takes its own line when In Order is showing, and is also in More. Available when at least one passage or note is in the order; otherwise it is dimmed and its help says *Put passages or notes in the order first*. Nothing is ordered for the writer. |
| **Q2** | **What goes in.** | The passages in the order, as scenes; **amended:** and each note in the order, as an **empty scene** with the note as its outline (Q13). Works in the order are left out, and the sheet says so (*Not included: 1 work*). Unordered passages stay in the Mosaic. A passage in the order twice, as two tiles, goes in twice. |
| **Q3** | **Scenes and chapters (amends the Epic's Q14).** | One passage, one scene, all in one chapter, as ruled. ⚠️ **But** a tile taken from several scenes keeps them as separate scenes, and a chapter heading inside it opens a chapter with that title. Where the division cannot be told exactly, it stays one scene; no words are changed or lost. |
| **Q4** | **Which words.** | The words the tile shows. A following passage with a newer revision goes in as shown; the sheet says how many have one, so she can cancel and review them first. |
| **Q5** | **World links.** | Each World object tied to a passage's source scene is tied to its new scene by the same kind of relationship, and its World is added to the new work. No object is copied, no World changed. The Worlds of the Mosaic's World object tiles are added too, so those objects are at hand; ⛔ a connection drawn in the Mosaic never becomes a relationship. What cannot be reached is skipped, and the writer is told what. |
| **Q6** | **Where each scene came from.** | Kept in the scene's own record: work, title, event, scene and span, and the Mosaic and its state. The new work's History begins with *Begun from a Mosaic*. In the scene's Inspector, one read-only line: *From The Road · Chapter 3, 4 Dec 2026*, with **See It in the Spyglass**. |
| **Q7** | **The sheet.** | New Project's sheet, titled *Begin a Story*: the title filled in from the Mosaic's name, then author, form and location as now; above them, what will be made (*9 scenes, 4,210 words*) and what is left out. |
| **Q8** | **If it fails or is cancelled.** | Cancel changes nothing. On failure everything this command wrote is removed (never anything that was there before), the Mosaic stays open, and the reason is shown. The Folio is admitted only once the work is complete. |
| **Q9** | **The ceremony.** | As approved: threads dissolve, the tiles come apart and fade; the Keep comes into view; the ordered tiles reappear and gather at the new Folio's place, in order, keeping their relative sizes; they dissolve into its real artwork and construction; it settles. About 3 seconds. A click, tap or key ends it at the finished Keep. It starts only after the work is made. |
| **Q10** | **Reduce Motion, and after.** | Reduce Motion: straight to the Keep with the finished Folio, announced to VoiceOver. Either way the new Folio is in view and selected, and the manuscript is **not** opened (the spec): she opens it when she likes. |
| **Q11** | **Undo.** | Begin a Story is not an act in the Mosaic's History: nothing in the Mosaic changed. Removing the new work is the Keep's ordinary command. |
| **Q12** | **Tests, size and live pass.** | Core tests: order, repeats, several scenes, chapters, links, an unreachable World, provenance through save, split and move, and a failure at each step leaving nothing. Interop tests for the sheet's counts and for admission without opening. One Sprint of five tasks; measured with 100 passages. Live pass on the Mac, iPad and iPhone, on a **copy** of the Dumas history (I-0150). |
| **Q13** | **Notes and outlines.** ✅ (user, 2026-12-21: *"Keep all three.  We might as well also figure something out for To Do's as well."*) | A note connected to an ordered tile, and not itself in the order, goes into that scene's **outline**; several, one after another, top to bottom then left to right; connected to several tiles, into each. A note in the order is a scene planned and not yet written: empty, the note its outline. Any other note stays in the Mosaic, and the sheet says how many. For a tile of several scenes, its notes go to the first. ⛔ A note never becomes prose. |
| **Q14** | **Tags.** ✅ (same) | **Tags and To Dos…** on a passage's or note's menu, and by name on the selection's bar: tags as in the Inspector's Tags card, shown small on the tile. They become its scene's tags; for a tile of several scenes, all of them. The source scene's own tags are offered as suggestions, never added by themselves. |
| **Q15** | **To Dos.** ✅ (user, 2026-12-21: *"Activate and implement"*) | In the same panel, a checklist as in the Inspector's To Do card: add, tick, edit, remove, reorder. The tile shows how many are left (*2 to do*). They become its scene's To Dos, ticked ones still ticked; for a tile of several scenes, the first's. A connected note's tags and To Dos join the scene its outline goes to. To Dos on a tile that is not carried over stay in the Mosaic. Each change is one act, so Undo and Earlier States cover it. |

**Not in this Sprint:** beginning a story from unordered tiles or straight from search results; carrying relationships between World
objects (they are the World's own already); adding passages to a work that exists; Linux (its own Epic).

## Endpoints (additive, R1)

- `scrivi_mosaic_begin(appSupportRoot, mosaicID, optionsJSON {newProject:{projectRootPath, title, slug, identityID, personaID,
  displayName, form?}, sources:{projectID: projectRootPath…}, preview?})` → {projectRoot, projectID, chapterCount, sceneCount,
  words, planned (empty scenes from notes), leftOut:{notes, works}, links:{made, skipped:[…]}}. `preview` counts and writes nothing (Q7). All or nothing (Q8).
- `scrivi_mosaic_apply`: an op `annotate` {id, tags?, todo?:[{text, done}…]} on a passage or a note; the tile's `tags` and `todo`,
  omitted when empty (Q14, Q15).
- `scrivi.scene.v1`: an optional `origin` (Q6), absent in every scene written before; carried through each rewrite of the sidecar.

## Acceptance criteria

- [x] **AC1 — The new work (Q2–Q4, AC-T22).** The ordered passages, in order, as scenes; words exact; repeated to make another.
- [x] **AC2 — Nothing else changes (Q11, AC-T22).** The Mosaic, its History, every source and every World object are as before.
- [x] **AC3 — World links (Q5, AC-T22).** The same objects, tied to the new scenes, not copied; what was skipped is said.
- [x] **AC4 — Origins (Q6, AC-T22).** Each scene says where it came from and opens it in the Spyglass; kept through editing.
- [x] **AC5 — Failure and cancel (Q8, AC-T24).** No Folio, nothing left on disk, the Mosaic as it was, the reason shown.
- [x] **AC6 — The ceremony (Q9, AC-T23).** As approved, ending on the real Folio; interruptible at any moment.
- [x] **AC7 — Reduce Motion and accessible (Q1, Q10, AC-T23).** The finished Keep at once; the command, the sheet and the result spoken.
- [x] **AC8 — Tests and passes (Q12).** Core and interop tests pass; measured; the live pass on all three; CI green. One Mac job of ScriviCore CI passed only after the close (see Status).
- [x] **AC9 — Outlines, tags and To Dos (Q13–Q15).** Given in the Mosaic, undoable there, found on the right scenes; no note as prose.

## What was built (2026-12-21) — ✅ Verified 2026-12-22

- **T-0930:** `trunk/Begin` plans the work from the order (scenes, chapters, outlines, tags, To Dos); `scrivi_mosaic_begin` previews or
  makes it, all or nothing; `origin` on a scene, kept through every rewrite of its record. The new work opens at its first scene.
- **T-0934:** the act `annotate`; **Tags and To Dos…** (`TileNotes`) on the tile's menu and the selection's bar; the marks at a tile's foot.
- **T-0931:** **Begin a Story…** in the Mosaic's bar at every size; `NewProjectSheet(begin:)` with its counts; `AppEnvironment.beginStory`
  admits the work to the Keep and does not open it.
- **T-0933:** *Begun from* on the Inspector's Properties tab, with **See It in the Spyglass**.
- **T-0932:** `BeginCeremony`: the tiles part (0.8 s), gather on the Folio (1.6 s), dissolve (0.6 s); it starts once the work is made.
- **Measured** on a scratch clone of the Dumas history (1,175 scenes), Debug core: 12 passages 0.19 s; 16 scenes from three tiles 0.23 s;
  100 passages (43,729 words, 608 World links) 1.6 s. Every scene's words identical to the source's; the same objects tied (38, 37, 66).
- **Tests:** core 1,079 (7 new); the Trunk's 37 under sanitizers with Apple Clang on the Mac (⚠️ the Linux VM did not answer); Mac 500
  (2 new), run from a separate copy because Inkwyn was open; iOS 41; visionOS builds; `check-*.sh` clean; no warnings.
- **Looked at** as still pictures drawn on the Mac: the bar at three widths, a tile's marks, the panel, the sheet, the Inspector's line,
  frames of the gathering. ⚠️ Not seen: the ceremony in motion or over the real Keep, the screen for skipped links, an iPad or iPhone.

### Found and fixed before the live pass

1. A passage selected across scenes in the Spyglass has the work's own `* * *` between them, and became one scene with the marks in
   its prose. It now divides (`trunk/Begin.cpp`, with a test).
2. A tile's tags covered its words, and Begin a Story… was missing from the bar at the smallest Mac window's width.

### Where it differs from the plan, or needed a choice

1. When a World or a link could not be carried, a screen says which, before the ceremony.
2. A file name already in use is refused, even where the Mac's save panel offered to replace it.
3. A click or tap ends the ceremony everywhere; a key only on the Mac.
4. With tags or To Dos on it, a following tile shows its link symbol without the word *Following*.
5. When the first passage has no scene title, the new work's first scene is called *Opening Scene*, as in any new work.

## Live pass — on a COPY of the Dumas history (I-0150), Mac, iPad, iPhone

1. ✅ Open a Mosaic made before this Sprint: nothing in it has changed. With nothing in the order, **Begin a Story…** is dimmed.
2. ✅ Select a passage, **Tags and To Dos…**: add two tags and three To Dos, tick one, reorder them. The tile shows the tags and *2 to do*,
   its words uncovered. Undo and Redo step through each change.
3. ✅ Add a note and connect it to a passage; add another note and put it in the order. Put in the order as well: two passages, and a tile set
   aside or copied from several scenes across a chapter.
4. ✅ **Begin a Story…** (iPhone: with In Order showing, and in More). The title is the Mosaic's name; the counts are right; what is left out
   is said. **Cancel**: nothing has changed.
5. ✅ Begin it. The tiles come apart, the Keep comes into view, they gather in order and become the new Folio, in view and selected. The
   manuscript does not open.
6. ✅ Open the new work: the scenes in order, the large tile's scenes and chapters kept, the ordered note an empty scene with its outline, the
   connected note in its passage's outline, tags and To Dos on the right scenes, the same characters and places tied.
7. ✅ In the Inspector's Properties: *Begun from*, the work, chapter and date. **See It in the Spyglass** opens the source there. Edit and
   split the scene: the line stays.
8. ✅ Back in the Mosaic, nothing has changed. Begin a second story from it, and click or tap during the ceremony: the finished Keep at once.
9. ✅ With Reduce Motion on, begin another: straight to the Keep, the Folio selected.
10. ✅ In the Spyglass, select across two scenes, add it to the Mosaic, put it in the order and begin: two scenes, no `* * *` in the words.
11. ✅ Begin with a file name already in use in that folder: it is refused, the reason shown, the Mosaic still open, nothing left behind.
12. ✅ **Finding 1.** With a Mosaic left open in the Trunk, open a manuscript, then its Spyglass; add a passage to that Mosaic, close the Spyglass and
    the manuscript, and go to the Trunk: the passage is there at once.

### Finding 1 — a passage added from the Spyglass did not show in the Mosaic left open (user, 2026-12-22, step 10)

✅ **Verified** (user, 2026-12-22: *"Step 12 is verified."*). `MosaicModel.add` saved the passage but dropped the Mosaic the core answered with, so the one already open kept its old
picture until it was opened again; nothing was lost. It now shows that answer when the Mosaic added to is the open one
(`Inkwyn/App/MosaicModel.swift`, `add`). Present since SP-300. Test: *SP-302 finding 1*. Mac 501, iOS 41 pass; visionOS builds;
no warnings.

## Build order

1. T-0930 — `origin` on a scene; `scrivi_mosaic_begin` with preview, links and clean failure; core tests.
2. T-0934 — `annotate`, the panel and the marks on tiles.
3. T-0931 — the command, the sheet, admission without opening.
4. T-0933 — the Inspector's line and See It in the Spyglass.
5. T-0932 — the ceremony, on the finished path; then the live pass.

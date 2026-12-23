---
sprint: SP-305
epic: EP-070
status: Planning
platform: Linux
created: 2026-12-23
---

# SP-305 — `[Linux]` [EP-070] S2: passages, scenes and chapters to the Trunk

**Status:** 🔵 **PLANNING** 2026-12-23 (user, 2026-12-23: *"Once SP-304 is closed, plan S2"*) — Q1–Q8 ✅ ruled as recommended (user, 2026-12-23: *"As recommended"*); ready to activate.
**Epic:** [EP-070] → [`../Epics/Epic-EP-070.md`](../Epics/Epic-EP-070.md) — S2 of eight. Closes **LT2**.
**Carries:** [T-0943] a selection to the Trunk · [T-0944] the entry follows Undo and Redo · [T-0945] whole scenes and chapters from the Navigator · [T-0946] the manuscript's right-click menu.
**Reference:** the finished Mac (`Inkwyn/Views/ManuscriptStructure.swift:935–1069`), with [SP-296] Q8's and [SP-298]'s rulings.
**Size:** M — no core change; no new surface. The Trunk already draws and names what this makes ([SP-304]).

## Goal

While writing, the writer can put a passage, a scene, several scenes or a chapter in the Trunk: **Set Aside to the Trunk** takes it out of
the manuscript, **Send a Copy to the Trunk** leaves it there. One Undo brings back what was set aside, and its entry leaves the Trunk.

**Not yet:** finding it again by search (S3), reading it in the Spyglass (S4), Mosaics (S5).

## What reading the code found (2026-12-23, `main` at `f8f94b7a`)

1. **The core and the binding are done.** `trunkAdmit`, `trunkRemove` and `trunkRestore` are on `ScriviBridge` ([T-0939]). Nothing in the
   manuscript calls them yet.
2. **The cut exists, for one scene and for many.** Inside a scene, `ManuscriptEditor::cutSelection` (`:1209`) is its own undo step; across scenes,
   `EditorShell::cutAcrossScenes` (`:2882`) is one structural step. It needs a fourth way of keeping, *Trunk*. ⚠️ `cutRange` (`:2864`) passes no
   *failed* handler on, and an admitted entry has to be taken back when its cut fails.
3. **The text to keep exists.** `selectionRun` and `crossSceneCopy` (`:1320`, `:959`) give the scenes, the balanced pieces, and the chapters'
   titles. The Trunk's text adds `# Title` before a piece that opens its chapter ([SP-298] Q3).
4. **The history gives the event.** `ScriviBridge::historyGetTree(root, 1)` returns `currentNodeID`, once pending typing is flushed.
5. **⚠️ On Linux the entry must follow a structural undo when it lands, not when it is asked for.** `applyStructuralInverse` (`:3299`) can be refused and
   step the history back. The Mac moves the entry first (`ManuscriptStructure.swift:159`), so by reading, a refused undo there would leave the entry
   out of the Trunk while the passage is still cut.
6. **⚠️ The manuscript's right-click menu on Linux is Qt's own.** `ManuscriptEditor` has no menu of its own, so by reading, its *Cut* and *Delete* skip
   the guard that Ctrl+X goes through (`cutSelection`): over a scene break they would remove the break as text. Not reproduced yet.
7. **⚠️ The Mac refuses *Send a Copy* of a manuscript's only scene or only chapter** from the Navigator (`:1065`), with the rule meant for Set Aside. A
   copy removes nothing.
8. **The Navigator's menu** (`onNavigatorContextMenu`, `:1084`) has Rename and Delete on a scene or chapter row. Delete there cannot be undone; Set
   Aside can.

## Questions — ✅ ruled as recommended (user, 2026-12-23: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What goes, and as what.** | **As the Mac:** any selection, or whole scenes and chapters, each as **one** entry with where it came from. The entry is saved first; then the cut is made, and the entry is taken back if the text has changed meanwhile or the cut fails. |
| **Q2** | **Where the commands are.** | **Set Aside to the Trunk** and **Send a Copy to the Trunk**, with those full names everywhere: the **Edit** menu, the manuscript's **right-click** menu (Q3), and a scene's or chapter's menu in the **Navigator**. No keyboard shortcut, as on the Mac. |
| **Q3** | **The right-click menu** (finding 6). | **Give the manuscript its own:** Cut, Copy, Paste and Select All through the same guarded commands as the Edit menu, then the two for the Trunk. Finding 6 is reproduced first, and filed as an Issue if it is real. |
| **Q4** | **Undo and Redo.** | One Undo returns the text and takes the entry out; Redo does the reverse. **The entry moves when the undo has landed** (finding 5). As on the Mac, this holds until the project is closed: afterwards, undoing the cut leaves the entry. Send a Copy is not an undo step; *Remove from the Trunk* takes a copy out. |
| **Q5** | **The only scene or chapter** (finding 7). | **Set Aside** is refused with a message, as Linux's Delete Scene is. **Send a Copy works.** |
| **Q6** | **The two Mac faults** (findings 5 and 7). | **File them as Issues now** ([I-0425], [I-0426]) **and fix them on the Mac after this Sprint**, so S2 stays Linux only. *Alternative:* fix them here, with a Mac, iPad and iPhone pass added. |
| **Q7** | **Saying that a copy was sent.** | **Nothing is shown, as on the Mac.** *Alternative:* a short notice, since the Trunk is never up beside a project; it would be for the Mac too. |
| **Q8** | **Tests and the live pass.** | `trunk_passages_smoke`, in CI: one scene, across scenes and chapters, whole rows, the only scene, a failed cut, Undo and Redo, a refused undo, and closing the project while an entry is being saved. The live pass on `scrivi-vm`, on a **copy** of the Dumas history (I-0150); each step says where to click and which folder. |

## Acceptance criteria

- [ ] **AC1** — [T-0943] a selection within a scene, across scenes, and across chapters each make one entry, its text and place as the Mac's.
- [ ] **AC2** — [T-0943] Set Aside removes exactly what was kept; Send a Copy changes nothing in the manuscript.
- [ ] **AC3** — [T-0943] a cut that fails, or text that moved, leaves the manuscript whole and no entry behind.
- [ ] **AC4** — [T-0944] one Undo restores scenes, chapters, titles and sidecars and removes the entry; Redo reverses it; a refused undo changes neither.
- [ ] **AC5** — [T-0945] both commands on scene and chapter rows, a chapter taking all its scenes even while the Navigator is filtered; Q5's rule.
- [ ] **AC6** — [T-0946] nothing in the right-click menu can break a scene or chapter boundary; it opens from the keyboard.
- [ ] **AC7** — the smoke in CI; every Linux smoke and ctest green on `scrivi-vm`; the live pass; CI green.

## Build order

1. Reproduce finding 6. 2. T-0943, one scene and then across. 3. T-0944. 4. T-0945. 5. T-0946. 6. Every Linux smoke, then the live pass.

## Progress log

- 2026-12-23 — 🔵 Planned (user, 2026-12-23: *"Once SP-304 is closed, plan S2"*): findings 1–8, Q1–Q8, T-0943–T-0946 filed.
- 2026-12-23 — ✅ Q1–Q8 ruled as recommended (user, 2026-12-23: *"As recommended"*). I-0425 and I-0426 filed (Q6); finding 6 is filed once reproduced (Q3).

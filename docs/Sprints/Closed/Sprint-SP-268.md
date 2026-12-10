---
sprint: SP-268
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-06
---

# SP-268 — `[Cross]` [EP-064] S2: the Arcade surface — arches, Collections, drag, Organize…, Find…, Undo

**Status:** ✅ **CLOSED** 2026-12-07 (user, 2026-12-07: *"Verify and close"*) — T-0801–T-0804 ✅ Verified; ctest 980/980 (16 `[arcade]` cases), Mac interop 432/432, iOS 41/41; D1–D3 accepted and the live pass steps 1–15 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ visionOS fails on pre-existing errors outside the Arcade, Linux not built and CI not checked, nothing committed at the close. Was 🟡 **ACTIVE** 2026-12-06 (user, 2026-12-06: *"Implement SP-268"*). Planned 2026-12-06 (*"Plan S2"*); Q1–Q14 ruled as recommended (*"As recommended"*).
**Epic:** [EP-064] → [`../Epics/Epic-EP-064.md`](../../Epics/Closed/Epic-EP-064.md) — S2 of eight (Epic Q1): **A3** (arches), **A4** (Collections,
the surface side) and **A6** (Organize… and Find…); Add a Work…'s sheet and a work's Get Info… make S1's core reachable (A2).
**Carries:** [T-0801] the Arcade's arrangement in the core · [T-0802] the Arcade drawn: arches, covers, Add a Work…, Get Info… ·
[T-0803] arranging: drag Move / Copy / Cancel, convergence, New Collection…, Undo · [T-0804] Organize…, Find…, Settings ▸ Arcade.
**Authority:** Revision 0.4 — Design Architecture §5.1–5.2 (*"Arches belong to the scrolling Group/Folio layer, not the Ground"*;
*"Drag between arches offers Move / Copy / Cancel"*), Interaction §4, AC-A01, AC-A03, AC-A04, AC-A06, AC-A07, TU-20; the study
`studies/source/arcade_celestial_illumination_study.js` (the arch's form). Epic I-Q4 (Collection ops with inverses, one drag one
Undo), I-Q5 (`arcade.json` holds the arrangement only), I-Q6 (the carousel is S3), I-Q14 (a plain Ground until S8); Epic Q2
(iPad and iPhone), Q4 (the Weave seeded by the shown works). R1, R3, R4.
**Size:** L — a device-local store with ops and inverses, three endpoints, a new destination surface, four sheets, an undo stack.

## What reading the code found (2026-12-06, `main` + SP-267, uncommitted)

1. **S1 left the core complete and the Arcade empty.** The ten `scrivi_arcade_*` endpoints and their bindings exist
   (`scrivi.h:886–895`); the Arcade is still a skeleton (`KeepView.swift:9`) and `Destination.isBuilt` is the Keep and the Hall only
   (`KeepModel.swift:31`), so the swipe and the menu skip it. Nothing in the app calls an `arcade*` binding outside the interop tests.
2. **The Hall is the pattern, almost exactly.** `hall.json` (`ScriviCore/src/hall/HallStore.hpp`) is a device-local arrangement
   changed only by ops that return their inverses, normalized against what exists (a gone ID forgotten, a new one at the front), with
   `scrivi_hall_get` / `_apply` / `_find`. `HallModel` keeps its **own** `UndoManager` (SP-264 Q11) and the destination menu shows the
   Hall's commands only while the Hall is shown (`KeepView.swift:85`).
3. **But an Arcade drag can change both stores.** Moving a work from a Collection to empty space changes the Collection (World,
   History) **and** the arrangement (device-local, a new single arch). The Hall never had this: its Groups lived in `hall.json`. One
   drag must still be one Undo (I-Q4).
4. **A single work is not a Collection.** Design Architecture §5.2: *"Default standalone work has an individual arch. Writer may
   group works in named Collections."* So an arch is either a Collection (World object, named) or one work standing alone (presentation
   only). A work can stand alone **and** be in Collections (Copy), and a work in no Collection must still be shown somewhere.
5. **The arch has a drawn form.** The Arcade study draws a stone arch: two piers on plinths, a round head with a keystone, the covers
   inside, the name on the baseline, three to a row, scrolling vertically over a fixed sky. It is a portable reconstruction, not a
   specification, but it settles the shape.
6. **The Hall's search folding is reusable.** `hallFind` matches every word, case- and accent-folded (`HallStore.hpp:77`); the Arcade
   searches different fields (title, contributors, Collection names) with the same rule.
7. **There is no "last accessed" yet.** Reading state is S5 (I-Q9); S1 stored `addedAt` and the original's size.
8. **No app UI opens a World in Worldbuilder by itself.** Worlds are reached through a project's Worlds list (`WorldsView.swift`); the
   Bibliography World is not reachable from the Hall either. I-Q1's *"Worldbuilder reaches it from the Arcade's menu"* has no
   path to reuse.

## Questions — ✅ Q1–Q14 as recommended (user, 2026-12-06: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | **One**, four Tasks, as the Hall's S4 was. The store (T-0801) comes first; the surface, arranging, and Organize/Find build on it. If the live pass finds the surface needs rework, Organize/Find/Settings (T-0804) can move to a follow-on Sprint without touching the rest. |
| **Q2** | **What an arch is** (finding 4). | **A Collection, or one work standing alone.** Every Collection has exactly one arch. A work in **no** Collection always has its own arch (it is never hidden); a work in Collections has its own arch only if the writer put one there (Copy). A work has at most one standalone arch. An empty Collection keeps its arch, showing its name and *Empty*, until Delete Collection. |
| **Q3** | **Where the arrangement lives.** | **`<appSupport>/arcade.json`** (schema `scrivi.arcade.v1`), device-local, as `hall.json` (I-Q5): the order of the arches, which works stand alone, the spacing. Collections and their member order stay in the World (S1). Normalized on read: a removed work's or deleted Collection's arch is forgotten; a work left in no Collection and no arch gets its own arch where its last Collection stood; a new work or Collection gets an arch at the **front**. A file from a later schema is refused, a damaged one reported, never overwritten silently (the Hall's rules). |
| **Q4** | **One drag, one Undo, across two stores** (finding 3). | **One core call does both.** `scrivi_arcade_arrange(appSupportRoot, op)` takes the arrangement's ops **and** S1's Collection ops (as `{op:"collection", collectionOp:{…}}`) in one `batch`, checks them all, then writes; it returns one inverse that undoes both. The Collection's History is written as S1 does. The app's stack holds that inverse. Linux will call the same thing (R1, R4). |
| **Q5** | **The arrangement's ops.** | `place {arch, index}` (reorder arches), `standAlone {work, index?}` (give a work its own arch), `unstand {work}` (remove its own arch, refused if it would leave the work in no arch), `organize {key, ascending}`, `setSpacing {spacing}`, `restore {state}`, `collection {collectionOp}`, `batch {ops}` (all or nothing). An arch is named `{collection:ID}` or `{work:ID}`. Each returns its inverse; a refused op changes nothing. `scrivi_arcade_arrangement(appSupportRoot)` returns the arches resolved: each Collection's name, description and members, each standalone work's ID. |
| **Q6** | **The arch drawn** (finding 5). | The study's form, as a SwiftUI `Shape`: two piers on plinths, a round head with a keystone, a shared baseline in each row, the name on the baseline. **Width follows the members**: one cover's width plus margins for a single work, wider for more, up to a maximum (TU-20), past which covers overlap, as the Hall's Groups do. The carousel is S3 (I-Q6). A plain stone tone that reads in light and dark; its lighting comes with the sky (S8). Rows wrap to the width (one arch per row on iPhone, Epic Q2), scrolling vertically over a fixed Ground and Weave (AC-A01). |
| **Q7** | **The drags** (Interaction §4). | **Within an arch:** reorders the Collection's members (a Collection op; no prompt). **To another arch:** a small menu at the drop, **Move / Copy / Cancel** (Move: leaves the source arch — `move` between Collections, or `add` plus `unstand` from a standalone arch; Copy: `add` or `copy`, the source unchanged). **Onto empty space** (between or after arches): a new standalone arch there — from a Collection, Move / Copy / Cancel again (Move also removes the membership). **An arch by its name plate:** reorders the arches. **A standalone work onto another standalone work:** a sheet asks for the new Collection's name (the target's title by default); OK makes a Collection of the two in the target's place, Cancel changes nothing. A cancelled drag or prompt changes nothing (Interaction §7). iPad and iPhone: lift with a long press and move; a long press without moving shows the menu. |
| **Q8** | **New Collection….** | From the menu: a sheet for its name and description. It is made from the **selected** works (⌘-click / ⇧-click on the Mac; Select on iPad and iPhone): a selected work standing alone moves in (its arch goes); a work selected inside another Collection is copied (that membership stays). With no selection, an empty Collection. Its arch goes where the first selected work's was, else at the front. One Undo. |
| **Q9** | **Commands for every gesture** (H14, A15). | A work's context menu (and the destination menu, for the selected work): **Get Info…**, **Move to Collection ▸** and **Copy to Collection ▸** (each Collection, and *New Collection…*), **Stand Alone** (its own arch), **Remove from Collection** (inside one), **Move Earlier / Later** (inside one), **Remove from the Arcade**. A Collection's: **Rename…**, **Describe…**, **Move Earlier / Later** (the arch), **Delete Collection** (its works stay; any left in no arch get one). Each is a VoiceOver action too. *Read*, *Resume* and *Restart* come with the Reader (S5). |
| **Q10** | **Add a Work… and the invitation.** | The invitation **Add a Story** and the menu's **Add a Work…** open a file picker (EPUB, PDF, .docx, Markdown, text, Scrivener, or any file). For a PDF the app reads its facts and first page first (`ArcadePDF`). Then a sheet shows what S1's preview found: the cover, title, contributors, publisher, date, language, identifiers, and plainly *"Already in the Arcade"* or *"Protected — Inkwyn can keep it but not open it"*. **Add** admits it (a duplicate asks first); it appears in its own arch at the front, selected. Several files at once: one sheet each, in turn. Admitting is not undoable here (S1: removal is its own undoable action). |
| **Q11** | **Get Info….** | A sheet with every field S1 keeps editable (title, subtitle, contributors with roles, publisher, published date, edition statement, language, identifiers, subjects, source URL, acquired date, notes — S1's twelve), unknown ones blank, never invented (AC-A07); **Change Cover…** (an image, *Generate Another*, or back to the book's own); and a read-only **History** list (when, what changed). Saving writes one `update`; it is not on the Arcade's undo stack (its History is the record), as the Keep's metadata edits. |
| **Q12** | **Remove from the Arcade** and **Delete Collection.** | No confirmation; each is **one Undo** (S1's `remove` / `restore` keep everything, and a deleted Collection's inverse restores it). The removed work's arch and memberships go at once, with a short notice *"Removed. Undo"*. |
| **Q13** | **Organize… and Find…** (A6). | **Organize…**: the arches ordered by **Manual** (as arranged, the default), **Title**, **Author**, **Date Added**, or **Size**, ascending or descending; **Spacing** compact / balanced / spacious. A Collection sorts by its **name** for Title, and by its first member otherwise. Member order inside Collections is untouched. One Undo; computed in the core. *Last Accessed* is added when reading state exists (S5; finding 7). **Find…** (⌘F): a field above the arches; every word must match the **title, subtitle, contributors, or a Collection's name**, folded as the Hall's (finding 6); non-matches recede (faded), nothing moves; Return / ⌘G and ⇧⌘G step through matches, scrolling to each; a work matching inside a Collection is shown there. Escape clears it. Never saved. Matching in the core (`scrivi_arcade_find`). |
| **Q14** | **Settings ▸ Arcade, the Weave, and the Undo stack.** | A new **Arcade** section with **Weave** (Activity, Density, Responsiveness — the Hall's three, their own keys) and **Arches** (Spacing, the same value as Organize's). The Arcade's Weave is seeded by the shown works' IDs (Epic Q4) over a plain Ground (I-Q14), and responds to selection and drag as the Hall's. **Its own Undo stack**, never the Keep's or the Hall's (SP-264 Q11). The Arcade becomes a built destination (finding 1). **Opening the Arcade World in Worldbuilder** (finding 8) is **not** in this Sprint: no path exists to reuse; file it as a Task for when Worldbuilder can open an app-level World (the Bibliography World needs the same). |

## Acceptance criteria

- **AC1** — `arcade.json` and `scrivi_arcade_arrangement` / `scrivi_arcade_arrange`: the ops of Q5, each with its inverse, a refused one
  changing nothing; Collection ops inside a batch undone with it; normalization as Q2–Q3 (a work never hidden, new ones at the front,
  gone ones forgotten); a later schema refused, a damaged file reported (T-0801; Q2–Q5).
- **AC2** — `scrivi_arcade_find`, as Q13 (T-0801).
- **AC3** — The Arcade is a built destination: arches as Q6, single works and Collections, rows wrapping to the width, scrolling over
  a fixed Ground and Weave; Add a Story / Add a Work… as Q10; Get Info… as Q11 (T-0802; AC-A01, AC-A07).
- **AC4** — Drag as Q7 and New Collection… as Q8: correct memberships and History, nothing silently copied or removed, a cancelled drag
  or prompt changes nothing; each command of Q9 with a VoiceOver action; Remove and Delete as Q12; one gesture, one Undo, on the
  Arcade's own stack (T-0803; AC-A03, AC-A04).
- **AC5** — Organize… and Find… as Q13; Settings ▸ Arcade as Q14 (T-0804; AC-A04, AC-A06).
- **AC6** — The arrangement survives quitting; another device's Arcade is unaffected; Collections are the same everywhere the World is.
- **AC7** — Reduce Motion shows final states; nothing drawn while hidden; core tests for every op, its inverse and its refusals,
  Organize's keys and Find's matching; interop tests for the bindings; the live pass on the Mac, iPad and iPhone; CI green (A15).

## Not in this Sprint

The radial carousel (S3); Export / Import Collection… (S4); the Reader, reading state, *Last Accessed*, Read / Resume / Restart (S5);
marks (S6); the sky and its lighting on the arches (S7, S8); sorting a Collection's members by a key (manual order only, by drag);
opening the Arcade World in Worldbuilder (Q14; filed as [T-0805]); the Linux Arcade (R4).

## Build order

1. [T-0801] the arrangement in the core: `ArcadeArrangement.{hpp,cpp}` beside `ArcadeCollections`, the three endpoints, core tests.
2. [T-0802] the bindings, `ArcadeModel`, the surface (arches, covers, Weave), Add a Work…, Get Info…; the Arcade becomes built.
3. [T-0803] drag, the prompts, New Collection…, the context menus, Remove and Delete, the undo stack.
4. [T-0804] Organize…, Find…, Settings ▸ Arcade. Then the live pass.

## Progress

- 2026-12-06 — Planned (user, 2026-12-06: *"Plan S2"*). IDs from `next-id.py`: SP-268, T-0801–T-0804.
- 2026-12-06 — ✅ Q1–Q14 ruled as recommended (user, 2026-12-06: *"As recommended"*).
- 2026-12-06 — 🟡 Activated and built (user, 2026-12-06: *"Implement SP-268"*). ctest **980/980** (16 `[arcade]` cases, 1026
  assertions); Mac interop **432/432** (new: `archesRoundTrip`); iOS **41/41**. ⚠️ visionOS does not build — pre-existing errors in
  `ManuscriptUITextView.swift`, `ManuscriptStructure.swift`, `EditorView.swift`, none in an Arcade file. ⚠️ Linux not built, CI not run.
  ⚠️ Seen once under `ctest -j8`: `Bibliography: a readable work is admitted` failed — it asserts no `inkwyn-scratch-` folder in the
  shared temp folder, which a parallel test can be holding; passes alone. Pre-existing, unchanged.
- Shared with the Hall rather than copied: the Weave layer (`WeaveSource`, `DestinationWeaveLayer` in `HallTree.swift`) and the undo
  responder (`DestinationUndoResponder` in `HallView.swift`). The Hall's behaviour is meant to be unchanged — the live pass should glance at it.

- 2026-12-07 — ✅ D1–D3 accepted; the live pass needs no change, and steps 1–15 pass on the Mac, iPad and iPhone (user, 2026-12-07: *"Accept all three.  If no changes to the Live pass I'll also declare that the Live Pass passes for steps 1-15 on Mac iPad and iPhone."*). T-0801–T-0804 → `Task-unverified.md`.

- 2026-12-07 — ✅ Closed (user, 2026-12-07: *"Verify and close"*): T-0801–T-0804 ✅ Verified.

## Deviations — ✅ D1–D3 accepted (user, 2026-12-07: *"Accept all three.  If no changes to the Live pass I'll also declare that the Live Pass passes for steps 1-15 on Mac iPad and iPhone."*)

| # | Ruled | Built | Why |
|---|---|---|---|
| **D1** | Q5: an arch named `{collection:ID}` or `{work:ID}`; `restore {state}`. | An arch is the **bare ID** (`collection_…` or `collected_…` — the prefix says which); `restore {arches, spacing}`. | IDs already carry their kind; one string per arch keeps `arcade.json` and the ops flat. |
| **D2** | Q4: one call checks every op, then writes. | It checks every op first, then writes **two files**: the Collections (World, History), then `arcade.json`. A failed second write leaves the Collections changed and the arches as they were, which the next read normalizes (nothing hidden). `shortcut:` comment in `scrivi_c_api.cpp`. | No cross-file transaction exists in the core; the window is one small write. |
| **D3** | Q13: Organize… is one Undo. | The **order** is one Undo; a **spacing** change (Organize… or Settings) is not on the undo stack. | Spacing is a view preference, as Settings values are elsewhere. |

## Live pass (Mac, then iPad and iPhone) — ✅ steps 1–15 pass on all three (2026-12-07)

1. The swipe and the destination menu reach the Arcade between the Hall and the Trunk; an empty Arcade invites *Add a Story*.
2. Add a Work…: a Markdown file, a PDF (its first page as the cover), a protected PDF (flagged); the sheet shows what was found, nothing
   invented; the work appears in its own arch at the front, selected. Adding the same file again asks first.
3. Several files at once: one sheet each, in turn.
4. Get Info…: edit fields, Change Cover… (image, Generate Another, back to the book's own); History lists the changes.
5. Drag one standalone work onto another: the name sheet (the target's title by default); OK makes one arch; Cancel changes nothing. ⌘Z undoes it in one step.
6. Drag a work between Collections: Move / Copy / Cancel each does what it says; inside an arch, a drag reorders.
7. Drag a work from a Collection to empty space: Move / Copy / Cancel; Move removes the membership.
8. Drag an arch by its name plate: the arches reorder.
9. New Collection… with ⌘/⇧-click selections (Select Works on iPad and iPhone): standalone works move in, works in another Collection are copied.
10. Context menus and VoiceOver actions: Move to / Copy to Collection ▸, Stand Alone, Remove from Collection, Move Earlier / Later, Rename…, Describe…, Delete Collection.
11. Remove from the Arcade and Delete Collection: no question, the *Undo* notice, one Undo puts it back.
12. Organize…: each key both ways, a Collection by its name for Title; Spacing changes the gaps; ⌘Z restores the order.
13. Find… (⌘F): non-matches recede, nothing moves; ⌘G / ⇧⌘G step and scroll; a match inside a Collection; Escape clears.
14. Settings ▸ Arcade: Weave (Activity, Density, Responsiveness), Spacing, Restore Arcade Defaults. Reduce Motion: no animation.
15. Quit and reopen: the arrangement is kept. The Hall still drags, undoes and breathes as before.

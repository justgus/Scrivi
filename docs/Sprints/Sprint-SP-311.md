---
sprint: SP-311
epic: EP-070
status: Planning
platform: Linux
created: 2026-12-25
---

# SP-311 — `[Linux]` [EP-070] S7: Begin a Story from a Mosaic, its ceremony, and where a scene came from

**Status:** 🔵 **PLANNING** 2026-12-25 (user, 2026-12-25: *"Plan S7"*) — Q1–Q9 to rule.
**Epic:** [EP-070] → [`../Epics/Epic-EP-070.md`](../Epics/Epic-EP-070.md) — S7 of eight. Finishes **LT9**.
**Carries:** [T-0968] Begin a Story… and its dialog · [T-0969] the ceremony · [T-0970] where a scene came from.
**Reference:** the finished Mac ([SP-302]; `Inkwyn/Views/NewProjectSheet.swift`, `BeginCeremony.swift`, `ScenePropertiesView.swift`), with its rulings Q1–Q15.
**Size:** S–M — no core or Mac change planned; one dialog extended, one animation, one row in the Inspector.

## Goal

The writer puts passages in order in a Mosaic, chooses **Begin a Story…**, and has a new work in the Keep: her passages as its scenes, in that order, tied to the same characters and places, with the outlines, tags
and To Dos she gave them. Each scene remembers where it came from and can show it in the Spyglass. The Mosaic and every source stay as they were. The tiles come apart, and gather again as the new Folio.

**Not yet:** the words carved in the Ground, and the fade from one tab's Ground to another's (S8). Until then **Begin a Story…** is an ordinary button, as **Build a Mosaic** is.

## What reading the code found (2026-12-25, `main` at `fffff023`; nothing built, run or measured)

1. **The core and the binding are done.** `mosaicBegin` is bound; `trunk_bridge_smoke` tests its preview, a new work, a taken path and an empty order. Nothing in the Linux app calls it. What goes in, what is left
   out, chapters, links and origins are all decided in the core, so Linux makes no choice of its own there.
2. **The dialog half exists.** The Keep's **Begin a Story…** (`BeginStoryDialog`) has the title, slug, author, form and location. It makes the work on the window's own thread and then opens it; this one must do neither.
3. **⚠️ Making the work can be slow.** For every source the core reads its whole history, its Worlds and each tied object, then writes the new work. It must share the one queue ([SP-307] Q4). The Mac took 1.6 s for 100
   passages on its own disk; over the share it is not measured, and reading Dumas's World objects alone took 17–25 s there ([SP-310]). (Q5)
4. **⚠️ A name already in use is found late:** the core reads every source before it looks. The dialog can look first and say so at once.
5. **⚠️ Quitting half-way could leave part of a work behind.** The core removes what it made when it fails, but not if Inkwyn ends meanwhile. (Q5)
6. **The ceremony has its places.** The Trunk and the Keep are pages of one window, and the Shelf's small animation already draws over both. The Keep cannot yet hold back a new Folio until it arrives; it can end its own
   opening animation at a key or a click. ⚠️ A moving Ground takes about 67 ms a frame on `scrivi-vm` ([I-0433]). (Q6)
7. **The Inspector already receives the origin** with the scene's notes and does not show it. [SP-308] left the Spyglass's opening from that line to this Sprint.
8. **The tags panel leaves one sentence out,** *They go with it when you Begin a Story.*, because it was not yet true on Linux. It is added here.

## Questions — for the user to rule

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint, or two?** | **One,** its three Tasks built in order. *Alternative:* the ceremony apart: beginning a story sooner, at the cost of a second live pass. |
| **Q2** | **Where the command is.** | An ordinary button **Begin a Story…** at the foot of the Mosaic, in the middle, where S8 will carve the words, as **Build a Mosaic** is at the foot of *The Trunk*'s tab; also in the destination menu. The chosen tiles' bar sits above it. Dimmed until a passage or a note is in the order, and it says so: *Put passages or notes in the order first*. |
| **Q3** | **What goes in.** | **As the Mac** ([SP-302] Q2–Q6, Q13–Q15), all from the core: each passage a scene; a note in the order an empty scene, the note its outline; a note connected to a passage in that scene's outline; tags and To Dos with their tile; the same characters and places, tied and never copied. Works in the order, and other notes, are left out and counted. The words are the ones the tile shows, a newer revision or not. |
| **Q4** | **The dialog** (findings 2, 4). | The Keep's dialog, its title filled in from the Mosaic's name; above it what will be made (*9 scenes in 2 chapters, 4,210 words*), what is left out, and how many passages have a newer revision not adopted. A name already in use is said before anything is read. **Cancel** changes nothing. When something could not be linked, a list says what, before the ceremony. |
| **Q5** | **While it is made** (findings 3, 5). | Off the window, through the one queue; the dialog says *Making the work…* and waits, and cannot be cancelled then, as on the Mac. Quitting waits for it to end, so nothing is left half made. **Measure first:** 100 passages of the Dumas copy, on the VM's disk and on the share. If it takes more than **30 s** on the share, I bring you the figures and a choice before going on. |
| **Q6** | **The ceremony** (finding 6). | **As the Mac:** the tiles come apart (0.8 s), the Keep comes into view and the ordered passages gather at the new Folio's place (1.6 s), and the real Folio takes theirs (0.6 s). It starts only once the work is made; a click or a key ends it at the finished Keep. Both Grounds stand still while it plays. With Reduce Motion, straight to the finished Keep. If a frame takes more than **50 ms** on the VM, I bring you the figures and a choice. |
| **Q7** | **Afterwards.** | The new Folio is in view and chosen, and the manuscript is **not** opened, as the Mac. ⚠️ The Keep's own **Begin a Story…** still opens it. Not an act in the Mosaic's Undo: nothing in the Mosaic changed. |
| **Q8** | **Where a scene came from** (finding 7). | In the Inspector's **Properties**: *Begun from*, then *From The Road · Chapter 3, 4 Dec 2026*, read-only, with **See It in the Spyglass**. The Spyglass opens in its own window beside the manuscript. If the source is not in the Keep or the Trunk, or cannot be reached, the line says so. |
| **Q9** | **Tests and the live pass.** | A new `trunk_begin_smoke`, in CI: the counts; what is left out; the new work in the Keep, not opened; scenes, outlines, tags, To Dos, links and origins; a name in use; a failure leaving nothing behind; a World out of reach said; the ceremony ended by a key, and Reduce Motion; the origin line and its Spyglass; the Mosaic, every source and every World unchanged. The live pass on `scrivi-vm`: mostly the small work from [SP-310]; Dumas on a **copy** (I-0150) for one large story. ⛔ Rename nothing in a work begun from Dumas: it is tied to the original's World too. |

## Acceptance criteria

- [ ] **AC1** — [T-0968] the command as Q2, by button and by menu; dimmed, with its reason, when nothing can be begun.
- [ ] **AC2** — [T-0968] the new work as Q3, in the Keep and not opened; the same Mosaic can begin another; the Mosaic, every source and every World as they were.
- [ ] **AC3** — [T-0968] the dialog as Q4; Cancel changes nothing; a failure says why, leaves the Mosaic open, and leaves no Folio and nothing on disk.
- [ ] **AC4** — [T-0968] made as Q5: the window answers, never two histories at once; quitting leaves nothing half made; Q5's figures recorded and its limit kept, or your choice built.
- [ ] **AC5** — [T-0969] the ceremony as Q6, ending on the real Folio; ended by a click or a key at any moment; Reduce Motion goes straight there; its frame times recorded.
- [ ] **AC6** — [T-0970] the origin as Q8, kept through editing and splitting the scene.
- [ ] **AC7** — every gesture a command by name; the counts, the result and the origin line read out by AT-SPI.
- [ ] **AC8** — the smoke in CI; every Linux smoke and ctest green on `scrivi-vm`; it compiles on Qt 6.4 before the first push; the live pass; CI green.

## Build order

1. Q5's measurement, with a small tool that asks the core alone. 2. T-0968. 3. T-0970. 4. T-0969, its frames measured first as a bare animation.
5. Pictures at two sizes, Light and Dark. 6. Every Linux smoke, repeated under load, then the live pass, its steps written against what was built, each naming its place.

## Progress log

- 2026-12-25 — 🔵 Planned (user, 2026-12-25: *"Plan S7"*): findings 1–8, Q1–Q9, T-0968–T-0970 filed. Nothing is built or measured yet.

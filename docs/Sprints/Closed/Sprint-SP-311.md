---
sprint: SP-311
epic: EP-070
status: Closed
platform: Linux
created: 2026-12-25
---

# SP-311 — `[Linux]` [EP-070] S7: Begin a Story from a Mosaic, its ceremony, and where a scene came from

**Status:** ✅ **CLOSED** 2026-12-27 (user, 2026-12-27: *"Try again.  Close without it if necessary."*); T-0968–T-0970 and [I-0448] ✅ Verified. ⚠️ Closed without ScriviCore CI's plain macOS job at `1229c242`: GitHub gave it no machine in three tries, so it ran no test. Its other three jobs (macOS sanitizers, both Ubuntu) ✅, Linux App CI ✅ at `1229c242`, Apple CI ✅ at `282a93dd`; 1,089 core tests ✅ on the Mac. Active 2026-12-27 (user, 2026-12-27: *"Activate and build"*). ✅ Q5 within its limit after a fix in the core. ✅ Live pass 18 of 18 on Linux (2026-12-27). ✅ R1–R7 on the Mac, iPad and iPhone (2026-12-27). Was 🔵 Planning 2026-12-25 (user, 2026-12-25: *"Plan S7"*) — Q1–Q9 ✅ ruled as recommended (user, 2026-12-27: *"Please rule all open Questions as recommended"*).
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md) — S7 of eight. Finishes **LT9**.
**Carries:** [T-0968] Begin a Story… and its dialog · [T-0969] the ceremony · [T-0970] where a scene came from.
**Reference:** the finished Mac ([SP-302]; `Inkwyn/Views/NewProjectSheet.swift`, `BeginCeremony.swift`, `ScenePropertiesView.swift`), with its rulings Q1–Q15.
**Size:** S–M — no core or Mac change planned (⚠️ one core function changed after Q5's measurement, for the Mac too); one dialog extended, one animation, one row in the Inspector.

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

## Questions — ✅ ruled as recommended (user, 2026-12-27: *"Please rule all open Questions as recommended"*)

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

- [x] **AC1** — [T-0968] the command as Q2, by button and by menu; dimmed, with its reason, when nothing can be begun.
- [x] **AC2** — [T-0968] the new work as Q3, in the Keep and not opened; the same Mosaic can begin another; the Mosaic, every source and every World as they were.
- [x] **AC3** — [T-0968] the dialog as Q4; Cancel changes nothing; a failure says why, leaves the Mosaic open, and leaves no Folio and nothing on disk.
- [x] **AC4** — [T-0968] made as Q5: the window answers, never two histories at once; quitting leaves nothing half made; Q5's figures recorded and its limit kept, or your choice built.
- [x] **AC5** — [T-0969] the ceremony as Q6, ending on the real Folio; ended by a click or a key at any moment; Reduce Motion goes straight there; its frame times recorded.
- [x] **AC6** — [T-0970] the origin as Q8, kept through editing and splitting the scene.
- [x] **AC7** — every gesture a command by name; the counts, the result and the origin line read out by AT-SPI.
- [x] **AC8** — the smoke in CI; every Linux smoke and ctest green on `scrivi-vm`; it compiles on Qt 6.4 before the first push; the live pass; CI green. ⚠️ Except ScriviCore CI's plain macOS job, which GitHub never ran (three tries); closed without it by the user.

## Build order

1. Q5's measurement, with a small tool that asks the core alone. 2. T-0968. 3. T-0970. 4. T-0969, its frames measured first as a bare animation.
5. Pictures at two sizes, Light and Dark. 6. Every Linux smoke, repeated under load, then the live pass, its steps written against what was built, each naming its place.

## Measured on `scrivi-vm` (2026-12-27)

⚠️ Q5's order (measure first) was not kept: the VM was off, so the share was measured after building.

**Q5 — a story from 100 passages of the Dumas copy** (1,180 scenes; 100 scenes and 590 links made, none lost), the core alone (`platforms/linux/tools/sp311_begin_cost_probe.cpp`):

| The source | The new work | Before | Now |
|---|---|---|---|
| on the share | on the VM's disk | 8.1–8.8 s | 10.4 s |
| on the share | **on the share** | ⚠️ 71 s | **14.4–15.1 s** |

✅ **Fixed in the core** (user, 2026-12-27: *"Fix it in the core"*): `scrivi_mosaic_begin` makes the work on this machine's disk (the core's own `Scratch`), then copies it where it goes; each World's relative path is written for the new place before the copy. The new folder is
made first, so a place that cannot be written is refused at once. The Mac gets it too. Before, it wrote the scenes and links one small file at a time over the share. On one's own disk it costs 1–2 s more.
⚠️ The figure given with the choice was 79–82 s: the probe also kept the app's own support folder on the share, which the app does not. Corrected; 71 s is the core of `4921bfac` measured the same way.
No writing in the Dumas copy changed; its two World bindings and its summary cache were written again, the bindings with the same content as in its other copies.

**Q6 — the longest frame of the ceremony**, 3 passages, offscreen: 29–31 ms at 1200×800, 33 ms at 1920×1200, 38 ms at 2560×1440; its drawing 4–13 ms. Within 50 ms. ⏳ Not measured on the VM's real screen; the log has a line for each ceremony
(*ceremony: … the longest … ms*).

## Live pass — Linux, on a COPY (I-0150)

**Setup.** On the Mac, commit and push. On `scrivi-vm`, quit Inkwyn, then pull and build `~/Dev/Scrivi`. Steps 1–14 use two small works, *Lamplight* (from [SP-310]'s live pass, with *Abelard* and its World
*Westmarch*) and a new one. ⛔ Rename nothing in a work begun from the Dumas copy: its World is the original's too. The Landing Page (the Keep, the Trunk) is never up beside a project: close the project's window to come back to it.

1. **A second small work, from the Keep.** In the Keep, choose **Begin a Story…**, title `Quill`. In its manuscript write `A lamp burned.`, wait a few seconds, close its window. In the Keep, on *Quill*'s Folio, **Set Aside…**; if *Lamplight*
   is not in the Trunk, do the same with it.
2. **The command, dimmed, in the Trunk.** In the Trunk press **Build a Mosaic**. At the foot of the new Mosaic, in the middle, is **Begin a Story…**, dimmed; rest the pointer on it: it says why. The Trunk's menu has it too, dimmed, with the reason.
3. **Passages, in the Trunk.** On *The Trunk*'s tab, right-click *Lamplight* ▸ **Look Back Through the Spyglass**; add two of its sentences to this Mosaic, one from a scene *Abelard* is in. From *Quill* add `A lamp burned.` In the Mosaic, put
   the three in the order, *Quill*'s first. **Begin a Story…** can now be pressed. Click a tile: its bar is above the button and covers nothing.
4. **Notes and tags, in the Mosaic.** Add a note `She opens the door.` and put it in the order. Add another, `Whose cat?`, and connect it to a passage. Add a third, `Later`, and leave it alone. Give a passage a tag and a To Do. At the end of
   the tags' panel for a tile it says *They go with it when you Begin a Story.*
5. **The dialog, from the Mosaic.** Press **Begin a Story…**. The title is the Mosaic's name. Above it: how many scenes, chapters and words; *1 scene planned from your notes, not yet written*; *Not included: 1 note not in the order or
   connected to it*. Press **Cancel**: nothing has changed, in the Mosaic or in the Keep.
6. **A name in use.** Press **Begin a Story…** again and change the file name to `quill` (in the folder where you made *Quill* in step 1). Press **Begin**: it says something with that name is already there, and the dialog stays.
7. **The ceremony.** Change the file name to `lantern-light` and press **Begin**. The tiles drift apart, the Keep comes into view, the passages gather into a page, and the new Folio takes its place. It takes about three seconds and does
   not stutter. The new Folio is in view and chosen; its manuscript is not open.
8. **The new work.** In the Keep, open it. *Quill*'s words are its first scene; the note's scene is empty, with the note in its outline; the connected note is in its scene's outline; the tag and the To Do are there; *Abelard* is in the
   Inspector's **Worldbuilding** tab for *Lamplight*'s scenes, on a **Characters** card you did not add. ⚠️ Failed 2026-12-27 ([I-0448]); again on a work begun after the fix.
9. **Where a scene came from, in the new work's window.** In the Inspector's **Properties** tab: *Begun from*, then *From Lamplight · …* and a date. Press **See It in the Spyglass**: it opens at those words. The empty scene has no such line.
10. **Kept.** Change that scene's words, then split it. The first part still says where it came from. Close the project's window.
11. **Its work away.** Quit Inkwyn. In the file manager, rename `Lamplight.inkwyn` (where you made it) to `Away.inkwyn`. Start Inkwyn, open the new work from the Keep, and in that scene's **Properties** press **See It in the Spyglass**: it says
    *Not available…*. Quit, rename the folder back, start.
12. **Again, and stopped.** In the Trunk, begin another from the same Mosaic, as `lantern-two`. During the ceremony press **Space**: the Keep is there at once, with the new Folio, and nothing opens. Once more as `lantern-three`: click instead.
13. **A World away.** Quit Inkwyn. Rename `Westmarch.inkwynworld` (in your home folder) to `Gone.inkwynworld`, start, and begin `lantern-four` from the Mosaic: before the ceremony a list says what could not be linked. Press **Done**. Quit, rename it back.
14. **Reduce Motion.** Turn on **Reduce Motion** in the Keep's settings and begin `lantern-five` from the Mosaic in the Trunk: the Keep is there at once, with the Folio. Turn it off again.
15. **Over the share, with the Dumas copy.** The copy is `/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name). In the Trunk's *The Lantern* (from [SP-309]), with Dumas
    passages in the order, **Begin a Story…**, in a folder on the VM's own disk. *Making the work…* shows for a while; the window is not frozen. The ceremony is as smooth as in step 7.
    Once more, with **Choose…** set to `/mnt/scrivi-net/projects`: with 100 passages it takes about 15 s. Open that work from the Keep: its characters are in the Inspector's **Worldbuilding** tab.
16. **By keyboard only, in the Trunk.** Tab to **Begin a Story…** and press **Space**; fill in the dialog and press **Return**. After the ceremony, **Return** on the Keep opens the new work.
17. **How it looks.** Light and Dark, and the Landing Page made narrow: nothing at the Mosaic's foot covers anything else, and nothing in the dialog is cut off.
18. **By ear, if Orca is on.** The dimmed button says why; the dialog's counts, the list of what could not be linked, and *Begun from* are read.

## Regression — Mac, iPad and iPhone

Two things this Sprint did reach them: the new work shows the characters it brought ([I-0448]), and the core makes it elsewhere and copies it into place (Q5). Small works only, no Dumas. Each step on all three. Build from `282a93dd` or later.

**Setup, once on each device.** In the Keep, open a small work with a scene that has a character on the Inspector's **Characters** card. Select a sentence in that scene and choose **Send a Copy to the Trunk** from the selection's menu. Do the same with a scene
that has no character. Close the work. In the Trunk, on the first card, **Add to Mosaic ▸ New Mosaic**, and add the second card to the same Mosaic. In the Mosaic, choose **Add to the Order** on each tile's menu.

- **R1. Begin.** In the Mosaic, **Begin a Story**; **Choose…** a folder on the device; **Begin**. The tiles come apart and gather as the new Folio in the Keep, chosen and not opened.
- **R2. Its characters.** In the Keep, open the new work and click in the first scene. The Inspector's **Worldbuilding** tab has a **Characters** card you did not add, with the character on it. The second scene has the card, with no one on it.
- **R3. The rest of the Inspector.** **Writing** has Tags, Outline and To Do. **Properties** says *Begun from*, and **See It in the Spyglass** opens there. In **Worlds**, the character's World is available.
- **R4. It lasts.** Remove the **Characters** card from the first scene, close the work and quit Inkwyn. Start it and open the work from the Keep: the words are all there, the card is still gone from the first scene and still on the second.
- **R5. Another place.** From the same Mosaic, begin a second story in a folder in **iCloud Drive**. It arrives and opens as in R1 and R2.
- **R6. A name in use.** Begin again with the first story's name and folder. It is refused and says why; the Mosaic is still open and the first story still opens.
- **R7. Nothing brought.** Take the first tile out of the order and begin a third story. Its **Worldbuilding** tab says *No cards yet*, as a new work's does.

## Progress log

- 2026-12-25 — 🔵 Planned (user, 2026-12-25: *"Plan S7"*): findings 1–8, Q1–Q9, T-0968–T-0970 filed. Nothing is built or measured yet.
- 2026-12-27 — ✅ Q1–Q9 ruled as recommended (user, 2026-12-27: *"Please rule all open Questions as recommended"*). Still 🔵 Planning.
- 2026-12-27 — 🟡 Activated (user, 2026-12-27: *"Activate and build"*).
- 2026-12-27 — T-0968–T-0970 → 🟠 Implemented - Not Verified. `scrivi-vm` was off, so all of this ran in a container on the Mac (Qt 6.4): it compiles; all 64 smoke steps of CI pass, eight at a time, the new
  `trunk_begin_smoke` among them (and 12 of 12 side by side); the core's tests 1094/1094; `scripts/check-*.sh` pass. No core or Apple code changed, so the Mac's and iOS's tests were not run. Pictures looked at in Light and Dark at two
  sizes: they found the dialog cutting off three of its four lines about what goes in (fixed, and now tested). The smoke found the new work not chosen when the ceremony was ended early (fixed).
  ⏳ On `scrivi-vm`: the two figures above and every smoke; then the live pass and CI.
- 2026-12-27 — On `scrivi-vm` (user: *"It's running"*): all 64 smoke steps of CI and 1094/1094 core tests pass on Qt 6.10.2; the ceremony's frames are within Q6's limit. ⏸️ **Q5 is over its limit when the new work is made on the share** (about 80 s);
  figures above, for the user's choice. `platforms/linux/deploy-to-rig.sh` fixed: this Mac's `tar` no longer found the files, and the build number it sent was the number of files.
- 2026-12-27 — ✅ **Q5: fixed in the core** (user, 2026-12-27: *"Fix it in the core"*): 71 s → 14–15 s on the share. Tests: the World path after the copy, nothing left in the temporary folder, a place that cannot be written. Core 1094/1094 on `scrivi-vm` and 1089/1089 on the Mac;
  all 64 Linux smokes again on `scrivi-vm`; 513 macOS tests. ⚠️ **The iOS tests did not run:** the app builds, but the simulator would not start (`SimAudioProcessorServices failed to create an audio route descriptor`, twice), a fault of this Mac and not of the change.
- 2026-12-27 — Live pass, step 8 (user, 2026-12-27: *"Abelard was not imported into the work.  I checked that he was attached to Night Fell Early and Rain came down the lane but was not added to thos scenes."*): he was linked, but the new work had no card to show him on. ✅ [I-0448] fixed on Linux: it starts with a card for each kind it brought. All 64 Linux smokes and 1094/1094 core tests on `scrivi-vm`; 1089/1089 core and 513 macOS tests on the Mac.
- 2026-12-27 — [I-0448] fixed on the Mac, iPad and iPhone too (user, 2026-12-27: *"Fix it there too."*): 513 macOS and 47 iOS tests pass (the simulator starts again, so the iOS tests this Sprint still owed have run, on the core's Q5 fix too).
- 2026-12-27 — ⏸️ Live pass, **conditional** (user, 2026-12-27: *"I notice that Folios added to a Mosaic are not added to the work from Begin a Story.  Is that something that will be added in a later Sprint?  If that is the case, then Steps 1-18 Pass."*). It is **not** in a later Sprint: [SP-302] Q2 and this Sprint's Q3 leave a work in the order out, and say so in the dialog, on every platform. The user's to rule; no step is marked passed until then.
- 2026-12-27 — **Ruled:** a Folio in the order becomes part of the begun work (user, 2026-12-27: *"If I can add a folio to a mosaic, and add it to the mosaic order, then it should become part of the newly begun work.  If there is some objection to that, then we should disallow Folios from being added to Mosaics."*). Filed as [T-0971] for a later Sprint (now [SP-312]), which meets the condition above: ✅ **live pass steps 1–18 pass.** ⏳ [I-0448] on the Mac, iPad and iPhone; CI; the user's approval to close.
- 2026-12-27 — Regression steps R1–R7 written for the Mac, iPad and iPhone (user, 2026-12-27: *"what are the Mac, iPad, and iPhone regression tests for SP-311."*).
- 2026-12-27 — ✅ Regression R1–R7 pass on the Mac, iPad and iPhone (user, 2026-12-27: *"R1-R7 pass on Mac, iPad and iPhone."*). ⏳ CI: the plain macOS job of ScriviCore CI at `1229c242` never got a machine; approval to close.
- 2026-12-27 — ⏳ **Not closed** (user, 2026-12-27: *"Close on green."*): the plain macOS job of ScriviCore CI was run again at `1229c242` and again got no machine from GitHub; it ran no test. The other three jobs are green.
- 2026-12-27 — ✅ **Closed** (user, 2026-12-27: *"Try again.  Close without it if necessary."*). ⚠️ Closed without ScriviCore CI's plain macOS job at `1229c242`: GitHub gave it no machine in three tries, so it ran no test. Its other three jobs (macOS sanitizers, both Ubuntu) ✅, Linux App CI ✅ at `1229c242`, Apple CI ✅ at `282a93dd`; 1,089 core tests ✅ on the Mac. T-0968–T-0970 and [I-0448] ✅ Verified.

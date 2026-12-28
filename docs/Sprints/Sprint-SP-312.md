---
sprint: SP-312
epic: EP-070
status: Planning
platform: Cross-platform
created: 2026-12-27
---

# SP-312 — `[Cross]` [EP-070] A Folio in a Mosaic's order becomes part of the work begun from it

**Status:** 🔵 **PLANNING** 2026-12-27 (user, 2026-12-27: *"Plan it next"*). Q1–Q10 ✅ ruled as recommended (user, 2026-12-27: *"Rule Q1-Q10 as recommended."*); not activated. An extra Sprint between S7 ([SP-311]) and S8, as [SP-306] was.
**Epic:** [EP-070] → [`../Epics/Epic-EP-070.md`](../Epics/Epic-EP-070.md). ⚠️ It also changes the Mac, iPad and iPhone, which the Epic otherwise leaves alone.
**Carries:** [T-0971] the core · [T-0972] the Linux app · [T-0973] the Mac, iPad and iPhone.
**Ruled:** (user, 2026-12-27: *"If I can add a folio to a mosaic, and add it to the mosaic order, then it should become part of the newly begun work.  If there is some objection to that, then we should disallow Folios from being added to Mosaics."*) No objection was found. This replaces [SP-302] Q2 and [SP-311] Q3 where they leave a work in the order out.
**Size:** M — the core's part is most of it; each app changes its counts, one condition and one animation.

## Goal

The writer puts a Folio in a Mosaic's order, among passages and notes or alone, chooses **Begin a Story…**, and the new work holds that whole work at that place: its scenes in their order, under their chapters, with
their outlines, tags and To Dos, tied to the same characters and places. The Folio's own work is only read.

## What reading the code found (2026-12-27, `1229c242` and [I-0448]'s uncommitted fix; nothing built, run or measured for this plan)

1. **The core only counts it.** `planBegin` (`ScriviCore/src/trunk/Begin.cpp`) adds a work in the order to `worksLeft` and goes on. It is given the Mosaic alone and opens no work.
2. **⚠️ A Folio's tile keeps no words,** only the work's ID and title. A passage's tile keeps its text, so today a begun work has every word even when a source is away. With a Folio the words must be read from the work. (Q2, Q3)
3. **⚠️ The dialog's counts are asked without the works.** The preview is given no paths, so it cannot count a Folio's scenes or words. Both apps must send them, and the Mac must hold its permission for the
   Folio's folder, which it does not ask for today (`MosaicModel.begin` skips works).
4. **Titles and status have a way in.** What is written into the new work already takes a scene's title, outline, tags, status and To Dos. It does not take a scene's story time. (Q1)
5. **⚠️ What follows a Folio would join its last chapter,** because a passage opens a chapter only when it brings a heading. (Q4)
6. **A note connected to a Folio is left out** today: only a passage or another note in the order takes one. (Q5)
7. **A Folio alone cannot begin anything:** **Begin a Story…** is dimmed until a passage or a note is in the order, in both apps.
8. **⚠️ The ceremony gathers passages only,** so a Folio would drift off and never arrive in the new one. (Q8)
9. **⚠️ Size.** 100 passages of Dumas with their 590 links take 14–15 s on the share and about 10 s on the VM's disk ([SP-311] Q5). The whole work has 1,180 scenes, and links are made one at a time. How it grows is not measured. (Q9)

## Questions — ✅ ruled as recommended (user, 2026-12-27: *"Rule Q1-Q10 as recommended."*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **What a Folio brings.** | Every scene, in order, with its chapter and chapter title, its own title, outline, tags, To Dos and status, and its links to World objects: tied, never copied, their Worlds added by reference. **It leaves behind** story times and the Timeline's lines, comments, the work's own sources, its artwork and its History. *Alternative:* bring each scene's story time too; the new work would have those times without the Timeline that gives them meaning. |
| **Q2** | **Which words.** | The work's words **as they are when you press Begin**. *Alternative:* hold a Folio at the revision it had when it was added, as a passage is held; that needs a new kind of record in the Mosaic, and Folios already in Mosaics have none. |
| **Q3** | **If the work cannot be read** (finding 2). | The dialog says which work, and **Begin** stays dimmed until it is back or taken out of the order. A missing link can be reported afterwards; missing words must not be. If it goes away while the work is being made, nothing is made. |
| **Q4** | **Chapters** (finding 5). | A Folio's first scene opens its chapter, and what follows the Folio opens a new, untitled chapter, so your passages never end up inside its last chapter. Titles stay as written, even when two Folios both have a *Chapter 1*. |
| **Q5** | **Notes connected to a Folio** (finding 6). | Added to the **outline of its first scene**, after what is already there, as for a passage taken from several scenes. |
| **Q6** | **The same scene twice.** | If a Folio and a passage from it are both in the order, both go in, as a passage in the order twice does now. |
| **Q7** | **Where each scene came from.** | Each of the Folio's scenes says *Begun from*, with **See It in the Spyglass**, as a passage's does. The Spyglass opens at the work's revision when the story was begun. |
| **Q8** | **The dialog and the ceremony** (findings 3, 8). | The counts include the Folio's scenes, chapters and words, with a line *Including all of 1 work*; the *Not included* line for works goes. The dimmed button's reason becomes *Put passages, notes or Folios in the order first*. In the ceremony the Folio gathers with the passages, as tall as its share of the words. |
| **Q9** | **Large works** (finding 9). | **Measure first:** all 1,180 scenes of the Dumas copy, on the VM's disk and on the share, before anything else is built. [SP-311]'s **30 s** was for 100 passages, so I suggest **60 s** for a whole Dumas. If it takes longer, I bring you the figures and a choice. The dialog says *Making the work…* meanwhile, and cannot be cancelled, as now. |
| **Q10** | **Tests and the live pass.** | Core: a Folio alone, between passages, and twice; chapters before and after; outlines, tags, To Dos and links; a work that is away; a failure leaving nothing; the source unchanged. `trunk_begin_smoke` and `beginAStory` get the same from the app's side. One live pass on Linux, the Mac, iPad and iPhone with small works, and one Dumas story on Linux, on a **copy** (I-0150). |

## Acceptance criteria

- [ ] **AC1** — [T-0971] a Folio in the order becomes its scenes at that place, as Q1, Q2 and Q4–Q6; a passage and a note as before.
- [ ] **AC2** — [T-0971] a work that cannot be read is named and nothing is made (Q3); every source, World and the Mosaic as they were.
- [ ] **AC3** — [T-0971] Q9's figures recorded, and its limit kept or your choice built.
- [ ] **AC4** — [T-0972] on Linux: the counts, the button and its reason, the missing work said, the ceremony (Q3, Q8).
- [ ] **AC5** — [T-0973] the same on the Mac, iPad and iPhone.
- [ ] **AC6** — each of a Folio's scenes says where it came from, and the Spyglass opens there (Q7).
- [ ] **AC7** — core, Linux, macOS and iOS tests green; the live pass; CI green.

## Build order

1. Q9's measurement, with [SP-311]'s small tool given every scene. 2. [T-0971]. 3. [T-0972]. 4. [T-0973]. 5. Every test, then the live pass, its steps written against what was built, each naming its place.

⚠️ It starts from [SP-311]'s code with [I-0448]'s fix, which is not committed yet. [SP-311] stays open for its last checks.

## Progress log

- 2026-12-27 — 🔵 Planned (user, 2026-12-27: *"Plan it next"*). Q1–Q10 to rule.
- 2026-12-27 — ✅ Q1–Q10 ruled as recommended (user, 2026-12-27: *"Rule Q1-Q10 as recommended."*). Still 🔵 Planning.

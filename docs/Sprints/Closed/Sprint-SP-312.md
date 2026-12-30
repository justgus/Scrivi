---
sprint: SP-312
epic: EP-070
status: Closed
platform: Cross-platform
created: 2026-12-27
---

# SP-312 — `[Cross]` [EP-070] A Folio in a Mosaic's order becomes part of the work begun from it

**Status:** ✅ **CLOSED** 2026-12-28 (user, 2026-12-28: *"Close SP-312"*); T-0971–T-0973 and [I-0450] ✅ Verified. Live pass 1–9 and B1–B6 ✅; CI ✅ on `253a3275`, all jobs. Active 2026-12-27 (user, 2026-12-27: *"Activate and build"*). Was 🔵 Planning 2026-12-27 (user, 2026-12-27: *"Plan it next"*). Q1–Q10 ✅ ruled as recommended (user, 2026-12-27: *"Rule Q1-Q10 as recommended."*). An extra Sprint between S7 ([SP-311]) and S8, as [SP-306] was.
**Epic:** [EP-070] → [`../../Epics/Closed/Epic-EP-070.md`](../../Epics/Closed/Epic-EP-070.md). ⚠️ It also changes the Mac, iPad and iPhone, which the Epic otherwise leaves alone.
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

- [x] **AC1** — [T-0971] a Folio in the order becomes its scenes at that place, as Q1, Q2 and Q4–Q6; a passage and a note as before.
- [x] **AC2** — [T-0971] a work that cannot be read is named and nothing is made (Q3); every source, World and the Mosaic as they were.
- [x] **AC3** — [T-0971] Q9's figures recorded, and its limit kept or your choice built.
- [x] **AC4** — [T-0972] on Linux: the counts, the button and its reason, the missing work said, the ceremony (Q3, Q8).
- [x] **AC5** — [T-0973] the same on the Mac, iPad and iPhone.
- [x] **AC6** — each of a Folio's scenes says where it came from, and the Spyglass opens there (Q7).
- [x] **AC7** — core, Linux, macOS and iOS tests green; the live pass; CI green.

## Build order

1. Q9's measurement, with [SP-311]'s small tool given every scene. 2. [T-0971]. 3. [T-0972]. 4. [T-0973]. 5. Every test, then the live pass, its steps written against what was built, each naming its place.

It starts from [SP-311]'s code with [I-0448]'s fix, committed; [SP-311] ✅ closed 2026-12-27.

## Measured on `scrivi-vm` (2026-12-27) — Q9, before anything was built

The whole Dumas copy, read from the share: 1,152 scenes (the other 28 of the 1,180 are only in its History: the work no longer has them), 506,042 words, 6,689 links, none lost. The core of [SP-311] alone, each scene given to it as a passage (`platforms/linux/tools/sp311_begin_cost_probe.cpp`).

| The new work | With its links | Without links |
|---|---|---|
| on the VM's disk | ⚠️ **122 s** (82 s in an optimised build) | 1.5 s |
| on the share | ⚠️ **158 s** | 54 s |

⚠️ **Over the 60 s limit in both places.** The two disk figures with links were taken side by side; the others alone.
- **The links are nearly all of it.** `RelationshipStore::create` reads the whole list of links again, and finds both ends again (in Worlds that are on the share), for each link it adds.
- **On the share, the copy is the rest:** 2,366 small files, one after another, about 52 s. A test of 600 files of 5 KB: 16.2 s one at a time, 10.2 s with four at once, 8.0 s with eight.
- **Expected, not measured,** with the links written together and eight files copied at once: 5–10 s on the disk, 35–45 s on the share.

The probe wrote the Dumas copy's two World bindings and its summary cache again, as in [SP-311]; no writing changed.

### After the fix — ✅ within the limit

**Ruled:** fixed in the core (user, 2026-12-27: *"Fix it in the core."*): the links of a new work are written together (`RelationshipStore::createMany`, with the same checks one by one), and the finished work is copied eight files at a time.
A test holds the links' file byte for byte the same as when each is added alone, refusals included.

| A whole Dumas Folio, alone in the order | Preview | **Begin** |
|---|---|---|
| on the VM's disk | 0.6 s | **21 s** |
| on the share | 1.7 s | **50 s** (limit 60 s) |

1,152 scenes, 506,042 words, 6,689 links, none lost. A Debug build, as the app's is; the work itself is read from the share in both rows.

## What was built

- **Core:** `scrivi_mosaic_begin` reads each work in the order through `sources`, for a preview too, and puts its scenes at that place (Q1–Q7). New in the answer: `works` and `unread`. A work that cannot be read refuses the begin (`workUnread`) before anything is made. A preview does not read the work's History.
- **Linux, Mac, iPad and iPhone:** the counts, *Including all of 1 work*, a work that cannot be read named with **Begin** dimmed, the button lit by a Folio alone, and the Folio in the ceremony, as tall as its share of the words (six bytes to a word).
- **Begin** is now also dimmed until the dialog has read what goes in.

## Live pass

Small works, except step 9. Steps 1–6 on Linux, the Mac, the iPad and the iPhone; 7 on Linux and the Mac; 8 and 9 on Linux. On Linux, first pull and build `~/Dev/Scrivi` from your own commit.

**Setup, once on each.** In the Keep, choose a small work of two chapters or more, with a character on one scene's **Characters** card, and an outline and a tag on its first scene. Close its window. On its Folio, **Set Aside…**, so that it is in the Trunk. Have one passage of another work in the Trunk too.

1. **A Folio in the order, in the Trunk.** On *The Trunk*'s tab, on the Folio's menu, **Add to Mosaic ▸ New Mosaic**. In the new Mosaic **Begin a Story…** is dimmed and says *Put passages, notes or Folios in the order first*. On the Folio's menu, **Add to the Order**: it can now be pressed.
2. **Among passages, in the Mosaic.** Add the passage to the same Mosaic, and a note. Put the passage in the order before the Folio, and the note after it. Add a second note, leave it out of the order, and connect it to the Folio.
3. **The dialog, from the Mosaic.** Press **Begin a Story…**. It counts the Folio's scenes, chapters and words with the rest, and says *Including all of 1 work*. Nothing says a work is not included.
4. **The ceremony.** Choose a folder and press **Begin**. The Folio's tile gathers into the page with the passage, and takes most of it. The new Folio is in the Keep, chosen and not opened.
5. **The new work, from the Keep.** Open it. The passage is first. The Folio's scenes follow in their order, under their own chapter titles, with their scene titles. Its first scene has its outline, then the connected note, and its tag. The character is on the same scene, on a **Characters** card. The note's empty scene is last, in a new chapter.
6. **Where they came from, in the new work's window.** In one of the Folio's scenes, the Inspector's **Properties** says *Begun from*, and **See It in the Spyglass** opens at it. Close the window. In the Trunk, the Folio and the Mosaic are as they were.
7. **The work away.** On Linux: quit, rename the Folio's own folder in the file manager to `Away.inkwyn`, start. On the Mac: use a small work kept on a USB drive, and eject the drive (Inkwyn follows a work that is only renamed). Press **Begin a Story…** in the Mosaic: it names the work and **Begin** stays dimmed. Put it back, open the dialog again: **Begin** can be pressed.
8. **A Folio alone, on Linux.** Take the passage and the note out of the order and begin a story. It has the Folio's chapters and nothing else.
9. **Dumas, on Linux.** Use `/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy" in its name). In the Trunk, put its Folio alone in a new Mosaic's order and begin a story in `/mnt/scrivi-net/projects`. *Making the work…* shows for about a minute and the window still answers. The new work opens from the Keep with all its chapters.

⚠️ Not in these steps: a work away on the iPad and iPhone. The dialog is the Mac's own, and an automatic test covers the refusal on the Mac.

✅ **Steps 1–9 pass on Linux, the Mac, the iPad and the iPhone** (user, 2026-12-27: *"Steps 1-9 pass on all platforms.  My only complaint is that responsiveness fails for the large work when you click "Begin a Story".  The dialog does not go away and nothing is done to acknowledge that work is underway.  I would prefer the operation to go into the background and maybe even a progress bar appear."*). The complaint is [I-0450], below. Since it, step 4's dialog closes as soon as **Begin** is pressed, and step 9's *Making the work…* is the notice of B1.

## I-0450 — the story is made in the background

**What changed, on every platform.** **Begin** checks the place, closes the dialog and leaves the Mosaic usable. A notice at the bottom left of the Landing Page says *Making “…”…* with a bar, in the Keep, the Hall, the Arcade and the Trunk. One story is made at a time. The ceremony plays if the writer stayed on the unchanged Mosaic; otherwise the notice says the story is in the Keep, with **Show in the Keep**. A failure is said there too. Quitting (Linux, Mac) waits for the story.
**In the core.** `scrivi_mosaic_begin_progress` (additive) says how far a begin has come, holding no project lock. Reading the sources no longer reads every scene's sidecar one after another.

| The whole Dumas copy, on `scrivi-vm` | Before | Now |
|---|---|---|
| Made on the VM's own disk | 21 s | 2.4 s |
| Made on the share | 50 s | 31 s |

While it runs, a change to a Mosaic waited 0.00 s and a source's read 0.2 s at most.

**Limits.** No bar in a project's own window, because the Landing Page is not up beside one. It cannot be cancelled. iOS allows about half a minute after the writer leaves Inkwyn; a longer story stops until they come back.

**Live pass.** B1–B4 on Linux, the Mac, the iPad and the iPhone; B5 on Linux and the Mac; B6 on Linux. On Linux, first pull and build `~/Dev/Scrivi` from your own commit. B1–B3 are easiest with the largest work you have on that device; a small one is made in a moment.

- **B1. The dialog goes at once.** In the Trunk, open a Mosaic whose order holds the large work's Folio. Press **Begin a Story…**, choose a folder, press **Begin**. The dialog closes at once. At the bottom left, *Making “…”…* shows with a bar that moves. **Begin a Story…** is dimmed and says *Another story is being made*.
- **B2. Stay, and it gathers.** Leave the Mosaic alone until it is made. The ceremony plays, and the new Folio is in the Keep, chosen and not opened.
- **B3. Go on working.** Begin another from the same Mosaic, and at once add a note to the Mosaic, then go to the Keep. The bar is there too. When it is made, no ceremony plays; the notice says *“…” has begun. It is in the Keep.* **Show in the Keep** chooses the new Folio. The note is in the Mosaic, not in the new work.
- **B4. A name in use.** Begin with a name already in that folder. The dialog stays open and says so.
- **B5. Quitting waits.** Begin a story and quit Inkwyn at once. It says *Please wait — finishing the story you began…*, then quits. Start it again: the story is in the Keep and opens.
- **B6. Dumas, on Linux.** As step 9, on `/mnt/scrivi-net/projects/Scrivi-Dumas-Fixture/dumas-prose-timelines-history copy.inkwyn` (⛔ not the one without "copy"), begun in `/mnt/scrivi-net/projects`. The bar moves for about half a minute, and the Mosaic answers meanwhile.

✅ **B1–B6 pass on every platform they name** (user, 2026-12-28: *"B1-B6 pass on all platforms."*).

## Progress log

- 2026-12-27 — 🔵 Planned (user, 2026-12-27: *"Plan it next"*). Q1–Q10 to rule.
- 2026-12-27 — ✅ Q1–Q10 ruled as recommended (user, 2026-12-27: *"Rule Q1-Q10 as recommended."*). Still 🔵 Planning.
- 2026-12-27 — 🟡 Activated (user, 2026-12-27: *"Activate and build"*).
- 2026-12-27 — ⏸️ Q9 measured: 122 s on the disk and 158 s on the share, limit 60 s. The user's choice; nothing built.
- 2026-12-27 — ✅ Q9 ruled (user, 2026-12-27: *"Fix it in the core."*): links together, files copied eight at a time. 158 s → 50 s on the share, 122 s → 21 s on the disk.
- 2026-12-27 — T-0971–T-0973 → 🟠 Implemented - Not Verified. Core 1,092 on the Mac and 1,098 on `scrivi-vm`; 513 macOS and 47 iOS tests; every Linux smoke step on `scrivi-vm` but for one check that fails now and then, on the last commit's build too ([I-0449]). `scripts/check-*.sh` pass. ⏳ The live pass, CI.
- 2026-12-27 — ✅ Live pass, steps 1–9, on every platform (user, 2026-12-27: *"Steps 1-9 pass on all platforms.  My only complaint is that responsiveness fails for the large work when you click "Begin a Story".  The dialog does not go away and nothing is done to acknowledge that work is underway.  I would prefer the operation to go into the background and maybe even a progress bar appear."*). CI green on `8d925c93`, all jobs. [I-0450] filed.
- 2026-12-27 — [I-0450] → 🟠 Resolved - Not Verified. Core 1,093 on the Mac; ctest 1,099 and every Linux smoke on `scrivi-vm`; `scripts/check-*.sh` pass. ⚠️ **The macOS and iOS tests have not passed on this change**: the first macOS run found the wait panel aborting the app (since changed) and T-0740's Awakening test failing, and could not be repeated while Inkwyn was open; the iOS simulator does not start on this Mac (its audio service). Both build. ⏳ Those tests, B1–B6, CI.
- 2026-12-27 — ✅ macOS 514 of 514, twice, once Inkwyn was quit (user, 2026-12-27: *"Quit Inkwyn"*). The wait panel no longer aborts the app. T-0740's Awakening test allowed 0.4 s and other suites hold the main thread for up to 1.5 s; it now waits for the end instead. While a story is made the main thread is held 48 ms at most. ⏳ The iOS tests (47 on the last commit; the simulator does not start on this Mac; the app and its tests build), B1–B6, CI.
- 2026-12-28 — ✅ Live pass, B1–B6 (user, 2026-12-28: *"B1-B6 pass on all platforms."*). ✅ iOS 47 of 47: the simulator starts again. ✅ CI green on `253a3275`, all three workflows. ⏳ The user's approval to close.
- 2026-12-28 — ✅ **Closed** (user, 2026-12-28: *"Close SP-312"*). T-0971–T-0973 and [I-0450] ✅ Verified. Live pass 1–9 and B1–B6 ✅; CI ✅ on `253a3275`, all jobs.

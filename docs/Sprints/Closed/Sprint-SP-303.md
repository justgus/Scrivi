---
sprint: SP-303
epic: EP-065
status: Planning
platform: Apple
created: 2026-12-22
---

# SP-303 — `[Apple]` [EP-065] S9: the inscriptions, and Mosaics as tabs

**Status:** 🔵 **PLANNING** — created 2026-12-22 (user, 2026-12-22: *"I'd actually like something that is more prominent and more integrated into, but still overlayed on, the ground of each target panel."*); Q1–Q12 to rule.

**Epic:** [EP-065] → [`../../Epics/Epic-EP-065.md`](../../Epics/Epic-EP-065.md) · spec §1, §2, §3.7, T09.
**Tasks:** [T-0935] the inscription, in the Keep, Hall and Arcade · [T-0936] Build a Mosaic, and Begin a Story in a Mosaic ·
[T-0937] the Trunk and its Mosaics as tabs · [T-0938] a Ground of its own for each Mosaic.
**Drawn samples:** [`../SP-303-render-study/README.md`](../SP-303-render-study/README.md).

## Goal

Each place invites the writer in words cut into its Ground, large and beautiful, in place of a blue button. The Trunk and every Mosaic
stand side by side as tabs, one click apart, each Mosaic on a Ground of its own.

## What reading the code found (2026-12-22, `main` at `ee45d43f`)

1. **Three blue buttons, written three times** (`KeepView`, `HallView`, `ArcadeView`): `.borderedProminent`, `.title3`, 24 pt from the
   bottom. One shared view replaces them. The Hall's grid and the Arcade's arches leave 64 and 72 pt below for them; larger words need more.
2. **The Hall says it two ways:** the button says *Tell a Story*, the empty Hall above it *Tell this story*.
3. **The Hall's tabs** are a segmented control, and a menu at the iPhone's width. A segmented control shares one width among all, so it
   suits a few pen names but not twenty Mosaics.
4. **A Mosaic already takes the Trunk's place on screen,** and which one is open is remembered. Tabs change how one is chosen, not that.
5. **A Ground of its own is nearly free:** `scrivi_trunk_ground` takes any text as its seed, and every Mosaic has an ID. No core change.
6. **The Mosaics menu does two more things:** New Mosaic, and on iPad and iPhone the only Undo of a deletion. Both need a new home.
7. **The selection's bar and *Added to…* also sit at the bottom centre** of a Mosaic and the Trunk, where the words will be.
8. **Lettering:** a letter's outline can be read from any font and its curves turned into straight cuts, as a rune is cut. Tried in
   Latin, Cyrillic, Japanese and Arabic: it works in each, so a translation needs no font of its own. The app has no translations yet.

## Questions — to rule

| Q | Subject | Recommendation |
|---|---|---|
| **Q1** | **The lettering** (sample 1). | **B**: only a few strokes to each curve. It reads at once and looks carved. A is quieter; C bookish. |
| **Q2** | **How it sits on the Ground** (sample 2). | No lozenge. The words are cut into the Ground, a lit edge below them, the Ground's lines quieted just behind. Either side, line-work in the Thread's teal from that place's own shapes: circles in the Keep, branches in the Hall, arches in the Arcade, pentagons in the Trunk. It stays in place, above anything that moves or scrolls beneath it. |
| **Q3** | **Size.** | About 50 pt on a Mac or iPad, some two and a half times today's, and about 34 pt on an iPhone; smaller only if a window or a long translation needs it, then two lines. The writer's text size setting is followed. The Hall's grid and the Arcade's arches leave room below so nothing is trapped behind it. |
| **Q4** | **It must still be plainly a button.** | It brightens under the pointer, sinks when pressed, and shows a ring for the keyboard. VoiceOver reads the plain words, as a button. The whole width of words and line-work answers a click. Increase Contrast strengthens it. |
| **Q5** | **Disabled** (sample 2). | The letters are only outlined, not yet cut, and the line-work fades. ⚠️ An iPhone has no pointer to show help, so one small line below says why: *Put passages or notes in the order first*. |
| **Q6** | **The words.** | *Begin a Story*, *Tell a Story*, *Add a Story*, *Build a Mosaic*; in a Mosaic *Begin a Story*. The empty Hall's *Tell this story* becomes *Tell a Story* too. No *…* on them; the menus keep theirs. |
| **Q7** | **Over the Arcade's sky.** | Light or dark by the sky, not by the Mac's appearance, as its Weave is; over a bright or busy sky the quieting behind the words is stronger. |
| **Q8** | **The tabs** (sample 3). | *The Trunk* first and always in view, then every Mosaic, oldest first, so a tab never moves and a new one joins at the end. As the Hall's in look, but each as wide as its name; when they do not fit, the row scrolls and the open one is brought into view. On iPhone, a menu as in the Hall. The search field stands below, on the Trunk's tab only. |
| **Q9** | **Making, naming, deleting.** | **Build a Mosaic** makes one and goes to it at once, *Untitled, 22 Dec*. Double-click its tab, or its menu, to rename; Delete… is in the same menu and stays in More. After a deletion, *Deleted "Night scenes"* with **Undo** stands at the bottom until dismissed or the Trunk is left; ⌘Z as now. |
| **Q10** | **What leaves the Mosaic's bar.** | *The Trunk* (back), the name, and *Begin a Story…*: the tabs and the inscription say them. The bar gets shorter; the medium window should need one row. While tiles are selected, their bar stands just above the inscription, as does *Added to…*. |
| **Q11** | **Each Mosaic's Ground** (sample 3). | Seeded by its ID: its own pattern, always the same one, in the Trunk's family of shapes. Changing tabs cross-fades, at once under Reduce Motion. The Trunk's Ground settings apply to all. ⚠️ Same shapes, new arrangement: if you want them further from the Trunk, a second family of shapes is a core change and a larger Sprint. |
| **Q12** | **Where it belongs, tests and live pass.** | S9 of EP-065, since the Trunk is most of it; the Epic closes after it. Linux keeps its buttons until its own Epic. Interop tests: the lettering in four scripts, tabs through create, rename, delete and undo, a Ground per Mosaic. Live pass on the Mac, iPad and iPhone. |

**Amends:** [SP-300] Q5, Q6 (the Mosaics menu, going back) and [SP-302] Q1 (the command in the bar), once ruled.

## Acceptance

- [ ] **AC1** — The Keep, Hall, Arcade, Trunk and each Mosaic show their inscription, light and dark, at the smallest window and on an iPhone, nothing cut off or trapped behind it.
- [ ] **AC2** — Each works by click, tap, keyboard and VoiceOver; hover, press and focus show.
- [ ] **AC3** — In a Mosaic with nothing in the order the inscription is visibly disabled and says why; it wakes when something is put in the order.
- [ ] **AC4** — From the Trunk to any Mosaic in view, and back, in one click; with twenty Mosaics every one can be reached.
- [ ] **AC5** — Build a Mosaic, rename, delete and Undo work from the tabs on all three platforms.
- [ ] **AC6** — Two Mosaics and the Trunk have three different Grounds, the same after a relaunch.
- [ ] **AC7** — The lettering draws text in Latin, Cyrillic, Japanese and Arabic.
- [ ] **AC8** — CI green; no warnings; the live pass on the Mac, iPad and iPhone.

## Build order

1. T-0935 — the inscription, then the three buttons replaced.
2. T-0937 — the tabs; the Mosaics menu goes.
3. T-0936 — Build a Mosaic; Begin a Story moves down; the bars that share the bottom.
4. T-0938 — the Mosaics' Grounds; then stills at each size, and the live pass.

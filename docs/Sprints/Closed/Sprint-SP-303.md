---
sprint: SP-303
epic: EP-065
status: Closed
platform: Apple
created: 2026-12-22
---

# SP-303 — `[Apple]` [EP-065] S9: the inscriptions, and Mosaics as tabs

**Status:** ✅ **CLOSED** 2026-12-22 (user, 2026-12-22: *"Close on green"*); CI green at `99ad079c`: Scrivi Apple CI (run 51166829509), which runs the source guards only; the app itself was tested on the Mac (504/504) and iOS (41/41), and visionOS built, before the push. The core and Linux are unchanged, so their CI did not run. Live pass steps 1–10 ✅ (user, 2026-12-22: *"Other than that Live Pass Steps 1-10 passed."*), finding 1 ✅ Verified, step 11 ✅ (user, 2026-12-22: *"Step 11 passes"*) — 🟡 Active 2026-12-22 (user, 2026-12-22: *"notes also confirmed.  activate and implement."*) — created 2026-12-22 (user, 2026-12-22: *"I'd actually like something that is more prominent and more integrated into, but still overlayed on, the ground of each target panel."*); Q1–Q12 ✅ ruled as recommended (user, 2026-12-22: *"Q1-Q12 as recommended."*); Q11 amended and Q13 added: the Ground changes as things are added (user, 2026-12-22: *"when a new item (i.e. World Object, Passage, Gathering, or Folio) is added it should change the ground similarly to how the Keep changes when a new project is added."*).

**Epic:** [EP-065] → [`../../Epics/Closed/Epic-EP-065.md`](../../Epics/Closed/Epic-EP-065.md) · spec §1, §2, §3.7, T09.
**Tasks:** [T-0935] the inscription, in the Keep, Hall and Arcade · [T-0936] Build a Mosaic, and Begin a Story in a Mosaic ·
[T-0937] the Trunk and its Mosaics as tabs · [T-0938] a Ground of its own for each Mosaic, changing with what it holds, as the Trunk's.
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
8. **The Trunk's Ground does not answer what is added.** Its seed is the Trunk World's ID, so it changes once, when the first passage is set aside, with no
   glide, and never again. The Keep's seed is the set of works it shows (`refreshGround`), and the old Ground glides into the new. The Trunk
   can do the same through its seed: no core change, but the glide between two polygon Grounds is to be drawn.
9. **Lettering:** a letter's outline can be read from any font and its curves turned into straight cuts, as a rune is cut. Tried in
   Latin, Cyrillic, Japanese and Arabic: it works in each, so a translation needs no font of its own. The app has no translations yet.

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-22: *"Q1-Q12 as recommended."*)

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
| **Q11** | **Each Mosaic's Ground** (sample 3). | **Amended by Q13:** seeded by its ID and what it holds: its own pattern, the same one while it holds the same things, in the Trunk's family of shapes. Changing tabs cross-fades, at once under Reduce Motion. The Trunk's Ground settings apply to all. ⚠️ Same shapes, new arrangement: if you want them further from the Trunk, a second family of shapes is a core change and a larger Sprint. |
| **Q12** | **Where it belongs, tests and live pass.** | S9 of EP-065, since the Trunk is most of it; the Epic closes after it. Linux keeps its buttons until its own Epic. Interop tests: the lettering in four scripts, tabs through create, rename, delete and undo, a Ground per Mosaic, and when it changes. Live pass on the Mac, iPad and iPhone. |
| **Q13** | **The Ground changes as things are added.** ✅ (user, 2026-12-22: *"when a new item (i.e. World Object, Passage, Gathering, or Folio) is added it should change the ground similarly to how the Keep changes when a new project is added."*) | As the Keep's: when a Folio, passage or gathering comes to rest in the Trunk, or a World object, passage, gathering or Folio joins a Mosaic, its Ground turns into a new one over 1.2 s, shapes gliding to new places. Taking the thing away, or Undo, brings the former Ground back. Moving, ordering, connecting, renaming, searching and Recompose… never change it. If the thing was added from elsewhere (the Spyglass, a manuscript), the change plays when that tab is next shown. Reduce Motion: at once. ✅ Confirmed: a **note** changes a Mosaic's Ground too, as any tile does; editing its words does not. |

**Amends:** [SP-300] Q5, Q6 (the Mosaics menu, going back) and [SP-302] Q1 (the command in the bar), once ruled.

## Acceptance

- [x] **AC1** — The Keep, Hall, Arcade, Trunk and each Mosaic show their inscription, light and dark, at the smallest window and on an iPhone, nothing cut off or trapped behind it.
- [x] **AC2** — Each works by click, tap, keyboard and VoiceOver; hover, press and focus show.
- [x] **AC3** — In a Mosaic with nothing in the order the inscription is visibly disabled and says why; it wakes when something is put in the order.
- [x] **AC4** — From the Trunk to any Mosaic in view, and back, in one click; with twenty Mosaics every one can be reached.
- [x] **AC5** — Build a Mosaic, rename, delete and Undo work from the tabs on all three platforms.
- [x] **AC6** — Two Mosaics and the Trunk have three different Grounds, the same after a relaunch. Adding to one changes only its own; removing the thing, or Undo, brings the former one back; moving, ordering and searching change none.
- [x] **AC7** — The lettering draws text in Latin, Cyrillic, Japanese and Arabic.
- [x] **AC8** — CI green; no warnings; the live pass on the Mac, iPad and iPhone.

## Build order

1. T-0935 — the inscription, then the three buttons replaced.
2. T-0937 — the tabs; the Mosaics menu goes.
3. T-0936 — Build a Mosaic; Begin a Story moves down; the bars that share the bottom.
4. T-0938 — the Grounds: each its own, and changing with what is added; then stills at each size, and the live pass.

## What was built (2026-12-22) — ✅ Verified 2026-12-22

- **T-0935** — `Inkwyn/Views/Inscription.swift` (new): `Lettering` cuts any font's outline into straight strokes; `Inscription` is the button,
  in the Keep, Hall and Arcade. The empty Hall says *Tell a Story*. The Hall and the Arcade leave 96 and 104 pt below.
- **T-0936** — *Build a Mosaic* at the foot of the Trunk makes one and goes to it; *Begin a Story* at the foot of a Mosaic, outlined with its
  reason while nothing is in the order. The selection's bar, *Added to…* and *Deleted…* stand above. Fit All fits between the bars.
- **T-0937** — `TrunkTabs` replaces the Mosaics menu. Rename and Delete… from a tab's menu, or a double-click to rename; both show the Mosaic first.
- **T-0938** — `TrunkGrounds` (`TrunkModel.swift`): a Ground each for the Trunk and every Mosaic, seeded by what it holds; the old glides into the new.
- **No core change.** Three interop tests added: tabs, Grounds, lettering in four scripts.

**Differs from the rulings:**
- **Q7:** the Arcade's words are pale by day as well as by night. They lie on the dark earth below the horizon, not on the sky, and dark letters did not read there.
- **Q10:** the medium window (720 pt) still needs two rows; every button keeps its name.
- **Q9, iPhone:** the tabs are a menu there, so Rename… and Delete… are in **More**.

**Checked:** Mac 504/504 (an isolated copy, with its keychain off), iOS 41/41, visionOS builds, lint clean, no warnings. Stills of every place on the
Mac but the Keep. On the iPhone simulator, by hand: Build a Mosaic, Delete…, Undo, the Arcade. That found the inscription had no name for VoiceOver: fixed.
**Not seen:** an iPad; the glide of a Ground in motion; hover and the keyboard ring; double-click on a tab; the Keep on screen.

## Live pass — Mac, iPad and iPhone

1. ✅ **The Keep, Hall and Arcade:** each shows its words cut into the Ground, light and dark, large and small window. Each does what its blue button did. The last row of the Hall and of the Arcade scrolls clear of the words.
2. ✅ **It feels like a button:** on the Mac it brightens under the pointer and sinks when pressed; Tab reaches it (Keyboard Navigation on) and shows a ring. VoiceOver reads its words.
3. ✅ **The Arcade** by day and by night: the words read well on the earth.
4. ✅ **Build a Mosaic** in the Trunk: a new Mosaic opens at once and its tab joins at the end.
5. ✅ **Tabs:** go between the Trunk and Mosaics in one click. With more tabs than fit, the row scrolls and *The Trunk* stays in view. iPhone: a menu.
6. ✅ **Rename and delete:** Mac: double-click a tab, and its right-click menu; iPad: touch and hold a tab; iPhone: More. After a deletion, **Undo** at the foot brings it back in its place; ⌘Z does too.
7. ✅ **Begin a Story in a Mosaic:** outlined, with its reason, while nothing is in the order; it fills in when something is, and opens the sheet. Select a tile: its bar stands above the words.
8. ✅ **Grounds:** the Trunk and two Mosaics each have their own, the same after quitting and opening again. Adding a note, passage, gathering, Folio or World object glides to a new one; removing it or Undo brings the former back; moving, ordering and searching change nothing.
9. ✅ **From elsewhere:** set a passage aside from a manuscript, or add one to a Mosaic from the Spyglass; the change plays when you next see that place.
10. ✅ **Reduce Motion** on: Grounds and tabs change at once.
11. ✅ **Finding 1:** the Arcade's *Add a Story* lies on the ground with no dark shadow, by day and by night, in a small and a large window.

### Finding 1 — the Arcade's words had too much shadow ✅ Verified (user, 2026-12-22: *"Step 11 passes"*)

(user, 2026-12-22: *"Add A Story on the Arcade is a little too much drop shadow.  Remember that you are displaying these words on the actual ground and not the sky."*)

**Cause:** the words were shaded in black, as if over a sky (Q7). In a short window they also rose above the horizon.
**Fix:** they are quieted in the earth's own lit colour (`ArcadeLighting.earth`, the one the sky's painter uses), so nothing shows on the ground, and they are centred
in the band of earth at any window height (`ArcadeView.swift`, `Inscription.swift`, `ArcadeSky.swift`).
**Checked:** Mac 504/504, iOS 41/41, visionOS builds, no warnings; stills at noon, dawn and midnight, and at three window heights.

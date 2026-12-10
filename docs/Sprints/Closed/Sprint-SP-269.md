---
sprint: SP-269
epic: EP-064
status: Closed
platform: Cross
created: 2026-12-07
---

# SP-269 — `[Cross]` [EP-064] S3: the shared Group presenter — overlap to radial carousel, in the Arcade and the Hall

**Status:** ✅ **CLOSED** 2026-12-07 (user, 2026-12-07: *"Verify and close"*) — T-0806–T-0812 ✅ Verified, I-0394 and I-0395 ✅ Verified; ctest 983/983, Mac interop 439/439, iOS 41/41, visionOS builds, no warnings; D1 accepted; the live pass steps 1–21 on Mac, iPad and iPhone (user, 2026-12-07); ⚠️ Linux not built (another Epic) and CI not checked, nothing committed at the close.
**Epic:** [EP-064] → [`../Epics/Epic-EP-064.md`](../../Epics/Closed/Epic-EP-064.md) — S3 of eight (Epic Q1): **A5** (the Group presenter), and A6's
*"a carousel turns to the chosen match"*.
**Carries:** [T-0806] the featured work in the core (`arcade.json`, `hall.json`) · [T-0807] the shared Group presenter: overlap, the
carousel, rotation · [T-0808] the Arcade's arches through the presenter, Find… turning it · [T-0809] the Hall's open Groups through
the presenter · [I-0394] the visionOS build · the live-pass findings (2026-12-07): [T-0810] the swipe's wipe, [T-0811]
bulk add, [T-0812] adding into one Collection, [I-0395] images read as Markdown.
**Authority:** Revision 0.4 — Design Architecture §5.2 (*"large Groups use radial carousel inspired by a slide projector wheel,
upright covers, deliberate rotation"*; *"Carousel preserves foreground position"*; thresholds *"adapt to device and settings, not fixed
here"*), Shared Interface Architecture (the Group presenter row; the Arcade's carousel state persists, S05), Interaction (*"Rotate
deliberately; upright covers, remember featured work"*; *"Reveal occurrence including rotating carousel as needed"*), AC-A02, AC-A06,
AC-H02, TU-20, O-06. Epic I-Q5 (`arcade.json` holds the carousel's rotation), I-Q6 (one shared presenter; the Hall's Groups get the
carousel in the same Sprint), Hall Q7 (the carousel is built with the Arcade and serves both). R1, R3, R4.
**Size:** L — one new view shared by two destinations, a small additive core field in two stores, two adoptions.

## What reading the code found (2026-12-07, `main` + SP-268, uncommitted)

1. **The arch already overlaps.** Past `ArchMetrics.maxInner` (3.2 × the cover height, `ArcadeView.swift:22`) the covers overlap
   evenly, the first in front (`ArcadeView.swift:274–279`). Nothing limits the overlap: twenty works in a Collection leave each about
   a sixth of a cover showing, and forty leave a sliver. That is where the carousel starts.
2. **`maxInner` ignores the width.** At *balanced* an arch is 384 + 44 = 428 pt wide at its maximum, wider than an iPhone's surface;
   *spacious* is 492 pt. The rows wrap (`ArchRows`), but one arch never shrinks to fit. Design Architecture §5.2 says the thresholds
   adapt to the device.
3. **The Hall's Group is a three-cover stack.** A closed Group is one grid cell showing up to three covers (`GroupCover`,
   `HallView.swift:335`); opened, its members reflow into the grid on a band (SP-264 Q5, verified). A Group of thirty opens into
   several rows. Hall Q5 left the carousel to this Epic.
4. **Neither store has a place for the carousel's position.** `ArcadeState` is `{arches, spacing}` (`ArcadeArrangement.hpp:33`);
   `HallState` keeps Groups as `{name, members}` (`HallStore.hpp:40`). The Shared Interface Architecture lists *"Arcade layout /
   carousel"* as deliberate state that persists; Epic I-Q5 puts it in `arcade.json`.
5. **The Hall opens Groups in memory only.** `HallModel.openGroups` (`HallModel.swift:64`) is not saved; a Group is closed again
   after a relaunch.
6. **Find… already knows the arch and the work.** `scrivi_arcade_find` returns `{arch, work}` and the surface scrolls to the arch
   (SP-268); it does not yet bring the work to the front.
7. **Rotation has no Undo precedent.** Scrolling, the Keep's glide, and the Hall's open Groups are not undoable; the Keep's placement
   is. Spatial Undo applies *"where specified"* (Shared Interface Architecture), and the carousel's rotation is not specified.

## Questions — ✅ Q1–Q12 as recommended (user, 2026-12-07: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **One Sprint or two.** | **One**, four Tasks: the core field (T-0806) first, then the presenter (T-0807), then the Arcade (T-0808) and the Hall (T-0809), which do not depend on each other. If the live pass reshapes the carousel, the Hall's adoption can move to a follow-on Sprint without touching the rest. |
| **Q2** | **What the presenter is.** | **One SwiftUI view, `GroupPresenter`**, given the members' covers (as views, with their aspect ratios), the width it may use, the cover height, and the featured work. It lays them out **side by side** while they fit, **overlapping** past that, and as a **carousel** past the carousel threshold (Q4). It draws no frame: the Arcade puts its arch around it, the Hall its band. Both destinations keep their own covers, menus, drag and Find. |
| **Q3** | **The carousel's look** (the slide-projector wheel). | The covers stand **upright** on a ring seen slightly from above, as an ellipse across the available width: the **featured** cover at the front, centred, at full size; the others smaller and dimmer as they go round to the back, drawn back to front. **At most nine** are visible (the front and four each side); the rest are behind and not drawn. No cover is ever tilted or rotated (§5.2: upright). A short shadow under the front cover marks it. The ellipse is a TU-20 tunable. |
| **Q4** | **When it becomes a carousel, and back** (AC-A02). | By **exposed width**, not by count: a Group becomes a carousel when overlapping would show **less than 30 %** of each cover, and becomes overlap again only above **38 %**, so a Group at the edge does not flicker. Both are TU-20 tunables, set in the live pass. Because they are measured against the width actually available, a narrower window, an iPhone, or a larger spacing brings the carousel on sooner (§5.2: *"adapt to device and settings"*). The change **animates**: each cover moves from its overlap place to its ring place (none under Reduce Motion). |
| **Q5** | **The available width** (finding 2). | The arch's maximum inner width becomes **the smaller of 3.2 × the cover height and the surface's width less the arch's frame and margins**, so one arch always fits the screen. The Hall's band is the grid's width. |
| **Q6** | **Turning it** (deliberate rotation). | **Drag** sideways on the carousel (one cover per cover-width moved, snapping to a cover when released); **scroll** sideways with a trackpad or wheel on the Mac; **click or tap a cover that is not at the front** to bring it to the front; **← / →** when the Group has focus. A click or tap on the **front** cover does what a click or double-click on that cover does today, in each destination. VoiceOver: the carousel is one **adjustable** element (swipe up / down turns it) that speaks the front work and its position (*"Nightwood, 3 of 24"*), with the front work's actions. Reduce Motion: the turn is a cut. A press-and-drag on the **front** cover still lifts it (S2's drag) — rotation needs a drag that starts on the ring away from it, or a scroll. |
| **Q7** | **The featured work persists** (finding 4; *"remember featured work"*, *"preserves foreground position"*). | **Saved per Group**: `arcade.json` gains `featured: {collectionID: workID}`, `hall.json` gains `featured` on each Group, both **additive** (same schema versions; an older file without it reads as "the first member"). A core op `setFeatured {group, work}` sets it. Normalized on read: a featured work no longer in its Group is replaced by the member that took its place in order (the next, else the previous), so the front stays as near as it can. In overlap mode the featured work is not shown differently, but is remembered for when the Group becomes a carousel again. |
| **Q8** | **Rotation and Undo** (finding 7). | **Not undoable**, like scrolling: rotation is a view of the Group, not a change to it. It is saved when the turn settles. A Collection or Group change that is undone puts back the featured work it had (the inverse carries it), so an Undo never leaves a different cover in front. |
| **Q9** | **Find… turns the carousel** (A6, AC-A06). | Stepping to a match inside a carousel **turns it** to that work (scrolling to the arch as now). The turn is **temporary**: Escape (or ending Find…) turns it back to the saved featured work, because Find… never changes the arrangement (S2 Q13). Non-matching covers on the ring recede as elsewhere. |
| **Q10** | **Dropping onto a carousel** (S2 Q7). | A drop **into** a carousel puts the work **after the front cover** (Move / Copy / Cancel as now) and brings it to the front; reordering inside a carousel is the same: drag a cover out of the front and drop it, and it goes after whatever is in front then. The drop hint marks the front cover's right edge. Exact placement by drag among the hidden covers is not offered: rotate first. |
| **Q11** | **The Hall's Groups** (finding 3; Hall Q5 kept). | A **closed** Group stays the three-cover stack in one cell (Hall Q5). An **open** Group whose members fit on **one row** of the grid opens as today (reflowed cells on the band). One that would need **more than one row** opens as **one band the width of the grid** holding the presenter: overlap, then carousel by Q4. Its drag-out, menus and Find work as today on the front cover, and Find… turns it (Q9). Whether a Group is open stays unsaved (finding 5), as SP-264 ruled. |
| **Q12** | **Scope kept out.** | Ordering a Collection's members by a key (§5.2's *"candidate internal order options"*, exact list P) stays out, as S2 ruled; the carousel shows the manual order. The carousel's lighting from the sky is S8. The Linux presenter is R4's. A setting for the thresholds is **not** added (they adapt; Q4). |

## Acceptance criteria

- **AC1** — `arcade.json` and `hall.json` carry the featured work per Group, additively; `setFeatured` with its inverse; normalized as
  Q7; Collection and Group ops' inverses restore it (Q8); an older file reads unchanged; core tests (T-0806).
- **AC2** — `GroupPresenter`: side by side, overlap, carousel by exposed width with hysteresis; upright covers; at most nine drawn; the
  featured cover at the front; drag, scroll, click and arrow-key rotation snapping to a cover; one adjustable VoiceOver element; Reduce
  Motion shows final states (T-0807; Q2–Q6; AC-A02).
- **AC3** — The Arcade's arches use the presenter inside the arch; the arch's width fits the surface (Q5); the front work persists
  across quitting; drops as Q10; Find… turns the carousel and Escape turns it back (T-0808; Q9; AC-A06).
- **AC4** — The Hall's open Groups beyond one row use the presenter on one band; a closed Group unchanged; drag-out, menus and Find as
  Q11 (T-0809; AC-H02).
- **AC5** — The fixture the Acceptance Criteria name: *"Arcade Groups from one through carousel transition"* — a Collection grown
  from one work past the carousel threshold and back, on the Mac, iPad and iPhone; interop tests for `setFeatured`; CI green (A15).

## Not in this Sprint

Ordering a Collection's members by a key; the sky's light on the carousel (S8); Export / Import Collection… (S4); the Reader (S5);
saving which Hall Groups are open; a setting for the thresholds; the Linux presenter (R4).

## Build order

1. [T-0806] `featured` in `ArcadeArrangement` and `HallStore`, `setFeatured`, normalization, inverses that carry it, core tests.
2. [T-0807] `GroupPresenter` (a new `Inkwyn/Views/GroupPresenter.swift`, in `project.pbxproj`): the three modes, rotation, the
   transition, VoiceOver, Reduce Motion.
3. [T-0808] the Arcade: `ArchView` hosts the presenter; the width cap; drops; Find… turns and restores.
4. [T-0809] the Hall: the open Group's band. Then the live pass, with the TU-20 thresholds tuned in it.

## Progress

- 2026-12-07 — Planned (user, 2026-12-07: *"Plan S3"*). IDs from `next-id.py`: SP-269, T-0806–T-0809.
- 2026-12-07 — ✅ Q1–Q12 ruled as recommended (user, 2026-12-07: *"As recommended"*).
- 2026-12-07 — 🟡 Activated (user, 2026-12-07: *"Implement SP-269"*); T-0806–T-0809 in Task-active.
- 2026-12-07 — Built. ctest **982/982** (new: one Hall, one Arcade case); Mac interop **436/436** (new: `hallGroupFront`,
  `collectionFront`, `GroupPresenterGeometryTests` ×2); iOS **41/41**. visionOS still fails only in files this Sprint did not touch
  (`EditorView.swift`, `ManuscriptUITextView.swift`, and `KeepView.swift`'s `DestinationSwipe`, already in `HEAD`). Linux is another Epic's; CI runs when pushed (nothing pushed yet). ⚠️ Nothing has been looked at on screen: the ring's look, the turn's feel and the thresholds are the live pass's.
- TU-20 values as built (`GroupTuning`): onset 30 %, release 38 %, four covers each side, 36° between covers, the back raised 10 % of
  a cover and drawn at 55 % size and 40 % opacity. The Hall's band covers are as tall as a grid cell's cover, at most 330 pt.

- 2026-12-07 — ✅ D1 accepted (user, 2026-12-07: *"Accept D1.  Fix the visionOS build.  Linux comes in another Epic.  Nothing was pushed yet, so CI hasn't run."*); the visionOS build to be fixed in this Sprint.

- 2026-12-07 — [I-0394] added and fixed: the visionOS app builds (two engine stubs, iOS-only swipe and haptics, the Inspector column left out on visionOS, one body split for the type-checker). Mac interop 436/436, iOS 41/41, `scripts/check-*.sh` pass.
- 2026-12-07 — ✅ Live pass steps 1–12 on the Mac, iPad and iPhone (user, 2026-12-07: *"Live Pass steps 1-12 pass on Mac, iPad and iPhone."*); no threshold changed, so TU-20 stays as built. T-0806–T-0809 → `Task-unverified.md`.
- 2026-12-07 — ✅ Q13–Q19 ruled as recommended (user, 2026-12-07: *"As recommended"*).
- 2026-12-07 — Findings built: [T-0810] the wipe, [I-0395] the image work (core), [T-0811] bulk add and [T-0812] into one Collection
  (app only; the core unchanged). ctest **983/983** (new: the image case); iOS **41/41**; visionOS builds. Mac interop **439/439**
  (new: `ArcadeBulkInteropTests` — folders and order, bulk into a new Collection, a PNG as a work). ⚠️ Nothing seen on screen.
- 2026-12-07 — Zero warnings (user, 2026-12-07: *"please address the goddamn compiler warnings.  no warnings are acceptable at this stage of development."*):
  the Arcade's drop used the deprecated `NSItemProvider.loadItem` (now `dropDestination(for: URL.self)`); the Mac app and
  `InkwynInteropTests` link `AppIntents` (`OTHER_LDFLAGS`), so the App Intents metadata step no longer warns that it found no
  dependency (iOS already had one). Clean builds of the Mac, iOS and visionOS apps and tests, and the core: no warnings. ctest 983/983,
  Mac interop 439/439, iOS 41/41.
- 2026-12-07 — ✅ Live pass steps 13–21 on the Mac, iPad and iPhone (user, 2026-12-07: *"Live Pass steps 13-21 pass on Mac, iPad and iPhone."*). T-0810–T-0812 → `Task-unverified.md`.
- 2026-12-07 — ✅ **Closed** (user, 2026-12-07: *"Verify and close"*): T-0806–T-0812, I-0394, I-0395 ✅ Verified and archived.

## Deviations — ✅ D1 accepted (user, 2026-12-07: *"Accept D1.  Fix the visionOS build.  Linux comes in another Epic.  Nothing was pushed yet, so CI hasn't run."*)

| # | Ruled | Built | Why |
|---|---|---|---|
| **D1** | Q7: on read, a featured work no longer in its Group gives the front to its neighbour. | **The Hall** does (`hall.json` keeps the Group's members, so the old order is known). **The Arcade** does whenever a Collection op removes it, but a Collection changed *outside* an op (another device, through the World) cannot tell who its neighbour was: there, the front is forgotten and the first member shown. | `arcade.json` does not keep a copy of each Collection's members, and keeping one only for this would be a second source of membership. |

## Live pass (Mac, then iPad and iPhone) — ✅ steps 1–12 pass on all three (2026-12-07)

1. A Collection grown one work at a time: side by side, then overlapping at the arch's widest, then (below about 30 % showing) a
   carousel — one continuous motion, the arch no wider than the window. Removing works brings it back to overlap only above about 38 %.
2. On iPhone and in a narrow Mac window, no arch is wider than the screen; the carousel comes sooner.
3. The carousel: covers upright, the front centred and full size with a shadow, at most nine drawn, the back smaller, dimmer and higher.
4. Turning: drag on the ring (not on the front cover), a sideways trackpad or wheel scroll on the Mac, a click or tap on a back cover,
   ← / → after clicking the ring; each snaps to a cover. A vertical scroll over a carousel still scrolls the Arcade.
5. Dragging the front cover still lifts it (Move / Copy / Cancel); back covers have no menu and cannot be dragged.
6. Quit and reopen: each carousel has the same work in front. ⌘Z does not undo a turn.
7. Drop a work into a carousel: it goes after the front and comes to the front; ⌘Z takes it out and puts the old front back.
8. Remove the front work from its Collection: the next comes to the front (the previous, if it was last).
9. Find…: stepping to a match in a carousel turns it there; Escape turns it back.
10. VoiceOver: the front cover reads *"…, 3 of 24"*; swipe up / down turns the carousel; the front's actions are there.
11. Reduce Motion: turning and the change to and from a carousel are cuts.
12. The Hall: an open Group that fits one row opens as before; a larger one opens as one band through the presenter. Its front cover
    reads, has its menu and drags out; Find… turns it; its front is kept across quitting. A closed Group is unchanged.

## Live-pass findings — 2026-12-07 (user, 2026-12-07: *"I have a couple of findings that will need to be addressed first."*)

1. **The swipe should wipe** (user, 2026-12-07: *"…I would prefer if the transition from Arcade to Hall, Hall, to Arcade, Hall to Keep, and Keep to Hall when transitioning via two fingered swipe, be a sideways wipe transition in the appropriate direction instead of a fade out/in as it does currently.  Keep fade out/in when selecting the target from the target menu."*) → [T-0810], ✅ built: a sideways wipe in the swipe's direction; the menu still fades.
2. **Scans and many files** (user, 2026-12-07: *"…I need to be able to bring in png or jpg as a single page document.  They may also be many many PDFs (say hundreds of files from a compiled sheet music library).  IT would be advantageous if I could do a \"bulk add\" and it would also be nice if I could add all the files in a particular add operation into a single group automatically."*) Also: *"I might want to \"pre-organize\" them into a single group or a multi-book series."* → [I-0395]
   (an image is read as Markdown today), [T-0811] (bulk add), [T-0812] (into one Collection). Questions below.

### Live pass for the findings (Mac, then iPad and iPhone) — ✅ steps 13–21 pass on all three (2026-12-07)

13. Two-finger swipe Arcade ↔ Hall ↔ Keep: the next slides in from the side the fingers move toward, the old one leaves by the other;
    choosing from the destination menu still fades. Reduce Motion: neither animates.
14. Add a Work… with one PNG or JPEG: the old sheet, the image as its cover, *Image*; it opens as an image work (no text). A very
    wide or tall scan fills its cover, clipped, within 1.6 : 1 to 1 : 2, and never spills onto its neighbours.
15. Add a Work… with several files, or a folder: the bulk sheet lists each with its title and kind, marks those already in the Arcade
    and those that cannot be read; *Book 2* before *Book 10*; a sub-folder's files are there, hidden files are not, a `.scriv` is one.
16. **Add**: the sheet closes, *Adding n of m…* with **Stop**; arches appear in steps; the Arcade stays usable. Stop: those added stay.
17. A file that cannot be read is listed at the end, never silent.
18. **Put them in → A new Collection** (named for the folder): one Collection, in file order; ⌘Z undoes the Collection (the works stay
    in their own arches).
19. **Put them in → an existing Collection**: they join it at its end; ⌘Z takes them out.
20. *Skip works already in the Arcade* on: no copies, but those skipped join the Collection; off: copies are added.
21. Dropping files or a folder from the Finder (Files on iPad) onto the Arcade does the same as choosing them.

### Questions — ✅ Q13–Q19 as recommended (user, 2026-12-07: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q13** | **This Sprint or the next.** | **This Sprint**, before its close, as you asked: T-0810 is built; I-0395, T-0811 and T-0812 follow, then a short live pass of their own. They touch Add a Work…, not the presenter. |
| **Q14** | **An image as a work** (I-0395). | **PNG and JPEG** (and GIF, which the core already knows as a cover) become an `image` work: the file kept as the original, **itself the cover**, its title the file's name, its size and pixel dimensions recorded, never read as text. The Reader (S5) shows it as one page. **Several images are several works**: joining scanned pages into one work is not offered (a PDF of the scans does that). HEIC and TIFF wait (the core cannot read them without the platform). |
| **Q15** | **When the bulk sheet appears.** | Whenever **more than one** file is chosen (or a folder, Q19). One file keeps today's sheet, with its preview and editable title. |
| **Q16** | **What the bulk sheet shows and does.** | One sheet: **"Add 214 Works"**, a list of every file with the title found (the document's own, else the file's name), its kind, and a mark for *already in the Arcade*, *protected*, or *cannot be read*. **Skip works already in the Arcade** is on by default. **Add** closes the sheet and adds them **in the background**, a progress line on the Arcade (*"Adding 37 of 214…"*) with **Stop** (those added stay). Each reaches the front of the Arcade as it is added (S2 Q3); the arches reload in steps, not once per file. Titles are not edited in the sheet (Get Info… afterwards). Failures are listed at the end, never silent. |
| **Q17** | **Into one Collection** (T-0812). | The sheet's **Put them in**: *Their own arches* (default), *A new Collection* named — by default — the folder's name, else the first title, or *An existing Collection* (a menu). In the Collection they go in **file-name order, numbers counted as numbers** (*Book 2* before *Book 10*), so a numbered series arrives in order; works already in the Arcade that were skipped are **added to the Collection too** (they are what you chose). Making and filling the Collection is **one Undo**; the admissions are not undoable (S1), as now. |
| **Q18** | **A multi-book series.** | **A Collection is the series**: named, ordered, its order yours to change by drag. No separate *series* kind and no *Book n of m* numbering now; if numbering matters later (for sorting by it, or showing it on the cover), it becomes a metadata field then. |
| **Q19** | **Choosing a folder, and dropping files.** | **Add a Work…** lets you choose **folders** as well as files: a folder brings in every file inside it, sub-folders too, hidden files skipped (a Scrivener project inside is one work, as now). **Dropping** files or folders from the Finder (or Files on iPad) onto the Arcade does the same. PDFs are read (facts and first page) off the main thread, one at a time, so hundreds do not stall the Arcade. |


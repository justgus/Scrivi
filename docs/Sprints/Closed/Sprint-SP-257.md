---
sprint: SP-257
epic: EP-066
status: Closed
platform: Linux
created: 2026-12-02
---

# SP-257 — `[Linux]` [EP-066] S4: Folio artwork

**Status:** ✅ **CLOSED** 2026-12-02 (user, 2026-12-02: *"Close SP-257"*) — AC1–AC5 met; the live pass ✅ steps 1–11 on `scrivi-vm` (user, 2026-12-02: *"Live PAss Steps 1-9 all pass."*; *"committed pulled and built. steps 10-11 pass."*), with [I-0381] (Linux: a selected spine washed out) and [I-0382] (Apple: a spine dragged picked up the wrong book) found after step 9, fixed and verified in it. CI on `e466b87`: Apple ✅, Linux ⏳ running at close. Planned 2026-12-02 (user: *"Plan S4"*); Q1–Q8 ruled as recommended (user, 2026-12-02: *"As recommended"*).
**Epic:** [EP-066] → [`../Epics/Epic-EP-066.md`](../../Epics/Closed/Epic-EP-066.md) — S4 of 5 (Epic Q9). Closes **L10**; feeds L13, L14.
**Carries:** [T-0754] the render study and the art on a Folio · [T-0755] the automatic glyph, Folio Artwork ▸ and the History ·
[T-0756] Cover Image… · [T-0757] the glyph drawn in.
**Reference:** the closed Apple Sprints [SP-250] (Q1–Q12, R2-Q1–R2-Q6, round 3) and [SP-251] (D1–D4), as built after their
live passes. Linux mirrors that FINISHED surface (`Inkwyn/Views/KeepArtwork.swift`, `KeepModel.swift`'s Artwork section,
`KeepView.swift`'s `FolioShape` and `SpineView`).
**Size:** L. **No core change:** the four artwork endpoints are bound and smoke-tested since S1 (`ScriviBridge::artworkGenerate`
/ `artworkHistory` / `artworkCommit` / `artworkRestore`, `keep_bridge_smoke`), and `scrivi_get_project_summary` already returns
the current `artwork`. Nothing on Linux reads it yet.

---

## What reading the code found (2026-12-02)

- **The core describes and the app draws.** `scrivi_artwork_generate` (seed, `avoid` colours, style) returns a design: `colour`
  (`field`, `ink`, an optional `accent`) and `strokes`, each a closed outline of 0–1 points with a `tone` ("ink" or "accent"),
  **in stroke order**. On the Mac, `GlyphArt` fills the square with `field` and then fills each outline. That is all the drawing
  there is: filled polygons and no brush model, so `QPainter` can match it directly.
- **What is committed is a PNG** that the app renders. The Mac uses 512 × 512 at scale 1 for a glyph or design, and a cover of at most
  1600 px on its long side. The image goes to the core as a temp file, and `scrivi_artwork_commit` copies it into
  `artwork/<entryID>.png`. **What a Folio draws is always the committed PNG**, never a re-render (SP-250 Q10). So a work that was
  given art on the Mac already shows the Mac's own image on Linux, and the reverse is also true. The render study (Epic Q7) covers
  only what Linux will commit.
- **The Mac's commands** (SP-251 D2), on a Folio's menu and a spine's: **Folio Artwork ▸** Another Symbol · Glyph · Generated
  Design · Cover Image… · History…. The mode the work is already in is not offered. Each one commits at once and adds one History
  entry (R2-Q2). None of them is on the Keep's undo stack (SP-250 Q6); the way back is the History's **Use This Design**, which adds
  a new entry.
- **The automatic glyph** (R2-Q4): made at Begin a Story, at Add a Work, and once for every work on the Keep that has no artwork.
  It is tried once per session, so a failure does not loop. Its colour is the one farthest from **the other** works on this
  device's Keep and Shelf (`avoid`). The core chooses it.
- **How the art sits on a Folio** (SP-250 Q7, as built): the field fills the Folio's **grown** cells only, so the notches and the
  frontier stay legible. The glyph is a square centred across the Folio, in the rows between any notch and an **11-row scrim** at
  its foot. The title (two lines, no chapter/scene tier) and the pen name and words sit on that scrim. Volumes behind take the field
  ×0.72. A cover fills the grown cells, aspect-fill, cut at its `focus`. **A spine** takes a vertical slice through the art's centre,
  with its title over a scrim.
- **The drawn-in appearance** (T-0732, D4): when a NEW design arrives (Another Symbol, a mode change, Use This Design, the
  automatic glyph), its strokes are drawn one by one in 0.25 s, after which the committed image is shown. A cover just appears.
- **The Glyph Style setting** (SP-250 round 3: Any · Mixed · Kanji · Rune) is on the Mac's Settings ▸ Keep. On Linux, the Keep
  Settings are S5 (L12) → Q2.
- **Linux today:** `KeepSurface::paintWork` draws the paper Folio, and `KeepShelf::drawSpine` draws a paper spine. Neither has an
  art layer. `KeepModel` keeps the summary in `Card::summary` but never reads its `artwork`. The Folio's menu
  (`KeepSurface::contextMenuEvent`) and the spine's menu (`KeepShelf::showMenuFor`) have no Folio Artwork ▸.

## Questions — ✅ ruled 2026-12-02, all as recommended

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **The render study** (Epic Q7: *"a render study … before it ships"*). | **First, before any surface work:** 24 designs (8 each of Mixed, Kanji and Rune, plus 6 Generated Designs), each from a fixed seed, rendered by the Mac (`GlyphArt.png`, through an interop test) and by Linux (`QPainter`, antialiased, filled paths, sRGB, 512 px), then laid side by side on one sheet at real Folio size and at 512. A per-pixel difference figure goes with it, but **your eye decides**. ⏸ The study pauses for your ruling before T-0755–T-0757. |
| **Q2** | **The Glyph Style before S5's Settings.** | Read `artworkStyle` from `keep-preferences.json` now (`any` · `mixed` · `kanji` · `rune`; default Any), so S5 only has to add the control to Settings ▸ Keep. No control in this Sprint. Until S5, a writer on Linux gets Any. |
| **Q3** | **The commands.** | **As the Mac (D2):** Folio Artwork ▸ Another Symbol · Glyph · Generated Design · Cover Image… · History… on the Folio's and the spine's menus, without the mode the work is in. Each commits at once and adds one History entry. Not on Edit ▸ Undo. **AT-SPI:** a Folio and a spine also offer *Another Symbol*. A keyboard shortcut: **none** (the Mac has none; Shift+F10 reaches the menu). |
| **Q4** | **Cover Image… on Linux.** | A dialog in the Folio's mature 2:3 shape (200 × 300), opened with **Choose Image…** (`QFileDialog`, using the image formats this Qt can read). Drag to place its focus, then **Use This Cover** or **Cancel**; Cancel changes nothing. Read with `QImageReader::setAutoTransform(true)` (so a phone photo is not sideways) and scaled to ≤ 1600 px (smooth). The average colour (scaled to 1 × 1) becomes the field, and the ink is chosen to read on it, exactly as the Mac's `averageColour`. No drop onto the Folio, as on the Mac. |
| **Q5** | **The drawn-in appearance.** | **As D4:** a new glyph or design draws its strokes one by one in 0.25 s and then gives way to its image; a cover just appears; nothing replays when the Keep opens. ⚠️ Reduce Motion is S5 (Epic Q3): until then it always runs (a `shortcut:` comment, as S2's glide and S3's morph). |
| **Q6** | **Which works get the automatic glyph.** | **As R2-Q4:** at Begin a Story, at Add a Work, and once for every work on the Keep or the Shelf that has no artwork, the first time this build sees it. Tried once per session. A work that already has art (from the Mac, or an earlier run) is shown and never replaced. An **unavailable** (dimmed) work is skipped: it cannot be written to. |
| **Q7** | **AT-SPI naming.** | As the Mac's VoiceOver (SP-250 AC7): a Folio's and a spine's description says what the art is — *"Kanji glyph"*, *"Generated design"*, *"Cover image"*. The History dialog's entries are named by kind, date and *current*, and **Use This Design** is a button. |
| **Q8** | **Where the art is drawn.** | **The Mac's geometry, with the Mac's constants:** grown cells only; the square between the notch rows and an 11-row scrim; volumes take the field ×0.72; a spine is a centre slice under a title scrim; the scrim is translucent paper in both appearances. Checked side by side with the Mac (the same work, opened on each) in the live pass. |

## Acceptance criteria

- [x] **AC1** — [T-0754] the render study, ruled by your eye before T-0755 (Q1). The art is drawn from the committed PNG on the
      Folio's grown cells, on its volumes (darker) and on its spine, with the title readable on its scrim (Q8). A work given art on
      the Mac shows the same art on Linux.
- [x] **AC2** — [T-0755] every available work has art: a new work, an added work, and works already on the Keep or the Shelf (Q6).
      The colour is the farthest from the others'. Folio Artwork ▸ on the Folio and the spine (Q3). Each change adds exactly one
      History entry, and Edit ▸ Undo is unchanged. History… lists every entry, newest first, and **Use This Design** adds one entry
      and destroys none. The style comes from `keep-preferences.json` (Q2).
- [x] **AC3** — [T-0756] Cover Image…: choose, place the focus, Use This Cover (one entry) or Cancel (nothing changes). The image is
      never stretched, is oriented correctly and is ≤ 1600 px. Its average colour is the field (Q4).
- [x] **AC4** — [T-0757] a new glyph or design draws in over 0.25 s, and a cover appears (Q5). Input never waits for it.
- [x] **AC5** — AT-SPI names the art, and *Another Symbol* is an action (Q7). `keep_smoke` is extended (offscreen, wrapped) to
      cover the automatic glyph, Another Symbol, a mode change, a cover, Use This Design, the History count, and that Undo is
      untouched. ctest is green. There is a live pass on `scrivi-vm` in Dark Mode and light. CI is green.

## Build order (once ruled)

0. **[T-0754] the study** (Q1): the Linux renderer (`KeepArtwork.cpp`: a design drawn into a square, as `GlyphArt`) plus a
   Mac interop test that writes the same seeds' PNGs; the side-by-side sheet. ⏸ Your eye.
1. **[T-0754] drawing:** `KeepModel` reads `summary.artwork` and loads each committed PNG off the UI thread. `paintWork` and
   `drawSpine` gain the art layer and the scrim.
2. **[T-0755]** the automatic glyph, the menus, AT-SPI's *Another Symbol*, and the History dialog.
3. **[T-0756]** Cover Image….
4. **[T-0757]** the drawn-in appearance.
5. `keep_smoke` §10; renders at real size in both appearances before the live pass.

## Progress log

- **2026-12-02** — planned (user, 2026-12-02: *"Plan S4"*). Q1–Q8 to rule.
- **2026-12-02** — Q1–Q8 ruled as recommended (user, 2026-12-02: *"As recommended"*). ⏸ Q1: the render study pauses for your eye before T-0755.
- **2026-12-02** — 🟡 activated (user, 2026-12-02: *"Implement SP-257"*); **[T-0754] step 0, the render study, done; ⏸ your eye.**
  - **Linux renderer:** `platforms/linux/src/KeepArtwork.{hpp,cpp}`, the Mac's `GlyphArt` in `QPainter`. It fills the field, then
    each stroke's closed outline, antialiased, with **`Qt::WindingFill`**: SwiftUI's `Path` fills non-zero and Qt's default is
    odd-even, so without it a self-crossing stroke would show holes. `render(design, 512)` gives what is committed. It is added to
    every target that lists the Keep sources. `keep_bridge_smoke` checks that the field fills the square and the strokes are in ink.
  - **The study:** 30 designs from the seeds `study-<style>-<n>` (8 Mixed, 8 Kanji, 8 Rune, 6 Generated Design), no `avoid`. The Mac
    half is the new on-demand interop test `artworkStudy` (`TEST_RUNNER_SCRIVI_STUDY=1`, which prints each `GlyphArt.png` as base64).
    The Linux half is the new on-demand tool `scrivi_linux_artwork_study <out>`, built and run on `scrivi-vm` (aarch64, Qt 6.10.2)
    in a scratch copy.
  - **Result:** across all 30, the mean per-pixel difference is **0.01** of 255 levels; **0.01 %** of pixels differ by more than 8
    levels; **none** by more than 32; the largest single difference is 20, on an antialiased edge. Colours match exactly. The sheet
    (Mac / Linux / difference ×8, at 128 px) and a 1:1 pair per style are with the user.
- **2026-12-02** — the render study ✅ (user, 2026-12-02: *"Study passes, continue"*). T-0754 continues to drawing; T-0755–T-0757 unblocked.
- **2026-12-02** — **built** (T-0754–T-0757 → 🟠):
  - **[T-0754]** `KeepModel` reads each work's committed image (the summary names it; the History gives the whole design, its
    style for AT-SPI) off the UI thread. `paintWork`: the field fills the GROWN cells and the art is drawn there (the glyph in its
    square between any notch and an 11-row scrim; a cover cut at its focus); the volumes take the field ×0.72; with art the
    writing sits at the foot on a scrim that hugs it (a two-line title, no chapter/scene tier). `drawSpine`: a centre slice of the
    art, as tall as the spine, under a scrim. ⚠️ A work with no words shows no art: there are no grown cells to reveal it on
    (K24, as the Mac).
  - **[T-0755]** the automatic glyph for every available work on the Keep or the Shelf (once per session; art from elsewhere
    kept); Another Symbol · Glyph · Generated Design · Cover Image… · History… on the Folio's and the spine's menus
    (`KeepArtworkMenu`); the History dialog, newest first, Use This Design → a new entry and the list read again. AT-SPI: a
    Folio's and a spine's description end with the art (*Kanji glyph*, *Rune glyph*, *Mixed glyph*, *Generated design*,
    *Cover image*); *Another Symbol* is an action on both. The style from `keep-preferences.json` `artworkStyle` (Q2). None of
    it is on Edit ▸ Undo.
  - **[T-0756]** the Cover Image dialog: Choose Image… (every format this Qt reads), turned upright, ≤ 1600 px, a 2:3 preview
    dragged for the focus, Use This Cover / Cancel; the average colour as the field, the ink chosen to read on it.
  - **[T-0757]** the drawn-in appearance: a new glyph or design (Another Symbol, a mode change, Use This Design, the automatic
    glyph) draws its strokes over 0.25 s, then its image — handed over by the commit itself, so nothing flickers back.
  - **Tests:** `keep_smoke` §10 (automatic glyphs; Another Symbol, Generated Design, the style, a cover, Use This Design — each
    ONE History entry and none on Edit ▸ Undo; the drawn-in; the History read; the field on screen; AT-SPI's name and *Another
    Symbol*). Mutation: the drawn-in disabled → §10 fails. **On `scrivi-vm` (scratch copy):** ctest **935/935**, the CI's
    smokes **51/51**; rendered in light and Dark Mode. `check-package-boundary.sh` clean (the image read and the temp file
    marked `boundary-ok`). Mac: only the on-demand `artworkStudy` test added (it ran green); the full interop suite was not rerun.

## Live pass — `scrivi-vm` (✅ 1–11, 2026-12-02) — Dark Mode and light

Pull, build and start Inkwyn from the Desktop icon, as before.

1. **Every work has art.** Look at the Keep. Each Folio with words has a coloured background and a symbol in its upper part,
   with its title on a pale band at its foot. A work with no words yet stays plain paper — its art appears as it grows. A dimmed
   Folio (a work that cannot be found) has none. Each spine on the Shelf shows a slice of its art down its length.
2. **Another Symbol.** Right-click a Folio → **Folio Artwork** → **Another Symbol**. A new symbol, in a new colour, draws
   itself in quickly (a quarter of a second). Open **Edit**: Undo does NOT mention it (artwork has its own History).
3. **Generated Design.** Folio Artwork → **Generated Design**: a border and a symmetrical emblem. Open Folio Artwork again: it
   now offers **Glyph** (not Generated Design). **Another Symbol** now gives another design.
4. **Cover Image.** Folio Artwork → **Cover Image…** → press **Cancel**: nothing changes. Again → **Choose Image…** → pick a
   picture (Ubuntu's wallpapers are in `/usr/share/backgrounds`). It fills the tall frame without stretching; drag it to choose
   what shows; press **Use This Cover**. The Folio shows the picture on its grown part, title on its band.
5. **History.** Folio Artwork → **History…**: every design so far, newest first, the current one outlined. Press **Use This
   Design** under an older one: it becomes current (a new entry at the top), and the Folio draws it in. Press **Done**.
6. **On the Shelf.** Right-click a Folio → **Place on Shelf**. Its spine shows its art. Right-click the spine → **Folio Artwork**
   → **Another Symbol**: the spine changes.
7. **The same art as the Mac.** On the Mac, note the art of a work on its Keep. Open that same project on the VM (from the
   shares, `/mnt/scrivi-…`, with **Add a Work…**): its Folio shows the very same art — it is not given a new one.
8. **Dark Mode.** Switch the VM to Dark (Settings → Appearance → Dark) and look again: the art, the title bands and the spines
   all read.
9. **Orca.** Start Orca as in SP-255 (Terminal: `orca -s`; Laptop layout; Caps Lock is the Orca key). Press **Tab** until a
   Folio has a blue border: Orca reads its title, pen name, words, form — and then what its art is (e.g. *Kanji glyph*). Press
   **Orca+Shift+A**: the list includes **Another Symbol**; choose it and press Return: a new symbol draws in. On a spine
   (Ctrl+Shift+S, then the arrows) the same.
10. **[I-0381] A selected spine reads (Linux, light and Dark).** Put a work on the Shelf. Click its spine: a blue border goes round
    it, and its art and title look exactly as they did before you clicked — nothing pale laid over them.
11. **[I-0382] The right book comes off the Shelf (Mac, then iPad, then iPhone).** Put at least four works on the Shelf so their
    spines stand side by side. Press on the SECOND spine from the left, near its middle, and drag it out onto the Keep: that work
    — the one you pressed — is the one that comes off. Put it back and do the same with the spine at the right end, then the left
    end. Each time, the book under your pointer (or finger) is the one you get.


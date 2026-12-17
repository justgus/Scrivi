---
sprint: SP-284
epic: EP-069
status: Closed
platform: Linux
created: 2026-12-13
---

# SP-284 — `[Linux]` [EP-069] S1: the Arcade on Linux — the binding, the destination, arches and Collections read-only, Add a Work…, Get Info…

**Status:** ✅ **CLOSED** 2026-12-14 (user, 2026-12-14: *"Close now"*); all 10 live-pass steps ✅ on Linux (user, 2026-12-14: *"SP-284 Live Pass passes all Steps (1-10)."*). ⚠️ Closed while CI on `adf0566d` was still running. Was 🟡 **ACTIVE** 2026-12-13 (user, 2026-12-13: *"Activate and implement"*). Planned 2026-12-13 — created with EP-069's activation (user, 2026-12-13: *"Activate EP-069 and plan S1"*). ✅ **Q1–Q8 ruled as recommended** (user, 2026-12-13: *"As recommended"*).
**Epic:** [EP-069] → [`../Epics/Epic-EP-069.md`](../../Epics/Closed/Epic-EP-069.md) — S1 of seven (Epic Q9). Closes **LA1–LA3**; feeds LA15.
**Carries:** [T-0860] the Arcade binding · [T-0861] the Arcade surface: arches and Collections, read-only · [T-0862] Add a Work…,
one file and many · [T-0863] Get Info….
**Reference:** the finished Mac Arcade as EP-064 left it (`Inkwyn/App/ArcadeModel.swift`, `Inkwyn/App/ArcadeDocuments.swift`,
`Inkwyn/Views/ArcadeView.swift`), and the rulings of [SP-267] (the World, admit, metadata, covers) and [SP-268] / [SP-269] (arches,
Add a Work… for many). Linux mirrors the FINISHED surface (Epic, *Authority*), not SP-267's first version.
**Precedent:** [SP-276], the Linux Hall's S1 — bind everything first, one surface, a headless smoke per Task.
**Size:** L — no core change; one new painted widget (`ArcadeSurface`), three dialogs, one new Qt module (Q2).

---

## What reading the code found (2026-12-13, `main` at `6ada0df7`)

1. **The core has 26 Arcade endpoints, and Linux binds none** (`scrivi.h:900–1036`): the World and its works (`admit`, `list`, `get`,
   `update`, `set_cover`, `remove`, `restore`, `history`), Collections (`collections`, `collection_apply`), the arrangement
   (`arrangement`, `arrange`, `find`), packages (`export_collection`, `import_collection`, `associate`), reading (`open`,
   `set_reading`), marks (`marks`, `mark_apply`, `link`, `mark_links`, `mark`, `quotation`) and the sky (`sky`, `sky_places`).
   `hall_bridge_smoke` is the pattern for a binding test. Each call finds or makes `<appSupport>/Arcade.inkwynworld` (LA1).
2. **The Arcade is a placeholder:** `LandingWindow` shows the skeleton page for `Destination::Arcade` — its glyph, *"The Arcade"*,
   *"Add a Story"* (`LandingWindow.cpp:48`, `:94`). The Hall replaced its skeleton the same way (`:116`, `:263`).
3. **⚠️ A PDF's facts and cover come from the platform.** The core reads no PDF: the Mac reads its title, author, subject, keywords,
   pages and encryption, and renders its first page as the cover, then passes them to `arcade_admit` (`{pdf, coverPath}`,
   `ArcadeDocuments.swift`). Linux has no PDF module yet: Epic Q2 brings **Qt PDF** for the Reader in S5. Without it, a PDF added in
   S1 would be kept with its file name for a title and a generated cover, and nothing later fills them in → Q2.
   **`qt6-pdf-dev` is packaged for both:** Ubuntu 24.04 (CI) has 6.4.2, `scrivi-vm`'s 26.04 has 6.10.2 (checked 2026-12-13).
4. **The Mac's arches** (`ArcadeView.swift:21–600`): rows that wrap to the width, each row's arches on one baseline and centred; an
   arch is two piers, a round head and a keystone (`ArchShape`), its measures by spacing (`ArchMetrics`: covers 100 / 120 / 140 pt
   high); covers in their own proportions (2:3 when generated, clamped 0.5–1.6); a plate under it with the Collection's name and a
   second line, or the work's title. A Collection's covers go through **the Group presenter** (`GroupGeometry`: side by side, then
   overlapping, then a carousel) — S3's, moved into the core then (Epic Q4) → Q3.
5. **The stone is lit by the sky** (`arcade.lighting`, from `scrivi_arcade_sky`) — S7's. Before the sky the Mac used
   `ArcadeLighting()`'s defaults → Q4. **The Weave** is the Keep's, seeded by the works shown (`refreshGround`, Mac Q14), as the
   Linux Hall's `HallGround` already does with the Hall's editions.
6. **Covers are decoded once, off the main thread** (I-0411): a cover's view never reads the disk. A generated cover is the
   `artwork_generate` design for the work's seed with its title and first author beneath; Linux already renders a design
   (`KeepArtwork::render`, `KeepModel.cpp:1112`).
7. **Add a Work…** (`ArcadeModel.swift:246–432`, `ArcadeView.swift:751–920`): one file → a sheet that previews first
   (`admit {preview}`: title editable, what was found, *Protected*, *Already in the Arcade* → Add Again), then adds; several files or
   a folder → one sheet for all (each previewed in turn; skip works already here; *their own arches / a new Collection / an existing
   one*; Stop keeps those added; failures listed after). A folder brings everything inside, hidden files skipped, a `.scriv` as one
   work, in file-name order with numbers counted as numbers.
8. **Get Info…** (`ArcadeView.swift:921–1132`): every field editable (contributors with roles, identifiers with schemes), the cover
   (Choose an Image…, Generate Another, Use the Book's Own Cover), the file's facts, and its History; Save writes one `update`.
   Not on the undo stack — its History is the record (Mac Q11).

## Questions — ✅ ruled as recommended (user, 2026-12-13: *"As recommended"*)

| # | Question | Recommendation |
|---|---|---|
| **Q1** | **How much to bind** (finding 1). | **All 26 in S1**, each through `ScriviBridge`, with `arcade_bridge_smoke` (as [SP-276] Q1): the porting order's first layer, done once; S2–S7 then only use them. |
| **Q2** | **Qt PDF now, not in S5** (finding 3). | **Yes: bring Epic Q2's Qt PDF into S1** (`Qt6::Pdf` only; `PdfWidgets` stays S5's). `QPdfDocument` reads a PDF's title, author, subject, keywords, page count and whether it is locked, and renders page 1 for the cover, so a PDF added on Linux gets what the Mac gives it. `qt6-pdf-dev` joins CI's packages and the rig doc. **Alternative:** add PDFs with the file name and a generated cover until S5 — but those works would stay that way. |
| **Q3** | **Collections before S3's presenter** (finding 4). | **Side by side, then overlapping evenly** once the arch reaches the Mac's maximum inner width (`maxInner`), so a large Collection stays one arch on screen; **no carousel** until S3, which replaces this with the core's geometry. (As the Hall's S1 showed Groups side by side, Hall Q3.) |
| **Q4** | **The Ground before the sky** (finding 5). | **The Weave seeded by the works shown** (Mac Q14), at the Mac's default density and activity, honouring Reduce Motion and Rest; **the stone in the Mac's unlit default** (`ArcadeLighting()`'s values, fixed), legible in light and dark. No sky until S7. The Weave's settings come with Settings ▸ Arcade in S2. |
| **Q5** | **The surface** (Epic Q1). | **One painted `ArcadeSurface`** in a scroll area — arches are not a grid, so not a list widget (the Hall's D2) — with the Ground fixed behind it (LA3). Each arch and cover an AT-SPI child, named as the Mac's (*"title, by authors, in Collection, protected"*; a Collection's plate *"name, a Collection of n works"*). Click selects, Ctrl- or Shift-click adds; arrows move between covers; the menu key opens the cover's menu. **Read is S5's**: double-click and Return do nothing yet. |
| **Q6** | **Add a Work… — where and how** (finding 7). | **As the Mac:** the **Add a Story** button at the bottom centre (where the Hall has Tell a Story), files or folders **dropped** on the Arcade, and the empty Arcade's invitation. One file → the preview dialog; several or a folder → the bulk dialog with its three targets. Off the UI thread, the rows filling in as each file is read. Adding cannot be undone (the Mac's words); **the bulk placement into a Collection joins S2's undo stack** when it exists. |
| **Q7** | **Get Info…** (finding 8). | **As the Mac (Q11):** in the cover's menu and Ctrl+I; every field; the three cover choices; the file's facts; the History, newest last, each line in words (*"Title changed from … to …"*). Save writes one `update`; a refusal says why and keeps the dialog open. |
| **Q8** | **Accessibility and tests** (LA15). | Q5's names and keys; every action in a menu. A headless smoke per Task (wrapped, offscreen): `arcade_bridge_smoke` (all 26, refusals included) and `arcade_smoke` (the empty Arcade, an EPUB and a PDF added with their covers, a folder added into a new Collection, the arches' rows and plates, Get Info… saved and its History, AT-SPI names). Both in CI. No motion in S1 beyond the Weave, which Reduce Motion stills. |

## Acceptance criteria

- [x] **AC1** — [T-0860] every Arcade endpoint (26) has a `ScriviBridge` method and a binding test through `scrivi_*`
      (`arcade_bridge_smoke`); a refused call returns its error, never a crash. The Arcade World is made on first use (LA1).
- [x] **AC2** — [T-0861] the Arcade destination replaces the placeholder in the Keep's window: arches in wrapping rows on one
      baseline, each work its own arch, a Collection's works under its plate (Q3), covers in their own proportions, decoded once
      off the UI thread; the Ground and Weave fixed while the arches scroll (Q4); read off the UI thread on each showing; the empty
      Arcade shows its glyph, name, invitation and the Add a Story button (LA3).
- [x] **AC3** — [T-0862] Add a Work… as Q6: an EPUB with its own cover and metadata; a PDF with its facts and first page (Q2); a
      .docx, Markdown, text or image; *Protected* and *Already in the Arcade* said; many files and a folder, into their own arches,
      a new Collection or an existing one; Stop keeps those added; failures listed; no grouping by resemblance (LA2).
- [x] **AC4** — [T-0863] Get Info… as Q7: every field saved in one update with its History; the three cover choices; the History
      shown (LA2).
- [x] **AC5** — Q8's accessibility; a smoke per Task; ctest green on the Mac and on `scrivi-vm`; a live pass on `scrivi-vm`; CI green. ✅ *Ticked at the EP-069 Audit Check (F-1) (user, 2026-12-16: *"Fix as recommended"*): CI on `adf0566d` failed after the close; that failure was [I-0412], fixed in [SP-285] and verified — CI green since.*

## Progress log

- **2026-12-13** — Planned (user, 2026-12-13: *"Activate EP-069 and plan S1"*): findings 1–8, Q1–Q8, T-0860–T-0863 filed in the
  backlog. IDs drawn through `next-id.py`.
- **2026-12-13** — ✅ Q1–Q8 ruled as recommended (user, 2026-12-13: *"As recommended"*). Q2: Qt PDF (`Qt6::Pdf`) comes into S1.
- **2026-12-13** — 🟡 activated (user, 2026-12-13: *"Activate and implement"*); T-0860–T-0863 → `Task-active.md`.
- **2026-12-13** — 🟠 T-0860–T-0863 implemented, not verified. New: `ArcadeSurface`, `ArcadeAdd` (with `Qt6::Pdf`), `ArcadeInfo`;
  `HallGround` takes the Arcade's keys; `LandingWindow` page 3 and Add a Story. `arcade_bridge_smoke` and `arcade_smoke` (§1–§8) added to
  CI. On `scrivi-vm` (`Scrivi-wip`): **all 55 Linux smokes pass** (53 + the two new), guard scripts clean. `qt6-pdf-dev` 6.10.2
  installed on `scrivi-vm`. ⚠️ Not done: the live pass, CI, and the Mac's ctest (no core or Apple code changed).
- **2026-12-14** — ✅ **Live pass: all ten steps pass** on `scrivi-vm` at `adf0566d` (user, 2026-12-14: *"SP-284 Live Pass passes all Steps (1-10)."*). Awaiting CI, then verification and the close.
- **2026-12-14** (after the close) — ⚠️ **CI on `adf0566d` failed**: Add a Work… ordered a folder's files wrongly in the C locale. Filed as [I-0412] and fixed in [SP-285].
- **2026-12-14** — ✅ **Closed** (user, 2026-12-14: *"Close now"*): T-0860–T-0863 ✅ Verified. LA1–LA3 ticked.

## Live pass — ✅ passed 2026-12-14 (on `scrivi-vm`, after your push: `~/Dev/Scrivi`, `build-native/platforms/linux/scrivi_linux`)

`qt6-pdf-dev` is already installed on `scrivi-vm`. Files to try, all in your checkout: `~/Dev/Scrivi/docs/specimens/Scrivi-Typeface-Specimen.pdf`,
`~/Dev/Scrivi/docs/Inkwyn_Revision_0.4/README.md`, and the folder `~/Dev/Scrivi/docs/Inkwyn_Revision_0.4/specification` (three files).
Add an EPUB of your own if you have one.

1. Open the destination menu ▸ **Arcade**. An empty Arcade shows its glyph, "The Arcade" and its invitation over the Weave;
   **Add a Story** is at the bottom centre; Begin and Tell are not.
2. **Add a Story** ▸ choose `README.md`. The dialog shows what it found and its title; change the title and **Add**. It stands in its
   own arch with a generated cover, its title on the plate.
3. **Add a Story** ▸ the same file again: the button says **Add Again**. Cancel: nothing is added.
4. Add the typeface specimen PDF: its title is the PDF's own, and its cover is its first page, in the page's proportions.
5. Destination menu ▸ **Add a Folder…** ▸ `specification`: one dialog reads the three files; choose **A new Collection** (named
   "specification") and **Add 3**. One arch holds the three under a plate with the Collection's name.
6. Drag a file from the Files app onto the Arcade: it is added the same way (the one-file dialog).
7. Click a cover: it is outlined; the Weave answers. Arrow keys move the choice; Shift+arrow adds to it. Scroll if the window is
   small: the arches move, the Weave behind them does not.
8. Right-click a cover ▸ **Get Info…** (or Ctrl+I): change the subtitle, add a contributor as Editor, **Save**. Open it again: they
   are kept, and the History says "Changed contributors and subtitle" above "Added to the Arcade".
9. In Get Info…, **Generate Another**: the cover changes in the dialog and in the Arcade, and the History says "Cover changed".
10. With Orca on, move through the covers: each is read as "title, by author, in Collection", and the plate as
    "name, a Collection of 3 works".

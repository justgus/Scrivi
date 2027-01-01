# EP-054: `[ScriviCore]` **Import & Export** — projects, worlds and manuscripts in and out

**Status:** ✅ **CLOSED** 2027-01-01 (user, 2027-01-01: *"Close EP-054"*) — AC1–AC9 met through sixteen Sprints, all ✅ Closed, the last check (the AO3 paste, [T-0667]) with [SP-315]; CI ✅ on `8c463e19` (ScriviCore, Linux App) and `15089056` (Apple). Audit Check [`Audit-Check-20270101-EP054.md`](../../Audits/Audit-Check-20270101-EP054.md): F-1, F-2 fixed with the close.
**Was:** 🟡 Active 2026-10-24 — S0 ([SP-193]) ✅ closed 2026-10-25; **S1 = [SP-205] ✅ closed** 2026-11-06, **S2 = [SP-206] ✅ closed** 2026-11-09 — created 2026-10-24 (user: *"Lets start planning these features."*). ✅ **Q1–Q9 ruled 2026-11-06, every one as recommended** (user: *"I agree with your recommendations for all nine. I also agree that there should be two sprints."*).
**Codebase:** `[ScriviCore]` is home: the archive, the format writers and readers, behind `scrivi_*` endpoints. Each
platform's File menu / share sheet is its own AC (the [EP-052] precedent; see Q1).
**Goal:** a writer can **bring existing work in**, **take the manuscript out** in the formats they publish in (including
the formatted HTML the fanfic community posts), and **move a whole project, with its world, between machines**, or send
it with a bug report, without losing its history.

**What the code has today (read 2026-10-24):** no project, world or manuscript import/export at all. The only
import/export endpoints are `scrivi_import_external_timeline` / `scrivi_export_project_timeline`, `scrivi_import_asset`
and `scrivi_import_from_inbox`. A scene's text is Markdown (`.md`), so Markdown export is mostly assembly. [EP-032]
(inline object references, backlog) already records an **export gap**: references must resolve on export once they exist.

**Scope (draft):**
- **A — Project archive:** one file holding the whole `.scrivi` package (scenes, sidecars, timelines, assets, settings
  and **the history**), optionally with its bound world(s); opening it creates the project on the new machine.
- **B — Worlds:** a `.scrivworld` travels with the archive or on its own, and binds by world ID on arrival.
- **C — Manuscript export:** Markdown, **formatted HTML** (fanfic), Word `.docx`, PDF, ePub. The whole manuscript or
  chosen chapters/scenes; chapter titles and scene breaks as the writer has them.
- **D — Manuscript import:** Markdown / plain text, Word `.docx`, Scrivener `.scriv`, with headings and breaks mapped
  to chapters and scenes.
- **E — Surfaces:** File ▸ Import / Export on the Mac and Linux; Files and the share sheet on iPad/iPhone.

**Acceptance Criteria (draft):**
- [x] AC1 — A project exported as an archive and opened on another machine reads, edits, undoes and redoes exactly as it
      did (history included), on Mac, iPad and Linux — ✅ **met** ([SP-205] AC3, [SP-206] AC7)
- [x] AC2 — An archive can carry the project's world(s); on arrival the world binds and its objects resolve — ✅ **met** ([SP-205] AC5, [SP-206])
- [x] AC3 — Opening an archive whose project already exists never overwrites it silently (Q4) — ✅ **met** ([SP-205] AC4, [SP-206] AC5)
- [x] AC4 — Export to formatted HTML that pastes and posts correctly on the fanfic sites the user names (Q2) — ✅ **met** ([SP-207]; pasted into AO3 by the user, its preview looks right: [T-0667], [SP-315] A1)
- [x] AC5 — Export to Markdown, `.docx`, PDF and ePub (order per Q5), with chapters, scene breaks and emphasis preserved — ✅ **met** ([SP-207], [SP-208], [SP-213], [SP-214]; the iPad `.docx` pass [T-0669])
- [x] AC6 — Import from Markdown / text, `.docx` and Scrivener, with chapters and scenes mapped and nothing dropped
      silently (what can't be mapped is reported) — ✅ **met 2026-11-18** ([SP-218], [SP-219], [SP-220])
- [x] AC7 — Every format boundary-tested through `scrivi_*`, with round-trip fixtures — ✅ **met 2026-11-18** (every Sprint's boundary tests and fixtures, [SP-205]–[SP-220])
- [x] AC8 — The surfaces on Mac, iPad/iPhone and Linux, each live-passed on its platform — ✅ **met 2026-11-18** (each Sprint's live passes, [SP-215]–[SP-222]; user, 2026-11-18: *"We tested the import/export surfaces on the iPhone already.  YOu can mark that AC as met."*)
- [x] AC9 — ➕ *(2026-11-10, user)* Every export carries the byline — the project's ordered authors — on its title page and in
      its metadata ([EP-058] design Q6); ✅ **unblocked** — [EP-058] S1 ([SP-209]) closed 2026-11-11; EP-054 cannot complete without it — ✅ **met 2026-11-12** ([SP-212]: Markdown, HTML, `.docx`; the same bytes on the Mac and Linux)

**Questions — ✅ all nine ruled as recommended (user, 2026-11-06):**

| # | Question | Ruling |
| - | -------- | -------------- |
| **Q1** | One Epic with a platform AC each (as [EP-052] was ruled), or one Epic per platform (`Epic-GUIDELINES.md`)? | **One Epic**: the formats live in the core and must be identical everywhere; each surface is a small AC. |
| **Q2** | **Formatted HTML for fanfic:** which sites (AO3, FanFiction.net, Wattpad, Tumblr …), and paste into a rich-text box or into an HTML field? | ✅ **Every paragraph becomes its own `<p>…</p>`**; never `<br>` runs, never bare text (user, 2026-10-24: *"it requires specific `<p></p>` tags for each paragraph."*). ✅ **AO3 first, pasted as raw HTML into its text box** (user, 2026-11-09: *"you paste the html tags in the box you use for your submission"* — the writer sees and edits `<p>`, `<br>`, `<em>`, `<strong>` there) — ruled in [SP-207] Q1. |
| **Q3** | **The archive:** a zip with its own extension, history always included? | **Yes:** one `.zip`-based file; history **included** (testers' real histories are the point); world optional, asked at export. |
| **Q4** | **Importing an archive whose project folder name already exists in the chosen folder.** | ✅ **Re-ruled 2026-11-06** (user): treat it like saving over a file — **Cancel** (nothing is extracted), **Rename** (the project folder is unpacked under the new name, as the `dumas-prose` / `dumas-prose-timelines` / `dumas-prose-timelines-history` fixtures already are) or **Replace** (the old project folder and all its files are deleted and the archive's put in its place). The project **keeps its ID** — an ID identifies the work, not the folder (user: *"Project IDs exist so that we can determine if two project folders are copies or versions of one another"*). ⛔ The earlier "copy with a new ID, named … (imported)" is withdrawn. |
| **Q5** | **Order for the alpha.** | Archive + worlds first (testers move work and send you projects); then **HTML** and Markdown; then `.docx`; then PDF and ePub; **Scrivener import last** (the most complex format). |
| **Q6** | **Where each format is produced.** | In the core: Markdown, HTML, `.docx` and ePub (text and zipped XML). **PDF on each platform** from the HTML (PDFKit / Qt's PDF writer): page layout is a platform strength. |
| **Q7** | ➕ *(re-plan 2026-11-06)* **The zip library.** ScriviCore has none (its only dependencies are nlohmann/json and md4c), and the archive, `.docx` and ePub are all zip files. | **miniz**, pinned by FetchContent and compiled straight into the static library as md4c is (one `.c` file, MIT, no system dependency), so `libScriviCore.a` stays the app's single link input on every platform. Alternative: the system zlib + minizip (no zlib on iOS without a bundled copy) |
| **Q8** | ➕ *(re-plan 2026-11-06)* **Where an arriving world goes.** A project's binding records the world's path on the SENDING machine, and a world is a separate package, often shared by several projects. | If a world with the same world ID is already bound or found on this machine, **bind to it and unpack nothing**; otherwise ask where to put it (default: beside the project), unpack it there and `scrivi_relink_world` the binding. Never a second copy of a world the machine already has |
| **Q9** | ➕ *(re-plan 2026-11-06)* **What the archive leaves out.** | **Out:** `.lock` files, `.cache/`, `indexes/`, OS noise (the package spec's §17 list) — all rebuilt on open. **In:** everything else, including `history/` (Q3) and `.git/` when Git snapshots are on (it IS the snapshot history `snapshots/` points at). The open project's write queue is drained first ([EP-052]), so the archive is never a half-written state |

**Re-read 2026-11-06** (user: *"plan EP-054"*): still no project, world or manuscript import/export (`scrivi.h`). ⚠️ **No zip
library in ScriviCore** (→ Q7). The archive's contents are the package as laid out in `Scrivi_Project_Package_Structure_v0_1.md`
— `history/` already lives inside it (§16a, Trade T6, so undo travels by design) and is excluded only from Git (§17). A world
binding holds the sending machine's path (`worlds/`, §11.2) and a world is its own package with its own `.lock`
(`WorldStore.cpp:75`) (→ Q8).
**S1 = [SP-205] (core only, no surface):** `scrivi_export_archive(projectRoot, destPath, includeWorlds)` and
`scrivi_import_archive(archivePath, destFolder, …)` → the unpacked project's root, which the platform then opens; Q4's Cancel / Rename / Replace, Q8's world binding, Q9's contents;
boundary tests through `scrivi_*` with a round trip whose undo/redo replays identically (AC1–AC3 at the core, AC7's first
fixtures). **S2 = [SP-206]** then puts File ▸ Export Archive… / Import Archive… on the Mac, Linux and iPad.

**Sprints** (S3–S7 provisional): **S0 = [SP-193]** (✅ Closed 2026-10-25): fix before the alpha ([I-0306], [I-0313], [I-0202]) and one version everywhere ([T-0622]) · **S1 = [SP-205]** archive + worlds (core, [T-0664]) ✅ Closed 2026-11-06 · **S2 = [SP-206]** archive surfaces (Mac, Linux, iPad, [T-0665]) ✅ Closed 2026-11-09 · **S3 = [SP-207]** Markdown + HTML export ([T-0666], [I-0357]) ✅ Closed 2026-11-09; the AO3 paste → [T-0667] ·
**S4 = [SP-208]** `.docx` export ([T-0668]) ✅ Closed 2026-11-10; the iPad pass → [T-0669] · **AC9 = [SP-212]** the byline ([T-0673]) ✅ Closed 2026-11-12 · **S5 = [SP-213]** ePub ([T-0674]) ✅ Closed 2026-11-12 · **S5b = [SP-214]** PDF ([T-0675]) ✅ Closed 2026-11-13 · **[SP-215]** File ▸ Import / Export, Export ▸ Chapter…, the iPad's timeline ([T-0676]), the formats as submenus ([T-0678]) ✅ Closed 2026-11-13 · **[SP-216]** Linux's start window gets the project window's menu bar ([T-0677]) ✅ Closed 2026-11-13 · **S6a = [SP-218]** Markdown + plain-text import ([T-0679]) ✅ Closed 2026-11-15; Into This Project on the iPad → [T-0680] ✅ Verified 2026-11-18 (in [SP-222], Q5) · **S6b = [SP-219]** `.docx` import ([T-0682]; pugixml and the mapping ruled in [SP-218] Q6–Q7) ✅ Closed 2026-11-17 · **S7 = [SP-220]** Scrivener import ([T-0683]) ✅ Closed 2026-11-17 · **AC8 = [SP-221]** the Landing's Import… ([T-0681], moved in 2026-11-17) ✅ Closed 2026-11-18. Each with live passes.
**Depends on:** ✅ **[EP-058]** (Authorship) S1 for AC9 — met 2026-11-11 ([SP-209]) — added 2026-11-10 (user: *"it must be in place before we can finish
the current Epic"*). ⚠️ [EP-055] needs S1–S2 on iPad to move projects onto it, unless iCloud Drive does (see
EP-055 Q2).

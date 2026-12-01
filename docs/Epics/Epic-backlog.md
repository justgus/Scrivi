# Epic Backlog

*Last Updated: 2026-12-01 (EP-056: the Linux Keep is [EP-066] (user, 2026-12-01: *"Plan the Linux Keep Epic.  Keep I-0377 in the backlog for now."*).)*

*Last Updated: 2026-11-28 (**EP-056 waits for the Linux Keep, Hall, Arcade and Trunk** (user, 2026-11-28: *"The .deb waits for the Linux versions too."*).)*

*Last Updated: 2026-11-28 (**EP-063 the Hall, EP-064 the Arcade, EP-065 the Trunk created 🔵 Proposed** — built out, not skeletons; [SP-228] waits for them and [EP-061] (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*).)*

*Last Updated: 2026-11-28 (**EP-062 created 🔵 Proposed** — history retention (user, 2026-11-28: *"Yes, create a Proposed backlog Epic for the history-retention revisit."*).)*

*Last Updated: 2026-11-20 (**EP-059 → `Epic-active.md`** (user, 2026-11-20: *"Nope.  Can't archive yet.  We need to do the Linux gap epic first."*).)*

*Last Updated: 2026-11-20 (**EP-059 created** 🔵 Draft — the Linux capability gaps G1–G9, one Epic (user, 2026-11-20); **EP-035, EP-036, EP-037 closed into it** (superseded, never activated) → `Closed/`.)*

Epics listed here are fully defined but have no active sprint. Epics that were partially delivered and returned here retain their verified AC state. Work resumes when a sprint is assigned.

---

## Backlog Epics

_(EP-019 `[Apple]` Undo/Redo was un-deferred back to Active 2026-07-24 — now in `Epic-active.md`.)_

---

## ⭐ The alpha release: three Epics (created 2026-10-24)

The user (2026-10-24): *"It is time to get this app into the hands of my alpha testers. They will be able to work on real
projects and provide feedback. These projects will have real histories. What I need for this is three major features.
Import/Export of projects, full support on iPad/iPhone, and an Ubuntu Linux install capability."* Ruled the same day:
import/export covers project archives, worlds, manuscript export (including **formatted HTML** for the fanfic community)
and manuscript import; iPad and iPhone **together** (iPad full, iPhone possibly limited, and the unreleased "iPhone Duo");
Apple delivery by **TestFlight**; Linux as a **.deb**.

**Cross-cutting, ruled 2026-10-24 (user):**
- ✅ **Debug.** *"Debug still. The alpha is 'pre-release'."* TestFlight archives and the `.deb` are Debug builds.
- ✅ **No Linux feedback channel needed:** the Linux tester *"cohabits with me here so feedback will be verbal or via
  text."*
- ✅ **[I-0308]** (the Linux Find-bar crash) stays in the backlog: not reproduced since the range refactor.
- ✅ **One version: `1.0.<build>`** on every platform, the build indicator managed as development continues; the user
  asked whether GitHub can supply it, with the commit's hash at the end → [T-0622].

---

## EP-063: `[Apple]` **The Hall** — the writer's bibliography: Tell this story, preserved editions, a tab and a tree per pen name

**Status:** 🔵 **Proposed** — created 2026-11-28 (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*). No acceptance criteria, no Sprint.
**Design:** `docs/Inkwyn_Revision_0.4/`. **Rulings carried from [EP-061]:** existing contracts unchanged, new additive `scrivi_*` allowed (R1); Apple first, Linux after (R4). **Before:** [SP-228] (TestFlight) waits for it (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*).
**Spec:** §4 (H01–H13); Interaction §3; Acceptance AC-H01–AC-H13. Roadmap stages **6** (Bibliography World, pen-name tabs,
preserved editions, Return to Production, direct admission) and **9** (Yggdrasil: the seasonal articulated tree).
**Rough scope:** Tell this story… from the Keep (preserves content, title, pen name, artwork, metadata as an edition);
**Bibliography World** (one internal World, Worldbuilder access); the Hall grid and Groups (the Group presenter it shares with the
Arcade); Read this Work (a read-only edition reader); Edition History; Add a Completed Work…; Export Bibliography…; the tree per
pen name with its real calendar (hemisphere setting) and coherent breeze; the Weave over it.
**Depends on:** [EP-061] (Folios, the shell, the Weave engine). Pen names: EP-058.
**Open in the spec:** O-04 (Tell ceremony), O-06 (Group packing), O-14 (botanical artwork).

---

## EP-064: `[Apple]` **The Arcade** — reading, collecting and research: Collections in arches under a real sky

**Status:** 🔵 **Proposed** — created 2026-11-28 (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*). No acceptance criteria, no Sprint.
**Design:** `docs/Inkwyn_Revision_0.4/`. **Rulings carried from [EP-061]:** existing contracts unchanged, new additive `scrivi_*` allowed (R1); Apple first, Linux after (R4). **Before:** [SP-228] (TestFlight) waits for it (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*).
**Spec:** §5 (H03–H08, A01–A03); Interaction §4; Acceptance AC-A01–AC-A16. Roadmap stages **7** (Arcade World, Groups,
arches, carousel, move/copy, search), **8** (the Reader: saved positions, Reading vs Reference, marks, annotations) and **10**
(the celestial Ground: local solar/lunar positions, phases, illumination).
**Rough scope:** **Arcade World** (a separate internal World); Add a Work… for collected literature (metadata, cover fallback chain);
Collections as portable objects (import/export with the two independent choices); the arches and radial carousel; the Reader for
supported formats; reading ribbons and side marks (the timeline's dot aggregation); the sky with an optional geographic
reference and an honest simplified fallback; the Weave over it.
**Depends on:** [EP-061]; shares the Group presenter with [EP-063].
**Conditional / open:** C-01 (stars only if a cheap catalogue exists), C-03 (formats, DRM), O-06, O-07 (astronomy accuracy).

---

## EP-065: `[Apple]` **The Trunk** — discovery and dormancy: full-text search across history, the Scriptorium, the Palimpsest, Mosaics

**Status:** 🔵 **Proposed** — created 2026-11-28 (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*). No acceptance criteria, no Sprint.
**Design:** `docs/Inkwyn_Revision_0.4/`. **Rulings carried from [EP-061]:** existing contracts unchanged, new additive `scrivi_*` allowed (R1); Apple first, Linux after (R4). **Before:** [SP-228] (TestFlight) waits for it (user, 2026-11-28: *"I'm aware of that.  SP-228 will need to wait on all four Epics now."*).
**Spec:** §6 (T01–T15); Interaction §5; Acceptance AC-T01–AC-T25. Roadmap stages **11** (Set Aside / Send a Copy / Resume;
the rebuildable full-text index over current and historical text, abandoned branches included), **12** (the Scriptorium:
gathering search, discovery by World objects, words and chance), **13** (the Palimpsest: read-only whole-work reading at any
revision and branch), **14** (Mosaics with full branching History) and **15** (Begin a Story from a Mosaic, and its ceremony).
**Rough scope:** the search grammar (quoted phrases with punctuation, Boolean, `?`, `*`, optional morphology); provenance on every
result; the polygonal Ground (no Weave); multiple persistent Mosaics; creation of a new manuscript from a Mosaic's sequence.
**Depends on:** [EP-061]; **[EP-062]** (what history is kept decides what can be discovered).
**Conditional / open:** C-02 (World objects in Mosaics), O-08 (grammar), O-09 (historical spans, dedup), O-10, O-11.

---

## EP-062: `[ScriviCore]` **History Retention** — trace a project from its first word to its final edit

**Status:** 🔵 **Proposed** — created 2026-11-28 (user, 2026-11-28: *"Yes, create a Proposed backlog Epic for the history-retention revisit."*). No acceptance criteria, no Sprint.
**Origin:** Revision 0.4 ruling R2 (user, 2026-11-28): *"we need to revisit history purge. I think it may be valuable to be
able to trace a project's history from its first word to its final edit."* The Trunk ([EP-065]) discovers
whatever history exists, so what the history keeps decides what the Trunk can find.
**Today** ([`../Scrivi_Keep_Integration_Inventory_v0_1.md`](../Scrivi_Keep_Integration_Inventory_v0_1.md) §5):
- capacity **20,000 events** per project (`HistoryStore.hpp:34`); past it the oldest events fold into a floor text and every
  branch off the old root is **deleted** (`HistoryService::evictToCapacity`);
- branches older than **7 days** are offered for purging (`staleBranchDays`; `StaleBranchesSheet.swift`, Linux `EditorShell.cpp`);
- a project from before EP-019 starts at a seed of its text, not its first word.
**Rough scope:** decide retention (keep everything? archive old segments rather than delete?) together with the load cost a
growing log carries (EP-052 / SP-200: 36 MB after one day of passes on a large test project; the history load design's
compaction); what the stale-branch purge becomes; the defaults for new and existing projects; Apple and Linux together.
**Before:** the Trunk's discovery (Revision 0.4 roadmap stage 11).

---

## EP-056: `[Linux]` **Install on Ubuntu** — a `.deb` alpha testers can install, update and remove

**Status:** 🔵 **Draft** — created 2026-10-24. No Sprint assigned.
⏸ **Waits for the Linux versions of the four Revision 0.4 Epics** — the Keep ([EP-061]), the Hall ([EP-063]), the Arcade
([EP-064]), the Trunk ([EP-065]) — each its own `[Linux]` Epic after the Apple one (R4); the Keep's is [EP-066] (🔵 Draft 2026-12-01), the others not yet created (user, 2026-11-28: *"The .deb waits for the Linux versions too."*).
**Codebase:** `[Linux]` (`platforms/linux/`): CMake install rules and the packaging.
**Goal:** an alpha tester on Ubuntu installs Scrivi from a `.deb`, finds it in the app launcher, opens projects by
double-click, updates to a newer alpha without losing anything, and can uninstall it cleanly.

**What the code has today (read 2026-10-24):** the app builds with CMake against **Qt 6.4+** (`find_package(Qt6 6.4 …)`),
but there are **no `install()` rules and no packaging** of any kind (no CPack, no `debian/`, no `.desktop` file). Builds
reach the rig by `rig-build.sh` / `deploy-to-rig.sh` with a build stamp (`bump-build-stamp.sh`). Docker builds on Ubuntu
24.04 / Qt 6.4.2; the rig runs **Ubuntu 26.04 with Qt 6.10**. The diagnostic log is at `~/.local/state/scrivi/`.

**Scope (draft):** `install()` rules (binary, QML, fonts and other resources); a `.desktop` entry and icon; the MIME type
⚠️ **Runtime dependency added by [EP-060] [SP-243] (2026-11-24): `libqt6svg6`** (Qt SVG — the Inkwyn glyphs). The `.deb` must depend on it.
for `.scrivi` projects (folders on Linux, so double-click needs care); the package with its Qt runtime dependencies; the
version shown in Help ▸ About; upgrade and uninstall that never touch the writer's projects or settings; where testers
download it.

**Acceptance Criteria (draft):**
- [ ] AC1 — `install()` rules: a staged install runs the app with every resource found (no build-tree paths)
- [ ] AC2 — A `.deb` for each supported Ubuntu release (Q1) that installs with `apt install ./scrivi_….deb`, pulling its
      Qt dependencies
- [ ] AC3 — Scrivi appears in the launcher with its icon; a `.scrivi` project opens from Files (Q4)
- [ ] AC4 — Upgrading to a newer `.deb` keeps projects, settings, session restore and history; uninstalling removes
      the app and leaves the writer's data
- [ ] AC5 — Help ▸ About shows the version and build that the package carries
- [ ] AC6 — Installed and live-passed on a clean Ubuntu machine (not the dev rig), per Q1's releases

**Questions (to rule):**

| # | Question | Recommendation |
| - | -------- | -------------- |
| **Q1** | **Which Ubuntu releases?** 24.04 LTS ships Qt 6.4.2 (the Docker image); the rig (26.04) runs Qt 6.10, ⚠️ not yet checked whether that is the distro's own package. One `.deb` per release, built against that release's Qt. | ✅ **RULED (user, 2026-10-24): 26.04 LTS and 24.04 LTS** (*"Let's support 24.04 as well."*). |
| **Q2** | **How testers get it and its updates:** a downloadable `.deb` (e.g. GitHub Releases), or an apt repository (a PPA) so `apt upgrade` brings new alphas? | **A downloadable `.deb` for the alpha**; a PPA later, when updates are frequent. |
| **Q3** | **Architectures:** amd64 only, or arm64 too? | **amd64** for the alpha (the rig and most desktops); arm64 if a tester needs it. |
| **Q4** | **Opening projects from Files:** a `.scrivi` project is a FOLDER on Linux, and Nautilus opens folders, not apps. | A MIME type plus an "Open with Scrivi" entry; or let the archive ([EP-054]) be the double-clickable file. To rule after a spike. |
| **Q5** | **Signing:** a GPG-signed package / repository? | **Not for a downloadable alpha `.deb`** (publish its SHA-256); required if Q2 picks a repository. |

**Depends on:** nothing open. The package is a Debug build (ruled above). Its version comes from [T-0622].

---

## EP-051: `[Docs]` **Design Documentation Consolidation** — one living design document

**Status:** 🔵 **Draft** — created 2026-10-10 (user, during [SP-173]: *"One living design document. Lets create folders for
"studies", "runbooks", and "archives" … file a backlog Epic for this consolidation work."*). No Sprint assigned.

**Goal:** `docs/` holds ONE living design document that says what Scrivi is, versioned by git rather than by `v0_x` filenames;
the reasons behind it, the procedures, and superseded versions live in their own folders; `CLAUDE.md` points at the design
document instead of restating a list of documents.

**Why:** `docs/` holds 51 files of four kinds mixed together (design, studies, runbooks, superseded versions). Superseded versions
sit beside current ones (Behavior Spec v0.1/v0.2, API Sketch v0.2/v0.3, Timeline Panel v0.1/v0.3, …), and `CLAUDE.md`'s document
list restates them and goes stale (it names the Apple wrapper design as a key document while also saying the wrapper was retired).

**Acceptance Criteria:**
- [ ] **AC1 — Folders:** `docs/studies/` (trade studies and rulings: why a choice was made), `docs/runbooks/` (procedures: rig setup,
  platform porting), `docs/archives/` (superseded versions). Every existing document placed by what it is.
- [ ] **AC2 — One living design document** consolidating the current design documents (architecture, behavior spec, schemas,
  package structure, the design docs per feature, core concurrency). Its version is its git history.
- [ ] **AC3 — Contradictions surfaced:** every place two documents disagree is listed and ruled by the user before the merged text
  is written (CLAUDE.md: contradictions are reconciled before implementation).
- [ ] **AC4 — Links:** every reference to a moved document (tracking docs, code comments, `CLAUDE.md`, memory) resolves.
- [ ] **AC5 — `CLAUDE.md`** references the design document and the three folders; its per-document list is removed.

**Open questions (for planning):** the design document's structure (one file, or one file with numbered parts); whether studies
are cited from the design document by section; how the tracking documents' many links into `docs/*.md` are rewritten.

---

## EP-044: `[ScriviCore]` ⚠️ **World Resolution** — know where a world really is, or say you don't

**Status:** 🔵 **Draft** — created 2026-09-22. ⛔ **No Sprint assigned; not activated.**
**Full record:** → [`Epic-EP-044.md`](Epic-EP-044.md) — ⚠️ **AC1, AC2, AC2b, AC3–AC8 and FOUR owed
rulings.** ⛔ **AC1 and AC2 were REWRITTEN 2026-09-25 (user ruling) and AC2b added; ✅ the void
originals are kept in that record.**
**Issues:** ⚠️ **[I-0223]** · ⚠️ **[I-0192]** · ⚠️ **[I-0181]'s KNOWN RESIDUAL** (✅ the Issue is Verified;
⛔ its residual was explicitly not fixed by [T-0498]).

**Goal:** ⚠️ **The core stops giving CONFIDENT WRONG ANSWERS about where a world is.**

⚠️ **THREE DEFECTS, ONE SHAPE — and every one is a wrong answer, not a missing one:**
⛔ **[I-0192]** a PHYSICALLY REMOVED volume resolved `available` and a full object read SUCCEEDED
through it · ⛔ **[I-0181]'s residual** a pulled drive whose MOUNTPOINT SURVIVED still reports
`missing`, the status reserved for positive proof of deletion · ⚠️ **[I-0223]** a world binds to a
DIFFERENT VERSION of itself, silently, because `worldID` is IDENTITY and nothing records STATE.

✅ **"World not found" is honest and recoverable.** ⛔ **"Here is your world" when it is gone, deleted,
or AT A STATE YOU NEVER BOUND is not.**

⚠️ **[I-0223] WAS REWRITTEN AND DROPPED TO `Low` 2026-09-25** — ⛔ **its original "binds the WRONG
WORLD in `$HOME`" claim was FALSE:** ✅ **`WorldStore.cpp:428` already rejects a different world on
`worldID`.** ⚠️ **[I-0192] and [I-0181]'s residual are UNCHANGED and are now this Epic's sharpest.**

**Rough scope:** ⚠️ **Give a world package a VERSION and record it in the binding** (⛔ **a schema
change to `scrivi.world.v1` and `scrivi.world-binding.v1`, with migration**); ✅ **report a version
mismatch honestly WITH its direction, and treat a COPY as the same world**; ⚠️ **answer or explicitly
accept the hand-mounted `/mnt` case; and make every status carry evidence the core actually has.**
⛔ **The relative-first candidate ordering is NOT touched** — ✅ **it is correct and measured.**

⚠️ **FOUR RULINGS OWED** — ✅ **what identifies a world (⚠️ the COPY half is RULED 2026-09-25: a copy is
the same world and binding to it is fine; ⛔ the VERSION mechanism is still open); what a version
mismatch should report; whether `available` may be cached at all; and whether any app surface is
touched.** ⛔ **Recorded up front.**

⛔ **OUT of scope:** world LIFECYCLE (✅ **[EP-033]** — ⚠️ **this must not wait on its product-boundary
decision**) · app-surface work unless a new status is ruled · [I-0218] · read-amplification tuning.

⚠️ **It CANNOT close on synthetic evidence** — ✅ **every defect in it came from a physical drive yank
or a first-principles question about real hardware**, ⛔ **and the automounted path HIDES the
hand-mounted one, so a USB-stick test will not exercise AC4.**

---

## [Linux] App — Epic Family (EP-024–EP-026)

The Ubuntu Qt/QML port of the macOS app, split one Epic per capability (mirroring how the Apple app was
built Epic-by-Epic). **EP-020 (Foundation), EP-021 (Project Lifecycle & Landing), EP-022 (Writing Surface &
Scene Navigator), EP-023 (Manuscript Structure Editing), EP-024 (Scene Inspector Panel) and EP-025 (Timeline
Panel) are all ✅ closed** (→ `Epics/Closed/`) — **EP-025 closed 2026-07-24**, the last of them.

✅ **EP-026 was ACTIVATED 2026-10-11** (user) → [`Epic-active.md`](Epic-active.md).

Each is verified in Docker+VNC (developer) then on real Ubuntu (alpha tester). Each targets near-parity with
the named Apple Epic. Any new `scrivi_*` endpoint a screen needs is a Task with a `[ScriviCore]` note, not a
separate Epic.

## EP-032: `[Cross]` Inline Object References in the Manuscript

**Status:** 🔵 **Draft** — ⚠️ **RETURNED to this backlog 2026-08-20 by user ruling**, the same day it was
promoted. It is **not active** and has **no active sprint**.

> ⚠️ **This entry is NOT the rough sketch a backlog entry usually is.** It retains the **full planning
> pass** done at promotion — **AC1–AC10**, the **Q1–Q6** design questions, the code-verified claim table,
> the export scope gap, and the closeout procedure. Per this file's own rule — *"Epics that were partially
> delivered and returned here retain their verified AC state"* — **none of that is discarded on return.**
> When EP-032 is promoted again, this is the starting point; the planning does not need redoing.
>
> ⚠️ **Its sprint IDs SP-107–SP-114 remain RESERVED** — see the reservation note in the Sprints section
> below. **They are not released by this return.**
**Codebase:** `[Cross]` — ScriviCore (scene body syntax, fragment model, one seeded relation type) +
every UI that renders or edits manuscript text (Apple, Linux) + export.
**Goal:** A writer can place a **reference to a worldbuilding object inside scene text**, see it rendered
there, and have it survive editing, cut/copy/paste, undo, the object being renamed or deleted, and the
object's world going unavailable — with **footnote** and **pull-quote** presentations for `source`.
**Date Created:** 2026-08-12 (opened 🔵 Proposed) · **Promoted to Draft:** 2026-08-20 · ⚠️ **Returned to backlog:** 2026-08-20
**Target Close Date:** — (none; not scheduled)
**Actual Close Date:** —

**Origin:** Doc 1 §3.4.1 (`Scrivi_Worldbuilding_Object_Model_v0_2.md`) + Doc 2 §3.1.1
(`Scrivi_Scene_Inspector_Card_Framework_v0_1.md`). Deferred out of EP-031 by user ruling: sources attach
to objects now; source-in-manuscript needs a capability Scrivi does not have.

**Depends on:** EP-031 ✅ closed 2026-08-19 (object model + graph + world partition) · EP-029 ✅ closed
2026-08-03 (the fragment model this must extend).

---

### ⚠️ What makes this an Epic — verified against the code, 2026-08-20

Each claim below was checked rather than inherited from the backlog entry:

| Claim | Evidence |
| ----- | -------- |
| Scene bodies are plain Markdown with no reference syntax | `SceneReader`/`SceneWriter`; no reference token exists anywhere |
| The fragment model carries **no** object references | `FragmentPiece` (`FragmentExtractor.hpp:60-66`) is `opensWith` · `chapterTitle` · `sceneTitle` · **`text` (flat `std::string`)** · `partial`. Cut/copy/paste across a reference is undefined because the model has nowhere to put one. |
| Nothing resolves, refreshes, or repairs an embedded reference | no renderer, editor, or export path reads one |
| Undo/redo must treat a reference as a unit | EP-019 history is sentence-granular over byte spans; a reference spelled as characters would be editable mid-token |

⚠️ **One backlog claim was CORRECTED during this planning pass.** The entry called a `source`→`scene`
relation type *"additive — a row in `relation-types.json`"*, and I initially flagged that as wrong on the
grounds that `RelationType` endpoints are `ObjectKind`-typed and **`scene` is not an `ObjectKind`**
(`ObjectTypes.hpp:34-58`). **The backlog is right and the objection was wrong:** `RelationType` already
carries `sourceIsScene` / `targetIsScene` bool flags precisely because *"ObjectKind cannot express
'scene'"* (`RelationTypes.hpp:40-43`), and `appears-in` already uses that mechanism. A `source`→`scene`
type is a genuine seed row. **No schema change, no edge migration.**

⚠️ **A second backlog claim did NOT survive the check — see the scope-notes gap below on export.**

---

### Acceptance Criteria

**AC1 — Reference syntax exists and round-trips.**
A scene body can carry a reference to an object by `objectID`, written by ScriviCore and read back
byte-identically. The syntax is chosen by an approved trade ruling (SP-107), survives a save/reopen
cycle, and a body containing one is **still valid Markdown** for every reader that does not understand it.

**AC2 — The fragment model carries references.**
`scrivi.fragment.v1` represents a reference as a **unit**, not as the characters that spell it. Structured
cut, copy and paste of a range containing a reference preserves it intact — including across a scene or
chapter boundary — and the plain-text flattening degrades to readable text.

**AC3 — References render, resolved and live, in the Apple editor.**
A reference displays the referenced object's current `displayName`. Renaming the object updates every
rendering **without editing scene text** — the reference stores identity, never a copy of the name.

**AC4 — A reference behaves as one unit under editing and undo.**
Caret movement, selection, and deletion treat a reference atomically; EP-019 undo/redo restores it as a
unit. It is not possible to leave a half-deleted reference in a scene body.

**AC5 — Footnote and pull-quote presentations for `source`.**
A `source` reference renders in at least these two presentations, selectable per reference, and clicking
one opens **the same citation popup** Doc 2 §3.1.1 specifies — a third entry point onto one popup
implementation, not a new one.

> ✅ **UNBLOCKED 2026-08-24.** EP-034 SP-120 shipped source creation, so AC5 is no longer verifiable only
> on hand-authored fixtures. ⚠️ **The "third entry point" wording is now literal**: the popup has **two**
> live call sites (the aggregate `sources` card and the object's own sources section), and this AC adds
> the third. ⚠️ **The second one was owed since SP-102 and was owned by no AC and no sprint** until SP-120
> planning found it by grepping — ⚠️ **check this AC's own entry point is actually wired**, rather than
> assuming a shipped popup is a reached one.
>
> ⚠️ **AC5 depends on [T-0459](../Tasks/Task-backlog.md)** — a footnote must render **THIS reference's**
> locator, and today `page` sits on the source object where it can hold only one value for every citation
> of that work. **Found by live use one sprint after SP-120's S11 predicted it.**

**AC6 — Deleted and pending targets are handled, and never silently.**
A reference whose object was **deleted** renders as dangling and is repairable; a reference whose object's
**world is unavailable** renders as **pending** and is ⚠️ **never pruned, never rewritten** — EP-031's
*absence is never deletion* rule, now reaching into manuscript text. Repair-matrix rows exist for both.

**AC7 — Export resolves references.** ⚠️ *Scoped by the ruling this Epic owes — see the export gap below.*
Whatever manuscript output path exists when this Epic delivers renders references in a defined way, and
that definition is written down rather than left to the renderer.

**AC8 — `[Linux]` parity.**
Rendering, editing, atomicity, and the pending/dangling presentations behave the same in the Qt/QML editor,
verified in Docker+VNC.

**AC9 — `source`→`scene` relation type seeded.**
Added to `seedTypes()` using the existing `targetIsScene` mechanism, with ⚠️ **T-0416 accounted for** —
seeded types do not reach existing projects, so this AC is not met by adding a row alone.

**AC10 — Suites green on both architectures.**
`ctest` green on macOS arm64 **and** x86-64 with sanitizers; macOS interop green; Linux container green;
app **BUILD SUCCEEDED**. (EP-031 AC10's amended form, carried forward deliberately — it is the stronger one.)

---

### ⚠️ Open questions this Epic must rule BEFORE implementation

These are the reason SP-107 is a **design sprint** and not a coding sprint.

| # | Question | Why it cannot be deferred |
| - | -------- | ------------------------- |
| **Q1** | **What is the reference syntax in a Markdown body?** | It is a permanent on-disk format decision. Everything else — parsing, fragments, export, repair — is downstream of it. |
| **Q2** | **Does a reference store only `objectID`, or a cached display name too?** | Decides whether AC3 is free or needs invalidation. A cache makes stale text possible; no cache makes plain-Markdown readability worse. |
| **Q3** | **What does a reference look like to a non-Scrivi reader of the `.md` file?** | Scene bodies are plain Markdown **by design**. A syntax that renders as noise breaks that property. |
| **Q4** | **Footnote vs. pull quote — where is the choice stored?** | Per-reference in the body, or per-source in the object? Changes AC5's data model. ⚠️ **See T-0459 (2026-08-24): the SAME per-reference-vs-per-source axis has already been ruled for citation LOCATORS — per-reference, on the edge. Q4 should be ruled consistently with it or explicitly diverge.** |
| **Q5** | ⚠️ **What manuscript export actually exists?** | **See the gap below. This one is a genuine hole in the Epic's stated scope.** |
| **Q6** | **Does a reference participate in Spotlight indexing?** | EP-017/I-0118 precedent: `extractSearchableText`'s caller list is a known drift site (`project_capability_without_surface`). |

---

### ⚠️ Scope gap found during planning — export has nothing to attach to

The backlog entry lists **"export behaviour"** as in-scope. **Checked 2026-08-20: there is no manuscript
export path to modify.**

`grep` over the public C ABI returns exactly one export endpoint —
`scrivi_export_project_timeline` (`scrivi.h:478`) — which exports the **timeline**, not the manuscript.
There is no `scrivi_export_manuscript`, and the Apple app's only `export` hits are the timeline strip and
its engine plumbing.

**Consequence, stated rather than glossed:** AC7 as written cannot be verified against a thing that does
not exist. ⚠️ **This is not a reason to drop AC7** — it is a ruling the user owes, and it is Q5:

- **(a)** Descope AC7 — define reference-export semantics in the design doc, implement when a manuscript
  export path is built, and record the deferral explicitly so it is not silently lost the way EP-031's
  source-creation gap was.
- **(b)** Widen EP-032 to build a minimal manuscript export. ⚠️ **Recommend against** — that is its own
  Epic, and widening is exactly how EP-031 went from 6 sprints to 11.
- **(c)** Rule that "export" here means only the fragment model's **plain-text flattening** (AC2), which
  *does* exist, and drop the separate AC7.

**Recommendation: (a) or (c).** Both keep the Epic's boundary where the backlog drew it.

---

### ⚠️ The lesson EP-031 paid for five times — applied here in advance

**`project_capability_without_surface`** — a capability ships, its tests pass, and no writer can reach it.
EP-031 produced this **five times**; its subtlest form (I-0137) had a correct capability, passing unit
tests, **and** a correct call site, with only the data path missing.

> ⚠️ **A passing test suite named after an acceptance criterion is not evidence the criterion is met in
> the product.**

**Binding on this Epic, not advisory:**

1. **Every AC above is written to be verifiable BY USE**, not by suite name. AC1–AC6 and AC8 each describe
   something a writer does in a running app.
2. ⚠️ **No AC is marked Verified on fixture evidence alone.** EP-031's AC24 passed a fixture that supplied
   an input the real product never supplies.
3. **The last sprint is a live-use pass on the real rig** (the `tintagael` project + `Eskandar` world),
   mirroring T-0418 — which is what actually caught I-0137.
4. **A capability landed without its surface is a PARTIAL delivery** and says so in the Task, at the time,
   not at Epic close.

---

### Sprints — ⚠️ RESERVED, none scheduled

⚠️ **EP-032 has no active or planned sprint while it sits in this backlog.** The eight IDs below stay
reserved so they are **not reissued** to work executed before EP-032 — which is exactly the collision the
user identified when ordering the reservation. **SP-107 was in 🔵 Planning at promotion; on this return it
is reserved like the rest**, and the sequencing below stays provisional until SP-107 actually rules Q1–Q6.

| Sprint | Title | Status | Dates |
| ------ | ----- | ------ | ----- |
| **SP-107** | ⚠️ **Design + trade rulings** — Q1–Q6, design doc, no implementation | ⚪ **Reserved** (was 🔵 Planning) | — |
| SP-108 | `[ScriviCore]` Reference syntax, parse/write, `source`→`scene` seed type (AC1, AC9) | ⚪ **Reserved, not planned** | — |
| SP-109 | `[ScriviCore]` Fragment-model support + cut/copy/paste (AC2) | ⚪ **Reserved, not planned** | — |
| SP-110 | `[Apple]` Rendering, resolution, atomic editing + undo (AC3, AC4) | ⚪ **Reserved, not planned** | — |
| SP-111 | `[Apple]` Footnote + pull-quote presentations, citation popup (AC5) | ⚪ **Reserved, not planned** | — |
| SP-112 | `[Cross]` Deleted/pending targets + repair-matrix rows (AC6) | ⚪ **Reserved, not planned** | — |
| SP-113 | `[Linux]` Parity (AC8) | ⚪ **Reserved, not planned** | — |
| SP-114 | ⚠️ **AC verification + live-use pass on the real rig + Epic close prep** (AC7, AC10) | ⚪ **Reserved, not planned** | — |

⚠️ **Eight sprints is an estimate made before the design ruling, and the design ruling can change it.**
EP-031 planned 6 and delivered 11 — **four of the five additions came from USE, not from planning.** This
table is not a commitment; it is a starting shape.

> ⚠️ **SP-107–SP-114 are RESERVED IDs, recorded OUTSIDE this file too, so they survive it.**
> All eight appear as ⚪ **Reserved, not planned** in
> [`../Sprints/Sprint-backlog.md`](../Sprints/Sprint-backlog.md) and in
> [`../Sprints/Sprint-Documentation.md`](../Sprints/Sprint-Documentation.md)'s All-Sprints table and
> Statistics block, where **next available reads SP-115, not SP-107**.
>
> ✅ **This has now been TESTED by the very move it anticipated** — EP-032 was returned to the backlog on
> 2026-08-20 and the reservation held in all three files.
>
> **Why, in the user's words (2026-08-20):** if EP-032 is ruled inactive and returned to the Epic backlog,
> IDs documented only here *"get overwritten when developing new Sprints that will be executed before
> these seven."* ⚠️ **The reservation is written to survive exactly that move.** Work sequenced ahead of
> EP-032 takes **SP-115+**; releasing a reserved ID is a **user ruling**, not a planning convenience.

### Tasks

⚠️ **None assigned yet — Tasks are created when SP-107 is planned.** Next available: **T-0419**.

### Issues

⚠️ **Five Issues are OPEN and carried out of EP-031** (`../Issues/Issue-active.md`), none assigned to this
Epic. **I-0137 (High)** is the one to watch: its `WorldStore::listWorlds` `packagePath` gap starves the
world-status refinement, and ⚠️ **AC6's pending presentation reads exactly that status** — so this Epic
may inherit I-0137 as a live blocker.

| ID | Relevance to EP-032 |
| -- | ------------------- |
| **I-0137** | **High** — ⚠️ AC6's pending rendering depends on the status path this Issue reports as broken on real hardware |
| I-0136 | `formatVersion` never compared — a reference format is a second on-disk format with the same exposure |
| I-0135 · I-0138 · I-0139 | Triage only; no known bearing on this Epic |

**Also carried:** **T-0416** (seeded relation types never reach existing projects) — ⚠️ **AC9 depends on
it.** Adding a seed row is not the same as delivering the type to a project that already exists on disk.

### Scope Notes

- ⚠️ **Export (AC7) has no existing path to attach to** — see the gap above. **Owes a user ruling (Q5).**
- **`source`→`scene` is additive** — confirmed against `RelationTypes.hpp:40-43`, not merely inherited
  from the backlog. Uses the existing `targetIsScene` flag; no schema change, no edge migration.
- **EP-034 overlaps but does not conflict.** EP-034 owes **source *creation***; EP-032 owes source
  *reference in text*. ⚠️ **There is a sequencing risk:** AC5 renders footnotes for sources, and if nothing
  in the app can create a source, AC5 is verifiable only on hand-authored fixtures — **which is precisely
  the failure mode this Epic promised to avoid.** Worth ruling whether EP-034 should precede EP-032.
- **Not in scope:** object detail/media surfaces (EP-034), world lifecycle (EP-033), a manuscript export
  subsystem, and any `item`/`artifact` re-ruling (Doc 1 §3.1's open question).

### Completion Summary

*(Filled in when the Epic reaches 🟠 Complete.)*
---

## ⚠️ EP-032 verification & closeout procedure (per `Epic-GUIDELINES.md`)

Recorded at promotion and **kept on the return**, so a future close is not improvised — EP-031's close was
nearly corrupted by two defects that simple greps would have caught.

**At each Sprint close:** archive Verified Tasks/Issues **in the same step** the Sprint closes; remove
closed Sprints from `../Sprints/Sprint-backlog.md`; update `Epic-Documentation.md`.

**At Epic completion, in order:**

1. ⚠️ **Run the AUDIT CHECK FIRST** — read-only, mechanical (greps + counts), per
   [`../Audits/Audit-Guidelines.md`](../Audits/Audit-Guidelines.md). It runs **before** the ACs are judged,
   because the close reads every tracking layer as evidence. ⚠️ **A Check is NOT an Audit; an Epic close
   does not trigger one.** Its findings are ruled as part of that close. Something large or systemic →
   **recommend** a full Audit, which still begins only on user request.
2. **Judge AC1–AC10 against evidence by USE**, not by suite names.
3. Mark 🟠 **Complete**; draft the completion summary.
4. ⚠️ **User reviews and explicitly approves the close. Claude cannot close an Epic.**
5. On approval: move to `Closed/Epic-EP-032.md`, mark ✅ Closed, update `Epic-Documentation.md`, and
   ⚠️ **strip the active-file entry down to a pointer** — do not leave a closed Epic's body behind.

⚠️ **Claude may NOT:** mark ✅ Closed, defer the Epic, or remove an acceptance criterion — all three
require direct user approval.

---

## EP-033: [Cross] World Lifecycle Management — in-app view vs. dedicated application

**Status:** 🔵 **Proposed** (opened 2026-08-14 from the I-0118 design ruling)
**Codebase:** `[Cross]` — undetermined by design; **the product-boundary decision is the Epic's first
deliverable**, and it decides whether this is a Scrivi view or a separate application.
**Goal:** Answer where a **world** is managed across its whole life — created, deleted, shared between
projects, repaired, and its search index maintained — and then build it.
**Origin:** I-0118 Q1 (2026-08-14) — ✅ Verified, archived at
[`Issue-verified-0111-0120.md`](../Issues/Verified/Issue-verified-0111-0120.md), which carries the full
Q1–Q4 ruling text. The ruling was *"entries persist; never reference-counted, never deleted unless
expressly instructed."* **No such instruction exists anywhere in the product**, and the user deferred
inventing one pending this larger decision.

**Why this is an Epic and not an affordance.** "Add a Remove-from-Spotlight button" was the small version
of the question. The real one is **who owns a world**, and the current answer is nobody:

- a world is **shared between projects** and outlives every one of them, so a per-project panel is
  structurally the wrong home for its lifecycle — every binding project would offer the same destructive
  action against shared state, with no coordination;
- **deleting a world** has no home at all today: `scrivi_remove_world_reference` unbinds *this project's*
  reference and deliberately never touches the package (`scrivi.h:264`), which is correct — but it means
  nothing in Scrivi can delete a world, by design;
- under the I-0118 ruling a world's **search entries are write-only** — donated, never removed, with no
  affordance to clear them even when the package is gone from disk;
- **a world with no project bound to it is unreachable.** Scrivi opens *projects*; a world is only ever
  seen through one. A writer with a world and no project has no way in.

**The fork to rule first:**

| Option | Consequence |
| --- | --- |
| **A — a view inside Scrivi** | Cheapest; reuses the Worlds panel and identity/bookmark plumbing. But the per-project framing stays wrong for shared state, and it cannot manage a world with no project. |
| **B — a dedicated world-management application** | Matches how worlds actually live: one owner, across projects, independent of any manuscript. Costs a second app (packaging, sandbox grants, identity, its own release), and Scrivi still needs *some* in-app surface for binding. |

**Rough scope (either way):** world delete (package + index entries, with the "positively established"
care of I-0115); explicit index-entry removal; a worlds registry or browse path that does not require a
project; sharing/binding across projects; repair for a world whose package moved or died.

**Depends on:** EP-031 (the world partition, bindings, and the world package format).
**Explicitly deferred from:** I-0118, which ships world **indexing** and leaves **removal** to this Epic.

---


*Last Updated: 2026-10-24 (**EP-054 → 🟡 Active** with [SP-193] (user: *"activate SP-193"*); moved to `Epic-active.md`.)*

*Last Updated: 2026-10-24 (alpha rulings (user): Debug; no Linux feedback channel; I-0308 stays in the backlog; version `1.0.<build>` → T-0622; EP-054 Q2 open (each paragraph a `<p>`); EP-055 Q5 TestFlight ready; EP-056 Q1 24.04 + 26.04.)*

*Last Updated: 2026-10-29 (**EP-055** activated → `Epic-active.md`, removed here.)*

*Last Updated: 2026-10-24 (**EP-054** `[ScriviCore]` Import & Export, **EP-055** `[Apple]` iPad and iPhone, **EP-056** `[Linux]` Install on Ubuntu created in 🔵 Draft for the alpha release (user).)*

*Last Updated: 2026-10-26 (**EP-052 → `Epic-active.md`** (user, 2026-10-26: *"close SP-188 and activate EP-052."*).)*

*Last Updated: 2026-10-22 (**EP-052** gains AC7, Replace All's visible progress, moved from [SP-185] AC5 (user).)*

*Last Updated: 2026-10-11 (**EP-026 `[Linux]` rescoped, ruled and ACTIVATED** (user) → moved to `Epic-active.md`.)*

*Last Updated: 2026-08-20 (**EP-034 `[Cross]` PROMOTED out of this backlog → 🟡 ACTIVE**, widened in place
per user ruling and now carrying the full **Detail Sheet + Project↔World** scope; detail in
[`Epic-active.md`](Epic-active.md). ✅ **Q-a ruled: EP-034 precedes EP-032**, so ⚠️ **EP-032's reserved
SP-107–SP-114 stay reserved while EP-034 executes SP-115+ — sprint IDs run OUT OF SEQUENCE.** Backlog
Epics 4 → 3 (EP-026 `[Linux]`, EP-032, EP-033); next available Epic **EP-035**. Prior note follows.)*

*2026-08-20 (**EP-032 `[Cross]` RETURNED to this backlog by user ruling** — promoted and
returned the same day; Active Epics 1 → 0, Backlog Epics 3 → 4. ⚠️ **It returns with its FULL planning pass
intact, not as a rough sketch** — AC1–AC10, the Q1–Q6 design questions, the code-verified claim table, the
export scope gap (Q5) and the closeout procedure, per this file's rule that returned Epics *"retain their
verified AC state."* **Re-promoting it does not require redoing the planning.** ⚠️ **Its sprint IDs
SP-107–SP-114 remain RESERVED and are NOT released by this return** — recorded in
`../Sprints/Sprint-backlog.md`, `../Sprints/Sprint-Documentation.md` (table + Statistics) and in EP-032's
own Sprints section above; **next available Sprint for other work is SP-115, not SP-107.** Next available
Epic **EP-035**. Prior note follows.)*

*2026-08-20 (**EP-032 `[Cross]` Inline Object References PROMOTED out of this backlog to
🔵 Draft** — full detail now in [`Epic-active.md`](Epic-active.md); it is the active Epic and its first
sprint **SP-107** (design + trade rulings Q1–Q6) is next to plan. Its block was removed from this file rather
than left behind as a duplicate. ⚠️ **Two of its scope claims were checked against code during promotion:**
the `source`→`scene` "additive relation type" claim is **CONFIRMED** (`RelationTypes.hpp:40-43` already carries
`targetIsScene`, as `appears-in` uses), but the **"export behaviour"** scope item **has no existing path to
attach to** — the only export endpoint in the C ABI is `scrivi_export_project_timeline` (`scrivi.h:478`),
which is the timeline, not the manuscript. That is now **Q5**, a ruling the Epic owes. Backlog Epics 4 → 3
(EP-026 `[Linux]`, EP-033, EP-034); next available Epic **EP-035**. Prior note follows.)*

*2026-08-18 (**EP-034 `[Cross]` opened 🔵 Proposed** — object detail & media, from a user
finding while testing T-0365's `sources` card: sources cannot be created anywhere in the app, and the
cause is that **object cards edit `displayName` only** while `subtitle`/`notes`/`image` have shipped in
ScriviCore since SP-095 and are read by nothing. ⚠️ **Source creation was deliberately NOT put on the
`sources` card** — user ruling: a citation documents an object, so creating it from a scene-scoped
aggregate card inverts the model. **EP-032 was checked and does not cover this** (it is manuscript
reference syntax). Backlog Epics 3 → 4 (EP-026 `[Linux]`, EP-032, EP-033, EP-034); next available Epic
**EP-035**. Prior note follows.)*

*2026-08-14 (**EP-033 `[Cross]` opened 🔵 Proposed** — world lifecycle management, deferred
out of I-0118 by user ruling. The I-0118 Q1 ruling ("entries persist; never deleted unless expressly
instructed") has **no instruction to give** — nothing in Scrivi deletes a world or its index entries, and
a world with no project bound is unreachable entirely. **The Epic's first deliverable is the product
fork:** a view inside Scrivi vs. a dedicated world-management application. Backlog Epics 2 → 3 (EP-026
`[Linux]`, EP-032 `[Cross]`, EP-033 `[Cross]`); next available Epic **EP-034**. Prior note follows.)*

*2026-08-12 (**EP-032 `[Cross]` opened 🔵 Proposed** — inline object references in the
manuscript, deferred out of EP-031 by user ruling: sources attach to objects now, source-in-manuscript
(footnotes / pull quotes) needs a capability Scrivi does not have and is version-crossing. Backlog Epics
1 → 2 (EP-026 `[Linux]`, EP-032 `[Cross]`); next available Epic **EP-033**.)*

*2026-07-22 (**EP-025 [Linux] Timeline Panel promoted from this backlog to 🟡 Active** (full
detail now in `Epic-active.md`); its first sprint SP-079 activated same day. The largest Linux Epic (full
Apple EP-016 parity, ~5 sprints). Remaining [Linux] family: **EP-026** stays 🔵 Draft (promoted when EP-025
lands). EP-019 [Apple] remains 🔴 Deferred. Prior: 2026-07-22 (EP-024 ✅ closed same-day); 2026-07-15 (EP-022
✅ closed; EP-023 promoted to Active).)*

# Verified Tasks — T-0556, T-0628, T-0667, T-0784 and T-0981–T-0983

**Sprint:** [SP-315] · **Platform:** Cross
✅ **USER-VERIFIED 2027-01-01** (user, 2027-01-01: *"Close on green"*): the live pass is complete on Linux, the Mac, iPad and iPhone; CI ✅ on `8c463e19` (ScriviCore, Linux App) and `15089056` (Apple).
**Archived:** 2027-01-01, with [SP-315]'s close.

---

## ✅ T-0556 — `[Cross]` ✅ **Focus Mode — View ▸ Begin Focus / End Focus**

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Implemented 2026-12-30, [SP-315]; what was built and how it was tested: the Sprint record, "What was built").

> ✅ **REDESIGNED 2026-12-30** (user: *"Change "Hide All" to "Begin Focus", which becomes "End Focus" to exit."*; *"If more than one window is open, focus mode, would preclude switching between other open projects since the idea is to focus on one particular project for a time."*). One command, whose name changes. Three Tasks:
> - **T-0556** — the command, and only the manuscript showing. It covers the panels' own settings and does not change them.
> - **T-0982** — full screen on the Mac and Linux (new on Linux), with the menu bar reached at the top edge.
> - **T-0983** — one project at a time, and Focus remembered over a quit.
>
> The 2026-09-29 text below is kept for its history. Its remembered set of panels, *Hide All* / *Restore All* and its dependence on [T-0557] no longer hold.

**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md) (user, 2026-12-30: *"Let's make a cleanup Sprint for all platforms so far"*).

**Status:** ✅ Verified 2027-01-01; was Backlog — filed 2026-09-29 from a user request during [SP-145]'s live pass.
⛔ **NO SPRINT.** ⚠️ **`[Cross]` — ⛔ it must NOT ship on one platform only** (`feedback_linux_adopts_apple_shape`).

⚠️ **THE USER, 2026-09-29:** ***"in both platforms I think the View menu should have a "Hide All"
option that gets rid of everything except the ManuscriptView (focus mode) and a "Restore all" option
that remembers what was hidden/viewed and restores that state upon request."***

### ✅ What it is

⚠️ **TWO menu items that operate on the SET of panes, not on any one of them:**
- ✅ **`Hide All`** — ⛔ **everything except the Manuscript goes away.** ⚠️ **Focus mode.**
- ✅ **`Restore All`** — ⚠️ **puts back EXACTLY what was showing before `Hide All`** — ⛔ **not a
  blanket "show everything."**

⛔ **THE REMEMBERING IS THE WHOLE FEATURE, AND IT IS THE PART THAT IS EASY TO GET WRONG.**
⚠️ **The user said *"remembers what was hidden/viewed"*** — ✅ **so a writer who had the Timeline hidden
and the Inspector shown gets THAT back, ⛔ not all three panes.**

### ⚠️ What "everything" is — ⛔ and the two platforms do NOT have the same list

✅ **READ — Apple's View menu (`ScriviApp.swift:318-341`) currently offers FOUR toggles:**

| Pane | ✅ Apple toggle | ⚠️ Linux |
| ---- | -------------- | -------- |
| ✅ **Scene Inspector** | ✅ `⌥⌘I` | ✅ **exists; ✅ persists as of [T-0553]** |
| ✅ **Timeline** | ✅ `⌥⌘T` | ⚠️ **exists; ⛔ does NOT persist ([I-0255])** |
| ✅ **World Warnings** | ✅ **yes** | ⛔ **NOT CHECKED** |
| ✅ **Buffers palette** | ⚠️ `⌥⌘B` — ⛔ **APP-GLOBAL, not per-window** | ⛔ **NOT CHECKED** |
| ⛔ **Scene Navigator** | ⛔ **NOT IN THE VIEW MENU** — ⚠️ it is a `NavigationSplitView` column bound via `columnVisibility` ([T-0543]) | ⛔ **NO CONTROL AT ALL ([I-0256])** |

⛔ **SO THIS TASK CANNOT BE BUILT FIRST ON EITHER PLATFORM.** ✅ **It depends on — ⚠️ both RULED
2026-09-29, ⛔ neither yet BUILT:**
- ✅ **[I-0256] RULED** — ⛔ **do NOT build a hide control; ⚠️ collapse the splitter to width 0.**
  ✅ **Cheaper than assumed: `EditorShell.cpp:160` applies `setCollapsible(false)` ONLY to the inspector,
  ⚠️ so the navigator (index 0) already collapses.** ⛔ **But the pre-collapse WIDTH must be remembered.**
- ✅ **[I-0255] RULED — ⛔ timeline visibility PERSISTS.** ⚠️ **HARD dependency: `Restore All` cannot
  restore a pane whose state does not survive a quit.**
- ⚠️ **The Navigator on Apple is not a `Bool` this app owns** — ✅ **it is
  `NavigationSplitViewVisibility` (`.all` / `.doubleColumn` / `.detailOnly`).** ⛔ **BUT THE USER'S
  RULING APPLIES HERE TOO:** ✅ ***"on macOS the mechanism is similar, you are just sliding the
  navigator away so it doesn't show by operating its button"*** — ⚠️ **so `Hide All` uses
  `.detailOnly`, which is the existing button's own effect, ⛔ not a new mechanism.**

### ✅ RULED 2026-09-29 — ⛔ IT PERSISTS. OPTION 2.

⚠️ **THE USER:** ***"Focus mode should also persist across a restart, so the app comes up exactly the
way the writer left it. And Restore All must therefore persist its memory through a restart."***

⛔ **THE STUDY RECOMMENDED OPTION 1 (session-only) AND WAS OVERRULED** — ✅ **recorded because the
reasoning that lost is worth keeping: it argued focus mode is a *working posture, not a document
property*.** ⚠️ **The user's principle is stronger and simpler: ✅ *"the app comes up exactly the way
the writer left it"*** — ⛔ **which is [EP-018]'s whole thesis and [EP-043]'s reason to exist.**

✅ **SO THE REMEMBERED SET GOES THROUGH THE CORE**, ⚠️ **beside `inspectorHidden`
(`scrivi_get/put_inspector_layout`)** — ✅ **the route [T-0553] just proved on Linux and Apple has used
since [EP-018] Doc 2 AC4.**

| ⚠️ What must persist | ✅ Why |
| -------------------- | ----- |
| ✅ **Whether focus mode is ON** | ⚠️ **so the app REOPENS in focus mode** — ⛔ the user's explicit words |
| ✅ **The remembered SET** (what was showing before `Hide All`) | ⚠️ **so `Restore All` works AFTER a restart, ⛔ not just within a session** |
| ✅ **The Navigator's pre-collapse WIDTH** | ⛔ **[I-0256]'s ruling collapses it to 0, which DISCARDS the width** — ⚠️ without this, restore lands on an arbitrary default |

⛔ **THIS MAKES [I-0255] A HARD DEPENDENCY, NOT A SOFT ONE.** ⚠️ **`Restore All` cannot restore a
timeline whose visibility is not persisted** — ✅ **and [I-0255] was RULED the same day to persist,
⛔ so the two must land together or `Restore All` silently forgets one pane.**

⚠️ **⛔ ONE SCHEMA WARNING, INHERITED:** ✅ **these keys go in the EXISTING `inspector-layout.json`
document through the EXISTING endpoint pair** — ⛔ **NOT a second file.** ⚠️ **[I-0215] is what two
owners of one schema cost once, ✅ and `InspectorLayoutStore`'s *"PATCH, NEVER RECONSTRUCT"* header
(`:36-42`) is the rule that keeps unknown keys alive.**

#### ⛔ **A GAP THE PERSISTENCE RULING EXPOSES ON APPLE — ✅ found by reading, not assumed**

⚠️ **`EditorView.swift:56` declares `@State private var columnVisibility: NavigationSplitViewVisibility
= .automatic`.** ⛔ **`@State` IS PER-VIEW AND IN-MEMORY** — ✅ **it is bound on BOTH the compact and
regular branches (`:179`, `:223`) as of [T-0543], ⚠️ so the app can READ and SET it — ⛔ but nothing
persists it.**

✅ **SO APPLE'S NAVIGATOR HAS THE SAME SHAPE AS ITS TIMELINE ([I-0255]): ⚠️ a control exists, ⛔ and the
writer's choice dies at quit.** ⚠️ **Under *"the app comes up exactly the way the writer left it"*, that
is now in scope** — ✅ **and it is the reason `columnVisibility` must move off `@State` onto the
session, ⛔ not merely be toggled by `Hide All`.**

⚠️ **✅ THE EXISTING COMMENT AT `:53-55` IS STILL BINDING AND MUST NOT BE BROKEN:** ⛔ ***"`.automatic`
is deliberate — it is what SwiftUI applied implicitly before this binding existed, so introducing the
binding does NOT change first-open behaviour."*** ✅ **A restored value must therefore be ABSENT-MEANS-
`.automatic`, ⛔ never a written default of `.all` or `.detailOnly`.**

### ⚠️ Traps

- ⛔ **`CommandGroup`, NOT `CommandMenu`, on Apple.** ✅ **`ScriviApp.swift:307-317` records that
  `CommandMenu("View")` produced TWO View menus and was found by a live pass 2026-09-22.**
- ✅ **THE BUFFERS-PALETTE TRAP IS BEING REMOVED, ⚠️ not worked around.** ⛔ **It was APP-GLOBAL
  (`ScriviApp.swift:327`, `AppEnvironment.swift:102`), so `Hide All` in one window would have hidden it
  for every window.** ✅ **USER RULED 2026-09-29: visibility becomes PER-SESSION — [T-0557].**
  ⚠️ **SEQUENCE: [T-0557] BEFORE this Task's Apple half**, ⛔ **or `Hide All` ships with the defect the
  ruling exists to prevent.** ⚠️ **Linux has no palette at all (`#if os(macOS)`), ✅ so its `Hide All`
  is unaffected either way.**
- ⚠️ **`Restore All` after a pane was toggled INDIVIDUALLY while hidden.** ⛔ **Undefined today** —
  ✅ **the remembered set must either update or be invalidated.**

---

## ✅ T-0784 — `[Cross]` Read an ePub as a manuscript

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Implemented 2026-12-30, [SP-315]; what was built and how it was tested: the Sprint record, "What was built").

**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md) (user, 2026-12-30: *"Let's make a cleanup Sprint for all platforms so far"*).

**Epic:** ⚠️ none yet (an [EP-063] candidate) · **Status:** ✅ Verified 2027-01-01; was Backlog · **Date Requested:** 2026-12-04 (as T-0783).

**Today:** Import ▸ Manuscript… reads Markdown, plain text, `.docx` and Scrivener only (`scrivi_import_manuscript`,
`scrivi_c_api.cpp:1441`). An ePub can't become a project, so the Keep never gets its cover, and an admitted ePub can't be read
in Inkwyn's reader, counted, exported as anything but its original, or given a working copy.

**Shape (recommended):** a new reader in `ScriviCore/src/manuscript/` beside `ManuscriptDocx` / `ManuscriptScrivener`, returning
the same `ImportedManuscript`:
- The spine's XHTML documents in order, as chapters; their text into Markdown (paragraphs, emphasis, headings, lists, scene breaks
  `<hr/>`); the title and `dc:creator`s from the OPF.
- The cover (as T-0783 finds it) committed as the new project's artwork (`commitArtwork`, mode `cover`), so it is in the Keep.
- Then Add a Completed Work… treats an ePub as readable ([SP-262] Q10's split moves): Inkwyn's reader, a word count, Export Work
  in every format, Make a Working Copy….

**Open questions:**
- **Q1 — what is a chapter.** Each spine document, or the nav's table of contents (one file can hold several chapters, one chapter
  can span files)? Recommended: the nav where it exists, else the spine.
- **Q2 — front and back matter.** The cover page, title page, contents and copyright pages: skipped by their `epub:type`, kept as
  their own chapters, or kept as text the notes report? Recommended: skipped when typed, reported in the notes.
- **Q3 — DRM.** An encrypted ePub (`META-INF/encryption.xml`): refused with its own reason, as "legacyDoc" is. Recommended: yes.

**Depends on:** T-0783 (the cover lookup is shared). **Size:** a Sprint of its own.

**Acceptance:** Import ▸ Manuscript… of an ePub makes a project with its chapters, title, authors and cover; the import's notes
say what was left out; admitting an ePub reads it like a Word document; core tests on a small ePub fixture.

---

## ✅ T-0628 — `[Cross]` EP-052: keep a held queue on local disk, push it when the project returns

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Implemented 2026-12-30, [SP-315]; what was built and how it was tested: the Sprint record, "What was built").

**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md) (user, 2026-12-30: *"Let's make a cleanup Sprint for all platforms so far"*).

**Epic:** [EP-052] · **Status:** ✅ Verified 2027-01-01; was Backlog (unscheduled; after [SP-195]) · **Date Requested:** 2026-10-26 (user: *"perhaps,
in addition to Q1 holding the queue, we also allow the user to "save" the queue to a local persistent store so that, when
the project becomes available again, the queued writes get pushed"*; *"File it as a backlog Task, but under EP-052."*)

**What:** when the queue is held ([SP-195] Q1 (a)) because the project's location is gone, the writer can keep the held
jobs in a per-project local store (keyed by project ID, in the app's own data folder) and quit. When the project is
reachable again (at its next open, or when the drive returns while the app runs), the core pushes the kept jobs in order.
- **Reopens v0.1 Q4** (*"no journal"*): that ruling was about crashes; this one is about an unreachable project. Gives
  [T-0570]'s "can't be saved" question a third answer: keep them on this machine.
- **No merge (user: a future version).** Each kept write records a fingerprint of the file it replaces; if the file no
  longer matches at push time, the push stops and the writer is told, rather than overwriting an outside change.
- **Order:** scene saves and history appends first; structural jobs ([SP-196]) when they are queued too. A structural job
  in the held queue cannot be skipped, since the jobs behind it depend on it.
- ⚠️ The local store holds manuscript text outside the project package.

---

## ✅ T-0667 — `[Cross]` EP-054: paste a Copy as HTML chapter into AO3 itself

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*): pasted into AO3, its preview looks right (live pass A1, 2026-12-31).

**Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md) (user, 2026-12-30: *"Let's make a cleanup Sprint for all platforms so far"*). ✅ The user has an AO3 account now.

**Epic:** [EP-054] (EP-054 AC4) · **Status:** ✅ Verified 2027-01-01; was Backlog — ⏸ **waits for AO3 to issue the invitation to join** (requested 2026-11-18; expected ~2026-12-03, user, 2026-11-24; AO3 is back online) · **Sprint:** Not Assigned · **Date Requested:** 2026-11-09 (from [SP-207] AC7 at
its close; user: *"close SP-207"*, after the AC was proposed to move here)

**What:** the one AC7 step [SP-207] could not run: AO3 was reported offline (a data breach). When it is back, copy a chapter
with File ▸ Copy as HTML, paste it into AO3's submission box (the HTML field), and check AO3's own preview. [SP-207] proved the
output against a port of AO3's code (the private test page, otwarchive `452391b6`): every tag and paragraph kept. This checks
the real site and its stylesheet. A failure is a new Issue.

---

## ✅ T-0981 — `[CI]` Remove the temporary `indent-asan` job

**✅ Verified** 2027-01-01, with [SP-315]'s close (user, 2027-01-01: *"Close on green"*). (Implemented 2026-12-30, [SP-315]; what was built and how it was tested: the Sprint record, "What was built").

**Epic:** none · **Status:** ✅ Verified 2027-01-01; was Backlog · **Sprint:** [SP-315] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-315.md`](../../Sprints/Closed/Sprint-SP-315.md) · **Date Requested:** 2026-12-30 (with [I-0359]'s verification)

`.github/workflows/scrivi-linux-ci.yml:569`: added to catch [I-0359], and to be removed once that was resolved. It was verified on 2026-12-30.

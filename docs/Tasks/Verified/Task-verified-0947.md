# Verified Tasks — T-0947, T-0948, T-0949, T-0950, T-0951

**Sprint:** [SP-306] · **Epic:** [EP-070] · **Platform:** `[ScriviCore]` `[Linux]` `[Apple]`
✅ **USER-VERIFIED 2026-12-24** (user, 2026-12-24: *"Verify and close"*): the live passes pass on every platform. CI: Apple CI ✅ at `6d0cf2b9`; Linux App CI ✅ at `540cf390`; ScriviCore CI at `6b38a24b` (no core change since): both ubuntu jobs and `macos-latest (sanitizers)` ✅, ⚠️ `macos-latest` got no machine and was cancelled. On the user's Mac: iOS 47/47; macOS app 511/511, with T-0740's timing-sensitive Awakening test failing in some runs.
**Archived:** 2026-12-24, with [SP-306]'s close.

---

## ✅ T-0947 — `[ScriviCore]` `[Linux]` `[Apple]` EP-070: a heading's or list item's mark goes with its text

**Epic:** [EP-070] · **Sprint:** [SP-306] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** A selection of all the visible text of a heading or list item takes its mark in every cut, copy, delete and Trunk command; pasted inside a line, the mark is dropped (Q1, Q2); [I-0430].

**Implemented 2026-12-23:** `Editing.cpp:575`, `ManuscriptPresenter.swift:551`, `ManuscriptEditor.cpp` (`widenedSelection`).

---

## ✅ T-0948 — `[ScriviCore]` EP-070: a Trunk entry remembers its cut

**Epic:** [EP-070] · **Sprint:** [SP-306] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** Two additive core calls: record an entry's cut event and where its package was, and list a work's cuts, removed entries included (Q4, Q5).

**Implemented 2026-12-23:** `scrivi_c_api.cpp:10277`, `:10309`; `fromNodeID` in the undo and redo answers.

---

## ✅ T-0949 — `[Linux]` `[Apple]` EP-070: a Trunk entry follows an undo after the project is reopened

**Epic:** [EP-070] · **Sprint:** [SP-306] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** Both platforms fill their list of cuts from T-0948 when a project opens; copies and moved works are left alone (Q3, Q5). On Apple the entry moves only when the undo or redo has landed; [I-0425].

**Implemented 2026-12-23:** `ManuscriptStructure.swift:108`, `EditorShell.cpp:3344`. Read at the first undo or redo, not at the open.

---

## ✅ T-0950 — `[Apple]` EP-070: the Trunk's chapter title, scene count, Send a Copy and focus

**Epic:** [EP-070] · **Sprint:** [SP-306] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"Verify and close"*) · **Date Requested:** 2026-12-23

**Scope:** Linux's rules on the Mac, iPad and iPhone (Q7): [I-0429], [I-0426], and where Undo goes after a Navigator command; the intermittent Replace All test (Q9).

**Implemented 2026-12-23:** `ManuscriptStructure.swift:875`, `:1122`; `TrunkModel.swift:23`; `SceneNavigatorView.swift:131`.

---

## ✅ T-0951 — `[Apple]` `[Linux]` The new app icon, light and dark

**Epic:** [EP-070] · **Sprint:** [SP-306] (✅ Closed) → [`../../Sprints/Closed/Sprint-SP-306.md`](../../Sprints/Closed/Sprint-SP-306.md) · **Status:** ✅ Verified 2026-12-24 (user, 2026-12-24: *"Verify and close"*) · **Date Requested:** 2026-12-24

**Asked:** user, 2026-12-24, with four images: *"I'd like to make these the new App Icons for Inkwyn."*

**Implemented 2026-12-24:** `Inkwyn/Inkwyn.icon` holds the parchment as the default and the green as the dark appearance (Mac, iPhone, iPad). Linux's window icon is the parchment at 256 and the 32-pixel drawing made for small
sizes (`platforms/linux/src/GlyphIcon.cpp`). The art is as given. Not used: the green 32-pixel image (an `.icon` takes no art per size; Linux's window icon has no dark one). visionOS keeps its old icon: it needs separate layers.

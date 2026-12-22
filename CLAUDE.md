# CLAUDE.md

This file provides guidance to Claude Code (claude.ai/code) when working with code in this repository.

## Overarching Principles

1. Don't assume. Don't hide confusion. Surface tradeoffs.
2. Minimum code that solves the problem. Do nothing speculative.
3. Touch only what you must. Clean up only your own mess.
4. Define success criteria. Loop until approved.
5. Claude can make mistakes. Do not assume Claude is always right.
6. I (the Human) can make mistakes.  Do not assume that I (the Human) am always right.  

---

## Project Overview

**Inkwyn (formerly Scrivi)** is a multi-platform authoring, worldbuilding, and narrative design application. It helps writers, authors, dungeon masters, game designers, and scientists organize characters, scenes, locations, relationships, timelines, and maps for complex projects.

⚠️ **Renamed 2026-11-20 ([SP-229]): what people see says Inkwyn, and the packages are `.inkwyn`, `.inkwynworld`, `.inkwynarchive`.** ✅ **2026-11-24 (user): the Xcode side is renamed too** — `Inkwyn.xcodeproj`, schemes `InkwynApp` / `InkwynApp-iOS` / `InkwynApp-visionOS`, targets `InkwynInteropTests` / `InkwynTests-iOS`, the app source folder `Inkwyn/`; the workspace stays `Scrivi.xcworkspace` and ⚠️ the core stays `ScriviCore/` (CMake, CI, Linux and scripts name it). ✅ **The app's bundle ID is `com.caposoft.inkwyn` on every platform** (user, 2026-12-03 — so its sandbox data is in `~/Library/Containers/com.caposoft.inkwyn/`; only the test bundles keep `com.caposoft.scrivi.*`). Other identifiers keep "Scrivi": the Application Support folder, the `scrivi_*` ABI, schema IDs, the `scrivi://` URL scheme, names inside a package (`.scrivi-cache/`, `scrivarchive.json`, …), the Linux binary and desktop file (until [EP-056]), the repo and file names — and the "Scrivi" unnamed-author sentinel. Older docs say `.scrivi` / Scrivi; read them as Inkwyn.

**Target Platforms:** macOS 27.0+, iOS 27.0+, iPadOS 27.0+, visionOS 27.0+, Windows 11, Android, Linux

**Key Apple Technologies (when UI work begins):** SwiftUI, CloudKit, PencilKit, MapKit, RealityKit (visionOS)

---

## Architecture

### Source of Truth

The design documents in `docs/` are the authoritative source of truth for architecture, behavior, and implementation decisions. Any contradiction between this file and the design docs must be surfaced and reconciled before implementation begins.

Key documents:
- `docs/Scrivi_Architecture_v0_3.md` — **current approved architecture** (supersedes v0.2); pass-by-value principle, JSON-over-string boundary, confirmed decisions
- `docs/Scrivi_Backend_Behavior_Spec_v0_2.md` — operational behavior specification
- `docs/Scrivi_Backend_MVP_Slice_v0_1.md` — minimum viable backend slice definition
- `docs/Scrivi_Cpp24_Backend_Core_Plan_v0_1.md` — C++24 backend implementation plan (8 milestones)
- `docs/Scrivi_Cpp24_Core_API_Sketch_v0_3.md` — public API shape, types, boundary protocol, approved decisions
- `docs/Scrivi_Cpp24_Core_Repository_Skeleton_v0_2.md` — repository structure, CMake layout, adapter design, SPM package
- `docs/Scrivi_Apple_Wrapper_Design_v0_1.md` — ScriviCoreAdapter and ScriviEngine design (JSON-over-string boundary)
- `docs/Scrivi_Project_Package_Structure_v0_1.md` — on-disk `.scrivi` package layout
- `docs/Scrivi_Minimum_Schema_Set_v0_1.md` — required JSON schemas
- `docs/Scrivi_Project_Creation_and_Open_Flow_v0_2.md` — first-launch and project lifecycle flows
- `docs/Scrivi_External_Change_Repair_Matrix_v0_2.md` — 20 failure conditions and repair behavior
- `docs/Scrivi_Backend_Runtime_Trade_Study_v0_2.md` — rationale for C++24 backend selection
- `docs/Scrivi_Swift_Interop_Trade_Study_v0_1.md` — why JSON-over-string is the permanent boundary protocol
- `docs/Scrivi_Timeline_Panel_Design_v0_3.md` — Timeline Panel requirements, interaction model, persistence schema, Story Structure integration, historical events, multi-row imported timelines, clustering, Time Delta Picker (supersedes v0.1, v0.2)
- `docs/Scrivi_UndoRedo_History_and_Copy_Buffers_Design_v0_1.md` — EP-019 custom undo/redo: sentence-granular events, tree-structured per-project persistent history (branching, sessions, capacity/purge), multiple copy buffers, `scrivi.history.v1`/`scrivi.buffers.v1`, trade studies T1–T6 (supersedes I-0019, closed 2026-07-06)
- `docs/Scrivi_Platform_Porting_Outline_v0_1.md` — **the reusable procedure for porting Scrivi to a new platform** (T-0465). Written for **five** platforms (Linux, iPad, iPhone, Windows, visionOS), not as a Linux retrospective: the layer order (ABI binding → data models → read-only surfaces → editing → navigation) and why, the 100-endpoint per-platform checklist, the platform-independent rules that must be re-honoured every time, and the defects a port re-earns if it does not. ⚠️ **Read this BEFORE starting any new platform layer.**
- `docs/Scrivi_Linux_Rig_Setup_v0_1.md` — **the runnable steps that stand up a native Linux test rig**
  (EP-038 / SP-123). Written **as-run** on 2026-08-29, not reconstructed. Covers access (RDP + the four
  things that each blocked it once, including ⚠️ **Right-Shift+D silently disconnecting the session**),
  toolchain, build/test, running the app, and test data. ⚠️ **§7 (drive dismount) is DELIBERATELY EMPTY**
  — it is SP-124/T-0477's, and must be written from a real drive pull, not from documentation.
  ⚠️ **The Windows rig must EXECUTE this, not re-derive it.** ✅ **§9: the Linux VM on the Mac (`scrivi-vm`,
  2026-11-02)** — a pass there counts for EP-057 except x86_64, GPU or real-network ACs; its checkout stays clean.
- `docs/Scrivi_Timeline_Clustering_Design_v0_1.md` — ⚠️ **DRAFT.** The user's ruling on what timeline dot
  clustering must RESOLVE TO (extends Timeline Panel v0.3, which only says clustering exists).
  ✅ **R1** axis always spans the viewport · ✅ **R2** cluster COUNT is the controlled variable (as many
  aggregates as fit across the width) · ✅ **R3** zoom refines monotonically to single dots.
  ⚠️ Today's proximity chaining is transitive with an 18px cap, so 1,158 scenes collapse to ONE dot
  ([I-0208]); ✅ the fix is capacity-based bucketing, plus an INDEPENDENT popover size bound.
- `docs/Scrivi_Apple_App_Shape_Trade_Study_v0_1.md` — ⚠️ **DRAFT, awaiting ruling.** Answers **what
  kind of app Scrivi is** and how to restructure top-down as that kind. ✅ **It is a SINGLE-DOCUMENT
  editor with a navigable OUTLINE and a contextual inspector (the Xcode/Scrivener shape) — NOT
  master/detail**: proven because the Inspector tracks `viewportSceneID` (what you scrolled to), not
  `selectedSceneID` (what you clicked). ⚠️ **It is SIX surfaces, not three.** ⚠️ **Font/style toolbar
  controls DO NOT FIT** — `isRichText = false` and the canonical body is Markdown (`.md`), so
  character-level styling has nowhere to persist. ✅ The toolbar is mostly a **surfacing** job: the
  verbs already exist in the menu bar as callable closures.
- `docs/Scrivi_Apple_UI_Conformance_Trade_Study_v0_1.md` — ⚠️ **DRAFT, awaiting ruling.** Assesses the
  **whole Apple UI surface** against macOS 26/27's actual design system, occasioned by I-0203/I-0205.
  ⚠️ **Every API claim carries a fetched Apple URL** — ✅ and §0 records the route that works
  (Apple's doc pages are JS-rendered; use `developer.apple.com/tutorials/data/documentation/<path>.json`).
  ✅ Core finding: **bars are `VStack` siblings throughout**, where macOS 26+ provides `safeAreaBar`
  and `NSSplitViewItemAccessoryViewController` — ⚠️ and the project window has **no `NSToolbar` at all**
  while asking SwiftUI for `.navigationTitle`.
- `docs/Scrivi_History_Load_Design_v0_1.md` — ⚠️ **DRAFT** (SP-200, EP-052 AC11): the undo history's open costs what the
  LIVE history costs — (c) compaction to `log-(N+1).jsonl` (builds the history design's §6.b, never implemented) and (b)
  records that store changes, not whole texts. ✅ (a) done: `util/Json.cpp` is compiled `-O2` even in Debug (not MSVC).
- `docs/Scrivi_iOS_Manuscript_Design_v0_1.md` — the manuscript on iOS (EP-055): ✅ Q1 = (c) — what a keystroke stores
  (`ManuscriptEditRules`) and the model sync (`ManuscriptSceneSync`) are SHARED in `ManuscriptEditing.swift`; the Mac and iOS
  hosts only apply them. ⚠️ A change to the write path goes THERE, never into one host. ✅ The same for C3 — undo/redo,
  structural edits, the cross-scene clipboard — in `ManuscriptStructure.swift` ([SP-222], design §4a); and for C4 — Replace All, the
  copy buffers, the Format decision, the presented map for Find ([SP-223], design §4b).
- `docs/Scrivi_Authorship_Design_v0_2.md` — ✅ **APPROVED 2026-11-10** (EP-058, Q1–Q9 as recommended): pen names (app menu), ordered authors per project AND per world
  (`identities/*-personas.json`, read at last), "writing as" per identity per project (members), the byline on exports. Supersedes
  the authorship half of `Scrivi_Identity_Authorship_and_Settings_Design_v0_1.md`. ⛔ Never show a host name or "Scrivi" as a pen name.
- `docs/Inkwyn_Revision_0.4/` — ✅ **the experience design (handoff 2026-11-27): the Keep, the Hall, the Arcade, the Trunk.** Start at
  its `README.md`; `specification/Inkwyn_Design_Architecture_Specification.md` controls. ⚠️ Its `historical/` folder is
  gitignored (private conversation exports, user 2026-11-28). ✅ Rulings: existing contracts unchanged, new ADDITIVE `scrivi_*`
  allowed; Apple first, Linux after; the Keep is the launch panel ([EP-061]); the Hall, Arcade, Trunk are built out in [EP-063]–[EP-065]; TestFlight ([SP-228]) waits for all four.
- `docs/Scrivi_Keep_Integration_Inventory_v0_1.md` — Revision 0.4's Stage 0 for the Keep: what exists, what is missing, Q1–Q8 ruled.
- `docs/Scrivi_Hall_Integration_Inventory_v0_1.md` — Stage 0 for the Hall ([EP-063]): what exists, what is missing, Q1–Q11 ruled.
- `docs/Scrivi_Arcade_Integration_Inventory_v0_1.md` — Stage 0 for the Arcade ([EP-064]): what exists, what is missing, Q1–Q14 ruled.
- `docs/Scrivi_Trunk_Integration_Inventory_v0_1.md` — Stage 0 for the Trunk ([EP-065]): what exists, what is missing, Q1–Q16 ruled.
- `docs/Scrivi_ABI_Binding_Gap_Audit_v0_1.md` — mechanical per-endpoint disposition of all **100** `scrivi_*` endpoints across Apple and Linux (T-0460). ⚠️ **The endpoint count is 100, not 102** — the earlier figure counted prose matches and `scrivi_free`.

### Backend: C++23 (ScriviCore)

The approved architecture uses a **shared C++23 static library (ScriviCore)** as the single backend core across all platforms. SwiftData is not the data layer — project data is stored as JSON files on disk inside a `.scrivi` project package, managed entirely by ScriviCore.

- All project I/O, schema read/write, identity management, Git snapshots, and external change detection live in C++.
- The Apple platform (Swift) calls into ScriviCore through the **pure C ABI** (`scrivi_*` functions in
  `ScriviCore/include/scrivi/scrivi.h`, exposed to Swift by `ScriviCore/include/scrivi/module.modulemap`).
  The app links `libScriviCore.a` and does `import ScriviCore`. No Objective-C bridging.
- ⚠️ **There is NO `ScriviCoreAdapter` and no `Scrivi/Adapter/` directory.** The C++ adapter shim was
  **retired in SP-026**; anything describing it (including `Scrivi_Apple_Wrapper_Design_v0_1.md`) is
  historical. Swift/C++ direct struct interop is still **not** the strategy.
- The boundary protocol is **JSON-over-string**, permanent — results cross the C ABI as JSON `char*`.
- No backend logic is reimplemented in Swift. Swift is responsible for UI only.

### Apple Platform Layer

The Swift/Apple layer is a thin wrapper over ScriviCore's **C ABI**. All Apple-platform source lives in `Inkwyn/` at the repo root, owned directly by `Inkwyn.xcodeproj`. There is no SPM package (`platforms/apple/` is stale).

- `ScriviEngine.swift` (`Inkwyn/Engine/`) calls the `scrivi_*` C functions directly, converts Swift types, decodes JSON envelopes, throws `ScriviError`.
- ✅ **SecureStore on Apple is the KEYCHAIN** ([I-0216], ruled 2026-09-30, SP-151): a C++
  `KeychainSecureStore` in `ScriviCore/src/platform/` (Security.framework C API), selected by
  `makeSecureStore()` under `if(APPLE)`. Linux uses `EncryptedFileSecureStore`. ⚠️ Its tests are HIDDEN
  (`[.keychain]`) because they touch the real login keychain — run `ScriviCoreTests "[keychain]"`.
- App source in `Inkwyn/App/` and `Inkwyn/Views/`. Interop tests in `Inkwyn/Tests/`.
- `Scrivi.xcworkspace` is the entry point — open this, not the xcodeproj directly.
- SwiftUI for all UI on Apple platforms (macOS active; iOS/visionOS targets stubbed, in progress)
- CloudKit for sync (future — not in current Epics)
- PencilKit, MapKit, RealityKit as appropriate per platform

### Windows / Linux Platform Layer

Qt/QML GUI calling ScriviCore directly (no adapter needed — same C++ process). Projects live in `platforms/windows/` and `platforms/linux/`. Not yet started — see Android maturity criteria.

### Android Platform Layer

Deferred. See `platforms/android/README.md` for the maturity criteria that gate Android development.

---

## Development Environment

### C++ Backend

- **CMake:** 3.24+
- **C++ Standard:** C++23 (targeting C++24 features as compiler support matures)
- **Compiler:** Apple Clang (macOS), GCC or Clang (Linux), MSVC (Windows)
- **Test Framework:** Catch2 v3 (via CMake FetchContent)
- **JSON:** nlohmann/json v3.11.3 (via CMake FetchContent, hidden behind `Json` wrapper — never exposed in public headers)

Build commands:
```bash
# Configure
cmake -S . -B build -DSCRIVI_BUILD_TESTS=ON

# Build
cmake --build build --parallel

# Test
ctest --test-dir build --output-on-failure
```

**Xcode project file rule:** The user commits and creates PRs from Xcode. Every time a new `.cpp`, `.hpp`, or `.swift` file is added anywhere under `Inkwyn/` or `ScriviCore/`, `Inkwyn.xcodeproj/project.pbxproj` MUST be updated in the same step — before the build, not after. Failing to do this means the user cannot see new files in Xcode and cannot stage them for commit. This is a non-negotiable requirement. `ScriviCore.xcodeproj` no longer exists — do not reference it.

### Apple Platform (when UI work begins)

- **Xcode:** 27.0+
- **macOS:** 27.0+
- **iOS/iPadOS:** 27.0+
- **visionOS:** 27.0+
- **Swift:** 6.0+ (Swift 6 language mode)

Deployment targets: the **iOS app at 27.1** (EP-055 Q7: the iPhone Duo APIs are 27.1+), the **macOS app at 27.1**,
the `ScriviInteropTests` target at **27.1** (it must match the app it tests), visionOS at **27.0**. Build and test the macOS
app with `xcodebuild -workspace Scrivi.xcworkspace -scheme InkwynApp -destination 'platform=macOS' build|test`. The iOS tests (`InkwynTests-iOS`, EP-055) run
with `xcodebuild -workspace Scrivi.xcworkspace -scheme InkwynApp-iOS -destination 'platform=iOS Simulator,id=1BD0746C-CEB7-47FC-8544-6CC20B566940' test`
— an iPhone 18 Pro on iOS 27.2, by its ID (user, 2026-11-13: the iPhone Duo simulator is retired). ⚠️ A 27.1+ runtime (the 27.0
devices are refused), and never by name: there are two "iPhone 18 Pro" on 27.2. The real iPhone Duo is the device **Remus**.

**NEVER assume features, APIs, or behaviors from earlier versions of Xcode or any Apple platform.**

Official documentation references:
- Xcode 26 Release Notes: https://developer.apple.com/documentation/xcode-release-notes/xcode-26-release-notes
- macOS 26 APIs: https://developer.apple.com/documentation/macos-release-notes/
- iOS 26 APIs: https://developer.apple.com/documentation/ios-ipados-release-notes/
- visionOS 26 APIs: https://developer.apple.com/documentation/visionos-release-notes/
- SwiftData: https://developer.apple.com/documentation/swiftdata
- Swift Testing: https://developer.apple.com/documentation/testing

Common pitfalls to avoid (Apple):
- ❌ Using Objective-C bridging instead of Swift/C++ direct interop
- ❌ Reimplementing backend logic in Swift
- ❌ Using SwiftData as the source of truth for project data
- ❌ Referencing pre-iOS 26 API documentation
- ❌ Ignoring Swift 6 language mode compatibility
- ❌ Using pre-Swift 5.9 concurrency patterns

---

## Standing rule: kind lists must be DERIVED, never restated

**Any list that partitions or enumerates `ObjectKind` must derive from `scrivi::kAllStorableKinds`
(`ScriviCore/include/scrivi/ObjectTypes.hpp`) and `objectKindIsWorldScoped()` — in C++, Swift, and QML
alike. A restatement is a defect on sight, even when it is currently correct.**

This is EP-031's most repeated defect: **seven occurrences** — I-0113 (C ABI kind gap), SP-098's `source`
table, SP-103's `kScannedKinds`, SP-104's world-package skeleton, SP-104's Swift
`ObjectCardKind.isWorldScoped` (which blocked object creation in the app entirely), the
`extractSearchableText` caller list (I-0118 — this one silently cost Spotlight reach), and test
fixtures hardcoding `objects/<subdir>`.

Two things make it recur, both worth knowing before writing kind-handling code:

1. **A list rots without being edited.** The earlier rule — "grep for other dispatch lists before adding a
   kind" — misses the common case. Occurrences 4 and 5 broke with no kind added and neither list touched;
   they went stale when a kind's *scope* changed and their own text still read correctly.
2. **It is not only a C++ concern.** Occurrence 5 was in Swift. Scope decisions cross the ABI as data, so
   any platform layer that hardcodes which kinds are world-scoped will drift the same way.

When a kind's scope changes, grep every language for the kind names together
(`character`, `location`, `item`, `building`, `vehicle`, `map`, `source`, `rule`, `artifact`,
`chronicle`, `faction`) — not just for the enum.

---

## Repository Structure

```
Scrivi/
├── Scrivi.xcworkspace           ← Open this in Xcode (entry point)
├── Inkwyn.xcodeproj             ← Xcode project (all Apple targets)
├── Inkwyn/                      ← Apple platform Swift source
│   │                              (⚠️ NO Adapter/ — the C++ adapter was retired; see the note below)
│   ├── Engine/                  ← ScriviEngine.swift, ScriviError.swift
│   ├── App/                     ← ScriviApp.swift, AppEnvironment.swift, Info.plist, entitlements
│   ├── Views/                   ← All SwiftUI views
│   └── Tests/                   ← ScriviInteropTests.swift
├── ScriviCore/                  ← C++23 backend static library (CMake builds this)
│   ├── include/scrivi/          ← Public headers (no UI types, no third-party types)
│   ├── src/
│   │   ├── public_api/          ← ScriviCore.cpp facade implementation
│   │   ├── schemas/             ← JSON schema read/write modules
│   │   ├── util/                ← PathUtils, Slug, TextStats, Json, AtomicWrite, Hash
│   │   └── platform/            ← NullLogger, LocalFileSystem, mock services
│   └── tests/
│       ├── unit/                ← Unit tests (Catch2)
│       ├── integration/         ← Integration tests against real temp directories
│       ├── mocks/               ← Test-only mock implementations
│       └── fixtures/            ← Canonical test project fixtures
├── platforms/
│   ├── windows/                 ← Qt/QML Windows project (placeholder)
│   ├── linux/                   ← Qt/QML Linux project (placeholder)
│   └── android/                 ← Deferred (see README for maturity criteria)
├── docs/                        ← All design and architecture documents
│   ├── Epics/                   ← Epic tracking
│   ├── Sprints/                 ← Sprint tracking
│   ├── Tasks/                   ← Task tracking
│   └── Issues/                  ← Issue tracking
└── CMakeLists.txt               ← Root CMake configuration (ScriviCore only)
```

---

## Agile Tracking

This project uses an Agile workflow with four complementary tracking layers:

```
Epics → Sprints → Tasks / Issues
```

### Issues (I) — bugs, defects, unintended behavior
- Active: `docs/Issues/Issue-active.md`
- Backlog: `docs/Issues/Issue-backlog.md`
- Archived (verified): `docs/Issues/Verified/Issue-verified-XXXX-YYYY.md`
- Archived (closed): `docs/Issues/Closed/Issue-closed-XXX-XXX.md`
- Guidelines: `docs/Issues/Issue-GUIDELINES.md`
- Claude can mark as "Resolved - Not Verified"
- Claude can only mark as "Verified" after direct user approval

### Tasks (T) — new features, improvements, planned changes
- Backlog: `docs/Tasks/Task-backlog.md`
- Active: `docs/Tasks/Task-active.md`
- Unverified: `docs/Tasks/Task-unverified.md`
- Archived (verified): `docs/Tasks/Verified/Task-verified-XXXX.md`
- Guidelines: `docs/Tasks/Task-Guidelines.md`
- Same verification workflow as Issues

### Sprints (SP) — fixed-duration iterations
- Active: `docs/Sprints/Sprint-active.md`
- Index: `docs/Sprints/Sprint-Documentation.md`
- Archived: `docs/Sprints/Closed/Sprint-SP-XXX.md`
- Guidelines: `docs/Sprints/Sprint-GUIDELINES.md`
- Claude can create and activate Sprints
- Claude can only close a Sprint after direct user approval

### Epics (EP) — strategic milestones spanning multiple Sprints
- Active: `docs/Epics/Epic-active.md`
- Index: `docs/Epics/Epic-Documentation.md`
- Archived: `docs/Epics/Closed/Epic-EP-XXX.md`
- Guidelines: `docs/Epics/Epic-GUIDELINES.md`
- Claude can create Epics and mark them Complete
- Claude can only close an Epic after direct user approval

### Audits — documentation consistency (orthogonal to the four layers above)

Audits operate **on** Issues/Tasks/Sprints/Epics rather than sitting inside the `Epics → Sprints →
Tasks / Issues` chain. Guidelines: `docs/Audits/Audit-Guidelines.md`.

- Process: `docs/Audits/Audit-Guidelines.md`
- Phase 1 output: `docs/Audits/Audit-Findings-YYYYMMDD.md`
- Phase 2 output: `docs/Audits/Audit-Rulings-YYYYMMDD.md`
- Phase 3 output: `docs/Audits/Audit-Remediation-YYYYMMDD.md`

**Three rules that are always in force:**

1. ⚠️ **AN AUDIT BEGINS ONLY WHEN THE USER REQUESTS IT.** Claude **never** starts one automatically. If
   Claude notices staleness, contradictions or drift, it **recommends** an audit and waits.
2. ⚠️ **AN AUDIT CHANGES NOTHING.** Phase 1 produces findings; it does not fix them. **Phase 2 changes
   nothing either** — a ruling is a decision recorded, not a fix applied. Only **Phase 3 (Remediation)**
   edits tracking documents, and only from an approved rulings file, citing ruling numbers.
3. **Each phase completes before the next begins.** Findings → Rulings → Remediation.

**The Audit Check** is the lightweight alternative: a read-only, mechanical sweep (greps and counts) run
**before an Epic close**. ⚠️ **It is not an Audit** — an Epic close does **not** trigger one. Its findings
are ruled as part of that close.

**When implementing fixes or features:**
1. Document in the appropriate file (Issue or Task)
2. Assign to the current Sprint if active
3. Include file:line references
4. Mark as "Resolved/Implemented - Not Verified" when done
5. Leave verification status for the user to confirm

---

## Apple Platform Conditionals (for future UI work)

```swift
#if os(macOS)
// macOS-only code
#elseif os(iOS)
// iOS-only code
#elseif os(visionOS)
// visionOS-only code
#endif

#if canImport(PencilKit)
import PencilKit
#endif
```

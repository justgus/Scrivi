import Foundation
import os

// ProjectSession — per-open-project state and lifecycle (EP-018 / T-0192).
//
// One instance per open project. Owns everything that is specific to a single open
// project: the open result, the viewport loader, per-project preferences, the timeline
// model, pending deep-link navigation, per-window UI toggles, and the project's
// Spotlight donation lifecycle.
//
// App-global dependencies (the engine, the local author identity, the app-support root)
// are injected at construction by AppEnvironment — the session never reaches back into
// AppEnvironment. AppEnvironment owns orchestration (which project/window to open);
// ProjectSession owns one project's state once opened.
//
// One ProjectSession per open project, tracked in OpenProjectRegistry and shown in its
// own AppKit window via ProjectWindowManager (T-0194).
@Observable @MainActor final class ProjectSession {

    // MARK: Injected app-global dependencies (read-only)

    let engine: ScriviEngine
    let appSupportRoot: String
    let identityID: String

    // MARK: Per-project state

    var openProjectResult: OpenProjectResult?
    var projectRootPath: String?
    /// [SP-293] T-0663: the package's file facts, read ONCE when it opens (so "last modified" is from before this session).
    private(set) var fileInfo: ProjectFileInfo?

    func readFileInfo() {
        guard let root = projectRootPath else { return }
        let engine = engine
        Task { fileInfo = await Task.detached { try? engine.getProjectFileInfo(projectRootPath: root) }.value }
    }

    /// EP-058 (SP-210): the author this window's edits are recorded under — the project's writing-as author from the open,
    /// replaced when a prompt is answered. Before the open, the identity's own; nil while *Which of these authors are you?*
    /// is unanswered (Q4: nothing is recorded as no one — the prompt cannot be dismissed).
    private(set) var authorshipRef: AuthorshipRef?
    /// The prompt the open asked for, until it is answered.
    var authorPrompt: AuthorPrompt = .none

    // [SP-206] An archive export or import running for this window, once it has run 400 ms (the window's progress row).
    var archiveProgress: String?
    // [SP-215] A timeline file read for File ▸ Import ▸ Timeline…, waiting for its epoch offset (the window's sheet).
    var pendingTimelineImport: PendingTimelineImport?

    // Viewport scene loader — created on load, cleared on close.
    var viewportLoader: ViewportSceneLoader?

    // Per-project preferences — created on load, cleared on close.
    var projectPreferences: ProjectPreferences?

    // Timeline model — created on load, cleared on close.
    var timelineModel: TimelineViewModel?
    /// SP-173 / I-0285 (AC4): true when the last load drew the timeline from the read its worker made (no main-actor read);
    /// false when the project changed under the load and the timeline was read again on the main actor.
    private(set) var timelineAppliedFromWorker = false

    // Undo/redo history capture (EP-019) — created on load, closed on close.
    // Owned here (both are @MainActor) so the editor coordinator can reach it
    // via the session and drive capture/undo/redo.
    var historyCapture: HistoryCapture?

    // Multiple copy buffers (EP-019 SP-056) — created on load, cleared on close.
    // Owns the in-memory mirror of the persistent slots 1–9; the editor coordinator
    // and the buffers palette both drive it via the session. The palette VISIBILITY is
    // app-global (AppEnvironment.buffersPaletteVisible) since one floating panel follows
    // the frontmost project — the session only owns the per-project buffer data.
    var bufferService: BufferService?
    /// SP-296 Q8: Set Aside… (true) or Send a Copy… (false) of the selection to the Trunk — installed by the editor.
    var sendToTrunk: ((_ setAside: Bool) -> Void)?
    /// SP-298 Q7: the same for whole scenes in reading order (the navigator's scene and chapter rows) — installed by the editor.
    var sendScenesToTrunk: ((_ sceneIDs: [String], _ setAside: Bool) -> Void)?

    // Structural editing bridges (EP-019 SP-056, T-0214) — installed by the editor
    // coordinator so the menu bar can invoke the same scene/chapter operations the
    // ⌘↩ / ⌘⇧↩ / ⌘⌫ / ⌘⇧⌫ keyboard commands do, for writers who prefer the mouse.
    // nil until the manuscript view's coordinator is live. Menu items disable when nil.
    var createSceneAction:  (() -> Void)?
    var createChapterAction: (() -> Void)?
    var mergeSceneAction:   (() -> Void)?
    var mergeChapterAction: (() -> Void)?
    /// [I-0435]: the iOS toolbar's Undo and Redo buttons — the manuscript's own, as ⌘Z and ⇧⌘Z run them. iOS only.
    var undoAction: (() -> Void)?
    var redoAction: (() -> Void)?
    /// File ▸ Import ▸ Manuscript… into this project (SP-218): the editor's structured paste at the caret. Mac only.
    var importRangeAction: ((ScriviRange) -> Void)?

    // Scene/Chapter boundary navigation (2026-08-18). Menu-only for now — every
    // conventional key equivalent is already taken (⌘↑/↓ document, ⌥↑/↓ paragraph,
    // ⌃↑/↓ Mission Control), so the binding is an open question and these exist so the
    // functions can be exercised meanwhile.
    // ✅ EP-046 E2-S3 ([SP-163]) — the Format menu: performed by the manuscript view on its selection.
    // nil until the manuscript view is live; the menu items disable when nil.
    var formatAction: ((ManuscriptFormat) -> Void)?
    // ✅ EP-046 E2-S4 ([SP-164]) — Edit ▸ Find, performed by the manuscript view's find bar.
    var findAction: ((ManuscriptFindCommand) -> Void)?

    var sceneStartAction:   (() -> Void)?
    var sceneEndAction:     (() -> Void)?
    var chapterStartAction: (() -> Void)?
    var chapterEndAction:   (() -> Void)?

    // ⚠️ [T-0568] — Go to Manuscript Start / End (2026-09-30).
    // ✅ The WHOLE manuscript is one text view, so this is the caret's first/last
    // character. ⚠️ Menu-only (user ruling 2026-09-30: the toolbar buttons read as
    // Scene Start/End). ✅ The navigator follows on its own (`SceneNavigatorView`).
    var manuscriptStartAction: (() -> Void)?
    var manuscriptEndAction:   (() -> Void)?

    // Scene a pending deep link wants selected once the project is open.
    // EditorView observes this and forwards it into its navigation.
    var pendingNavigationSceneID: String?
    /// SP-273 Q5: an object a followed Arcade link wants opened (its Detail Sheet) once the project is open.
    var pendingNavigationObject: ObjectDetailHistory.Entry?

    // Spotlight domain identifier (projectID) for this project — retained so we can
    // delete-by-domain on close after openProjectResult is cleared.
    private var spotlightDomainIdentifier: String?
    /// SP-197: this project's pending Spotlight work; `close()` cancels it.
    private var spotlightJob = SpotlightDonor.Job()

    // Security-scoped access currently held for a deep-link-opened project, so we can
    // release it on close. nil when the open project came from the panel.
    var deepLinkAccessURL: URL?

    // Scene Inspector card layout (EP-030 SP-090) — `inspector-layout.json` in the
    // project package. nil until a project is loaded.
    var inspectorLayout: InspectorLayoutStore?

    // Per-window UI toggles.
    //
    // `inspectorVisible` is restored from (and written back to) inspector-layout.json —
    // Doc 2 AC4 requires the hide/show state to persist. It was previously in-memory
    // only, so the inspector reappeared on every launch regardless of the writer's choice.
    var inspectorVisible: Bool = true {
        didSet {
            guard oldValue != inspectorVisible else { return }
            #if !os(iOS)
            inspectorLayout?.setInspectorHidden(!inspectorVisible)
            #endif
        }
    }
    /// Restored from (and written back to) inspector-layout.json, exactly as `inspectorVisible`
    /// is (I-0255, ruled 2026-09-29). SP-078/T-0320's "a member, not persisted" is superseded.
    var timelineVisible: Bool = true {
        didSet {
            guard oldValue != timelineVisible else { return }
            #if !os(iOS)
            inspectorLayout?.setTimelineHidden(!timelineVisible)
            #endif
        }
    }
    /// Scene Navigator shown (I-0255) — persisted like the two above. ⚠️ The Navigator is the
    /// SYSTEM sidebar of a `NavigationSplitView`, not an app-built pane: this value only SEEDS the
    /// split view's initial `columnVisibility` and RECORDS the writer's changes to it
    /// (`EditorView.swift`); it does not drive the sidebar while the window is open.
    var navigatorVisible: Bool = true {
        didSet {
            guard oldValue != navigatorVisible else { return }
            #if !os(iOS)
            inspectorLayout?.setNavigatorHidden(!navigatorVisible)
            #endif
        }
    }
    var showProjectSettings: Bool = false
    /// EP-047 (SP-167 Q1): Project ▸ Stale History Branches… ([SP-293] Q1) — an ACTION, so its own sheet.
    var showStaleBranches: Bool = false
    /// SP-261 Q4: File ▸ Tell this Story… — its sheet is this project's window's.
    var tellTarget: TellTarget?
    /// Worlds manager sheet (EP-031 SP-099 T-0408).
    var showWorlds: Bool = false

    /// The world-warning strip (EP-031 SP-102 T-0389, Doc 2 §7.3).
    ///
    /// ⚠️ **Deliberately NOT anchored to `timelineVisible`** (SP-102 R1). Doc 3 §4.6
    /// originally placed this beneath the Timeline; the Timeline is toggled
    /// independently, so that would hide the only project-wide pending report exactly
    /// when the writer is not using the Timeline. Doc 3 §4.6 was amended to match.
    ///
    /// Defaults to shown because the strip renders **only when a world is actually
    /// unavailable** — the model gates that, not this flag. A writer who dismisses it
    /// sets this false; a newly-unavailable world sets it back.
    var worldWarningVisible: Bool = true
    /// Owns the pending report. Held on the session so every view in the window reads
    /// one source rather than each polling the engine on its own schedule.
    let worldWarning = WorldWarningModel()

    /// Bumped whenever world availability may have changed (I-0128) — a reconnect, a
    /// relink, a world added or removed.
    ///
    /// ⚠️ **This is what makes the inspector cards refresh.** They key their reload on
    /// `sceneID`, which does not change when a drive is plugged back in, so without
    /// this they kept showing pending entries after the world returned — the writer
    /// had to switch scenes to see her objects relink. Same shape as I-0105's
    /// `historyRevision`.
    private(set) var worldRevision: Int = 0

    func bumpWorldRevision() { worldRevision &+= 1 }

    /// Every later edit in this window is recorded as `author` (an unnamed one keeps its ID when it is named).
    func adoptWritingAs(_ author: Author) {
        authorshipRef = AuthorshipRef(identityID: identityID, personaID: author.personaID, displayName: author.displayName)
    }

    init(engine: ScriviEngine,
         authorshipRef: AuthorshipRef?,
         appSupportRoot: String,
         identityID: String) {
        self.engine = engine
        self.authorshipRef = authorshipRef
        self.appSupportRoot = appSupportRoot
        self.identityID = identityID
    }

    // Loads the project at `path` into this session. Returns the result on success (so
    // the caller can inspect repair mode), or throws ScriviError. On success the loader,
    // preferences, timeline model, and Spotlight donation are all established.
    /// T-0523 / AC6 — the asynchronous load.
    ///
    /// ⚠️ **WHAT IS AND IS NOT OFF THE MAIN THREAD.** The two genuinely expensive
    /// parts — `engine.openProject` and the per-scene `openScene` loop — run on a
    /// worker. Everything that touches `@Observable` state (the loader, prefs, the
    /// timeline model, Spotlight) stays on the main actor, because this class and
    /// `ViewportSceneLoader` are both `@MainActor`.
    ///
    /// ⚠️ **[I-0198] IS THE TRAP THIS SHAPE EXISTS TO AVOID.** On Linux the same
    /// change emitted progress from the worker into handlers that touched widgets
    /// directly, because Qt resolved the connection to a direct call. The Swift
    /// equivalent would be mutating `@Observable` state from the worker. Here the
    /// worker returns PLAIN VALUES and every publish is an explicit main-actor hop;
    /// `onProgress` is `@Sendable` and only forwards numbers.
    ///
    /// `onProgress` receives (scenesLoaded, sceneCount) from the WORKER.
    @discardableResult
    func loadAsync(
        at path: String,
        onProgress: @escaping @Sendable (Int, Int) -> Void = { _, _ in }
    ) async throws -> OpenProjectResult {
        let engine = self.engine
        let appSupportRoot = self.appSupportRoot
        let identityID = self.identityID

        // Off the main thread: open the project, then read every scene, then (SP-173 / I-0285) the timeline.
        // ⚠️ Progress counts every scene PLUS the timeline read, the last step: `total` = scenes + 1 (AC5).
        let (result, loaded, timeline, historyOpened, kept) = try await Task.detached(priority: .userInitiated) {
            // T-0628 (Q9): what was kept while the project was away is saved before anything reads the project.
            let kept = try engine.restoreKeptWrites(projectRootPath: path, appSupportRoot: appSupportRoot)
            let result = try engine.openProject(
                projectRootPath: path,
                appSupportRoot: appSupportRoot,
                identityID: identityID
            )
            let loaded = ViewportSceneLoader.loadSegmentsOffMain(
                engine: engine,
                projectRootPath: path,
                appSupportRoot: appSupportRoot,
                projectID: result.projectID,
                allScenes: result.scenes,
                onProgress: { done, total in onProgress(done, total + 1) }
            )
            // [I-0331]: the history opens and checks each scene against its last close HERE, as Linux does
            // (`EditorShell.cpp:614`) — `scrivi_history_open` replays the whole log (1.8–2.6 s on dumas).
            let historyOpened = HistoryCapture.openOffMain(engine: engine, projectRootPath: path,
                                                           scenes: loaded.segments.map { ($0.sceneID, $0.text) })
            let timeline = try? engine.loadTimeline(projectRootPath: path)
            onProgress(result.scenes.count + 1, result.scenes.count + 1)
            return (result, loaded, timeline, historyOpened, kept)
        }.value

        // ---- main actor from here down ----
        projectRootPath = path
        openProjectResult = result
        keptConflicts = kept

        let loader = ViewportSceneLoader(
            engine: engine,
            projectRootPath: path,
            appSupportRoot: appSupportRoot,
            projectID: result.projectID,
            allScenes: result.scenes
        )
        loader.adoptLoadedSegments(
            loaded,
            activeSceneID: result.activeScene?.sceneID,
            restoredSelection: result.restored?.anchor
        )
        finishLoad(result: result, loader: loader, timelineRead: timeline, historyOpened: historyOpened)
        return result
    }

    /// ⚠️ **T-0523: the SYNCHRONOUS load. No caller remains — `loadAsync` replaced
    /// the only one (`AppEnvironment.loadProject`).** Kept rather than deleted because
    /// it is the reference implementation of the load ORDER, and because deleting a
    /// working path in the same change that introduces its async replacement removes
    /// the fallback if the async one has to be reverted. ⚠️ **If it is still unused at
    /// SP-133 close, delete it — an unused second path WILL drift from `finishLoad`.**
    @available(*, deprecated, message: "T-0523: use loadAsync(at:onProgress:). Delete at SP-133 close if still unused.")
    @discardableResult
    func load(at path: String) throws -> OpenProjectResult {
        let result = try ScriviDiag.measure("engine.openProject (C ABI)") { try engine.openProject(
            projectRootPath: path,
            appSupportRoot: appSupportRoot,
            identityID: identityID
        ) }
        projectRootPath = path
        openProjectResult = result

        let loader = ViewportSceneLoader(
            engine: engine,
            projectRootPath: path,
            appSupportRoot: appSupportRoot,
            projectID: result.projectID,
            allScenes: result.scenes
        )
        // Resume at the last-edited scene / cursor / scroll from the previous session
        // (I-0058). The backend openProject flow returns these; wire them into the loader
        // so the editor reopens where the writer left off instead of at the first scene.
        // ⚠️ `result.restored?.scroll` is deliberately not passed (I-0133, ruled
        // 2026-08-18): the Apple layer centres the restored scene, so a document-wide
        // scroll fraction has nothing to apply to and would fight the centring. The
        // backend still returns it and `[Linux]` still consumes it.
        ScriviDiag.measure("loader.loadAll (TOTAL)") {
            loader.loadAll(
                activeSceneID: result.activeScene?.sceneID,
                restoredSelection: result.restored?.anchor
            )
        }
        // ⚠️ [I-0196] The first instrumented run PROVED loadAll finishes: 69.5 s,
        // essentially all of it inside the C ABI. ⚠️ The window STILL never
        // appeared and the app beachballed — so the freeze is AFTER this point.
        // Everything below is timed for that reason.
        // ⚠️ [I-0196] RUN 2 STOPPED EXACTLY HERE. The last output was
        // `loadAll: RESOLVED activeScene to index 1152` — the final line of
        // loadAll — and then nothing, forever. So the hang is at or just after
        // this point, NOT in the loading loop (which completed in 69.5 s).
        //
        finishLoad(result: result, loader: loader)
        return result
    }

    /// T-0523 — the main-actor tail of a load, shared by `load(at:)` and
    /// `loadAsync(at:onProgress:)`.
    ///
    /// ⚠️ **EXTRACTED RATHER THAN DUPLICATED ON PURPOSE.** Two copies of this
    /// sequence would drift, and the order here is load-bearing: `validateScenes`
    /// must run before `loader.historyCapture` is set (it establishes the session's
    /// baseline from disk), and `inspectorVisible` must be restored BEFORE
    /// `inspectorLayout` is published or the didSet writes the value straight back.
    private func finishLoad(result: OpenProjectResult, loader: ViewportSceneLoader,
                            timelineRead: LoadTimelineResult? = nil, historyOpened: Bool? = nil) {
        // Both callers set `projectRootPath` before calling this.
        let path = projectRootPath ?? ""
        authorPrompt = result.authorPrompt
        if let author = result.writingAs { adoptWritingAs(author) } else if result.authorPrompt == .chooseAuthor { authorshipRef = nil }
        loader.adoptExpandedChapters(result.expandedChapterIDs)   // [SP-226], before the Navigator first draws
        NSLog("[SCRIVI-TIMING] >>> entering: viewportLoader assignment")
        ScriviDiag.measure("viewportLoader = loader (@Observable)") {
            viewportLoader = loader
        }
        // ⚠️ [T-0570] — a failed write is the first sign the project's drive has gone.
        loader.onSaveFailed = { [weak self] in self?.refreshProjectAvailability() }
        NSLog("[SCRIVI-TIMING] <<< done: viewportLoader assignment")
        // ✅ EP-047 (SP-167, [I-0278]): the title is project.json's (I-0093's open envelope carries it); subtitle and
        // "Show chapter titles" come from the package. This Mac's old UserDefaults record is migrated once.
        projectPreferences = ProjectPreferences(projectID: result.projectID, projectRootPath: path,
                                                schemaTitle: result.projectTitle, engine: engine)

        let tlModel = TimelineViewModel()
        NSLog("[SCRIVI-TIMING] >>> entering: TimelineViewModel.load")
        ScriviDiag.measure("TimelineViewModel.load") {
            // ✅ SP-173 / I-0285 (D4): the worker's read, if the project has not changed since (one revision check, no file
            // touched). ✅ SP-197 (EP-052 S3): otherwise it is drawn anyway and read again OFF the main actor, never here.
            if let timelineRead,
               let now = try? engine.projectRevision(projectRootPath: path), now == timelineRead.revision {
                tlModel.apply(timelineRead, scenes: result.scenes)
                timelineAppliedFromWorker = true
            } else {
                tlModel.apply(timelineRead, scenes: result.scenes)
                timelineAppliedFromWorker = false
                rereadTimeline(tlModel, projectRootPath: path, loader: loader)
            }
        }
        // SP-173 (Q1): what the exclusive project lock has cost this process so far.
        let waits = coreLockWaits.withLock { $0 }
        NSLog("[SCRIVI-TIMING] timeline %@; lock waits so far: %lld ms total over %lld waits, longest %lld ms",
              timelineAppliedFromWorker ? "applied from the worker's read" : "RE-READ on the main actor",
              waits.totalMs, waits.count, waits.maxMs)
        timelineModel = tlModel

        // Open the undo/redo history for this project (best-effort — never blocks open).
        NSLog("[SCRIVI-TIMING] >>> entering: HistoryCapture.open")
        let capture = HistoryCapture(engine: engine, projectRootPath: path)
        if let historyOpened {
            // [I-0331]: `loadAsync`'s worker already opened and validated; adopt its result.
            if historyOpened { capture.adoptOpened() }
        } else {
            ScriviDiag.measure("HistoryCapture.open") { capture.open() }
            // Head-hash validation (§6.b): flag any scene changed outside Scrivi since
            // last close with an externalChange barrier (never modifies the manuscript).
            NSLog("[SCRIVI-TIMING] >>> entering: HistoryCapture.validateScenes")
            ScriviDiag.measure("HistoryCapture.validateScenes") {
                capture.validateScenes(loader.segments.map { ($0.sceneID, $0.text) })
            }
        }
        historyCapture = capture
        // I-0104: let the save path report the bytes it writes, so the head hash
        // persisted at close describes disk and the next open compares like with
        // like. Must come after validateScenes, which establishes this session's
        // baseline from the text actually on disk.
        loader.historyCapture = capture

        // Multiple copy buffers (EP-019 SP-056): mirror the persistent slots 1–9 for
        // this project. Reads history/buffers.json (empty when none loaded yet).
        NSLog("[SCRIVI-TIMING] >>> entering: BufferService init")
        bufferService = ScriviDiag.measure("BufferService init") {
            BufferService(engine: engine, projectRootPath: path)
        }

        // Scene Inspector card layout (EP-030 SP-090). Project-level and Git-visible;
        // absent on first open, in which case the ruled defaults apply (Worldbuilding
        // empty, Writing = tags/outline/todo).
        NSLog("[SCRIVI-TIMING] >>> entering: InspectorLayoutStore init")
        let layout = ScriviDiag.measure("InspectorLayoutStore init") {
            InspectorLayoutStore(engine: engine, projectRootPath: path)
        }
        // Restore the persisted hide/show state (Doc 2 AC4) BEFORE publishing the store,
        // so `inspectorVisible`'s didSet has no store to write back to. Otherwise
        // restoring would immediately re-save the value we just read.
        #if os(iOS)
        // SP-199 (user, 2026-10-31): the writing surface first — iOS opens with every panel hidden, and its show/hide
        // stays in the session (the didSets above skip the write), so an iPad never changes the Mac's saved layout.
        inspectorVisible = false
        timelineVisible = false
        navigatorVisible = false
        #else
        inspectorVisible = !layout.document.inspectorHidden
        timelineVisible = !layout.document.timelineHidden
        navigatorVisible = !layout.document.navigatorHidden
        #endif
        inspectorLayout = layout

        // Donate the project's indexable content to Spotlight (best-effort).
        NSLog("[SCRIVI-TIMING] >>> entering: donateSpotlight")
        ScriviDiag.measure("donateSpotlight") {
            donateSpotlight(projectRootPath: path)
        }
        // ⚠️ Printed at the TRUE end of load(). If the app still beachballs after
        // this table appears, the cost is in VIEW CONSTRUCTION / AppKit layout,
        // not in session loading — and that is the next place to instrument.
        ScriviDiag.report("project open: \(path)")
    }

    // Tears down this session's project: deletes Spotlight items by domain, releases any
    // security-scoped access, and clears all per-project state.
    func close() {
        // ✅ SP-197: a pending donation is cancelled; the delete runs behind one already started. The domain is the
        // projectID (the core's), so it is known even when the open's donation has not landed yet.
        spotlightJob.cancel()
        spotlightJob = SpotlightDonor.Job()
        if let domain = spotlightDomainIdentifier ?? openProjectResult?.projectID {
            SpotlightDonor.enqueueDelete(domainIdentifier: domain)
        }
        spotlightDomainIdentifier = nil

        // ⛔ [I-0328]: a close is a quit for this project — commit the history, write every dirty scene and stamp the resume
        // place, as `applicationWillTerminate` does. Without it, typing inside the 1 s autosave was lost and the project
        // reopened where it had been opened.
        saveAllDirtyBlocking()

        historyCapture?.close()
        historyCapture = nil

        bufferService = nil

        // Drop the layout store before the visibility toggle can fire its didSet against
        // a closing project — once its queued writes have landed ([I-0334]: they run off the main thread).
        inspectorLayout?.waitForSaves()
        inspectorLayout = nil

        // ⚠️ [I-0233] — RELEASE THE CORE'S INDEX FOR THIS PROJECT.
        //
        // ⚠️ ORDER MATTERS: the core registry is keyed by the project ROOT PATH, so
        // this must run while `projectRootPath` still holds it — the line below
        // clears it.
        //
        // ⚠️ THIS WAS MISSING ENTIRELY ON APPLE. T-0512 added `scrivi_close_project`
        // and was recorded Verified claiming both platforms were wired; only Linux
        // actually was, so every project opened in a macOS session kept a full
        // `ProjectIndex` resident for the life of the process — including projects
        // the writer had closed.
        //
        // ✅ `close()` is the single chokepoint every close path reaches: the red
        // button, a fullscreen tab's ✕ and ⌘W all arrive via
        // `windowWillClose → handleWindowClosed → didCloseProjectWindow`, and both
        // File ▸ Close Project commands funnel here too (macOS through
        // `windows.closeWindow`, iOS directly). ⚠️ Putting the release anywhere else
        // would cover some paths and silently miss others.
        //
        // ✅ Never throws and never writes: releasing a project the core never
        // indexed is a no-op, and a window must not fail to close over a cache.
        if let path = projectRootPath {
            engine.closeProject(projectRootPath: path)
        }

        // ⛔ Released LAST: the saves and the history close above write into the project. Released first, the quit's stamp
        // failed with a permission error and held the project's write queue — every later Tell, open or save of it was
        // refused with "earlier writes have not landed" (SP-261 live pass, 2026-12-03).
        if let url = deepLinkAccessURL {
            url.stopAccessingSecurityScopedResource()
            deepLinkAccessURL = nil
        }

        openProjectResult = nil
        projectRootPath = nil
        viewportLoader = nil
        projectPreferences = nil
        timelineModel = nil
        showProjectSettings = false
        showStaleBranches = false
        tellTarget = nil
        showWorlds = false
        pendingNavigationSceneID = nil
    }

    // Saves the current scene immediately, then refreshes the Spotlight index. Called on
    // app resign (and any time the session must flush).
    // Synchronous flush for `applicationWillTerminate`, which does not await async
    // work (I-0104/I-0108). Commits pending history first — T-0396 defers the
    // save-time commit, so without this the last typing session would be lost — then
    // writes every dirty scene, which is also what tells history the true disk bytes.
    // No Spotlight re-donation: the process is going away.
    func saveAllDirtyBlocking() {
        guard let loader = viewportLoader, let ref = authorshipRef else { return }
        historyCapture?.flush(trigger: "flush")
        loader.saveAllDirtyBlocking(engine: engine, ref: ref)
        // EP-052: the process is going away, so the queued saves land before it does. A held queue answers at once: the
        // writer was asked first ([T-0570]).
        if let path = projectRootPath { _ = try? engine.waitForWrites(projectRootPath: path, timeoutMs: -1) }
    }

    // Closes the history on the quit path (I-0104). `scrivi_history_close` writes the
    // final `state.json` checkpoint; without it every externalChange repair made during
    // the session is discarded, so the same scenes re-flag on the next launch forever.
    // Must run AFTER saveAllDirtyBlocking so the checkpoint sees the saved bytes.
    func closeHistoryBlocking() {
        historyCapture?.close()
        historyCapture = nil
    }

    // MARK: — [T-0570] Project availability (user request, 2026-09-30)

    /// True while this project's OWN folder cannot be reached — its drive unplugged.
    ///
    /// ⚠️ Found on the real rig 2026-09-30: with the drive pulled, every read failed with a
    /// raw *"Operation not permitted"* (the SANDBOX refusing a path whose grant went with
    /// the volume) and every save failed SILENTLY ([I-0259]). ✅ This drives the red banner,
    /// the writer-facing message, and the quit / close-window guards.
    private(set) var projectUnavailable = false

    /// [I-0305] — true while queued saves are being written. A close waits for them. ⚠️ Not while the queue is HELD
    /// ([SP-195] Q1 (a)): those cannot land until the drive is back, so the close asks instead ([T-0570]).
    var isWritingInBackground: Bool {
        ((viewportLoader?.scenesWritingOffMain ?? 0) > 0 && !writesHeld) || viewportLoader?.structuralInFlight == true   // [SP-191]
    }

    /// [SP-195] Q1 (a): a save could not reach the disk; the core keeps it and retries it.
    var writesHeld: Bool { viewportLoader?.writesHeld ?? false }

    /// [I-0305] — runs `then` once those writes have landed (at once when none is running).
    func whenBackgroundWritesLand(_ then: @escaping @MainActor () -> Void) {
        if let loader = viewportLoader { loader.whenOffMainWritesLand(then) } else { then() }
    }

    /// T-0628: kept writing the open could not save, because the project was changed elsewhere. The app asks about it.
    var keptConflicts: [KeptText] = []

    /// T-0628 (Q8): the pending typing and every unsaved scene queued, and all that waits written to this device. When it
    /// lands after all, the kept copy goes by itself.
    func keepHeldWrites() throws {
        guard let path = projectRootPath, let loader = viewportLoader, let ref = authorshipRef else { return }
        historyCapture?.flush(trigger: "flush")
        if unsavedSceneCount > 0 { loader.saveAllDirtyBlocking(engine: engine, ref: ref) }
        try engine.keepHeldWrites(projectRootPath: path, appSupportRoot: appSupportRoot)
    }

    func forgetKeptConflicts() {
        guard let path = projectRootPath else { return }
        try? engine.forgetKeptConflicts(projectRootPath: path, appSupportRoot: appSupportRoot)
        keptConflicts = []
    }

    var unsavedSceneCount: Int {
        viewportLoader?.segments.filter(\.isDirty).count ?? 0
    }

    /// Re-checks whether the project folder is reachable. ✅ Called from the SAME triggers
    /// that re-acquire worlds (activation, mount, unmount — `AppEnvironment.reconnectWorlds`)
    /// and from a failed save.
    ///
    /// ⚠️ When the folder comes BACK, every scene kept dirty while it was gone is saved at
    /// once — ✅ the writer's typing reaches disk without her having to touch those scenes.
    func refreshProjectAvailability() {
        guard let path = projectRootPath, !path.isEmpty else { return }
        let reachable = ProjectAvailability.isReachable(path)
        let wasUnavailable = projectUnavailable
        if projectUnavailable != !reachable {
            NSLog("[SCRIVI-DIAG] project availability: \(reachable ? "REACHABLE" : "UNAVAILABLE") \(path)")
            projectUnavailable = !reachable
        }
        if wasUnavailable && reachable {
            Task { @MainActor in await self.saveAllDirty() }
        }
    }

    func saveAllDirty() async {
        guard let loader = viewportLoader, let ref = authorshipRef else { return }

        // AC10 / T-0522 — Spotlight re-indexing is CHANGE-DRIVEN, not lifecycle-driven.
        //
        // ⚠️ Captured BEFORE the saves, because saving clears `isDirty`. Reading it
        // afterwards always sees zero and would skip forever — the mirror of the bug
        // this gate replaces.
        //
        // ⚠️ Gating on "did we write anything" does NOT work: `saveAllDirtyBlocking`
        // always writes the CURRENT scene to carry the cursor (I-0058), so a write
        // always happens even when no body changed. The question is specifically
        // whether a scene BODY changed, which is what Spotlight indexes.
        //
        // Measured cost of getting this wrong: `scrivi_extract_searchable_text` re-read
        // all 1,159 scene bodies on every `willResignActive` with `dirty=0` — 280 ms of
        // blocking main-thread work per resign, to discover nothing had changed.
        let dirtySceneIDs = loader.segments.filter(\.isDirty).map(\.sceneID)

        await loader.saveAllDirty(engine: engine, ref: ref)

        // Re-donate ONLY when a scene body actually changed — ✅ SP-197 (v0.2 S3): only THOSE scenes, off the main actor.
        if !dirtySceneIDs.isEmpty, let path = projectRootPath {
            let engine = self.engine
            SpotlightDonor.enqueue(spotlightJob) {
                try engine.extractSearchableScenes(projectRootPath: path, sceneIDs: dirtySceneIDs)
            }
        } else {
            NSLog("[SCRIVI-DIAG] spotlight: SKIPPED re-index (no dirty scene bodies)")
        }
    }

    /// SP-197 — the timeline read again off the main actor, applied if the project has not changed since (D4).
    /// shortcut: after 3 lost revision races the last read is applied anyway (autosave can outpace a slow share).
    private func rereadTimeline(_ model: TimelineViewModel, projectRootPath path: String, loader: ViewportSceneLoader) {
        let engine = self.engine
        Task { [weak self] in
            for attempt in 1...3 {
                guard let read = await Task.detached(priority: .userInitiated, operation: {
                    try? engine.loadTimeline(projectRootPath: path)
                }).value else { return }
                guard let self, self.timelineModel === model else { return }
                if attempt < 3, let now = try? engine.projectRevision(projectRootPath: path), now != read.revision {
                    continue
                }
                model.apply(read, scenes: loader.allScenes)
                model.updateDotTitles(liveTitles: loader.liveTitles, allScenes: loader.allScenes)
                return
            }
        }
    }

    // Fetches the project's indexable records via the facade and donates them to
    // Spotlight. Best-effort: indexing failures must never disrupt open/save.
    // ✅ SP-197 (EP-052 S3): on the Spotlight serial queue, never the main actor; only the domain lands here.
    func donateSpotlight(projectRootPath path: String) {
        let engine = self.engine
        SpotlightDonor.enqueue(spotlightJob, extract: {
            Logger(subsystem: "com.caposoft.scrivi", category: "Spotlight")
                .notice("extract: requesting searchable content for \(path, privacy: .public)")
            return try engine.extractSearchableText(projectRootPath: path)
        }, landed: { [weak self] domain in self?.spotlightDomainIdentifier = domain })
    }
}


// MARK: — [T-0570] Project availability, as the writer should hear it

enum ProjectAvailability {
    /// ✅ RULED 2026-09-30. ⛔ Never "missing" or "not found" for a drive that may only be
    /// unplugged ([I-0115]: a confident wrong status invites destructive remedies).
    static let title = "Project File Not Available"
    static let detail = "This project's drive isn't connected. Your changes are being kept, "
        + "but they can't be saved until you reconnect it."

    /// ⚠️ `fileExists` is false both for an unmounted volume AND for a path the sandbox now
    /// refuses (EPERM once the volume's grant is gone) — ✅ exactly the two cases meant.
    static func isReachable(_ projectRootPath: String) -> Bool {
        FileManager.default.fileExists(atPath: projectRootPath)
    }

    /// The message to show for a failed read: the ruled wording when the PROJECT itself is
    /// unreachable, ⛔ never the raw *"Operation not permitted"* ([I-0260]); otherwise the
    /// error's own description.
    static func writerMessage(for error: Error, projectRootPath: String) -> String {
        if !projectRootPath.isEmpty && !isReachable(projectRootPath) {
            return "\(title). \(detail)"
        }
        return error.localizedDescription
    }
}

import Foundation
#if os(macOS)
import AppKit
import UniformTypeIdentifiers
#elseif os(iOS)
import UIKit
#endif

// AppEnvironment — app-global state and orchestration (EP-018 / T-0192, T-0194).
//
// Holds only what is genuinely app-wide: the engine, the local author identity, and
// open/create/deep-link orchestration. Per-project state lives on ProjectSession, one
// per open project, tracked in OpenProjectRegistry and shown in its own AppKit window
// via ProjectWindowManager.
//
// `activeSession` is a convenience pointer to the most-recently-resolved window's
// session; menu commands use the frontmost window's session via @FocusedValue, not this.
@Observable @MainActor final class AppEnvironment {

    let engine = ScriviEngine()
    /// EP-061 (SP-246): the Keep — the launch panel — and which destination is showing.
    let keep: KeepModel
    /// EP-063 S2 (SP-261): the Hall — the told editions.
    let hall: HallModel
    /// EP-064 S2 (SP-268): the Arcade — the collected works, in arches.
    let arcade: ArcadeModel
    /// EP-065 S3 (SP-296): the Trunk — what was set aside, and everything ever written, searched.
    let trunk: TrunkModel
    let beginning = BeginCeremony()   // SP-302 Q9
    var story: Story?                                          // [I-0450]
    private(set) var storyTask: Task<Void, Never>?             // while it is being made: quitting waits for it

    /// `keepRoot`: tests only — a folder for keep.json other than the app's own.
    init(keepRoot: String? = nil) {
        keep = KeepModel(engine: engine, appSupportRoot: keepRoot ?? Self.appSupportPath)
        hall = HallModel(engine: engine, appSupportRoot: keepRoot ?? Self.appSupportPath)
        keep.hall = hall   // SP-296 Q9: Set Aside's withdrawal rides the Keep's undo
        arcade = ArcadeModel(engine: engine, appSupportRoot: keepRoot ?? Self.appSupportPath)
        trunk = TrunkModel(engine: engine, appSupportRoot: keepRoot ?? Self.appSupportPath, keep: keep)
        arcade.app = self
    }

    var identityResult: IdentityResult?
    var authorshipRef: AuthorshipRef?
    var bootstrapError: ScriviError?
    /// EP-058 (SP-210): the writer's pen-name menu (`<appSupport>/pen-names.json`), read at bootstrap.
    var penNames = PenNames()
    /// iPad: the app Settings sheet (the Mac has its `Settings` scene).
    var showAppSettings = false
    /// iOS: the About sheet — the iPad menu bar's and the toolbar's (SP-227 Q2).
    var showAbout = false

    // The single open project's session (single-window until T-0194). nil = no project.
    var activeSession: ProjectSession?

    // Authoritative record of which projects are open, keyed by projectID. The R3
    // non-reentrancy guard (EP-018 / T-0193): we check this before opening so an
    // already-open project is reused rather than duplicated. Single-window until T-0194,
    // then it spans all open windows.
    let openProjects = OpenProjectRegistry()

    // Open/create failure surfaced before (or instead of) a session existing. Shown by
    // LandingView / NewProjectSheet. Distinct from a session's own runtime state.
    var projectError: ScriviError?

    // MARK: - T-0523 / AC6 — load progress
    //
    // ⚠️ **I-0199 IS THE REASON THIS LIVES ON `AppEnvironment` AND NOT IN THE EDITOR.**
    // Linux put its progress bar inside the editor shell, but the editor page was not
    // the visible page until the load FINISHED — so the bar rendered where nobody
    // could see it and was hidden the instant its page appeared. It could never be
    // seen at any project size.
    //
    // On Apple the same trap is present in a different shape: every caller does
    // `await loadProject(...)` and only THEN `requestOpenWindow(...)`, so the editor
    // window DOES NOT EXIST while the load runs. The only surface reliably on screen
    // is the one the writer is already looking at — `LandingView` (or the previously
    // focused window). Publishing progress here lets that visible surface show it.
    //
    // ⚠️ Read on the main actor only; written from the worker via `await MainActor.run`.
    var loadProgress: LoadProgress?

    struct LoadProgress: Equatable {
        var projectName: String
        var scenesLoaded: Int
        var sceneCount: Int
        /// SP-173 / I-0285 (AC5): the load's steps — every scene, then the timeline read. The BAR counts these; the label
        /// counts scenes only, so it never claims a scene that does not exist.
        var stepsDone: Int = 0
        var stepsTotal: Int = 0
        /// ⚠️ False until the load has been slow enough to be worth showing (AC6 surface
        /// rule, user-ruled 2026-09-14): a ~1 s local open must not flash a bar. The
        /// worker keeps COUNTING from the first scene either way, so when the bar does
        /// appear it is already honest rather than starting at zero mid-load.
        var isVisible: Bool = false

        var fraction: Double {
            stepsTotal > 0 ? Double(stepsDone) / Double(stepsTotal) : 0
        }
    }

    /// How long a load must run before its progress bar is shown (T-0523).
    /// ⚠️ A threshold, NOT a debounce: the work starts immediately and is timed from
    /// the first scene; only the SURFACE waits.
    private static let progressRevealDelay: Duration = .milliseconds(250)

    #if os(macOS)
    // Owns the AppKit NSWindow for each open project (deterministic lifecycle; replaces
    // the abandoned WindowGroup(for:) which cached dead windows). T-0194.
    let windows = ProjectWindowManager()
    #endif

    // One-time guard so launch setup (bootstrap + URL handler + restore) runs once, even
    // though the Welcome window's .task re-fires whenever Welcome reopens.
    var didLaunchSetup = false

    // The frontmost project window's session — drives the menu bar's enabled state and
    // per-window View toggles. Set by each AppKit window when it becomes key; cleared
    // when its project closes or the Welcome window is frontmost. (AppKit windows don't
    // feed SwiftUI's @FocusedValue, so we track focus explicitly.)
    var frontmostSession: ProjectSession? {
        didSet { syncBuffersPalette() }   // re-point the palette at the new front project
    }

    /// Focus Mode (FocusMode.swift): the one project shown alone; kept over a quit.
    var focus: ProjectFocus? = ProjectFocus.load() {
        didSet {
            guard focus != oldValue else { return }
            ProjectFocus.save(focus)
            syncBuffersPalette()
        }
    }
    var focusQuestion: FocusQuestion?   // iOS: its root view asks
    var keptQuestion: ProjectSession?    // T-0628, iOS: its root view tells

    #if os(macOS)
    // The floating Copy Buffers palette (EP-019 SP-056, T-0214). It is app-global — ONE
    // panel that always mirrors the frontmost project's buffers — rather than one per
    // window, so switching projects (window or tab) re-points it at the front project's
    // slots. Owned here (not per editor view) so the single panel outlives any one window
    // and follows focus.
    let buffersPanel = BuffersPanelController()

    // Whether the Copy Buffers palette is shown. App-global (the panel is a single shared
    // surface). Toggled from View ▸ Show Buffers / ⌥⌘B.
    var buffersPaletteVisible: Bool = false {
        didSet { syncBuffersPalette() }
    }

    // Opens/closes/re-points the palette to match buffersPaletteVisible + the frontmost
    // project. Shown only when a project is front (its BufferService exists); when the
    // front window has no project (Welcome) the panel hides but the toggle state is kept,
    // so returning to a project restores it. Row actions route to the FRONT project's
    // BufferService each call, so they always act on the visible project.
    func syncBuffersPalette() {
        guard buffersPaletteVisible, !inFocus, let service = frontmostSession?.bufferService else {
            buffersPanel.close()
            return
        }
        buffersPanel.show(
            service: service,
            onPaste: { service.pasteFromBufferHandler?($0) },
            onLoadFromSelection: { service.loadSelectionHandler?($0) },
            onCut: { service.cutIntoBufferHandler?($0) },
            onClear: { service.clear(slot: $0) },
            onClose: { [weak self] in self?.buffersPaletteVisible = false })
    }
    #else
    // The Copy Buffers palette is a floating NSPanel and exists on macOS only. The
    // no-op keeps every CALLER unconditional — `frontmostSession.didSet` and the
    // editor's `.onAppear` both invoke this, and a `#if` cannot wrap a `didSet`
    // clause. Without this stub, iOS/visionOS failed with "Cannot find
    // 'syncBuffersPalette' in scope" (EP-019 SP-056 regression, fixed 2026-08-06).
    func syncBuffersPalette() {}
    #endif

    // Bridges `openWindow(id: "welcome")` so orchestration can reopen the Welcome window
    // when the last project closes. Installed by the scene on appear.
    var openWelcomeAction: (() -> Void)?

    // Set by the File ▸ New Project… menu command to ask the Welcome window to present
    // its New Project sheet. LandingView observes and clears it. The menu also reopens
    // the Welcome window so the sheet has a host.
    var requestNewProject: Bool = false

    // iOS only: set by the File ▸ Open Project… menu command to ask the showing iOS view to
    // present its .fileImporter (the iPad menu bar can't toggle a view's local @State directly).
    // Observed and cleared by the iOS root / Landing view. On macOS, Open uses an NSOpenPanel
    // directly (presentOpenProjectPanel), so this flag is unused there.
    var requestOpenImporter: Bool = false

    // [SP-206] The archive flow (ProjectArchiveFlow.swift): its progress when no project window hosts it (Landing), the
    // question it is asking (iOS — the Mac uses NSAlert), and which file the iOS archive picker is choosing.
    var archiveProgress: String?
    var archivePrompt: ArchivePrompt?
    var archivePicker: ArchivePicker?

    // File ▸ New Project…: ensure the Landing/Welcome surface is present, then ask it to show
    // the New Project sheet. On macOS the Welcome window hosts the sheet. On iOS the app is
    // single-scene — the sheet's host (LandingView) only exists when no project is open, so we
    // close the active project first to surface Landing, which then consumes the request flag.
    func presentNewProject() {
        #if os(macOS)
        openWelcomeAction?()
        #else
        closeActiveProjectForLanding()
        #endif
        requestNewProject = true
    }

    // File ▸ Open Project… on iOS: surface Landing (closing any open project on this single-scene
    // platform), then ask it to raise the document importer. (macOS uses an NSOpenPanel directly.)
    func presentOpenImporter() {
        #if !os(macOS)
        closeActiveProjectForLanding()
        #endif
        requestOpenImporter = true
    }

    // File ▸ Import Archive… on iOS: as Open — surface Landing on this single-scene platform, then pick the archive.
    func presentImportArchive() {
        #if os(macOS)
        presentImportArchivePanel()
        #else
        closeActiveProjectForLanding()
        archivePicker = .archive
        #endif
    }

    #if !os(macOS)
    // iOS single-scene helper: close the open project so the Landing view (which hosts the
    // New Project sheet and the Open document importer) returns to the single window.
    func closeActiveProjectForLanding() {
        if let pid = activeSession?.openProjectResult?.projectID {
            closeProject(projectID: pid)
        }
    }
    #endif

    // Opens — or, for an already-open project, focuses (R3) — the AppKit window for a
    // project whose session is already loaded+registered. The registry is the
    // authoritative R3 guard.
    func requestOpenWindow(for projectID: String) {
        guard let session = openProjects.session(for: projectID) else { return }
        #if os(macOS)
        windows.openOrFocus(session: session, env: self)
        #endif
    }

    // Called by ProjectWindowManager when a project window is closed by the user (red
    // button or ⌘W). Tears down the session and reopens Welcome if it was the last.
    func didCloseProjectWindow(projectID: String) {
        closeProject(projectID: projectID)
    }

    var appSupportRoot: String { Self.appSupportPath }
    nonisolated static var appSupportPath: String {
        FileManager.default.urls(for: .applicationSupportDirectory, in: .userDomainMask)
            .first!.path(percentEncoded: false)
    }

    func bootstrap() async {
        let displayName = ProcessInfo.processInfo.hostName
        do {
            let result = try engine.ensureLocalIdentity(
                displayName: displayName,
                appSupportRoot: appSupportRoot
            )
            identityResult = result
            authorshipRef = AuthorshipRef(
                identityID: result.identityID,
                personaID: result.defaultPersonaID,
                displayName: result.displayName
            )
            print("[Scrivi] Identity: \(result.identityID) (new: \(result.createdNewIdentity))")
            // SP-277: off the main thread — the Hall's folder (its grant first) may be a share that is slow to answer.
            let engine = engine, root = appSupportRoot
            penNames = (try? await Task.detached {
                HallModel.activateFolder()
                return try engine.getPenNames(appSupportRoot: root)
            }.value) ?? PenNames()
        } catch let e as ScriviError {
            bootstrapError = e
            print("[Scrivi] Bootstrap failed: \(e.message)")
        } catch {
            print("[Scrivi] Bootstrap unexpected error: \(error)")
        }
    }

    // True from applicationWillTerminate onward. While terminating, the cascade of window
    // closes must NOT rewrite the manifest (that would wipe it to empty) — the manifest is
    // frozen to the set that was open at quit. (R4 / T-0195.)
    private(set) var isTerminating = false

    // Writes the current open-project set to the session manifest (R4 / T-0195), so the
    // next launch restores exactly these windows. Suppressed during termination.
    private func persistOpenManifest() {
        guard !isTerminating else { return }
        OpenSessionManifest.save(projectIDs: openProjects.openProjectIDs)
    }

    // Called on applicationWillTerminate: freeze the manifest to the still-open set
    // BEFORE the quit-time window-close cascade empties the registry.
    func beginTermination() {
        OpenSessionManifest.save(projectIDs: openProjects.openProjectIDs)
        isTerminating = true

        // I-0104/I-0108: SAVE EVERY DIRTY SCENE BEFORE QUITTING.
        //
        // Nothing did this. `saveAllDirty` ran only on willResignActive, so quitting
        // straight from an active window wrote nothing — the writer lost the scene
        // selection they had, and, worse, history had committed events for text that
        // never reached disk. The next open then compared a head describing edits the
        // file did not contain and raised an `externalChange` barrier, every launch,
        // forever. T-0396 widened the window (the save-time commit is deferred), but
        // the missing quit-time save is the root of it.
        //
        // Synchronous on purpose: `applicationWillTerminate` does not wait for async
        // work, so a Task here would be cut off mid-write. The engine calls underneath
        // are synchronous C ABI calls, so this is a direct call, not a bridge.
        NSLog("[SCRIVI-DIAG] === applicationWillTerminate ===")
        for session in openProjects.sessions.values {
            session.saveAllDirtyBlocking()
        }

        // I-0104 — THE barrier loop. Quitting never CLOSED the history, so
        // `scrivi_history_close` (and with it the final `checkpoint()`) never ran, and
        // `state.json` was never rewritten.
        //
        // That is why the writer's 14 stuck scenes re-flagged on every single launch,
        // whether or not they were edited: each open detected the stale baseline,
        // recorded a barrier, and re-seeded the floor correctly — and then the repair
        // died with the process. Forensics showed the floor had been right for 77
        // consecutive repairs while `state.json` stayed frozen on floor #2 of 79.
        //
        // Proof: an instrumented probe that opened, validated every scene, and CLOSED
        // the history healed all 14 in a single cycle. The repair logic was never
        // broken — nothing was persisting it.
        for session in openProjects.sessions.values {
            session.closeHistoryBlocking()
        }
    }

    // Restores all project windows that were open at last quit (R4 / T-0195). Skips any
    // project whose bookmark no longer resolves (moved/deleted) — best-effort. Called
    // once after bootstrap.
    func restoreOpenProjects() async {
        // ⚠️ I-0150: NEVER restore a real project under a test run.
        //
        // `ScriviInteropTests` is a HOSTED bundle (`TEST_HOST = Scrivi.app/…/Scrivi`),
        // so `xcodebuild test` does not merely link against the app — it LAUNCHES it.
        // Launch called this, which resolved the writer's saved bookmarks and reopened
        // her actual projects under whatever code had just been compiled.
        //
        // ⚠️ **This is how SP-118's reconciliation silently rewrote
        // `the-twisted-remains-of-myself.inkwyn` while the user had Scrivi closed** —
        // a test run, not a launch, did it. The repair happened to be correct; a
        // buggy core would have written the bug into her real writing with no
        // launch, no prompt, and no record beyond a file mtime.
        //
        // ⚠️ Checking `pgrep Scrivi` before testing does NOT protect against this and
        // reads as though it does. That check exists because a RUNNING instance
        // blocks the test runner — the converse hazard, that the run STARTS the app,
        // is the one that matters here.
        //
        // The environment variable is XCTest's own marker, set by the runner in the
        // host process; Swift Testing runs inside the same XCTest-hosted bundle, so
        // it is covered too.
        guard !Self.isRunningUnderTests else {
            print("[Scrivi] Test host detected — project restore suppressed (I-0150).")
            return
        }

        // ⚠️ `SCRIVI_NO_PROJECT_LOAD=1` — DELIBERATELY SUPPRESS SESSION RESTORE.
        //
        // Launch to the Welcome window with no project open, whatever was open at last
        // quit. ✅ The manifest is NOT rewritten, so a normal launch afterwards restores
        // exactly what it would have.
        //
        // ⚠️ WHY IT EXISTS: measuring or reproducing anything against a CHOSEN project is
        // hampered when the app reopens the previous one on top of it — and the obvious
        // workaround (open the real project once to clear it) is precisely what must not
        // happen when the previous project is the writer's real work.
        //
        // ⚠️ IT IS AN ENVIRONMENT VARIABLE AND **MUST NOT** BECOME A LAUNCH ARGUMENT.
        // ⚠️ [I-0201]: Scrivi declares `CFBundleDocumentTypes`, so AppKit treats a
        // non-option launch argument as a DOCUMENT TO OPEN — it resolves the argument as
        // a file path, finds nothing, and ABANDONS THE LAUNCH before the app initialises.
        // ⚠️ The symptom is total and silent: no window, no console, no crash, no threads.
        // ✅ This shipped once as `--no-project-load` and cost an afternoon's bisect.
        // ✅ Environment variables never reach that path.
        guard !Self.suppressProjectRestore else {
            print("[Scrivi] SCRIVI_NO_PROJECT_LOAD — session restore suppressed; manifest intact.")
            return
        }

        // SP-246 Q9/Q13: only "Resume previous workspace" brings the project windows back. The manifest is left intact.
        // A project left in Focus opens again whatever the setting (AC7), and first.
        var saved = StartupBehavior.current.restoresProjects ? OpenSessionManifest.load() : []
        if let id = focus?.projectID {
            saved.removeAll { $0 == id }
            saved.insert(id, at: 0)
        }
        guard !saved.isEmpty else { return }
        #if os(macOS)
        let toRestore = saved
        #else
        // [SP-224] One window shows one project, and a project tapped in Files wins over the last session.
        guard launchURL == nil || focus != nil else { return }   // in Focus, she is asked first (`mayLeaveFocus`)
        let toRestore = Array(saved.prefix(1))
        #endif
        for projectID in toRestore {
            // Only attempt projects we can still resolve; a failed one is silently skipped
            // (its window simply won't reappear). ensureOpenAndShow opens each window.
            if ProjectBookmarkStore.hasBookmark(projectID: projectID) {
                let restored = await ensureOpenAndShow(projectID: projectID, restoring: true)
                #if !os(macOS)
                // A Files tap that arrived DURING this load is opening its own project: this one must not stay registered
                // behind it (or take the screen when it finishes last) — unless it is that very project.
                if focus == nil, let launchURL, let restored, !Self.url(launchURL, names: restored) {
                    closeProject(projectID: projectID)
                }
                #endif
            }
        }
        if focus != nil, !inFocus { endFocus() }   // its project did not come back
        // Rewrite the manifest to the set that actually came back.
        persistOpenManifest()
    }

    #if !os(macOS)
    /// [SP-224] The URL (a Files tap, a `scrivi://` link) that launched or reached the app. Set by `.onOpenURL` before anything
    /// awaits, so the session restore can give way to it.
    var launchURL: URL?

    /// A false "different" would close the tapped project: compare without a trailing slash or the /private symlink.
    nonisolated static func samePackage(_ url: URL, _ path: String) -> Bool {
        func canonical(_ u: URL) -> String {
            var p = u.standardizedFileURL.resolvingSymlinksInPath().path(percentEncoded: false)
            while p.count > 1, p.hasSuffix("/") { p.removeLast() }
            return p
        }
        return canonical(url) == canonical(URL(filePath: path))
    }

    private static func url(_ url: URL, names session: ProjectSession) -> Bool {
        if url.isFileURL {
            guard let root = session.projectRootPath else { return false }
            return samePackage(url, root)
        }
        return ScriviDeepLink(url: url)?.projectID == session.openProjectResult?.projectID
    }
    #endif

    /// True when this process is hosting a test bundle (I-0150).
    ///
    /// ⚠️ Deliberately a stored `let`, evaluated once at first use: a test could
    /// legitimately mutate the environment, and a restore decision must not change
    /// underneath the app mid-run.
    ///
    /// ⚠️ `nonisolated`: this reads only the process environment and touches no
    /// actor state, so it must be checkable from anywhere — including a test that
    /// asserts the guard is live, and any future non-main-actor caller that is about
    /// to touch a real project.
    nonisolated static let isRunningUnderTests: Bool =
        ProcessInfo.processInfo.environment["XCTestConfigurationFilePath"] != nil
        || ProcessInfo.processInfo.environment["XCTestBundlePath"] != nil
        || ProcessInfo.processInfo.environment["XCTestSessionIdentifier"] != nil

    /// True when the operator asked for a launch with NO project restored.
    ///
    /// Set `SCRIVI_NO_PROJECT_LOAD=1` (Product ▸ Scheme ▸ Edit Scheme ▸ Run ▸ Arguments ▸
    /// Environment Variables), or export it before launching from a shell.
    ///
    /// ⚠️ **ENVIRONMENT VARIABLE ONLY — there is deliberately no launch-argument form.**
    /// ⚠️ See [I-0201]: this app declares `CFBundleDocumentTypes`, so ANY unrecognised
    /// launch argument makes AppKit abandon the launch silently. ⚠️ Adding a
    /// `CommandLine.arguments` check here would not help — the app never runs to read it.
    ///
    /// ⚠️ Suppresses the RESTORE only. Opening a project by hand, by deep link, or from
    /// Recent Projects all still work — ✅ the app simply starts empty, and the
    /// open-session manifest is left UNTOUCHED, so this cannot lose the writer's windows.
    ///
    /// ⚠️ Stored `let` for the same reason as `isRunningUnderTests`: the decision must not
    /// change underneath the app mid-run.
    nonisolated static let suppressProjectRestore: Bool =
        ProcessInfo.processInfo.environment["SCRIVI_NO_PROJECT_LOAD"] != nil

    // Builds a fresh ProjectSession with the app-global dependencies injected.
    private func makeSession() -> ProjectSession {
        ProjectSession(
            engine: engine,
            authorshipRef: authorshipRef,
            appSupportRoot: appSupportRoot,
            identityID: identityResult?.identityID ?? ""
        )
    }

    // Loads the project at `path` into a registered session and returns it. If the
    // project is already open (matched by projectID via the registry), the existing
    // session is reused rather than duplicated (R3). Records a bookmark so the project
    // can later be reopened/restored by projectID alone. On failure, surfaces
    // projectError and returns nil.
    //
    // This does NOT open a window — callers open/focus a window via
    // `requestOpenWindow(for:using:)` with the returned session's projectID.
    @discardableResult
    /// `admit`: SP-246 Q4/Q10 — Begin a Story, Add a Work… and the menu bar's New / Import put the work on the Keep; every
    /// other open (File ▸ Open, Open Recent, a Files tap, a deep link, the restore) does NOT.
    func loadProject(at path: String, bookmarkURL: URL? = nil, admit: Bool = false) async -> ProjectSession? {
        projectError = nil
        // [SP-293] T-0897: a Finder copy keeps the work's projectID. Ask BEFORE it opens — it may be the wrong copy — and
        // never let it take the original's bookmark or Keep tile.
        // shortcut: reads the package's summary first (a fixed few files while its summary cache is current); cache the ID if opens slow.
        let engine = engine
        let openedID = await Task.detached { try? engine.projectSummary(projectRootPath: path).projectID }.value
        var original: String?, replaces = false
        if let openedID, let o = await originalOfCopy(projectID: openedID, at: path) {
            let name = (path as NSString).lastPathComponent
            switch await askAboutVersion(CopyQuestion(copyName: name, originalPath: o, place: keep.whereabouts(of: openedID), admits: admit)) {
            case .cancel: return nil
            case .open: break
            case .setOtherAside:
                if let open = openProjects.session(for: openedID)?.projectRootPath, ProjectBookmarkStore.standard(open) != ProjectBookmarkStore.standard(path) {
                    projectError = ScriviError(code: -1, message: "“\((open as NSString).lastPathComponent)” is open. Close it to put “\(name)” in its place.")
                    return nil
                }
                replaces = true
            }
            original = o
        }
        let session = makeSession()
        do {
            // T-0523 / AC6: the load runs on a worker; progress is published to the
            // surface the writer is ALREADY looking at (see `loadProgress`).
            let name = (path as NSString).lastPathComponent
            loadProgress = LoadProgress(projectName: name, scenesLoaded: 0, sceneCount: 0)

            // ⚠️ The bar is revealed only if the load is still running after the delay.
            // A fast local open therefore shows NOTHING rather than a flash; a slow or
            // network open shows an already-accurate bar because counting started at
            // scene one regardless (see LoadProgress.isVisible).
            let reveal = Task { @MainActor in
                try? await Task.sleep(for: Self.progressRevealDelay)
                guard !Task.isCancelled, loadProgress != nil else { return }
                loadProgress?.isVisible = true
            }
            defer { reveal.cancel(); loadProgress = nil }

            let result = try await session.loadAsync(at: path) { done, total in
                // ⚠️ Called from the WORKER. [I-0198] is exactly this boundary: it must
                // not touch observable state directly. Hop to the main actor, and only
                // for every 25th scene so a 1,156-scene load posts ~46 updates, not 1,156.
                guard done == total || done % 25 == 0 else { return }
                Task { @MainActor in
                    guard var p = self.loadProgress else { return }
                    // `total` = scenes + 1: the timeline read is the last step (SP-173).
                    p.stepsDone    = done
                    p.stepsTotal   = total
                    p.sceneCount   = max(total - 1, 0)
                    p.scenesLoaded = min(done, p.sceneCount)
                    self.loadProgress = p
                }
            }
            // R3: if this project is already open, reuse the registered session and
            // discard the one we just loaded.
            if let existing = openProjects.session(for: result.projectID) {
                session.close()
                activeSession = existing
                if admit { await keep.admit(projectID: result.projectID, path: existing.projectRootPath ?? path) }
                return existing
            }
            openProjects.register(session)
            activeSession = session
            askAboutKeptConflicts(session)   // T-0628
            session.readFileInfo()   // [SP-293] T-0663: before the writer's first save
            // Record a bookmark so this project can be reopened/restored by projectID
            // (the per-window path resolves the path from here). Panel-opens pass the
            // user-picked URL; other callers may omit it.
            if let url = bookmarkURL, original == nil {
                ProjectBookmarkStore.record(projectID: result.projectID, url: url)
            }
            if let url = bookmarkURL, original == nil || replaces {   // SP-314: its own; the Keep's lists say when it is the work's
                ProjectBookmarkStore.record(projectID: ProjectBookmarkStore.versionKey(result.projectID, at: session.projectRootPath ?? path), url: url)
            }
            // ⚠️ Re-acquire sandbox access to this project's WORLDS before anything
            // reads them. A world lives outside the .inkwyn package, so the project
            // bookmark does not cover it; without this the package is unreadable and
            // ScriviCore reports the world as unavailable — and since T-0409 made
            // every worldbuilding kind world-scoped, that blocks creating a
            // character at all. Best-effort: a world with no stored grant stays
            // unavailable and is repairable via Worlds → "Locate…".
            activateWorlds(for: session)
            persistOpenManifest()
            if admit, original == nil {
                await keep.admit(projectID: result.projectID, path: session.projectRootPath ?? path)
            } else if replaces {
                await keep.admitInstead(projectID: result.projectID, path: session.projectRootPath ?? path)
            }
            return session
        } catch let e as ScriviError {
            projectError = e
            return nil
        } catch {
            projectError = ScriviError(code: -1, message: error.localizedDescription)
            return nil
        }
    }

    /// [SP-293] T-0897: where the work with this projectID already lives, when it is in the Keep, that is somewhere else than
    /// `path`, and the package there still holds the work — i.e. `path` is another version of it. nil when the work is not in the
    /// Keep (SP-314: one set aside in the Trunk is no hindrance), or has moved away.
    private func originalOfCopy(projectID: String, at path: String) async -> String? {
        if !keep.loaded { await keep.load() }   // a launch straight into a project has not read the Keep yet
        guard let kept = keep.works.first(where: { $0.id == projectID }) else { return nil }
        let engine = engine
        return await Task.detached {
            try? KeepModel.withProjectPath(of: kept) { there in
                func real(_ p: String) -> URL { URL(fileURLWithPath: p).standardizedFileURL.resolvingSymlinksInPath() }
                guard real(there) != real(path), try engine.projectSummary(projectRootPath: there).projectID == projectID else { return nil }
                return there
            }
        }.value ?? nil
    }

    /// [SP-293] T-0897, SP-314 Q9: the question before another version of a work in the Keep opens. The Mac asks with an app-modal
    /// alert (any window may be in front); iOS through `copyQuestion`, which its root view presents.
    struct CopyQuestion: Identifiable {
        enum Answer { case cancel, open, setOtherAside }
        let id = UUID()
        let copyName: String
        let originalPath: String
        let place: String   // "in the Keep" | "on the Shelf"
        let admits: Bool    // Add a Work…: this one can take the other's place
        var answer: @MainActor (Answer) -> Void = { _ in }
        static let title = "Another version is in the Keep"   // short: a long title ran off Linux's dialog (user, 2026-12-17)
        var message: String {
            "Another version of this work is \(place), at \(originalPath). "
                + (admits ? "Set it aside in the Trunk and put “\(copyName)” in its place?" : "Inkwyn can open “\(copyName)” without adding it to the Keep.")
        }
    }
    var copyQuestion: CopyQuestion?

    private func askAboutVersion(_ question: CopyQuestion) async -> CopyQuestion.Answer {
        #if os(macOS)
        let alert = NSAlert()
        alert.messageText = CopyQuestion.title
        alert.informativeText = question.message
        let answers: [(String, CopyQuestion.Answer)] = (question.admits ? [("Set the Other Aside", .setOtherAside)] : []) + [("Open the Copy", .open), ("Cancel", .cancel)]
        for (title, _) in answers { alert.addButton(withTitle: title) }
        return answers[alert.runModal().rawValue - NSApplication.ModalResponse.alertFirstButtonReturn.rawValue].1
        #else
        return await withCheckedContinuation { done in
            var asked = question
            asked.answer = { [weak self] answer in
                guard let self, self.copyQuestion != nil else { return }   // answered once
                self.copyQuestion = nil
                done.resume(returning: answer)
            }
            copyQuestion = asked
        }
        #endif
    }

    // Re-acquires security-scoped access to every world this project binds.
    //
    // Called on the load path so the FIRST world read already sees a readable
    // package. Listing worlds is itself safe without access — the bindings live
    // inside the .inkwyn package — so this can enumerate before activating.
    private func activateWorlds(for session: ProjectSession) {
        // [SP-225] On iOS too: since [SP-224] the store resolves there, and a world outside the project's folder is unreadable without it.
        guard let root = session.projectRootPath else { return }
        guard let worlds = try? session.engine.listWorlds(projectRootPath: root).worlds else { return }
        WorldBookmarkStore.activateAll(worldIDs: worlds.map(\.worldID))
    }

    /// `activateWorlds`, its core read off the main actor ([I-0334]). `WorldBookmarkStore` is lock-guarded.
    private static func activateWorldsOffMain(for session: ProjectSession) async {
        guard let root = session.projectRootPath else { return }
        let engine = session.engine
        await Task.detached(priority: .userInitiated) {
            guard let worlds = try? engine.listWorlds(projectRootPath: root).worlds else { return }
            WorldBookmarkStore.activateAll(worldIDs: worlds.map(\.worldID))
        }.value
    }

    /// Re-acquires world access for **every open project**, then refreshes their
    /// pending reports (I-0123).
    ///
    /// ⚠️ **Why this exists.** `activateWorlds` used to run in `loadProject` and
    /// nowhere else — once, at open. A world whose volume was absent *at that moment*
    /// therefore had no security-scoped grant, and **nothing ever tried again**: when
    /// the writer plugged the drive back in, the package was physically present and
    /// still unreadable to the sandbox. Links stayed pending, "Add Character" reported
    /// no world, and only relaunching fixed it.
    ///
    /// The recovery capability was already complete — `WorldBookmarkStore.activate` is
    /// idempotent and even refreshes a stale bookmark in place. **Only the trigger was
    /// missing**, which is the same shape as I-0117 and SP-099's R4 finding: the
    /// capability shipped, the surface did not.
    ///
    /// ⚠️ **I-0207: the "cheap enough to run on every foreground" claim below was
    /// WRONG, and it is corrected here rather than deleted because it is exactly
    /// what stopped this function being suspected.** The estimate counted
    /// `listWorlds` + one bookmark resolve per world and **omitted
    /// `worldWarning.reload`**, which is where ~99% of the measured cost actually
    /// is: `reload` calls `listPendingEdges`, a synchronous C ABI sweep that
    /// resolves *every endpoint of every edge*. Measured by `sample` 2026-09-14 at
    /// **81% of the main thread**, producing a 1–3 s beachball on every click back
    /// into the app.
    ///
    /// ⚠️ **AND IT RAN ONCE PER OPEN WINDOW.** The `didBecomeActive` observer lived
    /// on `ManuscriptEditorView` — a **per-window** view — while this function loops
    /// **every session**. With N windows open that is N sweeps × N sessions = **N²
    /// session-reloads per activation**. `coalescedReconnectWorlds()` below is the
    /// fix; ⚠️ **call that from notification observers, never this directly.**
    ///
    /// Cheap enough to run on every foreground: one `listWorlds` plus one bookmark
    /// resolve per bound world, and `startAccessingSecurityScopedResource` on an
    /// already-active URL is a no-op.
    func reconnectWorlds() {
        for (_, session) in openProjects.sessions {
            // ⚠️ [T-0570] — the PROJECT first: its drive coming back is what lets the
            // kept edits be saved, and its going is what the red banner reports.
            session.refreshProjectAvailability()
            // T-0523 / [I-0207] half (b): the pending-edge sweep is the expensive part
            // and it runs OFF the main thread. ✅ [I-0334] (SP-201): so does `activateWorlds`'s
            // `listWorlds` — on the main thread it waited 16 s for the project's lock
            // behind a Replace All's saves when the writer came back to Scrivi. It stays
            // FIRST, in the same task — [I-0123] exists because the sandbox grant must be
            // re-taken before anything tries to read the package.
            let s = session
            Task { @MainActor in
                await Self.activateWorldsOffMain(for: s)
                await s.worldWarning.reloadAsync(engine: s.engine,
                                                 projectRootPath: s.projectRootPath ?? "")
                // I-0128: tell the inspector cards to re-read. They key on sceneID, which
                // does not change when a drive comes back, so without this the writer had
                // to switch scenes before her objects relinked on screen.
                s.bumpWorldRevision()
            }
        }
    }

    /// I-0207: coalesces bursts of `reconnectWorlds()` into one run.
    ///
    /// ⚠️ **Why coalescing rather than moving the observer.** The obvious fix is to
    /// subscribe once at app level instead of per window. That is necessary but NOT
    /// sufficient: `didBecomeActive` is legitimately delivered more than once around
    /// a single activation (the sample shows it arriving both nested inside the
    /// click's `_NXFinishActivation` and again as the standalone activation event),
    /// and mount/unmount can coincide with a foreground. ⚠️ **Deduplicating the
    /// SUBSCRIBER without deduplicating the CALL would still double-run.**
    ///
    /// ⚠️ **Why a flag and not a timer.** A debounce would DELAY the world
    /// re-acquisition, and [I-0123] exists precisely because that work happened too
    /// late. This runs on the **first** call of a burst and suppresses only the
    /// redundant repeats within the same run-loop turn, so the writer's drive comes
    /// back exactly as fast as before.
    func coalescedReconnectWorlds() {
        if reconnectScheduled { return }
        reconnectScheduled = true
        // Cleared at the end of the current run-loop turn, so a later, genuinely new
        // activation is never suppressed.
        DispatchQueue.main.async { [weak self] in self?.reconnectScheduled = false }
        reconnectWorlds()
    }

    #if os(macOS)
    /// ⚠️ [T-0570] — ruled 2026-09-30: WARN before quitting or closing a window while edits
    /// cannot be saved because the project's drive is gone. ✅ Returns true to proceed.
    /// ⚠️ Re-checks availability first: if the drive is BACK, nothing is lost — the normal
    /// quit/close path saves — so no prompt.
    /// Tests answer the question (the unsavable scene count, the action) instead of the modal.
    /// T-0628 (Q8): `keep` is the first choice; `lose` closes and loses them.
    enum UnsavableAnswer { case keep, cancel, lose }
    @ObservationIgnored var onConfirmDiscardingUnsavable: ((Int, String) -> UnsavableAnswer)?
    func confirmDiscardingUnsavable(in sessions: [ProjectSession], action: String) -> Bool {
        var unsaved = 0
        var held: [ProjectSession] = []
        for s in sessions {
            s.refreshProjectAvailability()
            guard s.projectUnavailable || s.writesHeld else { continue }   // [SP-195] Q3
            unsaved += s.unsavedSceneCount
            if s.unsavedSceneCount > 0 || s.writesHeld { held.append(s) }
        }
        // A held split or merge alone leaves no scene unsaved: it is kept without asking, since nothing is lost by it.
        let answer: UnsavableAnswer = unsaved == 0 ? .keep : askAboutUnsavable(unsaved, action: action)
        guard answer == .keep else { return answer == .lose }
        do {
            for s in held { try s.keepHeldWrites() }
            return true
        } catch {
            NSLog("[SCRIVI-DIAG] keeping the held writes FAILED: \(error)")
            guard onConfirmDiscardingUnsavable == nil else { return false }
            let alert = NSAlert()
            alert.alertStyle = .critical
            alert.messageText = "The changes could not be kept"
            alert.informativeText = "\(error.localizedDescription) Nothing has been closed or lost."
            alert.runModal()
            return false
        }
    }

    private func askAboutUnsavable(_ unsaved: Int, action: String) -> UnsavableAnswer {
        if let hook = onConfirmDiscardingUnsavable { return hook(unsaved, action) }
        let alert = NSAlert()
        alert.alertStyle = .critical
        alert.messageText = "Some changes can't be saved"
        alert.informativeText = "\(unsaved) scene\(unsaved == 1 ? " has" : "s have") changes that "
            + "can't be saved because the project's drive isn't connected. Keep them on this computer and they are "
            + "saved when you next open the project, or \(action.lowercased()) and lose them."
        alert.addButton(withTitle: "Keep Them on This Computer")   // ✅ the default: nothing is lost
        alert.addButton(withTitle: "Cancel")
        alert.addButton(withTitle: "\(action) Anyway").hasDestructiveAction = true
        switch alert.runModal() {
        case .alertFirstButtonReturn: return .keep
        case .alertThirdButtonReturn: return .lose
        default: return .cancel
        }
    }
    #endif

    /// True only within one run-loop turn of a `coalescedReconnectWorlds()` call.
    private var reconnectScheduled = false

    // Ensures a project is open and its window is shown/focused (EP-018 / T-0194).
    //   • already open → focus its existing window (R3).
    //   • not open → resolve the path from ProjectBookmarkStore, load, register, open a
    //     window (also the restore-on-launch path for R4 / T-0195).
    // Returns the live session, or nil if it can't be resolved/loaded.
    #if os(macOS)
    static let cannotReopenMessage = "This project could not be reopened. Open it once from the Welcome window."
    #else
    static let cannotReopenMessage = "This project could not be reopened. Open it again from Files."   // [SP-224] Q3
    #endif

    @discardableResult
    func ensureOpenAndShow(projectID: String, restoring: Bool = false) async -> ProjectSession? {
        if !restoring {
            guard await mayLeaveFocus(same: focus?.projectID == projectID) else { return nil }
        }
        if let existing = openProjects.session(for: projectID) {
            requestOpenWindow(for: projectID)   // focus existing window
            return existing
        }
        guard let resolved = ProjectBookmarkStore.resolve(projectID: projectID) else {
            projectError = ScriviError(
                code: -1,
                message: Self.cannotReopenMessage)
            return nil
        }
        let session = await loadProject(at: resolved.url.path(percentEncoded: false))
        if let session {
            session.deepLinkAccessURL = resolved.didStartAccess ? resolved.url : nil
            if let pid = session.openProjectResult?.projectID {
                requestOpenWindow(for: pid)
            }
        } else if resolved.didStartAccess {
            resolved.url.stopAccessingSecurityScopedResource()
        }
        return session
    }

    /// Replaces the pen-name menu on disk, then here.
    func savePenNames(_ names: PenNames) throws {
        try engine.putPenNames(appSupportRoot: appSupportRoot, names)
        penNames = (try? engine.getPenNames(appSupportRoot: appSupportRoot)) ?? names   // SP-260: with the core's IDs
    }

    /// SP-276 live pass: a rename keeps the pen name's ID, so its editions keep their tab (a whole-list save would not).
    func renamePenName(id: String, to name: String) throws {
        try engine.renamePenName(appSupportRoot: appSupportRoot, id: id, newName: name)
        penNames = try engine.getPenNames(appSupportRoot: appSupportRoot)
    }

    /// SP-210 Q2/Q3: a name the writer types as an author joins the menu; the first one becomes the default.
    func rememberPenName(_ name: String) {
        let name = name.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !name.isEmpty, !penNames.penNames.contains(name) else { return }
        var next = penNames
        next.penNames.append(name)
        if next.default.isEmpty { next.default = name }
        try? savePenNames(next)   // the menu is a convenience: a failed save never blocks crediting the work
    }

    /// [I-0450] The story being made from a Mosaic, or last made: said on the Landing Page, whatever it shows, until dismissed.
    struct Story {
        let title: String, path: String
        let mosaicID: String, state: String   // the Mosaic it is made from, as it was
        var fraction: Double?                 // nil: its sources are still being read
        var projectID: String?                // made, and in the Keep
        var error: String?
        var skipped: [MosaicBegun.Skipped] = []
        /// Made: said in the notice. false: the Mosaic may still answer with the ceremony.
        var told = false
        var making: Bool { projectID == nil && error == nil }
    }

    /// Why nothing can be made at `path`; nil: it can. Asked before the sheet closes, so she can choose again.
    nonisolated static func cannotMake(at path: String, scope: URL?) -> String? {
        let held = scope?.startAccessingSecurityScopedResource() ?? false
        defer { if held { scope?.stopAccessingSecurityScopedResource() } }
        let files = FileManager.default
        if files.fileExists(atPath: path) { return "Something with that name is already there. Choose another name or place." }
        do { try files.createDirectory(atPath: path, withIntermediateDirectories: false) } catch { return "Inkwyn cannot make a folder there: \(error.localizedDescription)" }
        try? files.removeItem(atPath: path)
        return nil
    }

    /// SP-302 (T-0931): a new work from the open Mosaic's order — in the Keep, never opened. Made in the background, one at a time:
    /// `story` says how far it has come and how it ended. `scope`: the picked folder it is made in (iOS).
    func beginStory(from mosaics: MosaicModel, at path: String, title: String, slug: String, author: String, form: LiteraryForm, scope: URL? = nil) {
        guard storyTask == nil, let m = mosaics.mosaic else { return }
        story = Story(title: title, path: path, mosaicID: m.mosaicID, state: m.eventID)
        guard let ref = authorshipRef else { story?.error = "Identity not bootstrapped"; return }
        let held = scope?.startAccessingSecurityScopedResource() ?? false
        let author = author.trimmingCharacters(in: .whitespacesAndNewlines)
        let asking = Task { [engine] in
            while !Task.isCancelled {
                if let p = try? engine.mosaicBeginProgress(projectRootPath: path) { story?.fraction = p.reading == true ? nil : p.fraction }
                try? await Task.sleep(for: .milliseconds(150))
            }
        }
        #if os(iOS)
        // Half a minute more when she leaves Inkwyn. Given back when it runs out, or iOS ends the app; the story then goes on when she returns.
        var kept = UIBackgroundTaskIdentifier.invalid
        let giveBack = { @MainActor in
            if kept != .invalid { UIApplication.shared.endBackgroundTask(kept) }
            kept = .invalid
        }
        kept = UIApplication.shared.beginBackgroundTask(withName: "Begin a Story") { MainActor.assumeIsolated { giveBack() } }
        #endif
        storyTask = Task {
            do {
                let made = try await mosaics.begin(MosaicBegin(projectRootPath: path, title: title, slug: slug, form: form.rawValue,
                                                               identityID: ref.identityID, personaID: ref.personaID, displayName: author))
                asking.cancel()
                if let id = made.projectID {
                    rememberPenName(author)
                    ProjectBookmarkStore.record(projectID: id, url: URL(fileURLWithPath: path))
                    if !keep.loaded { await keep.load() }
                    await keep.admit(projectID: id, path: path)
                    story?.skipped = made.skipped ?? []
                    // The ceremony is for a writer still looking at the Mosaic as she left it. One who has gone on is told, and stays where she is.
                    story?.told = !(keep.destination == .trunk && mosaics.mosaic?.mosaicID == m.mosaicID && mosaics.mosaic?.eventID == m.eventID)
                    story?.projectID = id
                }
            } catch {
                asking.cancel()
                story?.error = (error as? ScriviError)?.message ?? error.localizedDescription
            }
            if held { scope?.stopAccessingSecurityScopedResource() }
            storyTask = nil
            #if os(iOS)
            giveBack()
            #endif
        }
    }

    /// SP-210 Q3: the project's first author is `author` (New Project's Author field), never the host name.
    func createProject(at path: String, title: String, slug: String, author: String, form: LiteraryForm = .novel) async {
        projectError = nil
        guard let ref = authorshipRef else {
            projectError = ScriviError(code: -1, message: "Identity not bootstrapped")
            return
        }
        let author = author.trimmingCharacters(in: .whitespacesAndNewlines)
        do {
            _ = try engine.createProject(
                projectRootPath: path,
                appSupportRoot: appSupportRoot,
                title: title,
                slug: slug,
                authorshipRef: AuthorshipRef(identityID: ref.identityID, personaID: ref.personaID, displayName: author)
            )
            // SP-247 Q5: a project without a form reads as a Novel, so only another form is written.
            if form != .novel { try engine.setProjectLiterary(projectRootPath: path, form: form) }
            rememberPenName(author)
            let url = URL(fileURLWithPath: path)
            if let session = await loadProject(at: path, bookmarkURL: url, admit: true),
               let projectID = session.openProjectResult?.projectID {
                requestOpenWindow(for: projectID)
            }
        } catch let e as ScriviError {
            projectError = e
        } catch {
            projectError = ScriviError(code: -1, message: error.localizedDescription)
        }
    }

    @MainActor
    func presentOpenProjectPanel(admit: Bool = false) {
        #if os(macOS)
        let panel = NSOpenPanel()
        // A .inkwyn project is a *package* (a directory with a registered UTI). The panel must
        // present it as a single selectable item, not traverse into it. Allow files of the .inkwyn
        // type and treat packages as opaque (not directories); fall back to allowing directories so
        // a .inkwyn that lost its UTI registration is still choosable. This mirrors the Welcome
        // screen's .fileImporter, which allows the same com.caposoft.scrivi.project type.
        let scriviType = UTType("com.caposoft.scrivi.project") ?? .package
        panel.allowedContentTypes = [scriviType]
        panel.canChooseFiles = true
        panel.canChooseDirectories = true
        panel.treatsFilePackagesAsDirectories = false
        panel.allowsMultipleSelection = false
        panel.title = "Open Inkwyn Project"
        panel.prompt = "Open"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        Task {
            let session = await loadProject(at: url.path(percentEncoded: false), bookmarkURL: url, admit: admit)
            if let result = session?.openProjectResult, result.mode == "repairRequired",
               let issue = result.repairIssues.first {
                // Repair required — do not open a window; tear the session back down.
                if let pid = result.projectID as String?, !pid.isEmpty {
                    closeProject(projectID: pid)
                }
                projectError = ScriviError(code: -1, message: "Repair required: \(issue.title)")
            } else if let projectID = session?.openProjectResult?.projectID {
                requestOpenWindow(for: projectID)
            }
        }
        #endif
    }

    // Opens a project from a URL the user picked in a document importer (iOS/iPadOS/visionOS).
    // Picked URLs are security-scoped — access must be started before reading and the scope held
    // for the life of the open. On the single-window platforms, loadProject sets activeSession,
    // which the iOS root view observes to show the editor (no requestOpenWindow needed).
    @MainActor
    func openProjectFromPickedURL(_ url: URL, admit: Bool = false) async {
        projectError = nil
        let scoped = url.startAccessingSecurityScopedResource()
        let session = await loadProject(at: url.path(percentEncoded: false), bookmarkURL: url, admit: admit)
        if let result = session?.openProjectResult, result.mode == "repairRequired",
           let issue = result.repairIssues.first {
            if !result.projectID.isEmpty { closeProject(projectID: result.projectID) }
            projectError = ScriviError(code: -1, message: "Repair required: \(issue.title)")
            if scoped { url.stopAccessingSecurityScopedResource() }
        } else if let session, let projectID = session.openProjectResult?.projectID {
            requestOpenWindow(for: projectID)   // no-op on iOS; editor shows via activeSession
            // The session reads the package while it is open; closing it releases the scope ([SP-224] Q2).
            // An already-open project (R3) keeps the scope it holds; this second one is released now.
            if scoped {
                if session.deepLinkAccessURL == nil { session.deepLinkAccessURL = url }
                else { url.stopAccessingSecurityScopedResource() }
            }
        } else if scoped {
            url.stopAccessingSecurityScopedResource()
        }
    }

    // Creates a project inside a user-picked parent directory (iOS/iPadOS/visionOS). The macOS
    // path uses NSSavePanel directly in NewProjectSheet; iOS picks a folder, then we compose
    // <parent>/<slug>.inkwyn. Security scope is started for the create + initial read.
    @MainActor
    func createProjectInPickedDirectory(_ directory: URL, title: String, slug: String, author: String,
                                        form: LiteraryForm = .novel) async {
        let scoped = directory.startAccessingSecurityScopedResource()
        let projectURL = directory.appendingPathComponent("\(slug).inkwyn", isDirectory: true)
        await createProject(at: projectURL.path(percentEncoded: false), title: title, slug: slug, author: author, form: form)
        // On success the session holds the package open; release on failure.
        if projectError != nil, scoped {
            directory.stopAccessingSecurityScopedResource()
        }
    }

    // Closes a specific project's session and deregisters it from the registry. Called by
    // ProjectWindowManager when the window closes (any path) and by repair-abort. When the
    // last project closes, reopens the Welcome window. Idempotent.
    func closeProject(projectID: String) {
        guard let session = openProjects.session(for: projectID) else { return }
        openProjects.deregister(projectID: projectID)
        session.close()
        if activeSession === session { activeSession = nil }
        if frontmostSession === session { frontmostSession = nil }
        projectError = nil
        persistOpenManifest()
        if focus?.projectID == projectID, !isTerminating { endFocus() }   // quitting keeps it
        if openProjects.isEmpty {
            // Last project closed → reopen Welcome. Defer to the next runloop tick so the
            // closing AppKit window has finished tearing down, and activate the app first
            // so SwiftUI's openWindow(id:) reliably surfaces the window (calling it from
            // an AppKit windowWillClose otherwise no-ops — the app may not be active).
            // The app does not terminate on last-window-close (see AppDelegate).
            let action = openWelcomeAction
            Task { @MainActor in
                #if os(macOS)
                NSApp.activate(ignoringOtherApps: true)
                #endif
                action?()
            }
        }
    }

    /// Opens a `.inkwyn` package the writer double-clicked in Finder (or dropped
    /// on the app icon).
    ///
    /// ⚠️ A `.inkwynworld` can arrive here too, because the app DECLARES that type
    /// (Info.plist) so Finder will treat the package as an atom. ⚠️ Declaring it
    /// does NOT mean the app can open one: a world is only ever reached through a
    /// project that binds it, which is why the world type is declared
    /// Viewer/Alternate rather than Editor/Owner. ✅ Saying so plainly beats
    /// opening the last project and looking like it worked.
    @MainActor
    func openProjectFile(at url: URL, admit: Bool = false) async {
        let path = url.path(percentEncoded: false)

        // ⚠️ Decided by EXTENSION, not by probing the directory: a world on an
        // unreachable volume cannot be read, and this message must not depend on
        // the volume being present.
        // [SP-206] Q3: a double-clicked archive starts Import — it is never opened as a project.
        if url.pathExtension.lowercased() == "inkwynarchive" {
            #if os(macOS)
            chooseFolderAndImport(url)
            #else
            archivePicker = .folder(archive: url, name: url.deletingPathExtension().lastPathComponent)
            #endif
            return
        }

        // [SP-270] Q14: a Collection opens the Arcade, with Import Collection…'s preview.
        if url.pathExtension.lowercased() == "inkwyncollection" {
            openWelcomeAction?()
            keep.choose(.arcade)
            await arcade.offerImport(url)
            return
        }

        if url.pathExtension.lowercased() == "inkwynworld" {
            projectError = ScriviError(
                code: -1,
                message: "“\(url.lastPathComponent)” is an Inkwyn world, not a project. "
                       + "Open a project that uses it, then manage it from Project ▸ Worlds.")
            return
        }

        let focused = focus.flatMap { openProjects.session(for: $0.projectID)?.projectRootPath }
        #if os(macOS)
        guard await mayLeaveFocus(same: focused == path) else { return }
        #else
        guard await mayLeaveFocus(same: focused.map { Self.samePackage(url, $0) } ?? false) else { return }
        #endif

        // Already open? Focus the existing window instead of opening a second
        // session on the same project.
        if let existing = openProjects.sessions.first(where: { _, session in
            session.projectRootPath == path
        }) {
            requestOpenWindow(for: existing.key)
            return
        }

        #if !os(macOS)
        // [SP-224] A project tapped in Files: one window, so the open project closes first (as the iPad's Import does);
        // the picked-URL path starts the URL's scope and records its bookmark.
        closeActiveProjectForLanding()
        await openProjectFromPickedURL(url, admit: admit)
        #else
        let session = await loadProject(at: path, bookmarkURL: url, admit: admit)
        if let result = session?.openProjectResult, result.mode == "repairRequired",
           let issue = result.repairIssues.first {
            // Repair required — do not open a window; tear the session back down.
            if let pid = result.projectID as String?, !pid.isEmpty {
                closeProject(projectID: pid)
            }
            projectError = ScriviError(code: -1, message: "Repair required: \(issue.title)")
        } else if let projectID = session?.openProjectResult?.projectID {
            requestOpenWindow(for: projectID)
        }
        #endif
    }

    // Handles a scrivi://open?project=…&item=… deep link (URL scheme or Spotlight
    // continuation). Opens or focuses the target project's window (R3 via the registry),
    // then asks that window's editor to select the target scene. Best-effort and
    // user-facing on error.
    @MainActor
    func handleDeepLink(_ url: URL) async {
        // ⚠️ A FINDER DOUBLE-CLICK ARRIVES HERE AS A `file://` URL, NOT a
        // `scrivi://` one — and `ScriviDeepLink.init?` requires
        // `url.scheme == "scrivi"` (ScriviURL.swift:34). So every
        // double-clicked `.inkwyn` package failed the guard below, reported
        // "Unrecognized Scrivi link", and returned WITHOUT OPENING ANYTHING.
        //
        // ⚠️ THE SYMPTOM HID THE CAUSE: the app was already showing the restored
        // session, so double-clicking a project looked like it "opened to the
        // last project" rather than like a failure. Registering the package UTI
        // is what made this reachable at all — before that, Finder never sent
        // the app a `.inkwyn` at all.
        //
        // ✅ File URLs route to the SAME path the Open Project panel uses
        // (`presentOpenProjectPanel` → `loadProject(at:bookmarkURL:)`), so the
        // security-scoped grant and the repairRequired handling are identical
        // rather than a second, divergent open path.
        if url.isFileURL {
            await openProjectFile(at: url)
            return
        }

        guard let link = ScriviDeepLink(url: url) else {
            projectError = ScriviError(code: -1, message: "Unrecognized Inkwyn link")
            return
        }

        // ⚠️ I-0118: a WORLD-scoped link names no project, and Scrivi opens
        // projects — a world is only ever reached through one that binds it.
        // Routing this into the project path below would look up session("")
        // and report a misleading "open this project once" error about a
        // project the link never named.
        //
        // So: if exactly one open project binds the world, use it; otherwise say
        // plainly what is missing. Opening a world in its own right is EP-033's
        // question (in-app view vs. dedicated world-management app), not
        // something to improvise here.
        if link.isWorldScoped {
            let binders = openProjects.sessions.filter { _, session in
                guard let root = session.projectRootPath,
                      let worlds = try? session.engine.listWorlds(projectRootPath: root).worlds
                else { return false }
                return worlds.contains { $0.worldID == link.worldID }
            }
            if binders.count == 1, let projectID = binders.keys.first {
                guard await mayLeaveFocus(same: focus?.projectID == projectID) else { return }
                requestOpenWindow(for: projectID)
            } else {
                projectError = ScriviError(
                    code: -1,
                    message: binders.isEmpty
                        ? "Open a project that uses this world to see this item."
                        : "Several open projects use this world — open the item from the project you want.")
            }
            return
        }

        // Already open? Focus its window and select the item.
        if let existing = openProjects.session(for: link.projectID) {
            guard await mayLeaveFocus(same: focus?.projectID == link.projectID) else { return }
            existing.pendingNavigationSceneID = link.targetSceneID
            requestOpenWindow(for: link.projectID)
            return
        }

        // Not open — load it (if it has a bookmark) and open its window. The scene is
        // applied to the session before the window shows.
        guard ProjectBookmarkStore.hasBookmark(projectID: link.projectID) else {
            projectError = ScriviError(
                code: -1,
                message: "Open this project in Inkwyn once so it can be reopened from Spotlight.")
            return
        }
        if let session = await ensureOpenAndShow(projectID: link.projectID) {
            session.pendingNavigationSceneID = link.targetSceneID
        }
    }

    // Called by the application delegate on willResignActive. Saves every open session's
    // current scene, then refreshes each project's Spotlight index.
    func onAppResign() async {
        NSLog("[SCRIVI-DIAG] === onAppResign (willResignActive) ===")
        for session in openProjects.sessions.values {
            await session.saveAllDirty()
            #if !os(macOS)
            // T-0628 (Q8): no question can be asked as the app leaves the screen, and it may never come back: what has not
            // landed yet is kept. It goes by itself when it lands.
            do { try session.keepHeldWrites() } catch { NSLog("[SCRIVI-DIAG] keeping the held writes FAILED: \(error)") }
            #endif
        }
    }

    // Handles a tapped Spotlight result.
    //
    // Two carriers can identify the result, in order of preference:
    //   1. `relatedURL` — the full `scrivi://open?project=…&item=…` deep link. The donor
    //      sets it as each item's `relatedUniqueIdentifier` (SpotlightDonor), so it carries
    //      the **projectID** and is sufficient to open even a *closed* project (via its
    //      bookmark). When present we route through the canonical `handleDeepLink`.
    //   2. `uid` — the item's `uniqueIdentifier` ("<kind>:<id>"), the only field guaranteed
    //      on the continuation activity. A "project:<projectID>" id carries its project; a
    //      "scene:<id>" id does NOT, so without (1) a scene tap can only select when that
    //      project is already open.
    //
    // The `scrivi://` URL scheme remains the primary, fully-reliable route; this is its
    // best-effort Spotlight-continuation companion (T-0184).
    @MainActor
    func handleSpotlightItem(uniqueIdentifier uid: String, relatedURL: URL? = nil) async {
        // Preferred: the donated deep link carries the projectID — open/closed both work.
        if let relatedURL, ScriviDeepLink(url: relatedURL) != nil {
            await handleDeepLink(relatedURL)
            return
        }

        if uid.hasPrefix("project:") {
            let projectID = String(uid.dropFirst("project:".count))
            await handleDeepLink(URL(string: "scrivi://open?project=\(projectID)&item=\(uid)")!)
            return
        }
        if uid.hasPrefix("scene:") {
            let sceneID = String(uid.dropFirst("scene:".count))
            // No projectID available (no related URL): we can only act if some open project
            // contains this scene. Select it in that project's window.
            if let session = openProjects.sessions.values.first(where: {
                $0.openProjectResult?.scenes.contains(where: { $0.sceneID == sceneID }) == true
            }), let projectID = session.openProjectResult?.projectID {
                guard await mayLeaveFocus(same: focus?.projectID == projectID) else { return }
                session.pendingNavigationSceneID = sceneID
                requestOpenWindow(for: projectID)
            } else {
                projectError = ScriviError(
                    code: -1,
                    message: "Open the project first, then this Spotlight result will jump to the scene.")
            }
        }
    }
}

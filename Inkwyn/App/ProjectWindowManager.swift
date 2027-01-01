#if os(macOS)
@preconcurrency import AppKit
import SwiftUI
import os

// ProjectWindowManager — owns the AppKit NSWindow for each open project (EP-018 / T-0194).
//
// Why AppKit instead of SwiftUI WindowGroup(for:): WindowGroup(for:) caches dismissed
// windows and reopening a closed project rebinds to a dead view (no .task/.onAppear), so
// reopen hung on "Loading…". Managing NSWindows directly gives deterministic lifecycle:
// create on open, focus on R3, fully close+release on close. One window per ProjectSession.
//
// Keyed by projectID. The Welcome/Landing surface stays a SwiftUI Window; only project
// editor windows are AppKit-managed.
@MainActor
final class ProjectWindowManager {

    private let log = Logger(subsystem: "com.caposoft.scrivi", category: "Windows")

    // projectID → its window controller.
    private var controllers: [String: ProjectWindowController] = [:]

    var openProjectIDs: [String] { Array(controllers.keys) }
    var isEmpty: Bool { controllers.isEmpty }

    // Opens a new window for `session`, or focuses the existing one for its project (R3).
    func openOrFocus(session: ProjectSession, env: AppEnvironment) {
        guard let projectID = session.openProjectResult?.projectID else {
            log.error("openOrFocus: session has no projectID")
            return
        }
        if let existing = controllers[projectID] {
            log.notice("focus existing window for \(projectID, privacy: .public)")
            existing.showAndFocus()
            return
        }
        log.notice("create window for \(projectID, privacy: .public)")
        let controller = ProjectWindowController(session: session, env: env) { [weak self] in
            // onClose: window closed by the user (red button or ⌘W) — tear down.
            self?.handleWindowClosed(projectID: projectID, env: env)
        }
        controllers[projectID] = controller
        // A project restored behind the one in Focus waits, unseen, for End Focus.
        if env.focus == nil || env.isFocusing(session) { controller.showAndFocus() }
    }

    /// ⚠️ F5 (SP-315 live pass): the system drops a full-screen change asked for during another window's, and never says so. So they go
    /// one at a time; a newer Begin or End Focus stops the rest.
    private var focusChange = 0

    /// Focus Mode: every other project's window is hidden and this one goes full screen. True: it was not full screen before.
    func beginFocus(projectID: String) -> Bool {
        focusChange += 1
        let change = focusChange
        let others = controllers.filter { $0.key != projectID }.values
        for other in others where !other.isFullScreen { other.hideForFocus() }
        let full = others.filter(\.isFullScreen)
        guard let mine = controllers[projectID] else { return false }
        guard !full.isEmpty else { return mine.enterFullScreen() }
        let entering = !mine.isFullScreen
        Task { @MainActor in
            for other in full where change == focusChange {
                other.hideForFocus()
                await other.fullScreenSettled()
            }
            if entering, change == focusChange { _ = mine.enterFullScreen() }
        }
        return entering
    }

    /// The others come back, this window in front of them, full screen only if it was before Focus.
    func endFocus(projectID: String, leaveFullScreen: Bool) {
        focusChange += 1
        let change = focusChange
        let others = controllers.filter { $0.key != projectID }.values
        let mine = controllers[projectID]
        for other in others where !other.returnsToFullScreen { other.showAndFocus() }
        if leaveFullScreen { mine?.leaveFullScreen() }
        mine?.showAndFocus()
        let full = others.filter(\.returnsToFullScreen)
        guard !full.isEmpty else { return }
        Task { @MainActor in
            await mine?.fullScreenSettled()
            for other in full where change == focusChange {
                await other.fullScreenSettled()   // it may still be on its way out
                other.showAndFocus()
                await other.fullScreenSettled()
            }
            if change == focusChange { mine?.showAndFocus() }
        }
    }

    func windowForTesting(projectID: String) -> NSWindow? { controllers[projectID]?.window }

    // Closes the window for a project (called by the Close Project menu command). The
    // window's close handler does the session teardown.
    func closeWindow(projectID: String) {
        controllers[projectID]?.close()
    }

    private func handleWindowClosed(projectID: String, env: AppEnvironment) {
        log.notice("window closed for \(projectID, privacy: .public)")
        controllers.removeValue(forKey: projectID)
        env.didCloseProjectWindow(projectID: projectID)
    }
}

// ✅ [I-0305] (user, 2026-10-15) — a close or quit while scenes are being written in the background WAITS for them,
// behind a spinner: *"Please wait — saving updates…"*. A sheet over `window`, or (quit) a panel of its own.
@MainActor
enum SavingUpdatesWait {
    static let identifier = NSUserInterfaceItemIdentifier("savingUpdates")

    /// When any of `sessions` is writing in the background: shows the wait, runs `then` once all have landed (the wait
    /// gone first), and returns true. Otherwise returns false and runs nothing. `story` ([I-0450]): a story being made is waited for too.
    static func waitFor(_ sessions: [ProjectSession], over window: NSWindow?, story: Task<Void, Never>? = nil,
                        then: @escaping @MainActor () -> Void) -> Bool {
        let busy = sessions.filter(\.isWritingInBackground)
        guard !busy.isEmpty || story != nil else { return false }
        let host = NSHostingController(rootView: SavingUpdatesView(story: story != nil))
        // The view's own size, once, so the label is never cut. Not `.preferredContentSize`: sizing the panel as it is laid out went round
        // more often than AppKit allows, and it aborts the app for that ([I-0450]).
        host.sizingOptions = []
        let panel = NSPanel(contentViewController: host)
        panel.setContentSize(host.sizeThatFits(in: NSSize(width: 600, height: 300)))
        panel.styleMask = [.titled]
        panel.title = "Saving"
        panel.identifier = identifier
        if let window {
            window.beginSheet(panel)
        } else {
            panel.level = .modalPanel
            panel.center()
            panel.makeKeyAndOrderFront(nil)
        }
        var remaining = busy.count + (story == nil ? 0 : 1)
        let landed = {
            remaining -= 1
            guard remaining == 0 else { return }
            if let window { window.endSheet(panel) } else { panel.orderOut(nil) }
            then()
        }
        for session in busy { session.whenBackgroundWritesLand { landed() } }
        if let story { Task { await story.value; landed() } }
        return true
    }
}

private struct SavingUpdatesView: View {
    var story = false
    var body: some View {
        // The label ABOVE the spinner, at its full width (user, 2026-10-15: the sheet cut the text off).
        VStack(spacing: 12) {
            Text(story ? "Please wait — finishing the story you began…" : "Please wait — saving updates…")
                .fixedSize()
            ProgressView().controlSize(.small)
        }
        .padding(20)
    }
}

// Holds a NotificationCenter observer token so a one-shot @Sendable observer closure can
// remove itself. @unchecked Sendable is sound: the token is only written after addObserver
// returns and read back on the main queue where the notification is delivered.
private final class ObserverTokenBox: @unchecked Sendable {
    var token: NSObjectProtocol?
}

// One NSWindow hosting a project's SwiftUI EditorView.
@MainActor
final class ProjectWindowController: NSObject, NSWindowDelegate {

    fileprivate let window: NSWindow
    private let projectID: String
    private let onClose: () -> Void

    private let session: ProjectSession
    private weak var env: AppEnvironment?

    init(session: ProjectSession, env: AppEnvironment, onClose: @escaping () -> Void) {
        self.session = session
        self.env = env
        self.projectID = session.openProjectResult?.projectID ?? ""
        self.onClose = onClose

        let root = ProjectWindowContent(session: session)
            .environment(env)
            .environment(session)

        window = NSWindow(
            contentRect: NSRect(x: 0, y: 0, width: 1100, height: 700),
            styleMask: [.titled, .closable, .miniaturizable, .resizable],
            backing: .buffered,
            defer: false
        )
        window.contentView = NSHostingView(rootView: root)
        window.isReleasedWhenClosed = false

        // ⚠️ T-0544 / [I-0243] — WINDOWS ONLY, NEVER TABS (user ruling 2026-09-22).
        //
        // ⛔ `tabbingMode` was NEVER SET, so macOS's default `.automatic` applied — and that
        // default tabs windows IN FULL SCREEN but not outside it. The observable result was one
        // command doing two different things: "Open Project" made a NEW WINDOW when windowed and
        // a NEW TAB when full-screen. ⚠️ Nobody chose that; it was the platform showing through.
        //
        // ✅ WHY WINDOWS: a tab bar teaches "these are peers within one workspace", which is what
        // a MULTI-document app looks like. The app-shape study ruled Scrivi a SINGLE-DOCUMENT
        // editor — one `NSTextView` holding the whole manuscript; a scene is a structural unit of
        // the document, not a document. One manuscript per window says that honestly.
        //
        // ⚠️ THIS IS NOT A REVERSAL OF [EP-018]. "One manuscript" and "one window" are different
        // claims: EP-018 deliberately delivered multiple PROJECTS, each in its own window. Tabs
        // were a THIRD way of showing multiple projects, arriving by accident beside the two that
        // were designed.
        //
        // ✅ It also removes the tab header — which was rendering the project title a THIRD time.
        window.tabbingMode = .disallowed

        // Restore this project's last size/position instead of defaulting (I-0051). A saved
        // frame is clamped back on-screen in case its display is gone. With no saved frame
        // (first-ever open), center then cascade so concurrently-opened windows don't stack
        // exactly on top of one another.
        if let saved = ProjectWindowFrameStore.savedFrame(projectID: projectID) {
            window.setFrame(ProjectWindowFrameStore.clampedOnscreen(saved), display: false)
        } else {
            window.center()
            // cascadeTopLeft(from:) places the window and returns the next anchor point.
            ProjectWindowController.lastCascadePoint =
                window.cascadeTopLeft(from: ProjectWindowController.lastCascadePoint)
        }

        let title = session.projectPreferences?.projectTitle ?? "Inkwyn"
        window.title = title.trimmingCharacters(in: .whitespaces).isEmpty ? "Untitled" : title

        super.init()
        window.delegate = self

        // The saved windowed frame is applied above (setFrame) and is the size the window returns to
        // when it leaves full screen. If the project was last quit in macOS Full Screen, restore
        // that state after the window is shown (showAndFocus) via the proper toggleFullScreen API —
        // NOT a geometry hack (a manually screen-sized window is NOT full screen) and NOT
        // window.zoom(nil) (unreliable). I-0055.
        restoreFullScreenOnShow = ProjectWindowFrameStore.savedFullScreen(projectID: projectID)
    }

    // Set in init from the persisted per-project full-screen flag; consumed once in showAndFocus().
    private var restoreFullScreenOnShow = false

    // Shared cascade anchor so successive first-open windows step down/right instead of
    // landing on the same centered point. AppKit advances and returns the next point.
    private static var lastCascadePoint = NSPoint.zero

    func showAndFocus() {
        window.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps: true)

        // Restore macOS Full Screen. toggleFullScreen drives the real full-screen transition
        // (menu-bar hide, own Space); the windowDidEnterFullScreen delegate persists the flag and
        // the windowed frame (applied in init) is never overwritten while full screen (I-0055).
        if restoreFullScreenOnShow {
            restoreFullScreenOnShow = false
            // A programmatic toggleFullScreen fired DURING app launch stalls mid-flight —
            // windowWillEnterFullScreen arrives but windowDidEnterFullScreen never does, so the
            // window is left windowed (I-0097). Manual (green-button) full screen works because
            // the app is already fully active. So defer the restore until the app is active AND
            // the launch storm has settled: wait for NSApplication.didBecomeActive (or run now if
            // already active), then a short delay before toggling.
            if NSApp.isActive {
                scheduleFullScreenAfterSettle()
            } else {
                // The block-observer closure is @Sendable, so it can capture only Sendable state:
                // sf (weak, hopped back onto the main actor) and a boxed token so the one-shot
                // observer can remove itself. Delivery is already on .main, so assumeIsolated is
                // sound.
                let box = ObserverTokenBox()
                box.token = NotificationCenter.default.addObserver(
                    forName: NSApplication.didBecomeActiveNotification,
                    object: nil, queue: .main
                ) { [weak self] _ in
                    MainActor.assumeIsolated {
                        if let token = box.token { NotificationCenter.default.removeObserver(token) }
                        self?.scheduleFullScreenAfterSettle()
                    }
                }
            }
        }
    }

    // MARK: Focus Mode

    var isFullScreen: Bool { window.styleMask.contains(.fullScreen) }

    /// Hidden by Focus while full screen: showing it takes it back there.
    var returnsToFullScreen: Bool { restoreFullScreenOnShow }

    /// Waits (≤ 4 s) until no full-screen change is waiting or under way.
    func fullScreenSettled() async {
        for _ in 0..<80 where isTransitioningFullScreen || fullScreenScheduled || leaveOnceFullScreen {
            try? await Task.sleep(for: .milliseconds(50))
        }
    }

    private var fullScreenScheduled = false
    private var hidingForFocus = false       // leaving full screen on the way to being hidden
    private var leaveOnceFullScreen = false  // Focus ended while the window was still going full screen

    /// Hidden until End Focus. A full-screen window leaves its Space first, and goes back to it when it is shown again.
    func hideForFocus() {
        guard window.styleMask.contains(.fullScreen) else { window.orderOut(nil); return }
        restoreFullScreenOnShow = true
        hidingForFocus = true
        window.toggleFullScreen(nil)
    }

    /// False: it already is, or is on its way.
    func enterFullScreen() -> Bool {
        guard !window.styleMask.contains(.fullScreen), !isTransitioningFullScreen, !restoreFullScreenOnShow else { return false }
        window.toggleFullScreen(nil)
        return true
    }

    func leaveFullScreen() {
        restoreFullScreenOnShow = false
        if isTransitioningFullScreen { leaveOnceFullScreen = true; return }
        if window.styleMask.contains(.fullScreen) { window.toggleFullScreen(nil) }
    }

    // Wait out the launch storm, then toggle into full screen if not already there (I-0097).
    private func scheduleFullScreenAfterSettle() {
        fullScreenScheduled = true
        DispatchQueue.main.asyncAfter(deadline: .now() + 0.35) { [weak self] in
            guard let self else { return }
            self.fullScreenScheduled = false
            guard !self.window.styleMask.contains(.fullScreen) else { return }
            self.window.toggleFullScreen(nil)
        }
    }

    // File ▸ Close Project (⌘W). ✅ [I-0306]: `NSWindow.close()` asks nothing, so this asks `windowShouldClose` itself, the
    // red button's check: the [I-0305] wait and the [T-0570] unsavable-changes question. (Not `performClose`: it beeps
    // whenever the close is refused, so the writer's Cancel would beep.)
    func close() {
        if windowShouldClose(window) { window.close() }
    }

    /// [I-0305] — a close is waiting for this project's background writes.
    private var waitingForWrites = false

    // NSWindowDelegate: the red button and File ▸ Close (performClose); ⌘W asks it through `close()` above ([I-0306]).
    // ⚠️ [T-0570] — closing the window closes the project, which loses edits the pulled
    // drive could not receive exactly as quitting does, so it is guarded the same way.
    func windowShouldClose(_ sender: NSWindow) -> Bool {
        // ✅ [I-0305] — not while scenes are being written in the background: wait behind the sheet, then close again
        // (which asks this again, with nothing in flight).
        if waitingForWrites { return false }
        if SavingUpdatesWait.waitFor([session], over: window, then: { [weak self] in
            self?.waitingForWrites = false
            self?.window.performClose(nil)
        }) {
            waitingForWrites = true
            return false
        }
        return env?.confirmDiscardingUnsavable(in: [session], action: "Close") ?? true
    }

    func windowWillClose(_ notification: Notification) {
        // Persist final size/position before teardown so reopening this project restores it
        // (I-0051). Quit-time also routes through here as each window closes.
        ProjectWindowFrameStore.save(window: window, projectID: projectID)
        onClose()
    }

    // Persist frame on user resize/move so a crash or force-quit still restores recent layout.
    func windowDidEndLiveResize(_ notification: Notification) {
        // A full-screen transition emits live-resize end callbacks with the styleMask flipping
        // mid-flight; saving here would persist the transient state (fs=1 then fs=0) and could
        // clobber the real value. Suppress during the transition, exactly like windowDidResize
        // (the ent/ exit did-callbacks persist the settled state). I-0097.
        guard !isTransitioningFullScreen else { return }
        ProjectWindowFrameStore.save(window: window, projectID: projectID)
    }

    func windowDidMove(_ notification: Notification) {
        ProjectWindowFrameStore.save(window: window, projectID: projectID)
    }

    // Live drag-resize and tiling (quadrant/half/third) end here; persist the new windowed frame.
    // Suppressed during a full-screen transition so the transient full-screen resize does not
    // overwrite the saved windowed frame (save() also guards via styleMask, this avoids the churn).
    func windowDidResize(_ notification: Notification) {
        guard !isTransitioningFullScreen else { return }
        ProjectWindowFrameStore.save(window: window, projectID: projectID)
    }

    // MARK: Full-screen transitions (the green-button "maximize" path)

    // True from willEnter/willExit until the matching did-callback, so windowDidResize does not
    // persist the transient full-screen geometry as the windowed frame.
    // ⚠️ It lapses: a change the system drops has a will- and no did-callback, and Focus then took the window for full screen (F5).
    private var fullScreenChangeBegan: Date?
    private var isTransitioningFullScreen: Bool {
        get { fullScreenChangeBegan.map { Date().timeIntervalSince($0) < 3 } ?? false }
        set { fullScreenChangeBegan = newValue ? Date() : nil }
    }

    func windowWillEnterFullScreen(_ notification: Notification) {
        isTransitioningFullScreen = true
    }

    func windowDidEnterFullScreen(_ notification: Notification) {
        isTransitioningFullScreen = false
        if leaveOnceFullScreen {
            leaveOnceFullScreen = false
            window.toggleFullScreen(nil)
            return
        }
        // Persist the full-screen flag; save() leaves the windowed frame untouched while full screen.
        ProjectWindowFrameStore.save(window: window, projectID: projectID)
    }

    func windowWillExitFullScreen(_ notification: Notification) {
        isTransitioningFullScreen = true
    }

    func windowDidExitFullScreen(_ notification: Notification) {
        isTransitioningFullScreen = false
        if hidingForFocus {   // still full screen as far as its project is concerned, so nothing is recorded
            hidingForFocus = false
            if env?.inFocus == true { window.orderOut(nil); return }
        }
        // Q4: leaving full screen the Mac's own way ends Focus too.
        if env?.isFocusing(session) == true, env?.isTerminating == false { env?.endFocus() }
        // Back to windowed: record fullScreen=false and the restored windowed frame.
        ProjectWindowFrameStore.save(window: window, projectID: projectID)
    }

    // Frontmost tracking — drives the menu bar's enabled state and per-window toggles
    // (AppKit windows don't feed SwiftUI's @FocusedValue, so we track focus explicitly).
    func windowDidBecomeKey(_ notification: Notification) {
        env?.frontmostSession = session
    }
}

// SwiftUI content hosted in the AppKit project window. Mirrors what ContentRoot did:
// the editor plus the Project Settings sheet, with the session as a FocusedValue so the
// menu bar acts on the frontmost project window.
private struct ProjectWindowContent: View {
    let session: ProjectSession

    // ⚠️ SP-134: the toolbar's Buffers toggle binds here, not to the session. The buffers
    // palette is APP-GLOBAL — one floating panel follows the frontmost project
    // (ProjectSession.swift:48-50) — so its visibility lives on AppEnvironment, exactly as the
    // View menu's "Show Buffers" binds it. `env` is already injected at window creation.
    @Environment(AppEnvironment.self) private var env

    var body: some View {
        EditorView()
            .sheet(isPresented: Bindable(session).showProjectSettings) {
                if let prefs = session.projectPreferences {
                    ProjectSettingsSheet(prefs: prefs)
                }
            }
            .frame(minWidth: 700, minHeight: 400)
            .toolbar { ProjectToolbar(session: session, env: env) }
            .toolbarVisibility(env.isFocusing(session) ? .hidden : .automatic, for: .windowToolbar)
    }
}

#endif

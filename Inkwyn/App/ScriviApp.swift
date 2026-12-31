import SwiftUI
#if canImport(CoreSpotlight)
import CoreSpotlight
#endif

// App-level delegate for reliable URL delivery on macOS. SwiftUI's per-view
// `.onOpenURL` is delivered to at most one scene and is unreliable with a
// Window + WindowGroup split across multiple windows (evidence: deep links stopped
// arriving after the first window interaction). `application(_:open:)` receives every
// scrivi:// URL at the process level regardless of window state (EP-018 / T-0194).
#if os(macOS)
// ⚠️ **DO NOT ADD LAUNCH ARGUMENTS TO THIS APP. USE AN ENVIRONMENT VARIABLE.** [I-0201]
//
// ⚠️ Scrivi declares `CFBundleDocumentTypes` in Info.plist, so AppKit treats a
// non-option launch argument as a DOCUMENT TO OPEN: it resolves the argument as a file
// path, finds nothing, and ABANDONS THE LAUNCH before the app initialises.
//
// ⚠️ THE FAILURE IS TOTAL AND SILENT — no window, no console output, no crash report,
// and NO THREADS in the Debug Navigator (memory flat, CPU idle). ✅ It looks exactly
// like an app-code hang, which is why it cost a full working-tree bisect to find.
//
// ✅ Environment variables never reach that path and work normally — see
// `SCRIVI_DIAG_TIMING` and `SCRIVI_NO_PROJECT_LOAD` (AppEnvironment).
// ⚠️ Adding a `CommandLine.arguments` check does NOT help: the app never runs to read it.

final class AppDelegate: NSObject, NSApplicationDelegate {
    // Set by ScriviApp at launch; routes incoming URLs to the environment. Main-actor
    // isolated — both the setter (in a MainActor task) and application(_:open:) (called
    // on the main thread by AppKit) touch it from the main actor.
    @MainActor static var onOpenURLs: (([URL]) -> Void)? {
        didSet {
            guard let onOpenURLs, !earlyURLs.isEmpty else { return }
            onOpenURLs(earlyURLs)
            earlyURLs = []
        }
    }
    /// [I-0434] A double-click that LAUNCHES the app arrives before `launchSetup` has set the handler: held until it is.
    @MainActor private static var earlyURLs: [URL] = []

    // Set by ScriviApp at launch; called when the app is about to quit so the session
    // manifest can be frozen to the still-open set BEFORE windows tear down (R4 / T-0195).
    @MainActor static var onWillTerminate: (() -> Void)?

    // ⚠️ [T-0570] — asked before quitting; false CANCELS the quit (edits that cannot be
    // saved because the project's drive is gone). Set by ScriviApp at launch.
    @MainActor static var onShouldTerminate: (() -> Bool)?
    /// [I-0305] — true when quitting must first wait for background writes; it then runs its argument once they land.
    @MainActor static var onWaitBeforeTerminate: ((@escaping @MainActor () -> Void) -> Bool)?

    // ⚠️ T-0546 — AN UNCAUGHT-EXCEPTION HANDLER, so a layout fault does not take the
    // writer's work with it silently.
    //
    // ⛔ THIS DOES NOT PREVENT THE CRASH. An ObjC exception thrown through Swift frames
    // cannot be caught and resumed — `NSSetUncaughtExceptionHandler` runs just before
    // termination. ✅ What it buys is the two things that matter to a writer:
    //   1. the still-open projects are FROZEN to the session manifest, so relaunch
    //      restores them (the same `onWillTerminate` path a clean quit uses); and
    //   2. the exception NAME, REASON and STACK reach the log in one place, instead of
    //      the reader having to reconstruct them from AppKit's own output.
    //
    // ⚠️ IT EXISTS BECAUSE A REAL CRASH GOT HERE (2026-09-23): an inspector/timeline
    // layout cycle threw `NSGenericException` mid-session. ✅ The cycle itself is fixed
    // at its source (TimelineStripView, `requiredClusterHeight`) — ⛔ this is the net
    // under the next one, not a substitute for fixing it.
    //
    // ⚠️ SCENE CONTENT IS ALREADY SAFE INDEPENDENTLY: edits flush on a cadence and on
    // resign-active. ⛔ Do NOT add a save here — writing to a project package from an
    // exception handler, with the app in an unknown state, risks corrupting the thing
    // it is trying to protect.
    static func installUncaughtExceptionHandler() {
        NSSetUncaughtExceptionHandler { exception in
            NSLog("[SCRIVI-FATAL] %@: %@",
                  exception.name.rawValue,
                  exception.reason ?? "(no reason)")
            for line in exception.callStackSymbols {
                NSLog("[SCRIVI-FATAL]   %@", line)
            }
            // ⚠️ [I-0202] — THIS HANDLER RUNS ON WHATEVER THREAD THREW.
            //
            // ⛔ `MainActor.assumeIsolated` ASSERTS main-actor isolation; it does not
            // establish it. It used to run here unconditionally, so an exception thrown
            // off the main thread TRAPPED inside the handler — killing the process before
            // the freeze below could run, the one thing this handler exists to do.
            // ✅ So: freeze only when we genuinely are on the main thread.
            // ⛔ NOT `DispatchQueue.main.sync` — at a crash the main thread may be blocked
            // or waiting on this one, and a deadlock would lose the log lines above too.
            // ⚠️ Skipping it off-main loses little: the manifest is also written on every
            // project open and close (`persistOpenManifest`).
            // ✅ The delegate methods are NOT this case: `NSApplicationDelegate` makes them
            // main-actor isolated ([I-0202]: they call these handlers with no wrapper).
            if Thread.isMainThread {
                MainActor.assumeIsolated {
                    AppDelegate.onWillTerminate?()
                }
            } else {
                NSLog("[SCRIVI-FATAL] exception off the main thread — session manifest not re-frozen (I-0202)")
            }
        }
    }

    func applicationDidFinishLaunching(_ notification: Notification) {
        AppDelegate.installUncaughtExceptionHandler()
        ScriviDiag.startWatchdog()   // [SP-188] AC11: logs when the window stops answering

        // ⚠️⚰️ TOMBSTONE — `LayoutConvergenceGuard.install()`, REMOVED 2026-09-23 by
        // user ruling. ⛔ DO NOT REINSTATE without re-reading this.
        //
        // ⚠️ T-0548 built it as the RUNTIME half of the [I-0245] guard: a DEBUG
        // assertion counting Update-Constraints passes per window, trapping past 64.
        //
        // ✅ **THE USER'S RULING, in their own words:** *"This is no longer necessary
        // since the Detail Sheet was made a modal sheet. Also it causes the
        // NavigationStack to crash on pop."* — ⚠️ and *"I will not be putting the guard
        // back in."*
        //
        // ⚠️ **BOTH HALVES OF THAT ARE LOAD-BEARING:**
        // ⛔ It FIRED TWICE on real work and MISDIAGNOSED BOTH TIMES. Its message
        //    asserts width contention between `HStack` siblings and tells the reader to
        //    "present it as a .sheet" — ⚠️ but by then the sheet ALREADY WAS one, and
        //    the second firing was inside its navigation stack with no width contention
        //    at all. ⛔ A guard that names one cause confidently sends the next reader
        //    chasing the wrong thing; this one cost a day ([I-0249]).
        // ⛔ It TURNED A LAYOUT WARNING INTO A CRASH. `preconditionFailure` on a
        //    threshold makes a recoverable condition fatal — and the threshold was
        //    crossed by ordinary back-navigation.
        //
        // ✅ **WHAT ACTUALLY CLOSED [I-0245]: the modal `.sheet` itself.** A sheet is
        // presented ABOVE the window and joins NO width negotiation, so the ring cannot
        // form. ⚠️ That is structural and needs no runtime watchdog.
        // ✅ The STATIC half — `scripts/check-layout-convergence.sh` — REMAINS and runs
        // in CI on every push. It guards the SHAPE, costs nothing at runtime, and
        // cannot crash the app.
    }

    // [I-0202]: `NSApplicationDelegate` marks this `NS_SWIFT_UI_ACTOR` (NSApplication.h), so it is main-actor isolated
    // already — no `assumeIsolated`; the compile is the proof.
    func application(_ application: NSApplication, open urls: [URL]) {
        guard let open = AppDelegate.onOpenURLs else { AppDelegate.earlyURLs += urls; return }
        open(urls)
    }

    func applicationShouldTerminate(_ sender: NSApplication) -> NSApplication.TerminateReply {
        // ✅ [I-0305] — not while scenes are being written in the background: wait behind the panel, then ask as usual.
        if let wait = AppDelegate.onWaitBeforeTerminate, wait({
            sender.reply(toApplicationShouldTerminate: AppDelegate.onShouldTerminate?() ?? true)
        }) {
            return .terminateLater
        }
        return (AppDelegate.onShouldTerminate?() ?? true) ? .terminateNow : .terminateCancel
    }

    func applicationWillTerminate(_ notification: Notification) {   // NS_SWIFT_UI_ACTOR too ([I-0202])
        AppDelegate.onWillTerminate?()
    }

    // Do NOT quit when the last project window closes — Scrivi returns to the Welcome
    // window instead. Without this, closing the last project terminated the app before
    // the Welcome-reopen could run (EP-018 / T-0194).
    func applicationShouldTerminateAfterLastWindowClosed(_ sender: NSApplication) -> Bool {
        false
    }
}
#endif

@main
struct ScriviApp: App {

    #if os(macOS)
    @NSApplicationDelegateAdaptor(AppDelegate.self) private var appDelegate
    #endif

    @State private var env = AppEnvironment()
    /// SP-296 Q6: the Trunk's camera, while the Trunk is the scene in front (the Landing window is a SwiftUI scene).
    @FocusedValue(\.trunkCamera) private var trunkCamera

    init() {
        // ✅ EP-047 S2 (P5): the bundled manuscript typefaces, registered for this process before any view draws.
        BundledFonts.register()
        // Populate the Scene Inspector card registry once (EP-030 SP-090). The layout
        // file stores typeIDs, so a card must be registered before its entries resolve;
        // unregistered typeIDs are reported, not dropped.
        InspectorCardRegistry.registerBuiltIns()
    }

    #if os(macOS)
    // The session of the frontmost project window — drives the project/view menus.
    // Tracked in AppEnvironment (set by each AppKit window when it becomes key), because
    // AppKit NSWindows don't feed SwiftUI's @FocusedValue.
    private var focusedSession: ProjectSession? { env.frontmostSession }
    #endif

    var body: some Scene {
        #if os(macOS)
        // macOS: the only SwiftUI scene is the Welcome/Landing window. Project editor windows
        // are AppKit NSWindows owned by ProjectWindowManager (deterministic lifecycle;
        // WindowGroup(for:) was abandoned because it cached dead windows — T-0194).
        // EP-061 S2 (SP-246): the Keep — the launch panel. Q1: today's lifecycle (dismissed when a project opens, back when
        // the last one closes), and Window ▸ The Keep.
        Window("Inkwyn", id: "welcome") {
            WelcomeWindowRoot()
                .environment(env)
                .task { await launchSetup() }
                .modifier(AppEventsModifier(env: env))
        }
        .defaultSize(width: 1200, height: 800)
        .commands { appCommands }
        // EP-058 S2 (SP-210 Q1): Scrivi ▸ Settings… (⌘,) — the writer's settings, not a project's.
        Settings {
            AppSettingsView()
                .environment(env)
        }
        #else
        // iOS/iPadOS/visionOS: single-window model (the macOS AppKit multi-window model and
        // menu bar do not apply — the full per-platform window UX is deferred, EP-018 non-goal).
        // One WindowGroup hosts the editor for the active project, or Landing when none is open.
        WindowGroup {
            iOSRootView()
                .environment(env)
                .task { await launchSetup() }
                .modifier(AppEventsModifier(env: env))
                .sheet(isPresented: Bindable(env).showAbout) { AboutView() }
        }
        // iPad hardware-keyboard menu bar: the Mac's menus (see iosCommands). The in-view nav-bar ••• menu remains the
        // primary surface and the only one on iPhone. ✅ SP-223 live pass: the three built-in sets make iPadOS show Edit ▸
        // Find, Format and View.
        .commands {
            TextEditingCommands()
            TextFormattingCommands()
            SidebarCommands()
            iosCommands
        }
        #endif
    }

    // Bootstrap + restore, run once per launch. On macOS the Welcome window's .task re-fires
    // whenever Welcome reopens, so the one-time guard prevents re-opening just-closed projects.
    @MainActor
    private func launchSetup() async {
        guard !env.didLaunchSetup else { return }
        env.didLaunchSetup = true
        await env.bootstrap()
        #if os(macOS)
        // Freeze the restore manifest at quit, before windows tear down.
        AppDelegate.onWillTerminate = { env.beginTermination() }
        // [T-0570] — warn before quitting with edits the pulled drive cannot receive.
        AppDelegate.onShouldTerminate = {
            env.confirmDiscardingUnsavable(in: Array(env.openProjects.sessions.values),
                                           action: "Quit")
        }
        // [I-0305] — Quit waits for every project's background writes, behind ONE panel.
        AppDelegate.onWaitBeforeTerminate = { then in
            SavingUpdatesWait.waitFor(Array(env.openProjects.sessions.values), over: nil, story: env.storyTask, then: then)
        }
        #endif
        // Restore projects open at last quit (R4 / T-0195). On iOS this surfaces the
        // most-recent project into the single window via the active session.
        await env.restoreOpenProjects()
        #if os(macOS)
        // Reliable app-level URL delivery (per-view .onOpenURL was unreliable). After the restore, so the project
        // double-clicked to launch the app is in front of the restored ones, and is never loaded twice ([I-0434]).
        AppDelegate.onOpenURLs = { urls in
            Task { @MainActor in
                for url in urls { await env.handleDeepLink(url) }
            }
        }
        #endif
    }

    // MARK: — Menu bar commands (macOS only — iOS has no menu bar)

    #if os(macOS)
    @CommandsBuilder
    private var manuscriptCommands: some Commands {
        // ✅ EP-046 E2-S4 ([SP-164]) — Edit ▸ Find: AppKit's find bar over what the writer SEES (Q1). ⛔ There was no Find before.
        // ✅ Shortcuts checked free 2026-10-06 (⌘F, ⌥⌘F, ⌘G, ⇧⌘G, ⌘E — none in Scrivi's menus or the manuscript's keyDown).
        CommandGroup(after: .textEditing) {
            Menu("Find") {
                Button("Find…") { focusedSession?.findAction?(.showFind) }
                    .keyboardShortcut("f", modifiers: .command)
                Button("Find and Replace…") { focusedSession?.findAction?(.showReplace) }
                    .keyboardShortcut("f", modifiers: [.command, .option])
                Button("Find Next") { focusedSession?.findAction?(.nextMatch) }
                    .keyboardShortcut("g", modifiers: .command)
                Button("Find Previous") { focusedSession?.findAction?(.previousMatch) }
                    .keyboardShortcut("g", modifiers: [.command, .shift])
                Button("Use Selection for Find") { focusedSession?.findAction?(.useSelectionForFind) }
                    .keyboardShortcut("e", modifiers: .command)
            }
            .disabled(focusedSession?.findAction == nil)
        }

        // ✅ EP-046 E2-S3 ([SP-163], Q-E2-2 / Q2 ruled 2026-10-05) — the Format menu: under the escape ruling these are
        // the ONLY way formatting enters a manuscript. ✅ Shortcuts checked free 2026-10-05: the copy buffers take
        // ⌘ / ⌃⌘ / ⌥ + 1–9 ([I-0290]); the View toggles take ⌥⌘I/T/B; ⇧⌘0/1 go to the manuscript ends.
        // ⚠️ The user's own Mac maps ⌥⌘3 to a Dropbox screenshot (noted [SP-163] live pass) — kept, per Q2.
        // ✅ [SP-163] live pass (user): the menu sits BETWEEN Edit and View — the system Format menu's place, which
        // SwiftUI exposes as `.textFormatting`. ⛔ A `CommandMenu("Format")` lands after View.
        CommandGroup(replacing: .textFormatting) {
            Button("Bold") { focusedSession?.formatAction?(.bold) }
                .keyboardShortcut("b", modifiers: .command)
                .disabled(focusedSession?.formatAction == nil)
            Button("Italic") { focusedSession?.formatAction?(.italic) }
                .keyboardShortcut("i", modifiers: .command)
                .disabled(focusedSession?.formatAction == nil)
            Divider()
            Button("Heading 1") { focusedSession?.formatAction?(.heading(1)) }
                .keyboardShortcut("1", modifiers: [.command, .option])
                .disabled(focusedSession?.formatAction == nil)
            Button("Heading 2") { focusedSession?.formatAction?(.heading(2)) }
                .keyboardShortcut("2", modifiers: [.command, .option])
                .disabled(focusedSession?.formatAction == nil)
            Button("Heading 3") { focusedSession?.formatAction?(.heading(3)) }
                .keyboardShortcut("3", modifiers: [.command, .option])
                .disabled(focusedSession?.formatAction == nil)
            Button("Body") { focusedSession?.formatAction?(.body) }
                .keyboardShortcut("0", modifiers: [.command, .option])
                .disabled(focusedSession?.formatAction == nil)
            Divider()
            Button("Bulleted List") { focusedSession?.formatAction?(.bulletList) }
                .keyboardShortcut("l", modifiers: [.command, .option])
                .disabled(focusedSession?.formatAction == nil)
            Button("Numbered List") { focusedSession?.formatAction?(.numberedList) }
                .keyboardShortcut(ArcadeReaderFocus.yields("n", [.command, .option]))
                .disabled(focusedSession?.formatAction == nil)
        }
    }

    @CommandsBuilder
    private var appCommands: some Commands {
        // Standard File menu: New / Open / Close, in place of the system new-item group.
        CommandGroup(replacing: .newItem) {
            Button("New Project…") {
                env.presentNewProject()
            }
            .keyboardShortcut("n", modifiers: .command)
            .disabled(env.inFocus)

            Button("Open Project…") {
                env.presentOpenProjectPanel()
            }
            .keyboardShortcut("o", modifiers: .command)
            .disabled(env.inFocus)

            Divider()

            // [SP-215] EP-054: every way in and out, by verb. Export acts on the focused window's project (SP-206 Q2).
            ImportExportCommands(env: env, session: focusedSession)

            Divider()

            Button("Close Project") {
                if let pid = focusedSession?.openProjectResult?.projectID {
                    // Close the AppKit window; its windowWillClose delegate tears down the
                    // session (and reopens Welcome if it was the last).
                    #if os(macOS)
                    env.windows.closeWindow(projectID: pid)
                    #endif
                }
            }
            .keyboardShortcut("w", modifiers: .command)
            .disabled(focusedSession == nil)
        }

        // Project menu: project-scoped settings (acts on the focused window).
        CommandMenu("Project") {
            // ✅ EP-047 (SP-167 Q1): an ACTION, not a setting — its own sheet.
            Button("Stale History Branches…") {   // [SP-293] Q1: a purge now archives
                focusedSession?.showStaleBranches = true
            }
            .disabled(focusedSession == nil)

            // ⚠️ [T-0568] — ruled 2026-09-30: the Project menu. ⛔ NOT ⌘↑/⌘↓: a menu
            // equivalent there would intercept the text view's own (see the Scene menu's note).
            // ✅ [T-0574] (user ruling 2026-10-02): ⇧⌘0 = Start, ⇧⌘1 = End — opposite ends of
            // the number row, so not mis-typed, and not a system chord (the screenshot chords
            // are ⇧⌘3/4/5; the copy buffers use ⌘ / ⌃⌘ / ⌥ + 1–9 WITHOUT ⇧).
            Divider()
            Button("Go to Manuscript Start") { focusedSession?.manuscriptStartAction?() }
                .keyboardShortcut("0", modifiers: [.command, .shift])
                .disabled(focusedSession?.manuscriptStartAction == nil)
            Button("Go to Manuscript End") { focusedSession?.manuscriptEndAction?() }
                .keyboardShortcut("1", modifiers: [.command, .shift])
                .disabled(focusedSession?.manuscriptEndAction == nil)

            // SP-210 Q1: ⌘, is the app's Settings (the Mac convention); Project Settings moves to ⌥⌘,.
            // ✅ (user, 2026-11-11, with SP-211's Linux): last, below a rule.
            Divider()
            Button("Project Settings…") {
                focusedSession?.showProjectSettings = true
            }
            .keyboardShortcut(",", modifiers: [.command, .option])
            .disabled(focusedSession == nil)
        }

        // Worlds menu (EP-031 SP-099 T-0408) — Doc 2 §7.3.
        //
        // ⚠️ This menu is where a writer SEES and CREATES worlds. Without it there
        // was no way to tell which world a project used, or to make one at all, so
        // the four world-scoped kinds (artifacts, chronicles, factions, rules) were
        // unreachable in the UI.
        //
        // "Remove All World References" is DESTRUCTIVE to pending links and belongs
        // here and nowhere else (§7.3) — never inline on a card, where it would read
        // as routine tidying. It arrives with the pending surface in SP-102.
        CommandMenu("Worlds") {
            Button("Manage Worlds…") {
                focusedSession?.showWorlds = true
            }
            .disabled(focusedSession == nil)
        }

        // Scene / Chapter menus (EP-019 SP-056, T-0214) — mouse-accessible equivalents of
        // the manuscript's structural keyboard commands, for writers who prefer the menu.
        // We do NOT attach the ⌘↩/⌘⌫ key equivalents here: those chords are owned by the
        // editor's proven keyDown path, and a SwiftUI menu key equivalent would intercept
        // the event before keyDown, risking a double-fire (two scenes) or a regression if
        // the menu ever fails to fire. The chord is shown in the title text instead. The
        // menu action routes to the same coordinator handler via the session bridge.
        // Merge acts on the caret's scene/chapter and no-ops when the caret isn't at a
        // valid merge point (start of a non-first scene/chapter), matching the keys.
        CommandMenu("Scene") {
            Button("New Scene  (⌘↩)") { focusedSession?.createSceneAction?() }
                .disabled(focusedSession?.createSceneAction == nil)
            Button("Merge Scene with Previous  (⌘⌫)") { focusedSession?.mergeSceneAction?() }
                .disabled(focusedSession?.mergeSceneAction == nil)

            // ⚠️ No key equivalents yet (2026-08-18, user-raised). ⌘↑/⌘↓ are document
            // start/end, ⌥↑/⌥↓ are paragraph start/end, and ⌃↑/⌃↓ belong to Mission
            // Control — all three with Shift-variants that extend the selection. Taking
            // any of them would cost an existing editing behaviour, so the functions ship
            // as menu items first and the binding stays an open question.
            Divider()
            Button("Go to Scene Start") { focusedSession?.sceneStartAction?() }
                .disabled(focusedSession?.sceneStartAction == nil)
            Button("Go to Scene End") { focusedSession?.sceneEndAction?() }
                .disabled(focusedSession?.sceneEndAction == nil)
        }

        CommandMenu("Chapter") {
            Button("New Chapter  (⇧⌘↩)") { focusedSession?.createChapterAction?() }
                .disabled(focusedSession?.createChapterAction == nil)
            Button("Merge Chapter with Previous  (⇧⌘⌫)") { focusedSession?.mergeChapterAction?() }
                .disabled(focusedSession?.mergeChapterAction == nil)

            Divider()
            Button("Go to Chapter Start") { focusedSession?.chapterStartAction?() }
                .disabled(focusedSession?.chapterStartAction == nil)
            Button("Go to Chapter End") { focusedSession?.chapterEndAction?() }
                .disabled(focusedSession?.chapterEndAction == nil)
        }

        // ✅ EP-046 — the manuscript's Edit ▸ Find and Format menus, in their own builder (a Commands builder takes at most
        // ten entries; [SP-164] made this one eleven).
        manuscriptCommands

        // View menu — toggles act on the focused project window. Inspector/Timeline are
        // per-window (session); the buffers palette is app-global (one panel that follows
        // the frontmost project), so its toggle binds to AppEnvironment, not the session.
        // ⚠️ SP-134 / T-0543 — `CommandGroup`, NOT `CommandMenu`.
        //
        // ⛔ THIS WAS `CommandMenu("View")` AND IT PRODUCED **TWO** VIEW MENUS: macOS already
        // synthesizes one (Show Tab Bar, Enter Full Screen), and `CommandMenu` ADDS A NEW MENU
        // rather than contributing to the existing one. A writer saw the app's toggles in one
        // "View" and the system's items in another. Found by the user's live pass 2026-09-22.
        //
        // ⚠️ THE iOS BRANCH ALREADY KNEW. Its own note (below, at `iosCommands`) records:
        // "No CommandMenu("View") — iOS already synthesizes a "View" menu; adding our own
        // duplicated it." ✅ The same trap, diagnosed on the other platform, never applied here.
        //
        // ✅ `CommandGroup(after: .sidebar)` INSERTS into the system View menu, next to the
        // sidebar/toolbar items it belongs beside.
        CommandGroup(after: .sidebar) {
            FocusButton(env: env, session: focusedSession)
                .keyboardShortcut("f", modifiers: [.command, .shift])
            Divider()
            if let session = focusedSession {
                Toggle("Show Scene Inspector", isOn: Bindable(session).inspectorVisible)
                    .keyboardShortcut("i", modifiers: [.command, .option])
                    .disabled(env.inFocus)
                Toggle("Show Timeline", isOn: Bindable(session).timelineVisible)
                    .keyboardShortcut("t", modifiers: [.command, .option])
                    .disabled(env.inFocus)
                // §7.3 (SP-102 R1): its own toggle, NOT tied to the Timeline. The
                // strip still only renders when a world is actually unavailable.
                Toggle("Show World Warnings", isOn: Bindable(session).worldWarningVisible)
                    .disabled(env.inFocus)
                Toggle("Show Buffers", isOn: Bindable(env).buffersPaletteVisible)
                    .keyboardShortcut("b", modifiers: [.command, .option])
                    .disabled(env.inFocus)
                // ✅ EP-047 S4 ([T-0589], P11): ⇧⌘H — "Hints". Per project; it travels (project-settings.json).
                if let prefs = session.projectPreferences {
                    Divider()
                    Toggle("Show Markup Hints", isOn: Bindable(prefs).markupHints)
                        .keyboardShortcut(ArcadeReaderFocus.yields("h", [.command, .shift]))
                }
                // [SP-226] Q6: the Navigator's chapters; Collapse All keeps the current one open.
                Divider()
                Button("Expand All Chapters") { session.viewportLoader?.expandAllChapters() }
                    .disabled(session.viewportLoader == nil)
                Button("Collapse All Chapters") { session.viewportLoader?.collapseAllChapters() }
                    .disabled(session.viewportLoader == nil)
            } else {
                Toggle("Show Scene Inspector", isOn: .constant(false))
                    .keyboardShortcut("i", modifiers: [.command, .option])
                    .disabled(true)
                Toggle("Show Timeline", isOn: .constant(false))
                    .keyboardShortcut("t", modifiers: [.command, .option])
                    .disabled(true)
                Toggle("Show World Warnings", isOn: .constant(false))
                    .disabled(true)
                Toggle("Show Buffers", isOn: .constant(false))
                    .keyboardShortcut("b", modifiers: [.command, .option])
                    .disabled(true)
                Divider()
                Toggle("Show Markup Hints", isOn: .constant(true))
                    .keyboardShortcut(ArcadeReaderFocus.yields("h", [.command, .shift]))
                    .disabled(true)
                Divider()
                Button("Expand All Chapters") {}.disabled(true)
                Button("Collapse All Chapters") {}.disabled(true)
            }
            // SP-296 Q6: the Trunk's camera, while it is the window in front.
            Divider()
            Button("Fit All") { trunkCamera?.fitAll() }.disabled(trunkCamera == nil)
            Button("Focus Selection") { trunkCamera?.focusSelection() }
                .disabled(!(trunkCamera?.hasSelection ?? false))
            Button("Actual Size") { trunkCamera?.actualSize() }.disabled(trunkCamera == nil)
            // SP-297 Q5: the Trunk's organization and Recompose….
            if let trunk = trunkCamera?.trunk {
                Divider()
                TrunkOrganizationCommands(trunk: trunk)
            }
        }

        // Edit menu — copy-buffer discoverability items (EP-019 SP-056, T-0214). The
        // three submenus are the discoverable face of the ⌘ / ⌃⌘ / ⌥ + digit chords. We do
        // NOT attach the digit key equivalents here: the chords are owned by the editor's
        // keyDown (a menu key equivalent fires before the responder chain and would
        // shadow the editor path); the chord is named in each submenu's header instead.
        // Clicking a menu item performs that one explicit action on the front project.
        CommandGroup(after: .pasteboard) {
            Divider()
            Menu("Copy To Buffer") {
                Text("⌘1–9 — copy the selection")
                ForEach(BufferService.slotIDs, id: \.self) { slotID in
                    Button("Buffer \(slotID)") {
                        focusedSession?.bufferService?.loadSelectionHandler?(slotID)
                    }
                }
            }
            .disabled(focusedSession?.bufferService == nil)

            Menu("Paste From Buffer") {
                Text("⌃⌘1–9 — paste at the cursor")
                ForEach(BufferService.slotIDs, id: \.self) { slotID in
                    Button("Buffer \(slotID)") {
                        focusedSession?.bufferService?.pasteFromBufferHandler?(slotID)
                    }
                }
            }
            .disabled(focusedSession?.bufferService == nil)

            Menu("Cut To Buffer") {
                Text("⌥1–9 — cut the selection")
                ForEach(BufferService.slotIDs, id: \.self) { slotID in
                    Button("Buffer \(slotID)") {
                        focusedSession?.bufferService?.cutIntoBufferHandler?(slotID)
                    }
                }
            }
            .disabled(focusedSession?.bufferService == nil)
            Divider()   // SP-296 Q8: a passage within one scene, to the Trunk
            Button("Set Aside to the Trunk") { focusedSession?.sendToTrunk?(true) }.disabled(focusedSession?.sendToTrunk == nil)
            Button("Send a Copy to the Trunk") { focusedSession?.sendToTrunk?(false) }.disabled(focusedSession?.sendToTrunk == nil)
        }

        // About menu. ✅ [SP-193]: the standard panel, which needs no window (the Welcome sheet did).
        CommandGroup(replacing: .appInfo) {
            Button("About Inkwyn") { AboutPanel.show() }
        }
        Group {   // ⚠️ one entry: a `CommandsBuilder` takes at most ten
            HelpCommands(env: env)
            ArcadeMarksCommands()   // SP-272 Q14
        }
    }
    #endif

    // MARK: — iOS/iPadOS menu commands (hardware-keyboard menu bar on iPad)

    // iPadOS surfaces a menu bar when a hardware keyboard is attached. Without an explicit
    // .commands block iPad shows only the generic system menus (empty File, no app actions).
    //
    // ✅ SP-223 live pass (user, 2026-11-18: *"make the iPad menus look like the … mac menus"*): the Mac's menus, in the Mac's
    // order, with the Mac's shortcuts. ⚠️ iPadOS builds Edit ▸ Find, Format and View only for an app that asks for SwiftUI's
    // `TextEditingCommands`, `TextFormattingCommands` and `SidebarCommands` (the call site) — without them ⌘F had no item, the
    // Format group had no menu to go in, and View was not shown.
    //   • No ⌘, on Project Settings — iOS reserves ⌘, for the Settings… item; ⌥⌘, as on the Mac.
    //   • No Show Buffers (no buffers palette on iOS yet — SP-223 Q2) and no Show Log Folder (no Finder).
    // Actions target the single active session.
    @CommandsBuilder
    private var iosCommands: some Commands {
        // SP-210 Q1: the menu bar's Settings… (⌘,) opens Scrivi's own Settings sheet, not the system Settings app.
        CommandGroup(replacing: .appSettings) {
            Button("Settings…") { env.showAppSettings = true }
                .keyboardShortcut(",", modifiers: .command)
        }
        CommandGroup(replacing: .newItem) {
            Button("New Project…") {
                env.presentNewProject()
            }
            .keyboardShortcut("n", modifiers: .command)
            .disabled(env.inFocus)

            Button("Open Project…") {
                env.presentOpenImporter()
            }
            .keyboardShortcut("o", modifiers: .command)
            .disabled(env.inFocus)

            Divider()

            ImportExportCommands(env: env, session: env.activeSession)   // [SP-215]

            Divider()

            Button("Close Project") {
                if let pid = env.activeSession?.openProjectResult?.projectID {
                    env.closeProject(projectID: pid)
                }
            }
            .keyboardShortcut("w", modifiers: .command)
            .disabled(env.activeSession == nil)
        }

        CommandMenu("Project") {
            Button("Stale History Branches…") {   // [SP-293] Q1: a purge now archives
                env.activeSession?.showStaleBranches = true
            }
            .disabled(env.activeSession == nil)

            // ✅ SP-223 Q5: as the Mac ([T-0574]: ⇧⌘0 / ⇧⌘1).
            Divider()
            Button("Go to Manuscript Start") { env.activeSession?.manuscriptStartAction?() }
                .keyboardShortcut("0", modifiers: [.command, .shift])
                .disabled(env.activeSession?.manuscriptStartAction == nil)
            Button("Go to Manuscript End") { env.activeSession?.manuscriptEndAction?() }
                .keyboardShortcut("1", modifiers: [.command, .shift])
                .disabled(env.activeSession?.manuscriptEndAction == nil)

            Divider()
            Button("Project Settings…") {
                env.activeSession?.showProjectSettings = true
            }
            .keyboardShortcut(",", modifiers: [.command, .option])
            .disabled(env.activeSession == nil)
        }

        CommandMenu("Worlds") {
            Button("Manage Worlds…") { env.activeSession?.showWorlds = true }
                .disabled(env.activeSession == nil)
        }

        // ✅ EP-055 S3a (SP-222 Q3): the Mac's Scene and Chapter edits. The keys are the manuscript's own (its key commands
        // take them ahead of the system's ⌘⌫), so the chord is shown in the title, as on the Mac.
        CommandMenu("Scene") {
            Button("New Scene  (⌘↩)") { env.activeSession?.createSceneAction?() }
                .disabled(env.activeSession?.createSceneAction == nil)
            Button("Merge Scene with Previous  (⌘⌫)") { env.activeSession?.mergeSceneAction?() }
                .disabled(env.activeSession?.mergeSceneAction == nil)
            // ✅ SP-223 Q5: the Mac's Go To items in the Mac's places; the toolbar's Go To stays.
            Divider()
            Button("Go to Scene Start") { env.activeSession?.sceneStartAction?() }
                .disabled(env.activeSession?.sceneStartAction == nil)
            Button("Go to Scene End") { env.activeSession?.sceneEndAction?() }
                .disabled(env.activeSession?.sceneEndAction == nil)
        }
        CommandMenu("Chapter") {
            Button("New Chapter  (⇧⌘↩)") { env.activeSession?.createChapterAction?() }
                .disabled(env.activeSession?.createChapterAction == nil)
            Button("Merge Chapter with Previous  (⇧⌘⌫)") { env.activeSession?.mergeChapterAction?() }
                .disabled(env.activeSession?.mergeChapterAction == nil)
            Divider()
            Button("Go to Chapter Start") { env.activeSession?.chapterStartAction?() }
                .disabled(env.activeSession?.chapterStartAction == nil)
            Button("Go to Chapter End") { env.activeSession?.chapterEndAction?() }
                .disabled(env.activeSession?.chapterEndAction == nil)
        }

        iosEditAndFormatCommands   // ⚠️ its own builder: a `CommandsBuilder` takes at most ten entries

        CommandGroup(replacing: .appInfo) {
            Button("About Inkwyn") { env.showAbout = true }
        }
        CommandGroup(after: .appInfo) {
            Button("User Manual") { }
                .disabled(true)
        }
    }

    @CommandsBuilder
    private var iosEditAndFormatCommands: some Commands {
        // ✅ EP-055 S3b (SP-223 Q4): the Mac's Format menu and shortcuts, in the system Format menu's place.
        CommandGroup(replacing: .textFormatting) {
            let format = env.activeSession?.formatAction
            Button("Bold") { format?(.bold) }.keyboardShortcut("b", modifiers: .command)
                .disabled(format == nil)
            Button("Italic") { format?(.italic) }.keyboardShortcut("i", modifiers: .command)
                .disabled(format == nil)
            Divider()
            Button("Heading 1") { format?(.heading(1)) }.keyboardShortcut("1", modifiers: [.command, .option])
                .disabled(format == nil)
            Button("Heading 2") { format?(.heading(2)) }.keyboardShortcut("2", modifiers: [.command, .option])
                .disabled(format == nil)
            Button("Heading 3") { format?(.heading(3)) }.keyboardShortcut("3", modifiers: [.command, .option])
                .disabled(format == nil)
            Button("Body") { format?(.body) }.keyboardShortcut("0", modifiers: [.command, .option])
                .disabled(format == nil)
            Divider()
            Button("Bulleted List") { format?(.bulletList) }.keyboardShortcut("l", modifiers: [.command, .option])
                .disabled(format == nil)
            Button("Numbered List") { format?(.numberedList) }.keyboardShortcut(ArcadeReaderFocus.yields("n", [.command, .option]))
                .disabled(format == nil)
        }

        // ✅ The Mac's View items, after the sidebar's. SP-199 live pass: as a Toggle, the inspector and timeline shortcuts
        // showed a panel but did not hide it again; a Button flips the live value (the suspected cause, not yet proven).
        CommandGroup(after: .sidebar) {
            let session = env.activeSession
            FocusButton(env: env, session: session)
                .keyboardShortcut("f", modifiers: [.command, .shift])
            Divider()
            Button("Show or Hide Scene Inspector") { session?.inspectorVisible.toggle() }
                .keyboardShortcut("i", modifiers: [.command, .option])
                .disabled(session == nil || env.inFocus)
            Button("Show or Hide Timeline") { session?.timelineVisible.toggle() }
                .keyboardShortcut("t", modifiers: [.command, .option])
                .disabled(session == nil || env.inFocus)
            if let session {
                Toggle("Show World Warnings", isOn: Bindable(session).worldWarningVisible)
                    .disabled(env.inFocus)
            } else {
                Toggle("Show World Warnings", isOn: .constant(false)).disabled(true)
            }
            Divider()
            // ✅ EP-047 S4 ([T-0589], P11): ⇧⌘H, per project. ⛔ It was not on iOS at all, so the branch marks could not be shown.
            if let prefs = session?.projectPreferences {
                Toggle("Show Markup Hints", isOn: Bindable(prefs).markupHints)
                    .keyboardShortcut(ArcadeReaderFocus.yields("h", [.command, .shift]))
            } else {
                Toggle("Show Markup Hints", isOn: .constant(true))
                    .keyboardShortcut(ArcadeReaderFocus.yields("h", [.command, .shift]))
                    .disabled(true)
            }
            // [SP-226] Q6: the Navigator's chapters; Collapse All keeps the current one open.
            Divider()
            Button("Expand All Chapters") { session?.viewportLoader?.expandAllChapters() }
                .disabled(session?.viewportLoader == nil)
            Button("Collapse All Chapters") { session?.viewportLoader?.collapseAllChapters() }
                .disabled(session?.viewportLoader == nil)
        }

        // ✅ SP-223 Q2: the copy buffers in Edit, as on the Mac. The chords are the manuscript's own key commands (as the
        // Mac's keyDown owns them), so each submenu names its chord instead of taking it.
        CommandGroup(after: .pasteboard) {
            let buffers = env.activeSession?.bufferService
            Divider()
            Menu("Copy To Buffer") {
                Text("⌘1–9 — copy the selection")
                ForEach(BufferService.slotIDs, id: \.self) { id in Button("Buffer \(id)") { buffers?.loadSelectionHandler?(id) } }
            }
            .disabled(buffers == nil)
            Menu("Paste From Buffer") {
                Text("⌃⌘1–9 — paste at the cursor")
                ForEach(BufferService.slotIDs, id: \.self) { id in Button("Buffer \(id)") { buffers?.pasteFromBufferHandler?(id) } }
            }
            .disabled(buffers == nil)
            Menu("Cut To Buffer") {
                Text("⌥1–9 — cut the selection")
                ForEach(BufferService.slotIDs, id: \.self) { id in Button("Buffer \(id)") { buffers?.cutIntoBufferHandler?(id) } }
            }
            .disabled(buffers == nil)
            Divider()   // SP-296 Q8
            Button("Set Aside to the Trunk") { env.activeSession?.sendToTrunk?(true) }.disabled(env.activeSession?.sendToTrunk == nil)
            Button("Send a Copy to the Trunk") { env.activeSession?.sendToTrunk?(false) }.disabled(env.activeSession?.sendToTrunk == nil)
        }
    }
}

// MARK: — App-level event wiring shared by every scene

// Installs the openWindow bridge, deep-link handlers, and app-resign save on whichever
// window is showing. Applied to both the Welcome window and each project window so a
// deep link works regardless of which window has focus.
private struct AppEventsModifier: ViewModifier {
    let env: AppEnvironment
    @Environment(\.openWindow) private var openWindow

    func body(content: Content) -> some View {
        content
            #if os(macOS)
            .onAppear {
                // Bridge SwiftUI's openWindow(id:"welcome") into the environment so
                // orchestration can reopen the Welcome window when the last project closes.
                // macOS only: iOS is single-scene and shows Landing itself; there openWindow is refused.
                env.openWelcomeAction = { openWindow(id: "welcome") }
            }
            #endif
            // Deep link via the scrivi:// URL scheme. On macOS this is handled at the
            // app level by AppDelegate.application(_:open:) (reliable across windows);
            // keep the per-view path for non-macOS platforms only.
            #if !os(macOS)
            .onOpenURL { url in
                env.launchURL = url   // [SP-224] before the Task: the session restore checks it
                Task { await env.handleDeepLink(url) }
            }
            #endif
            // Deep link via a tapped Core Spotlight result. The activity carries the item's
            // uniqueIdentifier ("<kind>:<id>") under CSSearchableItemActivityIdentifier. When
            // available we also recover the full scrivi:// deep link from the donated
            // contentAttributeSet.relatedUniqueIdentifier — it carries the projectID, so even a
            // scene tap can open a *closed* project. (This continuation path is known to be
            // unreliable on SwiftUI macOS; the scrivi:// URL scheme remains the primary route.)
            #if canImport(CoreSpotlight)
            .onContinueUserActivity(CSSearchableItemActionType) { activity in
                guard let uid = activity.userInfo?[CSSearchableItemActivityIdentifier] as? String
                else { return }
                let relatedURL = (activity.contentAttributeSet?.relatedUniqueIdentifier)
                    .flatMap(URL.init(string:))
                Task { await env.handleSpotlightItem(uniqueIdentifier: uid, relatedURL: relatedURL) }
            }
            #endif
            .onReceive(
                NotificationCenter.default.publisher(
                    for: {
                        #if os(macOS)
                        NSApplication.willResignActiveNotification
                        #else
                        UIApplication.willResignActiveNotification
                        #endif
                    }()
                )
            ) { _ in
                Task { await env.onAppResign() }
            }
            #if os(macOS)
            .background(WindowFrameAutosave())
            #endif
    }
}

// MARK: — Welcome window root (macOS)

#if os(macOS)
// Hosts the Landing view. Auto-dismisses itself once any project window is open, and is
// reopened by orchestration when the last project closes ("close on open, reopen when
// none left", EP-018 / T-0194).
private struct WelcomeWindowRoot: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismissWindow) private var dismissWindow

    var body: some View {
        LandingView()
            // When a project opens, close the Welcome window.
            .onChange(of: env.openProjects.isEmpty) { _, isEmpty in
                if !isEmpty { dismissWindow(id: "welcome") }
            }
            .onAppear {
                // If a project is already open when this appears (e.g. reopened then a
                // project still lingers), close immediately.
                if !env.openProjects.isEmpty { dismissWindow(id: "welcome") }
            }
    }
}
#endif

// MARK: — iOS root (single window)

#if !os(macOS)
// iOS/iPadOS/visionOS single-window root: shows the editor for the active project session,
// or the Landing view when none is open. (The macOS AppKit multi-window model and menu bar
// do not apply here; the full per-platform window UX is deferred — EP-018 non-goal.)
private struct iOSRootView: View {
    @Environment(AppEnvironment.self) private var env

    var body: some View {
        Group {
            if let session = env.activeSession {
                EditorView()
                    .environment(session)
            } else {
                LandingView()   // SP-246: the Keep; Settings is in its destination menu (Q8)
            }
        }
        .sheet(isPresented: Bindable(env).showAppSettings) { AppSettingsView() }
        .modifier(ArchiveFlowHost(env: env))   // [SP-206] the archive picker and questions, over either surface
        .alert(AppEnvironment.CopyQuestion.title,
               isPresented: Binding(get: { env.copyQuestion != nil }, set: { _ in }),   // its buttons answer
               presenting: env.copyQuestion) { q in   // [SP-293] T-0897
            if q.admits { Button("Set the Other Aside") { q.answer(.setOtherAside) } }
            Button("Open the Copy") { q.answer(.open) }
            Button("Cancel", role: .cancel) { q.answer(.cancel) }
        } message: { q in Text(q.message) }
        .alert(FocusQuestion.heading, isPresented: Binding(get: { env.focusQuestion != nil }, set: { _ in }),
               presenting: env.focusQuestion) { q in
            Button(FocusQuestion.end) { q.answer(true) }
            Button(FocusQuestion.stay, role: .cancel) { q.answer(false) }
        } message: { q in Text(q.message) }
        .alert(KeptConflictText.heading, isPresented: Binding(get: { env.keptQuestion != nil }, set: { if !$0 { env.keptQuestion = nil } }),
               presenting: env.keptQuestion) { s in   // T-0628
            Button(KeptConflictText.copy) { env.copyKept(s) }
            Button(KeptConflictText.stop, role: .destructive) { s.forgetKeptConflicts() }
            Button(KeptConflictText.later, role: .cancel) {}
        } message: { s in Text(KeptConflictText.message(s.openProjectResult?.projectTitle ?? "", s.keptConflicts)) }
    }
}
#endif

#if os(macOS)
/// The app menu's User Manual and Help ▸ Show Log Folder ([SP-190] Q1: the diagnostic log, for a writer to send with a
/// report — Linux: Help ▸ Show Log Folder).
private struct HelpCommands: Commands {
    let env: AppEnvironment
    var body: some Commands {
        // SP-246 Q1: here only because `appCommands` is at its limit of ten.
        CommandGroup(before: .windowList) {
            Button("The Keep") { env.openWelcomeAction?() }
                .keyboardShortcut("k", modifiers: [.command, .shift])
                .disabled(env.inFocus)
        }
        CommandGroup(after: .appInfo) {
            Button("User Manual") { }
                .disabled(true)
        }
        CommandGroup(after: .help) {
            Button("Show Log Folder") { NSWorkspace.shared.activateFileViewerSelecting([DiagnosticLog.file]) }
        }
    }
}
#endif

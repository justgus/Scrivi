import SwiftUI
#if os(macOS)
import AppKit
#endif

// Focus Mode (T-0556, T-0982, T-0983; SP-315): View ▸ Begin Focus leaves only the manuscript of ONE project, full screen on the Mac, and
// becomes End Focus. ⚠️ It COVERS the panels and changes none of their own settings, so ending it shows whatever was showing.

/// The project in Focus — kept over a quit. `madeFullScreen`: Focus took the window full screen, so ending it gives that back.
struct ProjectFocus: Codable, Equatable {
    var projectID: String
    var madeFullScreen = false

    private static let key = "scrivi.focus.v1"
    static func load() -> ProjectFocus? {
        UserDefaults.standard.data(forKey: key).flatMap { try? JSONDecoder().decode(ProjectFocus.self, from: $0) }
    }
    static func save(_ state: ProjectFocus?) {
        if let state { UserDefaults.standard.set(try? JSONEncoder().encode(state), forKey: key) }
        else { UserDefaults.standard.removeObject(forKey: key) }
    }
}

/// Q3: another project was asked for from outside (Finder, Files, Spotlight, a link) while one is in Focus.
struct FocusQuestion: Identifiable {
    let id = UUID()
    let title: String
    var answer: @MainActor (Bool) -> Void = { _ in }
    static let heading = "End Focus?"
    static let end = "End Focus and Open"
    static let stay = "Stay in Focus"
    var message: String { "“\(title)” is in Focus. Opening another project ends it." }
}

@MainActor
extension AppEnvironment {

    /// A project is in Focus and open: the ways to another project are grey.
    var inFocus: Bool { focus.map { openProjects.isOpen(projectID: $0.projectID) } ?? false }

    func isFocusing(_ session: ProjectSession?) -> Bool {
        guard let id = session?.openProjectResult?.projectID else { return false }
        return focus?.projectID == id
    }

    func toggleFocus(_ session: ProjectSession?) {
        if inFocus { endFocus() } else if let session { beginFocus(session) }
    }

    func beginFocus(_ session: ProjectSession) {
        guard !inFocus, let id = session.openProjectResult?.projectID else { return }
        focus = ProjectFocus(projectID: id)
        #if os(macOS)
        focus?.madeFullScreen = windows.beginFocus(projectID: id)
        #endif
    }

    func endFocus() {
        guard let was = focus else { return }
        focus = nil
        #if os(macOS)
        windows.endFocus(projectID: was.projectID, leaveFullScreen: was.madeFullScreen)
        #endif
    }

    /// Asked before a project is opened from outside. True: go on (Focus, if any, has ended). `same`: it is the one in Focus.
    func mayLeaveFocus(same: Bool) async -> Bool {
        guard let focus, !same else { return true }
        let title = openProjects.session(for: focus.projectID)?.projectPreferences?.projectTitle ?? ""
        let question = FocusQuestion(title: title.isEmpty ? "A project" : title)
        #if os(macOS)
        let alert = NSAlert()
        alert.messageText = FocusQuestion.heading
        alert.informativeText = question.message
        alert.addButton(withTitle: FocusQuestion.end)
        alert.addButton(withTitle: FocusQuestion.stay)
        let end = alert.runModal() == .alertFirstButtonReturn
        #else
        let end = await withCheckedContinuation { done in
            var asked = question
            asked.answer = { [weak self] end in
                guard let self, self.focusQuestion != nil else { return }   // answered once
                self.focusQuestion = nil
                done.resume(returning: end)
            }
            focusQuestion = asked
        }
        if !end { launchURL = nil }   // the project in Focus stays, also when this came while it was still opening
        #endif
        if end { endFocus() }
        return end
    }
}

/// View ▸ Begin Focus / End Focus, wherever a View menu is.
struct FocusButton: View {
    let env: AppEnvironment
    let session: ProjectSession?
    var body: some View {
        Button(env.inFocus ? "End Focus" : "Begin Focus",
               systemImage: env.inFocus ? "arrow.down.right.and.arrow.up.left" : "arrow.up.left.and.arrow.down.right") { env.toggleFocus(session) }
            .disabled(session == nil && !env.inFocus)
    }
}

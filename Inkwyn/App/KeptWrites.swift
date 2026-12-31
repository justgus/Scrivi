import SwiftUI
#if os(macOS)
import AppKit
#endif

// T-0628 (SP-315 Q9): writing kept on this device that could not be saved when its project came back, because the project was changed
// elsewhere meanwhile. Nothing was overwritten; the writer is told which scenes and can copy the kept text. It is asked at every
// open until they choose Stop Keeping It.
enum KeptConflictText {
    static let heading = "Some kept changes were not saved"
    static let copy = "Copy the Kept Text"
    static let stop = "Stop Keeping It"
    static let later = "Later"

    static func message(_ title: String, _ kept: [KeptText]) -> String {
        let names = kept.map { "“\(name($0))”" }
        let list = names.prefix(3).joined(separator: ", ") + (names.count > 3 ? " and \(names.count - 3) more" : "")
        return "“\(title)” was changed somewhere else after these changes were kept, so nothing was overwritten. "
            + "The kept text of \(list) is still on this device. Copy it, or stop keeping it."
    }

    static func name(_ k: KeptText) -> String {
        if !k.title.isEmpty { return k.title }
        let words = k.text.split(whereSeparator: \.isWhitespace).prefix(6).joined(separator: " ")
        return words.isEmpty ? "Untitled scene" : words + "…"
    }

    static func clipboard(_ kept: [KeptText]) -> String {
        kept.count == 1 ? kept[0].text : kept.map { "\(name($0))\n\n\($0.text)" }.joined(separator: "\n\n* * *\n\n")
    }
}

@MainActor
extension AppEnvironment {
    func askAboutKeptConflicts(_ session: ProjectSession) {
        guard !session.keptConflicts.isEmpty else { return }
        #if os(macOS)
        guard NSClassFromString("XCTestCase") == nil else { return }
        Task { @MainActor in   // after the project's window is up
            let alert = NSAlert()
            alert.messageText = KeptConflictText.heading
            alert.informativeText = KeptConflictText.message(session.openProjectResult?.projectTitle ?? "", session.keptConflicts)
            alert.addButton(withTitle: KeptConflictText.copy)
            alert.addButton(withTitle: KeptConflictText.later)
            alert.addButton(withTitle: KeptConflictText.stop).hasDestructiveAction = true
            switch alert.runModal() {
            case .alertFirstButtonReturn: copyKept(session)
            case .alertThirdButtonReturn: session.forgetKeptConflicts()
            default: break
            }
        }
        #else
        keptQuestion = session
        #endif
    }

    func copyKept(_ session: ProjectSession) {
        let text = KeptConflictText.clipboard(session.keptConflicts)
        #if os(macOS)
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(text, forType: .string)
        #else
        UIPasteboard.general.string = text
        #endif
    }
}

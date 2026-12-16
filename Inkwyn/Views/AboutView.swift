import SwiftUI
#if os(macOS)
import AppKit
#else
import UIKit
#endif

/// [SP-229] Q5: the Wynn stanza of the Old English Rune Poem — ᚹ, "joy", the *wyn* in Inkwyn — with our own translation.
/// ⛔ The rune itself is for the logo only (user, 2026-11-20), so the stanza starts at its first word.
enum WynnStanza {
    static let oldEnglish = "Wenne bruceþ, ðe can weana lyt\nsares and sorge and him sylfa hæfþ\nblæd and blysse and eac byrga geniht."
    static let english = "Joy is his who knows few woes,\nlittle pain or sorrow, and has for himself\nplenty and bliss, and shelter enough."
    static let source = "The Old English Rune Poem, wynn"
}

/// [SP-275] Q9 (T-0833): the sky's data, credited as its sources ask (`third_party/README.md`). One text, shown by the Mac's About
/// panel and by the Acknowledgements sheet of `AboutView`.
enum Acknowledgements {
    static let title = "Acknowledgements"
    /// [SP-291] Q7: one text, `Resources/About/acknowledgements.md`, shared with Linux's About — each `## ` line a heading.
    static let sections: [(heading: String, body: String)] = {
        guard let url = Bundle.main.url(forResource: "acknowledgements", withExtension: "md", subdirectory: "About"),
              let text = try? String(contentsOf: url, encoding: .utf8) else { return [] }   // boundary-ok: the app bundle's acknowledgements (SP-291 Q7), not a package
        return text.components(separatedBy: "## ").dropFirst().map { part in
            let lines = part.split(separator: "\n", maxSplits: 1, omittingEmptySubsequences: false)
            return (String(lines[0]).trimmingCharacters(in: .whitespaces),
                    lines.count > 1 ? String(lines[1]).trimmingCharacters(in: .whitespacesAndNewlines) : "")
        }
    }()
}

struct AboutView: View {

    @Environment(\.dismiss) private var dismiss
    @State private var showingAcknowledgements = false

    private var appName: String {
        Bundle.main.object(forInfoDictionaryKey: "CFBundleName") as? String ?? "Inkwyn"
    }
    private var version: String {
        Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String ?? "—"
    }
    /// [T-0622]: the commit it was built from (`scripts/stamp-version.sh`), `-dirty` with uncommitted changes.
    private var commit: String {
        Bundle.main.object(forInfoDictionaryKey: "ScriviCommit") as? String ?? "—"
    }

    private var appIcon: Image {
        #if os(macOS)
        return Image(nsImage: NSApp.applicationIconImage)
        #else
        return Image(uiImage: UIImage(named: "AppIcon") ?? UIImage(systemName: "pencil.and.outline")!)
        #endif
    }

    var body: some View {
        VStack(spacing: 16) {
            appIcon
                .resizable()
                .frame(width: 80, height: 80)
                .cornerRadius(16)

            Text(appName)
                .font(.title2.bold())

            Text("Version \(version) (\(commit))")
                .font(.callout)
                .foregroundStyle(.secondary)
                .textSelection(.enabled)   // a tester copies it into a report

            Text("A multi-platform authoring and worldbuilding app.")
                .font(.footnote)
                .foregroundStyle(.tertiary)
                .multilineTextAlignment(.center)

            VStack(spacing: 8) {
                Text(WynnStanza.oldEnglish).italic()
                Text(WynnStanza.english)
                Text("— \(WynnStanza.source)").foregroundStyle(.secondary)
            }
            .font(.footnote)
            .multilineTextAlignment(.center)

            Button(Acknowledgements.title) { showingAcknowledgements = true }
                .font(.footnote)
            Button("Close") { dismiss() }
                .keyboardShortcut(.defaultAction)
        }
        .padding(32)
        #if os(macOS)
        .frame(width: 300)
        #endif
        .sheet(isPresented: $showingAcknowledgements) { AcknowledgementsView() }
    }
}

#if os(macOS)
/// [SP-193] The Mac's About: AppKit's standard panel. ⛔ The `AboutView` sheet hung off the Welcome window, which is not
/// on screen while a project is open, so About showed nothing (live pass, 2026-10-24). The panel needs no window.
/// It reads "Version 1.0.296 (a566a30)": `ApplicationVersion` (the marketing version), then `Version` in brackets
/// (NSApplication.h), here the commit ([T-0622]).
enum AboutPanel {
    @MainActor static func show() {
        let info = Bundle.main.infoDictionary ?? [:]
        NSApp.orderFrontStandardAboutPanel(options: [
            .applicationVersion: info["CFBundleShortVersionString"] as? String ?? "—",
            .version: info["ScriviCommit"] as? String ?? "—",
            .credits: credits
        ])
    }

    private static var credits: NSAttributedString {
        let centered = NSMutableParagraphStyle()
        centered.alignment = .center
        let regular = NSFont.systemFont(ofSize: NSFont.smallSystemFontSize)
        let italic = NSFontManager.shared.convert(regular, toHaveTrait: .italicFontMask)
        let text = NSMutableAttributedString()
        func add(_ s: String, _ font: NSFont, _ color: NSColor = .labelColor) {
            text.append(NSAttributedString(string: s, attributes: [.font: font, .foregroundColor: color, .paragraphStyle: centered]))
        }
        add("A multi-platform authoring and worldbuilding app.\n\n", regular)
        add(WynnStanza.oldEnglish + "\n\n", italic)
        add(WynnStanza.english + "\n\n", regular)
        add("— " + WynnStanza.source, regular, .secondaryLabelColor)
        let bold = NSFont.boldSystemFont(ofSize: NSFont.smallSystemFontSize)
        add("\n\n" + Acknowledgements.title + "\n", bold)
        for (heading, body) in Acknowledgements.sections {
            add("\n" + heading + "\n", bold, .secondaryLabelColor)
            add(body + "\n", regular, .secondaryLabelColor)
        }
        return text
    }
}
#endif

/// [SP-275] Q9: the acknowledgements, on iPad and iPhone (the Mac shows them in its About panel).
struct AcknowledgementsView: View {
    @Environment(\.dismiss) private var dismiss
    var body: some View {
        NavigationStack {
            ScrollView {
                VStack(alignment: .leading, spacing: 18) {
                    ForEach(Acknowledgements.sections, id: \.heading) { section in
                        VStack(alignment: .leading, spacing: 6) {
                            Text(section.heading).font(.headline)
                            Text(section.body).font(.footnote).textSelection(.enabled)
                        }
                    }
                }
                .padding()
            }
            .navigationTitle(Acknowledgements.title)
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
        }
    }
}

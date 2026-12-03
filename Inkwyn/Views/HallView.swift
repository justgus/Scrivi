import SwiftUI
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// EP-063 S2 (SP-261): the Hall's surface, Tell this Story…, Read this Work, Return to Production…. Rulings: the Sprint.
//   Q3 — a grid of covers (artwork.png, or a title card), newest first; title and date beneath.
//   Q4 — the Tell sheet says what will be preserved and which tabs it joins; quiet afterwards (a word, no navigation).
//   Q5/Q6 — the reader: read-only, the edition's own typography, its place kept on this device.
//   Q8 — Tell a Story, near the bottom like Begin a Story, always; it lists the Keep's works (the Shelf's too).
//   Q9 — at compact width the tabs are a picker; a full-screen reader on iPhone.

struct HallSurface: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var sizeClass
    #endif

    var body: some View {
        let hall = env.hall
        let tabs = HallModel.tabs(editions: hall.editions, penNames: env.penNames)
        let tab = tabs.first { $0.id == hall.tabID } ?? tabs.first
        VStack(spacing: 16) {
            if let tab {
                picker(tabs, shown: tab).padding(.top, 72).padding(.horizontal, 24)
                grid(tab)
            } else {
                Spacer()
                VStack(spacing: 12) {   // Q8: the glyph, name and invitation above an empty grid
                    Image(Destination.hall.glyph).resizable().scaledToFit().frame(width: 64, height: 64).foregroundStyle(.secondary)
                    Text(Destination.hall.name).font(.largeTitle.weight(.semibold))
                    Text(Destination.hall.invitation).font(.title3).foregroundStyle(.secondary)
                }
                Spacer()
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background)
        .overlay(alignment: .bottom) {
            Button { hall.choosingWork = true } label: { Text("Tell a Story").font(.title3) }
                .buttonStyle(.borderedProminent)
                .padding(.bottom, 24)
        }
        .overlay(alignment: .top) {
            if let error = hall.error {
                Text(error).font(.callout).foregroundStyle(.red).padding(.top, 64).padding(.horizontal)
                    .onTapGesture { hall.error = nil }
            }
        }
        .task { await hall.load() }   // each time the Hall is shown (Q4: it refreshes when shown)
        // T-0777: removing deletes — so it asks, and names what goes.
        .confirmationDialog("Remove \(hall.duplicates.count == 1 ? "a duplicate edition" : "\(hall.duplicates.count) duplicate editions")?",
                            isPresented: Bindable(hall).confirmingCollapse, titleVisibility: .visible) {
            Button("Remove", role: .destructive) { Task { await hall.collapseDuplicates() } }
            Button("Cancel", role: .cancel) {}
        } message: {
            Text(HallModel.collapseMessage(hall.duplicates, editions: hall.editions))
        }
        #if os(iOS)
        .sheet(item: Binding(get: { Self.phone ? nil : hall.reading }, set: { hall.reading = $0 })) { EditionReaderView(edition: $0) }
        .fullScreenCover(item: Binding(get: { Self.phone ? hall.reading : nil }, set: { hall.reading = $0 })) {
            EditionReaderView(edition: $0)
        }
        #endif
    }

    #if os(iOS)
    private static var phone: Bool { UIDevice.current.userInterfaceIdiom == .phone }
    #endif

    /// Q1, Q9: a tab per pen name — a segmented control, or a picker at compact width.
    @ViewBuilder private func picker(_ tabs: [HallTab], shown: HallTab) -> some View {
        let hall = env.hall
        let selection = Binding(get: { shown.id }, set: { hall.tabID = $0; hall.selectedID = nil })
        let p = Picker("Pen Name", selection: selection) {
            ForEach(tabs) { Text($0.name).tag($0.id).accessibilityLabel("\($0.name), \($0.editions.count) told") }
        }
        #if os(iOS)
        if sizeClass == .compact { p.pickerStyle(.menu) } else { p.pickerStyle(.segmented).labelsHidden().frame(maxWidth: 640) }
        #else
        p.pickerStyle(.segmented).labelsHidden().frame(maxWidth: 640)
        #endif
    }

    private func grid(_ tab: HallTab) -> some View {
        let hall = env.hall
        return ScrollView {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 150, maximum: 220), spacing: 28)], spacing: 28) {
                ForEach(tab.editions) { e in
                    VStack(spacing: 6) {
                        EditionCover(edition: e)
                            .overlay(RoundedRectangle(cornerRadius: 4)
                                .stroke(Color.accentColor, lineWidth: hall.selectedID == e.editionID ? 3 : 0))
                        Text(e.displayName.isEmpty ? "Untitled" : e.displayName).font(.headline).lineLimit(2)
                            .multilineTextAlignment(.center)
                        Text([HallModel.editionLabel(e), HallModel.toldDate(e)].compactMap { $0 }.joined(separator: " · "))
                            .font(.caption).foregroundStyle(.secondary)   // T-0776
                    }
                    .contentShape(Rectangle())
                    .onTapGesture(count: 2) { HallActions.read(e, env) }   // Q5: double-click (tap on iPad and iPhone)
                    .onTapGesture { hall.selectedID = e.editionID }
                    .contextMenu { HallActions.menu(e, env) }   // a long press on iPad and iPhone (Q9)
                    .accessibilityElement(children: .ignore)
                    .accessibilityLabel(HallModel.spokenLabel(e))
                    .accessibilityAddTraits(.isButton)
                    .accessibilityAction { HallActions.read(e, env) }
                    .accessibilityAction(named: "Read this Work") { HallActions.read(e, env) }
                    .accessibilityAction(named: "Return to Production") { HallActions.returnToProduction(e, env) }
                }
            }
            .padding(24)
            .padding(.bottom, 64)   // clear of Tell a Story
        }
        // A click or tap off every cover deselects (live pass step 10); a cover's own tap wins over this one.
        .contentShape(Rectangle())
        .onTapGesture { hall.selectedID = nil }
        #if os(macOS)
        .onExitCommand { hall.selectedID = nil }
        #endif
        .transaction { if reduceMotion { $0.animation = nil } }   // Q10
    }
}

/// The Hall's commands — the cover's context menu and the destination menu share them (Q10).
@MainActor enum HallActions {
    @ViewBuilder static func menu(_ e: Edition, _ env: AppEnvironment) -> some View {
        Button("Read this Work") { read(e, env) }
        if HallModel.canReturn(to: e) {   // Q7: only when this device can find the project
            Button("Return to Production…") { returnToProduction(e, env) }
        }
    }

    static func read(_ e: Edition, _ env: AppEnvironment) {
        env.hall.selectedID = e.editionID
        #if os(macOS)
        EditionReaderWindows.show(e, env: env)
        #else
        env.hall.reading = e
        #endif
    }

    /// Q7: opens the project as it is now; the edition is untouched. A project gone by now is reported, never crashed on.
    static func returnToProduction(_ e: Edition, _ env: AppEnvironment) {
        Task {
            if await env.ensureOpenAndShow(projectID: e.source.projectID) == nil, env.projectError == nil {
                env.projectError = ScriviError(code: -1, message: "“\(e.source.projectTitleAtTell)” could not be found.")
            }
        }
    }
}

/// Q3: the edition's artwork, or a plain title card when it has none.
struct EditionCover: View {
    let edition: Edition
    @Environment(\.colorScheme) private var scheme

    var body: some View {
        // The 2:3 frame is fixed first and the art laid over it: a scaledToFill image inside the sized view grew the view to the
        // image's own proportions, so the clip clipped nothing (live pass step 5).
        Color.clear.aspectRatio(2.0 / 3.0, contentMode: .fit).overlay {
            if let path = edition.artworkPath, let image = Self.image(path) {
                image.resizable().scaledToFill()
            } else {
                (scheme == .dark ? Color(white: 0.32) : Color(red: 0.985, green: 0.972, blue: 0.945))   // as FolioShape's paper
                VStack(spacing: 8) {
                    Text(edition.displayName.isEmpty ? "Untitled" : edition.displayName)
                        .font(.system(.title3, design: .serif).weight(.semibold))
                    if !edition.subtitle.isEmpty { Text(edition.subtitle).font(.system(.callout, design: .serif)).italic() }
                    if !edition.authors.isEmpty {
                        Text(edition.authors.map(\.displayName).joined(separator: " & ")).font(.system(.caption, design: .serif))
                    }
                }
                .multilineTextAlignment(.center)
                .foregroundStyle(.primary)
                .padding(12)
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: 4))
        .shadow(radius: 2, y: 1)
    }

    static func image(_ path: String) -> Image? {
        #if os(macOS)
        NSImage(contentsOfFile: path).map { Image(nsImage: $0) }
        #else
        UIImage(contentsOfFile: path).map { Image(uiImage: $0) }
        #endif
    }
}

// MARK: — Tell this Story… (Q4, Q8)

/// Q8: the Keep's works — the Shelf's included — to choose one to tell.
struct KeepWorkChooser: View {
    @Environment(AppEnvironment.self) private var env
    let done: () -> Void

    var body: some View {
        let keep = env.keep
        NavigationStack {
            Group {
                if keep.works.isEmpty {
                    Text("There are no works in the Keep.").foregroundStyle(.secondary)
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                } else {
                    List(keep.works) { w in
                        let summary: ProjectSummary? = if case .ready(let s) = keep.cards[w.projectID] { s } else { nil }
                        NavigationLink {
                            TellSheet(work: w, done: done)
                        } label: {
                            VStack(alignment: .leading) {
                                Text(summary.map { $0.title.isEmpty ? "Untitled" : $0.title } ?? (w.lastPath as NSString).lastPathComponent)
                                if let pen = summary?.penName { Text(pen).font(.caption).foregroundStyle(.secondary) }
                            }
                        }
                        .disabled(summary == nil)   // a work the Keep cannot reach cannot be told
                    }
                }
            }
            .navigationTitle("Tell a Story")
            .toolbar { ToolbarItem(placement: .cancellationAction) { Button("Cancel", action: done) } }
        }
        .frame(minWidth: 420, minHeight: 360)
        .task { if !keep.loaded { await keep.load() } }   // a launch straight into the Hall has not read the Keep yet
    }
}

/// Q4: what the Tell will preserve, and which pen names' tabs it joins; Cancel or Tell. Afterwards, a word (no navigation).
struct TellSheet: View {
    @Environment(AppEnvironment.self) private var env
    let work: KeepWork
    let done: () -> Void
    @State private var summary: ProjectSummary?
    @State private var subtitle = ""
    @State private var failure: String?
    @State private var telling = false
    @State private var told: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if let told {
                Text(told).font(.title3)
                HStack { Spacer(); Button("Done", action: done).keyboardShortcut(.defaultAction) }
            } else {
                Text("Tell this Story").font(.title2.weight(.semibold))
                if let s = summary {
                    let named = s.authors.filter { !$0.unnamed }.map(\.displayName)
                    Text(s.title.isEmpty ? "Untitled" : s.title).font(.title3)
                    if !subtitle.isEmpty { Text(subtitle).italic() }
                    Text("\(s.wordCount.formatted()) words")
                    Text(named.isEmpty ? "No author is credited." : "By " + ListFormatter.localizedString(byJoining: named))
                    Text("It will join: " + joins(named)).foregroundStyle(.secondary)
                    Text("The text and artwork are preserved as they are now. Later changes to the work never change it.")
                        .font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                } else if failure == nil {
                    ProgressView()
                }
                if let failure { Text(failure).foregroundStyle(.red).fixedSize(horizontal: false, vertical: true) }
                HStack {
                    Spacer()
                    Button("Cancel", action: done).keyboardShortcut(.cancelAction)
                    Button("Tell") { tell() }.keyboardShortcut(.defaultAction).disabled(summary == nil || telling)
                }
            }
        }
        .padding(24)
        .frame(minWidth: 400)
        .task { await load() }
    }

    /// The tabs this Tell joins: each credited author's (the Tell adds a name the pen-name menu lacks), else Uncredited.
    private func joins(_ named: [String]) -> String {
        let pens = named.map { $0.trimmingCharacters(in: .whitespacesAndNewlines) }.filter { !$0.isEmpty }
        return pens.isEmpty ? "Uncredited" : ListFormatter.localizedString(byJoining: pens)
    }

    private func load() async {
        let engine = env.engine, work = work
        do {
            let (s, settings) = try await Task.detached {
                try KeepModel.withProjectPath(of: work) { path in
                    (try engine.projectSummary(projectRootPath: path), try? engine.getProjectSettings(projectRootPath: path).documentJSON)
                }
            }.value
            subtitle = settings.flatMap { $0.data(using: .utf8) }
                .flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] }?[ProjectPreferences.subtitleKey] as? String ?? ""
            summary = s
        } catch {
            failure = "This work cannot be told: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }

    private func tell() {
        telling = true
        Task {
            do {
                let unchanged = try await env.hall.tell(work)
                // The Tell may have added a co-author to the pen-name menu: read it again, so the tab appears.
                env.penNames = (try? env.engine.getPenNames(appSupportRoot: env.appSupportRoot)) ?? env.penNames
                let title = "“\(summary.map { $0.title.isEmpty ? "Untitled" : $0.title } ?? "Untitled")”"
                told = unchanged ? "Nothing in \(title) has changed since it was last told, so no new edition was made."   // T-0777
                                 : "\(title) was told. It is in the Hall."
            } catch {
                failure = "It was not told: \((error as? ScriviError)?.message ?? error.localizedDescription)"
            }
            telling = false
        }
    }
}

// MARK: — Read this Work (Q5, Q6)

/// The edition's typography (Q6 (a)): what the Tell recorded, else the defaults.
extension ManuscriptTypography {
    init(_ t: Edition.Typography?) {
        self.init(faceName: t?.typeface ?? BundledFonts.manifest.default,
                  size: CGFloat(t?.textSize ?? Double(Self.defaultSize)),
                  indent: t?.paragraphIndent.flatMap(ParagraphIndent.init(rawValue:)) ?? Self.defaultIndent,
                  indentEm: CGFloat(t?.indentEm ?? Double(Self.defaultIndentEm)))
    }
}

/// The edition's Markdown, drawn read-only: headings and emphasis through `MarkdownBlocks`, markers and heading prefixes
/// hidden, the body indented as the writer chose.
enum EditionReaderText {
    static func attributed(_ markdown: String, _ t: ManuscriptTypography) -> NSAttributedString {
        let out = NSMutableAttributedString()
        let u = Array(markdown.utf16)
        let color = PlatformColor.manuscriptText
        var previousBody = false
        for (i, r) in MarkdownEmphasis.blocks(of: u).enumerated() {
            var end = NSMaxRange(r)
            if end > r.location, u[end - 1] == 0x0A { end -= 1 }   // a block keeps its last line's newline; the gap is added below
            let b = Array(u[r.location..<end])
            let a = MarkdownBlocks.analyze(String(decoding: b, as: UTF16.self))
            var hidden = Set<Int>()
            for m in a.markers { hidden.formUnion(m.range.location..<NSMaxRange(m.range)) }
            for h in a.headings { hidden.formUnion(h.prefix.location..<NSMaxRange(h.prefix)) }
            if i > 0 {   // end the last paragraph; the blank line between, small when an indent is on (P10)
                out.append(NSAttributedString(string: "\n", attributes: [.font: t.bodyFont, .foregroundColor: color]))
                out.append(NSAttributedString(string: "\n", attributes: [.font: t.bodyFont,
                    .paragraphStyle: t.firstLineIndent > 0 ? t.gapParagraphStyle : t.paragraphStyle()]))
            }
            var lineStart = 0
            while lineStart < b.count {
                var lineEnd = lineStart
                while lineEnd < b.count, b[lineEnd] != 0x0A { lineEnd += 1 }
                let level = a.headings.first { $0.line.location == lineStart }?.level
                let indent = level == nil && lineStart == 0 && (t.indent == .every || (t.indent == .book && previousBody))
                let style = level.map { t.paragraphStyle(lineFor: t.headingSize(level: $0), heading: true) }
                    ?? t.paragraphStyle(firstLineIndent: indent ? t.firstLineIndent : 0)
                var k = lineStart
                while k < lineEnd {   // runs of one style, skipping what the reader never sees
                    if hidden.contains(k) { k += 1; continue }
                    let s = a.style(at: k)
                    var j = k
                    var run: [UInt16] = []
                    while j < lineEnd, hidden.contains(j) || a.style(at: j) == s {
                        if !hidden.contains(j) { run.append(b[j]) }
                        j += 1
                    }
                    out.append(NSAttributedString(string: String(decoding: run, as: UTF16.self),
                                                  attributes: [.font: t.font(level: level, style: s), .paragraphStyle: style,
                                                               .foregroundColor: color]))
                    k = j
                }
                if lineEnd < b.count {
                    out.append(NSAttributedString(string: "\n", attributes: [.font: t.bodyFont, .paragraphStyle: style]))
                }
                lineStart = lineEnd + 1
            }
            previousBody = a.headings.isEmpty
        }
        return out
    }
}

/// Q5: the reader — the edition's text, its typography, and where it was left on this device.
struct EditionReaderView: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let edition: Edition
    @State private var text: NSAttributedString?
    @State private var failure: String?

    var body: some View {
        #if os(iOS)
        NavigationStack {
            content
                .navigationTitle((edition.displayName.isEmpty ? "Untitled" : edition.displayName)
                                 + (HallModel.editionLabel(edition).map { ", \($0)" } ?? ""))
                .navigationBarTitleDisplayMode(.inline)
                .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
        }
        #else
        content.frame(minWidth: 480, minHeight: 400)
        #endif
    }

    @ViewBuilder private var content: some View {
        Group {
            if let text {
                ReaderTextView(text: text, editionID: edition.editionID)
            } else if let failure {
                Text(failure).foregroundStyle(.red).padding()
            } else {
                ProgressView()
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background)
        .task {
            do {
                let got = try await env.hall.read(edition.editionID)
                text = EditionReaderText.attributed(got.text, ManuscriptTypography(got.edition.typography))
            } catch {
                failure = "This edition could not be read: \((error as? ScriviError)?.message ?? error.localizedDescription)"
            }
        }
    }
}

#if os(macOS)
/// A read-only text view that reopens where it was left (a fraction of the text scrolled).
/// shortcut: the place is a scroll fraction, so a much narrower window reopens near, not exactly at, the line; keep a
/// character offset if readers report drift.
private struct ReaderTextView: NSViewRepresentable {
    let text: NSAttributedString
    let editionID: String

    func makeNSView(context: Context) -> NSScrollView {
        let scroll = NSTextView.scrollableTextView()
        let tv = scroll.documentView as! NSTextView
        tv.isEditable = false
        tv.isSelectable = true
        tv.drawsBackground = false
        tv.textContainerInset = NSSize(width: 48, height: 40)
        tv.textStorage?.setAttributedString(text)
        tv.setAccessibilityLabel("The text of this edition")
        scroll.drawsBackground = false
        scroll.contentView.postsBoundsChangedNotifications = true
        context.coordinator.observe(scroll, editionID: editionID)
        DispatchQueue.main.async {   // after the first layout: the saved place
            guard let doc = scroll.documentView else { return }
            let range = doc.frame.height - scroll.contentView.bounds.height
            if range > 0 { doc.scroll(NSPoint(x: 0, y: range * HallModel.readerPosition(editionID: editionID))) }
            context.coordinator.restored = true
        }
        return scroll
    }

    func updateNSView(_ nsView: NSScrollView, context: Context) {}
    func makeCoordinator() -> Coordinator { Coordinator() }

    @MainActor final class Coordinator {
        nonisolated(unsafe) private var token: NSObjectProtocol?   // set once on the main actor; read only by deinit
        var restored = false   // never save the first layout's zero over the kept place
        func observe(_ scroll: NSScrollView, editionID: String) {
            token = NotificationCenter.default.addObserver(forName: NSView.boundsDidChangeNotification, object: scroll.contentView,
                                                           queue: .main) { [weak self, weak scroll] _ in
                MainActor.assumeIsolated {
                    guard let self, self.restored, let scroll, let doc = scroll.documentView else { return }
                    let range = doc.frame.height - scroll.contentView.bounds.height
                    if range > 0 { HallModel.setReaderPosition(scroll.contentView.bounds.origin.y / range, editionID: editionID) }
                }
            }
        }
        deinit { if let token { NotificationCenter.default.removeObserver(token) } }
    }
}

/// Q5: one reader window per edition, reused when it is read again.
@MainActor enum EditionReaderWindows {
    private static var open: [String: NSWindow] = [:]

    static func show(_ e: Edition, env: AppEnvironment) {
        if let w = open[e.editionID] { w.makeKeyAndOrderFront(nil); return }
        let w = NSWindow(contentViewController: NSHostingController(rootView: EditionReaderView(edition: e).environment(env)))
        w.title = e.displayName.isEmpty ? "Untitled" : e.displayName
        w.subtitle = [HallModel.editionLabel(e), "Told " + HallModel.toldDate(e)].compactMap { $0 }.joined(separator: " · ")
        w.styleMask = [.titled, .closable, .miniaturizable, .resizable]
        w.isReleasedWhenClosed = false
        w.setContentSize(NSSize(width: 720, height: 820))
        w.setFrameAutosaveName("Inkwyn.EditionReader")
        w.center()
        open[e.editionID] = w
        let id = e.editionID
        NotificationCenter.default.addObserver(forName: NSWindow.willCloseNotification, object: w, queue: .main) { _ in
            MainActor.assumeIsolated { open[id] = nil }
        }
        w.makeKeyAndOrderFront(nil)
    }
}
#else
private struct ReaderTextView: UIViewRepresentable {
    let text: NSAttributedString
    let editionID: String

    func makeUIView(context: Context) -> UITextView {
        let tv = UITextView()
        tv.isEditable = false
        tv.isSelectable = true
        tv.backgroundColor = .clear
        tv.textContainerInset = UIEdgeInsets(top: 32, left: 24, bottom: 32, right: 24)
        tv.attributedText = text
        tv.accessibilityLabel = "The text of this edition"
        tv.delegate = context.coordinator
        context.coordinator.editionID = editionID
        DispatchQueue.main.async {   // after the first layout: the saved place
            let range = tv.contentSize.height - tv.bounds.height
            if range > 0 { tv.setContentOffset(CGPoint(x: 0, y: range * HallModel.readerPosition(editionID: editionID)), animated: false) }
            context.coordinator.restored = true
        }
        return tv
    }

    func updateUIView(_ uiView: UITextView, context: Context) {}
    func makeCoordinator() -> Coordinator { Coordinator() }

    final class Coordinator: NSObject, UITextViewDelegate {
        var editionID = ""
        var restored = false
        func scrollViewDidScroll(_ s: UIScrollView) {
            let range = s.contentSize.height - s.bounds.height
            guard restored, range > 0 else { return }   // never save the first layout's zero over the kept place
            HallModel.setReaderPosition(s.contentOffset.y / range, editionID: editionID)
        }
    }
}
#endif

import SwiftUI
import PDFKit
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// EP-064 S5 (SP-271, T-0817): the Arcade's Reader. Rulings: docs/Sprints/Sprint-SP-271.md.
//   Q8  — PDF in PDFKit; the readable formats in the Hall's paged reader (`ReaderPager`); EPUB in ArcadeEpubReader.swift.
//   Q9  — Find… in all three; PDF zoom; the text size for reflowable text — per device and per format, never per work (R3).
//   Q10 — Reading writes the place as pages turn; Reference never does; Continue Reading from Here writes it once.
//   Q11 — the Mac: one Reading window per work, Reference windows beside it; iPad and iPhone: full screen, one at a time.

enum ArcadeReaderMode: Sendable { case reading, reference }

/// One Reader window (or screen): the work, how it opens, its mode, and where it is.
@Observable @MainActor final class ArcadeReaderSession: Identifiable {
    let id = UUID()
    let work: CollectedWork
    let opened: ArcadeOpened
    private(set) var mode: ArcadeReaderMode
    @ObservationIgnored weak var model: ArcadeModel?
    /// Where the Reader opened: the saved place, or nil for the beginning (unread, restarted).
    let start: ArcadeLocator?
    private(set) var place: ArcadeLocator?
    private(set) var fraction: Double
    private(set) var atEnd = false
    var query = ""
    var finding = false
    private(set) var notFound = false
    /// The host's quiet footer ("Chapter 2 · page 3 of 12"), where it draws none itself.
    var pageLabel = ""
    /// A document the host could not show, with why.
    var failure: String?
    /// Q9: an index into `scales` — the text size, or a PDF's zoom.
    var step: Int {
        didSet { UserDefaults.standard.set(step, forKey: Self.stepKey(opened.kind)); resize?(scale) }
    }
    /// The host's commands: Find… (forward or back; true when found), and the size or zoom.
    @ObservationIgnored var findHandler: ((String, Bool) async -> Bool)?
    @ObservationIgnored var resize: ((Double) -> Void)?
    @ObservationIgnored private var dirty = false
    @ObservationIgnored private var pendingSave: Task<Void, Never>?

    /// TU-21: five text sizes; a PDF's zoom over its fit.
    nonisolated static let textScales: [Double] = [0.8, 0.9, 1.0, 1.15, 1.3]
    nonisolated static let zoomScales: [Double] = [0.75, 1.0, 1.5, 2.0, 3.0]
    var scales: [Double] { opened.kind == "pdf" ? Self.zoomScales : Self.textScales }
    var scale: Double { scales[step] }
    /// Q9: no typography for a fixed layout (C-03).
    var offersSize: Bool { !(opened.epub?.isFixed ?? false) }

    nonisolated static func stepKey(_ kind: String) -> String { "inkwyn.arcade.reader.step.\(kind)" }

    init(work: CollectedWork, opened: ArcadeOpened, mode: ArcadeReaderMode, model: ArcadeModel?) {
        self.work = work
        self.opened = opened
        self.mode = mode
        self.model = model
        start = opened.reading.isUnread ? nil : opened.reading.position
        fraction = opened.reading.fraction ?? 0
        let saved = UserDefaults.standard.object(forKey: Self.stepKey(opened.kind)) as? Int
        step = min(max(saved ?? (opened.kind == "pdf" ? 1 : 2), 0), 4)
    }

    /// The host moved: in Reading mode the place is written once the pages settle (Q10).
    func moved(to locator: ArcadeLocator, fraction: Double, atEnd: Bool) {
        place = locator
        self.fraction = fraction
        self.atEnd = atEnd
        guard mode == .reading else { return }
        dirty = true
        pendingSave?.cancel()
        pendingSave = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(600))
            if !Task.isCancelled { self?.save() }
        }
    }

    private func save() {
        guard dirty, let place else { return }
        dirty = false
        // Q2: the last page reached in Reading mode makes it read.
        model?.saveReading(work.collectedID, position: place, fraction: fraction, status: atEnd ? "read" : nil)
    }

    /// Closing, or leaving Reading: the latest place written now.
    func flush() {
        pendingSave?.cancel()
        save()
    }

    /// Q10: Reading → Reference at any time; the place stays where Reading left it.
    func toReference() {
        flush()
        mode = .reference
    }

    /// Q10: Reference → Reading only here — this place written once, and the window reads from now on.
    func continueReadingFromHere() {
        mode = .reading
        dirty = true
        save()
    }

    func find(forward: Bool) async {
        let q = query.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !q.isEmpty, let findHandler else { return }
        notFound = !(await findHandler(q, forward))
        if notFound {
            Task { [weak self] in
                try? await Task.sleep(for: .seconds(2))
                self?.notFound = false
            }
        }
    }

    func step(by d: Int) { step = min(max(step + d, 0), scales.count - 1) }
}

struct ArcadeReaderView: View {
    @Bindable var session: ArcadeReaderSession
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        #if os(macOS)
        content
            .navigationTitle(session.work.title)
            .navigationSubtitle(session.mode == .reading ? "Reading" : "Reference")
            .toolbar { tools }
            .frame(minWidth: 480, minHeight: 400)
        #else
        NavigationStack {
            content
                .navigationTitle(session.work.title)
                .navigationBarTitleDisplayMode(.inline)
                .toolbar {
                    ToolbarItem(placement: .cancellationAction) { Button("Done") { session.flush(); dismiss() } }
                    tools
                }
        }
        .interactiveDismissDisabled()   // a swipe down is a page, not a dismissal (as the Hall's reader)
        #endif
    }

    @ViewBuilder private var content: some View {
        Group {
            switch session.opened.kind {
            case "pdf": ArcadePDFHost(session: session)
            case "epub": ArcadeEpubHost(session: session)
            default: ArcadeTextHost(session: session)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background)
        .overlay {
            if let failure = session.failure {
                Text(failure).foregroundStyle(.secondary).multilineTextAlignment(.center).padding().background(.background)
            }
        }
        .overlay(alignment: .top) {
            if session.notFound {
                Text("Not found").padding(.horizontal, 14).padding(.vertical, 6).background(.regularMaterial, in: Capsule()).padding(.top, 8)
            }
        }
        .searchable(text: $session.query, isPresented: $session.finding, prompt: "Find in this work")
        .onSubmit(of: .search) { Task { await session.find(forward: true) } }
        .background {   // ⌘F, ⌘G, ⇧⌘G (Q9)
            Group {
                Button("Find…") { session.finding = true }.keyboardShortcut("f", modifiers: .command)
                Button("Find Next") { Task { await session.find(forward: true) } }.keyboardShortcut("g", modifiers: .command)
                Button("Find Previous") { Task { await session.find(forward: false) } }.keyboardShortcut("g", modifiers: [.command, .shift])
            }
            .opacity(0).frame(width: 0, height: 0).accessibilityHidden(true)
        }
        .onDisappear { session.flush() }
    }

    @ToolbarContentBuilder private var tools: some ToolbarContent {
        ToolbarItemGroup(placement: .primaryAction) {
            if session.offersSize {
                let pdf = session.opened.kind == "pdf"
                Button { session.step(by: -1) } label: { Label(pdf ? "Zoom Out" : "Smaller Text", systemImage: pdf ? "minus.magnifyingglass" : "textformat.size.smaller") }
                    .keyboardShortcut("-", modifiers: .command)
                    .disabled(session.step == 0)
                Button { session.step(by: 1) } label: { Label(pdf ? "Zoom In" : "Larger Text", systemImage: pdf ? "plus.magnifyingglass" : "textformat.size.larger") }
                    .keyboardShortcut("=", modifiers: .command)
                    .disabled(session.step == session.scales.count - 1)
            }
            switch session.mode {
            case .reading:
                Button { session.toReference() } label: { Label("Switch to Reference", systemImage: "bookmark.slash") }
                    .help("Reference keeps your reading place where it is")
            case .reference:
                Button { session.continueReadingFromHere() } label: { Label("Continue Reading from Here", systemImage: "bookmark") }
                    .help("Make this your reading place")
            }
        }
    }
}

// MARK: — The readable formats: the Hall's paged reader over text.md, its place kept in the World

private struct ArcadeTextHost: View {
    let session: ArcadeReaderSession
    @State private var text: String?
    @State private var pager: ReaderPager?

    var body: some View {
        Group {
            if let pager { PagerView(pager: pager).id(ObjectIdentifier(pager)) } else if session.failure == nil { ProgressView() }
        }
        .task {
            let path = session.opened.path
            do {
                text = try await Task.detached { try String(contentsOfFile: path, encoding: .utf8) }.value
                build(at: session.start?.offset ?? 0)
                session.moved(to: ArcadeLocator(offset: pager?.place ?? 0), fraction: session.fraction, atEnd: false)
            } catch {
                session.failure = "This work could not be read: \(error.localizedDescription)"
            }
        }
    }

    /// A new pager at `place` for the current text size (Q9: the size changes the pages, never the place).
    private func build(at place: Int) {
        guard let text else { return }
        let t = ManuscriptTypography(faceName: BundledFonts.manifest.default, size: ManuscriptTypography.defaultSize * session.scale)
        let attributed = EditionReaderText.attributed(text, t)
        let box = PagerBox()
        let s = session
        let made = ReaderPager(text: attributed, place: place) { offset in
            s.moved(to: ArcadeLocator(offset: offset), fraction: box.pager?.fraction ?? 0, atEnd: box.pager?.isLastPage ?? false)
        }
        box.pager = made
        s.findHandler = { q, forward in Self.find(q, forward: forward, in: made) }
        s.resize = { _ in build(at: box.pager?.place ?? place) }
        pager = made
    }

    @MainActor static func find(_ q: String, forward: Bool, in pager: ReaderPager) -> Bool {
        let ns = pager.text.string as NSString
        var opts: NSString.CompareOptions = [.caseInsensitive, .diacriticInsensitive]
        if !forward { opts.insert(.backwards) }
        let from = min(pager.place + (forward ? 1 : 0), ns.length)
        var r = forward ? ns.range(of: q, options: opts, range: NSRange(location: from, length: ns.length - from))
                        : ns.range(of: q, options: opts, range: NSRange(location: 0, length: from))
        if r.location == NSNotFound { r = ns.range(of: q, options: opts) }   // round to the other end
        guard r.location != NSNotFound else { return false }
        pager.go(to: r.location)
        return true
    }

    @MainActor private final class PagerBox { weak var pager: ReaderPager? }
}

// MARK: — PDF: PDFKit's view, one page at a time

@MainActor final class ArcadePDFCoordinator: NSObject {
    let session: ArcadeReaderSession
    weak var view: PDFView?

    init(session: ArcadeReaderSession) { self.session = session }

    func attach(_ v: PDFView) {
        view = v
        guard let doc = PDFDocument(url: URL(fileURLWithPath: session.opened.path)), !doc.isLocked else {
            session.failure = "This PDF could not be opened. It may be damaged, or locked by its publisher."
            return
        }
        v.document = doc
        v.displayMode = .singlePage
        v.displaysPageBreaks = false
        v.autoScales = true
        #if !os(macOS)
        v.usePageViewController(true)
        #endif
        if let n = session.start?.page, let page = doc.page(at: min(max(n, 0), doc.pageCount - 1)) { v.go(to: page) }
        NotificationCenter.default.addObserver(forName: .PDFViewPageChanged, object: v, queue: .main) { [weak self] _ in
            MainActor.assumeIsolated { self?.report() }
        }
        session.findHandler = { [weak self] q, forward in self?.find(q, forward: forward) ?? false }
        session.resize = { [weak self] s in self?.zoom(s) }
        if session.scale != 1 { zoom(session.scale) }
        report()
    }

    func report() {
        guard let v = view, let d = v.document, let p = v.currentPage, d.pageCount > 0 else { return }
        let i = d.index(for: p), n = d.pageCount
        session.pageLabel = "Page \(i + 1) of \(n)"
        session.moved(to: ArcadeLocator(page: i), fraction: n > 1 ? Double(i) / Double(n - 1) : 1, atEnd: i == n - 1)
    }

    func find(_ q: String, forward: Bool) -> Bool {
        guard let v = view, let d = v.document else { return false }
        var opts: NSString.CompareOptions = [.caseInsensitive, .diacriticInsensitive]
        if !forward { opts.insert(.backwards) }
        guard let sel = d.findString(q, fromSelection: v.currentSelection, withOptions: opts)
                ?? d.findString(q, fromSelection: nil, withOptions: opts) else { return false }
        v.setCurrentSelection(sel, animate: true)
        v.go(to: sel)
        report()
        return true
    }

    /// Q9: magnification over the page fitted to the window.
    func zoom(_ s: Double) {
        guard let v = view else { return }
        if s == 1 { v.autoScales = true; return }
        let fit = v.scaleFactorForSizeToFit
        v.autoScales = false
        v.scaleFactor = fit * s
    }
}

#if os(macOS)
private struct ArcadePDFHost: NSViewRepresentable {
    let session: ArcadeReaderSession
    func makeCoordinator() -> ArcadePDFCoordinator { ArcadePDFCoordinator(session: session) }
    func makeNSView(context: Context) -> PDFView {
        let v = PDFView()
        context.coordinator.attach(v)
        return v
    }
    func updateNSView(_ nsView: PDFView, context: Context) {}
}

/// Q11: one Reading window per work, reused when it is read again; Reference windows beside it, one per Open for Reference.
@MainActor enum ArcadeReaderWindows {
    private static var open: [(window: NSWindow, session: ArcadeReaderSession)] = []

    /// The work's Reading window brought forward, if one is open.
    static func focus(_ collectedID: String) -> Bool {
        guard let w = open.first(where: { $0.session.work.collectedID == collectedID && $0.session.mode == .reading })?.window else { return false }
        w.makeKeyAndOrderFront(nil)
        return true
    }

    static func show(_ s: ArcadeReaderSession) {
        if s.mode == .reading {   // a Restart: the old Reading window gives way, so two never write one place
            for o in open where o.session.work.collectedID == s.work.collectedID && o.session.mode == .reading { o.window.close() }
        }
        let host = NSHostingController(rootView: ArcadeReaderView(session: s))
        host.sceneBridgingOptions = [.toolbars, .title]
        let w = NSWindow(contentViewController: host)
        w.styleMask = [.titled, .closable, .miniaturizable, .resizable]
        w.isReleasedWhenClosed = false
        w.setContentSize(NSSize(width: 760, height: 860))
        if !w.setFrameAutosaveName("Inkwyn.ArcadeReader"), let last = open.last?.window {   // a second window steps down from the last
            w.setFrameTopLeftPoint(w.cascadeTopLeft(from: NSPoint(x: last.frame.minX, y: last.frame.maxY)))
        } else if open.isEmpty {
            w.center()
        }
        open.append((w, s))
        NotificationCenter.default.addObserver(forName: NSWindow.willCloseNotification, object: w, queue: .main) { _ in
            MainActor.assumeIsolated {
                s.flush()
                open.removeAll { $0.window === w }
            }
        }
        w.makeKeyAndOrderFront(nil)
    }
}
#else
private struct ArcadePDFHost: UIViewRepresentable {
    let session: ArcadeReaderSession
    func makeCoordinator() -> ArcadePDFCoordinator { ArcadePDFCoordinator(session: session) }
    func makeUIView(context: Context) -> PDFView {
        let v = PDFView()
        context.coordinator.attach(v)
        return v
    }
    func updateUIView(_ uiView: PDFView, context: Context) {}
}
#endif

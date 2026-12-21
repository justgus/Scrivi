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
    // SP-272: marks — see ArcadeMarks.swift.
    private(set) var marks: [ArcadeMark] = []
    /// Q9: the marks a click or tap opened, and where (host coordinates).
    var inspected: ArcadeMarkInspection?
    /// Q12: the Marks list (⇧⌘M).
    var listing = false
    /// SP-291 (I-0423): a note shown over the page; the way back from a link followed (its button's words, nil: none).
    var note: ArcadeNoteShown?
    var backLabel: String?
    @ObservationIgnored var backHandler: (() -> Void)?
    @ObservationIgnored var goToNote: ((ArcadeNoteShown) -> Void)?
    /// A mark that could not be saved, shown briefly.
    var failureNotice: String? {
        didSet {
            guard failureNotice != nil else { return }
            Task { [weak self] in try? await Task.sleep(for: .seconds(3)); self?.failureNotice = nil }
        }
    }
    /// Q10: the Reader's own undo stack.
    @ObservationIgnored let undo = UndoManager()
    /// The host's side: the selection as a mark's target (nil when nothing is selected), the place a bookmark keeps, going to a
    /// mark, and redrawing them.
    @ObservationIgnored var selectionHandler: (() async -> ArcadeMarkTarget?)?
    @ObservationIgnored var bookmarkHandler: (() async -> ArcadeLocator?)?
    @ObservationIgnored var goHandler: ((ArcadeMark) -> Void)?
    @ObservationIgnored var marksChanged: (() -> Void)?
    @ObservationIgnored var cursor: String?
    @ObservationIgnored private var marksObserver: NSObjectProtocol?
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

    init(work: CollectedWork, opened: ArcadeOpened, mode: ArcadeReaderMode, model: ArcadeModel?, at: ArcadeLocator? = nil) {
        self.work = work
        self.opened = opened
        self.mode = mode
        self.model = model
        start = at ?? (opened.reading.isUnread ? nil : opened.reading.position)
        fraction = opened.reading.fraction ?? 0
        let saved = UserDefaults.standard.object(forKey: Self.stepKey(opened.kind)) as? Int
        step = min(max(saved ?? (opened.kind == "pdf" ? 1 : 2), 0), 4)
        reloadMarks()
        let id = work.collectedID
        marksObserver = NotificationCenter.default.addObserver(forName: .arcadeMarksChanged, object: nil, queue: .main) { [weak self] n in
            guard n.object as? String == id else { return }
            MainActor.assumeIsolated { self?.reloadMarks() }
        }
    }

    func reloadMarks() {
        marks = model?.marks(work.collectedID) ?? []
        if let i = inspected { inspected?.markIDs = i.markIDs.filter { id in marks.contains { $0.markID == id } } }
        if inspected?.markIDs.isEmpty == true { inspected = nil }
        marksChanged?()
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
        .onAppear { ArcadeReaderFocus.shared.session = session }
        .onDisappear { if ArcadeReaderFocus.shared.session === session { ArcadeReaderFocus.shared.session = nil } }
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
        .overlay(alignment: .topLeading) {   // SP-272 Q9: the popover, pointing at the marked passage
            let r = session.inspected?.rect ?? .zero
            Color.clear
                .allowsHitTesting(false)
                .frame(width: max(r.width, 1), height: max(r.height, 1))
                // I-0402: attached BEFORE the padding — after it, the popover pointed at the middle of the padded area
                .popover(item: $session.inspected) { ArcadeMarkPopover(session: session, markIDs: $0.markIDs) }
                .padding(.leading, max(r.minX, 0)).padding(.top, max(r.minY, 0))
        }
        .overlay(alignment: .topLeading) {   // SP-291 (I-0423): a note, pointing at its link
            let r = session.note?.rect ?? .zero
            Color.clear
                .allowsHitTesting(false)
                .frame(width: max(r.width, 1), height: max(r.height, 1))
                .popover(item: $session.note) { ArcadeNotePopover(session: session, note: $0) }
                .padding(.leading, max(r.minX, 0)).padding(.top, max(r.minY, 0))
        }
        .overlay(alignment: .trailing) {   // SP-272 Q11
            if !session.marks.isEmpty { ArcadeSideTabs(session: session) }
        }
        .overlay(alignment: .top) {
            if let notice = session.notFound ? "Not found" : session.failureNotice {
                Text(notice).padding(.horizontal, 14).padding(.vertical, 6).background(.regularMaterial, in: Capsule()).padding(.top, 8)
            }
        }
        .searchable(text: $session.query, isPresented: $session.finding, prompt: "Find in this work")
        .onSubmit(of: .search) { Task { await session.find(forward: true) } }
        .background {   // ⌘F, ⌘G, ⇧⌘G (Q9)
            Group {
                Button("Find…") { session.finding = true }.keyboardShortcut("f", modifiers: .command)
                Button("Find Next") { Task { await session.find(forward: true) } }.keyboardShortcut("g", modifiers: .command)
                Button("Find Previous") { Task { await session.find(forward: false) } }.keyboardShortcut("g", modifiers: [.command, .shift])
                #if !os(macOS)   // SP-272 Q14 — the Mac's are in its Marks menu (ArcadeMarksCommands)
                Button("Add Bookmark") { Task { await session.addBookmark() } }.keyboardShortcut("d", modifiers: .command)
                Button("Highlight") { Task { await session.markSelection(.highlight) } }.keyboardShortcut("h", modifiers: [.command, .shift])
                Button("Add Note") { Task { await session.markSelection(.annotation, open: true) } }.keyboardShortcut("n", modifiers: [.command, .option])
                Button("Next Mark") { session.stepMark(1) }.keyboardShortcut(.downArrow, modifiers: [.command, .option])
                Button("Previous Mark") { session.stepMark(-1) }.keyboardShortcut(.upArrow, modifiers: [.command, .option])
                Button("Marks") { session.listing.toggle() }.keyboardShortcut("m", modifiers: [.command, .shift])
                // the Mac's Edit menu reaches the window's undo manager (ArcadeReaderWindows)
                Button("Undo") { session.undo.undo() }.keyboardShortcut("z", modifiers: .command)
                Button("Redo") { session.undo.redo() }.keyboardShortcut("z", modifiers: [.command, .shift])
                #endif
            }
            .opacity(0).frame(width: 0, height: 0).accessibilityHidden(true)
        }
        .onDisappear { session.flush() }
        .accessibilityAction(named: "Add Bookmark") { Task { await session.addBookmark() } }
        .accessibilityAction(named: "Next Mark") { session.stepMark(1) }
        .accessibilityAction(named: "Previous Mark") { session.stepMark(-1) }
        .accessibilityAction(named: "Marks") { session.listing = true }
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
            Menu {   // SP-272 Q8, Q12
                Button("Add Bookmark", systemImage: "bookmark") { Task { await session.addBookmark() } }
                Button("Highlight Selection", systemImage: "highlighter") { Task { await session.markSelection(.highlight) } }
                Button("Add Note to Selection…", systemImage: "note.text") { Task { await session.markSelection(.annotation, open: true) } }
                Divider()
                Button("Next Mark", systemImage: "chevron.down") { session.stepMark(1) }.disabled(session.marks.isEmpty)
                Button("Previous Mark", systemImage: "chevron.up") { session.stepMark(-1) }.disabled(session.marks.isEmpty)
                Button("Show Marks", systemImage: "list.bullet") { session.listing = true }
                #if !os(macOS)
                Divider()
                Button("Undo", systemImage: "arrow.uturn.backward") { session.undo.undo() }.disabled(!session.undo.canUndo)
                Button("Redo", systemImage: "arrow.uturn.forward") { session.undo.redo() }.disabled(!session.undo.canRedo)
                #endif
            } label: { Label("Marks", systemImage: "bookmark.square") }
            .popover(isPresented: $session.listing) { ArcadeMarksList(session: session) }
            if let back = session.backLabel {   // SP-291 (I-0423)
                Button { session.backHandler?() } label: { Label(back, systemImage: "arrow.uturn.backward") }
                    .labelStyle(.titleAndIcon)
                    .keyboardShortcut("[", modifiers: .command)
                    .help("Return to the page the link left")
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

struct ArcadeTextHost: View {   // internal: the Palimpsest shares its Find (SP-299)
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
        // SP-272: marks are ranges of the laid-out text (Q4); a page shows its marks, a selection offers them (Q6–Q9).
        let length = max(attributed.length, 1)
        let target: () -> ArcadeMarkTarget? = {
            guard let p = box.pager, let sel = p.selection, sel.length > 0 else { return nil }
            return ArcadeMarkTarget(locator: ArcadeLocator(offset: sel.location, length: sel.length),
                                    fraction: Double(sel.location) / Double(length), excerpt: p.selectedText,
                                    rect: p.box(for: sel, inset: PagedReaderHost.inset))
        }
        s.selectionHandler = { target() }
        s.bookmarkHandler = { box.pager.map { ArcadeLocator(offset: $0.place) } }
        s.goHandler = { m in
            guard let o = m.locator.offset else { return }
            if let n = m.locator.length, n > 0 { box.pager?.show(NSRange(location: o, length: n)) } else { box.pager?.go(to: o) }
        }
        s.marksChanged = { box.pager?.highlights = Self.highlights(s.marks, length: attributed.length) }
        made.selectionCommands = { target().map(s.selectionCommands) ?? [] }
        made.marksHit = { ids, rect in s.inspected = ArcadeMarkInspection(markIDs: ids, rect: rect) }
        made.highlights = Self.highlights(s.marks, length: attributed.length)
        pager = made
    }

    @MainActor static func highlights(_ marks: [ArcadeMark], length: Int) -> [ReaderHighlight] {
        marks.compactMap { m in
            guard m.kind != .bookmark, let o = m.locator.offset, let n = m.locator.length, o < length else { return nil }
            return ReaderHighlight(id: m.markID, range: NSRange(location: o, length: min(n, length - o)),
                                   color: m.kind.platformColor.withAlphaComponent(0.3), underlined: m.hasNote, spoken: m.spoken)
        }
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
        pager.show(r)   // SP-272 Q6: the match shown selected
        return true
    }

    @MainActor private final class PagerBox { weak var pager: ReaderPager? }
}

// MARK: — PDF: PDFKit's view, one page at a time

/// SP-272: PDFKit's view, with the selection's mark commands in its menu and a click or tap on a mark opening it.
final class ArcadePDFView: PDFView {
    var commands: (() -> [(title: String, run: () -> Void)])?
    /// A click or tap at a point (view coordinates): true when it opened a mark.
    var hit: ((CGPoint) -> Bool)?
    /// Laid out at a size: a zoom saved before there was one (its fit is 0 until then) can be applied.
    var laidOut: (() -> Void)?

    #if os(macOS)
    override func layout() { super.layout(); laidOut?() }

    override func menu(for event: NSEvent) -> NSMenu? {
        let m = super.menu(for: event) ?? NSMenu()
        let more = commands?() ?? []
        if !more.isEmpty {
            m.insertItem(.separator(), at: 0)
            for c in more.reversed() { m.insertItem(ReaderMenuItem(c.title, c.run), at: 0) }
        }
        return m
    }

    override func mouseUp(with e: NSEvent) {
        super.mouseUp(with: e)
        guard e.clickCount == 1, (currentSelection?.string ?? "").isEmpty else { return }
        _ = hit?(convert(e.locationInWindow, from: nil))
    }
    #else
    override init(frame: CGRect) {
        super.init(frame: frame)
        let tap = UITapGestureRecognizer(target: self, action: #selector(tapped(_:)))
        tap.cancelsTouchesInView = false
        tap.delegate = self
        addGestureRecognizer(tap)
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) is not used") }

    override func layoutSubviews() { super.layoutSubviews(); laidOut?() }

    @objc private func tapped(_ t: UITapGestureRecognizer) { _ = hit?(t.location(in: self)) }

    override func buildMenu(with builder: any UIMenuBuilder) {
        super.buildMenu(with: builder)
        let more = (commands?() ?? []).map { c in UIAction(title: c.title) { _ in c.run() } }
        if !more.isEmpty { builder.insertChild(UIMenu(options: .displayInline, children: more), atEndOfMenu: .root) }
    }
    #endif
}

#if !os(macOS)
extension ArcadePDFView {   // PDFView is already its recognizers' delegate
    override func gestureRecognizer(_ g: UIGestureRecognizer, shouldRecognizeSimultaneouslyWith other: UIGestureRecognizer) -> Bool { true }
}
#endif

@MainActor final class ArcadePDFCoordinator: NSObject {
    let session: ArcadeReaderSession
    weak var view: ArcadePDFView?
    /// SP-272 Q7: the marks drawn — in memory only, never written into the PDF.
    private var drawn: [PDFAnnotation] = []
    /// The zoom asked for before the view had a size (live pass, SP-272: a reopened zoomed PDF came up at the smallest).
    private var pendingZoom: Double?

    init(session: ArcadeReaderSession) { self.session = session }

    func attach(_ v: ArcadePDFView) {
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
        v.laidOut = { [weak self] in
            guard let self, let s = pendingZoom else { return }
            pendingZoom = nil
            zoom(s)
        }
        if session.scale != 1 { zoom(session.scale) }
        // SP-272
        session.selectionHandler = { [weak self] in self?.target() }
        session.goHandler = { [weak self] m in self?.go(to: m) }
        session.marksChanged = { [weak self] in self?.drawMarks() }
        v.commands = { [weak self] in
            guard let self, let t = target() else { return [] }
            return session.selectionCommands(t)
        }
        v.hit = { [weak self] p in self?.hit(p) ?? false }
        drawMarks()
        report()
    }

    // MARK: SP-272 — marks: a page and the selection's line boxes in page space (Q4)

    /// Page space to the host's top-left coordinates.
    private func viewRect(_ r: CGRect, on page: PDFPage) -> CGRect {
        guard let v = view else { return .zero }
        let c = v.convert(r, from: page)
        #if os(macOS)
        return v.isFlipped ? c : CGRect(x: c.minX, y: v.bounds.height - c.maxY, width: c.width, height: c.height)
        #else
        return c
        #endif
    }

    func target() -> ArcadeMarkTarget? {
        guard let v = view, let d = v.document, let sel = v.currentSelection, let text = sel.string,
              !text.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty, let page = sel.pages.first else { return nil }
        // shortcut: a selection across pages marks its first page's part only; split it per page if writers ask
        let lines = sel.selectionsByLine().filter { $0.pages.first == page }
        let quads = lines.map { $0.bounds(for: page) }.filter { !$0.isEmpty }
        guard !quads.isEmpty else { return nil }
        let i = d.index(for: page), n = d.pageCount
        let excerpt = lines.compactMap(\.string).joined(separator: " ")
        return ArcadeMarkTarget(locator: ArcadeLocator(page: i, quads: quads.map { [$0.minX, $0.minY, $0.width, $0.height] }),
                                fraction: n > 1 ? Double(i) / Double(n - 1) : 0, excerpt: excerpt.isEmpty ? text : excerpt,
                                rect: viewRect(quads[0], on: page))   // the first line: a popover points at it
    }

    private func drawMarks() {
        for a in drawn { a.page?.removeAnnotation(a) }
        drawn = []
        guard let d = view?.document else { return }
        for m in session.marks where m.kind != .bookmark {
            guard let i = m.locator.page, i < d.pageCount, let page = d.page(at: i) else { continue }
            for q in m.locator.quads ?? [] where q.count == 4 {
                let r = CGRect(x: q[0], y: q[1], width: q[2], height: q[3])
                let a = PDFAnnotation(bounds: r, forType: .highlight, withProperties: nil)
                a.color = m.kind.platformColor.withAlphaComponent(0.35)
                a.userName = m.markID
                a.shouldPrint = false
                page.addAnnotation(a)
                drawn.append(a)
                if m.hasNote {   // Q7: a mark with a note is underlined
                    let u = PDFAnnotation(bounds: r, forType: .underline, withProperties: nil)
                    u.color = m.kind.platformColor
                    u.userName = m.markID
                    page.addAnnotation(u)
                    drawn.append(u)
                }
            }
        }
    }

    private func hit(_ p: CGPoint) -> Bool {
        guard let v = view, let page = v.page(for: p, nearest: false) else { return false }
        let at = v.convert(p, to: page)
        let hits = drawn.filter { $0.page === page && $0.bounds.contains(at) }
        var ids: [String] = []
        for a in hits { if let id = a.userName, !ids.contains(id) { ids.append(id) } }
        guard !ids.isEmpty else { return false }
        #if os(macOS)   // I-0402: the popover points where the click or tap was, in the host's top-left coordinates
        let top = v.isFlipped ? p : CGPoint(x: p.x, y: v.bounds.height - p.y)
        #else
        let top = p
        #endif
        session.inspected = ArcadeMarkInspection(markIDs: ids, rect: CGRect(x: top.x, y: top.y, width: 1, height: 1))
        return true
    }

    private func go(to m: ArcadeMark) {
        guard let v = view, let d = v.document, let i = m.locator.page, i < d.pageCount, let page = d.page(at: i) else { return }
        if let q = m.locator.quads?.first, q.count == 4 {
            v.go(to: CGRect(x: q[0], y: q[1], width: q[2], height: q[3]), on: page)
        } else {
            v.go(to: page)
        }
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
        pendingZoom = nil
        if s == 1 { v.autoScales = true; return }
        let fit = v.scaleFactorForSizeToFit
        guard !v.bounds.isEmpty, fit > 0 else { pendingZoom = s; return }
        v.autoScales = false
        v.scaleFactor = fit * s
    }
}

#if os(macOS)
private struct ArcadePDFHost: NSViewRepresentable {
    let session: ArcadeReaderSession
    func makeCoordinator() -> ArcadePDFCoordinator { ArcadePDFCoordinator(session: session) }
    func makeNSView(context: Context) -> ArcadePDFView {
        let v = ArcadePDFView()
        context.coordinator.attach(v)
        return v
    }
    func updateNSView(_ nsView: ArcadePDFView, context: Context) {}
}

/// Q11: one Reading window per work, reused when it is read again; Reference windows beside it, one per Open for Reference.
@MainActor enum ArcadeReaderWindows {
    private static var open: [(window: NSWindow, session: ArcadeReaderSession)] = []
    private static var undos: [ObjectIdentifier: ReaderUndo] = [:]

    /// SP-272 Q10: Edit ▸ Undo in a Reader window is the Reader's own stack.
    private final class ReaderUndo: NSObject, NSWindowDelegate {
        let manager: UndoManager
        init(_ m: UndoManager) { manager = m }
        func windowWillReturnUndoManager(_ window: NSWindow) -> UndoManager? { manager }
    }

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
        let undo = ReaderUndo(s.undo)
        w.delegate = undo
        undos[ObjectIdentifier(w)] = undo
        open.append((w, s))
        NotificationCenter.default.addObserver(forName: NSWindow.didBecomeKeyNotification, object: w, queue: .main) { _ in
            MainActor.assumeIsolated { ArcadeReaderFocus.shared.session = s }
        }
        NotificationCenter.default.addObserver(forName: NSWindow.didResignKeyNotification, object: w, queue: .main) { _ in
            MainActor.assumeIsolated { if ArcadeReaderFocus.shared.session === s { ArcadeReaderFocus.shared.session = nil } }
        }
        NotificationCenter.default.addObserver(forName: NSWindow.willCloseNotification, object: w, queue: .main) { _ in
            MainActor.assumeIsolated {
                s.flush()
                open.removeAll { $0.window === w }
                undos[ObjectIdentifier(w)] = nil
            }
        }
        w.makeKeyAndOrderFront(nil)
    }
}
#else
private struct ArcadePDFHost: UIViewRepresentable {
    let session: ArcadeReaderSession
    func makeCoordinator() -> ArcadePDFCoordinator { ArcadePDFCoordinator(session: session) }
    func makeUIView(context: Context) -> ArcadePDFView {
        let v = ArcadePDFView()
        context.coordinator.attach(v)
        return v
    }
    func updateUIView(_ uiView: ArcadePDFView, context: Context) {}
}
#endif

// MARK: — SP-291 (I-0423): a note in a popup

struct ArcadeNoteShown: Identifiable {
    let id = UUID()
    let text: String
    let rect: CGRect   // below its link, in the host's top-left coordinates
    let href: String
    let fragment: String
}

struct ArcadeNotePopover: View {
    let session: ArcadeReaderSession
    let note: ArcadeNoteShown

    var body: some View {
        VStack(alignment: .trailing, spacing: 10) {
            // One layout, its height measured once: a size the popover's own layout chose (ViewThatFits) flipped with each pass
            // until AppKit ended the app (I-0423, live pass).
            ScrollView {
                Text(note.text).textSelection(.enabled).fixedSize(horizontal: false, vertical: true)
                    .frame(maxWidth: .infinity, alignment: .leading)
            }
            .frame(width: Self.width, height: Self.height(of: note.text))
            Button("Go to Note") { session.note = nil; session.goToNote?(note) }
        }
        .padding(14)
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Note")
    }

    private static let width: CGFloat = 420

    /// The text's height at the popover's width in the body font, at most 320 (then it scrolls).
    static func height(of text: String) -> CGFloat {
        #if os(macOS)
        let font = NSFont.preferredFont(forTextStyle: .body)
        #else
        let font = UIFont.preferredFont(forTextStyle: .body)
        #endif
        let r = NSAttributedString(string: text, attributes: [.font: font])
            .boundingRect(with: CGSize(width: width, height: .greatestFiniteMagnitude), options: [.usesLineFragmentOrigin, .usesFontLeading], context: nil)
        return min(ceil(r.height) + 4, 320)
    }
}


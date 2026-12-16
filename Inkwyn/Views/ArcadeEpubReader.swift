import SwiftUI
import WebKit
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// EP-064 S5 (SP-271, T-0818): the EPUB Reader. Rulings: docs/Sprints/Sprint-SP-271.md.
//   Q7 — the book's own scripts never run (`allowsContentJavaScript = false`); only the Reader's, in its own content world.
//        Nothing loads from the network: a content rule blocks every URL that is not the book's (file, data, blob), and the
//        Reader refuses to show the book if that rule cannot be made. Reading access is the book's unpacked folder only.
//   Q8 — reflowable: one chapter at a time, paginated with CSS columns (a page is one viewport; two columns when wider than tall), the book's CSS kept; fixed layout:
//        one page at its own size, scaled to fit, never reflowed (C-03).
//   Q3 — the place is {href, progression (page ÷ pages)}; the whole-book fraction weighs each chapter by its size.

@MainActor final class ArcadeEpubController: NSObject, WKNavigationDelegate {
    let session: ArcadeReaderSession
    let book: ArcadeOpened.Epub
    let root: URL
    let web: ArcadeEpubWebView
    var dark: Bool
    private(set) var chapter = 0
    private(set) var page = 0
    private(set) var pages = 1
    private(set) var busy = false
    private var loaded: CheckedContinuation<Bool, Never>?
    private var lastFind: (query: String, chapter: Int, index: Int)?
    private var resizing: Task<Void, Never>?
    /// SP-272: the selection as the script last told it (so a menu has it at once).
    private(set) var selection: ArcadeMarkTarget?
    /// SP-291 (I-0423): the pages links left, for Back — the last first.
    private var left: [(chapter: Int, progression: Double, label: String)] = []
    /// SP-291 (I-0422): each chapter's pages at the size and text size counted for, in a hidden view; nil: not yet.
    private(set) var counts: [Int?] = []
    private var countedFor: (size: CGSize, scale: Double)?
    private var counting: Task<Void, Never>?
    private var counter: WKWebView?
    private let counterLoads = CounterLoads()

    /// Q7: every load that is not the book's own is blocked.
    nonisolated static let noNetwork = #"""
    [{"trigger":{"url-filter":".*"},"action":{"type":"block"}},
     {"trigger":{"url-filter":"^file:"},"action":{"type":"ignore-previous-rules"}},
     {"trigger":{"url-filter":"^data:"},"action":{"type":"ignore-previous-rules"}},
     {"trigger":{"url-filter":"^blob:"},"action":{"type":"ignore-previous-rules"}}]
    """#

    init(session: ArcadeReaderSession, book: ArcadeOpened.Epub, dark: Bool) {
        self.session = session
        self.book = book
        self.dark = dark
        root = URL(fileURLWithPath: book.root, isDirectory: true).standardizedFileURL
        let config = WKWebViewConfiguration()
        config.defaultWebpagePreferences.allowsContentJavaScript = false
        config.websiteDataStore = .nonPersistent()
        config.userContentController.addUserScript(WKUserScript(source: Self.script, injectionTime: .atDocumentEnd,
                                                                forMainFrameOnly: true, in: .defaultClient))
        let messages = ReaderMessages()
        config.userContentController.add(messages, contentWorld: .defaultClient, name: "inkwyn")
        web = ArcadeEpubWebView(frame: .zero, configuration: config)
        super.init()
        messages.received = { [weak self] body in self?.selectionChanged(body) }
        web.navigationDelegate = self
        web.turn = { [weak self] by in Task { await self?.turn(by) } }
        web.commands = { [weak self] in
            guard let self, let t = selection else { return [] }
            return session.selectionCommands(t)
        }
        web.hit = { [weak self] p in await self?.hit(p) ?? false }
        #if !os(macOS)
        web.selecting = { [weak self] in self?.selection != nil }
        web.scrollView.isScrollEnabled = false
        web.scrollView.bounces = false
        #endif
    }

    func start() async {
        guard !Self.script.isEmpty, let store = WKContentRuleListStore.default(),
              let rules = try? await store.compileContentRuleList(forIdentifier: "InkwynReaderNoNetwork", encodedContentRuleList: Self.noNetwork)
        else {
            session.failure = "This book cannot be shown safely on this device."
            return
        }
        web.configuration.userContentController.add(rules)
        let counted = WKWebViewConfiguration()   // the same script and the same refusals; never shown
        counted.defaultWebpagePreferences.allowsContentJavaScript = false
        counted.websiteDataStore = .nonPersistent()
        counted.userContentController.addUserScript(WKUserScript(source: Self.script, injectionTime: .atDocumentEnd,
                                                                 forMainFrameOnly: true, in: .defaultClient))
        counted.userContentController.add(rules)
        counter = WKWebView(frame: .zero, configuration: counted)
        counter?.navigationDelegate = counterLoads
        session.backHandler = { [weak self] in Task { await self?.back() } }
        session.goToNote = { [weak self] n in self?.remember(); Task { await self?.follow(n.href, n.fragment) } }
        session.findHandler = { [weak self] q, forward in await self?.find(q, forward: forward) ?? false }
        session.resize = { [weak self] _ in Task { await self?.relayout() } }
        session.selectionHandler = { [weak self] in self?.selection }
        session.bookmarkHandler = { [weak self] in await self?.bookmarkPlace() }
        session.goHandler = { [weak self] m in Task { await self?.go(to: m) } }
        session.marksChanged = { [weak self] in Task { await self?.drawMarks() } }
        let at = session.start.flatMap { s in book.spine.firstIndex { $0.href == s.href } } ?? 0
        await load(at, progression: session.start?.href == nil ? 0 : session.start?.progression ?? 0)
    }

    // MARK: Moving

    /// Opens spine item `i` and shows the page at `progression` (or its last page, or a fragment's).
    @discardableResult
    func load(_ i: Int, progression: Double = 0, last: Bool = false, fragment: String? = nil, cfi: String? = nil) async -> Bool {
        guard book.spine.indices.contains(i) else { return false }
        busy = true
        defer { busy = false }
        chapter = i
        lastFind = nil
        loaded?.resume(returning: false)
        let ok = await withCheckedContinuation { c in
            loaded = c
            web.loadFileURL(root.appendingPathComponent(book.spine[i].href), allowingReadAccessTo: root)
        }
        guard ok else { session.failure = "This chapter could not be shown."; return false }
        session.failure = nil
        selection = nil
        pages = await layout()
        _ = try? await web.callAsyncJavaScript("inkwyn.watch(s)", arguments: ["s": spineStep(i)], in: nil, contentWorld: .defaultClient)
        await drawMarks()
        if last { page = pages - 1 } else if let cfi, let p = await cfiPage(cfi) { page = p }
        else if let fragment { page = await fragmentPage(fragment) } else { page = pageAt(progression) }
        await show(page)
        count()
        return true
    }

    private func pageAt(_ progression: Double) -> Int { min(max(Int((progression * Double(pages)).rounded(.down)), 0), pages - 1) }

    func show(_ p: Int) async {
        page = min(max(p, 0), pages - 1)
        _ = try? await web.callAsyncJavaScript("inkwyn.go(p)", arguments: ["p": page], in: nil, contentWorld: .defaultClient)
        report()
    }

    func turn(_ by: Int) async {
        guard !busy else { return }
        if by > 0 {
            if page < pages - 1 { await show(page + 1) } else if chapter < book.spine.count - 1 { await load(chapter + 1) }
        } else {
            if page > 0 { await show(page - 1) } else if chapter > 0 { await load(chapter - 1, last: true) }
        }
    }

    /// The size, the scheme or the text size changed: the same place, re-paginated.
    func relayout() async {
        guard !busy else { return }
        let progression = Double(page) / Double(pages)
        pages = await layout()
        await show(pageAt(progression))
        count()
    }

    func resized() {
        resizing?.cancel()
        resizing = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(250))
            if !Task.isCancelled { await self?.relayout() }
        }
    }

    /// Q3: the whole-book fraction, each chapter weighed by its size.
    private func fraction(through: Double) -> Double {
        let total = max(book.spine.reduce(0) { $0 + $1.bytes }, 1)
        let before = book.spine[..<chapter].reduce(0) { $0 + $1.bytes }
        return min((Double(before) + through * Double(book.spine[chapter].bytes)) / Double(total), 1)
    }

    private func report() {
        let fraction = fraction(through: Double(page + 1) / Double(pages))
        session.pageLabel = placeLabel()
        session.moved(to: ArcadeLocator(href: book.spine[chapter].href, progression: Double(page) / Double(pages)),
                      fraction: fraction, atEnd: chapter == book.spine.count - 1 && page == pages - 1)
    }

    // MARK: SP-272 — marks (Q4: {href, cfi}; Q7: drawn with CSS highlights, never written)

    /// The package's spine step for chapter `i`, as CFIs conventionally write it (the spine the package's third child).
    private func spineStep(_ i: Int) -> String { "/6/\(2 * (i + 1))" }

    private func selectionChanged(_ body: Any) {
        guard let d = body as? [String: Any], let cfi = d["cfi"] as? String, let text = d["text"] as? String,
              let b = d["box"] as? [NSNumber], b.count == 4 else { selection = nil; return }
        let p = (d["page"] as? NSNumber)?.intValue ?? page
        selection = ArcadeMarkTarget(locator: ArcadeLocator(href: book.spine[chapter].href, cfi: cfi),
                                     fraction: fraction(through: Double(p) / Double(pages)), excerpt: text,
                                     rect: CGRect(x: b[0].doubleValue, y: b[1].doubleValue, width: b[2].doubleValue, height: b[3].doubleValue))
    }

    func drawMarks() async {
        let href = book.spine[chapter].href
        let list: [[String: Any]] = session.marks.compactMap { m in
            guard m.kind != .bookmark, m.locator.href == href, let cfi = m.locator.cfi else { return nil }
            return ["id": m.markID, "kind": m.kind.rawValue, "cfi": cfi, "noted": m.hasNote]
        }
        let css = ArcadeMark.Kind.allCases.filter { $0 != .bookmark }
            .map { "::highlight(inkwyn-\($0.rawValue)){background-color:\($0.css)}" }.joined()
            + "::highlight(inkwyn-noted){text-decoration:underline dotted 1.5px;text-underline-offset:3px}"
        _ = try? await web.callAsyncJavaScript("inkwyn.drawMarks(l, c)", arguments: ["l": list, "c": css], in: nil, contentWorld: .defaultClient)
    }

    private func cfiPage(_ cfi: String) async -> Int? {
        let r = try? await web.callAsyncJavaScript("return inkwyn.pageOfCfi(c)", arguments: ["c": cfi], in: nil, contentWorld: .defaultClient)
        guard let p = (r as? NSNumber)?.intValue, p >= 0 else { return nil }
        return min(p, pages - 1)
    }

    private func bookmarkPlace() async -> ArcadeLocator {
        let r = try? await web.callAsyncJavaScript("return inkwyn.firstVisibleCfi()", arguments: [:], in: nil, contentWorld: .defaultClient)
        return ArcadeLocator(href: book.spine[chapter].href, progression: Double(page) / Double(pages), cfi: r as? String)
    }

    func go(to m: ArcadeMark) async {
        guard let href = m.locator.href, let i = book.spine.firstIndex(where: { $0.href == href }) else { return }
        if i != chapter {
            await load(i, progression: m.locator.progression ?? 0, cfi: m.locator.cfi)
        } else if let cfi = m.locator.cfi, let p = await cfiPage(cfi) {
            await show(p)
        } else if let pr = m.locator.progression {
            await show(pageAt(pr))
        }
    }

    /// Q9: a click or tap on a marked passage (web view coordinates, top-left): true when it opened one.
    func hit(_ p: CGPoint) async -> Bool {
        let r = try? await web.callAsyncJavaScript("return getSelection().isCollapsed ? inkwyn.marksAt(x, y) : null",
                                                   arguments: ["x": p.x, "y": p.y], in: nil, contentWorld: .defaultClient)
        guard let d = r as? [String: Any], let ids = d["ids"] as? [String], !ids.isEmpty else { return false }
        session.inspected = ArcadeMarkInspection(markIDs: ids, rect: CGRect(x: p.x, y: p.y, width: 1, height: 1))   // I-0402: where it was touched
        return true
    }

    // MARK: SP-291 — the whole book's pages (I-0422), notes in a popup and Back (I-0423)

    /// "Page n of m" over the whole book, as other readers number it; until the chapters before this one are counted the
    /// number is not known.
    private func placeLabel() -> String {
        guard book.spine.count > 1 else { return "Page \(page + 1) of \(pages)" }
        var before = 0, total = 0, all = counts.count == book.spine.count
        for i in book.spine.indices {
            guard let n = i == chapter ? pages : (counts.indices.contains(i) ? counts[i] : nil) else {
                if i < chapter { return "Counting pages…" }
                all = false
                continue
            }
            if i < chapter { before += n }
            total += n
        }
        return all ? "Page \(before + page + 1) of \(total)" : "Page \(before + page + 1)"
    }

    /// Every chapter laid out at this size and text size in the hidden view, in the background — again when either changes.
    private func count() {
        let size = web.bounds.size, scale = session.scale
        guard size.width > 0, size.height > 0, countedFor?.size != size || countedFor?.scale != scale else { return }
        countedFor = (size, scale)
        counting?.cancel()
        counts = Array(repeating: book.isFixed ? 1 : nil, count: book.spine.count)   // a fixed layout: a page a chapter
        report()
        guard !book.isFixed, book.spine.count > 1, let counter else { return }
        counter.frame = CGRect(origin: .zero, size: size)
        let chapters = book.spine.count
        counting = Task { [weak self] in
            for i in 0..<chapters {   // a closed Reader is not kept alive by its count
                guard let n = await self?.countChapter(i, scale: scale, in: counter), let self, !Task.isCancelled else { return }
                counts[i] = n
                if (i == chapter - 1 || i == chapters - 1) && !busy { report() }   // a load under way reports its own
            }
        }
    }

    private func countChapter(_ i: Int, scale: Double, in counter: WKWebView) async -> Int {
        let ok = await withCheckedContinuation { c in
            counterLoads.done?.resume(returning: false)
            counterLoads.done = c
            counter.loadFileURL(root.appendingPathComponent(book.spine[i].href), allowingReadAccessTo: root)
        }
        guard ok else { return 1 }
        let r = try? await counter.callAsyncJavaScript("return inkwyn.layout(s, false, false)", arguments: ["s": scale], in: nil, contentWorld: .defaultClient)
        return max((r as? NSNumber)?.intValue ?? 1, 1)
    }

    /// The page shown, for Back.
    private func remember() {
        let label = session.pageLabel
        let number = label.hasPrefix("Page ") ? String(label.dropFirst(5).prefix { $0.isNumber }) : ""
        left.append((chapter, Double(page) / Double(pages), number.isEmpty ? "Back" : "Back to Page \(number)"))
        session.backLabel = left.last?.label
    }

    func back() async {
        guard !busy, let to = left.popLast() else { return }
        session.backLabel = left.last?.label
        if to.chapter == chapter { await show(pageAt(to.progression)) } else { await load(to.chapter, progression: to.progression) }
    }

    /// A link inside the book: its chapter, at its target.
    func follow(_ href: String, _ fragment: String) async {
        guard let i = book.spine.firstIndex(where: { $0.href == href }) else { return }
        if i == chapter, !fragment.isEmpty { await show(await fragmentPage(fragment)) }
        else { await load(i, fragment: fragment.isEmpty ? nil : fragment) }
    }

    /// The note's link with `?inkwyn-note=<x>,<y>`: its text, from the core, in a popover below the link; a note the core
    /// cannot read is followed instead (Back returns).
    private func showNote(_ request: URL) async {
        guard var c = URLComponents(url: request, resolvingAgainstBaseURL: false) else { return }
        let item = { (name: String) in c.queryItems?.first { $0.name == name }?.value ?? "" }
        let xy = item("inkwyn-note").split(separator: ",").compactMap { Double($0) }
        c.query = nil
        guard xy.count == 2, let link = c.url else { return }
        let path = link.standardizedFileURL.path
        guard path.hasPrefix(root.path + "/") else { return }
        let href = String(path.dropFirst(root.path.count + 1)), fragment = link.fragment ?? ""
        guard book.spine.contains(where: { $0.href == href }) else { return }
        guard let text = (session.model?.engine ?? ScriviEngine()).arcadeEpubNote(root: root.path, href: href, id: fragment) else {
            remember()
            await follow(href, fragment)
            return
        }
        session.note = ArcadeNoteShown(text: text, rect: CGRect(x: xy[0], y: xy[1], width: 1, height: 1), href: href, fragment: fragment)
    }

    // MARK: The Reader's script (its own content world; the DOM is shared with the page)

    private func layout() async -> Int {
        let r = try? await web.callAsyncJavaScript("return inkwyn.layout(s, d, f)", arguments: ["s": session.scale, "d": dark, "f": book.isFixed],
                                                   in: nil, contentWorld: .defaultClient)
        return max((r as? NSNumber)?.intValue ?? 1, 1)
    }

    private func fragmentPage(_ id: String) async -> Int {
        let r = try? await web.callAsyncJavaScript("return inkwyn.fragmentPage(id)", arguments: ["id": id], in: nil, contentWorld: .defaultClient)
        return min(max((r as? NSNumber)?.intValue ?? 0, 0), pages - 1)
    }

    // MARK: Find… (Q9): this chapter from the page shown, then the others in order, round to here

    func find(_ q: String, forward: Bool) async -> Bool {
        guard !busy else { return false }
        let here = await matchPages(q)
        var index: Int?
        if let l = lastFind, l.query == q, l.chapter == chapter { index = l.index + (forward ? 1 : -1) }
        else { index = forward ? here.firstIndex { $0 >= page } : here.lastIndex { $0 <= page } }
        if let i = index, here.indices.contains(i) { return await select(q, i) }
        let n = book.spine.count
        for step in 1...n {
            let i = ((chapter + (forward ? step : -step)) % n + n) % n
            guard await chapterContains(i, q), await load(i) else { continue }
            let found = await matchPages(q)
            if !found.isEmpty { return await select(q, forward ? 0 : found.count - 1) }
        }
        return false
    }

    private func matchPages(_ q: String) async -> [Int] {
        let r = try? await web.callAsyncJavaScript("return inkwyn.matchPages(q)", arguments: ["q": q], in: nil, contentWorld: .defaultClient)
        return ((r as? [NSNumber]) ?? []).map(\.intValue)
    }

    private func select(_ q: String, _ i: Int) async -> Bool {
        let r = try? await web.callAsyncJavaScript("return inkwyn.select(q, n)", arguments: ["q": q, "n": i], in: nil, contentWorld: .defaultClient)
        guard let p = (r as? NSNumber)?.intValue, p >= 0 else { return false }
        lastFind = (q, chapter, i)
        await show(p)
        return true
    }

    /// Whether a chapter's text holds `q` — read from the unpacked file, its markup dropped, without loading it.
    private func chapterContains(_ i: Int, _ q: String) async -> Bool {
        let url = root.appendingPathComponent(book.spine[i].href)
        return await Task.detached {
            guard let html = try? String(contentsOf: url, encoding: .utf8) else { return false }   // boundary-ok: the book's own chapter (shown by the Reader anyway), read only to find text (SP-271 Q9)
            let text = html.replacingOccurrences(of: "<[^>]*>", with: " ", options: .regularExpression)
                .replacingOccurrences(of: "&amp;", with: "&").replacingOccurrences(of: "&nbsp;", with: " ")
                .replacingOccurrences(of: "&#160;", with: " ")
            return text.range(of: q, options: [.caseInsensitive, .diacriticInsensitive]) != nil
        }.value
    }

    // MARK: WKNavigationDelegate

    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) {
        loaded?.resume(returning: true)
        loaded = nil
    }

    func webView(_ webView: WKWebView, didFail navigation: WKNavigation!, withError error: Error) {
        loaded?.resume(returning: false)
        loaded = nil
    }

    func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) {
        loaded?.resume(returning: false)
        loaded = nil
    }

    /// Q7: the Reader's own loads, inside the book, are allowed; a link in the book moves within it; a link out opens in the
    /// browser only because the writer clicked it; anything else is cancelled.
    func webView(_ webView: WKWebView, decidePolicyFor action: WKNavigationAction,
                 decisionHandler: @escaping @MainActor (WKNavigationActionPolicy) -> Void) {
        guard let url = action.request.url else { decisionHandler(.cancel); return }
        if url.isFileURL, url.query?.hasPrefix("inkwyn-note=") == true {   // SP-291 (I-0423): the script's request for a note
            decisionHandler(.cancel)
            Task { await showNote(url) }
            return
        }
        if url.isFileURL {
            let path = url.standardizedFileURL.path
            guard path.hasPrefix(root.path + "/") else { decisionHandler(.cancel); return }
            guard action.navigationType == .linkActivated else { decisionHandler(.allow); return }
            decisionHandler(.cancel)
            let href = String(path.dropFirst(root.path.count + 1))
            guard book.spine.contains(where: { $0.href == href }) else { return }
            remember()
            Task { await follow(href, url.fragment ?? "") }
            return
        }
        decisionHandler(.cancel)
        if action.navigationType == .linkActivated, ["http", "https", "mailto"].contains(url.scheme?.lowercased() ?? "") {
            #if os(macOS)
            NSWorkspace.shared.open(url)
            #else
            UIApplication.shared.open(url)
            #endif
        }
    }

    // ⚠️ Runs in the `.defaultClient` world, so the book's own scripts (off) never see it, and it works with them off.
    /// SP-288 Q3 (T-0873): the script is `Resources/Reader/inkwyn-reader.js`, shared with Linux; its one message goes through
    /// `inkwyn.post`, which the Mac points at WebKit's handler.
    nonisolated static let script: String = {
        guard let url = Bundle.main.url(forResource: "inkwyn-reader", withExtension: "js", subdirectory: "Reader"),
              let source = try? String(contentsOf: url, encoding: .utf8)   // boundary-ok: the Reader's script in the app bundle (SP-288 T-0873), not a package
        else { return "" }
        return source + "\nwindow.inkwyn.post = b => window.webkit.messageHandlers.inkwyn.postMessage(b);\n"
    }()
}

/// The script's messages (the selection as it changes). A separate object: the content controller keeps its handler.
private final class ReaderMessages: NSObject, WKScriptMessageHandler {
    var received: ((Any) -> Void)?
    func userContentController(_ c: WKUserContentController, didReceive message: WKScriptMessage) {
        MainActor.assumeIsolated { received?(message.body) }
    }
}

/// The book's view: page turns from the keyboard, a trackpad swipe or wheel (Mac), and a swipe or a tap at either side (iOS).
#if os(macOS)
final class ArcadeEpubWebView: WKWebView {
    var turn: ((Int) -> Void)?
    /// SP-272: the selection's mark commands, and a click on a mark.
    var commands: (() -> [(title: String, run: () -> Void)])?
    var hit: ((CGPoint) async -> Bool)?
    private var swipe = CGPoint.zero

    override func willOpenMenu(_ menu: NSMenu, with event: NSEvent) {
        super.willOpenMenu(menu, with: event)
        let more = commands?() ?? []
        guard !more.isEmpty else { return }
        menu.insertItem(.separator(), at: 0)
        for c in more.reversed() { menu.insertItem(ReaderMenuItem(c.title, c.run), at: 0) }
    }

    override func mouseUp(with e: NSEvent) {
        super.mouseUp(with: e)
        guard e.clickCount == 1 else { return }
        let p = convert(e.locationInWindow, from: nil)
        let top = isFlipped ? p : CGPoint(x: p.x, y: bounds.height - p.y)
        Task { _ = await hit?(top) }
    }
    private var lastWheelTurn = Date.distantPast

    override var acceptsFirstResponder: Bool { true }
    override func viewDidMoveToWindow() { super.viewDidMoveToWindow(); window?.makeFirstResponder(self) }

    override func keyDown(with e: NSEvent) {
        switch e.specialKey {
        case .rightArrow?, .downArrow?, .pageDown?: turn?(1)
        case .leftArrow?, .upArrow?, .pageUp?: turn?(-1)
        default:
            if e.charactersIgnoringModifiers == " " && e.modifierFlags.intersection([.command, .option, .control]).isEmpty {
                turn?(e.modifierFlags.contains(.shift) ? -1 : 1)
            } else {
                super.keyDown(with: e)
            }
        }
    }

    /// As the Hall's reader: content moving left or up is the next page.
    override func scrollWheel(with e: NSEvent) {
        guard e.momentumPhase.isEmpty else { return }
        if e.phase.isEmpty {
            let d = abs(e.scrollingDeltaX) > abs(e.scrollingDeltaY) ? e.scrollingDeltaX : e.scrollingDeltaY
            guard d != 0, Date().timeIntervalSince(lastWheelTurn) > 0.3 else { return }
            lastWheelTurn = Date()
            turn?(d < 0 ? 1 : -1)
            return
        }
        if e.phase.contains(.began) { swipe = .zero }
        swipe.x += e.scrollingDeltaX
        swipe.y += e.scrollingDeltaY
        if e.phase.contains(.ended) {
            let d = abs(swipe.x) > abs(swipe.y) ? swipe.x : swipe.y
            if abs(d) > 30 { turn?(d < 0 ? 1 : -1) }
        }
    }

    override func accessibilityCustomActions() -> [NSAccessibilityCustomAction]? {
        [NSAccessibilityCustomAction(name: "Next Page") { [weak self] in self?.turn?(1); return true },
         NSAccessibilityCustomAction(name: "Previous Page") { [weak self] in self?.turn?(-1); return true }]
    }
}

private struct EpubWebView: NSViewRepresentable {
    let controller: ArcadeEpubController
    func makeNSView(context: Context) -> ArcadeEpubWebView { controller.web }
    func updateNSView(_ nsView: ArcadeEpubWebView, context: Context) {}
}
#else
final class ArcadeEpubWebView: WKWebView, UIGestureRecognizerDelegate {
    var turn: ((Int) -> Void)?
    /// SP-272: the selection's mark commands, and a tap on a mark.
    var commands: (() -> [(title: String, run: () -> Void)])?
    var hit: ((CGPoint) async -> Bool)?
    /// Text is selected: a drag of its handles reads as a swipe, so nothing turns (live pass, SP-272).
    var selecting: (() -> Bool)?

    override func buildMenu(with builder: any UIMenuBuilder) {
        super.buildMenu(with: builder)
        let more = (commands?() ?? []).map { c in UIAction(title: c.title) { _ in c.run() } }
        if !more.isEmpty { builder.insertChild(UIMenu(options: .displayInline, children: more), atEndOfMenu: .root) }
    }

    override init(frame: CGRect, configuration: WKWebViewConfiguration) {
        super.init(frame: frame, configuration: configuration)
        for d in [UISwipeGestureRecognizer.Direction.left, .right] {
            let s = UISwipeGestureRecognizer(target: self, action: #selector(swiped(_:)))
            s.direction = d
            s.delegate = self
            addGestureRecognizer(s)
        }
        let tap = UITapGestureRecognizer(target: self, action: #selector(tapped(_:)))
        tap.cancelsTouchesInView = false
        tap.delegate = self
        addGestureRecognizer(tap)
        accessibilityCustomActions = [
            UIAccessibilityCustomAction(name: "Next Page") { [weak self] _ in self?.turn?(1); return true },
            UIAccessibilityCustomAction(name: "Previous Page") { [weak self] _ in self?.turn?(-1); return true },
        ]
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) is not used") }

    func gestureRecognizer(_ g: UIGestureRecognizer, shouldRecognizeSimultaneouslyWith other: UIGestureRecognizer) -> Bool { true }

    @objc private func swiped(_ s: UISwipeGestureRecognizer) {
        if selecting?() != true { turn?(s.direction == .left ? 1 : -1) }
    }

    @objc private func tapped(_ t: UITapGestureRecognizer) {
        let p = t.location(in: self), w = bounds.width
        if selecting?() == true { return }   // the tap clears the selection (WebKit's own); it turns nothing
        Task {   // Q9: a tap on a marked passage opens it; elsewhere at either side it turns
            if await hit?(p) == true { return }
            if p.x > w * 2 / 3 { turn?(1) } else if p.x < w / 3 { turn?(-1) }
        }
    }

    override var canBecomeFirstResponder: Bool { true }
    override var keyCommands: [UIKeyCommand]? {
        let next = [UIKeyCommand.inputRightArrow, UIKeyCommand.inputDownArrow, UIKeyCommand.inputPageDown, " "]
        let previous = [UIKeyCommand.inputLeftArrow, UIKeyCommand.inputUpArrow, UIKeyCommand.inputPageUp]
        let commands = next.map { UIKeyCommand(input: $0, modifierFlags: [], action: #selector(nextPage)) }
            + previous.map { UIKeyCommand(input: $0, modifierFlags: [], action: #selector(previousPage)) }
        commands.forEach { $0.wantsPriorityOverSystemBehavior = true }
        return commands
    }
    @objc private func nextPage() { turn?(1) }
    @objc private func previousPage() { turn?(-1) }
}

private struct EpubWebView: UIViewRepresentable {
    let controller: ArcadeEpubController
    func makeUIView(context: Context) -> ArcadeEpubWebView { controller.web }
    func updateUIView(_ uiView: ArcadeEpubWebView, context: Context) {}
}
#endif

/// The hidden view's loads, for counting (SP-291, I-0422).
@MainActor final class CounterLoads: NSObject, WKNavigationDelegate {
    var done: CheckedContinuation<Bool, Never>?
    func webView(_ webView: WKWebView, didFinish navigation: WKNavigation!) { done?.resume(returning: true); done = nil }
    func webView(_ webView: WKWebView, didFail navigation: WKNavigation!, withError error: Error) { done?.resume(returning: false); done = nil }
    func webView(_ webView: WKWebView, didFailProvisionalNavigation navigation: WKNavigation!, withError error: Error) {
        done?.resume(returning: false)
        done = nil
    }
}

struct ArcadeEpubHost: View {
    let session: ArcadeReaderSession
    @Environment(\.colorScheme) private var scheme
    @State private var controller: ArcadeEpubController?

    var body: some View {
        Group {
            if let controller { EpubWebView(controller: controller) } else if session.failure == nil { ProgressView() }
        }
        .overlay(alignment: .bottom) {
            Text(session.pageLabel).font(.caption2).foregroundStyle(.secondary).monospacedDigit().padding(.bottom, 6)
                .allowsHitTesting(false)
        }
        .task {
            guard let book = session.opened.epub else { session.failure = "This book could not be read."; return }
            let c = ArcadeEpubController(session: session, book: book, dark: scheme == .dark)
            controller = c
            await c.start()
        }
        .onChange(of: scheme) { _, new in
            controller?.dark = new == .dark
            Task { await controller?.relayout() }
        }
        .onGeometryChange(for: CGSize.self) { $0.size } action: { _ in controller?.resized() }
    }
}

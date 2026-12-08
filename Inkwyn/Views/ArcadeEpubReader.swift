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
    private var busy = false
    private var loaded: CheckedContinuation<Bool, Never>?
    private var lastFind: (query: String, chapter: Int, index: Int)?
    private var resizing: Task<Void, Never>?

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
        web = ArcadeEpubWebView(frame: .zero, configuration: config)
        super.init()
        web.navigationDelegate = self
        web.turn = { [weak self] by in Task { await self?.turn(by) } }
        #if !os(macOS)
        web.scrollView.isScrollEnabled = false
        web.scrollView.bounces = false
        #endif
    }

    func start() async {
        guard let store = WKContentRuleListStore.default(),
              let rules = try? await store.compileContentRuleList(forIdentifier: "InkwynReaderNoNetwork", encodedContentRuleList: Self.noNetwork)
        else {
            session.failure = "This book cannot be shown safely on this device."
            return
        }
        web.configuration.userContentController.add(rules)
        session.findHandler = { [weak self] q, forward in await self?.find(q, forward: forward) ?? false }
        session.resize = { [weak self] _ in Task { await self?.relayout() } }
        let at = session.start.flatMap { s in book.spine.firstIndex { $0.href == s.href } } ?? 0
        await load(at, progression: session.start?.href == nil ? 0 : session.start?.progression ?? 0)
    }

    // MARK: Moving

    /// Opens spine item `i` and shows the page at `progression` (or its last page, or a fragment's).
    @discardableResult
    func load(_ i: Int, progression: Double = 0, last: Bool = false, fragment: String? = nil) async -> Bool {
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
        pages = await layout()
        if last { page = pages - 1 } else if let fragment { page = await fragmentPage(fragment) } else { page = pageAt(progression) }
        await show(page)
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
    }

    func resized() {
        resizing?.cancel()
        resizing = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(250))
            if !Task.isCancelled { await self?.relayout() }
        }
    }

    private func report() {
        let total = max(book.spine.reduce(0) { $0 + $1.bytes }, 1)
        let before = book.spine[..<chapter].reduce(0) { $0 + $1.bytes }
        let through = Double(page + 1) / Double(pages)
        let fraction = (Double(before) + through * Double(book.spine[chapter].bytes)) / Double(total)
        session.pageLabel = book.spine.count > 1 ? "Chapter \(chapter + 1) of \(book.spine.count) · page \(page + 1) of \(pages)"
                                                 : "Page \(page + 1) of \(pages)"
        session.moved(to: ArcadeLocator(href: book.spine[chapter].href, progression: Double(page) / Double(pages)),
                      fraction: min(fraction, 1), atEnd: chapter == book.spine.count - 1 && page == pages - 1)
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
        if url.isFileURL {
            let path = url.standardizedFileURL.path
            guard path.hasPrefix(root.path + "/") else { decisionHandler(.cancel); return }
            guard action.navigationType == .linkActivated else { decisionHandler(.allow); return }
            decisionHandler(.cancel)
            let href = String(path.dropFirst(root.path.count + 1))
            guard let i = book.spine.firstIndex(where: { $0.href == href }) else { return }
            Task {
                if i == chapter, let f = url.fragment { await show(await fragmentPage(f)) } else { await load(i, fragment: url.fragment) }
            }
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
    nonisolated static let script = #"""
    window.inkwyn = {
      style: null,
      sheet() {
        if (!this.style) { this.style = document.createElement('style'); (document.head || document.documentElement).appendChild(this.style); }
        return this.style;
      },
      layout(scale, dark, fixed) {
        const W = window.innerWidth, H = window.innerHeight;
        if (fixed) {
          let vw = W, vh = H;
          const m = document.querySelector('meta[name=viewport]');
          if (m) {
            const w = /width\s*=\s*(\d+)/.exec(m.content), h = /height\s*=\s*(\d+)/.exec(m.content);
            if (w) vw = +w[1]; if (h) vh = +h[1];
          }
          const s = Math.min(W / vw, H / vh);
          this.sheet().textContent = `html{overflow:hidden!important;width:${vw}px!important;height:${vh}px!important;` +
            `transform-origin:0 0;transform:translate(${(W - vw * s) / 2}px,${(H - vh * s) / 2}px) scale(${s});}`;
          return 1;
        }
        // SP-271 live pass: wider than tall, a page is two columns. Either way a column and its gap step W / n, so a page is W.
        const px = Math.round(Math.max(24, W * 0.06)), py = 40, n = W > H ? 2 : 1;
        // A cover drawn as an SVG told not to keep its proportions (`none`) would stretch to the page's shape.
        for (const e of document.querySelectorAll('svg[preserveAspectRatio], image[preserveAspectRatio]'))
          if (/none/.test(e.getAttribute('preserveAspectRatio'))) e.setAttribute('preserveAspectRatio', 'xMidYMid meet');
        this.sheet().textContent =
          `:root{box-sizing:border-box!important;height:${H}px!important;max-height:${H}px!important;margin:0!important;` +
          `padding:${py}px ${px}px!important;column-width:${W / n - 2 * px}px!important;column-gap:${2 * px}px!important;` +
          `column-fill:auto!important;overflow:hidden!important;font-size:${scale * 100}%!important;}` +
          `body{margin:0!important;padding:0!important;max-width:none!important;}` +
          `img,svg,video{max-width:100%!important;max-height:${H - 2 * py}px!important;object-fit:contain!important;break-inside:avoid;}` +
          (dark ? `:root{background:#1e1e1e!important;color:#e6e6e6!important}body{background:transparent!important;color:inherit!important}a{color:#8ab4f8!important}` : ``);
        return Math.max(1, Math.round(document.scrollingElement.scrollWidth / W));
      },
      go(p) { document.scrollingElement.scrollLeft = p * window.innerWidth; },
      pageOf(rect) { return Math.max(0, Math.floor((rect.left + document.scrollingElement.scrollLeft + 1) / window.innerWidth)); },
      fragmentPage(id) { const e = document.getElementById(id); return e ? this.pageOf(e.getBoundingClientRect()) : 0; },
      matches(q) {
        q = q.toLocaleLowerCase();
        const out = [], w = document.createTreeWalker(document.body || document.documentElement, NodeFilter.SHOW_TEXT);
        for (let n = w.nextNode(); n; n = w.nextNode()) {
          const t = n.data.toLocaleLowerCase();
          for (let i = t.indexOf(q); i >= 0; i = t.indexOf(q, i + q.length)) {
            const r = document.createRange(); r.setStart(n, i); r.setEnd(n, i + q.length); out.push(r);
          }
        }
        return out;
      },
      matchPages(q) { return this.matches(q).map(r => this.pageOf(r.getBoundingClientRect())); },
      select(q, n) {
        const r = this.matches(q)[n];
        if (!r) return -1;
        const s = getSelection(); s.removeAllRanges(); s.addRange(r);
        return this.pageOf(r.getBoundingClientRect());
      }
    };
    """#
}

/// The book's view: page turns from the keyboard, a trackpad swipe or wheel (Mac), and a swipe or a tap at either side (iOS).
#if os(macOS)
final class ArcadeEpubWebView: WKWebView {
    var turn: ((Int) -> Void)?
    private var swipe = CGPoint.zero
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

    @objc private func swiped(_ s: UISwipeGestureRecognizer) { turn?(s.direction == .left ? 1 : -1) }

    @objc private func tapped(_ t: UITapGestureRecognizer) {
        let x = t.location(in: self).x
        if x > bounds.width * 2 / 3 { turn?(1) } else if x < bounds.width / 3 { turn?(-1) }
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

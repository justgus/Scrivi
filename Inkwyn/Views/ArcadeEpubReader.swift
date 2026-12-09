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
    /// SP-272: the selection as the script last told it (so a menu has it at once).
    private(set) var selection: ArcadeMarkTarget?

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
        guard let store = WKContentRuleListStore.default(),
              let rules = try? await store.compileContentRuleList(forIdentifier: "InkwynReaderNoNetwork", encodedContentRuleList: Self.noNetwork)
        else {
            session.failure = "This book cannot be shown safely on this device."
            return
        }
        web.configuration.userContentController.add(rules)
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

    /// Q3: the whole-book fraction, each chapter weighed by its size.
    private func fraction(through: Double) -> Double {
        let total = max(book.spine.reduce(0) { $0 + $1.bytes }, 1)
        let before = book.spine[..<chapter].reduce(0) { $0 + $1.bytes }
        return min((Double(before) + through * Double(book.spine[chapter].bytes)) / Double(total), 1)
    }

    private func report() {
        let fraction = fraction(through: Double(page + 1) / Double(pages))
        session.pageLabel = book.spine.count > 1 ? "Chapter \(chapter + 1) of \(book.spine.count) · page \(page + 1) of \(pages)"
                                                 : "Page \(page + 1) of \(pages)"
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
      },
      // SP-272 Q4: EPUB CFIs within this chapter — even steps for elements, odd for the text between them, `:offset` in text.
      steps(node, offset) {
        const out = [];
        if (node.nodeType === 3) {
          let k = 0, chars = 0, c = node.parentNode.firstChild;
          for (; c && c !== node; c = c.nextSibling) {
            if (c.nodeType === 1) { k++; chars = 0; } else if (c.nodeType === 3) chars += c.data.length;
          }
          out.push(`/${2 * k + 1}:${chars + offset}`);
          node = node.parentNode;
        } else {   // a boundary between children: the child after it, or the end
          const c = node.childNodes[offset];
          if (c && c.nodeType === 3) return this.steps(c, 0);
          if (c && c.nodeType === 1) node = c;
          else out.push(`/${2 * Array.from(node.childNodes).filter(x => x.nodeType === 1).length + 1}:0`);
        }
        while (node && node !== document.documentElement && node.parentNode) {
          const i = Array.from(node.parentNode.children).indexOf(node);
          out.unshift(`/${2 * (i + 1)}`);
          node = node.parentNode;
        }
        return out;
      },
      cfi(spine, r) {
        const a = this.steps(r.startContainer, r.startOffset);
        if (r.collapsed) return `epubcfi(${spine}!${a.join('')})`;
        const b = this.steps(r.endContainer, r.endOffset);
        let n = 0;
        while (n < a.length - 1 && n < b.length - 1 && a[n] === b[n]) n++;
        return `epubcfi(${spine}!${a.slice(0, n).join('')},${a.slice(n).join('')},${b.slice(n).join('')})`;
      },
      resolve(path) {
        let node = document.documentElement, offset = 0;
        for (const m of path.matchAll(/\/(\d+)(?::(\d+))?/g)) {
          const step = +m[1];
          if (step % 2 === 0) {
            const e = node.children[step / 2 - 1];
            if (!e) return null;
            node = e;
          } else {   // the text between elements: walk its nodes to the offset
            const k = (step - 1) / 2;
            let left = +(m[2] || 0), seen = 0, c = node.firstChild, last = null;
            for (; c; c = c.nextSibling) {
              if (c.nodeType === 1) { seen++; if (seen > k) break; continue; }
              if (seen === k && c.nodeType === 3) {
                last = c;
                if (left <= c.data.length) return [c, left];
                left -= c.data.length;
              }
            }
            return last ? [last, last.data.length] : [node, Math.min(k, node.childNodes.length)];
          }
        }
        return [node, offset];
      },
      rangeFor(cfi) {
        const m = /^epubcfi\(([^!]*)!(.*)\)$/.exec(cfi || '');
        if (!m) return null;
        const parts = m[2].split(',');
        const r = document.createRange();
        try {
          const a = this.resolve(parts[0] + (parts[1] || '')), b = parts.length > 2 ? this.resolve(parts[0] + parts[2]) : a;
          if (!a || !b) return null;
          r.setStart(a[0], a[1]); r.setEnd(b[0], b[1]);
        } catch (e) { return null; }
        return r;
      },
      pageOfCfi(cfi) { const r = this.rangeFor(cfi); return r ? this.pageOf(r.getClientRects()[0] || r.getBoundingClientRect()) : -1; },
      // A popover points at the first line on this page — a whole range's box spans lines and the column gap.
      box(r) {
        const W = window.innerWidth, b = Array.from(r.getClientRects()).find(b => b.right > 0 && b.left < W && b.width > 0) || r.getBoundingClientRect();
        return [b.left, b.top, b.width, b.height];
      },
      // The selection, told to the Reader as it changes, so its menus are ready when they open.
      spine: '',
      selectionInfo() {
        const s = getSelection();
        if (!s.rangeCount || s.isCollapsed || !s.toString().trim()) return null;
        const r = s.getRangeAt(0);
        return { cfi: this.cfi(this.spine, r), text: s.toString(), box: this.box(r), page: this.pageOf(r.getBoundingClientRect()) };
      },
      watch(spine) {
        this.spine = spine;
        if (this.watching) return;
        this.watching = true;
        document.addEventListener('selectionchange', () => {
          window.webkit.messageHandlers.inkwyn.postMessage(this.selectionInfo());
        });
      },
      firstVisibleCfi() {
        const W = window.innerWidth, w = document.createTreeWalker(document.body || document.documentElement, NodeFilter.SHOW_TEXT);
        for (let n = w.nextNode(); n; n = w.nextNode()) {
          if (!n.data.trim()) continue;
          const r = document.createRange(); r.selectNodeContents(n);
          const b = r.getClientRects()[0];
          if (b && b.right > 0 && b.left < W) { r.collapse(true); return this.cfi(this.spine, r); }
        }
        return null;
      },
      // Q7: CSS Custom Highlights, one per kind and one for marks with notes — drawn, never written into the book.
      marks: [],
      drawMarks(list, css) {
        this.marks = [];
        if (!window.CSS || !CSS.highlights) return;
        CSS.highlights.clear();
        const byKind = {}, noted = [];
        for (const m of list) {
          const r = this.rangeFor(m.cfi);
          if (!r) continue;
          this.marks.push({ id: m.id, r });
          (byKind[m.kind] = byKind[m.kind] || []).push(r);
          if (m.noted) noted.push(r);
        }
        for (const k in byKind) CSS.highlights.set('inkwyn-' + k, new Highlight(...byKind[k]));
        if (noted.length) CSS.highlights.set('inkwyn-noted', new Highlight(...noted));
        if (!this.markStyle) { this.markStyle = document.createElement('style'); (document.head || document.documentElement).appendChild(this.markStyle); }
        this.markStyle.textContent = css;
      },
      marksAt(x, y) {
        const c = document.caretRangeFromPoint(x, y);
        if (!c) return null;
        const hits = this.marks.filter(m => m.r.isPointInRange(c.startContainer, c.startOffset));
        return hits.length ? { ids: hits.map(h => h.id) } : null;
      },
      clearSelection() { getSelection().removeAllRanges(); }
    };
    """#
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

import Foundation
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// EP-046 E2-S1 (T-0588) + E2-S2 (T-0590) — THE PRESENTER: route (a′), Q-E2-6 ruled 2026-10-05.
// Design: `docs/Scrivi_Manuscript_Renderer_E2_Design_v0_1.md` §2–§3.
//
// ✅ STORAGE STAYS PLAIN MARKDOWN (EP-046 AC1). Nothing here writes an attribute into the text
// storage. TextKit 2 asks this delegate for each paragraph as it LAYS IT OUT, and gets the SAME
// characters with styled attributes: heading, bold and italic fonts, and hidden characters (markers,
// prefixes, escape backslashes) at 0.01 pt + clear. It also decides where the caret may rest
// (`stopTest`) and how an edit keeps emphasis balanced (`balancedEdit`, AC12).
// ⚠️ Apple's contract for that delegate: *"The attributed string for a custom text paragraph must
// have `range.length`."* E1's route (a) REMOVED the backslash, broke that, and the caret jumped
// (0 → 8). This presenter never changes a character, so offsets stay SOURCE offsets everywhere.
// ✅ Measured (SP-159 S4b): a 1.85 MB rebuild styles only the laid-out paragraphs (0.45 ms +
// 6.8 ms viewport layout), where E1's storage styler generalised costs 201–682 ms.
// ⚠️ It REPLACES `EscapeHidingStyler` (EP-046 AC11): R3 = (c)'s hidden backslash looks the same;
// its attributes moved from storage to the presented paragraph.
final class ManuscriptPresenter: NSObject, NSTextContentStorageDelegate, NSTextStorageDelegate {

    /// ✅ EP-047 S2 (SP-168, AC4): the manuscript's TYPE — the ONE stored value. The text view reads it through this
    /// presenter (its `textContentStorage` delegate) for every body run it writes; the presenter draws headings, emphasis
    /// and list lines from it. ⛔ The old static `bodyFont` / `headingFont` are GONE, so nothing can keep a second source.
    var typography: ManuscriptTypography = .default

    /// A hidden character: near-zero and transparent (measured: no visible width, no glyph).
    static var hiddenAttributes: [NSAttributedString.Key: Any] {
        [.font: PlatformFont.systemFont(ofSize: 0.01), .foregroundColor: PlatformColor.clear]   // type-source-ok: hides a character; not manuscript type
    }

    /// ✅ SP-161 Q2 (ruled 2026-10-05): a REVEALED prefix — dimmed, in the body font.
    var revealedPrefixAttributes: [NSAttributedString.Key: Any] {
        [.font: typography.bodyFont, .foregroundColor: PlatformColor.manuscriptHint]
    }

    /// A REVEALED inline marker (Q-E2-1 span half; [SP-162] Q2 attributes as for the prefix).
    var revealedMarkerAttributes: [NSAttributedString.Key: Any] { revealedPrefixAttributes }

    /// What one block hides and renders. It depends on the block's TEXT alone, so it is cached by text.
    struct BlockInfo {
        /// Block-relative offsets of hidden escape backslashes (E1's map, unchanged).
        var escapes: Set<Int> = []
        var analysis = MarkdownBlocks.Analysis()
        var headings: [MarkdownBlocks.Heading] { analysis.headings }
        var isEmpty: Bool {
            escapes.isEmpty && analysis.headings.isEmpty && analysis.markers.isEmpty && analysis.listItems.isEmpty
        }
    }

    private var cache: [String: BlockInfo] = [:]

    /// The storage lines whose heading prefixes are SHOWN — the lines holding the selection's ends
    /// (Q-E2-1, line half). Kept as ranges so the lines that stop being revealed can be re-presented.
    private(set) var revealedLines: [NSRange] = []
    /// ✅ EP-047 S4 ([T-0589], AC7, P11): Markup Hints — the re-entry reveal. OFF: nothing is revealed; every marker and heading
    /// prefix stays hidden even beside the caret. ⛔ It changes what is DRAWN only — a stop run's caret HOME is independent of
    /// it (design §3.6), which is exactly T-0589's ruled caret rules 1–3. ⚠️ The PENDING pair (⌘B between words) stays shown:
    /// it is the only sign of where the next characters will be bold.
    private(set) var hintsEnabled = true

    /// Turn the hints on or off — re-presents only what was (or will be) revealed: no rebuild, no history event.
    func setHints(_ on: Bool, selection: NSRange, in ts: NSTextStorage) {
        guard on != hintsEnabled else { return }
        hintsEnabled = on
        reveal(for: selection, in: ts)
    }

    /// The inline spans whose markers are SHOWN — those the selection's ends are inside (Q-E2-1, span half).
    private(set) var revealedSpans: [NSRange] = []

    /// ✅ [SP-163] Q1 (user, 2026-10-05): ⌘B / ⌘I with the caret BETWEEN words shows *"the start and end hints smashed
    /// together with the caret between them"*. ⚠️ Markdown cannot STORE an empty `****` (it reads as four literal
    /// asterisks), so the pair is PENDING: it is in the text view's storage ONLY — inserted and removed without
    /// `didChangeText`, so history, autosave and the scene's text never see it. Typing into it makes it a real span
    /// (an ordinary, recorded edit); leaving it removes it, with nothing to undo (user: *"it should be removed"*).
    struct PendingPair: Equatable {
        var range: NSRange          // the marker characters, opener + closer
        let markerLength: Int       // 2 for `**`, 1 for `*`
        var caret: Int { range.location + markerLength }
    }
    var pending: PendingPair?
    /// True while the presenter itself inserts or removes the pending pair.
    var insertingPending = false

    // MARK: — Blocks

    /// The scene-text part of the line holding `loc`: from the line's start up to its first divider
    /// or chapter-heading character. ⚠️ A scene file with no final newline puts the DIVIDER on its
    /// last line (`testr￼⏎`, four such files in the dumas fixture — SP-161 step 1), so a block ends
    /// at the divider CHARACTER, not at a divider line. nil when the line is not scene text at all.
    private static func sceneLine(_ ts: NSAttributedString, _ ns: NSString, containing loc: Int) -> (line: NSRange, endsScene: Bool)? {
        let line = ns.paragraphRange(for: NSRange(location: min(loc, ns.length), length: 0))
        var cut = NSMaxRange(line)
        for key in [NSAttributedString.Key.scriviDivider, .scriviHeading] where line.length > 0 {
            ts.enumerateAttribute(key, in: line, options: []) { value, r, stop in
                if value != nil { cut = min(cut, r.location); stop.pointee = true }
            }
        }
        if cut == line.location, line.length > 0 { return nil }
        return (NSRange(location: line.location, length: cut - line.location), cut < NSMaxRange(line))
    }

    private static func isBlank(_ ns: NSString, _ r: NSRange) -> Bool {
        for i in r.location..<NSMaxRange(r) {
            let c = ns.character(at: i)
            if c != 0x20 && c != 0x09 && c != 0x0A { return false }
        }
        return true
    }

    /// The block (a maximal run of non-blank scene lines) holding `loc`, or nil when `loc` is on a
    /// blank line, a divider or a chapter heading.
    func block(in ts: NSAttributedString, at loc: Int) -> NSRange? {
        let ns = ts.string as NSString
        guard ns.length > 0, let first = Self.sceneLine(ts, ns, containing: loc), !Self.isBlank(ns, first.line) else {
            return nil
        }
        // `loc` past the scene text of a line that ends the scene: it is the divider itself.
        if first.endsScene, loc >= NSMaxRange(first.line) { return nil }
        var start = first.line
        while start.location > 0 {
            guard let prev = Self.sceneLine(ts, ns, containing: start.location - 1), !prev.endsScene,
                  !Self.isBlank(ns, prev.line) else { break }
            start = prev.line
        }
        var end = first
        while !end.endsScene, NSMaxRange(end.line) < ns.length {
            guard let next = Self.sceneLine(ts, ns, containing: NSMaxRange(end.line)), !Self.isBlank(ns, next.line) else { break }
            end = next
        }
        return NSUnionRange(start, end.line)
    }

    // MARK: — EP-047 S3: the first-line indent (P3, P10)

    /// A stored blank line of SCENE text (not a divider's or a chapter title's line).
    private func isGapLine(_ ts: NSAttributedString, _ ns: NSString, _ range: NSRange) -> Bool {
        guard let line = Self.sceneLine(ts, ns, containing: range.location), line.line.length > 0 else { return false }
        return Self.isBlank(ns, line.line)
    }

    /// True when the block is BODY TEXT — not a heading, a list item, a block quote, a table or a fenced block.
    func isBody(_ ns: NSString, block b: NSRange, info: BlockInfo) -> Bool {
        if info.analysis.headings.contains(where: { $0.line.location == 0 }) { return false }
        if info.analysis.listItems.contains(where: { $0.line.location == 0 }) { return false }
        let text = ns.substring(with: b).drop { $0 == " " }
        return !(text.hasPrefix(">") || text.hasPrefix("|") || text.hasPrefix("```") || text.hasPrefix("~~~"))
    }

    /// The first-line indent this block's first line gets, in points (0 = none).
    /// ✅ P10 book rule: indent only when the PREVIOUS block in the SAME scene is body text — not at a scene's start, not
    /// after a heading, a list, a quote or a chapter title.
    func firstLineIndent(_ ts: NSAttributedString, _ ns: NSString, block b: NSRange, info: BlockInfo) -> CGFloat {
        guard typography.indent != .none, isBody(ns, block: b, info: info) else { return 0 }
        if typography.indent == .every { return typography.firstLineIndent }
        guard let prev = previousBlock(in: ts, ns, before: b.location) else { return 0 }
        return isBody(ns, block: prev, info: self.info(ns.substring(with: prev))) ? typography.firstLineIndent : 0
    }

    /// The block before `loc` in the SAME scene, skipping blank lines; nil at a scene's start or after a chapter title.
    func previousBlock(in ts: NSAttributedString, _ ns: NSString, before loc: Int) -> NSRange? {
        var at = loc - 1
        while at >= 0 {
            guard let line = Self.sceneLine(ts, ns, containing: at), !line.endsScene || at < NSMaxRange(line.line) else { return nil }
            if line.line.length == 0 { return nil }
            if !Self.isBlank(ns, line.line) { return block(in: ts, at: line.line.location) }
            at = line.line.location - 1
        }
        return nil
    }

    /// The block after `loc` in the same scene, skipping blank lines.
    func nextBlock(in ts: NSAttributedString, _ ns: NSString, after loc: Int) -> NSRange? {
        var at = loc
        while at < ns.length {
            guard let line = Self.sceneLine(ts, ns, containing: at), line.line.length > 0 else { return nil }
            if !Self.isBlank(ns, line.line) { return block(in: ts, at: line.line.location) }
            if line.endsScene { return nil }
            at = NSMaxRange(line.line)
        }
        return nil
    }

    func info(_ text: String) -> BlockInfo {
        if let hit = cache[text] { return hit }
        let info = Self.analyze(text)
        if cache.count > 4096 { cache.removeAll(keepingCapacity: true) }
        cache[text] = info
        return info
    }

    /// [I-0327] A scene's first non-blank line as the manuscript draws it at rest — escapes, emphasis markers and a heading
    /// prefix hidden, a list prefix shown — what the Navigator shows for an untitled scene. "" when the scene is blank.
    static func presentedFirstLine(of text: String) -> String {
        let ns = text as NSString
        var p = 0
        while p < ns.length {
            let line = ns.paragraphRange(for: NSRange(location: p, length: 0))
            if !ns.substring(with: line).trimmingCharacters(in: .whitespacesAndNewlines).isEmpty { break }
            p = NSMaxRange(line)
        }
        guard p < ns.length else { return "" }
        // The whole block, so an emphasis pair that closes on a later line is still a pair.
        let blankLine = ns.range(of: "\n\n", range: NSRange(location: p, length: ns.length - p))
        let block = ns.substring(with: NSRange(location: p, length: (blankLine.location == NSNotFound ? ns.length : blankLine.location) - p))
        let info = analyze(block)
        var hidden = info.escapes
        for m in info.analysis.markers { for k in m.range.location..<NSMaxRange(m.range) { hidden.insert(k) } }
        for h in info.headings { for k in h.prefix.location..<NSMaxRange(h.prefix) { hidden.insert(k) } }
        let units = Array(block.utf16).enumerated().filter { !hidden.contains($0.offset) }.map(\.element)
        let presented = String(utf16CodeUnits: units, count: units.count)
        return presented.components(separatedBy: .newlines).first { !$0.trimmingCharacters(in: .whitespaces).isEmpty } ?? ""
    }

    /// What a block hides and styles — `info`, uncached.
    static func analyze(_ text: String) -> BlockInfo {
        var info = BlockInfo()
        if text.utf16.contains(0x5C) {
            // E1, unchanged: one line at a time; a line-end backslash is a hidden HARD BREAK only when
            // a line of the same block follows it (EP-045 AC6, Q1 = (a)).
            let ns = text as NSString
            var start = 0
            while start < ns.length {
                let line = ns.paragraphRange(for: NSRange(location: start, length: 0))
                let continues = NSMaxRange(line) < ns.length
                for off in MarkdownEscapes.hiddenBackslashes(in: ns.substring(with: line), continues: continues) {
                    info.escapes.insert(line.location + off)
                }
                start = NSMaxRange(line)
            }
        }
        info.analysis = MarkdownBlocks.analyze(text)
        return info
    }

    /// The blocks overlapping the CLOSED range [a, b], each with its info.
    func blocks(in ts: NSAttributedString, from a: Int, to b: Int) -> [(range: NSRange, info: BlockInfo)] {
        let ns = ts.string as NSString
        var out: [(NSRange, BlockInfo)] = []
        var p = a
        while p <= b, p <= ns.length {
            if let blk = block(in: ts, at: p), NSMaxRange(blk) >= p {
                if out.last?.0 != blk { out.append((blk, info(ns.substring(with: blk)))) }
                p = max(NSMaxRange(blk), p + 1)
            } else {
                p += 1
            }
        }
        return out
    }

    // MARK: — Fonts

    /// The font for a heading level (nil = body) with italic / bold bits — `ManuscriptTypography`'s rule (bold 700; bold
    /// inside a heading = the face's heaviest weight; the face's own italic file).
    private func font(level: Int?, style: UInt8) -> PlatformFont {
        typography.font(level: level, style: style)
    }

    // MARK: — The reveal (Q-E2-1: line half for prefixes, span half for inline markers)

    /// The lines a selection reveals: those holding its two ends.
    static func revealLines(for selection: NSRange, in ns: NSString) -> [NSRange] {
        guard ns.length > 0 else { return [] }
        let a = ns.paragraphRange(for: NSRange(location: min(selection.location, ns.length), length: 0))
        let b = ns.paragraphRange(for: NSRange(location: min(NSMaxRange(selection), ns.length), length: 0))
        return a == b ? [a] : [a, b]
    }

    /// The inline spans a selection reveals: those with one of its ends at the FIRST or LAST character of
    /// the span's text — right after an opening marker or right before a closing one.
    /// ✅ [SP-162] live pass (user, 2026-10-05: *"I was expecting the Markup Hints to go away once the cursor was
    /// no longer at the first or last character of the section"*). ⛔ It first revealed them anywhere inside.
    func revealSpans(for selection: NSRange, in ts: NSAttributedString) -> [NSRange] {
        var out: [NSRange] = []
        for c in Set([selection.location, NSMaxRange(selection)]) {
            for (b, info) in blocks(in: ts, from: c, to: c) {
                let rel = c - b.location
                let atEdge = info.analysis.markers.contains {
                    $0.opens ? NSMaxRange($0.range) == rel : $0.range.location == rel
                }
                guard atEdge else { continue }
                for s in info.analysis.spans {
                    let g = NSRange(location: b.location + s.location, length: s.length)
                    if g.location < c, c < NSMaxRange(g), !out.contains(g) { out.append(g) }
                }
            }
        }
        return out
    }

    private static func isRevealed(lineAt loc: Int, by lines: [NSRange]) -> Bool {
        lines.contains { $0.location == loc || NSLocationInRange(loc, $0) }
    }

    /// Move the reveal to `selection`. ✅ Attributes-only: an `.editedAttributes` edit re-asks TextKit
    /// for those paragraphs (measured SP-159 S4b — `invalidateLayout(for:)` does NOT), posts no
    /// `textDidChange`, registers no undo, and the scene-boundary table ignores it (AC4).
    func reveal(for selection: NSRange, in ts: NSTextStorage) {
        let ns = ts.string as NSString
        let lines = hintsEnabled ? Self.revealLines(for: selection, in: ns) : []
        let spans = hintsEnabled ? revealSpans(for: selection, in: ts) : []
        guard lines != revealedLines || spans != revealedSpans else { return }
        let previousLines = revealedLines, previousSpans = revealedSpans
        revealedLines = lines
        revealedSpans = spans
        // Only lines that carry a heading, and spans, need presenting again. ⚠️ `previous…` may
        // predate an edit; re-presenting text that has since moved is harmless.
        let whole = NSRange(location: 0, length: ns.length)
        var touched: [NSRange] = []
        for r in previousLines + lines {
            let r = NSIntersectionRange(r, whole)
            guard r.length > 0, let b = block(in: ts, at: r.location), !info(ns.substring(with: b)).headings.isEmpty else { continue }
            touched.append(r)
        }
        for r in previousSpans + spans {
            let r = NSIntersectionRange(r, whole)
            if r.length > 0 { touched.append(r) }
        }
        guard !touched.isEmpty else { return }
        ts.beginEditing()
        for r in touched { ts.edited(.editedAttributes, range: r, changeInLength: 0) }
        ts.endEditing()
    }

    // MARK: — Where the caret may rest (the snap reads ONLY this)

    enum StopKind { case escape, opener, closer, prefix, listPrefix }

    /// The run of characters the caret never rests inside, and where its HOME is:
    /// ✅ an escape backslash → before it (E1); ✅ an opening emphasis marker or a heading prefix → AFTER it,
    /// so the hint shows to the caret's LEFT ([SP-162] Q1, *"headers too"*); ✅ a closing marker → before
    /// it (the end of a bold word continues the bold — [T-0589] rule 3).
    /// ⚠️ Independent of the reveal: a revealed marker is still not a place to type into.
    struct Stop {
        let range: NSRange
        let kind: StopKind
        var homeAfter: Bool { kind == .opener || kind == .prefix || kind == .listPrefix }
    }

    /// A lookup for "which stop run holds storage unit `i`?", memoised per block.
    func stopTest(in ts: NSAttributedString) -> (Int) -> Stop? {
        let ns = ts.string as NSString
        var memo: (block: NSRange, info: BlockInfo)?
        return { [self] i in
            guard i >= 0, i < ns.length else { return nil }
            // The pending pair: its opener's home is after it, its closer's before it — the same spot, between them.
            if let p = pending, NSLocationInRange(i, p.range) {
                return i < p.caret ? Stop(range: NSRange(location: p.range.location, length: p.markerLength), kind: .opener)
                                   : Stop(range: NSRange(location: p.caret, length: p.markerLength), kind: .closer)
            }
            if memo == nil || !NSLocationInRange(i, memo!.block) {
                guard let b = block(in: ts, at: i) else { return nil }
                memo = (b, info(ns.substring(with: b)))
            }
            let (b, info) = memo!
            let rel = i - b.location
            if info.escapes.contains(rel) { return Stop(range: NSRange(location: i, length: 1), kind: .escape) }
            for h in info.headings where NSLocationInRange(rel, h.prefix) {
                return Stop(range: NSRange(location: b.location + h.prefix.location, length: h.prefix.length), kind: .prefix)
            }
            for li in info.analysis.listItems where NSLocationInRange(rel, li.prefix) {
                return Stop(range: NSRange(location: b.location + li.prefix.location, length: li.prefix.length), kind: .listPrefix)
            }
            if let m = info.analysis.marker(containing: rel) {
                return Stop(range: NSRange(location: b.location + m.range.location, length: m.range.length),
                            kind: m.opens ? .opener : .closer)
            }
            return nil
        }
    }

    /// True when storage unit `i` is HIDDEN on screen under the reveal `selection` would produce.
    func isHidden(_ i: Int, in ts: NSAttributedString, revealing selection: NSRange) -> Bool {
        if let p = pending, NSLocationInRange(i, p.range) { return false }   // shown, dimmed
        guard let stop = stopTest(in: ts)(i) else { return false }
        switch stop.kind {
        case .escape: return true
        case .listPrefix: return false     // [SP-163] Q7: always visible, dimmed
        case .prefix where !hintsEnabled, .opener where !hintsEnabled, .closer where !hintsEnabled:
            return true                    // EP-047 S4: hints off — never revealed
        case .prefix:
            let ns = ts.string as NSString
            let line = ns.paragraphRange(for: NSRange(location: i, length: 0))
            return !Self.isRevealed(lineAt: line.location, by: Self.revealLines(for: selection, in: ns))
        case .opener, .closer:
            return !revealSpans(for: selection, in: ts).contains { NSLocationInRange(i, $0) }
        }
    }

    // MARK: — NSTextContentStorageDelegate: present one paragraph

    func textContentStorage(_ textContentStorage: NSTextContentStorage,
                            textParagraphWith range: NSRange) -> NSTextParagraph? {
        guard let ts = textContentStorage.textStorage, range.length > 0, NSMaxRange(range) <= ts.length else { return nil }
        let ns = ts.string as NSString
        guard let b = block(in: ts, at: range.location) else {
            // ✅ EP-047 S3 (P10): with an indent on, a stored BLANK line of scene text draws as a small gap.
            if typography.indent != .none, isGapLine(ts, ns, range) {
                let out = NSMutableAttributedString(attributedString: ts.attributedSubstring(from: range))
                out.addAttribute(.paragraphStyle, value: typography.gapParagraphStyle, range: NSRange(location: 0, length: out.length))
                return NSTextParagraph(attributedString: out)
            }
            return nil
        }
        let info = info(ns.substring(with: b))
        // ✅ EP-047 S3: a body block's FIRST line gets the first-line indent — so a PLAIN paragraph (no markup) is presented
        // too whenever an indent is on. Presentation only: ⛔ zero characters in storage, so the `.md` cannot change.
        let indent = range.location == b.location ? firstLineIndent(ts, ns, block: b, info: info) : 0
        guard !info.isEmpty || indent > 0 || pending.map({ NSIntersectionRange($0.range, range).length > 0 }) == true else { return nil }
        let a = info.analysis

        // Block-relative → paragraph-relative, clipped to this paragraph.
        func local(_ r: NSRange) -> NSRange? {
            let x = NSIntersectionRange(NSRange(location: b.location + r.location, length: r.length), range)
            return x.length > 0 ? NSRange(location: x.location - range.location, length: x.length) : nil
        }
        let out = NSMutableAttributedString(attributedString: ts.attributedSubstring(from: range))
        // 1. Fonts: heading level × inline style, in runs.
        let first = max(range.location, b.location) - b.location
        let last = min(NSMaxRange(range), NSMaxRange(b)) - b.location
        if first < last, !a.headings.isEmpty || !a.styles.isEmpty {
            func level(_ k: Int) -> Int? { a.headings.first { NSLocationInRange(k, $0.line) }?.level }
            var k = first
            while k < last {
                let lv = level(k), st = a.style(at: k)
                var j = k + 1
                while j < last, level(j) == lv, a.style(at: j) == st { j += 1 }
                if lv != nil || st != 0, let r = local(NSRange(location: k, length: j - k)) {
                    out.addAttribute(.font, value: font(level: lv, style: st), range: r)
                }
                k = j
            }
        }
        // 1b. ✅ EP-047 P9: a heading line sits on ITS OWN line height (1.25 × its size) — the storage paragraph style is the
        // body's 1.45 × body size, whose FIXED maximum would clip a larger heading.
        for h in a.headings {
            if let r = local(h.line) {
                out.addAttribute(.paragraphStyle, value: typography.paragraphStyle(
                    lineFor: typography.headingSize(level: h.level), heading: true), range: r)
            }
        }
        // 2. Heading prefixes: hidden, or shown dimmed on the caret's line (Q2).
        for h in a.headings {
            guard let p = local(h.prefix) else { continue }
            let shown = Self.isRevealed(lineAt: b.location + h.line.location, by: revealedLines)
            out.addAttributes(shown ? revealedPrefixAttributes : Self.hiddenAttributes, range: p)
        }
        // 3. Inline markers: hidden, or shown dimmed in the span the caret is in.
        for m in a.markers {
            guard let r = local(m.range) else { continue }
            let g = NSRange(location: b.location + m.range.location, length: m.range.length)
            let shown = revealedSpans.contains { NSIntersectionRange($0, g).length == g.length }
            out.addAttributes(shown ? revealedMarkerAttributes : Self.hiddenAttributes, range: r)
        }
        // 4. Escape backslashes: always hidden.
        for e in info.escapes {
            if let r = local(NSRange(location: e, length: 1)) { out.addAttributes(Self.hiddenAttributes, range: r) }
        }
        // 5. ✅ [SP-163] lists: the prefix stays VISIBLE, dimmed (Q7), with a HANGING indent so wrapped lines align
        // under the text (design §4.2). ⛔ TextKit's own `NSTextList` bullet draws invisible here (SP-159 S1).
        for li in a.listItems {
            guard let line = local(li.line), let p = local(li.prefix) else { continue }
            out.addAttributes(revealedPrefixAttributes, range: p)
            let width = (ns.substring(with: NSRange(location: b.location + li.prefix.location, length: li.prefix.length)) as NSString)
                .size(withAttributes: [.font: typography.bodyFont]).width
            // ✅ EP-047: from THE paragraph-style builder, so a list line keeps the body line height.
            out.addAttribute(.paragraphStyle, value: typography.paragraphStyle(headIndent: width), range: line)
        }
        // 5b. ✅ EP-047 S3: the first-line indent, from THE paragraph-style builder (body line height kept).
        if indent > 0 {
            // `indent > 0` only when `range` starts the block, so `range` IS the block's first line.
            out.addAttribute(.paragraphStyle, value: typography.paragraphStyle(firstLineIndent: indent),
                             range: NSRange(location: 0, length: out.length))
        }
        // 6. The PENDING pair (Q1): shown as revealed hints, the caret between them.
        if let pp = pending, let r = local(pp.range) {
            out.addAttributes(revealedMarkerAttributes, range: r)
        }
        // ✅ SAME LENGTH as `range` — Apple's contract; only attributes differ.
        return NSTextParagraph(attributedString: out)
    }

    // MARK: — EP-046 AC12 / Q3: edits keep emphasis BALANCED — computed by ScriviCore ([SP-174], T-0601)

    /// The SCENE TEXT holding the closed range `r` — between dividers, chapter titles excluded: exactly the stretch
    /// `sceneBoundaries` slices for the save, so the core sees the scene's own text. nil when `r` reaches into a divider or
    /// a chapter title (a structural edit — the view's guards refuse those anyway).
    func sceneRange(in ts: NSAttributedString, containing r: NSRange) -> NSRange? {
        let n = ts.length
        guard r.location >= 0, NSMaxRange(r) <= n else { return nil }
        let whole = NSRange(location: 0, length: n)
        func structural(_ i: Int) -> Bool {
            ts.attribute(.scriviDivider, at: i, effectiveRange: nil) != nil
                || ts.attribute(.scriviHeading, at: i, effectiveRange: nil) != nil
        }
        // A caret at a scene's END sits ON its divider (or at the end of storage): read the character before it.
        var probe = r.location
        if probe == n || structural(probe) { probe -= 1 }
        guard probe >= 0, !structural(probe) else {
            // A caret ON a divider (or at the end) with a title or the start of storage before it: an EMPTY scene.
            let onDivider = r.location == n || ts.attribute(.scriviDivider, at: r.location, effectiveRange: nil) != nil
            return r.length == 0 && onDivider ? NSRange(location: r.location, length: 0) : nil
        }
        var d = NSRange(), h = NSRange()
        _ = ts.attribute(.scriviDivider, at: probe, longestEffectiveRange: &d, in: whole)
        _ = ts.attribute(.scriviHeading, at: probe, longestEffectiveRange: &h, in: whole)
        var start = max(d.location, h.location)
        let end = min(NSMaxRange(d), NSMaxRange(h))
        // The "\n" after a divider is the divider's line, not the next scene's text.
        if start > 0, ts.attribute(.scriviDivider, at: start - 1, effectiveRange: nil) != nil { start += 1 }
        guard r.location >= start, NSMaxRange(r) <= end else { return nil }
        return NSRange(location: start, length: end - start)
    }

    /// `body` on the scene text holding `r`, with `r` made scene-relative; nil when there is no such scene.
    /// `window`: a stretch of the scene to pass instead of the whole of it (the caller found the scene already).
    func inScene<T>(_ ts: NSAttributedString, _ r: NSRange, window: NSRange? = nil,
                    _ body: (String, NSRange, Int) throws -> T?) -> T? {
        guard let scene = window ?? sceneRange(in: ts, containing: r) else { return nil }
        let text = (ts.string as NSString).substring(with: scene)
        do {
            return try body(text, NSRange(location: r.location - scene.location, length: r.length), scene.location)
        } catch {
            NSLog("[SCRIVI-EDIT] markdown edit failed in the core: %@", String(describing: error))
            return nil
        }
    }

    /// The edit that keeps emphasis balanced when `range` is replaced by `replacement` (already in stored form), or nil
    /// when the plain edit is already balanced — ✅ the common case (typing inside or outside a span).
    /// `keepsOwnFormatting`: Scrivi's own copy being pasted keeps ITS styles instead of taking the caret's ([SP-163]).
    func balancedEdit(in ts: NSAttributedString, replacing range: NSRange,
                      with replacement: String, keepsOwnFormatting: Bool = false) -> (range: NSRange, replacement: String, caret: Int)? {
        // [I-0333]: only the blocks the edit touches are cut out and sent — never the whole scene.
        guard let scene = sceneRange(in: ts, containing: range) else { return nil }
        let w = ScriviEngine.markdownEditWindow(ts.string as NSString, around: range, within: scene)
        return inScene(ts, range, window: w) { text, local, base in
            try ScriviEngine.markdownBalancedEdit(scene: text, range: local, replacement: replacement,
                                                  keepsOwnFormatting: keepsOwnFormatting)
                .map { (NSRange(location: base + $0.range.location, length: $0.range.length), $0.replacement, base + $0.caret) }
        }
    }

    /// ✅ [I-0430] (SP-306 Q1): what a cut, copy or delete of `selection` takes — a whole heading or list item takes its hidden
    /// mark. ⛔ Not what typing or pasting over it replaces: that keeps the mark.
    func withBlockMark(in ts: NSAttributedString, _ selection: NSRange) -> NSRange {
        guard selection.length > 0,
              let scene = sceneRange(in: ts, containing: NSRange(location: selection.location, length: 0)) else { return selection }
        let part = NSIntersectionRange(selection, scene)
        guard part.length > 0, let taken = inScene(ts, part, { text, local, base in
            let r = try ScriviEngine.markdownWithBlockMark(scene: text, selection: local)
            return NSRange(location: base + r.location, length: r.length)
        }) else { return selection }
        return NSUnionRange(selection, taken)
    }

    /// What a copy of `selection` puts on the pasteboards: the BALANCED source (Scrivi's own paste keeps the
    /// formatting — AC12) and the PRESENTED text, markers removed ([SP-162] Q2). A selection across scenes is copied
    /// scene by scene; the dividers and chapter titles between them are copied as they are.
    func balancedCopy(in ts: NSAttributedString, _ selection: NSRange) -> (source: String, presented: String) {
        let ns = ts.string as NSString
        var source = "", presented = ""
        var p = selection.location
        let end = NSMaxRange(selection)
        while p < end {
            if let scene = sceneRange(in: ts, containing: NSRange(location: p, length: 0)), NSMaxRange(scene) > p {
                let part = NSRange(location: p, length: min(end, NSMaxRange(scene)) - p)
                let copy: (source: String, presented: String) = inScene(ts, part) { text, local, _ in try ScriviEngine.markdownBalancedCopy(scene: text, selection: local) }
                    ?? (ns.substring(with: part), ns.substring(with: part))
                source += copy.source
                presented += copy.presented
                p = NSMaxRange(part)
            } else {
                let c = ns.substring(with: NSRange(location: p, length: 1))
                source += c
                presented += c
                p += 1
            }
        }
        return (source, presented)
    }

    // MARK: — NSTextStorageDelegate: a character edit re-presents its whole block

    /// A character edit can change how OTHER lines of its block present — e.g. a ⌫ merge that turns
    /// `end.\⏎⏎next` into a hard break hides the backslash on the line ABOVE (EP-045 AC6). TextKit
    /// re-asks only for the edited paragraphs, so widen the edit to the block (and the line above,
    /// as E1's styler did) with an attributes-only edit.
    func textStorage(_ textStorage: NSTextStorage, didProcessEditing editedMask: NSTextStorageEditActions,
                     range editedRange: NSRange, changeInLength delta: Int) {
        guard editedMask.contains(.editedCharacters) else { return }
        let t0 = Date()
        // The pending pair: typing INTO it makes it a real span (no longer pending); an edit before it moves it; any
        // other edit that touches it ends it.
        if var p = pending, !insertingPending {
            let oldEnd = NSMaxRange(editedRange) - delta
            if editedRange.location == p.caret, oldEnd == p.caret, delta > 0 {
                pending = nil
            } else if oldEnd <= p.range.location {
                p.range.location += delta
                pending = p
            } else if editedRange.location >= NSMaxRange(p.range) {
                // after it: unaffected
            } else {
                pending = nil
            }
        }
        let ns = textStorage.string as NSString
        guard ns.length > 0 else { return }
        let loc = min(editedRange.location, ns.length)
        var span = ns.paragraphRange(for: NSRange(location: loc, length: min(editedRange.length, ns.length - loc)))
        if span.location > 0 {
            span = NSUnionRange(span, ns.paragraphRange(for: NSRange(location: span.location - 1, length: 0)))
        }
        if let b = block(in: textStorage, at: span.location) { span = NSUnionRange(span, b) }
        if span.length > 0, let b = block(in: textStorage, at: NSMaxRange(span) - 1) { span = NSUnionRange(span, b) }
        // ✅ EP-047 S3: the FOLLOWING block too — under the book rule its indent depends on this one (body ⇄ heading).
        // ⚠️ Measured (SP-169 mutation M3): TextKit 2 already re-asks for paragraphs AFTER an edit (their ranges shift), so
        // removing this changed no test. Kept on purpose: that re-asking is observed behaviour, not API.
        if typography.indent == .book, let next = nextBlock(in: textStorage, ns, after: NSMaxRange(span)) {
            span = NSUnionRange(span, next)
        }
        if span != editedRange { textStorage.edited(.editedAttributes, range: span, changeInLength: 0) }
        // EP-046 AC8: the presenter's own per-edit cost (logged only above 0.5 ms, as E1's was).
        let ms = Date().timeIntervalSince(t0) * 1000
        if ms > 0.5 { NSLog(String(format: "[SCRIVI-EDIT] present=%.1f ms (range=%d)", ms, editedRange.length)) }
    }
}

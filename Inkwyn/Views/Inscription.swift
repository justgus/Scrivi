import SwiftUI
import CoreText

// EP-065 S9 (SP-303, T-0935): each place's invitation, cut into its Ground. Rulings: docs/Sprints/Closed/Sprint-SP-303.md (Q1–Q7).
// Runes are straight because they were carved: the letters are any font's, their curves turned into a few straight strokes, so a
// translation in any script needs no font of its own.

enum Lettering {
    struct Carved { let path: Path; let size: CGSize }

    /// `words` on one line at `size`, its box's top left at zero.
    @MainActor static func carve(_ words: String, size: Double) -> Carved {
        let key = "\(size)|\(words)"
        if let c = cache[key] { return c }
        if cache.count > 200 { cache = [:] }
        let made = draw(words, size)
        cache[key] = made
        return made
    }
    @MainActor private static var cache: [String: Carved] = [:]

    private static func draw(_ words: String, _ size: Double) -> Carved {
        let base = CTFontCreateWithName("Figtree" as CFString, size, nil)
        let font = CTFontCreateCopyWithAttributes(base, size, nil, CTFontDescriptorCreateWithAttributes(
            [kCTFontVariationAttribute: [0x77676874: 550]] as CFDictionary))   // 'wght'
        // Spacing would break the joins of Arabic and its kin.
        let joined = words.unicodeScalars.contains { (0x0600...0x08FF).contains($0.value) || (0xFB50...0xFEFF).contains($0.value) }
        let line = CTLineCreateWithAttributedString(NSAttributedString(string: words, attributes: [
            NSAttributedString.Key(kCTFontAttributeName as String): font,
            NSAttributedString.Key(kCTKernAttributeName as String): joined ? 0 : size * 0.07]))
        let out = CGMutablePath()
        for run in CTLineGetGlyphRuns(line) as? [CTRun] ?? [] {
            guard let f = (CTRunGetAttributes(run) as NSDictionary)[kCTFontAttributeName] else { continue }
            let n = CTRunGetGlyphCount(run)
            var glyphs = [CGGlyph](repeating: 0, count: n), at = [CGPoint](repeating: .zero, count: n)
            CTRunGetGlyphs(run, CFRange(), &glyphs)
            CTRunGetPositions(run, CFRange(), &at)
            for i in 0..<n {
                guard let g = CTFontCreatePathForGlyph(f as! CTFont, glyphs[i], nil) else { continue }
                out.addPath(hewn(g, size * 0.034), transform: CGAffineTransform(a: 1, b: 0, c: 0, d: -1, tx: at[i].x, ty: -at[i].y))
            }
        }
        let box = out.isEmpty ? .zero : out.boundingBoxOfPath
        return Carved(path: Path(out).applying(.init(translationX: -box.minX, y: -box.minY)), size: box.size)
    }

    /// The outline in straight strokes, none further than `tol` from the curve it stands for; what was straight stays as it was.
    static func hewn(_ p: CGPath, _ tol: Double) -> CGPath {
        let out = CGMutablePath()
        var points: [CGPoint] = [], fixed: Set<Int> = [], at = CGPoint.zero
        func finish() {
            defer { points = []; fixed = [] }
            if points.count > 1, points[0] == points[points.count - 1] { points.removeLast(); if fixed.remove(points.count) != nil { fixed.insert(0) } }
            guard points.count > 2 else { return }
            let n = points.count, corners = (fixed.isEmpty ? [0, n / 4, n / 2, n * 3 / 4] : fixed).sorted()
            let ring = points[corners[0]...] + points[..<corners[0]] + [points[corners[0]]]
            let around = Array(ring), cuts = corners.map { $0 - corners[0] } + [n]
            var kept: [CGPoint] = []
            for (a, b) in zip(cuts, cuts.dropFirst()) where a < b { kept += simplified(around[a...b], tol).dropLast() }
            out.addLines(between: kept)
            out.closeSubpath()
        }
        func curve(_ f: (Double) -> CGPoint) {
            for i in 1...6 { points.append(f(Double(i) / 6)) }
            at = points[points.count - 1]
        }
        p.applyWithBlock { e in
            let q = e.pointee.points
            switch e.pointee.type {
            case .moveToPoint: finish(); at = q[0]; points = [at]
            case .addLineToPoint:
                if hypot(q[0].x - at.x, q[0].y - at.y) > tol * 2.4 { fixed.formUnion([points.count - 1, points.count]) }
                at = q[0]
                points.append(at)
            case .addQuadCurveToPoint:
                let a = at, b = q[0], c = q[1]
                curve { t in let u = 1 - t; return CGPoint(x: u * u * a.x + 2 * u * t * b.x + t * t * c.x, y: u * u * a.y + 2 * u * t * b.y + t * t * c.y) }
            case .addCurveToPoint:
                let a = at, b = q[0], c = q[1], d = q[2]
                curve { t in
                    let u = 1 - t, i = u * u * u, j = 3 * u * u * t, k = 3 * u * t * t, l = t * t * t
                    return CGPoint(x: i * a.x + j * b.x + k * c.x + l * d.x, y: i * a.y + j * b.y + k * c.y + l * d.y)
                }
            case .closeSubpath: finish()
            @unknown default: break
            }
        }
        finish()
        return out
    }

    /// Douglas–Peucker: the fewest points that stay within `tol`.
    private static func simplified(_ a: ArraySlice<CGPoint>, _ tol: Double) -> [CGPoint] {
        guard a.count > 2, let s = a.first, let e = a.last else { return Array(a) }
        let l = hypot(e.x - s.x, e.y - s.y)
        var most = 0.0, k = a.startIndex
        for i in a.indices.dropFirst().dropLast() {
            let d = l < 0.01 ? hypot(a[i].x - s.x, a[i].y - s.y) : abs((e.x - s.x) * (s.y - a[i].y) - (s.x - a[i].x) * (e.y - s.y)) / l
            if d > most { most = d; k = i }
        }
        return most <= tol ? [s, e] : simplified(a[a.startIndex...k], tol).dropLast() + simplified(a[k...], tol)
    }

    /// Two lines broken at the space nearest the middle; one when there is none.
    static func lines(_ words: String) -> [String] {
        let middle = Double(words.count) / 2
        let spaces = words.indices.filter { words[$0] == " " }
        guard let at = spaces.min(by: { abs(Double(words.distance(from: words.startIndex, to: $0)) - middle) < abs(Double(words.distance(from: words.startIndex, to: $1)) - middle) })
        else { return [words] }
        return [String(words[..<at]), String(words[words.index(after: at)...])]
    }
}

/// A place's invitation at the foot of its surface: a button without a lozenge (Q2–Q5).
struct Inscription: View {
    let words: LocalizedStringResource
    let place: Destination
    /// What the words are cut into, when it is not the paper: the Arcade's earth (Q7).
    var ground: Color? = nil
    var foot = 16.0
    /// Why it is disabled, said below it; nil: it is not (Q5).
    var reason: LocalizedStringKey? = nil
    let action: () -> Void
    @ScaledMetric(relativeTo: .largeTitle) private var typeScale = 1.0   // the writer's text size (Q3)
    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var width
    @Environment(\.verticalSizeClass) private var height
    #endif

    private var size: Double {
        #if os(iOS)
        let base = width == .compact || height == .compact ? 34.0 : 50
        #else
        let base = 50.0
        #endif
        return base * min(max(typeScale, 0.85), 1.5)
    }

    var body: some View {
        let said = String(localized: words)
        Button(action: action) { Text(said) }
            .buttonStyle(InscriptionStyle(words: said, place: place, size: size, ground: ground, reason: reason))
            .disabled(reason != nil)
            .accessibilityLabel(said)   // the words are drawn, so they are said here (Q4)
            .accessibilityHint(reason.map { Text($0) } ?? Text(verbatim: ""))
            .padding(.horizontal, 8).padding(.bottom, foot)
    }
}

private struct InscriptionStyle: ButtonStyle {
    let words: String, place: Destination, size: Double, ground: Color?, reason: LocalizedStringKey?
    func makeBody(configuration: Configuration) -> some View {
        Face(words: words, place: place, size: size, ground: ground, reason: reason, pressed: configuration.isPressed)
    }

    private struct Face: View {
        let words: String, place: Destination, size: Double, ground: Color?, reason: LocalizedStringKey?, pressed: Bool
        @State private var hovered = false

        var body: some View {
            VStack(spacing: 0) {
                ViewThatFits(in: .horizontal) {   // as large as fits, the line-work giving way before the words do; then two lines
                    art([words], 1, 70)
                    art([words], 1, 14)
                    art([words], 0.85, 14)
                    art([words], 0.7, 10)
                    art(Lettering.lines(words), 0.7, 10)
                    art(Lettering.lines(words), 0.5, 6)
                }
                if let reason {
                    Text(reason).font(.callout).multilineTextAlignment(.center).foregroundStyle(.secondary)
                        .padding(.horizontal, 10).padding(.vertical, 2)
                        .background { Capsule().fill(Destination.surface).blur(radius: 6).opacity(0.8) }
                        .accessibilityHidden(true)   // its hint says it
                }
            }
            .contentShape(Rectangle())   // the words and the line-work (Q4)
            #if os(macOS)
            .contentShape(.focusEffect, RoundedRectangle(cornerRadius: 12))
            #endif
            .onHover { hovered = $0 }
            #if os(visionOS)
            .contentShape(.hoverEffect, RoundedRectangle(cornerRadius: 12)).hoverEffect()
            #endif
        }

        private func art(_ lines: [String], _ k: Double, _ reach: Double) -> some View {
            InscriptionArt(lines: lines, place: place, size: size * k, reach: reach, ground: ground,
                           enabled: reason == nil, lit: hovered && reason == nil, pressed: pressed)
        }
    }
}

/// The words, cut in, with their place's line-work either side.
struct InscriptionArt: View {
    let lines: [String], place: Destination
    let size: Double
    /// How long the line-work's straight run is, at 44 points.
    var reach = 70.0
    var ground: Color? = nil
    var enabled = true, lit = false, pressed = false
    @Environment(\.colorScheme) private var scheme
    @Environment(\.colorSchemeContrast) private var contrast

    var body: some View {
        let carved = lines.map { Lettering.carve($0, size: size) }
        let k = size / 44, side = (48 + reach) * k, gap = size * 0.3
        let row = size * 0.95
        let widest = carved.map(\.size.width).max() ?? 0, height = row * Double(max(lines.count - 1, 0)) + size * 1.25
        Canvas { ctx, all in
            var words = Path()
            for (i, c) in carved.enumerated() {
                let y = all.height / 2 + (Double(i) - Double(lines.count - 1) / 2) * row
                words.addPath(c.path, transform: .init(translationX: (all.width - c.size.width) / 2, y: y - c.size.height / 2))
            }
            let dark = scheme == .dark, strong = contrast == .increased
            let teal = WeaveStyle.teal(dark: dark)
            let ink = strong ? (dark ? Color.white : .black) : dark ? Color(red: 0.90, green: 0.93, blue: 0.80) : Color(red: 0.30, green: 0.21, blue: 0.11)
            // What passes beneath is quieted just behind the words: in the ground's own colour, so nothing shows where there is only ground.
            let quiet = ground.map { GraphicsContext.Shading.color($0) } ?? .style(Destination.surface)
            ctx.drawLayer { l in
                l.opacity = enabled ? 0.9 : 0.6
                l.addFilter(.blur(radius: size * 0.16))
                l.fill(words, with: quiet)
                l.stroke(words, with: quiet, style: StrokeStyle(lineWidth: size * 0.3, lineJoin: .round))
            }
            let work = lineWork(k)
            for d in [1.0, -1] {
                let at = CGAffineTransform(a: d, b: 0, c: 0, d: 1, tx: all.width / 2 + d * (widest / 2 + gap), ty: all.height / 2)
                let line = StrokeStyle(lineWidth: (lit ? 2.4 : 1.7) * max(k, 0.7), lineCap: .round, lineJoin: .miter)
                ctx.stroke(work.applying(at), with: .color(teal.opacity(enabled ? 1 : 0.45)), style: line)
            }
            guard enabled else {   // not yet cut: outlined only (Q5)
                ctx.stroke(words, with: .color(ink.opacity(strong ? 1 : 0.55)), lineWidth: strong ? 1.6 : 1.1)
                return
            }
            if !pressed {   // the lit lower edge of the cut
                ctx.fill(words.applying(.init(translationX: 0, y: size * 0.034)), with: .color(.white.opacity(dark ? 0.22 : 0.9)))
            }
            let sunk = words.applying(.init(translationX: 0, y: pressed ? size * 0.034 : 0))
            ctx.fill(sunk, with: .color(ink))
            if lit { ctx.fill(sunk, with: .color(teal.opacity(pressed ? 0.8 : 0.5))) }
        }
        .padding(-size * 0.5)   // the quieting fades out past the words' own frame, never cut off
        .frame(width: widest + 2 * (gap + side), height: height)
    }

    /// To the right of the words, from x = 0; mirrored on the left. Each place's own shapes (Q2).
    private func lineWork(_ k: Double) -> Path {
        var p = Path()
        let end = 28 + reach
        func ring(_ x: Double, _ r: Double) { p.addEllipse(in: CGRect(x: x - r, y: -r, width: 2 * r, height: 2 * r)) }
        func run(_ points: (Double, Double)...) { p.addLines(points.map { CGPoint(x: $0.0, y: $0.1) }) }
        func polygon(_ n: Int, _ x: Double, _ r: Double, from: Double) {
            p.addLines((0..<n).map { i in let a = from + 2 * .pi * Double(i) / Double(n); return CGPoint(x: x + r * cos(a), y: r * sin(a)) })
            p.closeSubpath()
        }
        switch place {
        case .keep:   // circles
            ring(17, 11); ring(17, 5)
            run((28, 0), (end, 0)); ring(end + 3, 3)
            if reach > 40 { run((38, -6), (end - 26, -6)) }
        case .hall:   // branches
            let fork = 14 + reach * 0.55
            run((4, 0), (fork, 0), (fork + 16, -12), (end + 6, -12))
            run((fork, 0), (fork + 18, 10), (end, 10))
            run((14, 0), (26, -10)); run((20, 0), (32, 11))
            if reach > 40 { run((fork - 14, 0), (fork - 2, -12)) }
        case .arcade:   // arches
            run((6, 12), (6, -2), (13, -12), (23, -12), (30, -2), (30, 12)); run((18, 12), (18, -4))
            run((0, 12), (end + 6, 12))
        case .trunk:   // the Trunk's polygons
            polygon(5, 17, 12, from: -.pi / 2); polygon(5, 17, 6, from: -.pi / 2)
            run((29, 0), (end, 0)); polygon(4, end + 6, 6, from: 0)
        }
        return p.applying(.init(scaleX: k, y: k))
    }
}

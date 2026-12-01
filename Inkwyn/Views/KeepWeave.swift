import SwiftUI

// EP-061 S6 (SP-252 T-0733 → SP-253): the Weave's drawing — elevated teal threads that cross over and under, magenta junctions.
//
// K20: *"Celtic over-under crossings shall show a continuous lower path interrupted visually by the upper path; the upper thread
// casts a localized shadow on the lower. Maintain stable local ordering while geometry moves."* A crossing is NOT a node: nodes are
// only where paths actually connect. This renderer is what the crossing-fidelity study shows, so what the writer signs off is what
// ships (SP-252 Q7).

/// One thread: a polyline in points, closed when it is a loop.
struct WeaveThread: Sendable {
    var points: [CGPoint]
    var closed: Bool
}

/// How a crossing looks — the study's variants (SP-252 Q7: gap × shadow), in a theme's colours.
struct WeaveStyle: Sendable {
    var threadWidth = 3.0
    /// Clear space either side of the upper thread where the lower is cut. SP-252 T-0733 ruling: the NARROW gap.
    var gap = 1.2
    /// The upper thread's shadow on the lower: offset (down-right, light from the upper left), softness, strength. 0 = none.
    /// SP-252 T-0733 ruling (user, 2026-11-30: "narrow gap, long soft shadow."): the LONG soft shadow — study variant 3.
    var shadowOffset = 2.8, shadowBlur = 2.2, shadowOpacity = 0.32
    /// The whole Weave's soft shadow on the Ground beneath it (it is elevated; the Ground is inscribed — VIS-03).
    var groundShadowOffset = 1.2, groundShadowOpacity = 0.18
    var nodeRadius = 4.0
    var thread = Color(red: 0.16, green: 0.50, blue: 0.48)
    var junction = Color(red: 0.69, green: 0.19, blue: 0.44)

    static func teal(dark: Bool) -> Color { dark ? Color(red: 0.36, green: 0.72, blue: 0.67) : Color(red: 0.16, green: 0.50, blue: 0.48) }
    static func magenta(dark: Bool) -> Color { dark ? Color(red: 0.84, green: 0.40, blue: 0.62) : Color(red: 0.69, green: 0.19, blue: 0.44) }
}

enum WeaveRenderer {
    /// A crossing of two threads: where, which passes over, and each one's direction there.
    struct Crossing: Sendable {
        let point: CGPoint
        let upper: Int, lower: Int
        let upperDirection: CGVector, lowerDirection: CGVector
        /// Where it lies along the lower-numbered of its two threads (segment index + fraction) — its identity as things move.
        var along = 0.0
    }

    private struct Hit { let point: CGPoint; let a: Int, b: Int; let ta: Double, tb: Double; let da: CGVector, db: CGVector }

    /// Every crossing, each given an order: along each thread, crossings alternate over and under — the Celtic rule — taking
    /// threads in turn and keeping any order an earlier thread already set.
    ///
    /// ⚠️ K20 (*stable local ordering while geometry moves*): the order is decided ONCE, on the `base` — the Weave at rest — and a
    /// moving crossing keeps the order of the base crossing it came from. Recomputing it from the moving geometry flipped it in
    /// 13 of 50 frames in the study (a crossing sliding past a loop's start re-parities an odd loop). "Came from" is NOT the
    /// nearest: two crossings of the same threads 8 pt apart, moved 5 pt, swapped partners. It is their SEQUENCE along the thread,
    /// which smooth motion keeps (rotated, on a loop, when one passes its start). Only a crossing with no counterpart — the two
    /// threads now cross more often than at rest — is ordered afresh.
    static func crossings(_ threads: [WeaveThread], base: [Crossing]? = nil) -> [Crossing] {
        var hits: [Hit] = []
        let segs = threads.map(segments)
        for a in threads.indices {
            for b in threads.indices where b >= a {
                for (i, sa) in segs[a].enumerated() {
                    for (j, sb) in segs[b].enumerated() {
                        if a == b && (j <= i + 1 || (threads[a].closed && i == 0 && j == segs[a].count - 1)) { continue }
                        guard let (p, u, v) = intersect(sa.0, sa.1, sb.0, sb.1) else { continue }
                        hits.append(Hit(point: p, a: a, b: b, ta: Double(i) + u, tb: Double(j) + v,
                                        da: direction(sa), db: direction(sb)))
                    }
                }
            }
        }
        // Alternate along each thread in turn.
        var over = [Bool?](repeating: nil, count: hits.count)   // true: hit.a passes over hit.b
        for t in threads.indices {
            var along: [(Double, Int, Bool)] = []   // (position on t, hit, t is hit.a)
            for (k, h) in hits.enumerated() {
                if h.a == t { along.append((h.ta, k, true)) }
                if h.b == t { along.append((h.tb, k, false)) }
            }
            along.sort { $0.0 < $1.0 }
            var next = true   // t's state at its next crossing: over
            for (_, k, isA) in along {
                if let o = over[k] { next = !(isA ? o : !o) } else { over[k] = isA ? next : !next; next.toggle() }
            }
        }
        var inherited: [Int: Int] = [:]   // hit → the upper thread its base counterpart had
        if let base {
            let pairs = Set(hits.map { [min($0.a, $0.b), max($0.a, $0.b)] })
            for pair in pairs {
                let m = pair[0], length = Double(segs[m].count)
                let now = hits.indices.filter { [min(hits[$0].a, hits[$0].b), max(hits[$0].a, hits[$0].b)] == pair }
                    .sorted { position(hits[$0], on: m) < position(hits[$1], on: m) }
                let was = base.filter { [min($0.upper, $0.lower), max($0.upper, $0.lower)] == pair }.sorted { $0.along < $1.along }
                guard now.count == was.count, !now.isEmpty else { continue }
                // The rotation of the sequence that moves the crossings least (a loop's start may have been passed).
                let rotations = threads[m].closed ? Array(0..<now.count) : [0]
                let best = rotations.min { r1, r2 in
                    cost(now, was, r1, m, length, threads[m].closed, hits) < cost(now, was, r2, m, length, threads[m].closed, hits)
                } ?? 0
                for (i, k) in now.enumerated() { inherited[k] = was[(i + best) % was.count].upper }
            }
        }
        return hits.enumerated().map { k, h in
            var aOver = over[k] ?? true
            if let upper = inherited[k] { aOver = upper == h.a }
            return Crossing(point: h.point, upper: aOver ? h.a : h.b, lower: aOver ? h.b : h.a,
                            upperDirection: aOver ? h.da : h.db, lowerDirection: aOver ? h.db : h.da,
                            along: position(h, on: min(h.a, h.b)))
        }
    }

    private static func position(_ h: Hit, on thread: Int) -> Double { h.a == thread ? h.ta : h.tb }

    /// How far the crossings move if the i-th now is the (i + r)-th at rest — measured along the thread, round a loop.
    private static func cost(_ now: [Int], _ was: [Crossing], _ r: Int, _ m: Int, _ length: Double, _ closed: Bool,
                             _ hits: [Hit]) -> Double {
        now.enumerated().reduce(0) { sum, e in
            let d = abs(position(hits[e.element], on: m) - was[(e.offset + r) % was.count].along)
            return sum + (closed ? min(d, length - d) : d)
        }
    }

    /// Draws the Weave: its shadow on the Ground; each thread, cut where it passes under; the upper threads' local shadows on the
    /// lower ones; then the junction nodes.
    /// `base`: the crossings of the Weave at rest (`crossings(restingThreads)`), so the order holds while it moves.
    static func draw(_ threads: [WeaveThread], nodes: [CGPoint], style: WeaveStyle, base: [Crossing]? = nil,
                     in ctx: inout GraphicsContext) {
        let paths = threads.map(path)
        let crossings = crossings(threads, base: base)
        let stroke = StrokeStyle(lineWidth: style.threadWidth, lineCap: .round, lineJoin: .round)
        let reach = style.threadWidth * 2.5   // how far along the upper thread the cut and the shadow run
        let bounds = CGRect(x: -10_000, y: -10_000, width: 20_000, height: 20_000)

        // 1. The Weave's shadow on the Ground.
        if style.groundShadowOpacity > 0 {
            ctx.drawLayer { g in
                g.addFilter(.blur(radius: style.groundShadowOffset))
                g.translateBy(x: style.groundShadowOffset, y: style.groundShadowOffset * 1.3)
                for p in paths { g.stroke(p, with: .color(.black.opacity(style.groundShadowOpacity)), style: stroke) }
                for n in nodes { g.fill(circle(n, style.nodeRadius), with: .color(.black.opacity(style.groundShadowOpacity))) }
            }
        }
        // 2. Each thread, cut where it passes under (the upper's stroke widened by the gap, near the crossing only).
        func cut(_ c: Crossing) -> Path {
            local(c.point, c.upperDirection, reach).strokedPath(StrokeStyle(lineWidth: style.threadWidth + 2 * style.gap, lineCap: .butt))
        }
        for (t, p) in paths.enumerated() {
            let unders = crossings.filter { $0.lower == t }
            ctx.drawLayer { g in
                if !unders.isEmpty {
                    var mask = Path(bounds)
                    for c in unders { mask.addPath(cut(c)) }
                    g.clip(to: mask, style: FillStyle(eoFill: true))
                }
                g.stroke(p, with: .color(style.thread), style: stroke)
            }
        }
        // 3. Each upper thread's shadow on the lower — on the lower thread only, and never in the cut.
        if style.shadowOpacity > 0 {
            for c in crossings {
                ctx.drawLayer { g in
                    g.clip(to: local(c.point, c.lowerDirection, reach * 2).strokedPath(stroke))
                    var outside = Path(bounds); outside.addPath(cut(c))
                    g.clip(to: outside, style: FillStyle(eoFill: true))
                    g.addFilter(.blur(radius: style.shadowBlur))
                    g.translateBy(x: style.shadowOffset, y: style.shadowOffset * 1.3)
                    g.stroke(local(c.point, c.upperDirection, reach * 2), with: .color(.black.opacity(style.shadowOpacity)),
                             style: StrokeStyle(lineWidth: style.threadWidth, lineCap: .round))
                }
            }
        }
        // 4. The junctions: where paths truly connect.
        for n in nodes {
            ctx.fill(circle(n, style.nodeRadius), with: .color(style.junction))
            ctx.stroke(circle(n, style.nodeRadius), with: .color(.black.opacity(0.25)), lineWidth: 0.75)
        }
    }

    // MARK: geometry

    static func path(_ t: WeaveThread) -> Path {
        var p = Path()
        guard let first = t.points.first else { return p }
        p.move(to: first)
        for q in t.points.dropFirst() { p.addLine(to: q) }
        if t.closed { p.closeSubpath() }
        return p
    }

    private static func segments(_ t: WeaveThread) -> [(CGPoint, CGPoint)] {
        var s = zip(t.points, t.points.dropFirst()).map { ($0, $1) }
        if t.closed, let a = t.points.last, let b = t.points.first { s.append((a, b)) }
        return s
    }

    private static func direction(_ s: (CGPoint, CGPoint)) -> CGVector {
        let dx = s.1.x - s.0.x, dy = s.1.y - s.0.y, l = max(hypot(dx, dy), 1e-9)
        return CGVector(dx: dx / l, dy: dy / l)
    }

    private static func intersect(_ p: CGPoint, _ p2: CGPoint, _ q: CGPoint, _ q2: CGPoint) -> (CGPoint, Double, Double)? {
        let r = CGVector(dx: p2.x - p.x, dy: p2.y - p.y), s = CGVector(dx: q2.x - q.x, dy: q2.y - q.y)
        let den = r.dx * s.dy - r.dy * s.dx
        guard abs(den) > 1e-9 else { return nil }
        let u = ((q.x - p.x) * s.dy - (q.y - p.y) * s.dx) / den
        let v = ((q.x - p.x) * r.dy - (q.y - p.y) * r.dx) / den
        guard u >= 0, u < 1, v >= 0, v < 1 else { return nil }
        return (CGPoint(x: p.x + u * r.dx, y: p.y + u * r.dy), u, v)
    }

    private static func local(_ at: CGPoint, _ d: CGVector, _ half: Double) -> Path {
        var p = Path()
        p.move(to: CGPoint(x: at.x - d.dx * half, y: at.y - d.dy * half))
        p.addLine(to: CGPoint(x: at.x + d.dx * half, y: at.y + d.dy * half))
        return p
    }

    private static func circle(_ c: CGPoint, _ r: Double) -> Path { Path(ellipseIn: CGRect(x: c.x - r, y: c.y - r, width: 2 * r, height: 2 * r)) }
}

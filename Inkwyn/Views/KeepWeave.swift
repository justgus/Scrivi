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
    /// The Awakening (SP-253, R2-Q2): `drawn` 0…1 traces each thread from its start; `bloom` 0…1 grows the nodes, last.
    static func draw(_ threads: [WeaveThread], nodes: [CGPoint], style: WeaveStyle, base: [Crossing]? = nil,
                     drawn: Double = 1, bloom: Double = 1, in ctx: inout GraphicsContext) {
        guard drawn > 0 else { return }
        let paths = threads.map { drawn < 1 ? path($0).trimmedPath(from: 0, to: drawn) : path($0) }
        // A thread meeting another AT a node is joined there, not crossing it (K20: nodes only where paths connect).
        let crossings = crossings(threads, base: base).filter { c in !nodes.contains { hypot($0.x - c.point.x, $0.y - c.point.y) < 1 } }
        let stroke = StrokeStyle(lineWidth: style.threadWidth, lineCap: .round, lineJoin: .round)
        let reach = style.threadWidth * 2.5   // how far along the upper thread the cut and the shadow run
        let bounds = CGRect(x: -10_000, y: -10_000, width: 20_000, height: 20_000)

        // 1. The Weave's shadow on the Ground.
        if style.groundShadowOpacity > 0 {
            ctx.drawLayer { g in
                g.addFilter(.blur(radius: style.groundShadowOffset))
                g.translateBy(x: style.groundShadowOffset, y: style.groundShadowOffset * 1.3)
                for p in paths { g.stroke(p, with: .color(.black.opacity(style.groundShadowOpacity)), style: stroke) }
                for n in nodes where bloom > 0 { g.fill(circle(n, style.nodeRadius * bloom), with: .color(.black.opacity(style.groundShadowOpacity))) }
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
        if style.shadowOpacity > 0 && drawn >= 1 {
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
        for n in nodes where bloom > 0 {
            ctx.fill(circle(n, style.nodeRadius * bloom), with: .color(style.junction))
            ctx.stroke(circle(n, style.nodeRadius * bloom), with: .color(.black.opacity(0.25)), lineWidth: 0.75)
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

// SP-253 (T-0737/T-0738): the core's Weave placed on a surface and moved by its field.
extension WeaveRenderer {
    /// The threads and nodes in points at `time`. The core's x, y are fractions of a square on the surface's LONGER side, centred
    /// (so a 45° run stays 45°); `activity` scales the motion (Still 0, Calm 1, Lively more). Points at the same place move
    /// together, so a node stays joined.
    /// `push` (T-0739): a displacement in points for a point already placed — the hand's disturbance.
    static func layout(_ w: KeepWeave, size: CGSize, time: Double, activity: Double = 1,
                       push: ((CGPoint) -> CGVector)? = nil) -> (threads: [WeaveThread], nodes: [CGPoint]) {
        let side = max(size.width, size.height)
        let ox = (size.width - side) / 2, oy = (size.height - side) / 2
        func place(_ x: Double, _ y: Double) -> CGPoint {
            var dx = 0.0, dy = 0.0
            for m in w.motion {
                let s = sin(m.kx * x + m.ky * y + 2 * .pi * time / m.period + m.phase) * activity
                dx += m.ax * s; dy += m.ay * s
            }
            let q = CGPoint(x: ox + (x + dx) * side, y: oy + (y + dy) * side)
            guard let push else { return q }
            let d = push(q)
            return CGPoint(x: q.x + d.dx, y: q.y + d.dy)
        }
        let threads = w.paths.map { p in
            WeaveThread(points: stride(from: 0, to: p.points.count - 1, by: 2).map { place(p.points[$0], p.points[$0 + 1]) }, closed: p.closed)
        }
        return (threads, w.nodes.map { place($0.x, $0.y) })
    }
}

extension WeaveRenderer {
    /// The Keep's Weave at `time` (T-0738): moved by its field, its crossings ordered from the Weave at rest so they never flip
    /// (K20); `opacity` fades it during a recomposition.
    /// `touches` (T-0739): where the hand disturbs it, in points, each with how far it pushes now (points); `reach` how far a
    /// disturbance spreads — about a Folio. Each thread bulges away from a touch, smoothly, nothing within it springing back
    /// (the amounts come from `KeepModel.WeaveTouch.envelope`); a node near a touch carries a weaker share along the paths it
    /// joins to their other nodes (K20: connected junction propagation, not incidental crossings).
    static func draw(_ w: KeepWeave, time: Double, activity: Double, dark: Bool, size: CGSize, opacity: Double = 1,
                     drawn: Double = 1, bloom: Double = 1, touches: [(at: CGPoint, amount: Double)] = [], reach: Double = 200,
                     in ctx: inout GraphicsContext) {
        guard opacity > 0.01 else { return }
        let rest = layout(w, size: size, time: 0, activity: 0)
        let sources = touches.isEmpty ? [] : propagated(touches, nodes: rest.nodes, joins: w.nodes.map { Set($0.paths.map(Int.init)) }, reach: reach)
        let push: ((CGPoint) -> CGVector)? = sources.isEmpty ? nil : { p in field(p, sources, reach) }
        let now = activity == 0 && push == nil ? rest : layout(w, size: size, time: time, activity: activity, push: push)
        var style = WeaveStyle()
        style.thread = WeaveStyle.teal(dark: dark)
        style.junction = WeaveStyle.magenta(dark: dark)
        ctx.drawLayer { g in
            g.opacity = opacity
            draw(now.threads, nodes: now.nodes, style: style, base: crossings(rest.threads), drawn: drawn, bloom: bloom, in: &g)
        }
    }
}

/// Settings ▸ Keep ▸ Weave Density (SP-253 Q2): never the number of works.
enum WeaveDensity: String, CaseIterable, Identifiable, Sendable {
    case sparse, normal, dense
    var id: String { rawValue }
    var name: String { rawValue.capitalized }
}

// T-0739: the hand's disturbance as a field.
extension WeaveRenderer {
    /// Away from each source, strongest at ~0.7 of `reach`, nothing at the source itself and nothing far off — smooth everywhere.
    static func field(_ p: CGPoint, _ sources: [(at: CGPoint, amount: Double)], _ reach: Double) -> CGVector {
        var d = CGVector.zero
        for s in sources where s.amount > 0.01 {
            let vx = (p.x - s.at.x) / reach, vy = (p.y - s.at.y) / reach, f = s.amount * exp(-(vx * vx + vy * vy)) * 1.65
            d.dx += vx * f; d.dy += vy * f
        }
        return d
    }

    /// The touches, plus a share (0.4) at every node joined — by a path — to a node within reach of a touch.
    static func propagated(_ touches: [(at: CGPoint, amount: Double)], nodes: [CGPoint], joins: [Set<Int>],
                           reach: Double) -> [(at: CGPoint, amount: Double)] {
        var out = touches
        for t in touches {
            let near = nodes.indices.filter { hypot(nodes[$0].x - t.at.x, nodes[$0].y - t.at.y) < reach }
            let paths = near.reduce(into: Set<Int>()) { $0.formUnion(joins[$1]) }
            for i in nodes.indices where !near.contains(i) && !joins[i].isDisjoint(with: paths) {
                out.append((nodes[i], t.amount * 0.4))
            }
        }
        return out
    }
}

/// Settings ▸ Keep ▸ Weave Responsiveness (SP-253 Q6): how far the Weave answers the hand.
enum WeaveResponsiveness: String, CaseIterable, Identifiable, Sendable {
    case off, gentle, lively
    var id: String { rawValue }
    var name: String { rawValue.capitalized }
    /// The push at a touch's peak, in points.
    var amplitude: Double { switch self { case .off: 0; case .gentle: 5; case .lively: 11 } }
}

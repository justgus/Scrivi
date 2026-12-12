import SwiftUI
#if os(macOS)
import AppKit
#endif

// EP-063 S5a (SP-265, T-0790): Yggdrasil drawn — H13.9–H13.14. The core makes the tree and the season (`scrivi_hall_tree`,
// `scrivi_hall_season`); this draws them: tapering roots, trunk and branches with bark, and each leaf, bud and blossom at its own
// site, reading the season exactly as `ScriviCore/src/hall/HallTree.hpp` says. Flat: it is the Hall's Ground (Q5) — no shadow of
// its own, never answering a tap. Whole and undistorted at any size (AC-H08): the tree's bounds aspect-fit the space.
// S5b (SP-266): the breeze turns each limb's frame by its own sway, carrying its children (`frames(_:sway:)`); loose leaves and
// petals leave their own sites; a Tell's awakening rises through the tree — all held in `TreeMotion`, drawn by `HallTreeLayer`.
// Also here: the Hall's Ground that shows it (T-0791, `HallGroundLayer`) and Settings ▸ Hall (T-0792, `HallSettingsView`).

/// How the tree is drawn — Settings ▸ Hall ▸ Tree Prominence (Q10), in the theme.
struct TreeStyle: Sendable {
    enum Prominence: String, CaseIterable, Identifiable, Sendable {
        case subtle, normal, bold
        var id: String { rawValue }
        var name: String { rawValue.capitalized }
        /// Less translucent than first built (user, 2026-12-05: *"a little less alpha channel and some better blending"*).
        var opacity: Double { switch self { case .subtle: 0.55; case .normal: 0.8; case .bold: 0.95 } }
    }
    var prominence = Prominence.normal
    var dark = false
}

enum TreeRenderer {
    /// A limb's frame at rest: its base and how far it is turned from straight up.
    struct Frame { var x: Double, y: Double, turn: Double }

    /// Every limb's frame, parents first (HallTree.hpp: a child's frame is its parent's at `at`, turned by the tangent there and
    /// its own angle).
    /// `sway` (SP-266 Q2): an extra turn for limb `i` — the breeze's — carried by every child, twig, leaf and blossom.
    static func frames(_ tree: HallTree, sway: ((Int) -> Double)? = nil) -> [Frame] {
        var f: [Frame] = []
        f.reserveCapacity(tree.limbs.count)
        for l in tree.limbs {
            guard l.parent >= 0, l.parent < f.count else {
                // A root grows from the trunk's flared foot on its own side, not from the foot's centre point (HallTree.hpp).
                f.append(Frame(x: l.root ? sin(l.angle) * rootOffset(tree) : 0, y: 0, turn: l.angle))
                continue
            }
            let p = tree.limbs[l.parent], pf = f[l.parent]
            let lx = p.curve * p.length * l.at * l.at, ly = -p.length * l.at
            let c = cos(pf.turn), s = sin(pf.turn)
            f.append(Frame(x: pf.x + lx * c - ly * s, y: pf.y + lx * s + ly * c,
                           turn: pf.turn + atan(2 * p.curve * l.at) + l.angle + (sway?(f.count) ?? 0)))
        }
        return f
    }

    /// Half the trunk's width at its flared foot.
    static func footHalf(_ tree: HallTree) -> Double { (tree.limbs.first { $0.parent < 0 && !$0.root }?.width ?? 0) / 2 * 1.7 }

    /// How far from the foot's centre a root begins: most of the trunk's flared half-width.
    static func rootOffset(_ tree: HallTree) -> Double {
        footHalf(tree) * 0.45
    }

    /// How the tree's bounds sit in `size`: whole, centred, a margin round it.
    static func fit(_ b: HallTree.Bounds, in size: CGSize, margin: Double = 0.05) -> CGAffineTransform {
        let w = b.maxX - b.minX, h = b.maxY - b.minY
        guard w > 0, h > 0, size.width > 0, size.height > 0 else { return .identity }
        let k = min(size.width * (1 - 2 * margin) / w, size.height * (1 - 2 * margin) / h)
        return CGAffineTransform(translationX: (size.width - w * k) / 2 - b.minX * k, y: (size.height - h * k) / 2 - b.minY * k)
            .scaledBy(x: k, y: k)
    }

    /// `motion` (SP-266): the breeze, the fall and the awakening at `time` (elapsed seconds); without a time the tree is at rest,
    /// less whatever has let go of it.
    @MainActor static func draw(_ tree: HallTree, season: HallSeason, style: TreeStyle, size: CGSize, motion: TreeMotion? = nil,
                                time moment: Double? = nil, in ctx: inout GraphicsContext) {
        let time = moment ?? 0
        // The roots begin `rootOffset` out from the foot, so their ends lie that much further out than the core's bounds.
        let o = rootOffset(tree), tb = tree.bounds
        let fit = fit(HallTree.Bounds(minX: tb.minX - o, minY: tb.minY, maxX: tb.maxX + o, maxY: tb.maxY), in: size)
        let k = fit.a   // tree units → points
        let gust = moment.flatMap { motion?.breeze.gust(at: $0) }
        let awake = moment.flatMap { motion?.awakening(at: $0) }   // 0…1+ through the awakening, or nil
        let f = moment == nil ? frames(tree) : motion.map { m in frames(tree, sway: { m.sway($0, time: time, gust: gust, awake: awake) }) } ?? frames(tree)
        let ink = Palette(dark: style.dark)
        // One layer, its opacity applied once: overlapping wood and leaves blend as one tree, never darker where a branch meets
        // its parent (user, 2026-12-05: per-shape translucency read *"like a child's picture … pasting branches onto the trunk"*).
        ctx.opacity = style.prominence.opacity
        ctx.drawLayer { ctx in

        // Roots, then the trunk and branches: each a tapering outline round its curve, its bark inside it.
        // A branch is never wider than its parent where it leaves it: no shoulder where the leader meets the trunk's top.
        func cap(_ l: HallTree.Limb) -> Double {
            guard l.parent >= 0, l.parent < tree.limbs.count else { return .infinity }
            let p = tree.limbs[l.parent]
            return p.width * (1 - l.at * (1 - p.tip))
        }
        // All the wood first, then all the grain: a branch's grain never lies over its parent's (they would read as pasted on).
        // The foot: a low mound of the same wood where the trunk sinks into its roots, so the two are one mass with a curved edge.
        // Each limb, and the strand by which it grows out of its parent (user, 2026-12-05: *"they must become the trunk just as
        // the trunk must become the branches"*) — one wood, one colour, so nothing reads as attached.
        let trunk = tree.limbs.firstIndex { $0.parent < 0 && !$0.root }
        let strands: [Strand?] = tree.limbs.indices.map { i in
            tree.limbs[i].width * k > 1.5 ? strand(i, tree, f, trunk: trunk, cap: cap(tree.limbs[i])) : nil
        }
        for pass in [true, false] {
            for (i, l) in tree.limbs.enumerated() where l.root == pass {
                if let st = strands[i] { ctx.fill(st.outline().applying(fit), with: .color(ink.bark)) }
                ctx.fill(limbOutline(l, f[i], steps: l.width * k > 6 ? 14 : 6, cap: cap(l)).applying(fit), with: .color(ink.bark))
            }
        }
        // SP-266 Q6: the awakening's light, rising from the roots' tips through the trunk and out along the branches.
        if let m = motion, let a = awake {
            for (i, l) in tree.limbs.enumerated() {
                let g = m.glow(m.rank[i], a)
                guard g > 0.02 else { continue }
                if let st = strands[i] { ctx.fill(st.outline().applying(fit), with: .color(ink.glow.opacity(g * 0.5))) }
                ctx.fill(limbOutline(l, f[i], steps: 6, cap: cap(l)).applying(fit), with: .color(ink.glow.opacity(g * 0.5)))
            }
        }
        // The grain, after all the wood: each line runs up its strand from inside the parent and on along the limb.
        for (i, l) in tree.limbs.enumerated() where l.width * k > 3 {
            // A branch's own grain begins where it clears its parent; inside the parent its strand carries the grain.
            let c = cap(l), from = c.isFinite ? min(0.5, c / 2 / max(l.length, 1)) : 0
            var grain = Path()
            for (j, v) in l.bark.enumerated() {
                if let st = strands[i] { grain.addPath(st.line(offset: v)) }
                grain.addPath(barkLine(l, f[i], offset: v, j: j, from: from, cap: c))
            }
            ctx.stroke(grain.applying(fit), with: .color(ink.grain), lineWidth: max(0.6, min(1.8, l.width * k * 0.045)))
        }

        // The sites, each reading the season itself (HallTree.hpp) — and, in motion, fluttering, glowing, letting go (SP-266).
        let s = tree.sites
        for i in s.emerge.indices {
            let li = Int(s.limb[i])
            guard li >= 0, li < tree.limbs.count else { continue }
            let l = tree.limbs[li], fr = f[li], u = s.at[i]
            let c = cos(fr.turn), sn = sin(fr.turn)
            let lx: Double = l.curve * l.length * u * u, ly: Double = -l.length * u
            let px: Double = fr.x + lx * c - ly * sn, py: Double = fr.y + lx * sn + ly * c
            var turn: Double = fr.turn + atan(2 * l.curve * u) + s.angle[i]
            var g = 0.0   // the awakening's light here
            if let m = motion {
                if let a = awake { g = m.glow(min(0.95, m.rank[li] + 0.12), a) }
                turn += m.flutter(i, limb: li, time: time, gust: gust, glow: g)
            }
            let place = CGAffineTransform(translationX: px, y: py).rotated(by: turn).concatenating(fit)
            let out = s.emerge[i] < season.leafOut && season.fall < s.drop[i]
            if out, !(motion?.fallen.contains(i) ?? false) {
                let early: Double = season.leafOut - s.emerge[i]
                let grown: Double = min(1.0, 0.45 + early * 5.0) * s.size[i]
                let lag: Double = (season.turn - s.turn[i]) / 0.25
                let turned: Double = min(max(lag, 0.0), 1.0)
                let colour = ink.leaf(shade: s.shade[i], hue: s.hue[i], turned: turned, glow: g > 0.02 ? g * 0.4 : 0)
                // SP-266 Q4: a loose leaf lets go of its own site when its moment comes, and falls.
                if let m = motion, m.lets(leaf: i, limb: li, time: time, gust: gust, awake: awake) {
                    m.detach(i, petal: false, x: px, y: py, turn: turn, size: grown, colour: colour, time: time, gust: gust)
                } else {
                    let leaf = leafPath(grown).applying(place)
                    ctx.fill(leaf, with: .color(colour))
                    if grown * k > 5 {
                        ctx.stroke(leaf, with: .color(ink.leafEdge), lineWidth: 0.45)
                        ctx.stroke(midrib(grown).applying(place), with: .color(ink.vein), lineWidth: 0.4)
                    }
                }
            } else if s.emerge[i] < season.bud && s.emerge[i] >= season.leafOut {
                let b = s.size[i] * 0.28
                ctx.fill(Path(ellipseIn: CGRect(x: -b * 0.45, y: -b * 1.6, width: b * 0.9, height: b * 1.6)).applying(place),
                         with: .color(g > 0.02 ? ink.bud.mix(with: ink.glow, by: g * 0.6) : ink.bud))
            }
            if s.blossom[i] < season.blossom, !(motion?.shed.contains(i) ?? false) {
                let r = (2.6 + s.size[i] * 0.17) * (1 + g * 0.15)
                // SP-266 Q4: a blossom about to close sheds its five petals; Q6: the awakening loosens a few single petals.
                if let m = motion, m.sheds(i, limb: li, time: time, gust: gust) {
                    for j in 0..<5 {
                        let a = Double(j) * 2 * .pi / 5 + s.hue[i] * 6.283
                        m.detach(i, petal: true, x: px + sin(a) * r, y: py - cos(a) * r, turn: a, size: r, colour: ink.petal, time: time, gust: gust)
                    }
                    continue
                }
                if let m = motion, let a = awake, m.loosens(petal: i, glow: g, awake: a) {
                    m.detach(i, petal: true, x: px, y: py, turn: s.hue[i] * 6.283, size: r, colour: ink.petal, time: time, gust: gust, keep: true)
                }
                let at = CGAffineTransform(translationX: px, y: py).rotated(by: s.hue[i] * 6.283).concatenating(fit)
                var petals = Path()
                for j in 0..<5 {
                    let a = Double(j) * 2 * .pi / 5
                    petals.addPath(Path(ellipseIn: CGRect(x: -r * 0.62, y: -r * 1.8, width: r * 1.24, height: r * 1.9))
                        .applying(CGAffineTransform(rotationAngle: a)))
                }
                ctx.fill(petals.applying(at), with: .color(g > 0.02 ? ink.petal.mix(with: ink.glow, by: g * 0.4) : ink.petal))
                if r * k > 2.5 { ctx.stroke(petals.applying(at), with: .color(ink.petalEdge), lineWidth: 0.45) }
                ctx.fill(Path(ellipseIn: CGRect(x: -r * 0.38, y: -r * 0.38, width: r * 0.76, height: r * 0.76)).applying(at),
                         with: .color(ink.pistil))
            }
        }
        // SP-266 Q4: what has let go, falling — drifting with the wind, tumbling, fading among the roots; inside the tree's bounds.
        if let m = motion, moment != nil {
            for fl in m.flights {
                guard let pos = m.position(fl, time: time) else { continue }
                let place = CGAffineTransform(translationX: pos.x, y: pos.y).rotated(by: pos.turn).concatenating(fit)
                let shape = fl.petal
                    ? Path(ellipseIn: CGRect(x: -fl.size * 0.62, y: -fl.size * 1.8, width: fl.size * 1.24, height: fl.size * 1.9))
                    : leafPath(fl.size)
                ctx.fill(shape.applying(place), with: .color(fl.colour.opacity(pos.opacity)))
            }
        }
        }
        ctx.opacity = 1
    }

    // MARK: — Shapes, in tree units

    /// How a limb grows out of its parent: a curved, tapering band that starts INSIDE the parent — part way across it, running
    /// along it — and bends into the limb's base along the limb's own direction. A root's grows down out of the trunk.
    struct Strand {
        let s: CGPoint, c1: CGPoint, c2: CGPoint, e: CGPoint
        let w0: Double, w1: Double   // half-widths at its start and its end
        var root = false

        func at(_ t: Double) -> (p: CGPoint, n: CGVector, w: Double) {
            let u = 1 - t
            let p = CGPoint(x: u * u * u * s.x + 3 * u * u * t * c1.x + 3 * u * t * t * c2.x + t * t * t * e.x,
                            y: u * u * u * s.y + 3 * u * u * t * c1.y + 3 * u * t * t * c2.y + t * t * t * e.y)
            let dx = 3 * u * u * (c1.x - s.x) + 6 * u * t * (c2.x - c1.x) + 3 * t * t * (e.x - c2.x)
            let dy = 3 * u * u * (c1.y - s.y) + 6 * u * t * (c2.y - c1.y) + 3 * t * t * (e.y - c2.y)
            let len = max(hypot(dx, dy), 1e-9)
            // eased, so the band swells smoothly from its start to the limb's base
            let q = t * t * (3 - 2 * t)
            return (p, CGVector(dx: dy / len, dy: -dx / len), w0 + (w1 - w0) * q)
        }

        func outline(steps: Int = 12) -> Path {
            let ts = (0...steps).map { Double($0) / Double(steps) }
            let left = ts.map { t -> CGPoint in let a = at(t); return CGPoint(x: a.p.x - a.n.dx * a.w, y: a.p.y - a.n.dy * a.w) }
            let right = ts.reversed().map { t -> CGPoint in let a = at(t); return CGPoint(x: a.p.x + a.n.dx * a.w, y: a.p.y + a.n.dy * a.w) }
            var p = Path()
            p.move(to: left[0])
            TreeRenderer.smooth(left, into: &p)
            p.addLine(to: right[0])   // across the limb's base: always inside the limb's own rounded base
            TreeRenderer.smooth(right, into: &p)
            p.addQuadCurve(to: left[0], control: s)   // its start, rounded, inside the parent
            p.closeSubpath()
            return p
        }

        /// A grain line along it, `offset` (0–1) across it — the same offsets as the limb's, so the line runs on into the limb.
        /// Each line begins at its own place part way along (from its offset), so the lines thin out into the parent's grain
        /// rather than all starting on one edge.
        func line(offset v: Double, steps: Int = 10) -> Path {
            // A root's lines reach well up into the trunk; a branch's begin only as it leaves its parent (no hooks across it).
            let from = (root ? 0.45 : 0.72) + (root ? 0.4 : 0.2) * (v * 7.31).truncatingRemainder(dividingBy: 1)
            let pts = (0...steps).map { i -> CGPoint in
                let a = at(from + (1 - from) * Double(i) / Double(steps)), side = (v - 0.5) * 2 * 0.9 * a.w
                return CGPoint(x: a.p.x + a.n.dx * side, y: a.p.y + a.n.dy * side)
            }
            var p = Path()
            p.move(to: pts[0])
            TreeRenderer.smooth(pts, into: &p)
            return p
        }
    }

    private static func strand(_ i: Int, _ tree: HallTree, _ f: [Frame], trunk: Int?, cap: Double) -> Strand? {
        let l = tree.limbs[i]
        // The parent it grows out of, where on it the strand starts, which way the strand runs there, and on which side.
        let pi: Int, startU: Double, along: Double, side: Double
        if l.parent >= 0, l.parent < tree.limbs.count {
            pi = l.parent
            let p = tree.limbs[pi]
            startU = max(0, l.at - min(l.at, 3 * half(l, u: 0, cap: cap) / max(p.length, 1)))
            along = 1
            side = l.angle >= 0 ? 1 : -1
        } else if l.root, let t = trunk {
            pi = t
            startU = min(0.3, 2.2 * footHalf(tree) / max(tree.limbs[t].length, 1))
            along = -1   // down the trunk, into the ground
            side = sin(l.angle) >= 0 ? 1 : -1
        } else {
            return nil
        }
        let p = tree.limbs[pi], pf = f[pi]
        let ph = half(p, u: startU, cap: self.cap(p, tree))
        let start = point(p, pf, u: startU, side: side * (l.root ? 0.3 : 0.15), cap: self.cap(p, tree))
        let pturn = pf.turn + atan(2 * p.curve * startU)
        let dirS = CGVector(dx: sin(pturn) * along, dy: -cos(pturn) * along)
        let fr = f[i], end = CGPoint(x: fr.x, y: fr.y)
        let dirE = CGVector(dx: sin(fr.turn), dy: -cos(fr.turn))
        let d = hypot(end.x - start.x, end.y - start.y)
        guard d > 1e-6 else { return nil }
        let w1 = half(l, u: 0, cap: cap)
        let lead = l.root ? 0.55 : 0.4   // a branch turns out sooner, so its band never bulges past its parent's edge
        return Strand(s: start, c1: CGPoint(x: start.x + dirS.dx * d * lead, y: start.y + dirS.dy * d * lead),
                      c2: CGPoint(x: end.x - dirE.dx * d * 0.45, y: end.y - dirE.dy * d * 0.45), e: end,
                      w0: min(w1 * 1.1, ph * (l.root ? 0.6 : 0.5)), w1: w1, root: l.root)
    }

    /// A limb's parent's width where the limb leaves it (`.infinity` for the trunk and the roots).
    private static func cap(_ l: HallTree.Limb, _ tree: HallTree) -> Double {
        guard l.parent >= 0, l.parent < tree.limbs.count else { return .infinity }
        let p = tree.limbs[l.parent]
        return p.width * (1 - l.at * (1 - p.tip))
    }

    /// A point along a limb, `side` (−1…1) across its width there, in the tree's frame.
    private static func point(_ l: HallTree.Limb, _ f: Frame, u: Double, side: Double, cap: Double = .infinity) -> CGPoint {
        // The trunk flares into its roots, and each root swells where it leaves the trunk.
        let w = half(l, u: u, cap: cap)
        let lx = l.curve * l.length * u * u + side * w, ly = -l.length * u
        let c = cos(f.turn), s = sin(f.turn)
        return CGPoint(x: f.x + lx * c - ly * s, y: f.y + lx * s + ly * c)
    }

    /// Half a limb's width at `u`. The trunk flares into its roots and each root swells where it leaves the trunk; a branch
    /// swells into a collar where it leaves its parent — but never wider there than its parent (`cap`), so no shoulder.
    private static func half(_ l: HallTree.Limb, u: Double, cap: Double) -> Double {
        let reach: Double = l.parent < 0 ? (l.root ? 0.25 : 0.22) : 0.14
        let near: Double = max(0, reach - max(u, 0)) / reach
        let swell: Double = l.parent < 0 ? (l.root ? 0.6 : 0.3) : 0.5   // the roots' strands are the trunk's buttresses
        return min(l.width * (1 - max(u, 0) * (1 - l.tip)) * (1 + near * near * swell), cap) / 2
    }

    /// A limb's outline with no straight line in it (user, 2026-12-05: *"there should be no straight lines anywhere"*): its sides
    /// smoothed through their points, its tip rounded, and its base rounded back into its parent — so a branch's base never
    /// shows as a cut, and the trunk's foot sinks into the roots instead of standing on them.
    private static func limbOutline(_ l: HallTree.Limb, _ f: Frame, steps: Int, cap: Double) -> Path {
        let us = (0...steps).map { Double($0) / Double(steps) }
        let left = us.map { point(l, f, u: $0, side: -1, cap: cap) }, right = us.reversed().map { point(l, f, u: $0, side: 1, cap: cap) }
        let len = max(l.length, 1)
        let tip = point(l, f, u: 1 + half(l, u: 1, cap: cap) * 1.6 / len, side: 0, cap: cap)
        let base = point(l, f, u: -half(l, u: 0, cap: cap) * (l.parent < 0 ? 0.6 : 1.2) / len, side: 0, cap: cap)
        var p = Path()
        p.move(to: left[0])
        smooth(left, into: &p)
        p.addQuadCurve(to: right[0], control: tip)
        smooth(right, into: &p)
        p.addQuadCurve(to: left[0], control: base)
        p.closeSubpath()
        return p
    }

    /// Continues `p` (at `pts[0]`) through `pts` as quadratic curves via their midpoints, ending at the last point.
    static func smooth(_ pts: [CGPoint], into p: inout Path) {
        guard pts.count > 2 else { pts.dropFirst().forEach { p.addLine(to: $0) }; return }
        for i in 1..<(pts.count - 1) {
            p.addQuadCurve(to: CGPoint(x: (pts[i].x + pts[i + 1].x) / 2, y: (pts[i].y + pts[i + 1].y) / 2), control: pts[i])
        }
        p.addLine(to: pts[pts.count - 1])
    }

    /// A grain line along the limb, `offset` (0–1) across it, wavering (the study's bark).
    private static func barkLine(_ l: HallTree.Limb, _ f: Frame, offset v: Double, j: Int, from: Double = 0, cap: Double = .infinity) -> Path {
        let pts = (0...12).map { i -> CGPoint in
            let u = from + Double(i) / 12 * (0.92 - from)
            return point(l, f, u: u, side: (v - 0.5) * 2 * 0.9 + sin(u * 14 + Double(j)) * 0.07, cap: cap)
        }
        var p = Path()
        p.move(to: pts[0])
        smooth(pts, into: &p)
        return p
    }

    /// A leaf from its stalk (the origin) outward along −y.
    private static func leafPath(_ s: Double) -> Path {
        var p = Path()
        p.move(to: .zero)
        p.addQuadCurve(to: CGPoint(x: 0, y: -s * 2), control: CGPoint(x: -s * 0.78, y: -s * 0.8))
        p.addQuadCurve(to: .zero, control: CGPoint(x: s * 0.78, y: -s * 0.8))
        return p
    }

    private static func midrib(_ s: Double) -> Path {
        var p = Path()
        p.move(to: .zero); p.addLine(to: CGPoint(x: 0, y: -s * 1.8))
        p.move(to: CGPoint(x: 0, y: -s * 0.6)); p.addLine(to: CGPoint(x: -s * 0.3, y: -s))
        p.move(to: CGPoint(x: 0, y: -s)); p.addLine(to: CGPoint(x: s * 0.25, y: -s * 1.35))
        return p
    }

    /// The tree's colours on parchment and on the forest green.
    struct Palette {
        let dark: Bool
        var bark: Color { dark ? Color(red: 0.63, green: 0.55, blue: 0.42) : Color(red: 0.55, green: 0.44, blue: 0.30) }
        /// Stronger than first built (user, 2026-12-05: *"the bark lines are almost invisible"*).
        var grain: Color { dark ? Color(red: 0.34, green: 0.27, blue: 0.19).opacity(0.85) : Color(red: 0.30, green: 0.22, blue: 0.14).opacity(0.8) }
        var leafEdge: Color { Color(red: 0.32, green: 0.39, blue: 0.27).opacity(0.5) }
        var vein: Color { Color(red: 0.89, green: 0.86, blue: 0.67).opacity(0.55) }
        var bud: Color { Color(red: 0.55, green: 0.36, blue: 0.30) }
        var petal: Color { Color(red: 0.93, green: 0.82, blue: 0.80) }
        var petalEdge: Color { Color(red: 0.73, green: 0.56, blue: 0.54) }
        var pistil: Color { Color(red: 0.77, green: 0.63, blue: 0.35) }
        /// SP-266 Q6: the awakening's warm light.
        var glow: Color { dark ? Color(red: 1.0, green: 0.92, blue: 0.62) : Color(red: 0.98, green: 0.84, blue: 0.46) }

        /// Its own green (`shade`), turning to its own autumn colour (`hue`: gold, copper, red, russet, a late yellow-green).
        func leaf(shade: Double, hue: Double, turned: Double, glow: Double = 0) -> Color {
            let green = mix((0.41, 0.52, 0.27), (0.60, 0.66, 0.40), shade)
            let autumn: [(Double, Double, Double)] = [(0.82, 0.66, 0.29), (0.77, 0.47, 0.22), (0.69, 0.25, 0.17),
                                                      (0.55, 0.29, 0.16), (0.67, 0.63, 0.27)]
            let x = hue * Double(autumn.count - 1), i = min(Int(x), autumn.count - 2)
            let a = mix(autumn[i], autumn[i + 1], x - Double(i))
            var c = mix(green, a, turned)
            if glow > 0 { c = mix(c, dark ? (1.0, 0.92, 0.62) : (0.98, 0.84, 0.46), glow) }
            return Color(red: c.0, green: c.1, blue: c.2)
        }

        private func mix(_ a: (Double, Double, Double), _ b: (Double, Double, Double), _ t: Double) -> (Double, Double, Double) {
            (a.0 + (b.0 - a.0) * t, a.1 + (b.1 - a.1) * t, a.2 + (b.2 - a.2) * t)
        }
    }
}

// MARK: — The breeze (SP-266, T-0793)

/// Q3: the breeze, on elapsed visible time — never the date. Time is cut into slots, and each slot's own hash says whether a gust
/// comes in it, when, for how long, how strongly and which way: the gust at any moment is a function of the moment, so nothing is
/// stored and nothing runs while the Hall is hidden.
struct Breeze: Sendable, Equatable {
    /// Ambient Activity's scale: Still 0, Calm 1, Lively 2.5 (`GroundActivity`). Rest and Reduce Motion pass 0.
    var activity: Double
    /// Winter: most slots pass in stillness, and a gust is a brief shiver of the bare twigs (§4.3).
    var bare = false
    /// `SCRIVI_HALL_BREEZE=often` (Q12): a gust in every eight seconds, for judging the motion. Never a user setting.
    var often = false

    struct Gust: Sendable, Equatable {
        var start: Double, duration: Double, strength: Double, direction: Double
        var shiver: Bool
        var end: Double { start + duration }
    }

    /// Seconds between gusts' slots: Calm about one a minute or two, Lively one in half a minute.
    var slot: Double { often ? 8 : activity > 1 ? 30 : 80 }

    func gust(in n: Int) -> Gust? {
        guard activity > 0 else { return nil }
        var r = Self.hash(UInt64(bitPattern: Int64(n)) ^ 0x5EED_B4EE_2E)
        func next() -> Double { r = Self.hash(r); return Self.unit(r) }
        if bare && !often && next() < 0.6 { return nil }
        let duration = bare ? 1.4 + next() * 1.2 : 3 + next() * 6
        let start = Double(n) * slot + next() * max(0, slot - duration - 0.5)
        let strength = (0.45 + 0.55 * next()) * (activity > 1 ? 1.35 : 1)
        return Gust(start: start, duration: duration, strength: strength, direction: next() < 0.5 ? -1 : 1, shiver: bare)
    }

    func gust(at t: Double) -> Gust? {
        guard let g = gust(in: Int((t / slot).rounded(.down))), t >= g.start, t < g.end + Self.crossing else { return nil }
        return g
    }

    /// The gust blowing at `t` or the next to come, within the next dozen slots.
    func next(after t: Double) -> Gust? {
        let n = Int((t / slot).rounded(.down))
        return (n...(n + 12)).lazy.compactMap { gust(in: $0) }.first { $0.end + Self.crossing > t }
    }

    /// The far side of the crown answers this much later (s): the gust travels across it.
    static let crossing = 0.8

    /// 0…1 through a gust: rises over its first third, dies away over the rest; nothing after (TU-07: no rebound).
    static func envelope(_ x: Double) -> Double {
        guard x > 0, x < 1 else { return 0 }
        let s = x < 0.3 ? x / 0.3 : 1 - (x - 0.3) / 0.7
        return s * s * (3 - 2 * s)
    }

    static func hash(_ x: UInt64) -> UInt64 {   // SplitMix64's mix
        var z = x &+ 0x9E37_79B9_7F4A_7C15
        z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
        z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
        return z ^ (z >> 31)
    }
    static func unit(_ x: UInt64) -> Double { Double(x >> 11) / Double(UInt64(1) << 53) }
}

/// A tree in motion (SP-266): the breeze over it, its awakening, and what has let go of it this showing. Held by `HallTreeLayer`
/// for one tree; never stored — a new showing starts at rest with every leaf the season holds.
@MainActor final class TreeMotion {
    let tree: HallTree
    var breeze = Breeze(activity: 0)
    /// The season a day from now: a leaf out today and gone tomorrow is LOOSE, and lets go in a gust (Q4).
    var tomorrow: HallSeason?
    var today: HallSeason?
    /// Q6: when the awakening began (elapsed seconds).
    var awakenedAt: Double?
    /// Sites whose leaf (`fallen`) or blossom (`shed`) has let go — not drawn again on this showing.
    private(set) var fallen = Set<Int>(), shed = Set<Int>()
    struct Flight { let site: Int, petal: Bool, x: Double, y: Double, turn: Double, size: Double, colour: Color
                    let start: Double, drift: Double, duration: Double }
    private(set) var flights: [Flight] = []
    /// Each limb's place across the crown at rest (−1…1), and when the awakening reaches it (0…0.75: the roots' tips first).
    let across: [Double], rank: [Double]
    /// Q5: called once when frames run over budget.
    var onPressure: (() -> Void)?
    private var costs: [Double] = []

    static let awakeningDuration = 2.4

    init(tree: HallTree) {
        self.tree = tree
        let f = TreeRenderer.frames(tree)
        let half = max(-tree.bounds.minX, tree.bounds.maxX, 1)
        across = f.map { max(-1, min(1, $0.x / half)) }
        let maxRoot = Double(tree.limbs.filter(\.root).map(\.level).max() ?? 1)
        let maxBranch = Double(tree.limbs.filter { !$0.root }.map(\.level).max() ?? 1)
        rank = tree.limbs.map { l in
            if l.root { return 0.25 * (maxRoot - Double(l.level)) / max(1, maxRoot - 1) }
            if l.level == 0 { return 0.3 }
            return 0.35 + 0.35 * (Double(l.level) - 1) / max(1, maxBranch - 1)
        }
    }

    /// 0… through the awakening at `t`, nil when none is playing (the wave runs on a little past 1 to reach the last sites).
    func awakening(at t: Double) -> Double? {
        guard let s = awakenedAt else { return nil }
        let a = (t - s) / Self.awakeningDuration
        return a >= 0 && a < 1.15 ? a : nil
    }

    /// How brightly the awakening's light lies at `rank` now.
    func glow(_ rank: Double, _ a: Double) -> Double {
        let x = (a * 1.1 - rank) / 0.09
        return exp(-x * x)
    }

    /// The gust's strength at limb `i` now: it crosses the crown from its upwind side.
    func reach(_ i: Int, time t: Double, gust g: Breeze.Gust) -> Double {
        let x = g.direction > 0 ? (across[i] + 1) / 2 : (1 - across[i]) / 2
        return Breeze.envelope((t - g.start - x * Breeze.crossing) / g.duration)
    }

    /// Q2: limb `i`'s own extra turn. Roots and trunk never move; a branch sways by its `flex` (the twigs most) — or, in winter,
    /// shivers; the awakening sends a shiver through bare twigs.
    func sway(_ i: Int, time t: Double, gust: Breeze.Gust?, awake: Double?) -> Double {
        let l = tree.limbs[i]
        guard !l.root, l.parent >= 0 else { return 0 }
        var a = 0.0
        if let g = gust {
            let e = reach(i, time: t, gust: g)
            if g.shiver {
                if l.level >= 2 { a += e * l.flex * 0.025 * sin(2 * .pi * 8 * t + l.phase) }
            } else {
                a += g.direction * g.strength * e * l.flex * 0.07 * (0.8 + 0.2 * sin(2 * .pi * 0.55 * t + l.phase))
            }
        }
        if let w = awake, breeze.bare, l.level >= 2 {
            a += glow(rank[i], w) * l.flex * 0.02 * sin(2 * .pi * 8 * t + l.phase)
        }
        return a
    }

    /// Q2: a site's own flutter — stronger in a gust and as the awakening passes; none in stillness.
    func flutter(_ i: Int, limb: Int, time t: Double, gust: Breeze.Gust?, glow g: Double) -> Double {
        var e = g * 0.6
        if let gust, !gust.shiver { e += reach(limb, time: t, gust: gust) * gust.strength }
        guard e > 0.001 else { return 0 }
        let f = 1.2 + 1.8 * Double(i).truncatingRemainder(dividingBy: 1.618) / 1.618
        return e * 0.28 * sin(2 * .pi * f * t + Double(i) * 2.4)
    }

    private func unit(_ i: Int, _ salt: Double) -> Double {
        Breeze.unit(Breeze.hash(UInt64(i) &* 0x2545_F491_4F6C_DD1D ^ UInt64(bitPattern: Int64(salt * 10))))
    }

    /// Q4: does loose leaf `i` let go now? A third of the loose leaves go in a gust, each at its own moment in it; in autumn the
    /// awakening lets half of them go as its light reaches them (Q6).
    func lets(leaf i: Int, limb: Int, time t: Double, gust: Breeze.Gust?, awake: Double?) -> Bool {
        guard !fallen.contains(i), let tomorrow, tomorrow.fall >= tree.sites.drop[i] else { return false }
        if let g = gust, !g.shiver {
            let h = unit(i, g.start)
            if h < 0.35, t >= g.start + g.duration * (0.15 + 0.6 * h / 0.35) { return true }
        }
        if let a = awake, unit(i, 0) < 0.5, a * 1.1 >= min(0.95, rank[limb] + 0.12) { return true }
        return false
    }

    /// Q4: does blossom `i` — closing by tomorrow — shed its petals now (in a gust, at its own moment)?
    func sheds(_ i: Int, limb: Int, time t: Double, gust: Breeze.Gust?) -> Bool {
        guard !shed.contains(i), let tomorrow, tree.sites.blossom[i] >= tomorrow.blossom, let g = gust, !g.shiver else { return false }
        let h = unit(i, g.start)
        return h < 0.5 && t >= g.start + g.duration * (0.15 + 0.6 * h / 0.5)
    }

    /// Q6: in spring the awakening loosens a single petal from a few open blossoms as its light reaches them (the blossom stays).
    private var loosened = Set<Int>()
    func loosens(petal i: Int, glow g: Double, awake a: Double) -> Bool {
        guard g > 0.6, !loosened.contains(i), unit(i, 1) < 0.04 else { return false }
        loosened.insert(i)
        return true
    }

    /// Lets site `i`'s leaf (or one petal of its blossom) go from where it is now. `keep`: the blossom stays (a single petal).
    func detach(_ i: Int, petal: Bool, x: Double, y: Double, turn: Double, size: Double, colour: Color, time t: Double,
                gust: Breeze.Gust?, keep: Bool = false) {
        if petal { if !keep { shed.insert(i) } } else { fallen.insert(i) }
        let drift = (gust.map { $0.shiver ? 0 : $0.direction * $0.strength } ?? 0) + (unit(i, t) - 0.5) * 0.6
        flights.append(Flight(site: i, petal: petal, x: x, y: y, turn: turn, size: size, colour: colour, start: t,
                              drift: drift, duration: petal ? 5 : 4.2))
    }

    /// Where a falling leaf or petal is at `t` — down to the roots' line, drifting, tumbling, fading at the end; nil once gone.
    func position(_ fl: Flight, time t: Double) -> (x: Double, y: Double, turn: Double, opacity: Double)? {
        let a = (t - fl.start) / fl.duration
        guard a >= 0, a < 1 else { return nil }
        let b = tree.bounds, w = b.maxX - b.minX
        let y = fl.y + (b.maxY * 0.4 - fl.y) * pow(a, 1.4)
        let x = min(b.maxX, max(b.minX, fl.x + fl.drift * w * 0.12 * a + sin(a * 9 + Double(fl.site)) * fl.size * 1.5))
        return (x, y, fl.turn + (fl.petal ? 4 : 2.5) * a * (fl.drift >= 0 ? 1 : -1), a < 0.75 ? 1 : (1 - a) / 0.25)
    }

    /// The end of what moves now — the gust, the awakening, the last falling leaf — or `t` when all is still.
    func busyUntil(_ t: Double) -> Double {
        flights.removeAll { t - $0.start >= $0.duration }
        var end = t
        if let g = breeze.gust(at: t) { end = max(end, g.end + Breeze.crossing) }
        // SP-280: an awakening still to begin (after the destination's wipe) keeps the tree moving too.
        if let s = awakenedAt, t < s + Self.awakeningDuration * 1.15 { end = max(end, s + Self.awakeningDuration * 1.15) }
        for fl in flights { end = max(end, fl.start + fl.duration) }
        return end
    }

    /// Q5: a frame's draw time. Ten in a row averaging over 28 ms (more than half a 20 fps frame) is pressure.
    func record(_ seconds: Double) {
        costs.append(seconds)
        guard costs.count >= 10 else { return }
        let mean = costs.reduce(0, +) / Double(costs.count)
        costs.removeAll()
        ScriviDiag.note(String(format: "hall tree: %.1f ms a frame (%@)", mean * 1000, tree.detail))
        if mean > 0.028, let p = onPressure { onPressure = nil; p() }
    }
}

// MARK: — The Hall's Ground (T-0791)

/// T-0791: the Hall's Ground — the shown pen name's tree, fixed while the grid scrolls over it, and the Weave between them (Q5, Q9).
/// Decorative: never hit, hidden from VoiceOver. The tree redraws only when its season, size, style, detail or tab changes (Q13);
/// trees cross-fade on a tab change (~0.4 s, Q11) and the season glides on a hemisphere change (~2 s, Q7) — Reduce Motion: a cut.
struct HallGroundLayer: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.colorScheme) private var scheme
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    @AppStorage(HallModel.treeProminenceKey) private var prominence = TreeStyle.Prominence.normal.rawValue
    @AppStorage(HallModel.hemisphereKey) private var hemisphere = "northern"
    @AppStorage(HallModel.treeDetailKey) private var detail = ""    // "" — the device's default (Q4)
    @AppStorage(HallModel.weaveDensityKey) private var density = ""  // read here so a change reaches `groundInputs`
    @State private var now = Date()

    var body: some View {
        let hall = env.hall
        let style = TreeStyle(prominence: TreeStyle.Prominence(rawValue: prominence) ?? .normal, dark: scheme == .dark)
        let tab = hall.tree?.penNameID ?? ""   // the tree shown, which arrives after its tab
        ZStack {
            if let tree = hall.tree, let season = hall.season(at: now, hemisphere: hemisphere) {
                ZStack {
                    HallTreeLayer(tree: tree, season: season, tomorrow: hall.season(at: now.addingTimeInterval(86_400), hemisphere: hemisphere),
                                  style: style)
                        .id(hemisphere).transition(.opacity)
                }
                .animation(reduceMotion ? nil : .easeInOut(duration: 2), value: hemisphere)
                // Keyed on the tree, not the tab: the tab changes before its tree arrives, and `TreeMotion` is made per tree.
                .id(tree.penNameID + "|" + tree.detail).transition(.opacity)
            }
            DestinationWeaveLayer(source: hall, activityKey: HallModel.weaveActivityKey, restKey: HallModel.restKey,
                                  responsivenessKey: HallModel.weaveResponsivenessKey)
        }
        .animation(reduceMotion ? nil : .easeInOut(duration: 0.4), value: tab)
        .allowsHitTesting(false)
        .accessibilityHidden(true)
        .task(id: hall.groundInputs + detail + density) { hall.refreshGround() }
        .onAppear { hall.underPressure = false }   // SP-266 Q5: the writer's detail again each time the Hall is shown
        // Q6: the season when the Hall appears and every ten minutes while it is active; nothing is stored.
        .task(id: scenePhase) {
            guard scenePhase == .active else { return }
            while !Task.isCancelled {
                now = Date()
                try? await Task.sleep(for: .seconds(600))
            }
        }
    }
}

/// SP-266: the tree in its season, and in motion — the breeze (Q2, Q3), what lets go (Q4), the awakening (Q6, Q7). Drawn once
/// and left while all is still: the timeline runs only while a gust blows, a leaf falls or the tree awakens, and never while the
/// Hall cannot be seen (Q13). Rest and Activity Still stop the breeze, not the awakening (Q8); Reduce Motion stops all of it.
private struct HallTreeLayer: View {
    let tree: HallTree, season: HallSeason, tomorrow: HallSeason?, style: TreeStyle
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    @AppStorage(HallModel.treeActivityKey) private var activity = GroundActivity.calm.rawValue
    @AppStorage(HallModel.restKey) private var resting = false
    @State private var motion: TreeMotion
    @State private var moving = false
    @State private var windowVisible = true

    init(tree: HallTree, season: HallSeason, tomorrow: HallSeason?, style: TreeStyle) {
        self.tree = tree; self.season = season; self.tomorrow = tomorrow; self.style = style
        _motion = State(initialValue: TreeMotion(tree: tree))
    }

    private var seen: Bool { scenePhase == .active && windowVisible }

    var body: some View {
        let hall = env.hall
        // Q7: a Tell's awakening waits for its tree to be seen — and, told from the Hall itself, for its sheet to close.
        let awakens = hall.shownTabAwakens && hall.tellTarget == nil && !hall.choosingWork
        let arriving = hall.arrival.start != nil   // SP-280 Q2: the first showing awakens the tree too
        TimelineView(.animation(minimumInterval: arriving ? 1.0 / 30 : 1.0 / 20, paused: !moving || !seen)) { timeline in
            Canvas { ctx, size in
                guard moving else {
                    TreeRenderer.draw(tree, season: season, style: style, size: size, motion: motion, in: &ctx)
                    return
                }
                let began = Date()
                TreeRenderer.draw(tree, season: season, style: style, size: size, motion: motion,
                                  time: timeline.date.timeIntervalSinceReferenceDate, in: &ctx)
                motion.record(Date().timeIntervalSince(began))
            }
        }
        .task(id: "\(activity)|\(resting)|\(reduceMotion)|\(seen)|\(awakens)|\(arriving)|\(season.position)") { await run(awakens: awakens) }
        .onChange(of: arriving) { was, now in if was && !now && !awakens { motion.awakenedAt = nil } }   // Q5: ended early, at rest
        #if os(macOS)
        .background(WindowOcclusion(visible: $windowVisible))
        #endif
    }

    /// Runs the timeline while something moves, and sleeps to the next gust while nothing does.
    private func run(awakens: Bool) async {
        let hall = env.hall
        guard seen, !reduceMotion else {
            moving = false
            if reduceMotion, awakens { hall.awakened() }   // Q8: the new cover is the whole response
            return
        }
        let scale = resting ? 0 : (GroundActivity(rawValue: activity) ?? .calm).scale
        let bare = season.leafOut < 0.05 || season.fall > 0.95
        motion.breeze = Breeze(activity: scale, bare: bare, often: ProcessInfo.processInfo.environment["SCRIVI_HALL_BREEZE"] == "often")
        motion.today = season
        motion.tomorrow = tomorrow
        motion.onPressure = { if hall.shownDetail != "simple" { hall.underPressure = true } }
        if awakens {   // Q2: a Tell's waiting awakening and the first showing play ONE awakening, with the Tell's pulse
            motion.awakenedAt = Date().timeIntervalSinceReferenceDate
            hall.awakened()
        } else if let s = hall.arrival.start, motion.awakenedAt == nil {
            motion.awakenedAt = s.timeIntervalSinceReferenceDate
        }
        while !Task.isCancelled {
            let now = Date().timeIntervalSinceReferenceDate
            let until = motion.busyUntil(now)
            if until > now {
                if !moving {
                    // Q5: Low Power Mode or a hot device is pressure before a frame is drawn.
                    let p = ProcessInfo.processInfo
                    if p.isLowPowerModeEnabled || p.thermalState == .serious || p.thermalState == .critical { motion.onPressure?() }
                    moving = true
                }
                try? await Task.sleep(for: .seconds(until - now + 0.05))
                continue
            }
            moving = false
            guard let next = motion.breeze.next(after: now) else { return }   // Still, Rest: until a setting or a Tell
            try? await Task.sleep(for: .seconds(max(0.05, next.start - now)))
        }
    }
}

/// What a destination's Weave layer draws (SP-268: the Hall's and the Arcade's share one layer).
/// SP-280 (T-0849, T-0850): a destination's FIRST showing in each launch draws itself in, as the Keep's does (R2-Q1/Q2) — for
/// the Hall and the Arcade. Q5: a key or a click ends it there; Q6: none under Reduce Motion, and Rest does not stop it.
@Observable @MainActor final class DestinationAwakening {
    private(set) var start: Date?
    @ObservationIgnored private var played = false
    #if os(macOS)
    @ObservationIgnored private var monitor: Any?
    #endif
    /// The tree's awakening is the longest part (`TreeMotion.awakeningDuration`); the Weave's and the sky's end by 2 s.
    nonisolated static let duration = 2.4
    /// SP-280 live pass: the arrival begins once the destination change's wipe (0.35 s, `DestinationShell`) is over — begun at
    /// once, it played behind the wipe and was over by the time the destination could be seen.
    nonisolated static let afterWipe = 0.35

    func play(reduceMotion: Bool, after delay: Double = afterWipe) {
        guard !played else { return }
        played = true
        guard !reduceMotion else { return }
        let s = Date().addingTimeInterval(delay)   // until then, nothing drawn in yet (the Weave undrawn, the sky at midnight)
        start = s
        Task { [weak self] in
            try? await Task.sleep(for: .seconds(delay + Self.duration))
            if self?.start == s { self?.end() }
        }
        #if os(macOS)
        monitor = NSEvent.addLocalMonitorForEvents(matching: [.keyDown, .leftMouseDown, .rightMouseDown, .scrollWheel]) { [weak self] e in
            MainActor.assumeIsolated { self?.end() }
            return e
        }
        #endif
    }

    func end() {
        guard start != nil else { return }
        start = nil
        #if os(macOS)
        if let m = monitor { NSEvent.removeMonitor(m); monitor = nil }
        #endif
    }

    /// The Keep's Weave timing (SP-253 R2-Q2): the threads trace from 0.4 to 1.6 s, the nodes bloom by 2.0 s.
    static func weave(_ elapsed: Double) -> (drawn: Double, bloom: Double) {
        let drawn = (elapsed - KeepModel.weaveDrawStart) / (KeepModel.groundDrawDuration - KeepModel.weaveDrawStart)
        let bloom = (elapsed - KeepModel.groundDrawDuration) / (KeepModel.awakeningDuration - KeepModel.groundDrawDuration)
        return (min(max(drawn, 0), 1), min(max(bloom, 0), 1))
    }
}

#if os(iOS)
extension View {
    /// Q5 on a touch screen: any touch or drag ends the arrival (the Mac's ends through its event monitor).
    func endsArrival(_ a: DestinationAwakening) -> some View {
        simultaneousGesture(DragGesture(minimumDistance: 0).onChanged { _ in a.end() }, isEnabled: a.start != nil)
    }
}
#else
extension View { func endsArrival(_ a: DestinationAwakening) -> some View { self } }
#endif

@MainActor protocol WeaveSource: AnyObject {
    var arrival: DestinationAwakening { get }
    var weave: KeepWeave? { get }
    var previousWeave: KeepWeave? { get }
    var weaveChangedAt: Date? { get }
    var weaveRecomposing: Bool { get }
    var weaveTouches: [KeepModel.WeaveTouch] { get }
    var coverWidth: CGFloat { get }
}

extension HallModel: WeaveSource {}

/// Q9: a destination's Weave — the Keep's look and ambient motion, over its Ground; it answers the hand (SP-266 Q9). Paused
/// whenever nothing would move (Q13): the app inactive, the window covered, Rest, Activity Still, Reduce Motion — except while it
/// recomposes. The settings are the destination's own keys.
struct DestinationWeaveLayer<Source: WeaveSource>: View {
    let source: Source
    @Environment(\.colorScheme) private var scheme
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    @AppStorage private var activity: String
    @AppStorage private var resting: Bool
    @AppStorage private var responsiveness: String
    @State private var windowVisible = true

    init(source: Source, activityKey: String, restKey: String, responsivenessKey: String) {
        self.source = source
        _activity = AppStorage(wrappedValue: GroundActivity.calm.rawValue, activityKey)
        _resting = AppStorage(wrappedValue: false, restKey)
        _responsiveness = AppStorage(wrappedValue: WeaveResponsiveness.gentle.rawValue, responsivenessKey)
    }

    var body: some View {
        let src = source
        let scale = reduceMotion || resting ? 0 : (GroundActivity(rawValue: activity) ?? .calm).scale
        // SP-266 Q8, Q9: the hand's disturbance is not ambient motion — it plays at Rest too, until it has settled.
        let arriving = src.arrival.start != nil
        let paused = scenePhase != .active || !windowVisible
            || (scale == 0 && !src.weaveRecomposing && src.weaveTouches.isEmpty && !arriving)
        // SP-280: ≥ 24 fps while it draws itself in (the ruling's floor), 20 otherwise as before.
        TimelineView(.animation(minimumInterval: arriving ? 1.0 / 30 : 1.0 / 20, paused: paused)) { timeline in
            Canvas { ctx, size in
                let t = GroundClock.time(timeline.date), dark = scheme == .dark
                if let start = src.arrival.start, let w = src.weave {   // SP-280 Q3: the Keep's draw-in
                    let (drawn, bloom) = DestinationAwakening.weave(timeline.date.timeIntervalSince(start))
                    WeaveRenderer.draw(w, time: t, activity: scale, dark: dark, size: size, drawn: drawn, bloom: bloom, in: &ctx)
                } else if let old = src.previousWeave, let at = src.weaveChangedAt, !reduceMotion {
                    let p = min(1, timeline.date.timeIntervalSince(at) / KeepModel.groundRecomposeDuration), q = p * p * (3 - 2 * p)
                    WeaveRenderer.draw(old, time: t, activity: scale, dark: dark, size: size, opacity: 1 - q, in: &ctx)
                    if let w = src.weave { WeaveRenderer.draw(w, time: t, activity: scale, dark: dark, size: size, opacity: q, in: &ctx) }
                } else if let w = src.weave {
                    let amplitude = reduceMotion ? 0 : (WeaveResponsiveness(rawValue: responsiveness) ?? .gentle).amplitude
                    let touches = amplitude == 0 ? [] : src.weaveTouches.map { touch in
                        (at: touch.at, amount: touch.envelope(timeline.date) * touch.strength * amplitude)
                    }
                    WeaveRenderer.draw(w, time: t, activity: scale, dark: dark, size: size, touches: touches, reach: src.coverWidth, in: &ctx)
                }
            }
        }
        #if os(macOS)
        .background(WindowOcclusion(visible: $windowVisible))
        #endif
    }
}

// MARK: — Settings ▸ Hall (T-0792)

/// Q10: Inkwyn Settings ▸ Hall. Each change shows at once (AC-H12). Restore Hall Defaults resets THIS section only (AC-S07).
struct HallSettingsView: View {
    @AppStorage(HallModel.treeProminenceKey) private var prominence = TreeStyle.Prominence.normal.rawValue
    @AppStorage(HallModel.treeDetailKey) private var detail = ""   // "" — the device's default (Q4)
    @AppStorage(HallModel.hemisphereKey) private var hemisphere = "northern"
    @AppStorage(HallModel.weaveActivityKey) private var activity = GroundActivity.calm.rawValue
    @AppStorage(HallModel.weaveDensityKey) private var density = ""   // "" — the device's default
    @AppStorage(HallModel.restKey) private var resting = false
    @AppStorage(HallModel.treeActivityKey) private var treeActivity = GroundActivity.calm.rawValue   // SP-266 Q10
    @AppStorage(HallModel.weaveResponsivenessKey) private var responsiveness = WeaveResponsiveness.gentle.rawValue

    var body: some View {
        Form {
            HallFolderSettings()   // SP-277 Q9
            Section("Tree") {
                Picker("Prominence", selection: $prominence) {
                    ForEach(TreeStyle.Prominence.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Botanical Detail", selection: Binding(get: { detail.isEmpty ? HallModel.treeDetail : detail }, set: { detail = $0 })) {
                    ForEach(["simple", "balanced", "rich"], id: \.self) { Text($0.capitalized).tag($0) }
                }
                Picker("Ambient Activity", selection: $treeActivity) {   // SP-266 Q3: the breeze
                    ForEach(GroundActivity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Hemisphere", selection: $hemisphere) {
                    Text("Northern").tag("northern")
                    Text("Southern").tag("southern")
                }
            }
            Section("Weave") {
                Picker("Activity", selection: $activity) {
                    ForEach(GroundActivity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Density", selection: Binding(get: { density.isEmpty ? HallModel.weaveDensity : density }, set: { density = $0 })) {
                    ForEach(WeaveDensity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Responsiveness", selection: $responsiveness) {   // SP-266 Q9: how far it answers the hand
                    ForEach(WeaveResponsiveness.allCases) { Text($0.name).tag($0.rawValue) }
                }
            }
            Section {
                Toggle("Rest", isOn: $resting)
                Text("Rest stills the tree's breeze and the Weave's ambient motion. The seasons keep turning.")
                    .font(.caption).foregroundStyle(.secondary)
            }
            Section {
                Button("Restore Hall Defaults") {
                    prominence = TreeStyle.Prominence.normal.rawValue
                    detail = ""
                    hemisphere = "northern"
                    activity = GroundActivity.calm.rawValue
                    density = ""
                    resting = false
                    treeActivity = GroundActivity.calm.rawValue
                    responsiveness = WeaveResponsiveness.gentle.rawValue
                }
            } footer: {
                Text("Resets only these settings. Your editions and their arrangement are untouched.")
            }
        }
        .formStyle(.grouped)
        .navigationTitle("Hall")
    }
}

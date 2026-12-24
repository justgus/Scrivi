import SwiftUI

// EP-061 S6a (SP-252, T-0735): the Keep's Ground — K19. Flat, inscribed, nonsemantic: fine low-contrast lines (no fill), drawn
// beneath everything, never answering a tap (VIS-03, VIS-04). The core gives the base (`scrivi_keep_ground`); this plays its motion
// against time: drift within a tether, articulated parts turning at their own rates, radii breathing — the same base whatever the
// window's shape, a circle always a circle (radii from the SHORTER side).

extension Destination {
    /// What every place lies on (VIS-01, [I-0441]): the Linux Keep's parchment; in dark, the approved studies' forest green. iPhone and iPad only: the Mac
    /// keeps its window's own background. The launch screen uses the same colour.
    static var surface: AnyShapeStyle {
        #if os(iOS)
        AnyShapeStyle(Color("DestinationGround"))
        #else
        AnyShapeStyle(.background)
        #endif
    }
}

/// How the Ground is drawn — prominence (Settings ▸ Keep, Q8) in a theme's ink.
struct GroundStyle: Sendable {
    enum Prominence: String, CaseIterable, Identifiable, Sendable {
        case faint, normal, strong
        var id: String { rawValue }
        var name: String { rawValue.capitalized }
        /// Normal raised a step (user, 2026-11-30: "The lines seem a little dim. I would say stronger.").
        var opacity: Double { switch self { case .faint: 0.22; case .normal: 0.34; case .strong: 0.48 } }
    }
    var prominence = Prominence.normal
    var dark = false
    /// Settings ▸ Keep ▸ Ground Activity (Q8): Still 0 · Calm 1 (the core's extremely subtle default) · Lively 2.5.
    var activity = 1.0
    /// Parchment: a soft sepia. Forest green: a muted pale green (VIS-01). The empty Keep a step stronger (Q6).
    func ink(empty: Bool) -> Color {
        let o = min(prominence.opacity * (empty ? 1.35 : 1), 0.5)
        return dark ? Color(red: 0.72, green: 0.84, blue: 0.74).opacity(o) : Color(red: 0.42, green: 0.32, blue: 0.20).opacity(o)
    }
}

enum GroundRenderer {
    /// One shape as drawn: its place and size (interpolated while the Ground recomposes) and how opaque.
    struct Placed { let p: KeepGround.Primitive; var x: Double, y: Double, r: Double, alpha: Double; var drawn = 1.0 }

    /// Draws `ground` at `time` (seconds; frozen at rest) into `size`. `awakening` (0…1, T-0740): the Ground drawing itself —
    /// each shape's lines traced from their start, the centre first and the edges last.
    static func draw(_ ground: KeepGround, time t: Double, style: GroundStyle, size: CGSize, awakening: Double? = nil,
                     in ctx: inout GraphicsContext) {
        let shapes = ground.primitives.map { p -> Placed in
            var s = Placed(p: p, x: p.x, y: p.y, r: p.r, alpha: 1)
            if let a = awakening {
                let fromCentre = min(hypot(p.x - 0.5, p.y - 0.5) / 0.71, 1)
                s.drawn = min(max((a - fromCentre * 0.55) / 0.45, 0), 1)
            }
            return s
        }
        draw(shapes, links: (awakening ?? 1) < 0.85 ? [] : ground.links, empty: ground.empty, time: t, style: style, size: size, in: &ctx)
    }

    /// Q4: the old Ground turning into the new, `progress` 0…1 — a shape that persists (the same kind at the same place in the
    /// sequence) glides to its new place and size; the others fade, the old out and the new in, the new growing as it comes.
    static func draw(from old: KeepGround, to new: KeepGround, progress raw: Double, time t: Double, style: GroundStyle,
                     size: CGSize, in ctx: inout GraphicsContext) {
        let q = raw * raw * (3 - 2 * raw)   // ease in and out
        var placed: [Placed] = []
        for i in 0..<max(old.primitives.count, new.primitives.count) {
            let a = i < old.primitives.count ? old.primitives[i] : nil, b = i < new.primitives.count ? new.primitives[i] : nil
            if let a, let b, a.kind == b.kind {
                placed.append(Placed(p: b, x: a.x + (b.x - a.x) * q, y: a.y + (b.y - a.y) * q, r: a.r + (b.r - a.r) * q, alpha: 1))
            } else {
                if let a { placed.append(Placed(p: a, x: a.x, y: a.y, r: a.r, alpha: 1 - q)) }
                if let b { placed.append(Placed(p: b, x: b.x, y: b.y, r: b.r * (0.6 + 0.4 * q), alpha: q)) }
            }
        }
        draw(placed, links: q < 0.5 ? [] : new.links, empty: new.empty, time: t, style: style, size: size, in: &ctx)
    }

    private static func draw(_ shapes: [Placed], links: [KeepGround.Link], empty: Bool, time t: Double, style: GroundStyle,
                             size: CGSize, in ctx: inout GraphicsContext) {
        let side = min(size.width, size.height), base = style.ink(empty: empty)
        let unit = max(side / 700, 0.6)   // a line's width scales gently with the surface
        func wave(_ m: KeepGround.Motion) -> Double { sin(2 * .pi * t / max(m.period, 1) + m.phase) }
        let k = style.activity
        let centres = shapes.map { s -> CGPoint in
            let w = wave(s.p.drift) * k
            return CGPoint(x: (s.x + (s.p.drift.dx ?? 0) * w) * size.width, y: (s.y + (s.p.drift.dy ?? 0) * w) * size.height)
        }
        for (i, shape) in shapes.enumerated() where shape.alpha > 0.01 && shape.drawn > 0 {
            let p = shape.p, ink = base.opacity(shape.alpha)
            // T-0740: while the Ground draws itself, each line is traced only as far as this shape has got.
            func stroke(_ path: Path, with shading: GraphicsContext.Shading, style: StrokeStyle) {
                ctx.stroke(shape.drawn < 1 ? path.trimmedPath(from: 0, to: shape.drawn) : path, with: shading, style: style)
            }
            let c = centres[i], r = shape.r * side * (1 + (p.breathe.amp ?? 0) * k * wave(p.breathe)), turn = p.rotation * k * t
            let grow = r / (p.r * side)   // breathing (and recomposition) scale everything attached to the ring
            let line = StrokeStyle(lineWidth: p.width * unit, lineCap: .round)
            func ring(_ radius: Double, _ at: CGPoint = c) -> Path { Path(ellipseIn: CGRect(x: at.x - radius, y: at.y - radius, width: 2 * radius, height: 2 * radius)) }
            func arc(_ start: Double, _ sweep: Double, _ radius: Double) -> Path {
                var a = Path()
                a.addArc(center: c, radius: radius, startAngle: .radians(start + turn), endAngle: .radians(start + turn + sweep), clockwise: false)
                return a
            }
            switch p.kind {
            case "segmented":
                for g in p.gaps ?? [] { stroke(arc(g.start, g.sweep, r), with: .color(ink), style: line) }
            case "interrupted", "arc":
                stroke(arc(p.start ?? 0, p.sweep ?? .pi, r), with: .color(ink), style: line)
            case "eccentric":
                stroke(ring(r), with: .color(ink), style: line)
                stroke(ring((p.r2 ?? p.r / 2) * side * grow, CGPoint(x: c.x + (p.ox ?? 0) * side * grow, y: c.y + (p.oy ?? 0) * side * grow)),
                           with: .color(ink), style: line)
            case "satellite":
                stroke(ring(r), with: .color(ink), style: line)
                let a = (p.angle ?? 0) + turn
                stroke(ring((p.r2 ?? 0.02) * side, CGPoint(x: c.x + r * cos(a), y: c.y + r * sin(a))), with: .color(ink), style: line)
            case "orbit":
                stroke(ring(r), with: .color(ink), style: line)
                let a = (p.angle ?? 0) + turn, b = (p.bead ?? 0.005) * side
                ctx.fill(ring(b, CGPoint(x: c.x + r * cos(a), y: c.y + r * sin(a))), with: .color(ink.opacity(shape.drawn)))
            case "radial":
                stroke(ring(r), with: .color(ink.opacity(0.7)), style: StrokeStyle(lineWidth: p.width * unit * 0.6))
                var marks = Path()
                let inner = (p.inner ?? p.r * 0.8) / p.r * r, outer = (p.outer ?? p.r) / p.r * r
                for m in p.marks ?? [] {
                    let a = m + turn
                    marks.move(to: CGPoint(x: c.x + inner * cos(a), y: c.y + inner * sin(a)))
                    marks.addLine(to: CGPoint(x: c.x + outer * cos(a), y: c.y + outer * sin(a)))
                }
                stroke(marks, with: .color(ink), style: line)
            default:
                stroke(ring(r), with: .color(ink), style: line)
            }
            if let ticks = p.ticks {   // a short run of radial ticks outside the ring
                var marks = Path()
                for j in 0..<ticks.count {
                    let a = ticks.start + Double(j) * ticks.step + turn
                    marks.move(to: CGPoint(x: c.x + ticks.from * side * grow * cos(a), y: c.y + ticks.from * side * grow * sin(a)))
                    marks.addLine(to: CGPoint(x: c.x + ticks.to * side * grow * cos(a), y: c.y + ticks.to * side * grow * sin(a)))
                }
                stroke(marks, with: .color(ink), style: StrokeStyle(lineWidth: p.width * unit * 0.7, lineCap: .round))
            }
            if let outer = p.outerArc {
                stroke(arc(outer.start, outer.sweep, outer.radius * side * grow), with: .color(ink.opacity(0.85)),
                           style: StrokeStyle(lineWidth: p.width * unit * 0.7, lineCap: .round))
            }
            if let inner = p.innerArcs {   // the dashed inner ring, turning with its ring
                let fine = StrokeStyle(lineWidth: p.width * unit * 0.7, lineCap: .round)
                for a in inner.arcs { stroke(arc(a.start, a.sweep, r * inner.ratio), with: .color(ink.opacity(0.85)), style: fine) }
            }
        }
        for l in links where l.from < centres.count && l.to < centres.count {
            var p = Path()
            p.move(to: centres[l.from]); p.addLine(to: centres[l.to])
            ctx.stroke(p, with: .color(base.opacity(0.8)), style: StrokeStyle(lineWidth: l.width * unit, lineCap: .round))
        }
    }
}

/// Q5: the Ground's clock — real time, except that every few minutes it RESTS (all still) for half a minute. A pure function of
/// the date, so nothing is stored and every view agrees.
enum GroundClock {
    static let cycle = 240.0, rest = 30.0
    static func time(_ date: Date) -> Double {
        let t = date.timeIntervalSinceReferenceDate
        return (t / cycle).rounded(.down) * (cycle - rest) + min(t.truncatingRemainder(dividingBy: cycle), cycle - rest)
    }
}

/// The Ground under the Keep's Folios (T-0735): drawn at a low rate, paused whenever nothing would move — the app inactive, at
/// Rest, Activity Still, Reduce Motion (Q9, AC13) — except while it recomposes. Never answers a tap (VIS-04).
struct GroundLayer: View {
    /// Where the Keep's logical surface lies in this layer (SP-253: so the Weave answers a touch where the Folio is).
    var surface: CGAffineTransform = .identity
    @Environment(AppEnvironment.self) private var env
    @Environment(\.colorScheme) private var scheme
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    @AppStorage(KeepModel.groundProminenceKey) private var prominence = GroundStyle.Prominence.normal.rawValue
    @AppStorage(KeepModel.groundActivityKey) private var activity = GroundActivity.calm.rawValue
    @AppStorage(KeepModel.weaveActivityKey) private var weaveActivity = GroundActivity.calm.rawValue
    @AppStorage(KeepModel.weaveResponsivenessKey) private var responsiveness = WeaveResponsiveness.gentle.rawValue
    @AppStorage(KeepModel.restKey) private var resting = false
    @State private var windowVisible = true

    var body: some View {
        let keep = env.keep
        // SP-253: the Weave is drawn in the same canvas, above the Ground (VIS-03) — still only when both are.
        let still = reduceMotion || resting || (activity == GroundActivity.still.rawValue && weaveActivity == GroundActivity.still.rawValue)
        let calm = !(reduceMotion || resting)
        let awakening = keep.awakeningStart != nil
        // AC13 / S04: nothing drawn while not seen — the app inactive or, on the Mac, this window hidden or covered.
        // T-0739: the hand's disturbance is not ambient motion — it plays at Rest too, until it has settled.
        let stirred = !keep.weaveTouches.isEmpty
        let paused = scenePhase != .active || !windowVisible || (still && !keep.groundRecomposing && !awakening && !stirred)
        TimelineView(.animation(minimumInterval: 1.0 / 20, paused: paused)) { timeline in
            Canvas { ctx, size in
                guard let ground = keep.ground else { return }
                var style = GroundStyle(prominence: GroundStyle.Prominence(rawValue: prominence) ?? .normal, dark: scheme == .dark)
                style.activity = calm ? (GroundActivity(rawValue: activity) ?? .calm).scale : 0
                let weaveScale = calm ? (GroundActivity(rawValue: weaveActivity) ?? .calm).scale : 0
                let t = GroundClock.time(timeline.date), dark = scheme == .dark
                let amplitude = reduceMotion ? 0 : (WeaveResponsiveness(rawValue: responsiveness) ?? .gentle).amplitude
                let touches = amplitude == 0 ? [] : keep.weaveTouches.map { touch in
                    (at: touch.at.applying(surface), amount: touch.envelope(timeline.date) * touch.strength * amplitude)
                }
                let reach = keep.cardWidth * surface.a
                if let start = keep.awakeningStart {
                    let a = min(1, timeline.date.timeIntervalSince(start) / KeepModel.groundDrawDuration)
                    GroundRenderer.draw(ground, time: t, style: style, size: size, awakening: a, in: &ctx)
                    // R2-Q2: the threads trace after the Ground has begun; the nodes bloom last.
                    let e = timeline.date.timeIntervalSince(start)
                    if let w = keep.weave {
                        let drawn = min(max((e - KeepModel.weaveDrawStart) / (KeepModel.groundDrawDuration - KeepModel.weaveDrawStart), 0), 1)
                        let bloom = min(max((e - KeepModel.groundDrawDuration) / (KeepModel.awakeningDuration - KeepModel.groundDrawDuration), 0), 1)
                        WeaveRenderer.draw(w, time: t, activity: weaveScale, dark: dark, size: size, drawn: drawn, bloom: bloom, in: &ctx)
                    }
                } else if let old = keep.previousGround, let at = keep.groundChangedAt, !reduceMotion {
                    let progress = min(1, timeline.date.timeIntervalSince(at) / KeepModel.groundRecomposeDuration)
                    GroundRenderer.draw(from: old, to: ground, progress: progress, time: t, style: style, size: size, in: &ctx)
                    // Q5: the topology changes only with the works — the old Weave fades as the new one comes.
                    let q = progress * progress * (3 - 2 * progress)
                    if let w = keep.previousWeave { WeaveRenderer.draw(w, time: t, activity: weaveScale, dark: dark, size: size, opacity: 1 - q, in: &ctx) }
                    if let w = keep.weave { WeaveRenderer.draw(w, time: t, activity: weaveScale, dark: dark, size: size, opacity: q, in: &ctx) }
                } else {
                    GroundRenderer.draw(ground, time: t, style: style, size: size, in: &ctx)
                    if let w = keep.weave {
                        WeaveRenderer.draw(w, time: t, activity: weaveScale, dark: dark, size: size, touches: touches, reach: reach, in: &ctx)
                    }
                }
            }
        }
        .allowsHitTesting(false)
        .accessibilityHidden(true)
        #if os(macOS)
        .background(WindowOcclusion(visible: $windowVisible))
        #endif
    }
}

#if os(macOS)
/// Whether this view's window can be seen at all — minimized, hidden or wholly covered it cannot, and the Ground stops drawing.
struct WindowOcclusion: NSViewRepresentable {   // also the Hall's (SP-265 Q13)
    @Binding var visible: Bool
    func makeNSView(context: Context) -> Probe {
        let p = Probe()
        p.report = { v in if visible != v { visible = v } }
        return p
    }
    func updateNSView(_ nsView: Probe, context: Context) {}

    final class Probe: NSView {
        var report: ((Bool) -> Void)?
        private var token: NSObjectProtocol?
        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            if let token { NotificationCenter.default.removeObserver(token) }
            token = nil
            guard let window else { return }
            token = NotificationCenter.default.addObserver(forName: NSWindow.didChangeOcclusionStateNotification, object: window,
                                                           queue: .main) { [weak self] _ in
                MainActor.assumeIsolated { self?.update() }
            }
            update()
        }
        private func update() { report?(window?.occlusionState.contains(.visible) ?? false) }
    }
}
#endif

/// Settings ▸ Keep ▸ Ground Activity (Q8).
enum GroundActivity: String, CaseIterable, Identifiable, Sendable {
    case still, calm, lively
    var id: String { rawValue }
    var name: String { rawValue.capitalized }
    var scale: Double { switch self { case .still: 0; case .calm: 1; case .lively: 2.5 } }
}

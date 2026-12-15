//
//  GroupPresenter.swift
//  Inkwyn — EP-064 S3 (SP-269, T-0807): the shared Group presenter, for the Arcade's arches and the Hall's open Groups.
//
//  Q2: a Group's covers side by side while they fit, overlapping past that, and a radial carousel past the carousel threshold.
//  It draws no frame (the Arcade puts its arch around it, the Hall its band); the host draws each cover and keeps its own menus,
//  drag and Find. Q3: the carousel is a slide-projector wheel — upright covers on a ring seen slightly from above, the featured one
//  in front at full size, at most nine drawn. Q4: by exposed width, with hysteresis, animated. Q6: turned by drag, scroll, a click
//  on a back cover, ← / →, and VoiceOver's adjustable action; snapping to a cover. Q7, Q8: the front is the host's to keep.
//

import SwiftUI
#if os(macOS)
import AppKit
#endif

/// TU-20: the ring's drawing — set in the live pass. Where the covers go, and when a Group is a carousel, is the core's
/// (`scrivi_group_geometry`, SP-286 Q1: onset 0.30, release 0.38), so the Mac and Linux decide alike.
enum GroupTuning {
    /// Q3: covers drawn each side of the front (nine in all).
    static let slots = 4
    /// The angle between two covers on the ring.
    static let slotAngle = Double.pi / 5
    /// The back of the ring rises by this share of the cover height (seen slightly from above).
    static let lift: CGFloat = 0.10
    /// The smallest a cover at the back is drawn, and its dimmest.
    static let backScale: CGFloat = 0.55, backOpacity: CGFloat = 0.40
}

/// Q4: where each cover goes — the core's answer (SP-286 Q1, `arcade/GroupGeometry.hpp`), asked once per change of covers,
/// sizes or width. Without the core (visionOS, which has no Arcade), every cover at the left and never a carousel.
struct GroupGeometry: Equatable {
    let widths: [CGFloat]
    let gap: CGFloat
    let maxWidth: CGFloat
    private let core: GroupGeometryResult?

    init(widths: [CGFloat], gap: CGFloat, maxWidth: CGFloat) {
        self.widths = widths
        self.gap = gap
        self.maxWidth = maxWidth
        core = try? ScriviEngine().groupGeometry(widths: widths.map(Double.init), gap: Double(gap), maxWidth: Double(maxWidth))
    }

    /// The presenter's width: side by side while they fit, else all the width it may use.
    var width: CGFloat { core.map { CGFloat($0.width) } ?? (widths.max() ?? 0) }
    /// The overlap's step from one cover to the next; nil while they fit side by side.
    var step: CGFloat? { core?.step.map { CGFloat($0) } }
    /// The share of each cover overlap leaves showing (1 side by side).
    var exposed: CGFloat { core.map { CGFloat($0.exposed) } ?? 1 }

    /// Q4: a carousel below the onset; once one, until above the release.
    func isCarousel(was: Bool) -> Bool { core.map { was ? $0.carouselFromCarousel : $0.carouselFromLine } ?? false }

    /// Each cover's leading x in a line (side by side, or overlapping evenly, the first in front).
    var lineXs: [CGFloat] { core.map { $0.lineXs.map { CGFloat($0) } } ?? widths.map { _ in 0 } }

    /// The ring's radius: the front cover centred, the side covers (drawn smaller) inside the width.
    var radius: CGFloat { core.map { CGFloat($0.radius) } ?? 0 }

    /// The ring turned to `rotation` (the front's index, unwrapped): the front's index and each cover's place from it, in
    /// (−n/2, n/2] — one call for every cover, each frame of a turn (SP-286 Q2, measured).
    static func turned(_ rotation: Double, count n: Int) -> (front: Int, offsets: [Double]) {
        guard n > 0, let r = try? ScriviEngine().groupGeometry(widths: Array(repeating: 0, count: n), gap: 0, maxWidth: 0,
                                                              rotation: rotation) else { return (0, Array(repeating: 0, count: max(n, 0))) }
        return (r.front ?? 0, r.offsets ?? Array(repeating: 0, count: n))
    }

    /// `k` covers round the ring from the front (fractional while turning): where it stands and how near the front it is.
    static func ring(_ k: Double) -> (sine: CGFloat, depth: CGFloat) {
        let a = k * GroupTuning.slotAngle
        return (CGFloat(sin(a)), CGFloat(cos(a)))
    }

    /// `i`'s place round the ring from `rotation` (the front's index, unwrapped), in (−n/2, n/2].
    static func offset(_ i: Int, rotation: Double, count n: Int) -> Double {
        let o = turned(rotation, count: n).offsets
        return o.indices.contains(i) ? o[i] : 0
    }

    /// The front's index for an unwrapped rotation.
    static func front(_ rotation: Double, count n: Int) -> Int { turned(rotation, count: n).front }
}

/// Q2: one Group's covers — `ids` in order, each `aspect` wide for its height.
struct GroupPresenter<Cover: View>: View {
    let ids: [String]
    let aspects: [CGFloat]
    let coverHeight: CGFloat
    let gap: CGFloat
    /// The width the host lets it use.
    let maxWidth: CGFloat
    /// Q7: the host's front (nil: the first).
    let featured: String?
    /// Q7: a turn the writer made has settled on a new front — the host saves it.
    var onFeature: (String) -> Void = { _ in }
    /// Q10: the host learns when it becomes (or stops being) a carousel.
    var onMode: (Bool) -> Void = { _ in }
    /// The host's cover for `id`; `front` false: a cover on the ring behind (tap turns, drag rotates — Q6).
    @ViewBuilder let cover: (_ id: String, _ front: Bool) -> Cover

    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @State private var carousel: Bool
    @State private var blend: Double
    /// The front's index, unwrapped (turning is continuous).
    @State private var rotation: Double
    @State private var dragStart: Double?
    #if os(macOS)
    @State private var wheel: ScrollWheelTurner?
    #endif

    init(ids: [String], aspects: [CGFloat], coverHeight: CGFloat, gap: CGFloat, maxWidth: CGFloat, featured: String?,
         onFeature: @escaping (String) -> Void = { _ in }, onMode: @escaping (Bool) -> Void = { _ in },
         @ViewBuilder cover: @escaping (_ id: String, _ front: Bool) -> Cover) {
        self.ids = ids
        self.aspects = aspects
        self.coverHeight = coverHeight
        self.gap = gap
        self.maxWidth = maxWidth
        self.featured = featured
        self.onFeature = onFeature
        self.onMode = onMode
        self.cover = cover
        let isCarousel = GroupGeometry(widths: aspects.map { $0 * coverHeight }, gap: gap, maxWidth: maxWidth).isCarousel(was: false)
        _carousel = State(initialValue: isCarousel)
        _blend = State(initialValue: isCarousel ? 1 : 0)
        _rotation = State(initialValue: Double(featured.flatMap { ids.firstIndex(of: $0) } ?? 0))
    }

    private var geometry: GroupGeometry { GroupGeometry(widths: aspects.map { $0 * coverHeight }, gap: gap, maxWidth: maxWidth) }
    private var frontIndex: Int { GroupGeometry.front(rotation, count: ids.count) }
    /// One cover's turn, on screen (Q6: one cover per cover-width moved).
    private var pitch: CGFloat { max(24, (geometry.widths.max() ?? coverHeight * 0.66) * 0.8) }

    var body: some View {
        let g = geometry
        GroupRing(ids: ids, geometry: g, coverHeight: coverHeight, rotation: rotation, blend: blend,
                  front: carousel ? frontIndex : nil, cover: cover, turnTo: turn(to:), turnBy: { turn(by: $0) }, rotate: rotate)
            .frame(width: g.width, height: coverHeight, alignment: .topLeading)
            .modifier(CarouselControls(enabled: carousel, turn: { turn(by: $0) }))
            #if os(macOS)
            .onHover { inside in hover(inside) }
            #endif
            .onChange(of: g, initial: false) { _, g in
                let now = g.isCarousel(was: carousel)
                guard now != carousel else { return }
                carousel = now
                withAnimation(reduceMotion ? nil : .easeInOut(duration: 0.35)) { blend = now ? 1 : 0 }
                onMode(now)
            }
            .onChange(of: featured) { _, f in follow(f) }
            .onChange(of: ids) { _, _ in follow(featured) }
            .onAppear { onMode(carousel) }
    }

    // MARK: — Turning (Q6)

    /// A drag on the ring away from the front cover turns it; released, it snaps to a cover.
    private var rotate: some Gesture {
        DragGesture(minimumDistance: 6)
            .onChanged { v in
                let start = dragStart ?? rotation
                dragStart = start
                rotation = start - Double(v.translation.width / pitch)
            }
            .onEnded { v in
                let start = dragStart ?? rotation
                dragStart = nil
                settle(at: (start - Double(v.predictedEndTranslation.width / pitch)).rounded())
            }
    }

    private func turn(by n: Int) { settle(at: rotation.rounded() + Double(n)) }

    /// A click on a back cover brings it to the front, the short way round.
    private func turn(to id: String) {
        guard let i = ids.firstIndex(of: id) else { return }
        settle(at: rotation + GroupGeometry.offset(i, rotation: rotation, count: ids.count))
    }

    private func settle(at target: Double) {
        withAnimation(reduceMotion ? nil : .spring(duration: 0.4)) { rotation = target }
        let f = ids[GroupGeometry.front(target, count: ids.count)]
        if f != (featured ?? ids.first) { onFeature(f) }
    }

    /// The host's front changed (Find…, an Undo, a drop): turn to it, the short way round.
    private func follow(_ f: String?) {
        guard dragStart == nil, !ids.isEmpty else { return }
        let i = f.flatMap { ids.firstIndex(of: $0) } ?? 0
        guard i != frontIndex else { return }
        withAnimation(reduceMotion ? nil : .spring(duration: 0.4)) {
            rotation = rotation.rounded() + GroupGeometry.offset(i, rotation: rotation.rounded(), count: ids.count)
        }
    }

    #if os(macOS)
    /// Q6: a sideways scroll (trackpad or wheel) over a carousel turns it; an upright one scrolls the page as ever.
    private func hover(_ inside: Bool) {
        if inside && carousel && wheel == nil {
            wheel = ScrollWheelTurner { dx in
                rotation -= Double(dx / pitch)
            } settle: {
                settle(at: rotation.rounded())
            }
        } else if !inside {
            wheel = nil
        }
    }
    #endif
}

/// The covers placed: a line (blend 0) or the ring (blend 1), and every frame between — so a turn goes round the ring, and the
/// change from overlap to carousel is one continuous motion (Q4).
private struct GroupRing<Cover: View, Rotate: Gesture>: View, Animatable {
    let ids: [String]
    let geometry: GroupGeometry
    let coverHeight: CGFloat
    var rotation: Double
    var blend: Double
    /// The front's index while a carousel; nil in a line (every cover its own).
    let front: Int?
    let cover: (String, Bool) -> Cover
    let turnTo: (String) -> Void
    let turnBy: (Int) -> Void
    let rotate: Rotate

    nonisolated var animatableData: AnimatablePair<Double, Double> {
        get { AnimatablePair(rotation, blend) }
        set { rotation = newValue.first; blend = newValue.second }
    }

    var body: some View {
        let g = geometry
        let xs = g.lineXs
        let t = CGFloat(blend)
        let turn = GroupGeometry.turned(rotation, count: ids.count)
        ZStack(alignment: .topLeading) {
            if front != nil {   // the ring's floor: a drag here turns it
                Color.clear.contentShape(Rectangle()).gesture(rotate).accessibilityHidden(true)
            }
            ForEach(Array(ids.enumerated()), id: \.element) { i, id in
                let w = g.widths[i]
                let k = turn.offsets[i]
                let (sine, depth) = GroupGeometry.ring(k)
                let near = (1 + depth) / 2                       // 1 at the front, 0 at the back
                let beyond = max(0, abs(k) - Double(GroupTuning.slots))
                let shown = CGFloat(max(0, 1 - beyond * 2))     // fades past the ninth
                let ringX = g.width / 2 + g.radius * sine - w / 2
                let x = xs[i] + (ringX - xs[i]) * t
                let y = -GroupTuning.lift * coverHeight * (1 - near) * t
                let scale = 1 - (1 - (GroupTuning.backScale + (1 - GroupTuning.backScale) * near)) * t
                let opacity = 1 - (1 - (GroupTuning.backOpacity + (1 - GroupTuning.backOpacity) * near) * shown) * t
                let isFront = front.map { $0 == i } ?? true
                cover(id, isFront)
                    .frame(width: w, height: coverHeight)
                    .scaleEffect(scale)
                    .shadow(color: .black.opacity(isFront && front != nil ? 0.35 : 0), radius: 6, y: 4)   // Q3: the front marked
                    .opacity(opacity)
                    .offset(x: x, y: y)
                    .zIndex(front == nil ? -Double(i) : Double(depth))
                    .allowsHitTesting(opacity > 0.05)
                    .modifier(BackCover(isBack: !isFront, turn: { turnTo(id) }, rotate: rotate))
                    .modifier(FrontPosition(active: isFront && front != nil, index: i, count: ids.count, turn: turnBy))
            }
        }
    }
}

/// Q6: a cover behind the front — a tap brings it round, a drag turns the ring; hidden from VoiceOver (the front speaks for it).
private struct BackCover<Rotate: Gesture>: ViewModifier {
    let isBack: Bool
    let turn: () -> Void
    let rotate: Rotate
    func body(content: Content) -> some View {
        if isBack {
            content
                .allowsHitTesting(false)   // the host's own taps, drags and menus are the front's alone
                .overlay(Color.clear.contentShape(Rectangle()).onTapGesture(perform: turn).gesture(rotate))
                .accessibilityHidden(true)
        } else {
            content
        }
    }
}

/// Q6: the front cover is the carousel to VoiceOver — it says where it is in the Group, and swiping up or down turns it.
private struct FrontPosition: ViewModifier {
    let active: Bool
    let index: Int
    let count: Int
    let turn: (Int) -> Void
    func body(content: Content) -> some View {
        if active {
            content
                .accessibilityValue("\(index + 1) of \(count)")
                .accessibilityAdjustableAction { d in
                    switch d {
                    case .increment: turn(1)
                    case .decrement: turn(-1)
                    @unknown default: break
                    }
                }
        } else {
            content
        }
    }
}

/// Q6: ← / → turn a carousel that has focus.
private struct CarouselControls: ViewModifier {
    let enabled: Bool
    let turn: (Int) -> Void
    func body(content: Content) -> some View {
        if enabled {
            content
                .focusable()
                .onKeyPress(.leftArrow) { turn(-1); return .handled }
                .onKeyPress(.rightArrow) { turn(1); return .handled }
        } else {
            content
        }
    }
}

#if os(macOS)
/// Q6: sideways scrolling while the pointer is over a carousel turns it; anything mostly vertical passes on to the page.
@MainActor final class ScrollWheelTurner {
    private var monitor: Any?
    private var quiet: Task<Void, Never>?

    init(turn: @escaping @MainActor (CGFloat) -> Void, settle: @escaping @MainActor () -> Void) {
        monitor = NSEvent.addLocalMonitorForEvents(matching: .scrollWheel) { [weak self] e in
            guard abs(e.scrollingDeltaX) > abs(e.scrollingDeltaY), e.scrollingDeltaX != 0 else { return e }
            MainActor.assumeIsolated {
                turn(e.hasPreciseScrollingDeltas ? e.scrollingDeltaX : e.scrollingDeltaX * 12)
                self?.quiet?.cancel()
                self?.quiet = Task { @MainActor in
                    try? await Task.sleep(for: .milliseconds(160))
                    guard !Task.isCancelled else { return }
                    settle()
                }
            }
            return nil
        }
    }

    isolated deinit {
        if let monitor { NSEvent.removeMonitor(monitor) }
    }
}
#endif

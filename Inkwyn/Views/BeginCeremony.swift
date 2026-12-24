import SwiftUI

// EP-065 S8 (SP-302, T-0932): Begin a Story's ceremony (Q9, Q10). It starts only once the work is made and in the Keep: the Mosaic
// comes apart, the Keep appears, the passages gather at the new Folio's place in their order, and the real Folio takes theirs.

@Observable @MainActor final class BeginCeremony {
    /// A passage in the order: where it left the Mosaic (0…1 of the view), and how much it holds.
    struct Piece: Equatable { let from: CGPoint; let weight: Double }

    nonisolated static let part = 0.8, gather = 1.6, dissolve = 0.6

    private(set) var projectID: String?
    private(set) var pieces: [Piece] = []
    private(set) var parting = false
    private(set) var gathering: Date?
    @ObservationIgnored private(set) var playing: Task<Void, Never>?
    @ObservationIgnored private weak var keep: KeepModel?
    #if os(macOS)
    @ObservationIgnored private var keys: Any?
    #endif

    func play(_ projectID: String, title: String, pieces: [Piece], keep: KeepModel, reduceMotion: Bool) {
        end()
        keep.shelfExpanded = false
        keep.select(projectID: projectID)
        AccessibilityNotification.Announcement("\(title) has begun. It is in the Keep.").post()
        guard !reduceMotion else { keep.choose(.keep); return }
        self.keep = keep
        self.projectID = projectID
        self.pieces = pieces
        keep.awaitArrival(of: projectID)
        #if os(macOS)
        keys = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] e in
            MainActor.assumeIsolated { self?.end() }
            return e
        }
        #endif
        withAnimation(.easeIn(duration: Self.part)) { parting = true }
        playing = Task { [weak self] in
            try? await Task.sleep(for: .seconds(Self.part))
            guard !Task.isCancelled else { return }
            keep.choose(.keep)
            self?.gathering = Date()
            try? await Task.sleep(for: .seconds(Self.gather))
            guard !Task.isCancelled else { return }
            keep.arrive(projectID, over: Self.dissolve)
            try? await Task.sleep(for: .seconds(Self.dissolve))
            guard !Task.isCancelled else { return }
            self?.finish()
        }
    }

    /// A click, a tap or a key: the finished Keep, at once.
    func end() {
        guard let id = projectID else { return }
        playing?.cancel()
        keep?.choose(.keep)
        keep?.arrive(id, over: 0.2)
        finish()
    }

    private func finish() {
        projectID = nil
        pieces = []
        parting = false
        gathering = nil
        #if os(macOS)
        if let k = keys { NSEvent.removeMonitor(k); keys = nil }
        #endif
    }

    /// Each piece's place in the Folio: a strip of its page, in order, as tall as its share of the words.
    nonisolated static func strips(_ weights: [Double], in page: CGRect) -> [CGRect] {
        let total = weights.reduce(0) { $0 + max($1, 1) }
        var y = page.minY
        return weights.map { w in
            let h = page.height * max(w, 1) / total
            defer { y += h }
            return CGRect(x: page.minX, y: y, width: page.width, height: h * 0.9)
        }
    }

    /// How far piece `i` of `n` has come at `elapsed` seconds: one after another, all home by `gather`.
    nonisolated static func progress(_ i: Int, of n: Int, at elapsed: Double) -> Double {
        let each = 0.9, start = n > 1 ? (gather - each) * Double(i) / Double(n - 1) : 0
        let t = min(max((elapsed - start) / each, 0), 1)
        return t * t * (3 - 2 * t)
    }
}

/// Over the destinations while it plays: the gathering passages, and the click that ends it.
struct BeginCeremonyLayer: View {
    @Environment(AppEnvironment.self) private var env

    var body: some View {
        let ceremony = env.beginning
        if let id = ceremony.projectID {
            GeometryReader { geo in
                TimelineView(.animation(paused: ceremony.gathering == nil)) { t in
                    Canvas { ctx, size in
                        guard let start = ceremony.gathering, let page = env.keep.page(of: id, in: size) else { return }
                        Self.draw(ceremony.pieces, at: t.date.timeIntervalSince(start), onto: page, size, ctx)
                    }
                }
                .frame(width: geo.size.width, height: geo.size.height)
            }
            .contentShape(Rectangle())
            .onTapGesture { ceremony.end() }
            .accessibilityHidden(true)
        }
    }

    static func draw(_ pieces: [BeginCeremony.Piece], at elapsed: Double, onto page: CGRect, _ size: CGSize, _ ctx: GraphicsContext) {
        var ctx = ctx
        ctx.opacity = min(elapsed / 0.3, 1) * (1 - min(max((elapsed - BeginCeremony.gather) / BeginCeremony.dissolve, 0), 1))
        let strips = BeginCeremony.strips(pieces.map(\.weight), in: page)
        for (i, (p, to)) in zip(pieces, strips).enumerated() {
            let k = BeginCeremony.progress(i, of: pieces.count, at: elapsed)
            let from = CGRect(x: p.from.x * size.width - 45, y: p.from.y * size.height - 30, width: 90, height: 60)
            let r = CGRect(x: from.minX + (to.minX - from.minX) * k, y: from.minY + (to.minY - from.minY) * k,
                           width: from.width + (to.width - from.width) * k, height: from.height + (to.height - from.height) * k)
            let paper = Path(roundedRect: r, cornerRadius: 2)
            ctx.fill(paper, with: .style(Destination.surface))
            ctx.stroke(paper, with: .style(.secondary), lineWidth: min(1, r.height / 4))
        }
    }
}

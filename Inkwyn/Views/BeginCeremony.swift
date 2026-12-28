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

/// [I-0450] A story made in the background: how far it has come, on every destination; then where it is, or why not.
struct StoryNotice: View {
    @Environment(AppEnvironment.self) private var env
    @State private var showingSkipped = false

    var body: some View {
        if let s = env.story, s.making || s.told || s.error != nil {
            VStack(alignment: .leading, spacing: 8) {
                HStack(alignment: .firstTextBaseline) {
                    Text(Self.words(s)).fixedSize(horizontal: false, vertical: true).frame(maxWidth: .infinity, alignment: .leading)
                    if !s.making {
                        Button("Dismiss", systemImage: "xmark") { env.story = nil }.labelStyle(.iconOnly).buttonStyle(.borderless)
                    }
                }
                if s.making {
                    Group { if let f = s.fraction { ProgressView(value: f) } else { ProgressView() } }
                        .progressViewStyle(.linear)
                        .accessibilityLabel("Making “\(s.title)”")
                }
                if let id = s.projectID {
                    Button("Show in the Keep") {
                        env.story = nil
                        env.beginning.play(id, title: s.title, pieces: [], keep: env.keep, reduceMotion: true)
                    }
                    if !s.skipped.isEmpty { Button("What Was Not Linked…") { showingSkipped = true } }
                }
            }
            .font(.callout)
            .padding(12)
            .frame(maxWidth: 300)
            .background(.regularMaterial, in: .rect(cornerRadius: 12))
            .overlay { RoundedRectangle(cornerRadius: 12).stroke(.separator) }
            .accessibilityElement(children: .contain)
            .onChange(of: s.making) { if let now = env.story, !now.making { AccessibilityNotification.Announcement(Self.words(now)).post() } }
            .sheet(isPresented: $showingSkipped) { SkippedList(title: s.title, skipped: s.skipped) }
        }
    }

    static func words(_ s: AppEnvironment.Story) -> String {
        if let why = s.error { return "“\(s.title)” could not be begun: \(why)" }
        if s.making { return "Making “\(s.title)”…" }
        return "“\(s.title)” has begun. It is in the Keep." + (s.skipped.isEmpty ? "" : " Not everything could be linked.")
    }
}

/// SP-302 Q5: what could not come with it.
private struct SkippedList: View {
    let title: String, skipped: [MosaicBegun.Skipped]
    @Environment(\.dismiss) private var dismiss

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("“\(title)” Has Begun").font(.title2).fontWeight(.semibold)
            Text("Every word is in it. These could not be linked:")
            ScrollView {
                VStack(alignment: .leading, spacing: 6) {
                    ForEach(skipped, id: \.self) { s in
                        switch s.why {
                        case .work: Text("\(s.name): the work is not available, so its characters and places could not be read.")
                        case .world: Text("\(s.name): its World is not available.")
                        case .link: Text("\(s.name): the link could not be made.")
                        }
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .frame(maxHeight: 260)
            HStack { Spacer(); Button("Done") { dismiss() }.keyboardShortcut(.defaultAction) }
        }
        .padding(24)
        .frame(minWidth: 320, idealWidth: 420)
    }
}

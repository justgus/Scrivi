import SwiftUI
import ImageIO
import UniformTypeIdentifiers
#if os(iOS)
import PhotosUI
#endif

// EP-061 S5a (SP-250, T-0730): the Folio's generated glyph — drawn from the core's design, committed as an image, shown on the
// Folio, its volumes and its spine; Another Symbol and the History.

/// A design drawn square: the field colour, the strokes in ink. What is committed (as an image) is exactly this.
struct GlyphArt: View {
    let design: ArtworkDesign

    var body: some View {
        Canvas { ctx, size in
            ctx.fill(Path(CGRect(origin: .zero, size: size)), with: .color(Color(hex: design.colour.field) ?? .gray))
            Self.drawStrokes(design, upTo: design.strokes.count, in: CGRect(origin: .zero, size: size), &ctx)
        }
    }

    /// The first `count` strokes, in ink (a design's border in its accent) — the drawn-in appearance draws them one by one.
    static func drawStrokes(_ design: ArtworkDesign, upTo count: Int, in rect: CGRect, _ ctx: inout GraphicsContext) {
        let ink = Color(hex: design.colour.ink) ?? .black
        let accent = design.colour.accent.flatMap { Color(hex: $0) } ?? ink
        for stroke in design.strokes.prefix(count) {
            ctx.fill(path(stroke.outline, in: rect.size).offsetBy(dx: rect.minX, dy: rect.minY),
                     with: .color(stroke.tone == "accent" ? accent : ink))
        }
    }

    static func path(_ outline: [Double], in size: CGSize) -> Path {
        var p = Path()
        for i in stride(from: 0, to: outline.count - 1, by: 2) {
            let pt = CGPoint(x: outline[i] * size.width, y: outline[i + 1] * size.height)
            if i == 0 { p.move(to: pt) } else { p.addLine(to: pt) }
        }
        p.closeSubpath()
        return p
    }

    /// The committed appearance: the design at `side` pixels, as PNG data (Q4/Q10 — what is drawn from then on).
    @MainActor static func png(_ design: ArtworkDesign, side: Double = 512) -> Data? {
        let renderer = ImageRenderer(content: GlyphArt(design: design).frame(width: side, height: side))
        renderer.scale = 1
        guard let image = renderer.cgImage else { return nil }
        return pngData(image)
    }

    static func pngData(_ image: CGImage) -> Data? {
        let data = NSMutableData()
        guard let dest = CGImageDestinationCreateWithData(data, UTType.png.identifier as CFString, 1, nil) else { return nil }
        CGImageDestinationAddImage(dest, image, nil)
        return CGImageDestinationFinalize(dest) ? data as Data : nil
    }

    /// D3: the writer's chosen image, no larger than 1600 px on its long side, decoded now (the file is the writer's, outside
    /// any package; its security scope is held only while this runs).
    nonisolated static func cover(from source: CGImageSource) -> CGImage? {
        CGImageSourceCreateThumbnailAtIndex(source, 0, [kCGImageSourceCreateThumbnailFromImageAlways: true,
                                                        kCGImageSourceCreateThumbnailWithTransform: true,
                                                        kCGImageSourceShouldCacheImmediately: true,
                                                        kCGImageSourceThumbnailMaxPixelSize: 1600] as CFDictionary)
    }

    /// A committed image from the package, for drawing — DECODED NOW. Called inside the project's security scope
    /// (`withProjectPath`); a lazily decoded image would read the file at draw time, after the scope has closed, and on the
    /// Mac (projects outside the sandbox) draw nothing (SP-250 live pass).
    nonisolated static func load(_ path: String) -> CGImage? {
        guard let src = CGImageSourceCreateWithURL(URL(fileURLWithPath: path) as CFURL, nil) else { return nil }
        return CGImageSourceCreateImageAtIndex(src, 0, [kCGImageSourceShouldCacheImmediately: true] as CFDictionary)
    }
}

/// R2-Q5: Folio Artwork ▸ — on a Folio's menu and a spine's.
/// SP-251 D2: Another Symbol (the mode it is in) · Glyph · Generated Design · Cover Image… · History… — the mode it is in is
/// not offered.
struct FolioArtworkMenu: View {
    let work: KeepWork
    @Binding var history: Bool
    @Binding var cover: Bool
    @Environment(AppEnvironment.self) private var env

    var body: some View {
        let keep = env.keep, mode = keep.artworkMode(work)
        Menu("Folio Artwork") {
            Button("Another Symbol") { Task { await keep.anotherSymbol(work) } }
            if mode != "glyph" { Button("Glyph") { Task { await keep.newArtwork(work, design: false) } } }
            if mode != "design" { Button("Generated Design") { Task { await keep.newArtwork(work, design: true) } } }
            Button("Cover Image…") { cover = true }
            Divider()
            Button("History…") { history = true }
        }
    }
}

/// SP-251 D3: the writer's own image — chosen, shown in the Folio's mature (2:3) shape, dragged to place what is cut, then used
/// (a new History entry) or cancelled (nothing changes).
struct CoverSheet: View {
    let work: KeepWork
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    @State private var image: CGImage?
    @State private var focus = CGPoint(x: 0.5, y: 0.5)
    @State private var dragFrom: CGPoint?
    @State private var importing = false
    #if os(iOS)
    @State private var photo: PhotosPickerItem?
    #endif
    private static let frame = CGSize(width: 200, height: 300)

    var body: some View {
        VStack(spacing: 14) {
            Text("Cover Image").font(.title2).fontWeight(.semibold)
            preview
            Text(image == nil ? "Choose an image. It fills the Folio and is never stretched." : "Drag to choose what the Folio shows.")
                .font(.caption).foregroundStyle(.secondary)
            HStack {
                Button("Choose from Files…") { importing = true }
                #if os(iOS)
                PhotosPicker("Choose from Photos", selection: $photo, matching: .images)
                #endif
            }
            HStack {
                Button("Cancel", role: .cancel) { dismiss() }.keyboardShortcut(.cancelAction)
                Spacer()
                Button("Use This Cover") {
                    guard let image else { return }
                    let keep = env.keep, work = work, focus = focus
                    Task { await keep.commitCover(work, image: image, focus: focus) }
                    dismiss()
                }
                .keyboardShortcut(.defaultAction)
                .disabled(image == nil)
            }
        }
        .padding(20)
        .frame(minWidth: 300)
        .fileImporter(isPresented: $importing, allowedContentTypes: [.image]) { result in
            guard case .success(let url) = result else { return }
            let scoped = url.startAccessingSecurityScopedResource()
            defer { if scoped { url.stopAccessingSecurityScopedResource() } }
            if let src = CGImageSourceCreateWithURL(url as CFURL, nil) { use(GlyphArt.cover(from: src)) }
        }
        #if os(iOS)
        .onChange(of: photo) { _, item in
            Task {
                if let data = try? await item?.loadTransferable(type: Data.self),
                   let src = CGImageSourceCreateWithData(data as CFData, nil) { use(GlyphArt.cover(from: src)) }
            }
        }
        #endif
    }

    private func use(_ chosen: CGImage?) {
        image = chosen
        focus = CGPoint(x: 0.5, y: 0.5)
    }

    @ViewBuilder private var preview: some View {
        let f = Self.frame
        ZStack {
            Rectangle().fill(Color.secondary.opacity(0.12))
            if let image {
                let k = max(f.width / Double(image.width), f.height / Double(image.height))
                let dw = Double(image.width) * k, dh = Double(image.height) * k
                Image(decorative: image, scale: 1).resizable()
                    .frame(width: dw, height: dh)
                    .offset(x: (f.width - dw) * focus.x + (dw - f.width) / 2, y: (f.height - dh) * focus.y + (dh - f.height) / 2)
                    .gesture(DragGesture()
                        .onChanged { v in
                            let from = dragFrom ?? focus
                            dragFrom = from
                            let ox = max(dw - f.width, 1), oy = max(dh - f.height, 1)
                            focus = CGPoint(x: min(max(from.x - v.translation.width / ox, 0), 1),
                                            y: min(max(from.y - v.translation.height / oy, 0), 1))
                        }
                        .onEnded { _ in dragFrom = nil })
            }
        }
        .frame(width: f.width, height: f.height)
        .clipShape(RoundedRectangle(cornerRadius: 4))
        .overlay(RoundedRectangle(cornerRadius: 4).stroke(Color.secondary.opacity(0.5)))
        .accessibilityLabel(image == nil ? "No cover chosen" : "The cover, as the Folio shows it")
    }
}

/// Inkwyn Settings ▸ Keep (S6 adds the Ground and the Weave here).
/// SP-252 Q8 (T-0736, AC12): Inkwyn Settings ▸ Keep — the Ground, the Weave (SP-253), Rest, the Shelf's side and the glyph style. Each change shows at once (Interaction §S06). Restore Keep Defaults resets THIS section only — never
/// artwork, arrangement or History (AC-S07).
struct KeepSettingsView: View {
    @Environment(AppEnvironment.self) private var env
    @AppStorage(KeepModel.groundActivityKey) private var activity = GroundActivity.calm.rawValue
    @AppStorage(KeepModel.groundProminenceKey) private var prominence = GroundStyle.Prominence.normal.rawValue
    @AppStorage(KeepModel.groundComplexityKey) private var complexity = ""   // "" — the device's default (Q11)
    @AppStorage(KeepModel.weaveActivityKey) private var weaveActivity = GroundActivity.calm.rawValue
    @AppStorage(KeepModel.weaveDensityKey) private var density = ""   // "" — the device's default (Q2)
    @AppStorage(KeepModel.weaveResponsivenessKey) private var responsiveness = WeaveResponsiveness.gentle.rawValue
    @AppStorage(KeepModel.restKey) private var resting = false
    @AppStorage(KeepModel.artworkStyleKey) private var glyphStyle = ArtworkStyle.any.rawValue

    var body: some View {
        let keep = env.keep
        Form {
            Section("Ground") {
                Picker("Activity", selection: $activity) {
                    ForEach(GroundActivity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Prominence", selection: $prominence) {
                    ForEach(GroundStyle.Prominence.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Complexity", selection: Binding(get: { complexity.isEmpty ? keep.groundComplexity : complexity },
                                                        set: { complexity = $0 })) {
                    ForEach(["simple", "balanced", "rich"], id: \.self) { Text($0.capitalized).tag($0) }
                }
            }
            Section("Weave") {   // SP-253 Q8
                Picker("Activity", selection: $weaveActivity) {
                    ForEach(GroundActivity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Density", selection: Binding(get: { density.isEmpty ? keep.weaveDensity : density }, set: { density = $0 })) {
                    ForEach(WeaveDensity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Responsiveness", selection: $responsiveness) {   // Q6: how far it answers the hand
                    ForEach(WeaveResponsiveness.allCases) { Text($0.name).tag($0.rawValue) }
                }
            }
            Section {
                Toggle("Rest", isOn: $resting)
                Text("Rest stills the Ground's and the Weave's ambient motion. A change to the works on the Keep still shows.")
                    .font(.caption).foregroundStyle(.secondary)
            }
            Section("Shelf") {
                Picker("Side", selection: Binding(get: { keep.shelfSide }, set: { keep.setShelfSide($0) })) {
                    Text("On the Left").tag("left")
                    Text("On the Right").tag("right")
                }
            }
            Section("Artwork") { ArtworkStyleSetting() }
            Section {
                Button("Restore Keep Defaults") {
                    activity = GroundActivity.calm.rawValue
                    prominence = GroundStyle.Prominence.normal.rawValue
                    complexity = ""
                    weaveActivity = GroundActivity.calm.rawValue
                    density = ""
                    responsiveness = WeaveResponsiveness.gentle.rawValue
                    resting = false
                    glyphStyle = ArtworkStyle.any.rawValue
                    keep.setShelfSide("right")
                }
            } footer: {
                Text("Resets only these settings. Your works, their arrangement and their artwork are untouched.")
            }
        }
        .formStyle(.grouped)
        .navigationTitle("Keep")
    }
}

/// R3: Inkwyn Settings ▸ Keep ▸ Artwork ▸ Style — the style a new glyph is drawn in; Any chooses one at random.
struct ArtworkStyleSetting: View {
    @AppStorage(KeepModel.artworkStyleKey) private var style = ArtworkStyle.any.rawValue

    var body: some View {
        Picker("Glyph Style", selection: $style) {
            ForEach(ArtworkStyle.allCases) { s in Text(s.name).tag(s.rawValue) }
        }
        Text("New glyphs, and Another Symbol, are drawn in this style. A work keeps the glyph it has.")
            .font(.caption).foregroundStyle(.secondary)
    }
}

/// K24 / R2-Q2: every committed glyph, newest first; Use This Design commits a copy as a new entry.
struct ArtworkHistorySheet: View {
    let work: KeepWork
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    @State private var history: ArtworkHistory?
    @State private var images: [String: CGImage] = [:]
    @State private var failure: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Folio Artwork History").font(.title2).fontWeight(.semibold)
            if let failure {
                Text(failure).foregroundStyle(.secondary)
            } else if let history {
                ScrollView {
                    LazyVGrid(columns: [GridItem(.adaptive(minimum: 120), spacing: 12)], spacing: 12) {
                        ForEach(history.entries.reversed()) { e in entry(e, current: e.entryID == history.current) }
                    }
                }
            } else {
                ProgressView()
            }
            HStack { Spacer(); Button("Done") { dismiss() }.keyboardShortcut(.defaultAction) }
        }
        .padding(20)
        .frame(minWidth: 320, minHeight: 360)
        .task { await read() }
    }

    @ViewBuilder private func entry(_ e: ArtworkHistory.Entry, current: Bool) -> some View {
        VStack(spacing: 6) {
            Group {
                if let img = images[e.entryID] { Image(decorative: img, scale: 1).resizable() } else { GlyphArt(design: e.design) }
            }
            .frame(width: 120, height: 120)
            .clipShape(RoundedRectangle(cornerRadius: 6))
            .overlay(RoundedRectangle(cornerRadius: 6).stroke(current ? Color.accentColor : .clear, lineWidth: 3))
            .accessibilityLabel("\(e.design.style.capitalized) glyph, \(date(e.committedAt))\(current ? ", current" : "")")
            Text(date(e.committedAt)).font(.caption).foregroundStyle(.secondary)
            if current {
                Text("Current").font(.caption.weight(.semibold))
            } else {
                Button("Use This Design") {
                    Task {
                        await env.keep.restoreArtwork(work, entryID: e.entryID)
                        await read()
                    }
                }
                .controlSize(.small)
            }
        }
    }

    private func date(_ iso: String) -> String {
        (try? Date(iso, strategy: .iso8601))?.formatted(date: .abbreviated, time: .shortened) ?? iso
    }

    private func read() async {
        let work = work
        let engine = env.keep.engineForArtwork
        let r = await Task.detached { () -> Result<(ArtworkHistory, [String: CGImage]), Error> in
            Result {
                try KeepModel.withProjectPath(of: work) { root in
                    let h = try engine.artworkHistory(projectRootPath: root)
                    var images: [String: CGImage] = [:]
                    for e in h.entries { images[e.entryID] = GlyphArt.load((root as NSString).appendingPathComponent(e.image)) }
                    return (h, images)
                }
            }
        }.value
        switch r {
        case .success(let (h, i)): history = h; images = i
        case .failure(let e): failure = (e as? ScriviError)?.message ?? e.localizedDescription
        }
    }
}

import SwiftUI
import ImageIO
import UniformTypeIdentifiers

// EP-061 S5a (SP-250, T-0730): the Folio's generated glyph — drawn from the core's design, committed as an image, shown on the
// Folio, its volumes and its spine; Another Symbol and the History.

/// A design drawn square: the field colour, the strokes in ink. What is committed (as an image) is exactly this.
struct GlyphArt: View {
    let design: ArtworkDesign

    var body: some View {
        Canvas { ctx, size in
            ctx.fill(Path(CGRect(origin: .zero, size: size)), with: .color(Color(hex: design.colour.field) ?? .gray))
            let ink = Color(hex: design.colour.ink) ?? .black
            for stroke in design.strokes {
                ctx.fill(Self.path(stroke.outline, in: size), with: .color(ink))
            }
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
        let data = NSMutableData()
        guard let dest = CGImageDestinationCreateWithData(data, UTType.png.identifier as CFString, 1, nil) else { return nil }
        CGImageDestinationAddImage(dest, image, nil)
        return CGImageDestinationFinalize(dest) ? data as Data : nil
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
struct FolioArtworkMenu: View {
    let work: KeepWork
    @Binding var history: Bool
    @Environment(AppEnvironment.self) private var env

    var body: some View {
        Menu("Folio Artwork") {
            Button("Another Symbol") { Task { await env.keep.anotherSymbol(work) } }
            Button("History…") { history = true }
        }
    }
}

/// Inkwyn Settings ▸ Keep (S6 adds the Ground and the Weave here).
struct KeepSettingsView: View {
    var body: some View {
        Form {
            Section("Artwork") { ArtworkStyleSetting() }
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

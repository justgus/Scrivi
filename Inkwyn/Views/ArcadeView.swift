import SwiftUI
import UniformTypeIdentifiers
#if !os(macOS)
import QuickLook   // ⚠️ never on the Mac: it brings ImageKit's NSObject `isSelectable`, which ManuscriptFinderClient then overrides
#endif
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// EP-064 S2 (SP-268): the Arcade's surface. Rulings: docs/Sprints/Sprint-SP-268.md.
//   Q6 — the study's arch (piers on plinths, a round head with a keystone, the name on the baseline); its width follows its
//        members up to a maximum, past which the covers overlap (TU-20); rows wrap to the width over a fixed Ground and Weave.
//   Q7 — drag: within an arch reorders; to another asks Move / Copy / Cancel; to the edge of an arch (between arches) makes an
//        arch of its own; a work onto a work names a Collection; a Collection's plate moves the arch.
//   Q9 — every gesture has a command (the context menus, the destination menu, VoiceOver).
//   Q10, Q11 — Add a Work… and Get Info…. Q13 — Organize… and Find…. Q14 — Settings ▸ Arcade.

/// TU-20: the arches' measures for a spacing — set in the live pass.
struct ArchMetrics {
    let coverHeight: CGFloat, gap: CGFloat
    let pier: CGFloat = 12, inset: CGFloat = 10, plate: CGFloat = 30, coverGap: CGFloat = 8
    /// SP-273 Q13: a Collection's plate carries a second line (its shown work's title), always, so the arch does not jump.
    let subtitle: CGFloat = 14
    /// The width the arches' rows may use.
    var available: CGFloat = .infinity
    /// Past this inner width the covers overlap; SP-269 Q5: never wider than the surface allows.
    var maxInner: CGFloat { max(coverHeight * 0.66, min(coverHeight * 3.2, available - 2 * (pier + inset))) }
    init(_ spacing: String, available: CGFloat = .infinity) {
        self.available = available
        switch spacing {
        case "compact": coverHeight = 100; gap = 18
        case "spacious": coverHeight = 140; gap = 52
        default: coverHeight = 120; gap = 32
        }
    }
}

struct ArcadeSurface: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    var body: some View {
        let arcade = env.arcade
        VStack(spacing: 12) {
            if arcade.finding { ArcadeFindBar().padding(.top, 72).padding(.horizontal, 24) }
            if arcade.arrangement.arches.isEmpty {
                Spacer()
                VStack(spacing: 12) {   // the glyph, name and invitation over an empty Arcade
                    Image(Destination.arcade.glyph).resizable().scaledToFit().frame(width: 64, height: 64).foregroundStyle(.secondary)
                    Text(Destination.arcade.name).font(.largeTitle.weight(.semibold))
                    Text("Add the works you read and study. Each stands in its own arch until you gather them into Collections.")
                        .font(.callout).foregroundStyle(.secondary).multilineTextAlignment(.center).frame(maxWidth: 420)
                }
                .padding(24).background(.regularMaterial, in: RoundedRectangle(cornerRadius: 16))   // SP-275 Q4: legible over any sky
                Spacer()
            } else {
                ArcadeArches().padding(.top, arcade.finding ? 0 : 56)
                    .animation(reduceMotion ? nil : .easeInOut(duration: 1), value: arcade.lighting)   // SP-280: the rise's end, once
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .coordinateSpace(.named(ArcadeModel.groundSpace))
        .background {   // SP-275 Q2: the sky and the Weave, fixed while the arches scroll
            ZStack {
                ArcadeSkyLayer().allowsHitTesting(false)
                DestinationWeaveLayer(source: arcade, activityKey: ArcadeModel.weaveActivityKey, restKey: ArcadeModel.restKey,
                                      responsivenessKey: ArcadeModel.weaveResponsivenessKey)
                    .environment(\.colorScheme, arcade.lighting.skyDark ? .dark : .light)   // Q5: its palette by the sky
                    .colorMultiply(arcade.lighting.weave.color)
                    .animation(reduceMotion ? nil : .easeInOut(duration: 1), value: arcade.lighting)
                    .allowsHitTesting(false).accessibilityHidden(true)
                    .task(id: arcade.groundInputs) { arcade.refreshGround() }
            }
        }
        .overlay(alignment: .bottom) {
            GeometryReader { g in   // SP-303: on the earth, never over the sky, whatever the window's height
                Inscription(words: Destination.arcade.invitation, place: .arcade,
                            ground: arcade.sky == nil ? nil : arcade.skyLighting.earth.scaled(0.9).color, foot: 0) { arcade.pick() }
                    .transformEnvironment(\.colorScheme) { if arcade.sky != nil { $0 = .dark } }   // Q7: the earth is dark by day too
                    .frame(maxWidth: .infinity)
                    .frame(height: g.size.height * (1 - (arcade.sky?.scene?.view.horizon ?? 0.9)))
                    .frame(maxHeight: .infinity, alignment: .bottom)
            }
        }
        .overlay(alignment: .top) {
            VStack(spacing: 8) {
                if let error = arcade.error {
                    // A15: a Button, so the keyboard and VoiceOver can dismiss it too.
                    Button { arcade.error = nil } label: { Text(error).font(.callout).foregroundStyle(.red) }
                        .buttonStyle(.plain).accessibilityHint("Dismisses the message")
                }
                if let p = arcade.bulkProgress {   // SP-269 Q16: a bulk add, in the background
                    HStack(spacing: 10) {
                        ProgressView(value: Double(p.done), total: Double(max(p.total, 1))).frame(width: 120)
                        Text("Adding \(min(p.done + 1, p.total)) of \(p.total)…").monospacedDigit()
                        Button("Stop") { arcade.stopBulk() }
                    }
                    .padding(.horizontal, 14).padding(.vertical, 8)
                    .background(.regularMaterial, in: Capsule())
                }
                if let working = arcade.working {   // SP-270: an export or import running
                    HStack(spacing: 10) { ProgressView().controlSize(.small); Text(working) }
                        .padding(.horizontal, 14).padding(.vertical, 8)
                        .background(.regularMaterial, in: Capsule())
                }
                if let notice = arcade.notice {   // Q12: no question asked — one Undo puts it back
                    HStack {
                        Text(notice)
                        Button("Undo") { arcade.undoManager.undo(); arcade.notice = nil }
                    }
                    .padding(.horizontal, 14).padding(.vertical, 8)
                    .background(.regularMaterial, in: Capsule())
                }
            }
            .padding(.top, 64).padding(.horizontal)
        }
        .task {
            arcade.createdBy = env.identityResult?.identityID ?? ""
            await arcade.load()
            arcade.arrive(reduceMotion: reduceMotion)   // SP-280: the first showing in a launch only
        }
        .endsArrival(arcade.arrival)
        .background(DestinationUndoResponder(undoManager: arcade.undoManager, claim: !arcade.finding,
                                             token: arcade.selection.first?.id))
        .background {   // Q13: ⌘F (Find… is in the destination menu too)
            Button("Find…") { arcade.finding = true }.keyboardShortcut("f", modifiers: .command)
                .opacity(0).frame(width: 0, height: 0).accessibilityHidden(true)
            // SP-271 Q13: Return reads the chosen work (not while Find…'s Return steps through matches).
            let chosen = arcade.selection.count == 1 ? arcade.work(arcade.selection.first?.work) : nil
            Button("Read") { if let chosen { Task { await arcade.read(chosen) } } }.keyboardShortcut(.return, modifiers: [])
                .disabled(chosen == nil || chosen?.isMissing == true || arcade.finding)
                .opacity(0).frame(width: 0, height: 0).accessibilityHidden(true)
        }
        // SP-269 Q19: folders as well as files.
        .fileImporter(isPresented: Bindable(arcade).picking, allowedContentTypes: arcade.pickingFolder ? [.folder] : [.item, .folder],
                      allowsMultipleSelection: true) { result in
            if case .success(let urls) = result { arcade.admit(urls) }
        }
        .sheet(item: Bindable(arcade).admitting) { ArcadeAdmitSheet(source: $0.url) }
        .sheet(item: Bindable(arcade).bulk) { ArcadeBulkSheet(bulk: $0) }
        .alert(arcade.bulkFailures.count == 1 ? "One file could not be added" : "\(arcade.bulkFailures.count) files could not be added",
               isPresented: Binding(get: { !arcade.bulkFailures.isEmpty }, set: { if !$0 { arcade.bulkFailures = [] } })) {
            Button("OK") {}
        } message: {   // SP-269 Q16: never silent
            let shown = arcade.bulkFailures.prefix(12).joined(separator: "\n")
            Text(arcade.bulkFailures.count > 12 ? shown + "\n…and \(arcade.bulkFailures.count - 12) more" : shown)
        }
        // SP-269 Q19: files and folders dropped from the Finder (or Files) are added as Add a Work… adds them.
        .dropDestination(for: URL.self) { urls, _ in
            let files = urls.filter(\.isFileURL)
            if !files.isEmpty { env.arcade.admit(files) }
            return !files.isEmpty
        }
        .sheet(item: Bindable(arcade).informing) { ArcadeInfoSheet(work: $0) }
        // SP-271: the Reader full screen on iPad and iPhone (Q11); a protected work's reason (Q13); Quick Look for the rest (Q8).
        .alert(arcade.refused.map { "“\($0.title)” is protected by its publisher" } ?? "",
               isPresented: Binding(get: { arcade.refused != nil }, set: { if !$0 { arcade.refused = nil } }), presenting: arcade.refused) { w in
            if let path = w.originalPath { Button(ArcadeModel.externalName(w)) { arcade.openExternally(URL(fileURLWithPath: path)) } }
            Button("OK", role: .cancel) {}
        } message: { _ in Text("It uses DRM. Inkwyn can keep it, but cannot open it.") }
        #if !os(macOS)
        .fullScreenCover(item: Bindable(arcade).readerSession) { ArcadeReaderView(session: $0) }
        .quickLookPreview(Bindable(arcade).quickLook)
        #endif
        .sheet(item: Bindable(arcade).exporting) { ArcadeExportSheet(request: $0) }       // SP-270
        .sheet(item: Bindable(arcade).importing) { ArcadeImportSheet(pending: $0) }
        .background {   // ⚠️ one .fileImporter per view: these sit on views of their own
            Color.clear
                .fileImporter(isPresented: Bindable(arcade).pickingPackage, allowedContentTypes: [AppEnvironment.collectionType]) { result in
                    if case .success(let url) = result { Task { await arcade.offerImport(url) } }
                }
            Color.clear
                .fileImporter(isPresented: Bindable(arcade).choosingAssociation, allowedContentTypes: [.item, .folder]) { result in
                    let w = arcade.associating
                    arcade.associating = nil
                    if case .success(let url) = result, let w { Task { await arcade.associate(w, url) } }
                }
        }
        .alert("This is not the file that was exported", isPresented: Binding(get: { arcade.mismatch != nil },
                                                                            set: { if !$0 { arcade.mismatch = nil } }),
               presenting: arcade.mismatch) { m in
            Button("Use It Anyway") { Task { await arcade.associate(m.work, m.url, force: true) } }
            Button("Cancel", role: .cancel) {}
        } message: { m in
            Text("“\(m.url.lastPathComponent)” differs from the document “\(m.work.title)” was exported with. Its title and details stay as they are.")
        }
        .sheet(item: Bindable(arcade).naming) { ArcadeNamingSheet(naming: $0) }
        .sheet(item: Bindable(arcade).editing) { ArcadeEditSheet(edit: $0) }
        .sheet(isPresented: Bindable(arcade).organizing) { ArcadeOrganizeSheet() }
        .confirmationDialog(dropTitle(arcade.dropChoice), isPresented: Binding(get: { arcade.dropChoice != nil },
                                                                               set: { if !$0 { arcade.dropChoice = nil } }),
                            titleVisibility: .visible, presenting: arcade.dropChoice) { choice in
            Button("Move") { arcade.resolve(choice, copy: false) }
            Button("Copy") { arcade.resolve(choice, copy: true) }
            Button("Cancel", role: .cancel) {}
        } message: { choice in
            Text(dropMessage(choice))
        }
        .transaction { if reduceMotion { $0.animation = nil } }
    }

    private func dropTitle(_ c: ArcadeDropChoice?) -> String {
        guard let c else { return "" }
        let title = env.arcade.work(c.work)?.title ?? "the work"
        switch c.target {
        case .collection(let id, _): return "“\(title)” to \(env.arcade.collection(id)?.name ?? "the Collection")"
        case .space: return "“\(title)” to an arch of its own"
        }
    }

    private func dropMessage(_ c: ArcadeDropChoice) -> String {
        let fromName = env.arcade.collection(c.from)?.name
        return fromName.map { "Move takes it out of \($0). Copy leaves it there too." }
            ?? "Move takes it from its own arch. Copy leaves that arch where it is."
    }
}

// MARK: — The arches

/// Q6: the arches in rows that wrap to the width, each row on one baseline, scrolling.
private struct ArcadeArches: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @State private var width: CGFloat = .infinity

    var body: some View {
        let arcade = env.arcade
        let m = ArchMetrics(arcade.arrangement.spacing, available: max(0, width - 48))   // less the padding
        ScrollViewReader { proxy in
            ScrollView {
                ArchRows(gap: m.gap) {
                    ForEach(Array(arcade.arrangement.arches.enumerated()), id: \.element.id) { index, arch in
                        ArchView(arch: arch, index: index, metrics: m).id(arch.id)
                    }
                }
                .padding(24)
                .padding(.bottom, 104)   // clear of Add a Story
                .animation(reduceMotion ? nil : .easeInOut(duration: 0.2), value: arcade.arrangement)
            }
            // Q7: a drop below every arch is an arch of its own at the end.
            .onDrop(of: [.text], delegate: SpaceDrop(arcade: arcade))
            .onGeometryChange(for: CGFloat.self, of: { $0.size.width }) { width = $0 }
            .onChange(of: arcade.scrollTarget) { _, id in
                guard let id else { return }
                withAnimation(reduceMotion ? nil : .default) { proxy.scrollTo(id, anchor: .center) }
                arcade.scrollTarget = nil
            }
        }
        .contentShape(Rectangle())
        .onTapGesture { arcade.selection = [] }
        #if os(macOS)
        .onExitCommand { arcade.selection = [] }
        #endif
    }
}

/// Rows that wrap, each row's arches on one baseline (bottoms aligned), centred.
private struct ArchRows: Layout {
    let gap: CGFloat

    private func rows(_ sizes: [CGSize], width: CGFloat) -> [[Int]] {
        var rows: [[Int]] = [[]]
        var x: CGFloat = 0
        for (i, s) in sizes.enumerated() {
            if !rows[rows.count - 1].isEmpty, x + s.width > width { rows.append([]); x = 0 }
            rows[rows.count - 1].append(i)
            x += s.width + gap
        }
        return rows
    }

    func sizeThatFits(proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) -> CGSize {
        let sizes = subviews.map { $0.sizeThatFits(.unspecified) }
        let width = proposal.width ?? sizes.map(\.width).reduce(0, +)
        let rs = rows(sizes, width: width)
        let height = rs.map { r in r.map { sizes[$0].height }.max() ?? 0 }.reduce(0, +) + gap * CGFloat(max(rs.count - 1, 0))
        return CGSize(width: width, height: height)
    }

    func placeSubviews(in bounds: CGRect, proposal: ProposedViewSize, subviews: Subviews, cache: inout ()) {
        let sizes = subviews.map { $0.sizeThatFits(.unspecified) }
        var y = bounds.minY
        for r in rows(sizes, width: bounds.width) {
            let h = r.map { sizes[$0].height }.max() ?? 0
            let w = r.map { sizes[$0].width }.reduce(0, +) + gap * CGFloat(max(r.count - 1, 0))
            var x = bounds.minX + max(0, (bounds.width - w) / 2)
            for i in r {
                subviews[i].place(at: CGPoint(x: x, y: y + h - sizes[i].height), proposal: ProposedViewSize(sizes[i]))
                x += sizes[i].width + gap
            }
            y += h + gap
        }
    }
}

/// The study's arch: two piers on plinths, a round head with a keystone. `rise`: the head's height above its spring line.
struct ArchShape: Shape {
    let pier: CGFloat
    let rise: CGFloat

    func path(in r: CGRect) -> Path {
        var p = Path()
        let k: CGFloat = 0.5523   // a quarter ellipse as one cubic
        let spring = r.minY + rise
        func head(_ p: inout Path, x0: CGFloat, x1: CGFloat, ry: CGFloat, reverse: Bool) {
            let rx = (x1 - x0) / 2, cx = x0 + rx, top = spring - ry
            if !reverse {
                p.addCurve(to: CGPoint(x: cx, y: top), control1: CGPoint(x: x0, y: spring - ry * k), control2: CGPoint(x: cx - rx * k, y: top))
                p.addCurve(to: CGPoint(x: x1, y: spring), control1: CGPoint(x: cx + rx * k, y: top), control2: CGPoint(x: x1, y: spring - ry * k))
            } else {
                p.addCurve(to: CGPoint(x: cx, y: top), control1: CGPoint(x: x1, y: spring - ry * k), control2: CGPoint(x: cx + rx * k, y: top))
                p.addCurve(to: CGPoint(x: x0, y: spring), control1: CGPoint(x: cx - rx * k, y: top), control2: CGPoint(x: x0, y: spring - ry * k))
            }
        }
        p.move(to: CGPoint(x: r.minX, y: r.maxY))
        p.addLine(to: CGPoint(x: r.minX, y: spring))
        head(&p, x0: r.minX, x1: r.maxX, ry: rise, reverse: false)
        p.addLine(to: CGPoint(x: r.maxX, y: r.maxY))
        p.addLine(to: CGPoint(x: r.maxX - pier, y: r.maxY))
        p.addLine(to: CGPoint(x: r.maxX - pier, y: spring))
        head(&p, x0: r.minX + pier, x1: r.maxX - pier, ry: max(rise - pier, 4), reverse: true)
        p.addLine(to: CGPoint(x: r.minX + pier, y: r.maxY))
        p.closeSubpath()
        // plinths and the keystone
        p.addRect(CGRect(x: r.minX - 3, y: r.maxY - 6, width: pier + 6, height: 6))
        p.addRect(CGRect(x: r.maxX - pier - 3, y: r.maxY - 6, width: pier + 6, height: 6))
        let ks = min(14, r.width * 0.12)
        p.move(to: CGPoint(x: r.midX - ks, y: r.minY + 1))
        p.addLine(to: CGPoint(x: r.midX + ks, y: r.minY + 1))
        p.addLine(to: CGPoint(x: r.midX + ks * 0.7, y: r.minY + min(rise * 0.4, 16)))
        p.addLine(to: CGPoint(x: r.midX - ks * 0.7, y: r.minY + min(rise * 0.4, 16)))
        p.closeSubpath()
        return p
    }
}

/// Where a drop on an arch points (Q7).
private struct ArchDropHint: Equatable {
    enum Zone: Equatable { case before, after, into(Int), onto }
    let arch: String
    let zone: Zone
}

/// One arch: a Collection's members, or one work standing alone; the name on its baseline.
private struct ArchView: View {
    @Environment(AppEnvironment.self) private var env
    let arch: ArcadeArrangement.Arch
    let index: Int
    let metrics: ArchMetrics
    @State private var hint: ArchDropHint?

    private var members: [String] {
        switch arch { case .collection(let c): c.members; case .work(let w): [w] }
    }

    var body: some View {
        let arcade = env.arcade
        let m = metrics
        let works = members.compactMap { arcade.work($0) }
        let ids = works.map(\.collectedID)
        let aspects = works.map { ArcadeModel.aspect($0) }
        // SP-269: side by side, overlapping past the maximum, a carousel past the onset (the shared presenter; TU-20).
        let geo = GroupGeometry(widths: aspects.map { $0 * m.coverHeight }, gap: m.coverGap, maxWidth: m.maxInner)
        let widths = geo.widths
        let xs = geo.lineXs
        let inner = works.isEmpty ? m.coverHeight * 0.66 : geo.width
        let front: Int? = arcade.carousels.contains(arch.id) ? (arcade.featured(arch.id).flatMap { ids.firstIndex(of: $0) } ?? 0) : nil
        let width = inner + 2 * (m.pier + m.inset)
        let rise = min(width / 2 * 0.95, m.coverHeight * 0.55)
        let coverTop = rise * 0.7
        let plateHeight = m.plate + (collectionName == nil ? 0 : m.subtitle)
        let height = coverTop + m.coverHeight + plateHeight + 14
        // Q10: a carousel takes a drop after its front only.
        let mids = front != nil ? [] : widths.indices.map { m.pier + m.inset + xs[$0] + widths[$0] / 2 }
        // SP-275 Q4: the stone lit by the sky, not the theme — the face towards the light brighter; its shadow falls away from it.
        let light = arcade.lighting
        let faces = light.side >= 0 ? [light.stoneShade.color, light.stoneLit.color] : [light.stoneLit.color, light.stoneShade.color]

        ZStack(alignment: .topLeading) {
            ArchShape(pier: m.pier, rise: rise).fill(LinearGradient(colors: faces, startPoint: .leading, endPoint: .trailing))
                .shadow(color: .black.opacity(light.shadowOpacity), radius: 6, x: light.shadowOffset.width, y: light.shadowOffset.height)
            ArchShape(pier: m.pier, rise: rise).stroke(hintsInto ? Color.accentColor : light.edge.color, lineWidth: hintsInto ? 2.5 : 0.8)
            Group {
                if works.isEmpty {
                    Text("Empty").font(.callout).foregroundStyle(.secondary)
                        .padding(.horizontal, 8).padding(.vertical, 2).background(.regularMaterial, in: Capsule())
                        .frame(width: inner, height: m.coverHeight)
                } else {
                    GroupPresenter(ids: ids, aspects: aspects, coverHeight: m.coverHeight, gap: m.coverGap, maxWidth: m.maxInner,
                                   featured: arcade.featured(arch.id),
                                   onFeature: { w in if case .collection(let c) = arch { arcade.feature(c.collectionID, w) } },
                                   onMode: { on in
                                       guard case .collection(let c) = arch else { return }
                                       if on { arcade.carousels.insert(c.collectionID) } else { arcade.carousels.remove(c.collectionID) }
                                   }) { id, _ in
                        if let w = arcade.work(id) {
                            ArcadeCoverCell(work: w, occurrence: ArcadeOccurrence(arch: arch.id, work: id), height: m.coverHeight,
                                            collectionName: collectionName)
                        }
                    }
                }
            }
            .offset(x: m.pier + m.inset, y: coverTop)
            plate.frame(width: width - 2 * m.pier, height: plateHeight)
                .background(.background.opacity(0.88), in: RoundedRectangle(cornerRadius: 4))   // Q4: the theme's, legible at any hour
                .offset(x: m.pier, y: height - plateHeight - 6)
            marker(width: width, mids: mids, top: coverTop,
                   frontEdge: front.map { m.pier + m.inset + inner / 2 + widths[$0] / 2 })
        }
        .frame(width: width, height: height, alignment: .topLeading)
        .recedes(recedesWhole)
        .onGeometryChange(for: CGPoint.self, of: { let f = $0.frame(in: .named(ArcadeModel.groundSpace)); return CGPoint(x: f.midX, y: f.midY) }) {
            arcade.coverCentres[arch.id] = $0
        }
        .onDrop(of: [.text], delegate: ArchDrop(arch: arch, index: index, width: width, edge: max(18, width * 0.16), mids: mids,
                                                front: front, arcade: arcade, hint: $hint))
    }

    private var collectionName: String? { if case .collection(let c) = arch { c.name } else { nil } }
    private var hintsInto: Bool { if case .into = hint?.zone { true } else { hint?.zone == .onto } }

    /// A Collection: its whole arch recedes when Find… matches none of it (its covers recede one by one otherwise).
    private var recedesWhole: Bool {
        guard case .collection = arch else { return false }
        return env.arcade.recedes(ArcadeOccurrence(arch: arch.id, work: nil))
    }

    /// The name on the baseline: a Collection's (its plate drags the arch, and has the Collection's menu); a work's title.
    @ViewBuilder private var plate: some View {
        let arcade = env.arcade
        switch arch {
        case .collection(let c):
            let o = ArcadeOccurrence(arch: c.collectionID, work: nil)
            VStack(spacing: 1) {
                Text(c.name).font(.system(.callout, design: .serif).weight(.semibold)).lineLimit(1)
                Text(shownTitle(c)).font(.system(.caption2, design: .serif)).foregroundStyle(.secondary).lineLimit(1)
                    .frame(height: metrics.subtitle)
            }
                .padding(.horizontal, 6)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .background { if arcade.isSelected(o) { RoundedRectangle(cornerRadius: 4).stroke(Color.accentColor, lineWidth: 2) } }
                .contentShape(Rectangle())
                .onTapGesture { arcade.select(o, extend: ArcadeCoverCell.extending) }
                .onDrag { arcade.dragging = o; return NSItemProvider(object: o.id as NSString) }
                .contextMenu { ArcadeActions.collection(c, arcade) }
                .accessibilityElement(children: .ignore)
                .accessibilityLabel("\(c.name), a Collection of \(c.members.count) \(c.members.count == 1 ? "work" : "works")"
                                    + (c.description.isEmpty ? "" : ", \(c.description)"))
                .accessibilityAddTraits(.isButton)
                .accessibilityActions { ArcadeActions.collection(c, arcade) }
        case .work(let id):
            Text(arcade.work(id)?.title ?? "").font(.system(.caption, design: .serif)).lineLimit(1)
                .padding(.horizontal, 6)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .accessibilityHidden(true)   // the cover says it
        }
    }

    /// SP-273 Q13: the title under a Collection's name — a carousel's front work, always; otherwise the work of this arch
    /// selected most recently; else nothing. (VoiceOver: hidden — the plate's label is set above and each cover says its title.)
    private func shownTitle(_ c: ArcadeCollection) -> String {
        let arcade = env.arcade
        let present = c.members.filter { arcade.work($0) != nil }
        let id: String?
        if arcade.carousels.contains(arch.id) {
            id = arcade.featured(arch.id).flatMap { present.contains($0) ? $0 : nil } ?? present.first
        } else {
            id = arcade.selection.last { $0.arch == arch.id && $0.work != nil }?.work
        }
        return id.flatMap { arcade.work($0)?.title } ?? ""
    }

    /// Q7: where the drop lands — a bar at the arch's edge (an arch of its own there), or a caret between covers.
    @ViewBuilder private func marker(width: CGFloat, mids: [CGFloat], top: CGFloat, frontEdge: CGFloat?) -> some View {
        if let hint {
            switch hint.zone {
            case .before: Capsule().fill(Color.accentColor).frame(width: 4).offset(x: -metrics.gap / 2 - 2)
            case .after: Capsule().fill(Color.accentColor).frame(width: 4).offset(x: width + metrics.gap / 2 - 2)
            case .into(let i):
                let x = frontEdge ?? (i == 0 ? metrics.pier + metrics.inset / 2 : i >= mids.count ? width - metrics.pier - metrics.inset / 2
                    : (mids[i - 1] + mids[i]) / 2)
                Capsule().fill(Color.accentColor).frame(width: 3, height: metrics.coverHeight).offset(x: x - 1.5, y: top)
            case .onto: EmptyView()
            }
        }
    }
}

/// A work's cover in an arch: its image in its own proportions, or a generated cover.
private struct ArcadeCoverCell: View {
    @Environment(AppEnvironment.self) private var env
    let work: CollectedWork
    let occurrence: ArcadeOccurrence
    let height: CGFloat
    let collectionName: String?

    var body: some View {
        let arcade = env.arcade
        let selected = arcade.isSelected(occurrence)
        ArcadeCoverArt(work: work)
            .colorMultiply(arcade.lighting.cover.color)   // SP-275 Q4: tinted ≤ 15 %, never below 85 %
            .frame(width: height * ArcadeModel.aspect(work), height: height)
            .overlay(RoundedRectangle(cornerRadius: 3).stroke(Color.accentColor, lineWidth: selected ? 3 : 0))
            .recedes(arcade.recedes(occurrence))
            .onGeometryChange(for: CGPoint.self, of: { let f = $0.frame(in: .named(ArcadeModel.groundSpace)); return CGPoint(x: f.midX, y: f.midY) }) {
                arcade.coverCentres[occurrence.id] = $0
                arcade.coverWidth = height * ArcadeModel.aspect(work)
            }
            .contentShape(Rectangle())
            .onTapGesture(count: 2) { Task { await arcade.read(work) } }   // SP-271 Q13: Read
            .onTapGesture { arcade.select(occurrence, extend: Self.extending) }
            .onDrag {   // Q7: one drag, one op; a cancelled one changes nothing
                arcade.dragging = occurrence
                return NSItemProvider(object: occurrence.id as NSString)
            }
            .contextMenu { ArcadeActions.work(occurrence, arcade) }
            .accessibilityElement(children: .ignore)
            .accessibilityLabel(ArcadeModel.spokenLabel(work, in: collectionName))
            .accessibilityAddTraits(selected ? [.isButton, .isSelected] : .isButton)
            .accessibilityAction { arcade.select(occurrence) }
            .accessibilityActions { ArcadeActions.work(occurrence, arcade) }
    }

    /// Q8: ⌘- or ⇧-click adds to the selection on the Mac.
    static var extending: Bool {
        #if os(macOS)
        !NSEvent.modifierFlags.intersection([.command, .shift]).isEmpty
        #else
        false
        #endif
    }
}

/// The cover: the image the work came with or was given, else one made from its seed with its title.
struct ArcadeCoverArt: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.colorScheme) private var scheme
    let work: CollectedWork

    var body: some View {
        Group {
            if let path = work.coverPath, let cg = env.arcade.coverArt[path] {   // I-0411: decoded once, off the main thread
                let image = Image(decorative: cg, scale: 1)
                // Fill the frame given, then clip: a scaledToFill image alone takes its own proportions, and a wide scan spilled past it.
                Color.clear.overlay { image.resizable().scaledToFill() }
            } else {
                let design = work.cover.seed.flatMap { env.arcade.design($0) }
                VStack(spacing: 0) {
                    if let design { GlyphArt(design: design).aspectRatio(1, contentMode: .fit) }
                    VStack(spacing: 4) {
                        Text(work.title).font(.system(.callout, design: .serif).weight(.semibold)).lineLimit(3)
                        if let by = work.contributors?.first?.name { Text(by).font(.system(.caption2, design: .serif)).lineLimit(1) }
                    }
                    .multilineTextAlignment(.center).padding(6).frame(maxHeight: .infinity)
                }
                .background(scheme == .dark ? Color(white: 0.3) : Color(red: 0.985, green: 0.972, blue: 0.945))
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: 3))
        .saturation(work.isMissing ? 0 : 1).opacity(work.isMissing ? 0.45 : 1)   // SP-270 Q11: ghosted; the exact look is the live pass's
        .overlay { if work.protected { Image(systemName: "lock.fill").font(.caption).padding(4).foregroundStyle(.secondary) } }
        .overlay(alignment: .bottomTrailing) {
            if work.isMissing {
                Image(systemName: "questionmark.circle.fill").font(.caption).padding(4).foregroundStyle(.secondary)
                    .help("Document missing — Associate a File… makes it whole")
            }
        }
        .overlay(alignment: .top) { ArcadeRibbon(work: work) }   // SP-271 Q12
        .shadow(radius: 2, y: 1)
        .task(id: work.coverPath) { if let p = work.coverPath { await env.arcade.loadCovers([p]) } }   // I-0411: if not preloaded
    }
}

/// SP-271 Q12 (AC-A08): the reading ribbon across the cover's top — none when unread, filled to the fraction read, full with a
/// check when read (the completed look is P, ruled in the live pass). A click resumes. Its measures are TU-21.
private struct ArcadeRibbon: View {
    @Environment(AppEnvironment.self) private var env
    let work: CollectedWork
    static let height: CGFloat = 5

    var body: some View {
        if let r = work.reading, !r.isUnread {
            let fraction = r.isRead ? 1 : min(max(r.fraction ?? 0, 0.03), 1)   // a work just begun still shows it is begun
            GeometryReader { g in
                ZStack(alignment: .leading) {
                    Rectangle().fill(.black.opacity(0.25))
                    Rectangle().fill(Color.accentColor).frame(width: g.size.width * fraction)
                }
                .frame(height: Self.height)
                .overlay(alignment: .trailing) {
                    if r.isRead {
                        Image(systemName: "checkmark.circle.fill").font(.system(size: 11)).foregroundStyle(.white, Color.accentColor)
                            .offset(x: -3, y: Self.height + 4)
                    }
                }
            }
            .frame(height: Self.height + 8, alignment: .top)   // a taller target than the band itself
            .contentShape(Rectangle())
            .onTapGesture { Task { await env.arcade.read(work) } }
            .accessibilityHidden(true)   // the cover's label says it
        }
    }
}

// MARK: — Drops (Q7): only performDrop changes anything, so a cancelled drag changes nothing

private struct ArchDrop: DropDelegate {
    let arch: ArcadeArrangement.Arch
    let index: Int
    let width: CGFloat
    let edge: CGFloat
    let mids: [CGFloat]
    /// SP-269 Q10: a carousel's front index — a drop into it goes after the front.
    let front: Int?
    let arcade: ArcadeModel
    @Binding var hint: ArchDropHint?

    @MainActor private func zone(_ info: DropInfo) -> ArchDropHint.Zone? {
        guard let d = arcade.dragging else { return nil }
        let x = info.location.x
        if x < edge { return .before }
        if x > width - edge { return .after }
        guard let w = d.work else { return nil }   // a Collection's plate only moves between arches
        switch arch {
        case .collection(let c):
            if d.arch != c.collectionID && c.members.contains(w) { return nil }
            if let front { return .into(front + 1) }
            return .into(mids.filter { $0 < x }.count)
        case .work(let t):
            // Converging: a work standing alone onto another.
            return d.arch == w && t != w ? .onto : nil
        }
    }

    func validateDrop(info: DropInfo) -> Bool { MainActor.assumeIsolated { arcade.dragging != nil } }

    func dropUpdated(info: DropInfo) -> DropProposal? {
        MainActor.assumeIsolated {
            let z = zone(info)
            hint = z.map { ArchDropHint(arch: arch.id, zone: $0) }
            arcade.holdWeave(at: arch.id)
            return DropProposal(operation: z == nil ? .forbidden : .move)
        }
    }

    func dropExited(info: DropInfo) {
        MainActor.assumeIsolated {
            hint = nil
            arcade.releaseWeave()
        }
    }

    func performDrop(info: DropInfo) -> Bool {
        MainActor.assumeIsolated {
            defer { hint = nil; arcade.dragging = nil; arcade.releaseWeave() }
            guard let z = zone(info), let d = arcade.dragging else { return false }
            let space = z == .after ? index + 1 : index
            switch (z, d.work) {
            case (.before, nil), (.after, nil): arcade.place(d.arch, at: space)
            case (.before, let w?), (.after, let w?): arcade.drop(w, from: d.arch, atSpace: space)
            case (.into(let i), let w?): arcade.drop(w, from: d.arch, into: arch.id, at: i)
            case (.onto, let w?): arcade.converge(w, onto: arch.id)
            default: return false
            }
            return true
        }
    }
}

/// Below every arch: an arch of its own at the end.
private struct SpaceDrop: DropDelegate {
    let arcade: ArcadeModel
    func validateDrop(info: DropInfo) -> Bool { MainActor.assumeIsolated { arcade.dragging != nil } }
    func dropUpdated(info: DropInfo) -> DropProposal? { DropProposal(operation: .move) }
    func performDrop(info: DropInfo) -> Bool {
        MainActor.assumeIsolated {
            defer { arcade.dragging = nil; arcade.releaseWeave() }
            guard let d = arcade.dragging else { return false }
            let end = arcade.arrangement.arches.count
            if let w = d.work { arcade.drop(w, from: d.arch, atSpace: end) } else { arcade.place(d.arch, at: end) }
            return true
        }
    }
}

// MARK: — Commands (Q9): the context menus, the destination menu and VoiceOver share them

@MainActor enum ArcadeActions {
    @ViewBuilder static func work(_ o: ArcadeOccurrence, _ arcade: ArcadeModel) -> some View {
        if let id = o.work, let w = arcade.work(id) {
            let inCollection = o.arch != id
            // SP-271 Q13: Read / Resume, Open for Reference, Restart, Mark as Read / Unread, and the system's viewer.
            let started = w.reading.map { !$0.isUnread && $0.position != nil } ?? false
            Button(started ? "Resume" : "Read") { Task { await arcade.read(w) } }.disabled(w.isMissing)
            Button("Open for Reference") { Task { await arcade.read(w, mode: .reference) } }.disabled(w.isMissing)
            if started { Button("Restart") { Task { await arcade.read(w, restart: true) } }.disabled(w.isMissing) }
            if w.reading?.isRead == true { Button("Mark as Unread") { arcade.mark(o, read: false) } }
            else { Button("Mark as Read") { arcade.mark(o, read: true) } }
            if let path = w.originalPath { Button(ArcadeModel.externalName(w)) { arcade.openExternally(URL(fileURLWithPath: path)) } }
            Divider()
            Button("Get Info…") { arcade.informing = w }
            if w.isMissing { Button("Associate a File…") { arcade.associateFile(for: w) } }   // SP-270 Q12
            Divider()
            sendMenu(o, id, arcade, copy: false)
            sendMenu(o, id, arcade, copy: true)
            if inCollection {
                if !arcade.standsAlone(id) { Button("Stand Alone") { arcade.standAlone(o) } }
                Button("Remove from Collection") { arcade.removeFromCollection(o) }
            }
            let (earlier, later) = nudgeable(o, arcade)
            Button("Move Earlier") { arcade.nudge(o, by: -1) }.disabled(!earlier)
            Button("Move Later") { arcade.nudge(o, by: 1) }.disabled(!later)
            Divider()
            Button("Remove from the Arcade", role: .destructive) { arcade.remove(o) }
        }
    }

    static func sendMenu(_ o: ArcadeOccurrence, _ id: String, _ arcade: ArcadeModel, copy: Bool) -> some View {
        let others = arcade.collections.filter { $0.collectionID != o.arch && !$0.members.contains(id) }
        return Menu(copy ? "Copy to Collection" : "Move to Collection") {
            ForEach(others) { c in Button(c.name) { arcade.send(o, to: c.collectionID, copy: copy) } }
            if !others.isEmpty { Divider() }
            Button("New Collection…") { arcade.naming = ArcadeNaming(origin: .moveTo(arcade.actedOn(o), copy: copy), suggested: "") }
        }
    }

    @ViewBuilder static func collection(_ c: ArcadeCollection, _ arcade: ArcadeModel) -> some View {
        let o = ArcadeOccurrence(arch: c.collectionID, work: nil)
        Button("Rename…") { arcade.editing = ArcadeCollectionEdit(collection: c, field: .name) }
        Button("Describe…") { arcade.editing = ArcadeCollectionEdit(collection: c, field: .description) }
        let (earlier, later) = nudgeable(o, arcade)
        Button("Move Earlier") { arcade.nudge(o, by: -1) }.disabled(!earlier)
        Button("Move Later") { arcade.nudge(o, by: 1) }.disabled(!later)
        Divider()
        Button("Export Collection…") { arcade.exporting = ArcadeExportRequest(collectionID: c.collectionID) }   // SP-270 Q14
        Divider()
        Button("Delete Collection", role: .destructive) { arcade.deleteCollection(c.collectionID) }
    }

    /// Whether Move Earlier / Later can move `o`: within its Collection, or its arch among the arches.
    static func nudgeable(_ o: ArcadeOccurrence, _ arcade: ArcadeModel) -> (Bool, Bool) {
        if let w = o.work, o.arch != w, let c = arcade.collection(o.arch), let i = c.members.firstIndex(of: w) {
            return (i > 0, i < c.members.count - 1)
        }
        guard let i = arcade.archIndex(o.arch) else { return (false, false) }
        return (i > 0, i < arcade.arrangement.arches.count - 1)
    }
}

/// The destination menu's commands for the work or Collection last chosen: always all of them, grey where they do not apply.
struct ArcadeChosenCommands: View {
    let arcade: ArcadeModel

    var body: some View {
        let o = arcade.selection.last, id = o?.work, w = arcade.work(id), c = id == nil ? o.flatMap { arcade.collection($0.arch) } : nil
        let started = w?.reading.map { !$0.isUnread && $0.position != nil } ?? false, closed = w == nil || w?.isMissing == true
        let inCollection = w != nil && o?.arch != id
        Button(started ? "Resume" : "Read") { if let w { Task { await arcade.read(w) } } }.disabled(closed)
        Button("Open for Reference") { if let w { Task { await arcade.read(w, mode: .reference) } } }.disabled(closed)
        Button("Restart") { if let w { Task { await arcade.read(w, restart: true) } } }.disabled(closed || !started)
        let isRead = w?.reading?.isRead == true
        Button(isRead ? "Mark as Unread" : "Mark as Read") { if let o { arcade.mark(o, read: !isRead) } }.disabled(w == nil)
        Button(w.map(ArcadeModel.externalName) ?? "Open in Another App") {
            if let path = w?.originalPath { arcade.openExternally(URL(fileURLWithPath: path)) }
        }
        .disabled(w?.originalPath == nil)
        Divider()
        Button("Get Info…") { arcade.informing = w }.disabled(w == nil)
        Button("Associate a File…") { if let w { arcade.associateFile(for: w) } }.disabled(w?.isMissing != true)
        Divider()
        if let o, let id, w != nil {
            ArcadeActions.sendMenu(o, id, arcade, copy: false)
            ArcadeActions.sendMenu(o, id, arcade, copy: true)
        } else {
            Menu("Move to Collection") {}.disabled(true)
            Menu("Copy to Collection") {}.disabled(true)
        }
        Button("Stand Alone") { if let o { arcade.standAlone(o) } }.disabled(!inCollection || id.map(arcade.standsAlone) == true)
        Button("Remove from Collection") { if let o { arcade.removeFromCollection(o) } }.disabled(!inCollection)
        Button("Rename…") { if let c { arcade.editing = ArcadeCollectionEdit(collection: c, field: .name) } }.disabled(c == nil)
        Button("Describe…") { if let c { arcade.editing = ArcadeCollectionEdit(collection: c, field: .description) } }.disabled(c == nil)
        let (earlier, later) = o.map { ArcadeActions.nudgeable($0, arcade) } ?? (false, false)
        Button("Move Earlier") { if let o { arcade.nudge(o, by: -1) } }.disabled(!earlier)
        Button("Move Later") { if let o { arcade.nudge(o, by: 1) } }.disabled(!later)
        Divider()
        Button("Remove from the Arcade", role: .destructive) { if let o { arcade.remove(o) } }.disabled(w == nil)
        Button("Delete Collection", role: .destructive) { if let c { arcade.deleteCollection(c.collectionID) } }.disabled(c == nil)
    }
}

// MARK: — Sheets

/// Q10: what Add a Work… found in the file, before anything is written.
/// T-0811, T-0812 (SP-269 Q16, Q17): one sheet for many files — what each turned out to be, whether to skip what is already
/// here, and where they all go.
struct ArcadeBulkSheet: View {
    @Environment(AppEnvironment.self) private var env
    let bulk: ArcadeBulk
    @State private var skipDuplicates = true
    @State private var target: ArcadeBulkTarget = .ownArches
    @State private var name = ""
    @State private var adding = false

    var body: some View {
        let arcade = env.arcade
        let live = arcade.bulk ?? bulk   // the rows fill in as the files are read
        VStack(alignment: .leading, spacing: 14) {
            Text("Add \(live.items.count) Works").font(.title2.weight(.semibold))
            if live.read < live.items.count {
                ProgressView("Reading \(live.read) of \(live.items.count)…", value: Double(live.read), total: Double(live.items.count))
            }
            List(live.items) { item in
                HStack {
                    VStack(alignment: .leading, spacing: 2) {
                        Text(item.title).lineLimit(1)
                        Text(item.url.lastPathComponent).font(.caption).foregroundStyle(.secondary).lineLimit(1)
                    }
                    Spacer()
                    if let problem = item.problem {
                        Text(problem).font(.caption).foregroundStyle(.red).lineLimit(1)
                    } else {
                        if item.already { Text("Already in the Arcade").font(.caption).foregroundStyle(.orange) }
                        if item.isProtected { Text("Protected").font(.caption).foregroundStyle(.orange) }
                        if let f = item.format { Text(HallModel.formatName(f)).font(.caption).foregroundStyle(.secondary) }
                    }
                }
                .accessibilityElement(children: .combine)
            }
            .frame(minHeight: 220)
            Toggle("Skip works already in the Arcade", isOn: $skipDuplicates)
            Picker("Put them in", selection: $target) {
                Text("Their own arches").tag(ArcadeBulkTarget.ownArches)
                Text("A new Collection").tag(ArcadeBulkTarget.newCollection)
                if !arcade.collections.isEmpty {
                    Divider()
                    ForEach(arcade.collections) { c in Text(c.name).tag(ArcadeBulkTarget.existing(c.collectionID)) }
                }
            }
            if target == .newCollection {
                TextField("Collection name", text: $name)
            }
            Text("They are added in file-name order; adding cannot be undone, but each can be removed.")
                .font(.caption).foregroundStyle(.secondary)
            HStack {
                Spacer()
                Button("Cancel") { arcade.cancelBulk() }.keyboardShortcut(.cancelAction)
                Button("Add \(live.items.count)") {
                    adding = true
                    arcade.addBulk(target: target, name: name, skipDuplicates: skipDuplicates)
                }
                .keyboardShortcut(.defaultAction)
                .disabled(target == .newCollection && name.trimmingCharacters(in: .whitespaces).isEmpty)
            }
        }
        .padding(24)
        .frame(minWidth: 560, minHeight: 520)
        .onAppear { name = bulk.suggestedName.isEmpty ? (bulk.items.first?.title ?? "") : bulk.suggestedName }
        .onDisappear { if !adding && env.arcade.bulk?.id == bulk.id { env.arcade.cancelBulk() } }
    }
}

struct ArcadeAdmitSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let source: URL
    @State private var preview: ArcadeAdmitResult?
    @State private var pdf: (facts: ArcadePDFFacts, coverPath: String?)?
    @State private var title = ""
    @State private var failure: String?
    @State private var adding = false
    @State private var scoped = false

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("Add a Work").font(.title2.weight(.semibold))
            Text(source.lastPathComponent).foregroundStyle(.secondary)
            if let p = preview {
                HStack(alignment: .top, spacing: 16) {
                    if let path = pdf?.coverPath, let image = EditionCover.image(path) {
                        image.resizable().scaledToFit().frame(width: 96).clipShape(RoundedRectangle(cornerRadius: 3)).shadow(radius: 2)
                    }
                    Form {
                        TextField("Title", text: $title)
                        if let s = p.subtitle { LabeledContent("Subtitle", value: s) }
                        if let c = p.contributors, !c.isEmpty {
                            LabeledContent("By", value: c.map { $0.role == "author" ? $0.name : "\($0.name) (\($0.role))" }.joined(separator: ", "))
                        }
                        if let v = p.publisher { LabeledContent("Publisher", value: v) }
                        if let v = p.published { LabeledContent("Published", value: v) }
                        if let v = p.language { LabeledContent("Language", value: v) }
                        if let ids = p.identifiers, !ids.isEmpty {
                            LabeledContent("Identifiers", value: ids.map { "\($0.scheme.uppercased()) \($0.value)" }.joined(separator: ", "))
                        }
                        LabeledContent("Format", value: HallModel.formatName(p.format))
                        LabeledContent("Cover", value: p.hasCover == true ? "Its own" : "One will be made from its title")
                    }
                    .formStyle(.grouped)
                }
                if p.protected == true {
                    Text("Protected — Inkwyn can keep it but not open it.").foregroundStyle(.orange)
                }
                if p.alreadyCollected != nil {
                    Text("Already in the Arcade.").foregroundStyle(.orange)
                }
            } else if failure == nil {
                ProgressView("Reading the file…")
            }
            if let failure { Text(failure).foregroundStyle(.red).fixedSize(horizontal: false, vertical: true) }
            HStack {
                Spacer()
                Button("Cancel") { dismiss() }.keyboardShortcut(.cancelAction)
                Button(preview?.alreadyCollected == nil ? "Add" : "Add Again") { add() }
                    .keyboardShortcut(.defaultAction).disabled(preview == nil || adding)
            }
        }
        .padding(24)
        .frame(minWidth: 480, minHeight: 420)
        .task { await load() }
        .onDisappear {
            if scoped { source.stopAccessingSecurityScopedResource() }
            if let path = pdf?.coverPath { try? FileManager.default.removeItem(atPath: path) }
            env.arcade.next()
        }
    }

    private func load() async {
        scoped = source.startAccessingSecurityScopedResource()   // held while the sheet is up (iOS's picker grants it)
        let engine = env.engine, root = env.arcade.appSupportRoot, url = source, path = source.path(percentEncoded: false)
        let isPDF = UTType(filenameExtension: source.pathExtension)?.conforms(to: .pdf) ?? false
        do {
            let read = isPDF ? await Task.detached { ArcadePDF.read(url) }.value : nil
            pdf = read
            let p = try await Task.detached {
                try engine.arcadeAdmit(appSupportRoot: root, sourcePath: path, pdf: read?.facts, coverPath: read?.coverPath, preview: true)
            }.value
            title = p.title ?? ""
            preview = p
        } catch {
            failure = "This file cannot be added: \(HallModel.reason(error))"
        }
    }

    private func add() {
        adding = true
        failure = nil
        let engine = env.engine, root = env.arcade.appSupportRoot, path = source.path(percentEncoded: false)
        let title = title.trimmingCharacters(in: .whitespacesAndNewlines), read = pdf, force = preview?.alreadyCollected != nil
        let original = preview?.title ?? ""
        Task {
            do {
                let r = try await Task.detached {
                    try engine.arcadeAdmit(appSupportRoot: root, sourcePath: path, title: title.isEmpty || title == original ? nil : title,
                                           pdf: read?.facts, coverPath: read?.coverPath, force: force)
                }.value
                if let w = r.work { await env.arcade.admitted(w) }
                dismiss()
            } catch {
                failure = "It was not added: \(HallModel.reason(error))"
            }
            adding = false
        }
    }
}

/// Q11: every field S1 keeps, editable; the cover; the History. Saving writes one update (its History is the record).
struct ArcadeInfoSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let work: CollectedWork
    @State private var title = ""
    @State private var subtitle = ""
    @State private var publisher = ""
    @State private var published = ""
    @State private var edition = ""
    @State private var language = ""
    @State private var subjects = ""
    @State private var sourceURL = ""
    @State private var acquiredAt = ""
    @State private var notes = ""
    @State private var contributors: [CollectedWork.Contributor] = []
    @State private var identifiers: [CollectedWork.Identifier] = []
    @State private var history: [ArcadeHistoryEntry] = []
    @State private var failure: String?
    @State private var choosingImage = false

    private static let roles = ["author", "editor", "translator", "illustrator", "other"]
    private static let schemes = ["isbn", "doi", "uri", "other"]

    var body: some View {
        let shown = env.arcade.work(work.collectedID) ?? work
        NavigationStack {
            Form {
                Section {
                    TextField("Title", text: $title)
                    TextField("Subtitle", text: $subtitle)
                }
                Section("Contributors") {
                    ForEach(contributors.indices, id: \.self) { i in
                        HStack {
                            TextField("Name", text: Binding(get: { contributors[i].name },
                                                            set: { contributors[i] = .init(name: $0, role: contributors[i].role) }))
                            Picker("Role", selection: Binding(get: { contributors[i].role },
                                                              set: { contributors[i] = .init(name: contributors[i].name, role: $0) })) {
                                ForEach(Self.roles, id: \.self) { Text($0.capitalized).tag($0) }
                            }
                            .labelsHidden().fixedSize()
                            Button { contributors.remove(at: i) } label: { Image(systemName: "minus.circle") }
                                .buttonStyle(.borderless).accessibilityLabel("Remove \(contributors[i].name)")
                        }
                    }
                    Button("Add a Contributor") { contributors.append(.init(name: "", role: "author")) }
                }
                Section("Edition") {
                    TextField("Publisher", text: $publisher)
                    TextField("Published", text: $published)
                    TextField("Edition", text: $edition)
                    TextField("Language", text: $language)
                    ForEach(identifiers.indices, id: \.self) { i in
                        HStack {
                            Picker("Scheme", selection: Binding(get: { identifiers[i].scheme },
                                                                set: { identifiers[i] = .init(scheme: $0, value: identifiers[i].value) })) {
                                ForEach(Self.schemes, id: \.self) { Text($0.uppercased()).tag($0) }
                            }
                            .labelsHidden().fixedSize()
                            TextField("Identifier", text: Binding(get: { identifiers[i].value },
                                                                  set: { identifiers[i] = .init(scheme: identifiers[i].scheme, value: $0) }))
                            Button { identifiers.remove(at: i) } label: { Image(systemName: "minus.circle") }.buttonStyle(.borderless)
                        }
                    }
                    Button("Add an Identifier") { identifiers.append(.init(scheme: "isbn", value: "")) }
                }
                Section("About") {
                    TextField("Subjects (separated by commas)", text: $subjects)
                    TextField("Source URL", text: $sourceURL)
                    TextField("Acquired", text: $acquiredAt)
                    TextField("Notes", text: $notes, axis: .vertical).lineLimit(3...8)
                }
                Section("Cover") {
                    HStack(alignment: .top, spacing: 16) {
                        ArcadeCoverArt(work: shown).frame(width: 80 * ArcadeModel.aspect(shown) * 1.5, height: 120)
                        VStack(alignment: .leading, spacing: 8) {
                            Button("Choose an Image…") { choosingImage = true }
                            Button("Generate Another") { cover(.generated) }
                            if let own = ownCover(shown) { Button("Use the Book’s Own Cover") { cover(.image(own)) } }
                        }
                    }
                }
                Section("File") {
                    LabeledContent("Format", value: HallModel.formatName(shown.format))
                    LabeledContent("Size", value: ByteCountFormatter.string(fromByteCount: shown.bytes, countStyle: .file))
                    LabeledContent("Added", value: Self.date(shown.addedAt))
                    if shown.protected { Text("Protected — Inkwyn keeps it but cannot open it.").foregroundStyle(.secondary) }
                    if let p = shown.provenance {   // SP-270 Q8
                        LabeledContent("Imported from", value: "\(p.package), exported \(Self.date(p.exportedAt))")
                    }
                    if shown.isMissing {   // SP-270 Q11, Q12
                        Text("Its document did not come with it.").foregroundStyle(.secondary)
                        Button("Associate a File…") { env.arcade.associateFile(for: shown); dismiss() }
                    }
                }
                Section("History") {
                    if history.isEmpty { Text("No changes yet.").foregroundStyle(.secondary) }
                    ForEach(Array(history.enumerated().reversed()), id: \.offset) { _, e in
                        VStack(alignment: .leading, spacing: 2) {
                            Text(Self.date(e.at)).font(.caption).foregroundStyle(.secondary)
                            Text(Self.describe(e))
                        }
                    }
                }
                if let failure { Text(failure).foregroundStyle(.red) }
            }
            .formStyle(.grouped)
            .navigationTitle("Get Info")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Save") { save() }.disabled(title.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                }
            }
        }
        .frame(minWidth: 520, minHeight: 560)
        .onAppear(perform: fill)
        .task { history = await env.arcade.history(work.collectedID) }
        .fileImporter(isPresented: $choosingImage, allowedContentTypes: [.png, .jpeg, .gif]) { result in
            guard case .success(let url) = result else { return }
            let scoped = url.startAccessingSecurityScopedResource()
            Task {
                defer { if scoped { url.stopAccessingSecurityScopedResource() } }
                await coverNow(.image(url.path(percentEncoded: false)))
            }
        }
    }

    private func fill() {
        title = work.title; subtitle = work.subtitle ?? ""; publisher = work.publisher ?? ""; published = work.published ?? ""
        edition = work.editionStatement ?? ""; language = work.language ?? ""; sourceURL = work.sourceURL ?? ""
        acquiredAt = work.acquiredAt ?? ""; notes = work.notes ?? ""
        subjects = (work.subjects ?? []).joined(separator: ", ")
        contributors = work.contributors ?? []
        identifiers = work.identifiers ?? []
    }

    /// Only what changed goes in the patch; "" or [] clears a field (never the title).
    private func save() {
        var patch: [String: JSONValue] = [:]
        func text(_ key: String, _ now: String, _ was: String?) {
            let v = now.trimmingCharacters(in: .whitespacesAndNewlines)
            if v != (was ?? "") { patch[key] = .string(v) }
        }
        text("title", title, work.title); text("subtitle", subtitle, work.subtitle); text("publisher", publisher, work.publisher)
        text("published", published, work.published); text("editionStatement", edition, work.editionStatement)
        text("language", language, work.language); text("sourceURL", sourceURL, work.sourceURL)
        text("acquiredAt", acquiredAt, work.acquiredAt); text("notes", notes, work.notes)
        let subs = subjects.split(separator: ",").map { $0.trimmingCharacters(in: .whitespaces) }.filter { !$0.isEmpty }
        if subs != (work.subjects ?? []) { patch["subjects"] = .array(subs.map { .string($0) }) }
        let cs = contributors.filter { !$0.name.trimmingCharacters(in: .whitespaces).isEmpty }
        if cs != (work.contributors ?? []) {
            patch["contributors"] = .array(cs.map { .object(["name": .string($0.name), "role": .string($0.role)]) })
        }
        let ids = identifiers.filter { !$0.value.trimmingCharacters(in: .whitespaces).isEmpty }
        if ids != (work.identifiers ?? []) {
            patch["identifiers"] = .array(ids.map { .object(["scheme": .string($0.scheme), "value": .string($0.value)]) })
        }
        Task {
            do {
                try await env.arcade.update(work.collectedID, patch: patch)
                dismiss()
            } catch {
                failure = "It was not saved: \(HallModel.reason(error))"
            }
        }
    }

    private func cover(_ choice: ArcadeCoverChoice) { Task { await coverNow(choice) } }

    private func coverNow(_ choice: ArcadeCoverChoice) async {
        do {
            try await env.arcade.setCover(work.collectedID, choice)
            history = await env.arcade.history(work.collectedID)
        } catch {
            failure = "The cover was not changed: \(HallModel.reason(error))"
        }
    }

    /// The cover the book came with (its admission's History), if it had one and another is shown now.
    private func ownCover(_ w: CollectedWork) -> String? {
        guard let first = history.first(where: { $0.op == "admit" }), case .object(let after)? = first.changes["cover"]?.after,
              case .string(let path)? = after["path"], path != w.cover.path else { return nil }
        guard let inFolder = w.originalPath ?? w.coverPath else { return nil }   // SP-270: a missing work has no original
        let own = URL(fileURLWithPath: inFolder).deletingLastPathComponent().appendingPathComponent(path).path(percentEncoded: false)
        return FileManager.default.fileExists(atPath: own) ? own : nil
    }

    static func date(_ iso: String) -> String {
        ISO8601DateFormatter().date(from: iso)?.formatted(date: .abbreviated, time: .shortened) ?? iso
    }

    static func describe(_ e: ArcadeHistoryEntry) -> String {
        let fields = e.changes.keys.sorted().map { k -> String in
            switch k {
            case "editionStatement": "edition"
            case "acquiredAt": "acquired"
            case "sourceURL": "source URL"
            default: k
            }
        }
        switch e.op {
        case "admit": return "Added to the Arcade"
        case "setCover": return "Cover changed"
        case "remove": return "Removed from the Arcade"
        case "restore": return "Put back in the Arcade"
        default: return fields.isEmpty ? e.op : "Changed " + ListFormatter.localizedString(byJoining: fields)
        }
    }
}

/// SP-270 Q4, Q5: Export Collection…'s two choices, and what Include documents would leave out. Where to save is asked after.
struct ArcadeExportSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let request: ArcadeExportRequest
    @State private var collectionID = ""
    @State private var fullHistory = false
    @State private var documents = false

    var body: some View {
        let arcade = env.arcade
        NavigationStack {
            Form {
                if request.collectionID == nil {
                    Picker("Collection", selection: $collectionID) {
                        ForEach(arcade.collections) { Text($0.name).tag($0.collectionID) }
                    }
                }
                Picker("History", selection: $fullHistory) {
                    Text("Current revision").tag(false)
                    Text("Full History").tag(true)
                }
                .pickerStyle(.inline)
                Picker("Documents", selection: $documents) {
                    Text("References only").tag(false)
                    Text("Include documents").tag(true)
                }
                .pickerStyle(.inline)
                if documents {
                    Section {
                        if let c = arcade.collection(collectionID) {
                            let (prot, missing) = arcade.leftOut(c)
                            if prot > 0 { Text("\(prot) will be left out: protected.") }
                            if missing > 0 { Text("\(missing) will be left out: the document is not here.") }
                        }
                        Text("Include only documents you may share.").foregroundStyle(.secondary)
                    }
                }
            }
            .formStyle(.grouped)
            // I-0396: with no picker, the title names the Collection being exported.
            .navigationTitle(request.collectionID.flatMap { arcade.collection($0) }.map { "Export “\($0.name)”" } ?? "Export Collection")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Export…") {
                        guard let c = arcade.collection(collectionID) else { return }
                        let history = fullHistory, docs = documents
                        dismiss()
                        Task { await env.exportCollection(c, history: history, documents: docs) }
                    }
                    .disabled(arcade.collection(collectionID) == nil)
                }
            }
        }
        .frame(minWidth: 420, minHeight: 360)
        .onAppear {
            let chosen = arcade.selection.first.flatMap { arcade.collection($0.arch) }?.collectionID
            collectionID = request.collectionID ?? chosen ?? arcade.collections.first?.collectionID ?? ""
        }
    }
}

/// SP-270 Q9, Q10: what a package would bring, before anything is written.
struct ArcadeImportSheet: View {
    @Environment(AppEnvironment.self) private var env
    let pending: ArcadeImportPending
    @State private var copies = false
    @State private var done = false

    var body: some View {
        let p = pending.preview
        VStack(alignment: .leading, spacing: 14) {
            Text("Import “\(p.name)”").font(.title2.weight(.semibold))
            if !p.description.isEmpty { Text(p.description).foregroundStyle(.secondary) }
            Text("Exported \(ArcadeInfoSheet.date(p.exportedAt)) · \(p.history ? "Full History" : "Current revision") · "
                 + (p.documents ? "Documents included" : "References only"))
                .font(.caption).foregroundStyle(.secondary)
            List(p.works) { w in
                HStack {
                    Text(w.title).lineLimit(1)
                    Spacer()
                    if w.alreadyCollected != nil && !copies {
                        Text("Already in the Arcade").font(.caption).foregroundStyle(.orange)
                    } else if !w.hasDocument {
                        Text(w.notIncluded == "protected" ? "Document not included: protected" : "Document not included")
                            .font(.caption).foregroundStyle(.orange)
                    } else {
                        Text("New").font(.caption).foregroundStyle(.secondary)
                    }
                    Text(HallModel.formatName(w.format)).font(.caption).foregroundStyle(.secondary)
                }
                .accessibilityElement(children: .combine)
            }
            .frame(minHeight: 200)
            if p.works.contains(where: { $0.alreadyCollected != nil }) {
                Toggle("Add copies instead", isOn: $copies)
                Text("Off: a work already in the Arcade joins the Collection as it is; its details are not changed.")
                    .font(.caption).foregroundStyle(.secondary)
            }
            HStack {
                Spacer()
                Button("Cancel") { done = true; env.arcade.cancelImport() }.keyboardShortcut(.cancelAction)
                Button("Import") { done = true; env.arcade.importPackage(pending, copies: copies) }.keyboardShortcut(.defaultAction)
            }
        }
        .padding(24)
        .frame(minWidth: 520, minHeight: 440)
        .onDisappear { if !done && env.arcade.importing?.id == pending.id { env.arcade.cancelImport() } }
    }
}

/// Q7, Q8: a new Collection's name (and description) — nothing changes until Create.
struct ArcadeNamingSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let naming: ArcadeNaming
    @State private var name = ""
    @State private var description = ""

    var body: some View {
        NavigationStack {
            Form {
                TextField("Name", text: $name)
                TextField("Description", text: $description, axis: .vertical).lineLimit(2...5)
            }
            .formStyle(.grouped)
            .navigationTitle("New Collection")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Create") { env.arcade.name(naming, name, description: description); dismiss() }
                        .disabled(name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                }
            }
        }
        .frame(minWidth: 380, minHeight: 220)
        .onAppear { name = naming.suggested }
    }
}

/// Q9: Rename… or Describe….
struct ArcadeEditSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let edit: ArcadeCollectionEdit
    @State private var text = ""

    var body: some View {
        NavigationStack {
            Form {
                if edit.field == .name { TextField("Name", text: $text) } else {
                    TextField("Description", text: $text, axis: .vertical).lineLimit(3...8)
                }
            }
            .formStyle(.grouped)
            .navigationTitle(edit.field == .name ? "Rename Collection" : "Describe Collection")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button(edit.field == .name ? "Rename" : "Save") { env.arcade.edit(edit, text); dismiss() }
                        .disabled(edit.field == .name && text.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                }
            }
        }
        .frame(minWidth: 380, minHeight: 200)
        .onAppear { text = edit.field == .name ? edit.collection.name : edit.collection.description }
    }
}

/// Q13: the arches' order and this device's spacing — one undoable step, computed in the core.
struct ArcadeOrganizeSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    @State private var key = "manual"
    @State private var ascending = true
    @State private var spacing = "balanced"

    var body: some View {
        NavigationStack {
            Form {
                Picker("Order by", selection: $key) {
                    Text("Manual").tag("manual"); Text("Title").tag("title"); Text("Author").tag("author")
                    Text("Date Added").tag("added"); Text("Last Accessed").tag("accessed"); Text("Size").tag("size")
                }
                if key != "manual" {
                    Picker("Order", selection: $ascending) {
                        Text(Self.direction(key, ascending: true)).tag(true)
                        Text(Self.direction(key, ascending: false)).tag(false)
                    }
                }
                Section {
                    Picker("Spacing", selection: $spacing) {
                        Text("Compact").tag("compact"); Text("Balanced").tag("balanced"); Text("Spacious").tag("spacious")
                    }
                } footer: {
                    Text("A Collection is ordered by its name for Title, by its most recently opened work for Last Accessed, and by its first work otherwise. The order inside each Collection is kept.")
                }
            }
            .formStyle(.grouped)
            .navigationTitle("Organize the Arcade")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Organize") { env.arcade.organize(key: key, ascending: ascending, spacing: spacing); dismiss() }
                }
            }
        }
        .frame(minWidth: 380, minHeight: 300)
        .onAppear { spacing = env.arcade.arrangement.spacing }
        .onChange(of: key) { ascending = key != "added" && key != "accessed" }   // A to Z; newest first; smallest first
    }

    static func direction(_ key: String, ascending: Bool) -> String {
        switch key {
        case "added": ascending ? "Oldest First" : "Newest First"
        case "accessed": ascending ? "Least Recent First" : "Most Recent First"
        case "size": ascending ? "Smallest First" : "Largest First"
        default: ascending ? "A to Z" : "Z to A"
        }
    }
}

/// Q13: Find… — every word must match; the rest recede and nothing moves. Return and ⌘G step forward, ⇧⌘G back; Escape ends it.
private struct ArcadeFindBar: View {
    @Environment(AppEnvironment.self) private var env
    @FocusState private var focused: Bool

    var body: some View {
        let arcade = env.arcade
        HStack(spacing: 8) {
            Image(systemName: "magnifyingglass").foregroundStyle(.secondary)
            TextField("Find a title, author or Collection", text: Bindable(arcade).query)
                .textFieldStyle(.roundedBorder)
                .focused($focused)
                .onSubmit { arcade.step(1); focused = true }
                .onKeyPress(.escape) { arcade.endFind(); return .handled }
                .onChange(of: arcade.query) { arcade.runFind() }
            Text(arcade.matches.isEmpty ? (arcade.query.trimmingCharacters(in: .whitespaces).isEmpty ? "" : "No matches")
                 : "\(arcade.matchIndex + 1) of \(arcade.matches.count)")
                .font(.callout).foregroundStyle(.secondary).monospacedDigit()
            Button { arcade.step(-1) } label: { Image(systemName: "chevron.left") }
                .keyboardShortcut("g", modifiers: [.command, .shift]).accessibilityLabel("Previous Match")
                .disabled(arcade.matches.isEmpty)
            Button { arcade.step(1) } label: { Image(systemName: "chevron.right") }
                .keyboardShortcut("g", modifiers: .command).accessibilityLabel("Next Match")
                .disabled(arcade.matches.isEmpty)
            Button("Done") { arcade.endFind() }
        }
        .frame(maxWidth: 640)
        .onAppear { focused = true }
    }
}

// MARK: — Settings ▸ Arcade (Q14)

/// Inkwyn Settings ▸ Arcade: the Weave and the arches. Each change shows at once; Restore Arcade Defaults resets this section only.
struct ArcadeSettingsView: View {
    @Environment(AppEnvironment.self) private var env
    @AppStorage(ArcadeModel.weaveActivityKey) private var activity = GroundActivity.calm.rawValue
    @AppStorage(ArcadeModel.weaveDensityKey) private var density = ""   // "" — the device's default
    @AppStorage(ArcadeModel.weaveResponsivenessKey) private var responsiveness = WeaveResponsiveness.gentle.rawValue
    @AppStorage(ArcadeModel.restKey) private var resting = false
    @AppStorage(ArcadeSkySettings.prominenceKey) private var prominence = ArcadeSkySettings.Prominence.normal.rawValue
    @AppStorage(ArcadeSkySettings.illuminationKey) private var illumination = ArcadeSkySettings.Strength.normal.rawValue
    @AppStorage(ArcadeSkySettings.shadowKey) private var shadow = ArcadeSkySettings.Strength.normal.rawValue
    @AppStorage(ArcadeSkySettings.constellationsKey) private var constellations = false

    var body: some View {
        let arcade = env.arcade
        Form {
            Section("Sky") {   // SP-275 Q7, Q8
                LabeledContent("Celestial Environment", value: "Earth")
                ArcadeSkyReferencePicker()
                Picker("Celestial Prominence", selection: $prominence) {
                    ForEach(ArcadeSkySettings.Prominence.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Illumination Strength", selection: $illumination) {
                    ForEach(ArcadeSkySettings.Strength.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Shadow Strength", selection: $shadow) {
                    ForEach(ArcadeSkySettings.Strength.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Toggle("Show Constellations", isOn: $constellations)
            }
            Section("Weave") {
                Picker("Activity", selection: $activity) {
                    ForEach(GroundActivity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Density", selection: Binding(get: { density.isEmpty ? ArcadeModel.weaveDensity : density }, set: { density = $0 })) {
                    ForEach(WeaveDensity.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Responsiveness", selection: $responsiveness) {
                    ForEach(WeaveResponsiveness.allCases) { Text($0.name).tag($0.rawValue) }
                }
            }
            Section("Arches") {
                Picker("Spacing", selection: Binding(get: { arcade.arrangement.spacing }, set: { arcade.setSpacing($0) })) {
                    Text("Compact").tag("compact"); Text("Balanced").tag("balanced"); Text("Spacious").tag("spacious")
                }
            }
            Section {
                Toggle("Rest", isOn: $resting)
                Text("Rest stills the stars' twinkle and the Weave's ambient motion. The sky keeps following the clock.")
                    .font(.caption).foregroundStyle(.secondary)
            }
            Section {
                Button("Restore Arcade Defaults") {
                    ArcadeSkySettings.store(nil)
                    prominence = ArcadeSkySettings.Prominence.normal.rawValue
                    illumination = ArcadeSkySettings.Strength.normal.rawValue
                    shadow = ArcadeSkySettings.Strength.normal.rawValue
                    constellations = false
                    resting = false
                    activity = GroundActivity.calm.rawValue
                    density = ""
                    responsiveness = WeaveResponsiveness.gentle.rawValue
                    arcade.setSpacing("balanced")
                }
            } footer: {
                Text("Resets only these settings. Your works, Collections and their arrangement are untouched.")
            }
        }
        .formStyle(.grouped)
        .navigationTitle("Arcade")
        .task { await arcade.load() }
    }
}

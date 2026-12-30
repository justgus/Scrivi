import SwiftUI

// EP-065 S3 (SP-296): the Trunk's Scriptorium. Rulings: docs/Sprints/Closed/Sprint-SP-296.md.
//   Q3 — at rest, what the Trunk holds, newest admission first: a set-aside work's Folio, an entry as a Fragment or a Gathering.
//   Q4, Q5 — a query gathers one object per work (its occurrences in the inspector) and the entries that match, packed by size.
//   Q6 — zoom 10–400 %, pan both ways; three levels of detail by on-screen size; Fit All / Focus Selection / Actual Size.
//   Q7 — the Ground: polygons fixed in the viewport, no Weave (Settings ▸ Trunk).
// EP-065 S4 (SP-297): Discovery. Rulings: docs/Sprints/Closed/Sprint-SP-297.md.
//   Q5 — Organization (Discovery, Chronological, Literary Origin) and Recompose… in the View menu, and by the field on iOS.
//   Q6 — World criteria beside the field, as tokens; Q7 — Discover Related Material… on an object's menu, with a banner.
//   Q9 — Settings ▸ Trunk's three weights.

// MARK: — Settings ▸ Trunk (Q7)

enum TrunkSettings {
    nonisolated static let prominenceKey = "scrivi.trunk.ground.prominence.v1"
    nonisolated static let complexityKey = "scrivi.trunk.ground.complexity.v1"
    nonisolated static let activityKey = "scrivi.trunk.ground.activity.v1"
    nonisolated static let restKey = "scrivi.trunk.rest.v1"
}

struct TrunkSettingsView: View {
    @Environment(AppEnvironment.self) private var env
    @AppStorage(TrunkSettings.prominenceKey) private var prominence = GroundStyle.Prominence.normal.rawValue
    @AppStorage(TrunkSettings.complexityKey) private var complexity = ""   // "" — the Keep's device default
    @AppStorage(TrunkSettings.activityKey) private var activity = GroundActivity.calm.rawValue
    @AppStorage(TrunkSettings.restKey) private var resting = false
    @AppStorage(TrunkModel.relationalKey) private var relational = 50.0
    @AppStorage(TrunkModel.lexicalKey) private var lexical = 30.0
    @AppStorage(TrunkModel.chanceKey) private var chance = 20.0

    var body: some View {
        Form {
            Section {   // SP-297 Q9
                Slider(value: $relational, in: 0...100) { Text("Relationships") }
                Slider(value: $lexical, in: 0...100) { Text("Words") }
                Slider(value: $chance, in: 0...100) { Text("Chance") }
            } header: { Text("Discovery") } footer: {
                Text("How much shared World objects, shared words and chance decide what sits together. All at zero arranges by date.")
            }
            .onChange(of: [relational, lexical, chance]) { env.trunk.arrange() }
            Section("Ground") {
                Picker("Activity", selection: $activity) { ForEach(GroundActivity.allCases) { Text($0.name).tag($0.rawValue) } }
                Picker("Prominence", selection: $prominence) {
                    ForEach(GroundStyle.Prominence.allCases) { Text($0.name).tag($0.rawValue) }
                }
                Picker("Complexity", selection: Binding(get: { complexity.isEmpty ? env.keep.groundComplexity : complexity },
                                                        set: { complexity = $0 })) {
                    ForEach(["simple", "balanced", "rich"], id: \.self) { Text($0.capitalized).tag($0) }
                }
            }
            Section {
                Toggle("Rest", isOn: $resting)
                Text("Rest stills the Ground's ambient motion.").font(.caption).foregroundStyle(.secondary)
            }
            Section {
                Button("Restore Trunk Defaults") {
                    prominence = GroundStyle.Prominence.normal.rawValue
                    complexity = ""
                    activity = GroundActivity.calm.rawValue
                    resting = false
                    relational = 50
                    lexical = 30
                    chance = 20
                }
            } footer: { Text("Resets only these settings. What rests in the Trunk is untouched.") }
        }
        .formStyle(.grouped)
        .navigationTitle("Trunk")
    }
}

// MARK: — The Ground (Q7)

struct TrunkGroundLayer: View {
    /// The Trunk, or a Mosaic, and what it holds (SP-303 Q13); nil: not read yet.
    let id: String, holding: [String]?
    @Environment(AppEnvironment.self) private var env
    @Environment(\.colorScheme) private var scheme
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    @AppStorage(TrunkSettings.complexityKey) private var complexity = ""
    @AppStorage(TrunkSettings.prominenceKey) private var prominence = GroundStyle.Prominence.normal.rawValue
    @AppStorage(TrunkSettings.activityKey) private var activity = GroundActivity.calm.rawValue
    @AppStorage(TrunkSettings.restKey) private var resting = false
    @State private var windowVisible = true

    private struct Asked: Equatable { let holding: [String]?, complexity: String, seen: Bool }

    var body: some View {
        let still = reduceMotion || resting || activity == GroundActivity.still.rawValue
        let shown = env.trunk.grounds.shown[id]
        // Q13: a change waits until it can be seen — the window hidden, or on iPad and iPhone the Spyglass over it.
        let seen = scenePhase == .active && windowVisible && env.trunk.palimpsest == nil
        TimelineView(.animation(minimumInterval: 1.0 / 20, paused: !seen || (still && shown?.before == nil))) { timeline in
            Canvas { ctx, size in
                guard let shown else { return }
                var style = GroundStyle(prominence: GroundStyle.Prominence(rawValue: prominence) ?? .normal, dark: scheme == .dark)
                style.activity = still ? 0 : (GroundActivity(rawValue: activity) ?? .calm).scale
                let progress = reduceMotion ? 1 : shown.changedAt.map { min(1, timeline.date.timeIntervalSince($0) / KeepModel.groundRecomposeDuration) } ?? 1
                Self.draw(shown.now, from: shown.before, progress: progress, time: GroundClock.time(timeline.date), style: style, size: size, in: &ctx)
            }
        }
        .allowsHitTesting(false)   // never answers a tap (VIS-04)
        .accessibilityHidden(true)
        #if os(macOS)
        .background(WindowOcclusion(visible: $windowVisible))
        #endif
        .task(id: Asked(holding: holding, complexity: complexity.isEmpty ? env.keep.groundComplexity : complexity, seen: seen)) {
            guard seen || shown == nil, let holding else { return }
            env.trunk.grounds.show(id, holding: holding, complexity: complexity.isEmpty ? env.keep.groundComplexity : complexity)
        }
    }

    /// A shape as it lies now: its centre and scale on the surface, how it is turned, its outline.
    private struct Pose {
        var c: CGPoint, scale: Double, turn: Double, points: [Double]
        func toward(_ o: Pose, _ q: Double) -> Pose {
            func mid(_ a: Double, _ b: Double) -> Double { a + (b - a) * q }
            return Pose(c: CGPoint(x: mid(c.x, o.c.x), y: mid(c.y, o.c.y)), scale: mid(scale, o.scale),
                        turn: turn + remainder(o.turn - turn, 2 * .pi) * q, points: zip(points, o.points).map(mid))
        }
    }

    /// Draws `ground`; with `old`, the old turning into it (`raw` 0…1), as the Keep's: a shape of the same kind at the same place in
    /// the sequence glides, the others fade.
    static func draw(_ ground: TrunkGround, from old: TrunkGround? = nil, progress raw: Double = 1, time t: Double, style: GroundStyle,
                     size: CGSize, in ctx: inout GraphicsContext) {
        let side = min(size.width, size.height), ink = style.ink(empty: false), unit = max(side / 700, 0.6), k = style.activity
        func wave(_ m: KeepGround.Motion) -> Double { sin(2 * .pi * t / max(m.period, 1) + m.phase) }
        func pose(_ p: TrunkGround.Primitive) -> Pose {
            let w = wave(p.drift) * k
            return Pose(c: CGPoint(x: (p.x + (p.drift.dx ?? 0) * w) * size.width, y: (p.y + (p.drift.dy ?? 0) * w) * size.height),
                        scale: side * (1 + (p.breathe.amp ?? 0) * k * wave(p.breathe)), turn: p.angle + p.rotation * k * t, points: p.points)
        }
        func stroke(_ p: TrunkGround.Primitive, _ at: Pose, alpha: Double) {
            guard alpha > 0.01 else { return }
            let line = StrokeStyle(lineWidth: p.width * unit, lineCap: .round, lineJoin: .round)
            func outline(_ ratio: Double) -> [CGPoint] {
                stride(from: 0, to: at.points.count - 1, by: 2).map { j in
                    let x = at.points[j] * ratio, y = at.points[j + 1] * ratio
                    return CGPoint(x: at.c.x + (x * cos(at.turn) - y * sin(at.turn)) * at.scale, y: at.c.y + (x * sin(at.turn) + y * cos(at.turn)) * at.scale)
                }
            }
            let pts = outline(1), open = Set((p.open ?? []).map { Int($0) })
            var path = Path()
            for s in pts.indices where !open.contains(s) {   // side s: point s to point s + 1 — an open one left undrawn
                path.move(to: pts[s])
                path.addLine(to: pts[(s + 1) % pts.count])
            }
            ctx.stroke(path, with: .color(ink.opacity(alpha)), style: line)
            if let inset = p.inset {
                var ip = Path()
                ip.addLines(outline(inset))
                ip.closeSubpath()
                ctx.stroke(ip, with: .color(ink.opacity(0.7 * alpha)), style: line)
            }
        }
        func join(_ g: TrunkGround, _ poses: [Pose], alpha: Double) {
            guard alpha > 0.01 else { return }
            for l in g.links where l.from < poses.count && l.to < poses.count {
                var p = Path()
                p.move(to: poses[l.from].c)
                p.addLine(to: poses[l.to].c)
                ctx.stroke(p, with: .color(ink.opacity(0.7 * alpha)), style: StrokeStyle(lineWidth: l.width * unit, lineCap: .round))
            }
        }
        let q = raw * raw * (3 - 2 * raw)   // ease in and out
        let new = ground.primitives.map(pose)
        guard let old, q < 1 else {
            for (p, at) in zip(ground.primitives, new) { stroke(p, at, alpha: 1) }
            join(ground, new, alpha: 1)
            return
        }
        let was = old.primitives.map(pose)
        for i in 0..<max(was.count, new.count) {
            let a = i < was.count ? old.primitives[i] : nil, b = i < new.count ? ground.primitives[i] : nil
            let same = a != nil && a?.kind == b?.kind
            if let a { stroke(a, same ? was[i].toward(new[i], q) : was[i], alpha: 1 - q) }
            if let b { stroke(b, same ? was[i].toward(new[i], q) : new[i], alpha: q) }
        }
        join(old, was, alpha: max(1 - 2 * q, 0))
        join(ground, new, alpha: max(2 * q - 1, 0))
    }
}

// MARK: — The surface

/// The Trunk: the Scriptorium, or the Mosaic open in its place (SP-300 Q5).
struct TrunkSurface: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion

    var body: some View {
        let trunk = env.trunk
        @Bindable var mosaics = trunk.mosaics
        ZStack {
            if mosaics.mosaic != nil { MosaicSurface(mosaics: mosaics) } else { Scriptorium() }
        }
        .animation(reduceMotion ? nil : .easeInOut(duration: 0.3), value: mosaics.mosaic == nil)   // SP-303 Q11: from one Ground to the other
        // Here, not on the Mosaic: a tab's own menu asks before its Mosaic is on the screen (SP-303 Q9).
        .alert("Rename Mosaic", isPresented: $mosaics.renaming) {
            TextField("Name", text: $mosaics.newName)
            Button("Rename") { Task { await mosaics.rename(mosaics.newName.trimmingCharacters(in: .whitespacesAndNewlines)) } }
            Button("Cancel", role: .cancel) {}
        }
        .alert("Delete \"\(mosaics.openName)\"?", isPresented: $mosaics.deleting) {
            Button("Delete", role: .destructive) { Task { await mosaics.delete() } }
            Button("Cancel", role: .cancel) {}
        } message: { Text("Nothing it was gathered from changes. Undo brings it back.") }
        .onDisappear { mosaics.sayingDeleted = false }
        .overlay(alignment: .top) {
            if let error = trunk.error ?? trunk.mosaics.error {
                Text(error).font(.callout).foregroundStyle(.red)
                    .padding(.horizontal, 12).padding(.vertical, 8)
                    .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 8))
                    .padding(.top, 176).padding(.horizontal)
                    .onTapGesture { trunk.error = nil; trunk.mosaics.error = nil }
            }
        }
        #if os(iOS)
        .fullScreenCover(item: Binding(get: { trunk.palimpsest }, set: { trunk.palimpsest = $0 })) { PalimpsestView(session: $0) }   // SP-299 Q3
        #endif
        .task {
            await env.keep.load()
            await trunk.load()
        }
        .onChange(of: env.keep.setAsideWorks.map(\.id)) { Task { await trunk.loadProfiles() } }   // SP-297 Q8
    }
}

private struct Scriptorium: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @State private var viewSize = CGSize.zero
    @State private var pinchFrom: Double?
    @State private var panFrom: TrunkModel.Camera?
    @State private var top = 0.0
    @State private var contentTop = 0.0

    var body: some View {
        let trunk = env.trunk
        GeometryReader { geo in
            let z = trunk.camera.zoom
            // A logical point p is drawn at (p - camera) * zoom + the view's centre.
            let origin = CGPoint(x: geo.size.width / 2 - trunk.camera.x * z, y: geo.size.height / 2 - trunk.camera.y * z)
            ZStack(alignment: .topLeading) {
                TrunkGroundLayer(id: TrunkGrounds.trunkID, holding: trunk.held)
                Color.clear.contentShape(Rectangle()).onTapGesture { trunk.selectedID = nil }
                ForEach(trunk.placed) { p in
                    TrunkObjectView(object: p.object, onScreen: p.frame.width * z, selected: trunk.selectedID == p.id)
                        .frame(width: p.frame.width, height: p.frame.height)
                        .scaleEffect(z, anchor: .topLeading)
                        .frame(width: p.frame.width * z, height: p.frame.height * z, alignment: .topLeading)
                        .position(x: origin.x + p.frame.midX * z, y: origin.y + p.frame.midY * z)
                        .onTapGesture(count: 2) { if p.object.kind != .found { Palimpsest.open(p.object, env: env) } }   // SP-299 Q7
                        .onTapGesture { trunk.selectedID = p.id }
                        .contextMenu { TrunkActions.menu(p.object, env) }
                        .transition(.opacity)
                }
                if trunk.placed.isEmpty {
                    Text(trunk.isQuerying ? (trunk.searching == nil ? "Nothing matches." : "") : "Nothing rests in the Trunk yet.")
                        .foregroundStyle(.secondary)
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                        .allowsHitTesting(false)
                }
            }
            .animation(reduceMotion ? nil : .easeInOut(duration: 0.3), value: trunk.placed.map(\.id))   // Q5: cross-fades
            .gesture(MagnifyGesture()
                .onChanged { v in
                    let from = pinchFrom ?? trunk.camera.zoom
                    pinchFrom = from
                    trunk.camera.zoom = min(max(from * v.magnification, TrunkModel.zoomRange.lowerBound), TrunkModel.zoomRange.upperBound)
                }
                .onEnded { _ in pinchFrom = nil })
            .simultaneousGesture(DragGesture(minimumDistance: 4)
                .onChanged { v in
                    let from = panFrom ?? trunk.camera
                    panFrom = from
                    trunk.camera.x = from.x - v.translation.width / trunk.camera.zoom
                    trunk.camera.y = from.y - v.translation.height / trunk.camera.zoom
                }
                .onEnded { _ in panFrom = nil })
            .onAppear { viewSize = geo.size }
            .onChange(of: geo.size) { viewSize = geo.size }
        }
        .overlay(alignment: .top) {
            VStack(spacing: 10) {
                TrunkTabs(mosaics: trunk.mosaics).padding(.horizontal, 24)   // SP-303 Q8
                TrunkSearchField(viewSize: viewSize).padding(.horizontal, 24)
            }
            .padding(.top, 72)   // clear of the title bar and the destination menu, as the Hall's picker
        }
        .overlay(alignment: .bottom) {
            VStack(spacing: 4) {
                MosaicNotice(mosaics: trunk.mosaics)
                Inscription(words: Destination.trunk.invitation, place: .trunk) {   // SP-303 Q9: made, and gone to at once
                    trunk.mosaics.build()
                }
            }
        }
        .ignoresSafeArea(.keyboard, edges: .bottom)   // the search's keyboard covers the inscription, never lifts it
        #if os(macOS)
        .background {   // SP-300 Q6: Undo brings a deleted Mosaic back (everywhere: the notice, SP-303 Q9)
            if trunk.mosaics.deleted != nil {
                DestinationUndoResponder(undoManager: trunk.mosaics.undoManager, claim: true, token: trunk.selectedID)
            }
        }
        #endif
        // SP-300 finding 1: on the Mac an inspector, even closed, lays its content out under the title bar.
        .padding(.top, max(top - contentTop, 0))
        .onGeometryChange(for: Double.self) { $0.frame(in: .global).minY } action: { contentTop = $0 }
        #if os(iOS)
        .background(Destination.surface)   // [I-0441] inside the inspector: iOS puts its content on an opaque system background
        #endif
        #if !os(visionOS)   // visionOS has no inspector column; as the editor's, it waits for the visionOS layer
        .inspector(isPresented: Binding(get: { trunk.selectedID.flatMap { trunk.finds(of: $0) }.map { $0.total > 0 } ?? false },
                                        set: { if !$0 { trunk.selectedID = nil } })) {
            if let id = trunk.selectedID, let f = trunk.finds(of: id) { TrunkOccurrences(finds: f) }
        }
        #endif
        .onGeometryChange(for: Double.self) { $0.frame(in: .global).minY } action: { top = $0 }
        .focusedSceneValue(\.trunkCamera, commands)
        .onAppear { trunk.cameraCommands = commands }
    }
    private var commands: TrunkCameraCommands {
        let trunk = env.trunk
        return TrunkCameraCommands(
            trunk: trunk, hasSelection: trunk.selectedID != nil, fitAll: { trunk.fitAll(in: viewSize) },
            focusSelection: { trunk.focusSelection(in: viewSize) }, actualSize: { trunk.actualSize() }, zoomBy: { trunk.camera.zoomBy($0) })
    }
}

/// Q6: the camera's commands, for the View menu — the Scriptorium's, or the open Mosaic's (`trunk` nil: nothing to organize).
struct TrunkCameraCommands {
    let trunk: TrunkModel?
    let hasSelection: Bool
    let fitAll: @MainActor () -> Void
    let focusSelection: @MainActor () -> Void
    let actualSize: @MainActor () -> Void
    let zoomBy: @MainActor (Double) -> Void
}

extension FocusedValues {
    @Entry var trunkCamera: TrunkCameraCommands?
}

// MARK: — The query (Q1, Q10)

private struct TrunkSearchField: View {
    @Environment(AppEnvironment.self) private var env
    let viewSize: CGSize
    @FocusState private var focused: Bool

    var body: some View {
        @Bindable var trunk = env.trunk
        VStack(spacing: 6) {
            HStack {
                Image(systemName: "magnifyingglass").foregroundStyle(.secondary)
                TextField("Search everything ever written", text: $trunk.query)
                    .textFieldStyle(.plain)
                    .focused($focused)
                    .onChange(of: trunk.focusingSearch) { if trunk.focusingSearch { focused = true; trunk.focusingSearch = false } }
                    .onSubmit { trunk.search() }
                if trunk.canClear {
                    Button { trunk.clear() } label: { Image(systemName: "xmark.circle.fill") }
                        .buttonStyle(.plain).foregroundStyle(.secondary)
                        .accessibilityLabel("Clear the search")
                }
                Toggle("Aa", isOn: $trunk.matchCase)
                    .toggleStyle(.button)
                    .help("Match Case")
                    .onChange(of: trunk.matchCase) { if trunk.isQuerying { trunk.search() } }
                Button { trunk.pickingCriteria = true } label: { Image(systemName: "person.2.circle") }   // SP-297 Q6
                    .buttonStyle(.plain)
                    .help("World Criteria")
                    .accessibilityLabel("World criteria")
                    .popover(isPresented: $trunk.pickingCriteria) { TrunkCriteriaPicker() }
                #if os(iOS)
                Menu {   // SP-297 Q5: the View menu's commands, by the field
                    TrunkOrganizationCommands(trunk: trunk)
                } label: { Image(systemName: "square.grid.3x3") }
                .accessibilityLabel("Organization")
                #endif
            }
            .padding(.horizontal, 12).padding(.vertical, 8)
            .background(.regularMaterial, in: Capsule())
            .frame(maxWidth: 520)
            Group {
                if let e = trunk.queryError {
                    Text("\(e.message) — at character \(e.column + 1)").foregroundStyle(.red)
                } else if let w = trunk.searching {
                    Text("Searching \(w)…").foregroundStyle(.secondary)
                } else if !trunk.unavailable.isEmpty {
                    Text("Could not search: " + trunk.unavailable.map(\.title).joined(separator: ", ")).foregroundStyle(.secondary)
                }
            }
            .font(.caption)
            .padding(.horizontal, 10).padding(.vertical, 4)
            .background(.regularMaterial, in: Capsule())
            .opacity(trunk.queryError == nil && trunk.searching == nil && trunk.unavailable.isEmpty ? 0 : 1)
            if !trunk.criteria.isEmpty {   // SP-297 Q6: the criteria as tokens
                HStack(spacing: 6) {
                    ForEach(trunk.criteria) { c in
                        Button { trunk.criteria.removeAll { $0.objectID == c.objectID } } label: {
                            Label(c.displayName, systemImage: "xmark").labelStyle(.titleAndIcon).font(.caption)
                        }
                        .buttonStyle(.bordered).controlSize(.small)
                        .accessibilityLabel("Remove the criterion \(c.displayName)")
                    }
                }
            }
            if let r = trunk.related {   // SP-297 Q7
                HStack {
                    Text("Related to \(r.kind == .folio ? r.title : "a passage from \(r.title)")").font(.caption)
                    Button("Show All") { trunk.relatedTo = nil }.controlSize(.small)
                }
                .padding(.horizontal, 10).padding(.vertical, 4)
                .background(.regularMaterial, in: Capsule())
            } else if !trunk.isQuerying && !trunk.unprofiled.isEmpty {
                Text("Placed without their World objects: " + trunk.unprofiled.joined(separator: ", "))
                    .font(.caption).foregroundStyle(.secondary)
                    .padding(.horizontal, 10).padding(.vertical, 4)
                    .background(.regularMaterial, in: Capsule())
            }
        }
    }
}

// MARK: — Discovery's commands and criteria (SP-297)

/// Q5: Organization and Recompose… — the View menu's and, on iOS, the menu by the field.
struct TrunkOrganizationCommands: View {
    let trunk: TrunkModel
    var body: some View {
        Self.choices(trunk)
        Self.recompose(trunk)
    }
    static func choices(_ trunk: TrunkModel) -> some View {
        ForEach(TrunkModel.Organization.allCases) { o in
            Toggle(o.name, isOn: Binding(get: { trunk.organization == o }, set: { if $0 { trunk.organization = o } }))
        }
    }
    static func recompose(_ trunk: TrunkModel) -> some View {
        Button("Recompose…") { trunk.recompose() }
            .disabled(trunk.organization != .discovery || trunk.isQuerying || trunk.related != nil)
    }
}

/// The Trunk's commands in the destination menu, or the open Mosaic's: always all of them, grey where they do not apply.
struct TrunkDestinationCommands: View {
    @Environment(AppEnvironment.self) private var env
    let trunk: TrunkModel

    var body: some View {
        let mosaics = trunk.mosaics, open = mosaics.mosaic != nil
        Button(mosaics.undoTitle.map { "Undo \($0)" } ?? "Undo") { Task { await mosaics.undo() } }.disabled(mosaics.undoTitle == nil)
        Button(mosaics.redoTitle.map { "Redo \($0)" } ?? "Redo") { Task { await mosaics.redo() } }.disabled(mosaics.redoTitle == nil)
        Divider()
        Button("Build a Mosaic") { mosaics.build() }
        Divider()
        if open { mosaic(mosaics) } else { trunkOnly }
        Divider()
        Button("Fit All") { trunk.cameraCommands?.fitAll() }.disabled(open ? mosaics.placed.isEmpty : trunk.placed.isEmpty)
        Button("Focus Selection") { trunk.cameraCommands?.focusSelection() }
            .disabled(open ? mosaics.selection.isEmpty : trunk.selectedID == nil)
        Button("Actual Size") { trunk.cameraCommands?.actualSize() }
        Button("Zoom In") { trunk.cameraCommands?.zoomBy(TrunkModel.zoomStep) }
        Button("Zoom Out") { trunk.cameraCommands?.zoomBy(1 / TrunkModel.zoomStep) }
        Divider()
        if open {
            let chosen = mosaics.mosaic?.tiles.first { mosaics.selection.contains($0.id) }
            Menu(mosaics.selection.count > 1 ? "The Chosen Tiles" : "The Chosen Tile") { if let chosen { trunk.tileMenu?(chosen) } }
                .disabled(chosen == nil)
        } else { chosenObject }
    }

    @ViewBuilder private var trunkOnly: some View {
        Button("Search Everything…") { trunk.focusingSearch = true }
        Button("Cancel the Search") { trunk.cancelSearch() }.disabled(trunk.searching == nil)
        Button("Clear Search") { trunk.clear() }.disabled(!trunk.canClear)
        Button("World Criteria…") { trunk.pickingCriteria = true }
        Menu("Organization") { TrunkOrganizationCommands.choices(trunk) }
        TrunkOrganizationCommands.recompose(trunk)
        Button("Show All") { trunk.relatedTo = nil }.disabled(trunk.related == nil)
    }

    @ViewBuilder private func mosaic(_ mosaics: MosaicModel) -> some View {
        Button("Add Note") { mosaics.addingNote = true }
        Button("Add World Object…") { mosaics.choosingObject = true }
        Button("Connect") { Task { await mosaics.connectChosen() } }.disabled(mosaics.selection.count != 2)
        Button("Add to the Order") { Task { await mosaics.addToOrder(mosaics.selection) } }.disabled(!mosaics.canOrderChosen)
        Button("Remove") { Task { await mosaics.remove(mosaics.selection) } }.disabled(mosaics.selection.isEmpty)
        Toggle("Free", isOn: Binding(get: { mosaics.arrangement == .free }, set: { if $0 { mosaics.arrangement = .free } }))
        Toggle("In Order", isOn: Binding(get: { mosaics.arrangement == .ordered }, set: { if $0 { mosaics.arrangement = .ordered } }))
        Toggle("Select Several", isOn: Binding(get: { mosaics.selectingSeveral }, set: { mosaics.selectingSeveral = $0 }))
        Button("Earlier States…") { mosaics.showingStates = true }
        Divider()
        let why = MosaicSurface.whyNotBegin(mosaics, env)
        Button(why.map { "Begin a Story… (\($0.prefix(1).lowercased() + $0.dropFirst()))" } ?? "Begin a Story…") { mosaics.beginning = true }
            .disabled(why != nil)
        Divider()
        Button("Rename…") { mosaics.renaming = true }
        Button("Delete…", role: .destructive) { mosaics.deleting = true }
    }

    @ViewBuilder private var chosenObject: some View {
        let o = trunk.selectedID.flatMap { id in trunk.objects.first { $0.id == id } }
        let folio = o?.kind == .folio, passage = o?.kind == .fragment || o?.kind == .gathering
        Button("Resume Production") { if let o { trunk.resume(o.id) } }.disabled(!folio)
        Button("Look Back Through the Spyglass") { if let o { Palimpsest.open(o, env: env) } }.disabled(!folio)
        Button("See It in the Spyglass") { if let o { Palimpsest.open(o, env: env) } }.disabled(!passage)
        Button("Discover Related Material…") { trunk.relatedTo = o?.id }.disabled(!folio && !passage)
        Button("Show Passages") { trunk.selectedID = o?.id }.disabled(o?.kind != .found)
        if let o { TrunkActions.addToMosaic(o, env) } else { Menu("Add to Mosaic") {}.disabled(true) }
        Button("Remove from the Trunk") { if let o { Task { await trunk.remove(entryID: o.id) } } }.disabled(!passage)
    }
}

/// Q6: the World objects the surface references; each toggles a criterion.
private struct TrunkCriteriaPicker: View {
    @Environment(AppEnvironment.self) private var env

    var body: some View {
        let trunk = env.trunk
        WorldObjectList(all: trunk.criteriaChoices, chosen: Set(trunk.criteria.map(\.objectID)),
                        none: "Nothing in the Trunk is tied to a World object.") { o in
            if trunk.criteria.contains(where: { $0.objectID == o.objectID }) { trunk.criteria.removeAll { $0.objectID == o.objectID } }
            else { trunk.criteria.append(o) }
        }
        .padding()
        .frame(minWidth: 280, idealWidth: 320, minHeight: 320, idealHeight: 420)
    }
}

/// World objects by kind, searchable: the criteria's, and a Mosaic's (SP-301 Q7).
struct WorldObjectList: View {
    let all: [TrunkWorldObject]
    let chosen: Set<String>
    let none: String
    let pick: (TrunkWorldObject) -> Void
    @State private var filter = ""

    var body: some View {
        let choices = all.filter { filter.isEmpty || $0.displayName.localizedCaseInsensitiveContains(filter) }
        VStack(alignment: .leading, spacing: 8) {
            TextField("Find a character, place…", text: $filter).textFieldStyle(.roundedBorder)
            if choices.isEmpty {
                Text(all.isEmpty ? none : "None by that name.")
                    .font(.callout).foregroundStyle(.secondary)
                    .frame(maxWidth: .infinity, maxHeight: .infinity)
            } else {
                List {
                    ForEach(Dictionary(grouping: choices, by: \.kind).sorted { $0.key < $1.key }, id: \.key) { kind, objects in
                        Section(kind.capitalized) {
                            ForEach(objects) { o in
                                Button { pick(o) } label: {
                                    HStack {
                                        Text(o.displayName)
                                        Spacer()
                                        if chosen.contains(o.objectID) { Image(systemName: "checkmark").foregroundStyle(Color.accentColor) }
                                    }
                                    .contentShape(Rectangle())
                                }
                                .buttonStyle(.plain)
                                .accessibilityAddTraits(chosen.contains(o.objectID) ? .isSelected : [])
                            }
                        }
                    }
                }
                .listStyle(.plain)
            }
        }
    }
}

// MARK: — One object (Q3, Q4, Q6)

struct TrunkObjectView: View {
    @Environment(AppEnvironment.self) private var env
    let object: TrunkObject
    let onScreen: Double   // its width on screen, in points: the level of detail (Q6)
    let selected: Bool

    private static let unread = "Its words could not be read from the work."   // [I-0442]
    private enum Detail { case mark, title, full }
    private var detail: Detail { onScreen < 90 ? .mark : onScreen < 220 ? .title : .full }

    var body: some View {
        let keep = env.keep
        // SP-314: a Mosaic's Folio may name a version that is in the Keep again, or none.
        let work = keep.work(object.id), key = work?.id ?? object.id, folder = work.flatMap(keep.folder(of:))
        let called = KeepModel.called(object.title, folder)
        switch object.kind {
        case .folio, .found:
            ZStack(alignment: .bottomLeading) {
                FolioShape(folio: keep.folios[key], selected: selected, art: keep.art[key])
                if detail != .mark {
                    VStack(alignment: .leading, spacing: 2) {
                        Text(object.title).font(.headline).lineLimit(2)
                        if let folder { Text(folder).font(.caption).lineLimit(1).truncationMode(.middle) }   // SP-314 Q11
                        if object.kind == .found {
                            Text(object.occurrences == 1 ? "1 passage" : "\(object.occurrences) passages").font(.caption)
                            if detail == .full { Text(env.trunk.place(of: object.id)).font(.caption).foregroundStyle(.secondary) }
                        } else if detail == .full, let d = Self.day(object.date) {
                            Text("Set aside \(d)").font(.caption)
                        }
                    }
                    .padding(8)
                    .foregroundStyle(.primary)
                    .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 6))
                    .padding(6)
                }
            }
            .accessibilityElement(children: .combine)
            .accessibilityLabel(object.kind == .found ? "\(called), \(object.occurrences) passages" : "\(called), set aside")
        case .fragment, .gathering:
            VStack(alignment: .leading, spacing: 6) {
                if detail != .mark {
                    // SP-298 finding 1: where in its work first, then the work; its opening tells passages from one place apart
                    let work = object.title.isEmpty ? "A passage" : object.title
                    Text(object.place.isEmpty ? work : object.place).font(.caption.weight(.semibold)).lineLimit(2)
                    if !object.place.isEmpty { Text(work).font(.caption2).foregroundStyle(.secondary).lineLimit(1) }
                    if detail == .full {
                        if let d = Self.day(object.date) {
                            Text("\(object.mode == "copy" ? "Copied" : object.mode == "retained" ? "Retained" : "Set aside") \(d)").font(.caption2).foregroundStyle(.secondary)
                        }
                        Text(object.unread ? Self.unread : object.text).font(.callout).lineLimit(object.kind == .gathering ? 14 : 5)
                            .foregroundStyle(object.unread ? .secondary : .primary)
                    } else {
                        Text(object.opening).font(.caption).lineLimit(2)
                    }
                }
                Spacer(minLength: 0)
            }
            .padding(10)
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
            .background(Destination.surface, in: RoundedRectangle(cornerRadius: object.kind == .gathering ? 4 : 10))
            .overlay {
                RoundedRectangle(cornerRadius: object.kind == .gathering ? 4 : 10)
                    .stroke(selected ? Color.accentColor : .secondary.opacity(0.45), lineWidth: selected ? 2.5 : 1)
            }
            .accessibilityElement(children: .combine)
            .accessibilityLabel("\(object.kind == .gathering ? "A gathering" : "A fragment") from \(object.title)"
                                + (object.place.isEmpty ? "" : ", \(object.place)") + ": \(object.unread ? Self.unread : object.opening)")
        }
    }

    static func day(_ iso: String) -> String? {
        (try? Date(iso, strategy: .iso8601)).map { $0.formatted(date: .abbreviated, time: .omitted) }
    }
}

// MARK: — A work's occurrences (Q4)

private struct TrunkOccurrences: View {
    @Environment(AppEnvironment.self) private var env
    let finds: TrunkWorkFinds

    var body: some View {
        List {
            Section(env.trunk.name(of: finds.work)) {
                ForEach(Array(finds.results.enumerated()), id: \.offset) { _, r in
                    VStack(alignment: .leading, spacing: 4) {
                        (Text("\(r.match.before)\(Text(r.match.text).bold().foregroundStyle(Color.accentColor))\(r.match.after)"))
                            .font(.callout).lineLimit(6)
                        Text(citation(r)).font(.caption).foregroundStyle(.secondary)
                    }
                    .padding(.vertical, 4)
                    .contextMenu {
                        Button("Retain in the Trunk") { Task { await env.trunk.retain(r, of: finds) } }   // AC5
                        Button("See It in the Spyglass") { open(r) }   // SP-299 Q7
                        AddToMosaicMenu(mosaics: env.trunk.mosaics) { await tile(r) }   // SP-300 Q7
                    }
                    .swipeActions { Button("Retain") { Task { await env.trunk.retain(r, of: finds) } } }
                }
                if finds.total > finds.results.count {
                    Text("And \(finds.total - finds.results.count) more").font(.caption).foregroundStyle(.secondary)
                }
            }
        }
        #if !os(visionOS)
        .inspectorColumnWidth(min: 260, ideal: 340)
        #endif
    }

    /// SP-299 Q7: the work as it stood at the occurrence, the words found marked.
    private func open(_ r: TrunkResult) {
        Palimpsest.open(finds.work, at: PalimpsestTarget(eventID: r.match.eventID, sceneID: r.sceneID, offsetUtf8: r.match.startUtf8,
                                                lengthUtf8: r.match.endUtf8 - r.match.startUtf8), env: env)
    }

    private func tile(_ r: TrunkResult) async -> MosaicTile? {
        await env.trunk.mosaics.passage(from: .init(projectID: finds.projectID, workTitle: finds.title, eventID: r.match.eventID,
                                                    sceneID: r.sceneID, offsetUtf8: r.match.startUtf8, length: r.match.endUtf8 - r.match.startUtf8,
                                                    chapterTitle: r.chapterTitle, sceneTitle: r.sceneTitle))
    }

    private func citation(_ r: TrunkResult) -> String {
        var parts: [String] = []
        if let c = r.chapterTitle, !c.isEmpty { parts.append(c) }
        parts.append(r.sceneTitle ?? (r.inManuscript ? "A scene" : "A scene no longer in the manuscript"))
        if let d = TrunkObjectView.day(r.passage.writtenAt) { parts.append("written \(d)") }
        if r.occurrences.events > 1 { parts.append("in \(r.occurrences.events) versions") }
        if !r.occurrences.inCurrentText { parts.append("no longer in the work") }
        return parts.joined(separator: " · ")
    }
}

// MARK: — Commands (Q9)

enum TrunkActions {
    @MainActor @ViewBuilder static func menu(_ o: TrunkObject, _ env: AppEnvironment) -> some View {
        switch o.kind {
        case .folio:
            Button("Resume Production") { env.trunk.resume(o.id) }
            Button("Look Back Through the Spyglass") { Palimpsest.open(o, env: env) }   // SP-299 Q7
            Button("Discover Related Material…") { env.trunk.relatedTo = o.id }   // SP-297 Q7
            addToMosaic(o, env)
        case .fragment, .gathering:
            Button("See It in the Spyglass") { Palimpsest.open(o, env: env) }   // SP-299 Q7
            Button("Discover Related Material…") { env.trunk.relatedTo = o.id }
            addToMosaic(o, env)
            Button("Remove from the Trunk") { Task { await env.trunk.remove(entryID: o.id) } }
        case .found:
            Button("Show Passages") { env.trunk.selectedID = o.id }
            addToMosaic(o, env)
        }
    }

    /// SP-300 Q7.
    @MainActor static func addToMosaic(_ o: TrunkObject, _ env: AppEnvironment) -> some View {
        AddToMosaicMenu(mosaics: env.trunk.mosaics) { await env.trunk.mosaics.tile(for: o, entry: env.trunk.entry(o.id)) }
    }
}

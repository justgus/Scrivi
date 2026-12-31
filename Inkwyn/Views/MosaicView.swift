import SwiftUI

// EP-065 S6 (SP-300, T-0922–T-0925): a Mosaic — what the writer gathers, laid out freely, connected and ordered as she sees fit.
// Rulings: docs/Sprints/Closed/Sprint-SP-300.md (Q1–Q12). Only a note's words can be edited here (AC-T20).
// Finding of SP-299: commands stand in plain sight, by name, wherever there is room.

// MARK: — Finding and making them (Q6)

/// SP-303 Q8: the Trunk and every Mosaic side by side, one click apart. The Trunk first and always in view; then the Mosaics, oldest
/// first, so a tab never moves. When they do not fit, the row scrolls. At the iPhone's width a menu, as the Hall's.
struct TrunkTabs: View {
    let mosaics: MosaicModel
    @Environment(\.colorScheme) private var scheme
    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var sizeClass
    #endif

    var body: some View {
        #if os(iOS)
        if sizeClass == .compact {
            Picker("Show", selection: Binding(get: { mosaics.mosaic?.mosaicID ?? "" }, set: { go($0) })) {
                Text(Destination.trunk.name).tag("")
                ForEach(mosaics.all) { Text(MosaicModel.name($0)).tag($0.mosaicID) }
            }
            .pickerStyle(.menu)
            .padding(.horizontal, 6).background(.regularMaterial, in: Capsule())
        } else { row }
        #else
        row
        #endif
    }

    private var row: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 2) { trunk; ForEach(mosaics.all) { tab($0) } }
            HStack(spacing: 2) {
                trunk
                ScrollViewReader { reader in
                    ScrollView(.horizontal) { HStack(spacing: 2) { ForEach(mosaics.all) { tab($0).id($0.mosaicID) } } }
                        .scrollIndicators(.never)
                        .onAppear { reader.scrollTo(mosaics.mosaic?.mosaicID, anchor: .center) }
                        .onChange(of: mosaics.mosaic?.mosaicID) { _, id in withAnimation { reader.scrollTo(id, anchor: .center) } }
                }
            }
        }
        .fixedSize(horizontal: false, vertical: true)
        .padding(3)
        .background(.regularMaterial, in: Capsule())
        .clipShape(Capsule())
        .accessibilityElement(children: .contain).accessibilityLabel("The Trunk and its Mosaics")
    }

    private var trunk: some View { face(Destination.trunk.name, "") }

    private func tab(_ m: MosaicHead) -> some View {
        face(MosaicModel.name(m), m.mosaicID)
            .simultaneousGesture(TapGesture(count: 2).onEnded { ask(m, \.renaming) })   // Q9
            .contextMenu {
                Button("Rename…") { ask(m, \.renaming) }
                Button("Delete…", role: .destructive) { ask(m, \.deleting) }
            }
            .accessibilityHint("\(m.tiles) tiles")
    }

    private func face(_ name: String, _ id: String) -> some View {
        let shown = (mosaics.mosaic?.mosaicID ?? "") == id
        return Button { go(id) } label: {
            Text(name).lineLimit(1).frame(maxWidth: 200).fixedSize()
                .fontWeight(shown ? .semibold : .regular)
                .padding(.horizontal, 14).padding(.vertical, 6)
                .background { if shown { Capsule().fill(scheme == .dark ? AnyShapeStyle(.primary.opacity(0.2)) : AnyShapeStyle(.background)) } }
                .contentShape(Capsule())
        }
        .buttonStyle(.plain)
        .accessibilityAddTraits(shown ? .isSelected : [])
    }

    private func go(_ id: String) {
        guard id != mosaics.mosaic?.mosaicID ?? "" else { return }
        Task { if id.isEmpty { await mosaics.close() } else { await mosaics.open(id) } }
    }

    /// The Mosaic is shown first: the writer sees what she renames or deletes.
    private func ask(_ m: MosaicHead, _ what: ReferenceWritableKeyPath<MosaicModel, Bool>) {
        Task {
            if mosaics.mosaic?.mosaicID != m.mosaicID { await mosaics.open(m.mosaicID) }
            if mosaics.mosaic?.mosaicID == m.mosaicID { mosaics[keyPath: what] = true }
        }
    }
}

/// Q7: Add to Mosaic ▸ on a card's menu. `tile` is read only when a Mosaic is chosen.
struct AddToMosaicMenu: View {
    let mosaics: MosaicModel
    let tile: @MainActor () async -> MosaicTile?

    var body: some View {
        Menu("Add to Mosaic") {
            Button("New Mosaic") { add(nil) }
            if !mosaics.all.isEmpty { Divider() }
            ForEach(mosaics.all.reversed()) { m in Button(MosaicModel.name(m)) { add(m.mosaicID) } }
        }
    }

    private func add(_ id: String?) {
        Task { if let t = await tile() { _ = await mosaics.add(t, to: id) } }
    }
}

/// Q7: the same choice for a selection in the Spyglass, whose menus are the page's own.
struct MosaicChooser: View {
    let mosaics: MosaicModel
    let tile: MosaicTile
    let done: (MosaicHead?) -> Void
    @State private var busy = false

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Add to Mosaic").font(.headline)
            List {
                Button("New Mosaic", systemImage: "plus") { add(nil) }
                ForEach(mosaics.all.reversed()) { m in Button(MosaicModel.name(m)) { add(m.mosaicID) } }
            }
            .buttonStyle(.plain)
            HStack { Spacer(); Button("Cancel", role: .cancel) { done(nil) }.keyboardShortcut(.cancelAction) }
        }
        .padding()
        .frame(minWidth: 300, minHeight: 320)
        .disabled(busy)
    }

    private func add(_ id: String?) {
        busy = true
        Task { done(await mosaics.add(tile, to: id)) }
    }
}

struct MosaicBanner: View {
    let text: String
    var name: LocalizedStringKey = "Open"
    var dismiss: (() -> Void)? = nil
    var open: (() -> Void)? = nil
    var body: some View {
        HStack(spacing: 12) {
            Text(text).font(.callout)
            if let open { Button(name, action: open) }
            if let dismiss {
                Button("Dismiss", systemImage: "xmark", action: dismiss).labelStyle(.iconOnly).buttonStyle(.plain).foregroundStyle(.secondary)
            }
        }
        .padding(.horizontal, 14).padding(.vertical, 8)
        .background(.regularMaterial, in: Capsule())
    }
}

/// What was just added from the Scriptorium, and a way to it; or what was just deleted, and its Undo (SP-303 Q9).
struct MosaicNotice: View {
    let mosaics: MosaicModel
    var body: some View {
        if let n = mosaics.notice {
            MosaicBanner(text: "Added to \(MosaicModel.name(n))") { Task { await mosaics.open(n.mosaicID) } }
                .task(id: n) { try? await Task.sleep(for: .seconds(6)); if !Task.isCancelled { mosaics.notice = nil } }
        } else if mosaics.sayingDeleted, let d = mosaics.deleted {
            MosaicBanner(text: "Deleted \"\(MosaicModel.name(d))\"", name: "Undo", dismiss: { mosaics.sayingDeleted = false }) {
                Task { await mosaics.undoDelete() }
            }
        }
    }
}

// MARK: — The surface (Q2, Q5, Q9, Q10)

struct MosaicSurface: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    @Bindable var mosaics: MosaicModel
    @State private var viewSize = CGSize.zero
    @State private var barBottom = 190.0
    @State private var foot = 100.0   // the inscription and what stands above it
    @State private var pinchFrom: Double?
    @State private var panFrom: TrunkModel.Camera?
    @State private var drag: Drag?
    @State private var pull: Pull?
    @State private var editingLink: String?
    @State private var reviewing: MosaicTile?     // SP-301 Q6
    @State private var looking: MosaicTile?       // SP-301 Q8
    @State private var annotating: MosaicTile?    // SP-302 Q14, Q15
    @State private var afterReview: TrunkEntry.Provenance?

    private struct Drag { let ids: Set<String>; var by: CGSize }        // logical points
    private struct Pull { let from: String; var to: CGPoint }           // a connection being drawn, on screen

    var body: some View {
        surface
        .background(DestinationUndoResponder(undoManager: mosaics.undoManager,
                                             claim: claimsUndo,
                                             token: mosaics.selection.first))
        .focusedSceneValue(\.trunkCamera, commands)
        .onAppear {
            env.trunk.cameraCommands = commands
            env.trunk.tileMenu = { AnyView(menu($0)) }
        }
        .onChange(of: mosaics.addingNote) { if mosaics.addingNote { mosaics.addingNote = false; addNote() } }
        .sheet(item: $reviewing, onDismiss: {   // the Spyglass opens once the sheet has gone: iOS shows one at a time
            if let p = afterReview { look(p) }
            afterReview = nil
        }) { t in
            FollowReview(mosaics: mosaics, tile: t) { p in
                if let p { afterReview = p }
                reviewing = nil
            }
        }
        .sheet(item: $annotating) { t in TileNotes(mosaics: mosaics, tile: t) { annotating = nil } }
        .sheet(isPresented: $mosaics.beginning, onDismiss: { storyMade() }) { NewProjectSheet(begin: mosaics) }   // the ceremony once the sheet has gone
        .onChange(of: env.story?.projectID) { storyMade() }
        .sheet(item: $looking) { t in WorldObjectLook(mosaics: mosaics, tile: t) { looking = nil } }
        .sheet(isPresented: $mosaics.choosingObject) {
            WorldObjectChooser(mosaics: mosaics, works: Set(env.keep.setAsideWorks.map(\.projectID) + env.trunk.entries.map(\.provenance.projectID))) { c in
                mosaics.choosingObject = false
                guard let c else { return }
                Task {
                    mosaics.arrangement = .free
                    let at = mosaics.camera
                    if let id = await mosaics.add(.object(c.object, through: c.projectID), at: CGPoint(x: at.x - 95, y: at.y - 45)) { mosaics.selection = [id] }
                }
            }
        }
        .onChange(of: scenePhase) {
            if scenePhase == .active { mosaics.checkFollowed(); mosaics.refreshObjects() } else { Task { await mosaics.endNote() } }   // SP-301 Q4
        }
        .onAppear { if env.story?.projectID != nil { env.story?.told = true } }   // made while this was not shown: told, not played
        .onAppear { mosaics.checkFollowed(); mosaics.refreshObjects() }   // back from the manuscript
    }

    @ViewBuilder private var surface: some View {
        let placed = mosaics.placed
        GeometryReader { geo in
            let z = mosaics.camera.zoom
            let origin = CGPoint(x: geo.size.width / 2 - mosaics.camera.x * z, y: geo.size.height / 2 - mosaics.camera.y * z)
            // Where each tile is on the screen now, the drag included.
            let frames = Dictionary(uniqueKeysWithValues: placed.map { p in
                let d = drag.flatMap { $0.ids.contains(p.id) ? $0.by : nil } ?? .zero
                return (p.id, CGRect(x: origin.x + (p.frame.minX + d.width) * z, y: origin.y + (p.frame.minY + d.height) * z,
                                     width: p.frame.width * z, height: p.frame.height * z))
            })
            ZStack(alignment: .topLeading) {
                ZStack {   // SP-303 Q11: from one Mosaic's Ground to the next
                    if let m = mosaics.mosaic {
                        TrunkGroundLayer(id: m.mosaicID, holding: m.tiles.map(\.id)).id(m.mosaicID).transition(.opacity)
                    }
                }
                .animation(reduceMotion ? nil : .easeInOut(duration: 0.4), value: mosaics.mosaic?.mosaicID)
                Color.clear.contentShape(Rectangle())
                    .onTapGesture { mosaics.selection = []; Task { await mosaics.endNote() } }
                    .gesture(DragGesture(minimumDistance: 4)
                        .onChanged { v in
                            let from = panFrom ?? mosaics.camera
                            panFrom = from
                            mosaics.camera.x = from.x - v.translation.width / mosaics.camera.zoom
                            mosaics.camera.y = from.y - v.translation.height / mosaics.camera.zoom
                        }
                        .onEnded { _ in panFrom = nil })
                lines(frames).opacity(parting ? 0 : 1)
                ForEach(placed) { p in
                    if let f = frames[p.id] { tile(p, on: f, zoom: z, origin: origin) }
                }
                ForEach(mosaics.mosaic?.links ?? []) { l in
                    if let a = frames[l.from], let b = frames[l.to] { chip(l).opacity(parting ? 0 : 1).position(x: (a.midX + b.midX) / 2, y: (a.midY + b.midY) / 2) }
                }
                if mosaics.selection.count == 1, let id = mosaics.selection.first, let f = frames[id], drag == nil, !parting { handle(id, at: f, frames) }
                if let id = mosaics.editingNote, let f = frames[id] {
                    let size = CGSize(width: max(f.width, 240), height: max(f.height, 170))
                    NoteEditor(mosaics: mosaics)
                        .frame(width: size.width, height: size.height)
                        .position(x: f.midX, y: max(f.midY, barBottom + 8 + size.height / 2))   // never under the bar
                }
                if placed.isEmpty {
                    Text("An empty Mosaic. Add a note here, or choose Add to Mosaic on anything in the Trunk or the Spyglass.")
                        .multilineTextAlignment(.center).foregroundStyle(.secondary).padding(40)
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                        .allowsHitTesting(false)
                }
            }
            .coordinateSpace(.named("mosaic"))
            .simultaneousGesture(MagnifyGesture()
                .onChanged { v in
                    let from = pinchFrom ?? mosaics.camera.zoom
                    pinchFrom = from
                    mosaics.camera.zoom = min(max(from * v.magnification, TrunkModel.zoomRange.lowerBound), TrunkModel.zoomRange.upperBound)
                }
                .onEnded { _ in pinchFrom = nil })
            .onAppear { sized(geo.size); firstLook() }
            .onChange(of: geo.size) { sized(geo.size) }
            .onChange(of: mosaics.arrangement) { firstLook() }
            .onChange(of: mosaics.mosaic?.mosaicID) { firstLook() }
        }
        .animation(reduceMotion ? nil : .easeInOut(duration: 0.3), value: mosaics.arrangement)
        .overlay(alignment: .top) {
            VStack(spacing: 10) { TrunkTabs(mosaics: mosaics).padding(.horizontal, 8); bar }
                .onGeometryChange(for: Double.self) { $0.size.height } action: { barBottom = 72 + $0 }
                .opacity(parting ? 0 : 1)
                .padding(.top, 72).padding(.horizontal, 16)   // clear of the title bar and the destination menu, as the search
        }
        .overlay(alignment: .bottom) {
            if mosaics.editingNote == nil && !parting {
                VStack(spacing: 0) {
                    if !mosaics.selection.isEmpty { selectionBar.padding(.horizontal, 16) }
                    Inscription(words: "Begin a Story", place: .trunk,   // SP-302 Q1, at the foot since SP-303
                                reason: Self.whyNotBegin(mosaics, env).map { LocalizedStringKey($0) }) { mosaics.beginning = true }
                        .onGeometryChange(for: Double.self) { $0.size.height } action: { foot = $0 }
                }
            }
        }
    }

    private static func target(_ p: TrunkEntry.Provenance) -> PalimpsestTarget {
        PalimpsestTarget(eventID: p.eventID, sceneID: p.sceneID, offsetUtf8: p.offsetUtf8, lengthUtf8: p.length)
    }

    // MARK: Begin a Story (SP-302 Q9)

    static func whyNotBegin(_ mosaics: MosaicModel, _ env: AppEnvironment) -> String? {
        env.story?.making == true ? "Another story is being made" : mosaics.canBegin ? nil : "Put passages, notes or Folios in the order first"
    }

    private var claimsUndo: Bool {
        mosaics.editingNote == nil && editingLink == nil && !mosaics.renaming && !mosaics.showingStates && annotating == nil && !mosaics.beginning
    }

    private var parting: Bool { env.beginning.parting }

    /// [I-0450] The story is made: its ceremony, if she is still only looking at the Mosaic it came from. Otherwise the notice says it.
    private func storyMade() {
        guard let s = env.story, let id = s.projectID, !s.told, !mosaics.beginning else { return }
        let looking = mosaics.mosaic?.mosaicID == s.mosaicID && mosaics.mosaic?.eventID == s.state && scenePhase == .active
            && mosaics.editingNote == nil && editingLink == nil && !mosaics.renaming && !mosaics.showingStates && !mosaics.choosingObject
            && annotating == nil && reviewing == nil && self.looking == nil && drag == nil && pull == nil
        env.story?.told = true
        guard looking else { return }
        if s.skipped.isEmpty { env.story = nil }
        env.beginning.play(id, title: s.title, pieces: pieces, keep: env.keep, reduceMotion: reduceMotion)
    }

    /// Where a tile drifts as the Mosaic comes apart: outward.
    private func drift(_ f: CGRect) -> CGSize {
        CGSize(width: (f.midX - viewSize.width / 2) * 0.35, height: (f.midY - viewSize.height / 2) * 0.35)
    }

    /// The ordered passages and Folios where they come apart, kept inside the view. A note's scene is empty: it builds nothing.
    private var pieces: [BeginCeremony.Piece] {
        let at = Dictionary(uniqueKeysWithValues: mosaics.placed.map { ($0.id, $0.frame) }), c = mosaics.camera
        guard viewSize.width > 0, viewSize.height > 0 else { return [] }
        return (mosaics.mosaic?.order ?? []).compactMap { id in
            guard let t = mosaics.tile(id), t.kind != .note, let f = at[id] else { return nil }
            var weight = Double(t.text?.utf8.count ?? 0)
            if t.kind == .work, case .ready(let s) = env.keep.cards[env.keep.work(t.version ?? t.projectID ?? "")?.id ?? ""] { weight = Double(s.wordCount) * 6 }   // a word is about 6 bytes
            func unit(_ p: Double, _ camera: Double, _ side: Double) -> Double { min(max(0.5 + (p - camera) * c.zoom * 1.35 / side, 0.06), 0.94) }
            return .init(from: CGPoint(x: unit(f.midX, c.x, viewSize.width), y: unit(f.midY, c.y, viewSize.height)), weight: weight)
        }
    }

    // MARK: Tiles

    @ViewBuilder private func tile(_ p: MosaicModel.Placed, on f: CGRect, zoom z: Double, origin: CGPoint) -> some View {
        let selected = mosaics.selection.contains(p.id)
        MosaicTileView(tile: p.tile, card: mosaics.cards[p.id], mosaics: mosaics, onScreen: f.width, selected: selected, number: p.number) {
            reviewing = p.tile
        }
            .frame(width: p.frame.width, height: p.frame.height)
            .scaleEffect(z, anchor: .topLeading)
            .frame(width: f.width, height: f.height, alignment: .topLeading)
            .contentShape(Rectangle())
            .offset(parting ? drift(f) : .zero).opacity(parting ? 0 : 1)
            .position(x: f.midX, y: f.midY)
            .onTapGesture(count: 2) { open(p.tile) }
            .onTapGesture { select(p.id) }
            .gesture(DragGesture(minimumDistance: 4, coordinateSpace: .named("mosaic"))
                .onChanged { v in
                    let ids = drag?.ids ?? (mosaics.arrangement == .free && mosaics.selection.contains(p.id) ? mosaics.selection : [p.id])
                    drag = Drag(ids: ids, by: CGSize(width: v.translation.width / z, height: v.translation.height / z))
                }
                .onEnded { v in
                    guard let d = drag else { return }
                    Task.immediate {   // the model moves the tile before it first waits, so it never springs back
                        if mosaics.arrangement == .free { await mosaics.move(d.ids, by: d.by) } else {
                            await mosaics.drop(p.id, at: CGPoint(x: (v.location.x - origin.x) / z, y: (v.location.y - origin.y) / z))
                        }
                    }
                    drag = nil
                })
            .contextMenu { menu(p.tile) }
            .accessibilityAddTraits(selected ? [.isButton, .isSelected] : .isButton)
    }

    private func select(_ id: String) {
        Task { await mosaics.endNote() }
        #if os(macOS)
        let adding = mosaics.selectingSeveral || !NSEvent.modifierFlags.isDisjoint(with: [.command, .shift])
        #else
        let adding = mosaics.selectingSeveral
        #endif
        if adding { mosaics.selection.formSymmetricDifference([id]) } else { mosaics.selection = [id] }
    }

    /// A double-click: a note is edited; a passage or a work is read as it stood.
    private func open(_ t: MosaicTile) {
        switch t.kind {
        case .note: edit(note: t.id)
        case .work:
            guard let w = env.keep.work(t.version ?? t.projectID ?? "") else {
                mosaics.error = "Its work is not in the Keep or the Trunk, so it cannot be read."
                return
            }
            Palimpsest.open(w, at: PalimpsestTarget(eventID: nil), env: env)
        case .passage:
            guard let p = t.provenance else { return }
            look(p)
        case .object: looking = t
        }
    }

    private func look(_ p: TrunkEntry.Provenance) { Palimpsest.open(p, env: env) { mosaics.error = $0 } }

    private func edit(note id: String) {
        mosaics.selection = [id]
        #if os(iOS)
        focusSelection(atMost: mosaics.camera.zoom)   // the keyboard takes the lower half: the note keeps to the centre of what is left
        #endif
        Task { await mosaics.beginNote(id) }
    }

    @ViewBuilder private func menu(_ t: MosaicTile) -> some View {
        let order = mosaics.mosaic?.order ?? []
        let ids = mosaics.selection.contains(t.id) ? mosaics.selection : [t.id]   // on one of several chosen: them all, as Linux's
        switch t.kind {
        case .note:
            Button("Edit Note") { edit(note: t.id) }
            annotateButton(t)
        case .passage:
            Button("See It in the Spyglass") { open(t) }
            reviewButton(t)
            if !mosaics.passages(ids, following: false).isEmpty { followButton(ids, true) }
            if !mosaics.passages(ids, following: true).isEmpty { followButton(ids, false) }
            annotateButton(t)
        case .object: Button("Look") { open(t) }
        case .work: Button("Look Back Through the Spyglass") { open(t) }
        }
        Divider()
        if t.kind == .object { EmptyView() } else if let i = order.firstIndex(of: t.id) {
            Button("Move Earlier") { Task { await mosaics.shift(t.id, by: -1) } }.disabled(i == 0)
            Button("Move Later") { Task { await mosaics.shift(t.id, by: 1) } }.disabled(i == order.count - 1)
            Button("Remove from the Order") { Task { await mosaics.setOrder(order.filter { !ids.contains($0) }) } }
        } else {
            Button("Add to the Order") { Task { await mosaics.addToOrder(ids) } }
        }
        if mosaics.arrangement == .free {   // AC7: everything a drag does, without one
            Menu("Move") {
                Button("Left") { Task { await mosaics.move(ids, by: CGSize(width: -80, height: 0)) } }
                Button("Right") { Task { await mosaics.move(ids, by: CGSize(width: 80, height: 0)) } }
                Button("Up") { Task { await mosaics.move(ids, by: CGSize(width: 0, height: -80)) } }
                Button("Down") { Task { await mosaics.move(ids, by: CGSize(width: 0, height: 80)) } }
            }
        }
        if mosaics.selection.count == 1, let other = mosaics.selection.first, other != t.id {
            Button("Connect to the Selected Tile") { Task { await mosaics.connect(other, t.id) } }
        }
        let links = (mosaics.mosaic?.links ?? []).filter { $0.from == t.id || $0.to == t.id }
        if !links.isEmpty {   // the dot or name on the line, for the keyboard
            Menu("Edit Connection") {
                ForEach(links) { l in
                    Button((l.name.map { "\($0) · " } ?? "") + String(says(l.from == t.id ? l.to : l.from).prefix(60))) { editingLink = l.id }
                }
            }
        }
        Button(mosaics.selection.contains(t.id) ? "Deselect" : "Select with the Others") { mosaics.selection.formSymmetricDifference([t.id]) }
        Divider()
        Button("Remove from the Mosaic", role: .destructive) { Task { await mosaics.remove(ids) } }
    }

    /// SP-301 Q1, Q6: on the tile's menu, and by name on the selection's bar. [I-0447]: for every passage chosen, as Linux.
    @ViewBuilder private func reviewButton(_ t: MosaicTile) -> some View {
        if mosaics.standing(t)?.state == .newer { Button("Review…", systemImage: "doc.on.doc") { reviewing = t } }
    }
    private func followButton(_ ids: Set<String>, _ on: Bool) -> some View {
        Button(on ? "Follow Its Work" : "Stop Following", systemImage: on ? "link" : "pin") { Task { await mosaics.follow(ids, on) } }
    }

    private func annotateButton(_ t: MosaicTile) -> some View {
        Button("Tags and To Dos…", systemImage: "tag") { annotating = t }
    }

    // MARK: Connections and threads (Q9, Q10)

    /// Connections: solid, with an arrowhead where they point. The order's threads, In Order only: fine and dashed.
    private func lines(_ frames: [String: CGRect]) -> some View {
        Canvas { ctx, _ in
            if mosaics.arrangement == .ordered, let order = mosaics.mosaic?.order {
                for (a, b) in zip(order, order.dropFirst()) {
                    guard let from = frames[a], let to = frames[b] else { continue }
                    var p = Path()
                    p.move(to: CGPoint(x: from.midX, y: from.midY))
                    p.addLine(to: CGPoint(x: to.midX, y: to.midY))
                    ctx.stroke(p, with: .color(.secondary), style: StrokeStyle(lineWidth: 1, dash: [3, 4]))
                }
            }
            for l in mosaics.mosaic?.links ?? [] {
                guard let a = frames[l.from], let b = frames[l.to] else { continue }
                let start = Self.edge(of: a, toward: b), end = Self.edge(of: b, toward: a)
                var p = Path()
                p.move(to: start)
                p.addLine(to: end)
                if l.direction != .none { Self.arrow(&p, at: end, from: start) }
                if l.direction == .both { Self.arrow(&p, at: start, from: end) }
                ctx.stroke(p, with: .color(.primary.opacity(0.7)), style: StrokeStyle(lineWidth: 2, lineCap: .round, lineJoin: .round))
            }
            if let pull, let a = frames[pull.from] {
                var p = Path()
                p.move(to: CGPoint(x: a.maxX, y: a.midY))
                p.addLine(to: pull.to)
                ctx.stroke(p, with: .color(.accentColor), style: StrokeStyle(lineWidth: 2, lineCap: .round))
            }
        }
        .allowsHitTesting(false)
        .accessibilityHidden(true)
    }

    /// Where the line from `r`'s centre to `other`'s leaves `r`.
    static func edge(of r: CGRect, toward other: CGRect) -> CGPoint {
        let dx = other.midX - r.midX, dy = other.midY - r.midY
        guard dx != 0 || dy != 0 else { return CGPoint(x: r.midX, y: r.midY) }
        let k = min(dx == 0 ? .infinity : r.width / 2 / abs(dx), dy == 0 ? .infinity : r.height / 2 / abs(dy), 1)
        return CGPoint(x: r.midX + dx * k, y: r.midY + dy * k)
    }

    private static func arrow(_ p: inout Path, at tip: CGPoint, from: CGPoint) {
        let turn = atan2(tip.y - from.y, tip.x - from.x)
        for side in [-0.5, 0.5] {
            p.move(to: tip)
            p.addLine(to: CGPoint(x: tip.x - 11 * cos(turn + side), y: tip.y - 11 * sin(turn + side)))
        }
    }

    /// A connection's name, or a dot: what is clicked to change it.
    private func chip(_ l: MosaicLink) -> some View {
        Button { editingLink = l.id } label: {
            Group {
                if let name = l.name { Text(name).font(.caption).lineLimit(1).frame(maxWidth: 160).fixedSize() } else {
                    Circle().fill(.primary.opacity(0.7)).frame(width: 8, height: 8)
                }
            }
            .padding(6)
            .background(.regularMaterial, in: Capsule())
            .contentShape(Rectangle().inset(by: -8))
        }
        .buttonStyle(.plain)
        .contextMenu {
            Button("Edit Connection…") { editingLink = l.id }
            Button("Remove the Connection", role: .destructive) { Task { await mosaics.remove([l.id]) } }
        }
        .popover(isPresented: Binding(get: { editingLink == l.id }, set: { if !$0, editingLink == l.id { editingLink = nil } })) {
            LinkEditor(link: l, from: says(l.from), to: says(l.to), mosaics: mosaics) { editingLink = nil }
        }
        .accessibilityLabel("Connection\(l.name.map { ", \($0)," } ?? "") between \(says(l.from)) and \(says(l.to))")
    }

    private func says(_ id: String) -> String {
        mosaics.tile(id).map { String(MosaicTileView.says($0, mosaics.cards[id], object: mosaics.objectName($0), folder: mosaics.folder(of: $0)).prefix(120)) } ?? ""
    }

    /// Q9: drawn from the selected tile to another.
    private func handle(_ id: String, at f: CGRect, _ frames: [String: CGRect]) -> some View {
        Circle().fill(Color.accentColor).frame(width: 14, height: 14)
            .padding(12).contentShape(Circle())
            .position(x: f.maxX, y: f.midY)
            .gesture(DragGesture(minimumDistance: 2, coordinateSpace: .named("mosaic"))
                .onChanged { pull = Pull(from: id, to: $0.location) }
                .onEnded { v in
                    pull = nil
                    // the topmost tile there: later tiles lie above earlier ones
                    if let to = mosaics.placed.last(where: { $0.id != id && frames[$0.id]?.contains(v.location) == true }) {
                        Task { await mosaics.connect(id, to.id) }
                    }
                })
            .help("Drag to another tile to connect them")
            .accessibilityHidden(true)   // Connect, on the bar and the menu, does the same
    }

    // MARK: Commands

    private var bar: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 8) {
                noteButton
                objectButton
                undoButtons
                statesButton
                arrangementPicker.frame(width: 160)
                severalToggle
                more { EmptyView() }
            }
            .fixedSize()
            VStack(alignment: .leading, spacing: 6) {   // the smallest Mac window, an iPad beside another app: two rows, all by name
                HStack(spacing: 8) { noteButton; objectButton; statesButton }
                HStack(spacing: 8) { undoButtons; severalToggle; arrangementPicker.frame(width: 130); more { EmptyView() } }
            }
            .fixedSize()
            VStack(spacing: 6) {
                HStack(spacing: 8) {
                    noteButton.labelStyle(.titleOnly).fixedSize()
                    undoButtons.labelStyle(.iconOnly).fixedSize()
                    Spacer(minLength: 0)
                    more { objectButton; severalToggle; statesButton }.fixedSize()
                }
                arrangementPicker
            }
        }
        .labelStyle(.titleAndIcon)
        .buttonStyle(.bordered)
        .menuStyle(.button)
        .lineLimit(1)
        .padding(10)
        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 14))
        // On the bar itself: its button may be inside a menu that has closed.
        .popover(isPresented: $mosaics.showingStates, arrowEdge: .bottom) { EarlierStates(mosaics: mosaics) { mosaics.showingStates = false } }
    }

    private var noteButton: some View {
        Button("Add Note", systemImage: "note.text.badge.plus") { addNote() }
    }
    private func addNote() {
        Task {
            mosaics.arrangement = .free
            let c = mosaics.camera
            if let id = await mosaics.add(.note(), at: CGPoint(x: c.x - 100, y: c.y - 70)) { edit(note: id) }
        }
    }
    private var objectButton: some View { Button("Add World Object…", systemImage: "person.crop.square") { mosaics.choosingObject = true } }
    private var undoButtons: some View {
        HStack(spacing: 8) {
            Button("Undo", systemImage: "arrow.uturn.backward") { Task { await mosaics.undo() } }
                .disabled(mosaics.undoTitle == nil).help(mosaics.undoTitle.map { "Undo \($0)" } ?? "Undo")
            Button("Redo", systemImage: "arrow.uturn.forward") { Task { await mosaics.redo() } }
                .disabled(mosaics.redoTitle == nil).help(mosaics.redoTitle.map { "Redo \($0)" } ?? "Redo")
        }
    }
    private var statesButton: some View { Button("Earlier States…", systemImage: "clock.arrow.circlepath") { mosaics.showingStates = true } }
    private var severalToggle: some View {
        Toggle("Select Several", systemImage: "checklist", isOn: $mosaics.selectingSeveral).toggleStyle(.button)
    }
    private var arrangementPicker: some View {
        Picker("Arrangement", selection: Binding(get: { mosaics.arrangement }, set: { mosaics.arrangement = $0 })) {
            Text("Free").tag(MosaicModel.Arrangement.free)
            Text("In Order").tag(MosaicModel.Arrangement.ordered)
        }
        .pickerStyle(.segmented).labelsHidden()
    }
    private func more(@ViewBuilder _ first: () -> some View) -> some View {
        Menu("More", systemImage: "ellipsis.circle") {
            first()
            Button("Fit All") { fitAll() }
            Button("Actual Size") { mosaics.camera.zoom = 1 }
            Divider()
            Button("Rename…") { mosaics.renaming = true }
            Button("Delete…", role: .destructive) { mosaics.deleting = true }
        }
    }

    private var selectionBar: some View {
        let one = mosaics.selection.count == 1 ? mosaics.selection.first.flatMap(mosaics.tile) : nil
        let chosen = mosaics.selection, off = mosaics.passages(chosen, following: false)
        let following = HStack(spacing: 8) {
            if let one, one.kind == .passage { reviewButton(one) }
            if !off.isEmpty || !mosaics.passages(chosen, following: true).isEmpty { followButton(chosen, !off.isEmpty) }
        }
        let notes = HStack(spacing: 8) { if let one, one.kind == .passage || one.kind == .note { annotateButton(one) } }
        return ViewThatFits(in: .horizontal) {
            HStack(spacing: 8) { selectionCount; following.labelStyle(.titleAndIcon); notes.labelStyle(.titleAndIcon); selectionCommands.labelStyle(.titleAndIcon) }
            VStack(spacing: 6) { selectionCount; HStack(spacing: 8) { following; notes }; selectionCommands }.labelStyle(.titleOnly)   // iPhone: by name still
            VStack(spacing: 6) { selectionCount; following; notes; selectionCommands }.labelStyle(.titleOnly).controlSize(.small)
        }
        .buttonStyle(.bordered).lineLimit(1)
        .padding(10)
        .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 14))
    }

    private var selectionCount: some View {
        Text(mosaics.selection.count == 1 ? "1 selected" : "\(mosaics.selection.count) selected").font(.callout).foregroundStyle(.secondary)
    }

    private var selectionCommands: some View {
        let ids = mosaics.selection
        return HStack(spacing: 8) {
            Button("Connect", systemImage: "point.topleft.down.to.point.bottomright.curvepath") {
                Task { await mosaics.connectChosen() }
            }
            .disabled(ids.count != 2).help("Select two tiles to connect them")
            Button("Add to the Order", systemImage: "list.number") { Task { await mosaics.addToOrder(ids) } }
                .disabled(!mosaics.canOrderChosen)
            Button("Remove", systemImage: "trash", role: .destructive) { Task { await mosaics.remove(ids) } }
        }
        .fixedSize()
    }

    // MARK: Camera

    private var commands: TrunkCameraCommands {
        TrunkCameraCommands(trunk: nil, hasSelection: !mosaics.selection.isEmpty, fitAll: { fitAll() }, focusSelection: { focusSelection() },
                            actualSize: { mosaics.camera.zoom = 1 }, zoomBy: { mosaics.camera.zoomBy($0) })
    }

    /// In Order wraps at about the view's width: readable on an iPhone, long rows on a Mac.
    private func sized(_ s: CGSize) {
        viewSize = s
        mosaics.orderWidth = min(max(s.width, 480), TrunkModel.rowWidth)
    }

    /// The first time an arrangement is shown: everything in Free; In Order, the full width from its first row.
    private func firstLook() {
        guard mosaics.keptCamera == nil else { return }
        fitAll()
        guard mosaics.arrangement == .ordered, viewSize.width > 0 else { return }
        let z = min(viewSize.width * 0.9 / mosaics.orderWidth, 1), below = barBottom + 16
        guard z > mosaics.camera.zoom else { return }
        mosaics.camera = .init(zoom: z, x: mosaics.orderWidth / 2, y: (viewSize.height / 2 - below) / z)
    }

    /// Fitted between what stands above and below (`clear`), or in the whole view.
    private func show(_ frames: [CGRect], fill: Double, atMost: Double, clear: ClosedRange<Double>? = nil) {
        guard let first = frames.first, viewSize.width > 0, viewSize.height > 0 else { return }
        let box = frames.dropFirst().reduce(first) { $0.union($1) }
        let y = clear ?? 0...viewSize.height
        let fit = min(viewSize.width * fill / box.width, (y.upperBound - y.lowerBound) * fill / box.height, atMost)
        let z = min(max(fit, TrunkModel.zoomRange.lowerBound), TrunkModel.zoomRange.upperBound)
        mosaics.camera = .init(zoom: z, x: box.midX, y: box.midY + (viewSize.height / 2 - (y.lowerBound + y.upperBound) / 2) / z)
    }
    private func fitAll() {
        let bottom = viewSize.height - foot
        show(mosaics.placed.map(\.frame), fill: 0.9, atMost: 1, clear: bottom - barBottom > 80 ? barBottom...bottom : nil)
    }
    private func focusSelection(atMost: Double = .infinity) {
        show(mosaics.placed.filter { mosaics.selection.contains($0.id) }.map(\.frame), fill: 0.6, atMost: atMost)
    }
}

// MARK: — One tile

struct MosaicTileView: View {
    @Environment(AppEnvironment.self) private var env
    let tile: MosaicTile
    let card: TrunkObject?
    let mosaics: MosaicModel
    let onScreen: Double
    let selected: Bool
    let number: Int?
    let review: () -> Void

    var body: some View {
        Group {
            if tile.kind == .note {
                Text(tile.text?.isEmpty == false ? tile.text! : "Empty note")
                    .font(.callout).italic(tile.text?.isEmpty != false)
                    .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topLeading)
                    .padding(12)
                    .background(Color.yellow.opacity(0.28))
                    .background(Destination.surface)
                    .overlay(alignment: .top) { Rectangle().fill(Color.yellow.opacity(0.7)).frame(height: 6) }
                    .overlay { Rectangle().stroke(selected ? Color.accentColor : .secondary.opacity(0.45), lineWidth: selected ? 2.5 : 1) }
            } else if tile.kind == .object {   // SP-301 Q8: a plaque, unlike a passage's paper or a note
                HStack(spacing: 10) {
                    Image(ObjectCardKind.all.first { $0.kind == tile.objectKind }?.systemImage ?? "inkwyn.item").font(.title2)
                    VStack(alignment: .leading, spacing: 2) {
                        Text(mosaics.objectName(tile)).font(.headline).lineLimit(2)
                        Text(tile.objectKind?.capitalized ?? "").font(.caption).foregroundStyle(.secondary)
                        if mosaics.objectAway(tile) { Text("Not available").font(.caption).foregroundStyle(.secondary) }
                    }
                    Spacer(minLength: 0)
                }
                .padding(.horizontal, 16)
                .frame(maxWidth: .infinity, maxHeight: .infinity)
                .background(Color.accentColor.opacity(0.14), in: Capsule())
                .background(Destination.surface, in: Capsule())
                .overlay { Capsule().stroke(selected ? Color.accentColor : .secondary, lineWidth: selected ? 2.5 : 1) }
            } else if let card {
                TrunkObjectView(object: card, onScreen: onScreen, selected: selected)
                    .overlay(alignment: .center) {
                        if tile.kind == .work, !available {   // Q1: said, never hidden
                            Text("Not available").font(.callout).padding(8).background(.regularMaterial, in: Capsule())
                        }
                    }
            }
        }
        .overlay(alignment: .topTrailing) {
            if let number {
                Text("\(number)").font(.title3.weight(.bold)).padding(.horizontal, 9).padding(.vertical, 3)
                    .background(.regularMaterial, in: Capsule()).overlay { Capsule().stroke(.secondary) }.padding(6)
            }
        }
        .overlay(alignment: .bottom) {   // one row at the foot: SP-302's tags and To Dos, SP-301's mark (Q4, Q5)
            HStack(spacing: 6) {
                if let notes = Self.notes(tile) {
                    HStack(spacing: 6) {
                        if let tags = notes.tags { Label(tags, systemImage: "tag") }
                        if let todo = notes.todo { Label(todo, systemImage: "checklist").layoutPriority(1) }
                    }
                    .font(.caption).lineLimit(1).foregroundStyle(.secondary)
                    .padding(.horizontal, 8).padding(.vertical, 4)
                    .background(.regularMaterial, in: Capsule())
                    .allowsHitTesting(false)
                }
                Spacer(minLength: 0)
                if let mark = mosaics.mark(tile) {
                    let newer = mosaics.newer(tile) != nil, short = Self.notes(tile) != nil && mark == "Following"
                    Button(action: review) {   // beside notes, plain following is its link alone: the row is a tile's width
                        Label(short ? "" : mark, systemImage: newer ? "sparkles" : "link").font(.caption.weight(newer ? .bold : .regular)).lineLimit(1)
                            .padding(.horizontal, 8).padding(.vertical, 4)
                            .foregroundStyle(newer ? AnyShapeStyle(.white) : AnyShapeStyle(.secondary))
                            .background(newer ? AnyShapeStyle(Color.accentColor) : AnyShapeStyle(.regularMaterial), in: Capsule())
                    }
                    .buttonStyle(.plain).allowsHitTesting(newer).layoutPriority(1)
                }
            }
            .labelStyle(TightLabel())
            .padding(6)
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(Self.says(tile, card, object: mosaics.objectName(tile), folder: mosaics.folder(of: tile)))
        .accessibilityValue([number.map { "Number \($0) in the order" }, mosaics.mark(tile),
                             tile.kind == .object && mosaics.objectAway(tile) ? "Not available" : nil,
                             Self.notes(tile)?.tags.map { "Tags: \($0)" }, Self.notes(tile)?.todo].compactMap { $0 }.joined(separator: ", "))
    }

    private var available: Bool {
        guard let w = env.keep.work(tile.version ?? tile.projectID ?? "") else { return false }
        if case .unavailable = env.keep.cards[w.id] { return false }
        return true
    }

    /// What a tile shows of its tags and To Dos; nil when it has neither.
    static func notes(_ t: MosaicTile) -> (tags: String?, todo: String?)? {
        let left = (t.todo ?? []).filter { !$0.done }.count
        let tags = (t.tags ?? []).isEmpty ? nil : t.tags?.joined(separator: ", ")
        let todo = (t.todo ?? []).isEmpty ? nil : left == 0 ? "All done" : "\(left) to do"
        return tags == nil && todo == nil ? nil : (tags, todo)
    }

    static func says(_ t: MosaicTile, _ card: TrunkObject?, object: String, folder: String? = nil) -> String {
        switch t.kind {
        case .note: "Your note: \(t.text?.isEmpty == false ? t.text! : "empty")"
        case .work: "The work \(KeepModel.called(t.title ?? "Untitled", folder))"
        case .object: "The \(t.objectKind ?? "object") \(object)"
        case .passage: "A passage from \(card?.title ?? "a work")" + (card.map { $0.place.isEmpty ? "" : ", \($0.place)" } ?? "") + ": \(card?.opening ?? "")"
        }
    }
}

private struct TightLabel: LabelStyle {
    func makeBody(configuration: Configuration) -> some View { HStack(spacing: 3) { configuration.icon; configuration.title } }
}

/// SP-302 Q14, Q15: a passage's or a note's tags and To Dos. Each change is kept as it is made.
struct TileNotes: View {
    let mosaics: MosaicModel
    let tile: MosaicTile
    let close: () -> Void
    private struct Item: Identifiable { let id = UUID(); var text: String; var done: Bool }
    @State private var tags: [String]
    @State private var items: [Item]
    @State private var offered: [String] = []
    @State private var newTag = ""
    @State private var newItem = ""
    @FocusState private var editing: UUID?

    init(mosaics: MosaicModel, tile: MosaicTile, close: @escaping () -> Void) {
        self.mosaics = mosaics; self.tile = tile; self.close = close
        _tags = State(initialValue: tile.tags ?? [])
        _items = State(initialValue: (tile.todo ?? []).map { Item(text: $0.text, done: $0.done) })
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text("Tags and To Dos").font(.headline)
                Spacer()
                Button("Done") { add(tag: newTag); addItem(); keepItems(); close() }.keyboardShortcut(.cancelAction)
            }
            ScrollView {
                VStack(alignment: .leading, spacing: 10) {
                    Text("Tags").font(.subheadline.weight(.semibold))
                    if !tags.isEmpty { FlowLayout(spacing: 6) { ForEach(tags, id: \.self) { t in TagChip(tag: t) { tags.removeAll { $0 == t }; keepTags() } } } }
                    TextField("Add a tag…", text: $newTag).textFieldStyle(.roundedBorder).onSubmit { add(tag: newTag) }
                    let more = offered.filter { !tags.contains($0) }
                    if !more.isEmpty {
                        Text("From its scene").font(.caption).foregroundStyle(.secondary)
                        FlowLayout(spacing: 6) { ForEach(more, id: \.self) { t in Button(t, systemImage: "plus") { add(tag: t) }.controlSize(.small) } }
                    }
                    Divider()
                    Text("To Dos").font(.subheadline.weight(.semibold))
                    ForEach($items) { $item in row($item) }
                    TextField("Add an item…", text: $newItem).textFieldStyle(.roundedBorder).onSubmit { addItem() }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            Text("They go with it when you Begin a Story.").font(.caption).foregroundStyle(.secondary)
        }
        .padding()
        .frame(minWidth: 320, idealWidth: 400, minHeight: 360, idealHeight: 460)
        .onChange(of: editing) { keepItems() }   // an item's new words, once the writer leaves it
        .task { offered = await mosaics.sourceTags(of: tile) }
    }

    private func row(_ item: Binding<Item>) -> some View {
        let i = items.firstIndex { $0.id == item.wrappedValue.id } ?? 0
        return HStack(spacing: 8) {
            Button { item.wrappedValue.done.toggle(); keepItems() } label: {
                Image(systemName: item.wrappedValue.done ? "checkmark.square.fill" : "square")
            }
            .accessibilityLabel(item.wrappedValue.text).accessibilityValue(item.wrappedValue.done ? "Done" : "Not done")
            TextField("Item", text: item.text).textFieldStyle(.plain).strikethrough(item.wrappedValue.done)
                .focused($editing, equals: item.wrappedValue.id).onSubmit { keepItems() }
            Button("Move Up", systemImage: "chevron.up") { items.swapAt(i, i - 1); keepItems() }.disabled(i == 0)
            Button("Move Down", systemImage: "chevron.down") { items.swapAt(i, i + 1); keepItems() }.disabled(i >= items.count - 1)
            Button("Remove", systemImage: "xmark") { items.removeAll { $0.id == item.wrappedValue.id }; keepItems() }
        }
        .labelStyle(.iconOnly).buttonStyle(.borderless)
    }

    private func add(tag raw: String) {
        let t = raw.trimmingCharacters(in: .whitespacesAndNewlines)
        newTag = ""
        guard !t.isEmpty, !tags.contains(t) else { return }
        tags.append(t)
        keepTags()
    }
    private func addItem() {
        let t = newItem.trimmingCharacters(in: .whitespacesAndNewlines)
        newItem = ""
        guard !t.isEmpty else { return }
        items.append(Item(text: t, done: false))
        keepItems()
    }
    private func keepTags() { let t = tags; Task { await mosaics.setTags(tile.id, t) } }
    private func keepItems() {
        let kept = items.map { SceneTodoItem(text: $0.text.trimmingCharacters(in: .whitespacesAndNewlines), done: $0.done) }.filter { !$0.text.isEmpty }
        Task { await mosaics.setTodo(tile.id, kept) }
    }
}

/// SP-301 Q6: her words and the work's newer ones, no marks between them: she reads both and chooses.
struct FollowReview: View {
    let mosaics: MosaicModel
    let tile: MosaicTile
    /// Closes; with a place, the Spyglass opens there.
    let close: (TrunkEntry.Provenance?) -> Void
    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var width
    #endif

    var body: some View {
        let f = mosaics.standing(tile)
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text("Review").font(.headline)
                Spacer()
                Button("Done") { close(nil) }.keyboardShortcut(.cancelAction)
            }
            if f?.otherBranch == true { Text("The work is on another branch now. This is the passage's own.").font(.callout).foregroundStyle(.secondary) }
            if let f, let text = f.text, let at = f.provenance {
                let mine = side("Yours", f.takenAt, tile.text ?? "", tile.provenance)
                let newer = side("Newer", f.at, text, at)
                #if os(iOS)
                if width == .compact { VStack(spacing: 12) { mine; newer } } else { HStack(spacing: 16) { mine; newer } }
                #else
                HStack(spacing: 16) { mine; newer }
                #endif
                HStack {
                    Button("Keep Mine") { Task { await mosaics.keepMine(tile.id, over: f) }; close(nil) }
                    Spacer()
                    Button("Adopt") { Task { await mosaics.adopt(tile.id, f) }; close(nil) }.buttonStyle(.borderedProminent)
                }
            } else {
                Text("Nothing newer to review now.").foregroundStyle(.secondary).frame(maxWidth: .infinity, maxHeight: .infinity)
            }
        }
        .padding()
        #if os(macOS)
        .frame(minWidth: 640, idealWidth: 800, minHeight: 400, idealHeight: 540)
        #endif
    }

    private func side(_ name: String, _ when: String?, _ text: String, _ at: TrunkEntry.Provenance?) -> some View {
        VStack(alignment: .leading, spacing: 6) {
            Text([name, when.map(PalimpsestView.when)].compactMap { $0 }.joined(separator: " · ")).font(.subheadline.weight(.semibold))
            ScrollView { Text(text).textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading).padding(10) }
                .background(.background.secondary, in: RoundedRectangle(cornerRadius: 8))
            Button("See It in the Spyglass") { close(at) }.controlSize(.small)
        }
    }
}

/// SP-301 Q7: the World objects of the Trunk's works and this Mosaic's.
private struct WorldObjectChooser: View {
    let mosaics: MosaicModel
    let works: Set<String>
    let done: (MosaicModel.Choice?) -> Void
    @State private var choices: [MosaicModel.Choice]?

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                Text("Add World Object").font(.headline)
                Spacer()
                Button("Cancel", role: .cancel) { done(nil) }.keyboardShortcut(.cancelAction)
            }
            if let choices {
                WorldObjectList(all: choices.map(\.object), chosen: Set((mosaics.mosaic?.tiles ?? []).compactMap(\.objectID)),
                                none: "No World object is tied to a scene of these works.") { o in done(choices.first { $0.id == o.objectID }) }
            } else { ProgressView("Reading the works…").frame(maxWidth: .infinity, maxHeight: .infinity) }
        }
        .padding()
        .frame(minWidth: 320, idealWidth: 360, minHeight: 380, idealHeight: 480)
        .task { choices = await mosaics.objectChoices(works) }
    }
}

/// SP-301 Q8: a World object's picture and written details, read when opened. Nothing here can be changed.
private struct WorldObjectLook: View {
    let mosaics: MosaicModel
    let tile: MosaicTile
    let close: () -> Void
    @State private var detail: ObjectDetail?
    @State private var picture: Image?
    @State private var failure: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            HStack {
                VStack(alignment: .leading) {
                    Text(detail?.displayName ?? mosaics.objectName(tile)).font(.title2.weight(.semibold))
                    Text(tile.objectKind?.capitalized ?? "").foregroundStyle(.secondary)
                }
                Spacer()
                Button("Done", action: close).keyboardShortcut(.cancelAction)
            }
            if let detail {
                ScrollView {
                    VStack(alignment: .leading, spacing: 12) {
                        if let picture { picture.resizable().scaledToFit().frame(maxHeight: 260).accessibilityLabel("Picture of \(detail.displayName)") }
                        if !detail.subtitle.isEmpty { Text(detail.subtitle).font(.headline) }
                        if !detail.notes.isEmpty { Text(detail.notes) }
                        ForEach(detail.attributes.filter { !$0.value.isEmpty }.sorted { $0.key < $1.key }, id: \.key) { LabeledContent($0.key.capitalized, value: $0.value) }
                        if !detail.tags.isEmpty { LabeledContent("Tags", value: detail.tags.joined(separator: ", ")) }
                        if picture == nil, detail.subtitle.isEmpty, detail.notes.isEmpty { Text("Nothing is written of it yet.").foregroundStyle(.secondary) }
                    }
                    .textSelection(.enabled).frame(maxWidth: .infinity, alignment: .leading)
                }
            } else if let failure {
                Text("Not available: \(failure)").foregroundStyle(.secondary).frame(maxWidth: .infinity, maxHeight: .infinity)
            } else { ProgressView().frame(maxWidth: .infinity, maxHeight: .infinity) }
        }
        .padding()
        .frame(minWidth: 320, idealWidth: 440, minHeight: 320, idealHeight: 480)
        .task {
            do { detail = try await mosaics.detail(of: tile) } catch { failure = (error as? ScriviError)?.message ?? error.localizedDescription }
            guard let path = mosaics.objects[tile.objectID ?? ""]?.imagePath, !path.isEmpty else { return }
            picture = await Task.detached {
                #if os(macOS)
                NSImage(contentsOfFile: path).map { Image(nsImage: $0) }
                #else
                UIImage(contentsOfFile: path).map { Image(uiImage: $0) }
                #endif
            }.value
        }
    }
}

/// Q8: a note's words, edited in place; one act when the editing ends.
private struct NoteEditor: View {
    @Bindable var mosaics: MosaicModel
    @FocusState private var typing: Bool

    var body: some View {
        VStack(alignment: .trailing, spacing: 0) {
            TextEditor(text: $mosaics.draft)
                .font(.callout).scrollContentBackground(.hidden).focused($typing)
                .accessibilityLabel("Note")
            Button("Done") { Task { await mosaics.endNote() } }
                .controlSize(.small).keyboardShortcut(.cancelAction).padding(6)
        }
        .background(Color.yellow.opacity(0.28))
        .background(Destination.surface)
        .overlay { Rectangle().stroke(Color.accentColor, lineWidth: 2) }
        .onAppear { typing = true }
    }
}

/// Q9: a connection's direction, name and note; one act when it closes changed.
private struct LinkEditor: View {
    let link: MosaicLink
    let from: String, to: String
    let mosaics: MosaicModel
    let close: () -> Void
    @State private var edited: MosaicLink
    @State private var reversed = false
    @State private var removed = false

    init(link: MosaicLink, from: String, to: String, mosaics: MosaicModel, close: @escaping () -> Void) {
        self.link = link; self.from = from; self.to = to; self.mosaics = mosaics; self.close = close
        _edited = State(initialValue: link)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Connection").font(.headline)
            Text("\(reversed ? to : from)\n\(edited.direction == .none ? "—" : edited.direction == .both ? "↕" : "↓")\n\(reversed ? from : to)")
                .font(.caption).foregroundStyle(.secondary).lineLimit(6)
            Picker("Direction", selection: $edited.direction) {
                Text("None").tag(MosaicLink.Direction.none)
                Text("One Way").tag(MosaicLink.Direction.forward)
                Text("Both").tag(MosaicLink.Direction.both)
            }
            .pickerStyle(.segmented)
            Button("Reverse") { reversed.toggle() }.disabled(edited.direction != .forward)
            TextField("Name (optional)", text: Binding(get: { edited.name ?? "" }, set: { edited.name = $0.isEmpty ? nil : $0 }))
            TextField("Note (optional)", text: Binding(get: { edited.note ?? "" }, set: { edited.note = $0.isEmpty ? nil : $0 }), axis: .vertical)
                .lineLimit(2...6)
            HStack {
                Button("Remove", role: .destructive) { removed = true; close(); Task { await mosaics.remove([link.id]) } }
                Spacer()
                Button("Done") { close() }.keyboardShortcut(.defaultAction)
            }
        }
        .textFieldStyle(.roundedBorder)
        .padding()
        .frame(minWidth: 300, maxWidth: 360)
        .onDisappear { if !removed, edited != link || reversed { Task { await mosaics.edit(edited, reverse: reversed) } } }
    }
}

/// Q4: every state by date, on every branch. Choosing one shows it; an act made there starts a branch and the later states stay.
private struct EarlierStates: View {
    let mosaics: MosaicModel
    let close: () -> Void
    @State private var states: [MosaicState]?

    var body: some View {
        VStack(alignment: .leading, spacing: 8) {
            HStack {
                Text("Earlier States").font(.headline)
                Spacer()
                Button("Done", action: close)
            }
            Text("Choose one to see it. Nothing later is lost.").font(.caption).foregroundStyle(.secondary)
            if let states {
                List(states) { s in
                    Button { Task { await mosaics.go(to: s.eventID); self.states = await mosaics.states() } } label: {
                        HStack {
                            VStack(alignment: .leading) {
                                Text(MosaicModel.title(of: s.act))
                                Text(PalimpsestView.when(s.at) + (s.otherBranch == true ? " · another branch" : ""))
                                    .font(.caption).foregroundStyle(.secondary)
                            }
                            Spacer()
                            if s.current == true { Image(systemName: "checkmark").foregroundStyle(Color.accentColor) }
                        }
                        .contentShape(Rectangle())
                    }
                    .buttonStyle(.plain)
                    .accessibilityAddTraits(s.current == true ? .isSelected : [])
                }
                .listStyle(.plain)
            } else { ProgressView().frame(maxWidth: .infinity, maxHeight: .infinity) }
        }
        .padding()
        .frame(minWidth: 300, idealWidth: 340, minHeight: 360, idealHeight: 480)
        .task { states = await mosaics.states() }
    }
}

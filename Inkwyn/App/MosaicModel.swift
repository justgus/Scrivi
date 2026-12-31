import Foundation
import SwiftUI

// EP-065 S6 (SP-300): the writer's Mosaics. Rulings: docs/Sprints/Closed/Sprint-SP-300.md (Q1–Q12). The core keeps each Mosaic and
// its History (scrivi_mosaic_*); this model asks, one call after another, and shows the answer.

@Observable @MainActor final class MosaicModel {

    private let engine: ScriviEngine
    private let appSupportRoot: String
    private let defaults: UserDefaults
    unowned let keep: KeepModel

    private(set) var all: [MosaicHead] = []        // oldest first
    private(set) var mosaic: Mosaic?               // the one open (Q5)
    /// Each tile as the Trunk's card draws it, its text cut to what a card can show: a whole chapter is never laid out.
    private(set) var cards: [String: TrunkObject] = [:]
    /// Q6: the Mosaic last deleted here — Undo brings it back.
    private(set) var deleted: MosaicHead?
    /// SP-303 Q9: the deletion still said at the foot of the Trunk, with Undo.
    var sayingDeleted = false
    /// Renaming or deleting the open Mosaic — asked from its bar, or from its tab.
    var renaming = false { didSet { if renaming { newName = mosaic?.name ?? "" } } }
    var newName = ""
    var deleting = false
    /// Asked for from its bar or from the destination menu; the open Mosaic answers them.
    var addingNote = false
    var choosingObject = false
    var showingStates = false
    var beginning = false   // Begin a Story (SP-302 Q7)
    /// What was just added, and where: said once, with a way there (Q7).
    var notice: MosaicHead?
    var error: String?

    var selection: Set<String> = []
    /// Tapping adds to the selection instead of replacing it (⌘- or ⇧-click does so on the Mac).
    var selectingSeveral = false { didSet { if !selectingSeveral, selection.count > 1 { selection = [] } } }
    private(set) var editingNote: String?
    /// The words being typed: one act when the editing ends (Q3), and kept on the device until then, so quitting loses nothing.
    var draft = "" { didSet { if let m = mosaic, let e = editingNote { Self.keepDraft([m.mosaicID, e, draft], defaults) } } }

    init(engine: ScriviEngine, appSupportRoot: String, keep: KeepModel, defaults: UserDefaults) {
        self.engine = engine
        self.appSupportRoot = appSupportRoot
        self.keep = keep
        self.defaults = defaults
        views = defaults.data(forKey: Self.viewsKey).flatMap { try? JSONDecoder().decode([String: Kept].self, from: $0) } ?? [:]
    }

    // MARK: — How each is looked at (Q5, Q10): kept on this device, never in its History

    enum Arrangement: String, Codable { case free, ordered }
    struct Kept: Codable, Equatable {
        var arrangement = Arrangement.free
        var free: TrunkModel.Camera?, ordered: TrunkModel.Camera?
    }
    nonisolated static let openKey = "scrivi.trunk.mosaic.v1"
    nonisolated static let viewsKey = "scrivi.trunk.mosaic.views.v1"
    private var views: [String: Kept] { didSet { defaults.set(try? JSONEncoder().encode(views), forKey: Self.viewsKey) } }
    private var kept: Kept {
        get { mosaic.flatMap { views[$0.mosaicID] } ?? Kept() }
        set { if let id = mosaic?.mosaicID { views[id] = newValue } }
    }
    var arrangement: Arrangement { get { kept.arrangement } set { kept.arrangement = newValue } }
    /// Nil until it has been looked at: the surface then fits everything.
    var keptCamera: TrunkModel.Camera? { arrangement == .free ? kept.free : kept.ordered }
    var camera: TrunkModel.Camera {
        get { keptCamera ?? TrunkModel.Camera() }
        set { if arrangement == .free { kept.free = newValue } else { kept.ordered = newValue } }
    }

    // MARK: — Asking the core, one call after another

    private var tail: Task<Void, Never>?
    private var waiting = 0

    private func inTurn<T: Sendable>(_ work: @escaping @Sendable () throws -> T) async throws -> T {
        let before = tail
        let mine = Task.detached { () async throws -> T in
            await before?.value
            return try work()
        }
        tail = Task { _ = await mine.result }
        return try await mine.value
    }

    /// A change to the open Mosaic. Its answer is shown unless a later change is already on its way.
    @discardableResult
    private func change(_ failing: String, _ work: @escaping @Sendable (ScriviEngine, String, String) throws -> (Mosaic, [String])) async -> [String] {
        guard let id = mosaic?.mosaicID else { return [] }
        let engine = engine, root = appSupportRoot
        waiting += 1
        do {
            let r = try await inTurn { try work(engine, root, id) }
            waiting -= 1
            if waiting == 0, mosaic?.mosaicID == id { show(r.0) }
            return r.1
        } catch {
            waiting -= 1
            self.error = "\(failing): \(Self.why(error))"
            if waiting == 0, mosaic?.mosaicID == id, let now = try? await inTurn({ try engine.mosaicGet(appSupportRoot: root, mosaicID: id) }) {
                show(now)   // what the screen ran ahead with is taken back
            }
            return []
        }
    }

    private static func why(_ e: Error) -> String { (e as? ScriviError)?.message ?? e.localizedDescription }

    private func show(_ m: Mosaic) {
        let before = Dictionary(uniqueKeysWithValues: (mosaic?.tiles ?? []).map { ($0.id, $0.provenance) })
        let asked = followed
        mosaic = m
        defer { if followed != asked { checkFollowed() } }
        var next: [String: TrunkObject] = [:]
        for t in m.tiles where t.kind == .passage || t.kind == .work {   // a passage's words change only by adopting others
            next[t.id] = before[t.id] == .some(t.provenance) ? cards[t.id] ?? Self.card(t) : Self.card(t)
        }
        cards = next
        selection.formIntersection(m.tiles.map(\.id))
        if let e = editingNote, !m.tiles.contains(where: { $0.id == e }) { editingNote = nil }
        if let i = all.firstIndex(where: { $0.mosaicID == m.mosaicID }) {
            all[i] = MosaicHead(mosaicID: m.mosaicID, name: m.name, createdAt: all[i].createdAt, modifiedAt: all[i].modifiedAt, tiles: m.tiles.count)
        }
    }

    private static func card(_ t: MosaicTile) -> TrunkObject {
        if t.kind == .work { return TrunkObject(id: t.version ?? t.projectID ?? "", kind: .folio, title: t.title ?? "", date: "") }
        let text = t.text ?? ""
        return TrunkObject(id: t.id, kind: TrunkObject.entryKind(text), title: t.provenance?.workTitle ?? "", date: "",
                           text: String(text.prefix(1500)), place: t.provenance.map(TrunkObject.place) ?? "")
    }

    private func readList() async throws {
        let engine = engine, root = appSupportRoot
        all = try await inTurn { try engine.mosaicList(appSupportRoot: root) }
    }

    // MARK: — Finding, opening, making (Q5, Q6)

    func load() async {
        do { try await readList() } catch { self.error = "The Mosaics could not be read: \(Self.why(error))" }
        if mosaic == nil, let id = defaults.string(forKey: Self.openKey), all.contains(where: { $0.mosaicID == id }) { await open(id) }
    }

    func open(_ id: String) async {
        await endNote()
        let engine = engine, root = appSupportRoot
        do {
            let m = try await inTurn { try engine.mosaicGet(appSupportRoot: root, mosaicID: id) }
            leave()
            show(m)
            refreshObjects()
            defaults.set(id, forKey: Self.openKey)
            if let d = defaults.stringArray(forKey: Self.draftKey), d.count == 3, d[0] == id {   // typed, and never finished
                await write(note: d[1], d[2])
                Self.keepDraft(nil, defaults)
            }
        } catch { self.error = "This Mosaic could not be opened: \(Self.why(error))" }
    }

    /// Back to the Scriptorium.
    func close() async {
        await endNote()
        leave()
        defaults.removeObject(forKey: Self.openKey)
    }

    private func leave() {
        mosaic = nil
        cards = [:]
        standings = [:]
        objects = [:]
        selection = []
        selectingSeveral = false
        editingNote = nil
        notice = nil
    }

    func create() async -> MosaicHead? {
        let engine = engine, root = appSupportRoot
        do {
            let m = try await inTurn { try engine.mosaicCreate(appSupportRoot: root) }
            try await readList()
            return all.first { $0.mosaicID == m.mosaicID }
        } catch {
            self.error = "The Mosaic could not be made: \(Self.why(error))"
            return nil
        }
    }

    /// The two chosen, connected in the order they were added.
    func connectChosen() async {
        let two = (mosaic?.tiles.map(\.id) ?? []).filter(selection.contains)
        if two.count == 2 { await connect(two[0], two[1]) }
    }
    /// Whether one of the chosen can still join the order.
    var canOrderChosen: Bool {
        let order = mosaic?.order ?? []
        return (mosaic?.tiles ?? []).contains { $0.kind != .object && selection.contains($0.id) && !order.contains($0.id) }
    }

    /// Build a Mosaic: made, and gone to at once (the inscription's, and the destination menu's).
    func build() { Task { if let m = await create() { await open(m.mosaicID) } } }

    func rename(_ name: String) async {
        mosaic?.name = name
        await change("It could not be renamed") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.rename(name)]) }
    }

    func delete() async {
        guard let id = mosaic?.mosaicID, let head = all.first(where: { $0.mosaicID == id }) else { return }
        let engine = engine, root = appSupportRoot
        do {
            try await inTurn { try engine.mosaicDelete(appSupportRoot: root, mosaicID: id) }
            all.removeAll { $0.mosaicID == id }
            deleted = head
            sayingDeleted = true
            await close()
        } catch { self.error = "The Mosaic could not be deleted: \(Self.why(error))" }
    }

    func undoDelete() async {
        guard let head = deleted else { return }
        let engine = engine, root = appSupportRoot
        do {
            try await inTurn { try engine.mosaicRestore(appSupportRoot: root, mosaicID: head.mosaicID) }
            deleted = nil
            sayingDeleted = false
            try await readList()
        } catch { self.error = "The Mosaic could not be brought back: \(Self.why(error))" }
    }

    /// Q6: its name, or "Untitled, 21 Dec".
    static func name(_ name: String, _ createdAt: String) -> String {
        if !name.isEmpty { return name }
        let day = (try? Date(createdAt, strategy: .iso8601)).map { $0.formatted(.dateTime.day().month(.abbreviated)) }
        return day.map { "Untitled, \($0)" } ?? "Untitled"
    }
    static func name(_ h: MosaicHead) -> String { name(h.name, h.createdAt) }
    var openName: String {
        guard let m = mosaic else { return "" }
        return Self.name(m.name, all.first { $0.mosaicID == m.mosaicID }?.createdAt ?? "")
    }

    // MARK: — Adding (Q7)

    /// Adds `tile` to a Mosaic (nil: a new one), in clear space beside the others.
    func add(_ tile: MosaicTile, to id: String?) async -> MosaicHead? {
        var target = id
        if target == nil { target = await create()?.mosaicID }
        guard let target else { return nil }
        let engine = engine, root = appSupportRoot
        do {
            let m = try await inTurn { try engine.mosaicGet(appSupportRoot: root, mosaicID: target) }
            var t = tile
            let frames = m.tiles.map { CGRect(origin: CGPoint(x: $0.x, y: $0.y), size: size(Self.card($0), $0.kind)) }
            let box = frames.reduce(CGRect.null) { $0.union($1) }
            let at = Self.clearSpot(size(Self.card(tile), tile.kind), among: frames, from: box.isNull ? .zero : box.origin)
            (t.x, t.y) = (Int(at.x), Int(at.y))
            let placed = t
            let now = try await inTurn { try engine.mosaicApply(appSupportRoot: root, mosaicID: target, [.add([placed])]) }.mosaic
            if waiting == 0, mosaic?.mosaicID == target { show(now) }   // SP-302 finding 1: left open behind the Spyglass
            try await readList()
            notice = all.first { $0.mosaicID == target }
            return notice
        } catch {
            self.error = "It could not be added: \(Self.why(error))"
            return nil
        }
    }

    /// A passage read from a work's history as it stood — for what keeps no text of its own (a discovery, SP-294 Q4).
    func passage(from p: TrunkEntry.Provenance) async -> MosaicTile? {
        guard let w = await keep.holding(p) else {
            error = "Its work is not in the Keep or the Trunk, so it cannot be read."
            return nil
        }
        let engine = engine
        do {
            let text = try await Task.detached {
                let at = try KeepModel.withProjectPath(of: w) { try engine.trunkWorkAt(projectRootPath: $0, eventID: p.eventID) }
                guard let s = at.scenes.first(where: { $0.sceneID == p.sceneID }), p.offsetUtf8 + p.length <= s.lengthUtf8 else { return "" }
                return String(decoding: Array(at.text.utf8)[(s.startUtf8 + p.offsetUtf8)..<(s.startUtf8 + p.offsetUtf8 + p.length)], as: UTF8.self)
            }.value
            if text.isEmpty { error = "The passage is not in the work's history." }
            return text.isEmpty ? nil : .passage(text, p)
        } catch {
            self.error = "It could not be read: \(Self.why(error))"
            return nil
        }
    }

    /// What Add to Mosaic adds for one of the Trunk's objects.
    func tile(for o: TrunkObject, entry: TrunkEntry?) async -> MosaicTile? {
        guard let entry else { return keep.work(o.id).map { .work($0.projectID, title: o.title, version: $0.version) } }
        if let text = entry.text { return .passage(text, entry.provenance) }
        return await passage(from: entry.provenance)
    }

    /// The first clear place for `size` at or after `from`, reading left to right in a row's width, then down.
    nonisolated static func clearSpot(_ size: CGSize, among frames: [CGRect], from: CGPoint, gap: Double = 32) -> CGPoint {
        var y = from.y
        while true {
            var x = from.x
            while x == from.x || x + size.width <= from.x + TrunkModel.rowWidth {
                let r = CGRect(origin: CGPoint(x: x, y: y), size: size).insetBy(dx: -gap + 1, dy: -gap + 1)
                guard let hit = frames.first(where: { $0.intersects(r) }) else { return CGPoint(x: x, y: y) }
                x = hit.maxX + gap
            }
            y += 40
        }
    }

    // MARK: — Following (SP-301 Q1–Q6)

    /// Where each following passage stands in its work, and the place it was asked about. Never recorded (Q4).
    private(set) var standings: [String: Standing] = [:]
    struct Standing { let from: TrunkEntry.Provenance; let now: TrunkFollowed }
    /// The look under way (tests wait for it).
    private(set) var checking: Task<Void, Never>?

    private var followed: [String: TrunkEntry.Provenance] {
        Dictionary(uniqueKeysWithValues: (mosaic?.tiles ?? []).filter { $0.follow == true }.compactMap { t in t.provenance.map { (t.id, $0) } })
    }

    func standing(_ t: MosaicTile) -> TrunkFollowed? {
        guard t.follow == true, let s = standings[t.id], s.from == t.provenance else { return nil }
        return s.now
    }

    /// A newer wording she has not chosen to keep hers over (Q6).
    func newer(_ t: MosaicTile) -> TrunkFollowed? {
        guard let s = standing(t), s.state == .newer, s.provenance?.eventID != t.seen else { return nil }
        return s
    }

    /// Q4, Q5: what a following tile says of itself; nil when it does not follow.
    func mark(_ t: MosaicTile) -> String? {
        guard t.follow == true else { return nil }
        let s = standing(t)
        let says = switch s?.state {
        case .newer: newer(t) != nil ? "Newer revision" : "Following"
        case .gone: "No longer in the work"
        case .unresolved: "Could not be traced"
        case .away: "Work not available"
        case .same, nil: "Following"
        }
        return s?.otherBranch == true ? says + " · another branch" : says
    }

    /// Q4: asks each work once, off the main thread, where its followed passages stand.
    func checkFollowed() {
        checking?.cancel()
        let asked = followed
        guard !asked.isEmpty else { standings = [:]; return }
        let engine = engine, keep = keep
        checking = Task { [weak self] in
            for (projectID, group) in Dictionary(grouping: asked, by: \.value.projectID) {
                let work = keep.work(projectID)   // SP-314 Q12: the Keep's version, else the last set aside
                let found: [TrunkFollowed] = await Task.detached {
                    let away = group.map { _ in TrunkFollowed(state: .away) }
                    guard let work else { return away }
                    return (try? KeepModel.withProjectPath(of: work) { try engine.trunkFollow(projectRootPath: $0, group.map(\.value)) }) ?? away
                }.value
                guard let self, !Task.isCancelled else { return }
                for (g, f) in zip(group, found) { self.standings[g.key] = Standing(from: g.value, now: f) }
            }
        }
    }

    /// The passages among `ids` that follow their work (`on`), or do not.
    func passages(_ ids: Set<String>, following on: Bool) -> [String] {
        (mosaic?.tiles ?? []).filter { ids.contains($0.id) && $0.kind == .passage && ($0.follow == true) == on }.map(\.id)
    }

    /// Every passage among `ids`, as one change ([I-0447]).
    func follow(_ ids: Set<String>, _ on: Bool) async {
        let all = passages(ids, following: !on)
        guard !all.isEmpty else { return }
        await change("That could not be changed") { e, r, m in try e.mosaicApply(appSupportRoot: r, mosaicID: m, all.map { .follow($0, on) }) }
    }

    /// Q6: the tile takes the newer words; its History keeps the old ones.
    func adopt(_ id: String, _ f: TrunkFollowed) async {
        guard let text = f.text, let from = f.provenance else { return }
        await change("The newer words could not be adopted") { e, r, m in try e.mosaicApply(appSupportRoot: r, mosaicID: m, [.adopt(id, text, from)]) }
    }

    /// Q6: Keep Mine — this revision is not signalled again; a later one is.
    func keepMine(_ id: String, over f: TrunkFollowed) async {
        guard let event = f.provenance?.eventID else { return }
        await change("That could not be changed") { e, r, m in try e.mosaicApply(appSupportRoot: r, mosaicID: m, [.follow(id, true, seen: event)]) }
    }

    // MARK: — World objects (SP-301 Q7, Q8): references; their names and pictures are read, never kept

    /// objectID → the object as its World has it now. Missing once `objectsRead`: not available.
    private(set) var objects: [String: ObjectEntry] = [:]
    private(set) var objectsRead: Set<String> = []   // the works they were read through
    private(set) var readingObjects: Task<Void, Never>?

    func refreshObjects() {
        readingObjects?.cancel()
        let tiles = (mosaic?.tiles ?? []).filter { $0.kind == .object }
        guard !tiles.isEmpty else { return }
        let engine = engine, keep = keep
        readingObjects = Task { [weak self] in
            for (projectID, group) in Dictionary(grouping: tiles, by: { $0.projectID ?? "" }) {
                let wanted = Set(group.compactMap(\.objectID)), worlds = Set(group.compactMap(\.worldID))
                let work = keep.work(projectID)
                let found: [ObjectEntry] = await Task.detached {
                    guard let work else { return [] }
                    WorldBookmarkStore.activateAll(worldIDs: Array(worlds))
                    return ((try? KeepModel.withProjectPath(of: work) { try engine.listObjects(projectRootPath: $0) })?.objects ?? [])
                        .filter { wanted.contains($0.objectID) }
                }.value
                guard let self, !Task.isCancelled else { return }
                for id in wanted { self.objects[id] = nil }
                for o in found { self.objects[o.objectID] = o }
                self.objectsRead.insert(projectID)
            }
        }
    }

    /// SP-314 Q11: which version a Folio is, where its work has several.
    func folder(of t: MosaicTile) -> String? { t.kind == .work ? keep.work(t.version ?? t.projectID ?? "").flatMap(keep.folder(of:)) : nil }
    func objectName(_ t: MosaicTile) -> String { t.objectID.flatMap { objects[$0]?.displayName } ?? t.displayName ?? "Unnamed" }
    func objectAway(_ t: MosaicTile) -> Bool { objectsRead.contains(t.projectID ?? "") && objects[t.objectID ?? ""] == nil }

    struct Choice: Identifiable { let object: TrunkWorldObject; let projectID: String; var id: String { object.objectID } }

    /// Q7: every World object tied to a scene of `works` or of a work this Mosaic uses — by kind, then name.
    func objectChoices(_ works: Set<String>) async -> [Choice] {
        let used = Set((mosaic?.tiles ?? []).compactMap { $0.provenance?.projectID ?? $0.projectID })
        let engine = engine
        var seen = Set<String>(), out: [Choice] = []
        for w in keep.works where works.union(used).contains(w.projectID) {
            let found = await Task.detached { (try? KeepModel.withProjectPath(of: w) { try engine.trunkWorkProfile(projectRootPath: $0) })?.objects ?? [] }.value
            for o in found where seen.insert(o.objectID).inserted { out.append(Choice(object: o, projectID: w.projectID)) }
        }
        return out.sorted { ($0.object.kind, $0.object.displayName.localizedLowercase, $0.id) < ($1.object.kind, $1.object.displayName.localizedLowercase, $1.id) }
    }

    /// Q8: the object's written details, read now.
    func detail(of t: MosaicTile) async throws -> ObjectDetail {
        guard let w = keep.work(t.projectID ?? ""), let id = t.objectID, let kind = t.objectKind else {
            throw ScriviError(code: -1, message: "The work it is read through is not in the Keep or the Trunk.")
        }
        let engine = engine, worldID = t.worldID ?? ""
        return try await Task.detached {
            WorldBookmarkStore.activateAll(worldIDs: [worldID])
            let r = try KeepModel.withProjectPath(of: w) { try engine.openObject(projectRootPath: $0, objectKind: kind, objectID: id, worldID: worldID) }
            return try ObjectDetail(json: r.objectJson, kind: kind)
        }.value
    }

    // MARK: — The layout (Q2, Q10)

    private func size(_ card: TrunkObject, _ kind: MosaicTile.Kind) -> CGSize {
        switch kind {
        case .note: CGSize(width: 200, height: 140)
        case .object: CGSize(width: 190, height: 90)
        case .work: keep.work(card.id).map(keep.size(of:)) ?? CGSize(width: keep.cardWidth, height: keep.cardHeight)
        case .passage: card.size(folio: .zero)
        }
    }
    func size(_ t: MosaicTile) -> CGSize { size(cards[t.id] ?? Self.card(t), t.kind) }

    struct Placed: Identifiable { let tile: MosaicTile; let frame: CGRect; let number: Int?; var id: String { tile.id } }

    /// Where In Order's rows wrap: the surface's width.
    var orderWidth = TrunkModel.rowWidth

    /// Every tile where the arrangement puts it. In Order: the ordered ones in rows, the rest in rows below them.
    var placed: [Placed] {
        guard let m = mosaic else { return [] }
        let numbers = Dictionary(uniqueKeysWithValues: m.order.enumerated().map { ($1, $0 + 1) })
        if arrangement == .free {
            return m.tiles.map { Placed(tile: $0, frame: CGRect(origin: CGPoint(x: $0.x, y: $0.y), size: size($0)), number: numbers[$0.id]) }
        }
        let byID = Dictionary(uniqueKeysWithValues: m.tiles.map { ($0.id, $0) })
        func rows(_ tiles: [MosaicTile], top: Double) -> [Placed] {
            let sizes = tiles.map(size)
            return zip(tiles, zip(TrunkModel.pack(sizes, width: orderWidth, gap: 48), sizes)).map { t, f in
                Placed(tile: t, frame: CGRect(x: f.0.x, y: f.0.y + top, width: f.1.width, height: f.1.height), number: numbers[t.id])
            }
        }
        let ordered = rows(m.order.compactMap { byID[$0] }, top: 0)
        let bottom = ordered.map(\.frame.maxY).max().map { $0 + 120 } ?? 0
        return ordered + rows(m.tiles.filter { numbers[$0.id] == nil }, top: bottom)
    }

    func tile(_ id: String) -> MosaicTile? { mosaic?.tiles.first { $0.id == id } }

    // MARK: — Acts: each is one step of its History (Q3)

    func add(_ tile: MosaicTile, at p: CGPoint) async -> String? {
        var t = tile
        let spot = Self.clearSpot(size(t), among: placed.map(\.frame), from: p)
        (t.x, t.y) = (Int(spot.x), Int(spot.y))
        let ready = t
        let made = await change("It could not be added") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.add([ready])]) }.first
        if tile.kind == .object { refreshObjects() }
        return made
    }

    func remove(_ ids: Set<String>) async {
        let gone = Array(ids)
        await change("It could not be removed") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.remove(gone)]) }
    }

    /// Several tiles moved together are one act.
    func move(_ ids: Set<String>, by d: CGSize) async {
        guard var m = mosaic else { return }
        var places: [MosaicOp.Place] = []
        for i in m.tiles.indices where ids.contains(m.tiles[i].id) {
            m.tiles[i].x += Int(d.width.rounded())
            m.tiles[i].y += Int(d.height.rounded())
            places.append(.init(id: m.tiles[i].id, x: m.tiles[i].x, y: m.tiles[i].y))
        }
        guard !places.isEmpty else { return }
        mosaic = m   // at once: a dropped tile never springs back while the core writes
        let to = places
        await change("It could not be moved") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.move(to)]) }
    }

    func beginNote(_ id: String) async {
        await endNote()
        guard let t = tile(id), t.kind == .note else { return }
        draft = t.text ?? ""
        editingNote = id
    }

    func endNote() async {
        guard let id = editingNote else { return }
        let text = draft
        editingNote = nil
        await write(note: id, text)
        Self.keepDraft(nil, defaults)
    }

    nonisolated static let draftKey = "scrivi.trunk.mosaic.draft.v1"
    private static func keepDraft(_ d: [String]?, _ defaults: UserDefaults) { defaults.set(d, forKey: draftKey) }

    private func write(note tileID: String, _ text: String) async {
        guard let i = mosaic?.tiles.firstIndex(where: { $0.id == tileID }), mosaic?.tiles[i].text != text else { return }
        mosaic?.tiles[i].text = text
        await change("The note could not be saved") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.note(tileID, text)]) }
    }

    func connect(_ a: String, _ b: String) async {
        guard a != b else { return }
        await change("They could not be connected") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.link(a, b)]) }
    }

    func edit(_ link: MosaicLink, reverse: Bool) async {
        await change("The connection could not be changed") { e, r, id in
            try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.editLink(link.id, direction: link.direction, name: link.name ?? "",
                                                                         note: link.note ?? "", reverse: reverse)])
        }
    }

    /// Q10: the whole order. It never moves a tile in Free.
    func setOrder(_ ids: [String]) async {
        guard let m = mosaic, m.order != ids else { return }
        mosaic?.order = ids
        await change("The order could not be changed") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.order(ids)]) }
    }

    /// The chosen tiles join the end of the order, as they lie: top to bottom, then left to right.
    func addToOrder(_ ids: Set<String>) async {
        guard let m = mosaic else { return }
        let joining = m.tiles.filter { ids.contains($0.id) && $0.kind != .object && !m.order.contains($0.id) }.sorted { ($0.y, $0.x) < ($1.y, $1.x) }
        await setOrder(m.order + joining.map(\.id))
    }

    func shift(_ id: String, by: Int) async {
        guard var o = mosaic?.order, let i = o.firstIndex(of: id), o.indices.contains(i + by) else { return }
        o.swapAt(i, i + by)
        await setOrder(o)
    }

    /// In Order: `id` dropped at `p` — before the first ordered tile that reads after that point.
    func drop(_ id: String, at p: CGPoint) async {
        guard let m = mosaic, tile(id)?.kind != .object else { return }   // SP-301 Q9: the order is of literary text
        let ordered = placed.filter { $0.number != nil }
        if !m.order.contains(id), p.y > (ordered.map(\.frame.maxY).max() ?? 0) + 60 { return }   // still among the rest
        let rest = ordered.filter { $0.id != id }
        // a row's height is its tallest tile's
        let next = rest.first { q in
            let bottom = rest.filter { $0.frame.minY == q.frame.minY }.map(\.frame.maxY).max() ?? q.frame.maxY
            return p.y < q.frame.minY || (p.y <= bottom + 24 && p.x < q.frame.midX)
        }
        var o = rest.map(\.id)
        o.insert(id, at: next.flatMap { n in o.firstIndex(of: n.id) } ?? o.count)
        await setOrder(o)
    }

    // MARK: — Tags and To Dos (SP-302 Q14, Q15): each change one act

    func setTags(_ id: String, _ tags: [String]) async {
        guard let i = mosaic?.tiles.firstIndex(where: { $0.id == id }), mosaic?.tiles[i].tags ?? [] != tags else { return }
        mosaic?.tiles[i].tags = tags
        await change("The tags could not be changed") { e, r, m in try e.mosaicApply(appSupportRoot: r, mosaicID: m, [.annotate(id, tags: tags)]) }
    }

    func setTodo(_ id: String, _ todo: [SceneTodoItem]) async {
        guard let i = mosaic?.tiles.firstIndex(where: { $0.id == id }), mosaic?.tiles[i].todo ?? [] != todo else { return }
        mosaic?.tiles[i].todo = todo
        await change("The To Dos could not be changed") { e, r, m in try e.mosaicApply(appSupportRoot: r, mosaicID: m, [.annotate(id, todo: todo)]) }
    }

    /// Q14: the tags of the scenes a passage came from — offered, never added by themselves.
    func sourceTags(of t: MosaicTile) async -> [String] {
        guard let p = t.provenance, let w = await keep.holding(p) else { return [] }
        let engine = engine
        return await Task.detached {
            (try? KeepModel.withProjectPath(of: w) { path in
                p.sceneIDs.flatMap { (try? engine.getSceneNotes(projectRootPath: path, sceneID: $0).tags) ?? [] }
            }) ?? []
        }.value.reduce(into: []) { if !$0.contains($1) { $0.append($1) } }
    }

    // MARK: — Begin a Story (SP-302 Q1–Q8): the Mosaic is only read

    /// Q1, SP-312: a passage, a note or a work in the order.
    var canBegin: Bool { (mosaic?.order ?? []).contains { [.passage, .note, .work].contains(tile($0)?.kind) } }
    /// Q4: ordered passages whose work has newer words than the tile shows.
    var newerInOrder: Int { (mosaic?.order ?? []).compactMap(tile).filter { newer($0) != nil }.count }

    func previewBegin() async throws -> MosaicBegun {
        await endNote()
        guard let id = mosaic?.mosaicID else { throw ScriviError(code: -1, message: "No Mosaic is open.") }
        let engine = engine, root = appSupportRoot, works = await sourceWorks()
        return try await inTurn { try Self.withSources(works) { try engine.mosaicBegin(appSupportRoot: root, mosaicID: id, sources: $0, versions: $1) } }
    }

    /// The works the Mosaic draws on that the Keep knows.
    private func sourceWorks() async -> [KeepWork] {
        if !keep.loaded { await keep.load() }
        let used = Set((mosaic?.tiles ?? []).compactMap { $0.provenance?.projectID ?? $0.projectID })
        return used.sorted().flatMap(keep.versions(of:))   // SP-314: each work's versions, the Keep's first
    }

    /// Where each is now — by its version, and by its projectID for the first — its grant held for `body`; with several versions,
    /// every place. One that cannot be found is reported by the core.
    private nonisolated static func withSources<T>(_ works: [KeepWork], _ body: ([String: String], [String: [String]]) throws -> T) rethrows -> T {
        let held = works.map { ($0, KeepModel.bookmark(of: $0)) }
        defer { for (_, r) in held { if let r, r.didStartAccess { r.url.stopAccessingSecurityScopedResource() } } }
        var sources: [String: String] = [:], versions: [String: [String]] = [:]
        for (w, r) in held {
            let path = r?.url.path(percentEncoded: false) ?? w.lastPath
            if let v = w.version { sources[v] = path }
            versions[w.projectID, default: []].append(path)
        }
        for (id, paths) in versions { sources[id] = paths[0] }
        return try body(sources, versions.filter { $0.value.count > 1 })
    }

    /// After every change already made, but not in turn: it can take a minute, and the Mosaic can be changed meanwhile ([I-0450]).
    func begin(_ new: MosaicBegin) async throws -> MosaicBegun {
        guard let m = mosaic else { throw ScriviError(code: -1, message: "No Mosaic is open.") }
        let works = await sourceWorks()
        let engine = engine, root = appSupportRoot, id = m.mosaicID, before = tail
        return try await Task.detached {
            await before?.value
            WorldBookmarkStore.activateEverything()
            let made = try Self.withSources(works) { try engine.mosaicBegin(appSupportRoot: root, mosaicID: id, sources: $0, versions: $1, newProject: new) }
            // [I-0448] What came with the scenes is shown: without its card a character linked to a scene is nowhere to be seen.
            // Without the cards the work is still whole, so a failure here is not one of the work's.
            if let kinds = made.linkedKinds {
                var layout = InspectorLayoutDocument.makeDefault()
                layout.defaultStacks[InspectorStack.worldbuilding.rawValue] = ObjectCardKind.all.filter { kinds.contains($0.kind) }.map { InspectorCardEntry(type: $0.typeID) }
                if let json = try? JSONEncoder().encode(layout) {
                    _ = try? engine.putInspectorLayout(projectRootPath: new.projectRootPath, documentJson: String(decoding: json, as: UTF8.self))
                }
            }
            return made
        }.value
    }

    // MARK: — Undo and earlier states (Q4)

    func undo() async {
        guard mosaic != nil else { return await undoDelete() }
        await endNote()
        await change("It could not be undone") { e, r, id in (try e.mosaicUndo(appSupportRoot: r, mosaicID: id), []) }
    }

    func redo() async {
        await endNote()
        await change("It could not be redone") { e, r, id in (try e.mosaicRedo(appSupportRoot: r, mosaicID: id), []) }
    }

    func states() async -> [MosaicState] {
        await endNote()
        guard let id = mosaic?.mosaicID else { return [] }
        let engine = engine, root = appSupportRoot
        do { return try await inTurn { try engine.mosaicStates(appSupportRoot: root, mosaicID: id) } } catch {
            self.error = "Its earlier states could not be read: \(Self.why(error))"
            return []
        }
    }

    func go(to eventID: String) async {
        await change("That state could not be shown") { e, r, id in (try e.mosaicGoTo(appSupportRoot: r, mosaicID: id, eventID: eventID), []) }
    }

    /// What an act is called, in Undo's name and in Earlier States.
    nonisolated static func title(of act: String) -> String {
        switch act {
        case "create": "New Mosaic"
        case "add": "Add"
        case "remove": "Remove"
        case "move": "Move"
        case "note": "Edit Note"
        case "link": "Connect"
        case "editLink": "Edit Connection"
        case "order": "Change Order"
        case "rename": "Rename"
        case "follow": "Change Following"
        case "adopt": "Adopt Newer Words"
        case "annotate": "Change Tags and To Dos"
        default: "Change"
        }
    }
    var undoTitle: String? { mosaic.map { $0.undo.map(Self.title(of:)) } ?? deleted.map { _ in "Delete Mosaic" } }
    var redoTitle: String? { mosaic?.redo.map(Self.title(of:)) }

    /// Edit ▸ Undo / Redo (Q4): the responder's undo manager, answering from the Mosaic's History instead of a stack of its own.
    @ObservationIgnored private(set) lazy var undoManager: UndoManager = MosaicUndoManager(self)
}

private final class MosaicUndoManager: UndoManager {
    private weak var model: MosaicModel?
    init(_ model: MosaicModel) { self.model = model; super.init() }
    override var canUndo: Bool { model?.undoTitle != nil }
    override var canRedo: Bool { model?.redoTitle != nil }
    override var undoMenuItemTitle: String { model?.undoTitle.map { "Undo \($0)" } ?? "Undo" }
    override var redoMenuItemTitle: String { model?.redoTitle.map { "Redo \($0)" } ?? "Redo" }
    override func undo() { Task { [model] in await model?.undo() } }
    override func redo() { Task { [model] in await model?.redo() } }
}

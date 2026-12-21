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
        mosaic = m
        var next: [String: TrunkObject] = [:]
        for t in m.tiles where t.kind != .note { next[t.id] = cards[t.id] ?? Self.card(t) }   // a passage's words never change
        cards = next
        selection.formIntersection(m.tiles.map(\.id))
        if let e = editingNote, !m.tiles.contains(where: { $0.id == e }) { editingNote = nil }
        if let i = all.firstIndex(where: { $0.mosaicID == m.mosaicID }) {
            all[i] = MosaicHead(mosaicID: m.mosaicID, name: m.name, createdAt: all[i].createdAt, modifiedAt: all[i].modifiedAt, tiles: m.tiles.count)
        }
    }

    private static func card(_ t: MosaicTile) -> TrunkObject {
        if t.kind == .work { return TrunkObject(id: t.projectID ?? "", kind: .folio, title: t.title ?? "", date: "") }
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
            await close()
        } catch { self.error = "The Mosaic could not be deleted: \(Self.why(error))" }
    }

    func undoDelete() async {
        guard let head = deleted else { return }
        let engine = engine, root = appSupportRoot
        do {
            try await inTurn { try engine.mosaicRestore(appSupportRoot: root, mosaicID: head.mosaicID) }
            deleted = nil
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
            _ = try await inTurn { try engine.mosaicApply(appSupportRoot: root, mosaicID: target, [.add([placed])]) }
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
        guard let w = keep.works.first(where: { $0.projectID == p.projectID }) else {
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
        guard let entry else { return .work(o.id, title: o.title) }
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

    // MARK: — The layout (Q2, Q10)

    private func size(_ card: TrunkObject, _ kind: MosaicTile.Kind) -> CGSize {
        switch kind {
        case .note: CGSize(width: 200, height: 140)
        case .work: keep.works.first { $0.projectID == card.id }.map(keep.size(of:)) ?? CGSize(width: keep.cardWidth, height: keep.cardHeight)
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
        return await change("It could not be added") { e, r, id in try e.mosaicApply(appSupportRoot: r, mosaicID: id, [.add([ready])]) }.first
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
        let joining = m.tiles.filter { ids.contains($0.id) && !m.order.contains($0.id) }.sorted { ($0.y, $0.x) < ($1.y, $1.x) }
        await setOrder(m.order + joining.map(\.id))
    }

    func shift(_ id: String, by: Int) async {
        guard var o = mosaic?.order, let i = o.firstIndex(of: id), o.indices.contains(i + by) else { return }
        o.swapAt(i, i + by)
        await setOrder(o)
    }

    /// In Order: `id` dropped at `p` — before the first ordered tile that reads after that point.
    func drop(_ id: String, at p: CGPoint) async {
        guard let m = mosaic else { return }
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

import Foundation
import SwiftUI

// EP-065 S3 (SP-296): the Trunk's Scriptorium — what rests there (works set aside, entries) and the search across everything.
// Rulings: docs/Sprints/Closed/Sprint-SP-296.md (Q1–Q11). The Trunk World and every search live in the core; this model asks.

/// One object on the Scriptorium (Q3, Q4): a set-aside work's Folio, an entry (a Fragment up to ~150 words, else a Gathering),
/// or — while a query is active — one work's matches.
struct TrunkObject: Identifiable, Equatable {
    enum Kind: Equatable { case folio, fragment, gathering, found }
    let id: String          // a work's key (folio, found; SP-314: KeepWork.id) or an entryID
    let kind: Kind
    let title: String
    let date: String        // its admission (set aside, created), ISO 8601
    var occurrences = 0     // found: the work's matching passages; an entry that matches: 1
    var text = ""           // fragment, gathering: the entry's text
    var place = ""          // fragment, gathering: where in its work (SP-298 finding 1); empty for an older entry
    var mode = ""           // fragment, gathering: setAside | copy | retained
    var unread = false      // retained: its words could not be read from its work [I-0442]

    /// SP-298 finding 1: "Chapter · Scene", and how many more scenes it crosses.
    static func place(_ p: TrunkEntry.Provenance) -> String {
        var s = [p.chapterTitle, p.sceneTitle].compactMap { $0 }.filter { !$0.isEmpty }.joined(separator: " · ")
        let more = (p.scenes?.count { $0.length > 0 } ?? 1) - 1   // [I-0429]: not the untouched scene beside a cut
        if !s.isEmpty, more > 0 { s += more == 1 ? " and 1 more scene" : " and \(more) more scenes" }
        return s
    }

    /// Its text's first line, without a heading's marks — what tells two passages from one place apart.
    var opening: String {
        let line = text.split(whereSeparator: \.isNewline).lazy.map { $0.trimmingCharacters(in: .whitespaces) }
            .first { !$0.isEmpty && !$0.hasPrefix("#") } ?? ""
        return line
    }

    /// Logical size: a Folio at its Keep size, a Fragment small, a Gathering taller; found grows a little with its matches.
    func size(folio: CGSize) -> CGSize {
        switch kind {
        case .folio: folio
        case .fragment: CGSize(width: 200, height: 130)
        case .gathering: CGSize(width: 220, height: 260)
        case .found: CGSize(width: folio.width * (1 + min(Double(occurrences), 40) / 80), height: folio.height * (1 + min(Double(occurrences), 40) / 80))
        }
    }

    /// Q3: a Fragment up to about 150 words, a Gathering above.
    nonisolated static func entryKind(_ text: String) -> Kind {
        text.split(whereSeparator: \.isWhitespace).count <= 150 ? .fragment : .gathering
    }
}

/// One work's search: its results, or why it could not be searched.
struct TrunkWorkFinds: Identifiable, Equatable {
    let work: KeepWork   // SP-314: this version of it
    let title: String
    var total = 0
    var results: [TrunkResult] = []
    var unavailable: String?
    var id: String { work.id }
    var projectID: String { work.projectID }
}

@Observable @MainActor final class TrunkModel {

    private let engine: ScriviEngine
    private let appSupportRoot: String
    private let defaults: UserDefaults
    /// The Keep: its works are what the Trunk searches, and its Folios are what a set-aside work shows.
    unowned let keep: KeepModel

    private(set) var entries: [TrunkEntry] = [] { didSet { arrange() } }
    /// [I-0442]: a retained entry's words, read from its work (entryID →); empty: they could not be.
    private var words: [String: String] = [:] { didSet { arrange() } }
    /// The Trunk's Ground and each Mosaic's (SP-303 Q11, Q13).
    let grounds: TrunkGrounds
    /// What rests in the Trunk; nil until it has been read.
    var held: [String]? { loaded ? keep.setAsideWorks.map(\.id) + entries.map(\.entryID) : nil }
    private var loaded = false
    var error: String?
    /// SP-299 Q3: the Palimpsest open full screen on iPad and iPhone (the Mac opens a window).
    var palimpsest: PalimpsestSession?
    /// SP-300: the writer's Mosaics, and the one open in the Scriptorium's place.
    let mosaics: MosaicModel

    // MARK: — The query (Q1, Q6: it comes back when you return)

    nonisolated static let queryKey = "scrivi.trunk.query.v1"
    nonisolated static let cameraKey = "scrivi.trunk.camera.v1"
    var query: String { didSet { defaults.set(query, forKey: Self.queryKey) } }
    var matchCase = false
    private(set) var finds: [TrunkWorkFinds] = []
    private(set) var entryFinds: [String: Int] = [:]   // entryID → 1 for an entry whose text matches
    private(set) var queryError: TrunkQueryError?
    /// The work being searched now (Q10: one at a time); nil when idle.
    private(set) var searching: String?
    private(set) var searchTask: Task<Void, Never>?
    /// The query whose results are shown (the field may already hold a newer one).
    private(set) var shownQuery = ""

    var selectedID: String?

    // MARK: — Discovery (SP-297; rulings docs/Sprints/Closed/Sprint-SP-297.md). Presentation only: nothing here is written or
    // undoable (Q10); each persists on this device and comes back on return.

    enum Organization: String, CaseIterable, Identifiable {
        case discovery, chronological, origin
        var id: String { rawValue }
        var name: String { switch self { case .discovery: "Discovery"; case .chronological: "Chronological"; case .origin: "Literary Origin" } }
    }
    nonisolated static let organizationKey = "scrivi.trunk.organization.v1"
    nonisolated static let seedKey = "scrivi.trunk.seed.v1"
    nonisolated static let criteriaKey = "scrivi.trunk.criteria.v1"
    nonisolated static let relatedKey = "scrivi.trunk.related.v1"
    nonisolated static let relationalKey = "scrivi.trunk.weight.relational.v1"
    nonisolated static let lexicalKey = "scrivi.trunk.weight.lexical.v1"
    nonisolated static let chanceKey = "scrivi.trunk.weight.chance.v1"

    /// Q5: the resting surface's order; a query supersedes it while active.
    var organization: Organization { didSet { defaults.set(organization.rawValue, forKey: Self.organizationKey) } }
    /// Q3: chance's seed; Recompose… draws a new one.
    private(set) var seed: String { didSet { defaults.set(seed, forKey: Self.seedKey); arrange() } }
    /// Q6: World objects chosen as criteria — alone they narrow the surface, with a query they narrow the search to their scenes.
    var criteria: [TrunkWorldObject] {
        didSet {
            defaults.set(try? JSONEncoder().encode(criteria), forKey: Self.criteriaKey)
            arrange()
            if isQuerying { search() }
        }
    }
    /// Q7: Discover Related Material… — the object whose associations the surface shows.
    var relatedTo: String? { didSet { defaults.set(relatedTo, forKey: Self.relatedKey); arrange() } }
    /// Q9: Settings ▸ Trunk's three weights (0–100).
    var weights: TrunkDiscoverInput.Weights {
        TrunkDiscoverInput.Weights(relational: defaults.object(forKey: Self.relationalKey) as? Double ?? 50,
                                   lexical: defaults.object(forKey: Self.lexicalKey) as? Double ?? 30,
                                   chance: defaults.object(forKey: Self.chanceKey) as? Double ?? 20)
    }
    /// Q8: each work's profile this launch (its key →); the core keeps them while a work is unchanged.
    private(set) var profiles: [String: TrunkWorkProfile] = [:]
    /// Works whose profile could not be read: placed by words and chance only, and named.
    private(set) var unprofiled: [String] = []
    /// trunk_discover's answer for the resting surface; nil until it comes (the surface shows the chronological order).
    private(set) var arranged: [String]?
    private(set) var arrangeTask: Task<Void, Never>?

    // MARK: — The camera (Q6)

    struct Camera: Codable, Equatable {
        var zoom = 1.0, x = 0.0, y = 0.0   // x, y: the logical point at the view's centre
        mutating func zoomBy(_ k: Double) { zoom = min(max(zoom * k, zoomRange.lowerBound), zoomRange.upperBound) }
    }
    var camera: Camera { didSet { defaults.set(try? JSONEncoder().encode(camera), forKey: Self.cameraKey) } }
    nonisolated static let zoomRange = 0.1...4.0
    /// Q5: the camera before a query, restored when it is cleared.
    private var restingCamera: Camera?

    init(engine: ScriviEngine, appSupportRoot: String, keep: KeepModel, defaults: UserDefaults = .standard) {
        self.engine = engine
        self.appSupportRoot = appSupportRoot
        self.keep = keep
        self.defaults = defaults
        grounds = TrunkGrounds(engine: engine)
        mosaics = MosaicModel(engine: engine, appSupportRoot: appSupportRoot, keep: keep, defaults: defaults)
        query = defaults.string(forKey: Self.queryKey) ?? ""
        organization = defaults.string(forKey: Self.organizationKey).flatMap(Organization.init) ?? .discovery
        seed = defaults.string(forKey: Self.seedKey) ?? UUID().uuidString
        criteria = defaults.data(forKey: Self.criteriaKey).flatMap { try? JSONDecoder().decode([TrunkWorldObject].self, from: $0) } ?? []
        relatedTo = defaults.string(forKey: Self.relatedKey)
        camera = defaults.data(forKey: Self.cameraKey).flatMap { try? JSONDecoder().decode(Camera.self, from: $0) } ?? Camera()
    }

    /// Reads the entries, then runs the query the writer left.
    func load() async {
        let engine = engine, root = appSupportRoot
        await mosaics.load()   // first: a Mosaic left open comes back at once
        do {
            entries = try await Task.detached { try engine.trunkList(appSupportRoot: root) }.value
        } catch {
            self.error = "The Trunk could not be read: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
        loaded = true
        if !query.trimmingCharacters(in: .whitespaces).isEmpty && shownQuery != query { search() }
        await readWords()
        await loadProfiles()
    }

    // MARK: — A retained passage's words [I-0442]

    /// They are its work's: read from the history there, never kept here (SP-294 Q4). One that could not be read is tried again.
    private func readWords() async {
        let engine = engine
        for e in entries where e.mode == "retained" && words[e.entryID, default: ""].isEmpty {
            let p = e.provenance, work = await keep.holding(p)
            words[e.entryID] = await Task.detached {
                guard let work, let texts = try? KeepModel.withProjectPath(of: work, {
                    try engine.historyTextAt(projectRootPath: $0, eventID: p.eventID, sceneID: p.sceneID)
                }) else { return "" }
                return Self.around(texts[p.sceneID] ?? "", offsetUtf8: p.offsetUtf8, length: p.length)
            }.value
        }
    }

    /// The passage with a little of what stands around it, on its own line of the text (as Linux's `around`).
    nonisolated static func around(_ text: String, offsetUtf8: Int, length: Int, margin: Int = 80) -> String {
        let bytes = Array(text.utf8)
        guard offsetUtf8 >= 0, length > 0, offsetUtf8 + length <= bytes.count else { return "" }
        func string(_ r: Range<Int>) -> String { String(decoding: bytes[r], as: UTF8.self) }
        var before = String(string(0..<offsetUtf8).reversed().prefix { !$0.isNewline }.reversed())
        var after = String(string(offsetUtf8 + length..<bytes.count).prefix { !$0.isNewline })
        if before.count > margin { before = "…" + before.suffix(margin).drop { $0 != " " }.dropFirst() }
        if after.count > margin {
            let cut = after.prefix(margin)
            after = cut[..<(cut.lastIndex(of: " ") ?? cut.endIndex)] + "…"
        }
        return before + string(offsetUtf8..<offsetUtf8 + length) + after
    }

    // MARK: — Discovery (SP-297)

    /// Q8: the profiles of the works the surface needs — set-aside works and the works entries came from — one at a time off
    /// the main thread. Asked every time: the core answers an unchanged work from memory.
    func loadProfiles() async {
        let needed = Set(entries.map(\.provenance.projectID))
        var missing: [String] = []
        for w in keep.works where w.setAsideAt != nil || needed.contains(w.projectID) {
            if let p = await profile(of: w) { profiles[w.id] = p } else { missing.append(name(of: w)) }
        }
        unprofiled = missing
        arrange()
    }

    private func profile(of w: KeepWork) async -> TrunkWorkProfile? {
        let engine = engine
        return await Task.detached { try? KeepModel.withProjectPath(of: w) { try engine.trunkWorkProfile(projectRootPath: $0) } }.value
    }

    /// Q7: the object Discover Related Material… was asked for, while it still rests in the Trunk.
    var related: TrunkObject? { relatedTo.flatMap { r in chronological.first { $0.id == r } } }

    /// Q3: Recompose… — a new seed, so chance deals the surface again. Discovery only.
    func recompose() { seed = UUID().uuidString }

    /// An entry's World objects: its source scene's, from its work's profile (Q1).
    func worldObjects(of id: String) -> [TrunkWorldObject] {
        if let p = profiles[id] { return p.objects }
        guard let e = entry(id) else { return [] }
        let scenes = Set(e.provenance.sceneIDs)   // SP-298 Q9: every scene it came from
        var seen = Set<String>()   // SP-314: whichever version ties them
        return keep.versions(of: e.provenance.projectID).flatMap { profiles[$0.id]?.objects ?? [] }
            .filter { !scenes.isDisjoint(with: $0.scenes) && seen.insert($0.objectID).inserted }
    }

    /// Q6: the World objects the surface's objects reference, for the criteria's list — by kind, then name.
    var criteriaChoices: [TrunkWorldObject] {
        var seen = Set<String>(), out: [TrunkWorldObject] = []
        for o in chronological.flatMap({ worldObjects(of: $0.id) }) where seen.insert(o.objectID).inserted { out.append(o) }
        return out.sorted { ($0.kind, $0.displayName.localizedLowercase, $0.objectID) < ($1.kind, $1.displayName.localizedLowercase, $1.objectID) }
    }

    /// Asks the core for the resting surface's order (Q1–Q4, Q6, Q7), from the chronological order (all weights 0 keeps it, Q9).
    func arrange() {
        arrangeTask?.cancel()
        let input = TrunkDiscoverInput(
            objects: chronological.map { o in
                TrunkDiscoverInput.Object(id: o.id, objects: worldObjects(of: o.id).map(\.objectID),
                                          words: profiles[o.id]?.words, text: o.kind == .folio ? nil : o.text)
            },
            weights: weights, seed: seed, criteria: criteria.isEmpty ? nil : criteria.map(\.objectID),
            related: related?.id)
        let engine = engine
        arrangeTask = Task { [weak self] in
            let order = await Task.detached { try? engine.trunkDiscover(input) }.value
            guard let self, !Task.isCancelled else { return }
            self.arranged = order
        }
    }

    // MARK: — The arrangement (Q3, Q5)

    /// What the surface shows: at rest, everything in the Trunk, newest admission first; with a query, what matches, most
    /// occurrences first.
    var objects: [TrunkObject] {
        if !isQuerying { return resting }
        var found = finds.filter { $0.total > 0 }.map {
            TrunkObject(id: $0.id, kind: .found, title: $0.title, date: "", occurrences: $0.total)
        }
        found += resting.filter { $0.kind != .folio && entryFinds[$0.id] != nil }.map { var o = $0; o.occurrences = 1; return o }
        return found.sorted { $0.occurrences != $1.occurrences ? $0.occurrences > $1.occurrences : $0.id < $1.id }
    }

    var isQuerying: Bool { !shownQuery.isEmpty }

    /// The resting surface (Q5): the related view (Q7) in its own order; else narrowed by criteria (Q6) and ordered by the
    /// organization — Discovery's order from the core, Chronological by admission, Literary Origin by the work it came from.
    private var resting: [TrunkObject] {
        let all = chronological
        if related != nil || organization == .discovery {
            guard let arranged else { return criteria.isEmpty && related == nil ? all : [] }   // until the core answers
            let byID = Dictionary(uniqueKeysWithValues: all.map { ($0.id, $0) })
            return arranged.compactMap { byID[$0] }
        }
        let kept = criteria.isEmpty ? all : arranged.map { a in let ids = Set(a); return all.filter { ids.contains($0.id) } } ?? []
        guard organization == .origin else { return kept }
        // Literary Origin: one group per work — its Folio first, then its entries oldest first; groups by title.
        func origin(_ o: TrunkObject) -> String { (o.kind == .folio ? keep.work(o.id)?.projectID : entry(o.id)?.provenance.projectID) ?? "" }
        let groups = Dictionary(grouping: kept, by: origin)
        return groups.keys.sorted { (title(of: $0).localizedLowercase, $0) < (title(of: $1).localizedLowercase, $1) }.flatMap { k in
            groups[k, default: []].sorted { a, b in
                a.kind == .folio ? b.kind != .folio || (a.date, a.id) < (b.date, b.id) : b.kind == .folio ? false : (a.date, a.id) < (b.date, b.id)
            }
        }
    }

    /// Everything resting in the Trunk, newest admission first (S3's order, and Chronological).
    private var chronological: [TrunkObject] {
        let works = keep.setAsideWorks.map { w in
            TrunkObject(id: w.id, kind: .folio, title: title(of: w.id), date: w.setAsideAt ?? "")
        }
        let held = entries.map { e in
            let text = e.text ?? words[e.entryID] ?? ""
            return TrunkObject(id: e.entryID, kind: TrunkObject.entryKind(text), title: e.provenance.workTitle ?? "",
                               date: e.createdAt, text: text, place: TrunkObject.place(e.provenance), mode: e.mode,
                               unread: e.text == nil && words[e.entryID] == "")
        }
        return (works + held).sorted { $0.date != $1.date ? $0.date > $1.date : $0.id < $1.id }
    }

    func title(of key: String) -> String {
        if let w = keep.work(key), case .ready(let s) = keep.cards[w.id] { return s.title }
        return "Untitled"
    }
    /// SP-314 Q11: its title, and its folder where the work has other versions.
    func name(of w: KeepWork) -> String { KeepModel.called(title(of: w.id), keep.folder(of: w), " — ") }

    func entry(_ id: String) -> TrunkEntry? { entries.first { $0.entryID == id } }

    /// Q5: rows packed left to right at the surface's width, each object at its actual size. Top-left corners.
    nonisolated static func pack(_ sizes: [CGSize], width: Double, gap: Double = 32) -> [CGPoint] {
        var out: [CGPoint] = [], x = 0.0, y = 0.0, rowHeight = 0.0
        for s in sizes {
            if x > 0, x + s.width > width { x = 0; y += rowHeight + gap; rowHeight = 0 }
            out.append(CGPoint(x: x, y: y))
            x += s.width + gap
            rowHeight = max(rowHeight, s.height)
        }
        return out
    }
    nonisolated static let rowWidth = 1600.0

    struct Placed: Identifiable { let object: TrunkObject; let frame: CGRect; var id: String { object.id } }

    var placed: [Placed] {
        let folio = CGSize(width: keep.cardWidth, height: keep.cardHeight)
        let objs = objects
        let sizes = objs.map { o -> CGSize in
            if o.kind == .folio, let w = keep.work(o.id) { return keep.size(of: w) }
            return o.size(folio: folio)
        }
        let at = Self.pack(sizes, width: Self.rowWidth)
        return zip(objs, zip(at, sizes)).map { Placed(object: $0, frame: CGRect(origin: $1.0, size: $1.1)) }
    }

    // MARK: — Search (Q1, Q2, Q10)

    /// Searches every work the Keep knows, ONE AT A TIME off the main thread, each work's results shown as they arrive. A newer
    /// query cancels the rest. Works in the Trunk show every match; the others only text they no longer hold (Q2).
    func search() {
        searchTask?.cancel()
        let q = query.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !q.isEmpty else { clearQuery(); return }
        if !isQuerying { restingCamera = camera }
        shownQuery = q
        finds = []
        entryFinds = [:]
        queryError = nil
        let engine = engine, root = appSupportRoot, mc = matchCase
        let works = keep.works
        let chosen = criteria.map(\.objectID)
        searchTask = Task { [weak self] in
            guard let self else { return }
            // Q6: with criteria, each work searches only its scenes tied to every chosen object; a work with none is passed by.
            var scenesOf: [String: [String]] = [:]
            if !chosen.isEmpty {
                for w in works {
                    guard !Task.isCancelled else { return }
                    self.searching = self.name(of: w)
                    guard let objects = await self.profile(of: w)?.objects else {   // never searched unnarrowed: named instead
                        self.finds.append(TrunkWorkFinds(work: w, title: self.title(of: w.id),
                                                         unavailable: "its World objects could not be read"))
                        scenesOf[w.id] = []
                        continue
                    }
                    let sets = chosen.map { c in Set(objects.first { $0.objectID == c }?.scenes ?? []) }
                    scenesOf[w.id] = Array(sets.dropFirst().reduce(sets.first ?? []) { $0.intersection($1) }).sorted()
                }
            }
            let entryScenes = chosen.isEmpty ? nil : scenesOf.values.flatMap { $0 }
            let entryHits = await Task.detached {
                try? engine.trunkSearchEntries(appSupportRoot: root, TrunkQuery(query: q, matchCase: mc, scenes: entryScenes, limit: 500))
            }.value
            guard !Task.isCancelled else { return }
            if let e = entryHits?.error { self.queryError = e; self.searching = nil; return }
            for m in entryHits?.results ?? [] { self.entryFinds[m.entry.entryID] = 1 }
            for w in works {
                guard !Task.isCancelled else { return }
                let title = self.title(of: w.id)
                if let scenes = scenesOf[w.id], scenes.isEmpty { continue }   // Q6: no scene tied to the criteria
                self.searching = self.name(of: w)
                let request = TrunkQuery(query: q, matchCase: mc, goneOnly: w.setAsideAt == nil, scenes: scenesOf[w.id],
                                         limit: 500)
                let r = await Task.detached { () -> Result<TrunkWorkSearch, Error> in
                    Result { try KeepModel.withProjectPath(of: w) { try engine.trunkSearchWork(projectRootPath: $0, request) } }
                }.value
                guard !Task.isCancelled else { return }
                switch r {
                case .success(let s):
                    if let e = s.error { self.queryError = e; self.searching = nil; return }
                    self.finds.append(TrunkWorkFinds(work: w, title: title, total: s.total, results: s.results))
                case .failure(let e):
                    self.finds.append(TrunkWorkFinds(work: w, title: title,
                                                     unavailable: (e as? ScriviError)?.message ?? e.localizedDescription))
                }
            }
            self.searching = nil
        }
    }

    /// Stops the search; what it has found stays.
    func cancelSearch() {
        searchTask?.cancel()
        searching = nil
    }

    /// Q5: clearing restores the arrangement and the camera.
    func clear() {
        clearQuery()
        if !criteria.isEmpty { criteria = [] }   // SP-297 Q6: Clear removes them with the query
        if relatedTo != nil { relatedTo = nil }
    }

    private func clearQuery() {
        searchTask?.cancel()
        searching = nil
        query = ""
        shownQuery = ""
        finds = []
        entryFinds = [:]
        queryError = nil
        if let c = restingCamera { camera = c; restingCamera = nil }
    }

    /// Works the search could not reach (listed, never silently left out — Epic Q4).
    var unavailable: [TrunkWorkFinds] { finds.filter { $0.unavailable != nil } }

    func finds(of id: String) -> TrunkWorkFinds? { finds.first { $0.id == id } }

    // MARK: — The camera's commands (Q6)

    /// The surface shown (the Scriptorium, or the open Mosaic) keeps its own here, for the destination menu.
    @ObservationIgnored var cameraCommands: TrunkCameraCommands?
    /// A tile's own menu, as the open Mosaic draws it: the destination menu shows the chosen tile's.
    @ObservationIgnored var tileMenu: ((MosaicTile) -> AnyView)?
    /// The destination menu's Search Everything… and World Criteria…: the search field answers them.
    var focusingSearch = false
    var pickingCriteria = false
    /// What Clear Search would clear.
    var canClear: Bool { !query.isEmpty || isQuerying || !criteria.isEmpty || relatedTo != nil }

    /// Fit All: every object in view.
    func fitAll(in view: CGSize) {
        let frames = placed.map(\.frame)
        guard let first = frames.first, view.width > 0, view.height > 0 else { camera = Camera(); return }
        let box = frames.dropFirst().reduce(first) { $0.union($1) }.insetBy(dx: -40, dy: -40)
        let z = min(view.width / box.width, view.height / box.height)
        camera = Camera(zoom: min(max(z, Self.zoomRange.lowerBound), Self.zoomRange.upperBound), x: box.midX, y: box.midY)
    }

    /// Focus Selection: the chosen object centred, large enough to read.
    func focusSelection(in view: CGSize) {
        guard let id = selectedID, let f = placed.first(where: { $0.id == id })?.frame, view.width > 0 else { return }
        let z = min(view.width * 0.6 / f.width, view.height * 0.6 / f.height)
        camera = Camera(zoom: min(max(z, Self.zoomRange.lowerBound), Self.zoomRange.upperBound), x: f.midX, y: f.midY)
    }

    /// Actual Size: 100 %, about the same centre.
    func actualSize() { camera.zoom = 1 }

    nonisolated static let zoomStep = 1.1   // as Linux's

    // MARK: — Admission (Q8, Q9)

    /// Q9: Resume Production — back to the Keep's surface; SP-314 Q10: asked first while another version is there.
    func resume(_ id: String) {
        guard let w = keep.work(id) else { return }
        if keep.versions(of: w.projectID).first?.setAsideAt == nil { keep.resuming = w; return }
        keep.resume(id)
        if selectedID == id { selectedID = nil }
    }

    /// Q8: a passage sent to the Trunk (set aside or copied). Returns the entry, so Set Aside can remove it if its cut fails.
    func admit(_ a: TrunkAdmission) async throws -> TrunkEntry {
        let engine = engine, root = appSupportRoot
        let e = try await Task.detached { try engine.trunkAdmit(appSupportRoot: root, a) }.value
        entries.append(e)
        return e
    }

    /// AC5: Retain — a discovered occurrence kept in the Trunk, where it was shown. No text is stored: it is read from the work's
    /// history when shown (SP-294 Q4).
    func retain(_ r: TrunkResult, of finds: TrunkWorkFinds) async {
        do {
            _ = try await admit(TrunkAdmission(mode: "retained", projectID: finds.projectID, workTitle: finds.title,
                                               eventID: r.match.eventID, sceneID: r.sceneID, offsetUtf8: r.match.startUtf8,
                                               length: r.match.endUtf8 - r.match.startUtf8, text: nil))
            await readWords()
        } catch {
            self.error = "It could not be retained: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }

    /// Q4: where a found work is now, when it is not in the Trunk.
    func place(of id: String) -> String {
        if keep.work(id)?.setAsideAt != nil { return "In the Trunk" }
        return keep.shelf.contains(id) ? "On the Shelf" : "In the Keep"
    }

    func remove(entryID: String) async {
        let engine = engine, root = appSupportRoot
        do {
            try await Task.detached { try engine.trunkRemove(appSupportRoot: root, entryID: entryID) }.value
            entries.removeAll { $0.entryID == entryID }
        } catch {
            self.error = "The entry could not be removed: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }
}

// MARK: — The Grounds (SP-303 Q11, Q13)

/// A Ground of its own for the Trunk and for each Mosaic, made from what each holds: when something is added the old turns into the
/// new, as the Keep's does; the same things give the same Ground again. Only what has been SEEN is remembered, so a change made
/// from elsewhere plays when its surface is next shown.
@Observable @MainActor final class TrunkGrounds {
    struct Shown: Equatable {
        var now: TrunkGround
        var before: TrunkGround?   // while it recomposes
        var changedAt: Date?
        fileprivate var key: String
    }
    private(set) var shown: [String: Shown] = [:]
    nonisolated static let trunkID = "the Trunk"
    private let engine: ScriviEngine
    init(engine: ScriviEngine) { self.engine = engine }

    func show(_ id: String, holding: [String], complexity: String) {
        let seed = ([id] + holding.sorted()).joined(separator: "\n"), key = complexity + "|" + seed
        guard shown[id]?.key != key, let next = try? engine.trunkGround(seed: seed, complexity: complexity) else { return }
        guard let was = shown[id] else { shown[id] = Shown(now: next, key: key); return }
        let at = Date()
        shown[id] = Shown(now: next, before: was.now, changedAt: at, key: key)
        Task { [weak self] in
            try? await Task.sleep(for: .seconds(KeepModel.groundRecomposeDuration + 0.1))
            guard let self, self.shown[id]?.changedAt == at else { return }
            self.shown[id]?.before = nil
            self.shown[id]?.changedAt = nil
        }
    }
}

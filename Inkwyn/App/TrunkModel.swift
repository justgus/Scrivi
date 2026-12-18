import Foundation
import SwiftUI

// EP-065 S3 (SP-296): the Trunk's Scriptorium — what rests there (works set aside, entries) and the search across everything.
// Rulings: docs/Sprints/Closed/Sprint-SP-296.md (Q1–Q11). The Trunk World and every search live in the core; this model asks.

/// One object on the Scriptorium (Q3, Q4): a set-aside work's Folio, an entry (a Fragment up to ~150 words, else a Gathering),
/// or — while a query is active — one work's matches.
struct TrunkObject: Identifiable, Equatable {
    enum Kind: Equatable { case folio, fragment, gathering, found }
    let id: String          // a projectID (folio, found) or an entryID
    let kind: Kind
    let title: String
    let date: String        // its admission (set aside, created), ISO 8601
    var occurrences = 0     // found: the work's matching passages; an entry that matches: 1
    var text = ""           // fragment, gathering: the entry's text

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
    let projectID: String
    let title: String
    var total = 0
    var results: [TrunkResult] = []
    var unavailable: String?
    var id: String { projectID }
}

@Observable @MainActor final class TrunkModel {

    private let engine: ScriviEngine
    private let appSupportRoot: String
    private let defaults: UserDefaults
    /// The Keep: its works are what the Trunk searches, and its Folios are what a set-aside work shows.
    unowned let keep: KeepModel

    private(set) var entries: [TrunkEntry] = []
    private(set) var ground: TrunkGround?
    var error: String?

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

    // MARK: — The camera (Q6)

    struct Camera: Codable, Equatable { var zoom = 1.0, x = 0.0, y = 0.0 }   // x, y: the logical point at the view's centre
    var camera: Camera { didSet { defaults.set(try? JSONEncoder().encode(camera), forKey: Self.cameraKey) } }
    nonisolated static let zoomRange = 0.1...4.0
    /// Q5: the camera before a query, restored when it is cleared.
    private var restingCamera: Camera?

    init(engine: ScriviEngine, appSupportRoot: String, keep: KeepModel, defaults: UserDefaults = .standard) {
        self.engine = engine
        self.appSupportRoot = appSupportRoot
        self.keep = keep
        self.defaults = defaults
        query = defaults.string(forKey: Self.queryKey) ?? ""
        camera = defaults.data(forKey: Self.cameraKey).flatMap { try? JSONDecoder().decode(Camera.self, from: $0) } ?? Camera()
    }

    /// Reads the entries and the Ground (Q7: seeded from the Trunk World's ID — a fixed seed before it exists), then runs the
    /// query the writer left.
    func load(complexity: String) async {
        let engine = engine, root = appSupportRoot
        do {
            entries = try await Task.detached { try engine.trunkList(appSupportRoot: root) }.value
        } catch {
            self.error = "The Trunk could not be read: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
        refreshGround(complexity: complexity)
        if !query.trimmingCharacters(in: .whitespaces).isEmpty && shownQuery != query { search() }
    }

    /// Q7: the Trunk World's ID once it exists (every entry carries it), else a fixed seed.
    func refreshGround(complexity: String) {
        ground = try? engine.trunkGround(seed: entries.first?.worldID ?? "the Trunk", complexity: complexity)
    }

    // MARK: — The arrangement (Q3, Q5)

    /// What the surface shows: at rest, everything in the Trunk, newest admission first; with a query, what matches, most
    /// occurrences first.
    var objects: [TrunkObject] {
        if !isQuerying { return resting }
        var found = finds.filter { $0.total > 0 }.map {
            TrunkObject(id: $0.projectID, kind: .found, title: $0.title, date: "", occurrences: $0.total)
        }
        found += resting.filter { $0.kind != .folio && entryFinds[$0.id] != nil }.map { var o = $0; o.occurrences = 1; return o }
        return found.sorted { $0.occurrences != $1.occurrences ? $0.occurrences > $1.occurrences : $0.id < $1.id }
    }

    var isQuerying: Bool { !shownQuery.isEmpty }

    private var resting: [TrunkObject] {
        let works = keep.setAsideWorks.map { w in
            TrunkObject(id: w.projectID, kind: .folio, title: title(of: w.projectID), date: w.setAsideAt ?? "")
        }
        let held = entries.map { e in
            TrunkObject(id: e.entryID, kind: TrunkObject.entryKind(e.text ?? ""), title: e.provenance.workTitle ?? "",
                        date: e.createdAt, text: e.text ?? "")
        }
        return (works + held).sorted { $0.date != $1.date ? $0.date > $1.date : $0.id < $1.id }
    }

    func title(of projectID: String) -> String {
        if case .ready(let s) = keep.cards[projectID] { return s.title }
        return "Untitled"
    }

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
            if o.kind == .folio, let w = keep.works.first(where: { $0.projectID == o.id }) { return keep.size(of: w) }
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
        guard !q.isEmpty else { clear(); return }
        if !isQuerying { restingCamera = camera }
        shownQuery = q
        finds = []
        entryFinds = [:]
        queryError = nil
        let engine = engine, root = appSupportRoot, mc = matchCase
        let aside = Set(keep.setAsideWorks.map(\.projectID))
        let works = keep.works
        searchTask = Task { [weak self] in
            let entryHits = await Task.detached { try? engine.trunkSearchEntries(appSupportRoot: root, TrunkQuery(query: q, matchCase: mc, limit: 500)) }.value
            guard let self, !Task.isCancelled else { return }
            if let e = entryHits?.error { self.queryError = e; self.searching = nil; return }
            for m in entryHits?.results ?? [] { self.entryFinds[m.entry.entryID] = 1 }
            for w in works {
                guard !Task.isCancelled else { return }
                let title = self.title(of: w.projectID)
                self.searching = title
                let request = TrunkQuery(query: q, matchCase: mc, goneOnly: !aside.contains(w.projectID), limit: 500)
                let r = await Task.detached { () -> Result<TrunkWorkSearch, Error> in
                    Result { try KeepModel.withProjectPath(of: w) { try engine.trunkSearchWork(projectRootPath: $0, request) } }
                }.value
                guard !Task.isCancelled else { return }
                switch r {
                case .success(let s):
                    if let e = s.error { self.queryError = e; self.searching = nil; return }
                    self.finds.append(TrunkWorkFinds(projectID: w.projectID, title: title, total: s.total, results: s.results))
                case .failure(let e):
                    self.finds.append(TrunkWorkFinds(projectID: w.projectID, title: title,
                                                     unavailable: (e as? ScriviError)?.message ?? e.localizedDescription))
                }
            }
            self.searching = nil
        }
    }

    /// Q5: clearing restores the arrangement and the camera.
    func clear() {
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

    func finds(of projectID: String) -> TrunkWorkFinds? { finds.first { $0.projectID == projectID } }

    // MARK: — The camera's commands (Q6)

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

    // MARK: — Admission (Q8, Q9)

    /// Q9: Resume Production — back to the Keep's surface.
    func resume(projectID: String) {
        keep.resume(projectID: projectID)
        if selectedID == projectID { selectedID = nil }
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
        } catch {
            self.error = "It could not be retained: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }

    /// Q4: where a found work is now, when it is not in the Trunk.
    func place(of projectID: String) -> String {
        if keep.setAsideWorks.contains(where: { $0.projectID == projectID }) { return "In the Trunk" }
        return keep.shelf.contains(projectID) ? "On the Shelf" : "In the Keep"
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

import Foundation
import Observation
#if canImport(UIKit)
import UIKit
#endif

// EP-061 S2 (SP-246): the Keep — the launch panel — and the four destinations. Design: docs/Inkwyn_Revision_0.4/, rulings in
// docs/Sprints/Sprint-SP-246.md (Q1–Q13). The arrangement lives in the core (`<appSupport>/keep.json`, SP-245); this model
// reads it, admits works (Q4: ONLY Begin a Story, Add a Work… and the menu bar's New / Import — opening never admits), and
// reads each work's summary off the main thread (Q6, AC5).

/// The four destinations (UX-03). Hall, Arcade and Trunk are skeletons until their Epics (EP-063–EP-065).
enum Destination: String, CaseIterable, Identifiable, Sendable {
    case keep, hall, arcade, trunk
    var id: String { rawValue }
    var name: String {
        switch self { case .keep: "The Keep"; case .hall: "The Hall"; case .arcade: "The Arcade"; case .trunk: "The Trunk" }
    }
    /// The persistent invitation (Architecture §1).
    var invitation: String {
        switch self {
        case .keep: "Begin a Story"; case .hall: "Tell this story"; case .arcade: "Add a Story"; case .trunk: "Discover a Story"
        }
    }
    /// Provisional glyphs (D-06), from `studies/later_interface_studies.html`.
    var glyph: String { "inkwyn.destination.\(rawValue)" }
}

/// SP-246 Q9/Q13 — Settings ▸ General (Tunables §2). Resume is the default.
enum StartupBehavior: String, CaseIterable, Identifiable, Sendable {
    case resumeWorkspace, previousDestination, keep
    var id: String { rawValue }
    var label: String {
        switch self {
        case .resumeWorkspace: "Resume previous workspace"
        case .previousDestination: "Return to previous destination"
        case .keep: "Always begin in the Keep"
        }
    }
    private static let key = "scrivi.startupBehavior.v1"
    static var current: StartupBehavior {
        get { UserDefaults.standard.string(forKey: key).flatMap(StartupBehavior.init(rawValue:)) ?? .resumeWorkspace }
        set { UserDefaults.standard.set(newValue.rawValue, forKey: key) }
    }
    /// Whether the project windows that were open come back (today's session restore).
    var restoresProjects: Bool { self == .resumeWorkspace }
}

@Observable @MainActor final class KeepModel {

    /// What a work's card shows (Q6, Q7).
    enum Card: Equatable {
        case loading
        case ready(ProjectSummary)
        case unavailable(String)
    }

    // shortcut: every card is the nascent 3:2 placeholder (Q6); S3 sizes each Folio from its construction.
    nonisolated static let baseCardWidth = 240.0, baseCardHeight = 160.0
    /// T-0716: a phone shows the whole surface small, so its Folios are twice the size by default to stay readable — and
    /// overlap sooner (user, 2026-11-29). The idiom, not the size class: a Folio's size must not change under a placed Keep.
    nonisolated static let phoneCardScale = 2.0
    /// This device's default Folio size, in logical units (positions are device-local, so this may differ per device).
    let cardWidth: Double, cardHeight: Double
    nonisolated static let surfaceWidth = 1600.0, surfaceHeight = 1000.0   // the core's logical surface (KeepTunables)

    private static let destinationKey = "scrivi.destination.v1"

    /// The destination shown (persisted: Q9's "previous destination").
    var destination: Destination {
        didSet { UserDefaults.standard.set(destination.rawValue, forKey: Self.destinationKey) }
    }
    private(set) var works: [KeepWork] = []
    private(set) var cards: [String: Card] = [:]
    var selectedID: String?
    /// The last failure to change the Keep (shown on the surface; never silent).
    var error: String?

    private let engine: ScriviEngine
    private let appSupportRoot: String

    init(engine: ScriviEngine, appSupportRoot: String) {
        self.engine = engine
        self.appSupportRoot = appSupportRoot
        #if os(iOS)
        let k = UIDevice.current.userInterfaceIdiom == .phone ? Self.phoneCardScale : 1
        #else
        let k = 1.0
        #endif
        cardWidth = Self.baseCardWidth * k
        cardHeight = Self.baseCardHeight * k
        let saved = UserDefaults.standard.string(forKey: Self.destinationKey).flatMap(Destination.init(rawValue:))
        destination = StartupBehavior.current == .keep ? .keep : (saved ?? .keep)
    }

    /// Unshelved works, back to front.
    var surfaceWorks: [KeepWork] {
        let shelved = Set(shelf)
        return works.filter { !shelved.contains($0.projectID) }.sorted { $0.z < $1.z }
    }
    private var shelf: [String] = []

    // MARK: — Loading

    /// Reads the Keep (seeding it on the first launch, Epic Q8), then every work's summary. Off the main thread.
    func load() async {
        await lastChange?.value   // never read the Keep from under a write still queued
        let engine = engine, root = appSupportRoot, w = cardWidth, h = cardHeight
        do {
            // No keep.json yet = the first launch of the Keep. The seed always writes it (even empty), so it runs ONCE: a
            // project opened later by File ▸ Open is never swept in by a later seed (Q4).
            let firstLaunch = !FileManager.default.fileExists(atPath: (root as NSString).appendingPathComponent("keep.json"))
            var state = try await Task.detached { try engine.keepGet(appSupportRoot: root) }.value
            if firstLaunch {
                let unseeded = state
                state = try await Task.detached {
                    try Self.seed(unseeded, known: Self.knownProjects(), engine: engine, appSupportRoot: root,
                              cardWidth: w, cardHeight: h)
                }.value
            }
            apply(state)
        } catch {
            self.error = "The Keep could not be read: \(error.localizedDescription)"
        }
        await refreshSummaries()
    }

    /// The projects this device has opened (their bookmarks) and where each is now. Never a disk scan (UX-04).
    private nonisolated static func knownProjects() -> [String: String] {
        var paths: [String: String] = [:]
        for id in ProjectBookmarkStore.knownProjectIDs() {
            guard let r = ProjectBookmarkStore.resolve(projectID: id) else { continue }
            paths[id] = r.url.path(percentEncoded: false)
            if r.didStartAccess { r.url.stopAccessingSecurityScopedResource() }
        }
        return paths
    }

    /// Epic Q8: the first launch admits `known` (projectID → path) that are not on the Keep yet, placed by Organize.
    nonisolated static func seed(_ state: KeepState, known: [String: String], engine: ScriviEngine, appSupportRoot: String,
                                 cardWidth: Double = baseCardWidth, cardHeight: Double = baseCardHeight) throws -> KeepState {
        let admitted = Set(state.works.map(\.projectID))
        let ids = known.keys.sorted().filter { !admitted.contains($0) }
        let paths = known
        guard !ids.isEmpty else { return try engine.keepApply(appSupportRoot: appSupportRoot, .batch([])) }
        let sized = ids.map { KeepSizedWork(projectID: $0, width: cardWidth, height: cardHeight) }
        let positions = try engine.keepOrganize(KeepOrganizeInput(works: sized))
        var z = (state.works.map(\.z).max() ?? 0)
        let ops = positions.map { p -> KeepOp in
            z += 1
            return .admit(projectID: p.projectID, lastPath: paths[p.projectID] ?? "", x: p.x, y: p.y, z: z)
        }
        return try engine.keepApply(appSupportRoot: appSupportRoot, .batch(ops))
    }

    /// Each work's title, pen name and words from one cheap core call (Q6), never opening the project.
    func refreshSummaries() async {
        let engine = engine
        for work in works where cards[work.projectID] == nil { cards[work.projectID] = .loading }
        let pending = works
        let results = await Task.detached { () -> [(String, Card)] in
            pending.map { work in (work.projectID, Self.summary(of: work, engine: engine)) }
        }.value
        for (id, card) in results { cards[id] = card }
    }

    nonisolated static func summary(of work: KeepWork, engine: ScriviEngine) -> Card {
        // The bookmark first (the sandbox's grant); the stored path when there is none.
        let resolved = ProjectBookmarkStore.resolve(projectID: work.projectID)
        defer { if let r = resolved, r.didStartAccess { r.url.stopAccessingSecurityScopedResource() } }
        let path = resolved?.url.path(percentEncoded: false) ?? work.lastPath
        guard !path.isEmpty, FileManager.default.fileExists(atPath: path) else {
            return .unavailable(resolved == nil ? "Inkwyn cannot find it." : "It is not where it was — its drive may be away.")
        }
        do {
            let s = try engine.projectSummary(projectRootPath: path)
            return s.projectID == work.projectID ? .ready(s) : .unavailable("Another project is in its place.")
        } catch {
            return .unavailable((error as? ScriviError)?.message ?? error.localizedDescription)
        }
    }

    // MARK: — Changing the Keep

    /// Q4/Q5: puts a work on the Keep — at the centre, jostling the works it lands on (Q11). An admitted work stays put.
    func admit(projectID: String, path: String) async {
        guard !projectID.isEmpty else { return }
        if let existing = works.first(where: { $0.projectID == projectID }) {
            if existing.lastPath != path { await change(.setPath(projectID: projectID, lastPath: path)).value }
            return
        }
        let sized = surfaceWorks.map {
            KeepSizedWork(projectID: $0.projectID, x: $0.x, y: $0.y,
                          width: cardWidth * $0.scale, height: cardHeight * $0.scale)
        }
        let input = KeepMakeRoomInput(works: sized,
                                      incoming: .init(projectID: projectID, width: cardWidth, height: cardHeight))
        let z = (works.map(\.z).max() ?? 0) + 1
        do {
            let room = try engine.keepMakeRoom(input)
            let ops = [KeepOp.admit(projectID: projectID, lastPath: path, x: room.position.x, y: room.position.y, z: z)]
                + room.moves.map { KeepOp.move(projectID: $0.projectID, x: $0.x, y: $0.y) }
            await change(.batch(ops)).value   // one gesture, one op (spatial undo, S3)
        } catch {
            self.error = "“\((path as NSString).lastPathComponent)” could not be added to the Keep: \(error.localizedDescription)"
        }
        await refreshSummaries()
    }

    /// Q7: forgets the work's place on the Keep — never the work on disk.
    func remove(projectID: String) {
        change(.remove(projectID: projectID))
        cards[projectID] = nil
        if selectedID == projectID { selectedID = nil }
    }

    /// Q6: a click selects and brings forward.
    func select(projectID: String) {
        selectedID = projectID
        let top = works.map(\.z).max() ?? 0
        guard let w = works.first(where: { $0.projectID == projectID }), w.z < top else { return }
        change(.restack(projectID: projectID, z: top + 1))
    }

    /// T-0717: a drag ends here — the work's new top-left, in logical units. Shown at once (the card never snaps back while
    /// the write is queued); soft bounds keep a quarter of the Folio on the surface (K22.1: no total loss, no bounce).
    func move(projectID: String, x: Double, y: Double) {
        guard let i = works.firstIndex(where: { $0.projectID == projectID }) else { return }
        let w = works[i]
        let fw = cardWidth * w.scale, fh = cardHeight * w.scale, keep = min(fw, fh) / 4
        let cx = min(max(x, keep - fw), Self.surfaceWidth - keep)
        let cy = min(max(y, keep - fh), Self.surfaceHeight - keep)
        guard cx != w.x || cy != w.y else { return }
        works[i] = KeepWork(projectID: w.projectID, lastPath: w.lastPath, x: cx, y: cy, scale: w.scale, z: w.z)
        change(.move(projectID: projectID, x: cx, y: cy))
    }

    /// T-0716: strews every work on the surface afresh (the core's Organize, with its defaults; S4 adds the options).
    func organize() async {
        let sized = surfaceWorks.map {
            KeepSizedWork(projectID: $0.projectID, width: cardWidth * $0.scale, height: cardHeight * $0.scale)
        }
        guard !sized.isEmpty else { return }
        let engine = engine
        do {
            let positions = try await Task.detached { try engine.keepOrganize(KeepOrganizeInput(works: sized)) }.value
            await change(.batch(positions.map { .move(projectID: $0.projectID, x: $0.x, y: $0.y) })).value   // one op
        } catch {
            self.error = "The Keep could not be organized: \(error.localizedDescription)"
        }
    }

    private var lastChange: Task<Void, Never>?

    /// Every write to `keep.json` runs OFF the main thread, in the order made (a click never touches disk on the main thread).
    @discardableResult
    private func change(_ op: KeepOp) -> Task<Void, Never> {
        let previous = lastChange, engine = engine, root = appSupportRoot
        let task = Task { [weak self] in
            await previous?.value
            let r = await Task.detached { Result { try engine.keepApply(appSupportRoot: root, op) } }.value
            guard let self else { return }
            switch r {
            case .success(let state): self.apply(state)
            case .failure(let e): self.error = "The Keep could not be changed: \(e.localizedDescription)"
            }
        }
        lastChange = task
        return task
    }

    private func apply(_ state: KeepState) {
        works = state.works
        shelf = state.shelf
    }
}

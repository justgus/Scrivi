import Foundation
import Observation
#if canImport(UIKit)
import UIKit
#elseif canImport(AppKit)
import AppKit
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

    /// A nascent (3:2) Folio's size; a Folio's own size comes from its construction (SP-247 Q2, `size(of:)`).
    nonisolated static let baseCardWidth = 240.0, baseCardHeight = 160.0
    /// T-0716: a phone shows the whole surface small, so its Folios are twice the size by default to stay readable — and
    /// overlap sooner (user, 2026-11-29). The idiom, not the size class: a Folio's size must not change under a placed Keep.
    nonisolated static let phoneCardScale = 2.0
    /// This device's Folio width and nascent height, in logical units (positions are device-local, so this may differ per
    /// device). A Folio grows DOWNWARD from here as it is written (SP-247 Q2).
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

    /// SP-247 (T-0718, T-0720): what each Folio shows NOW — during growth, a frame on its way to the work's real state.
    private(set) var folios: [String: FolioConstruction] = [:]
    /// SP-247 Q12: the suggested form's mature Folio, while the core suggests it — drawn as a ghost apart, never over the work.
    private(set) var ghosts: [String: FolioConstruction.Volume] = [:]
    private var growth: [String: Task<Void, Never>] = [:]

    private let engine: ScriviEngine
    private let appSupportRoot: String
    private let defaults: UserDefaults

    init(engine: ScriviEngine, appSupportRoot: String, defaults: UserDefaults = .standard) {
        self.engine = engine
        self.appSupportRoot = appSupportRoot
        self.defaults = defaults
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

    /// SP-247 Q2: a work's size on the Keep, in logical units, at its scale: as tall as its construction (3:2 nascent → 2:3
    /// mature), and wider and taller by the cells its volumes are offset (Q8, amended: diagonally — user, 2026-11-29).
    func size(of work: KeepWork) -> CGSize {
        let cell = cardWidth * work.scale / Double(Self.gridWidth)
        let f = folios[work.projectID]
        return CGSize(width: cell * Double(Self.gridWidth + Self.volumeOffset(f)), height: cell * Double(Self.rowSpan(f)))
    }

    /// The core's construction grid (SP-247 Q13: 48 × 72, nascent 48 × 32), for a Folio not read yet; a test holds it to the core.
    nonisolated static let gridWidth = 48, nascentHeight = 32

    /// How many grid rows a Folio covers. Unknown yet → nascent. Volumes stand behind only past the bar, when the primary is
    /// mature, so none reaches below the hindmost one's offset.
    nonisolated static func rowSpan(_ f: FolioConstruction?) -> Int {
        guard let f else { return nascentHeight }
        return f.primary.envelopeHeight + volumeOffset(f)
    }

    /// The cells (right and down) the hindmost volume is offset: `behindStep` for each volume behind (SP-247 Q13).
    nonisolated static func volumeOffset(_ f: FolioConstruction?) -> Int {
        guard let f else { return 0 }
        return behindStep * (f.retiredCount + (f.growing == nil ? 0 : 1))
    }
    /// SP-247 Q13, tightened (user, 2026-11-30): each volume behind is offset two cells right and down from the one before it.
    nonisolated static let behindStep = 2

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

    /// Each work's title, pen name and words from one cheap core call (Q6), never opening the project — and its Folio,
    /// grown (or shredded) from what the Keep last showed to what it is now (SP-247 Q7).
    func refreshSummaries() async {
        let engine = engine
        for work in works where cards[work.projectID] == nil { cards[work.projectID] = .loading }
        let pending = works
        var from = seen
        for (id, f) in folios { from[id] = Seen(words: f.wordCount, bar: f.bar, form: f.form) }   // on screen wins: an interrupted growth continues
        let start = from
        let results = await Task.detached { () -> [(String, Card, [FolioConstruction], FolioConstruction.Volume?)] in
            pending.map { work in
                let card = Self.summary(of: work, engine: engine)
                guard case .ready(let s) = card else { return (work.projectID, card, [], nil) }
                let to = Seen(words: s.wordCount, bar: s.bar, form: s.form)
                let ghost = s.suggestion.isEmpty ? nil
                    : try? engine.folioConstruction(projectID: work.projectID, form: s.suggestion, words: s.bar, bar: s.bar).primary
                return (work.projectID, card, Self.growthFrames(projectID: work.projectID, from: start[work.projectID], to: to, engine: engine), ghost)
            }
        }.value
        var remembered = seen
        for (id, card, frames, ghost) in results {
            cards[id] = card
            ghosts[id] = ghost
            guard case .ready(let s) = card, !frames.isEmpty else { continue }
            remembered[id] = Seen(words: s.wordCount, bar: s.bar, form: s.form)
            animate(id, frames)
        }
        seen = remembered
    }

    nonisolated static func summary(of work: KeepWork, engine: ScriviEngine) -> Card {
        do {
            return try withProjectPath(of: work) { path in
                let s = try engine.projectSummary(projectRootPath: path)
                return s.projectID == work.projectID ? .ready(s) : .unavailable("Another project is in its place.")
            }
        } catch {
            return .unavailable((error as? ScriviError)?.message ?? error.localizedDescription)
        }
    }

    /// The work's folder, with the sandbox's grant held for `body` — the bookmark first, the stored path when there is none.
    nonisolated static func withProjectPath<T>(of work: KeepWork, _ body: (String) throws -> T) throws -> T {
        let resolved = ProjectBookmarkStore.resolve(projectID: work.projectID)
        defer { if let r = resolved, r.didStartAccess { r.url.stopAccessingSecurityScopedResource() } }
        let path = resolved?.url.path(percentEncoded: false) ?? work.lastPath
        guard !path.isEmpty, FileManager.default.fileExists(atPath: path) else {
            throw ScriviError(code: -1, message: resolved == nil ? "Inkwyn cannot find it." : "It is not where it was — its drive may be away.")
        }
        return try body(path)
    }

    // MARK: — Growth (SP-247 Q7, T-0720)

    /// What the Keep last showed of a work — device-local, never in the project.
    struct Seen: Codable, Equatable, Sendable { var words: Int, bar: Int, form: String }
    private static let seenKey = "scrivi.keep.seen.v1"
    private var seen: [String: Seen] {
        get { defaults.data(forKey: Self.seenKey).flatMap { try? JSONDecoder().decode([String: Seen].self, from: $0) } ?? [:] }
        set { defaults.set(try? JSONEncoder().encode(newValue), forKey: Self.seenKey) }
    }

    nonisolated static let frameInterval = Duration.milliseconds(33)

    /// The Folio's states from `from` to `to`, one per frame: the construction at words (and bar) stepped evenly between,
    /// so its cells fill — or shred — in the construction's own order (K21.10). 0.3–1.5 s, longer for a larger change.
    /// One frame (the end state) when there is nothing to animate: a work seen for the first time (no Birth yet, Q-E2), or
    /// a change of form (its notches are a different shape; O-01 leaves the transition open).
    nonisolated static func growthFrames(projectID: String, from: Seen?, to: Seen, engine: ScriviEngine) -> [FolioConstruction] {
        guard let end = try? engine.folioConstruction(projectID: projectID, form: to.form, words: to.words, bar: to.bar) else { return [] }
        guard let from, from.form == to.form, from != to, from.bar > 0 else { return [end] }
        let change = Double(abs(to.words - from.words)) / Double(to.bar)
                   + Double(abs(to.bar - from.bar)) / Double(max(from.bar, to.bar))
        let seconds = 0.3 + 1.2 * min(1, change)
        let n = max(2, Int(seconds * 30))
        var frames: [FolioConstruction] = []
        for i in 1..<n {
            let words = from.words + (to.words - from.words) * i / n
            let bar = from.bar + (to.bar - from.bar) * i / n
            if let f = try? engine.folioConstruction(projectID: projectID, form: to.form, words: words, bar: bar) { frames.append(f) }
        }
        return frames + [end]
    }

    private func animate(_ id: String, _ frames: [FolioConstruction]) {
        growth[id]?.cancel()
        guard frames.count > 1, !Self.reduceMotion else { folios[id] = frames.last; growth[id] = nil; return }
        folios[id] = frames[0]   // at once: never a blank Folio while the first frame waits
        growth[id] = Task { [weak self] in
            for f in frames.dropFirst() {
                try? await Task.sleep(for: Self.frameInterval)
                guard !Task.isCancelled, let self else { return }
                self.folios[id] = f
            }
        }
    }

    /// Waits for every Folio's growth to reach its end (tests).
    func settle() async {
        for task in growth.values { await task.value }
    }

    private static var reduceMotion: Bool {
        #if canImport(UIKit)
        UIAccessibility.isReduceMotionEnabled
        #else
        NSWorkspace.shared.accessibilityDisplayShouldReduceMotion
        #endif
    }

    // MARK: — Form and the bar (SP-247 Q6, T-0719)

    /// Writes the work's form, bar (`0` = the form's default) or a dismissed suggestion, then redraws its Folio.
    func setLiterary(_ work: KeepWork, form: LiteraryForm? = nil, bar: Int? = nil, dismissSuggestion: Bool = false) async {
        let engine = engine
        let r = await Task.detached {
            Result { try Self.withProjectPath(of: work) {
                try engine.setProjectLiterary(projectRootPath: $0, form: form, bar: bar, dismissSuggestion: dismissSuggestion)
            } }
        }.value
        if case .failure(let e) = r {
            error = "“\((work.lastPath as NSString).lastPathComponent)” could not be changed: \((e as? ScriviError)?.message ?? e.localizedDescription)"
            return
        }
        await refreshSummaries()
    }

    // MARK: — Changing the Keep

    /// Q4/Q5: puts a work on the Keep — at the centre, jostling the works it lands on (Q11). An admitted work stays put.
    func admit(projectID: String, path: String) async {
        guard !projectID.isEmpty else { return }
        if let existing = works.first(where: { $0.projectID == projectID }) {
            if existing.lastPath != path { await change(.setPath(projectID: projectID, lastPath: path)).value }
            return
        }
        let sized = surfaceWorks.map { w in
            let size = size(of: w)
            return KeepSizedWork(projectID: w.projectID, x: w.x, y: w.y, width: size.width, height: size.height)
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
        folios[projectID] = nil
        ghosts[projectID] = nil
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
        let size = size(of: w)
        let fw = size.width, fh = size.height, keep = min(fw, fh) / 4
        let cx = min(max(x, keep - fw), Self.surfaceWidth - keep)
        let cy = min(max(y, keep - fh), Self.surfaceHeight - keep)
        guard cx != w.x || cy != w.y else { return }
        works[i] = KeepWork(projectID: w.projectID, lastPath: w.lastPath, x: cx, y: cy, scale: w.scale, z: w.z)
        change(.move(projectID: projectID, x: cx, y: cy))
    }

    /// T-0716: strews every work on the surface afresh (the core's Organize, with its defaults; S4 adds the options).
    func organize() async {
        let sized = surfaceWorks.map { w in
            let size = size(of: w)
            return KeepSizedWork(projectID: w.projectID, width: size.width, height: size.height)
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

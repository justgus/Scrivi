import Foundation
import Observation
import SwiftUI
#if canImport(UIKit)
import UIKit
#elseif canImport(AppKit)
import AppKit
#endif

// EP-061 S2 (SP-246): the Keep — the launch panel — and the four destinations. Design: docs/Inkwyn_Revision_0.4/, rulings in
// docs/Sprints/Sprint-SP-246.md (Q1–Q13). The arrangement lives in the core (`<appSupport>/keep.json`, SP-245); this model
// reads it, admits works (Q4: ONLY Begin a Story, Add a Work… and the menu bar's New / Import — opening never admits), and
// reads each work's summary off the main thread (Q6, AC5).

/// The four destinations (UX-03).
enum Destination: String, CaseIterable, Identifiable, Sendable {
    case keep, hall, arcade, trunk
    var id: String { rawValue }
    var name: String {
        switch self { case .keep: "The Keep"; case .hall: "The Hall"; case .arcade: "The Arcade"; case .trunk: "The Trunk" }
    }
    /// The persistent invitation (Architecture §1; SP-303 Q6), cut into its Ground.
    var invitation: LocalizedStringResource {
        switch self {
        case .keep: "Begin a Story"; case .hall: "Tell a Story"; case .arcade: "Add a Story"; case .trunk: "Build a Mosaic"
        }
    }
    /// Provisional glyphs (D-06), from `studies/later_interface_studies.html`.
    var glyph: String { "inkwyn.destination.\(rawValue)" }
    /// SP-262 Q5: built destinations only — the Arcade since EP-064 S2 (SP-268), the Trunk since EP-065 S3 (SP-296).
    var isBuilt: Bool { true }
    /// SP-262 Q5: the built destination `by` steps along the menu's order; nil past either end (no wrap-around).
    func neighbour(_ by: Int) -> Destination? {
        let built = Self.allCases.filter(\.isBuilt)
        guard let i = built.firstIndex(of: self), built.indices.contains(i + by) else { return nil }
        return built[i + by]
    }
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
    /// T-0810: how the destination shown arrived — 1 a swipe forward, -1 back (a sideways wipe), 0 the menu (a fade).
    private(set) var arrival = 0

    /// SP-262 Q6: the two-finger swipe — nothing past the last or before the first; T-0810: it wipes sideways.
    func goToDestination(_ by: Int) {
        guard let d = destination.neighbour(by) else { return }
        go(to: d, arrival: by)
    }

    /// The destination menu: T-0810, a fade.
    func choose(_ d: Destination) { go(to: d, arrival: 0) }

    /// The arrival is set first and the destination a turn later, so the surface leaving already carries the transition it
    /// leaves by (SwiftUI takes a removed view's transition from its last drawing).
    private func go(to d: Destination, arrival: Int) {
        guard d != destination else { return }
        self.arrival = arrival
        Task { @MainActor in self.destination = d }
    }
    /// SP-314: the Keep's works (one version of each), then those in the Trunk (any number). Everything read of one is kept by its `id`.
    private(set) var works: [KeepWork] = []
    private(set) var cards: [String: Card] = [:]
    var selectedID: String?
    /// The last failure to change the Keep (shown on the surface; never silent).
    var error: String?

    /// SP-247 (T-0718, T-0720): what each Folio shows NOW — during growth, a frame on its way to the work's real state.
    private(set) var folios: [String: FolioConstruction] = [:]
    /// SP-247 Q12: the suggested form's mature Folio, while the core suggests it — drawn as a ghost apart, never over the work.
    private(set) var ghosts: [String: FolioConstruction.Volume] = [:]
    /// A shelved work's CURRENT construction, for its spine: a form or bar changed on the Shelf shows there at once (user,
    /// SP-249 live pass). Only the held Folio waits for its return (AC-K21).
    private(set) var spines: [String: FolioConstruction] = [:]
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
        let f = folios[work.id]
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
        return works.filter { !shelved.contains($0.id) && $0.setAsideAt == nil }.sorted { $0.z < $1.z }
    }
    /// SP-296 Q3, Q9: works resting in the Trunk — neither on the surface nor the Shelf — newest set aside first.
    var setAsideWorks: [KeepWork] {
        works.filter { $0.setAsideAt != nil }.sorted { ($0.setAsideAt ?? "") > ($1.setAsideAt ?? "") }
    }

    // MARK: — A work's versions (SP-314)

    /// By its key, or by a projectID: then the Keep's version, else the last set aside.
    func work(_ key: String) -> KeepWork? {
        works.first { $0.id == key || $0.version == key } ?? versions(of: key).first
    }
    /// The Keep's first, then the last set aside first.
    func versions(of projectID: String) -> [KeepWork] {
        works.filter { $0.projectID == projectID && $0.setAsideAt == nil } + setAsideWorks.filter { $0.projectID == projectID }
    }
    /// Q11: what tells it from the work's other versions — its package's name; nil when it has none.
    func folder(of work: KeepWork) -> String? {
        works.contains { $0.projectID == work.projectID && $0.version != work.version }
            ? ((work.lastPath as NSString).lastPathComponent as NSString).deletingPathExtension : nil
    }
    /// Its title, with what tells it from the work's other versions.
    static func called(_ title: String, _ folder: String?, _ between: String = ", ") -> String { folder.map { title + between + $0 } ?? title }
    /// "in the Keep" | "on the Shelf": where the Keep's version of a work is.
    func whereabouts(of projectID: String) -> String { shelf.contains(projectID) ? "on the Shelf" : "in the Keep" }

    /// Q12: the version whose history holds this event — the Keep's if several do; one that cannot be told: the first.
    func holding(_ from: TrunkEntry.Provenance) async -> KeepWork? { await holding(from.projectID, event: from.eventID, scene: from.sceneID) }
    func holding(_ projectID: String, event: String, scene: String) async -> KeepWork? {
        let held = versions(of: projectID), engine = engine
        guard held.count > 1 else { return held.first }
        return await Task.detached {
            held.first { w in
                (try? Self.withProjectPath(of: w) { try engine.historyTextAt(projectRootPath: $0, eventID: event, sceneID: scene) })?[scene] != nil
            }
        }.value ?? held.first
    }
    /// Whether what was asked of `w` still goes under its key: it may have changed lists meanwhile.
    private func isStill(_ w: KeepWork) -> Bool { works.contains { $0.id == w.id && $0.version == w.version } }

    /// SP-249: the Shelf's works, front (the most recently shelved, unless rearranged) first, and its side.
    private(set) var shelf: [String] = []
    private(set) var shelfSide = "right"
    /// Pulled out (10 across) or at rest (4 across) — never hidden (Q1). Not persisted.
    var shelfExpanded = false
    var shelfWorks: [KeepWork] { shelf.compactMap { id in works.first { $0.id == id } } }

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
        loaded = true
    }

    /// The Keep has been read at least once this launch (the Awakening waits for it — T-0740).
    private(set) var loaded = false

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
        for work in works where cards[work.id] == nil { cards[work.id] = .loading }
        let pending = works
        var from = seen
        for (id, f) in folios { from[id] = Seen(words: f.wordCount, bar: f.bar, form: f.form) }   // on screen wins: an interrupted growth continues
        let start = from
        let shelved = Set(shelf)
        let results = await Task.detached { () -> [(String, Card, [FolioConstruction], FolioConstruction.Volume?, FolioConstruction?)] in
            pending.map { work in
                let card = Self.summary(of: work, engine: engine)
                guard case .ready(let s) = card else { return (work.id, card, [], nil, nil) }
                // AC-K21: a shelved Folio keeps what the writer last saw; it reconciles — visibly — when it returns.
                if shelved.contains(work.id), let was = start[work.id] {
                    let held = try? engine.folioConstruction(projectID: work.projectID, form: was.form, words: was.words, bar: was.bar)
                    let now = try? engine.folioConstruction(projectID: work.projectID, form: s.form, words: s.wordCount, bar: s.bar)
                    return (work.id, card, held.map { [$0] } ?? [], nil, now)
                }
                let to = Seen(words: s.wordCount, bar: s.bar, form: s.form)
                let ghost = s.suggestion.isEmpty ? nil
                    : try? engine.folioConstruction(projectID: work.projectID, form: s.suggestion, words: s.bar, bar: s.bar).primary
                return (work.id, card, Self.growthFrames(projectID: work.projectID, from: start[work.id], to: to, engine: engine), ghost, nil)
            }
        }.value
        var remembered = seen
        for (work, (id, card, frames, ghost, spine)) in zip(pending, results) where isStill(work) {
            cards[id] = card
            ghosts[id] = ghost
            spines[id] = spine
            guard case .ready(let s) = card, !frames.isEmpty else { continue }
            if shelved.contains(id), seen[id] != nil || folios[id] != nil {   // held: the state last seen, not remembered anew
                if folios[id] == nil { folios[id] = frames.last }
                continue
            }
            remembered[id] = Seen(words: s.wordCount, bar: s.bar, form: s.form)
            animate(id, frames)
        }
        seen = remembered
        await loadArt()
        await giveGlyphs()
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

    nonisolated static func bookmark(of work: KeepWork) -> (url: URL, didStartAccess: Bool)? {
        ProjectBookmarkStore.resolve(projectID: work.setAsideAt == nil ? work.projectID
                                     : ProjectBookmarkStore.versionKey(work.projectID, at: work.lastPath))
    }

    /// The work's folder, with the sandbox's grant held for `body` — the bookmark first, the stored path when there is none.
    nonisolated static func withProjectPath<T>(of work: KeepWork, _ body: (String) throws -> T) throws -> T {
        // SP-314: one in the Trunk by its own bookmark — the projectID's is the Keep's version.
        let resolved = bookmark(of: work)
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
        if let c = centre(of: id) { stirWeave(at: c, strength: 0.8) }   // T-0739: growth, a pulse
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

    static var reduceMotion: Bool {   // the Hall's Weave asks it too (SP-266)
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

    // MARK: — The Ground (SP-252, T-0735)

    /// K19: the Ground's base for the works PRESENTED on the Keep (never the Shelf); the one before it while a membership change
    /// recomposes (Q4, ~1.2 s).
    private(set) var ground: KeepGround?
    private(set) var previousGround: KeepGround?
    private(set) var groundChangedAt: Date?
    /// True for the length of a recomposition — the Ground animates then even at rest (a change is not ambient motion).
    private(set) var groundRecomposing = false
    nonisolated static let groundRecomposeDuration = 1.2
    private var groundKey = ""
    nonisolated static let groundComplexityKey = "scrivi.keep.ground.complexity.v1"
    nonisolated static let groundProminenceKey = "scrivi.keep.ground.prominence.v1"
    nonisolated static let groundActivityKey = "scrivi.keep.ground.activity.v1"
    nonisolated static let restKey = "scrivi.keep.rest.v1"

    /// SP-253 (T-0738, K20): the Weave's network for the same membership, its own seed; the one before it while it recomposes —
    /// with the Ground, on the same change and the same clock.
    private(set) var weave: KeepWeave?
    private(set) var previousWeave: KeepWeave?
    nonisolated static let weaveDensityKey = "scrivi.keep.weave.density.v1"
    nonisolated static let weaveActivityKey = "scrivi.keep.weave.activity.v1"

    /// Q2: the iPhone one step sparser by default; the setting overrides it.
    var weaveDensity: String {
        if let d = defaults.string(forKey: Self.weaveDensityKey), !d.isEmpty { return d }
        #if os(iOS)
        return UIDevice.current.userInterfaceIdiom == .phone ? "sparse" : "normal"
        #else
        return "normal"
        #endif
    }

    /// Q11: the iPhone one step simpler by default; the setting overrides it.
    var groundComplexity: String {
        if let c = defaults.string(forKey: Self.groundComplexityKey), !c.isEmpty { return c }
        #if os(iOS)
        return UIDevice.current.userInterfaceIdiom == .phone ? "simple" : "balanced"
        #else
        return "balanced"
        #endif
    }

    /// Recomputes the Ground and the Weave when the presented membership, the complexity or the density changes. A Shelf drag
    /// that is cancelled never changes the membership, so it never recomposes (AC-K06).
    func refreshGround() {
        let members = surfaceWorks.map(\.projectID).sorted(), complexity = groundComplexity, density = weaveDensity
        let key = members.joined(separator: "\n") + "|" + complexity + "|" + density
        guard key != groundKey else { return }
        groundKey = key
        guard let next = try? engine.keepGround(membership: members, complexity: complexity),
              let nextWeave = try? engine.keepWeave(membership: members, density: density) else { return }
        if let current = ground {   // a change: the old turns into the new
            previousGround = current
            previousWeave = weave
            groundChangedAt = Date()
            groundRecomposing = true
            Task { [weak self] in
                try? await Task.sleep(for: .seconds(Self.groundRecomposeDuration + 0.1))
                guard let self, let at = self.groundChangedAt, Date().timeIntervalSince(at) >= Self.groundRecomposeDuration else { return }
                self.groundRecomposing = false
                self.previousGround = nil
                self.previousWeave = nil
            }
        }
        ground = next
        weave = nextWeave
    }

    // MARK: — The Weave answers the hand (SP-253, T-0739)

    /// K20 / Q6: a touch on the Keep the Weave answers — in logical surface units. A selection, a rummage's shake or a work's
    /// growth is a passing disturbance (`held` false); a drag holds one under the Folio as it travels, relaxed smoothly on release.
    /// Never moves a Folio; never takes a click. Not ambient motion: it shows at Rest; Reduce Motion and Responsiveness Off: none.
    struct WeaveTouch: Sendable, Equatable {
        var at: CGPoint
        var start: Date
        var strength: Double
        var held: Bool
        var released: Date?
        /// 0…1 at `now`: a passing touch rises in 0.12 s and fades by 1.6 s; a held one stays until released, then relaxes over
        /// 0.8 s — monotone both ways, so nothing springs back (TU-07: no rebound).
        func envelope(_ now: Date) -> Double {
            let age = now.timeIntervalSince(start)
            guard age >= 0 else { return 0 }
            let rise = min(age / 0.12, 1)
            if held || released != nil {
                guard let r = released else { return rise }
                let t = min(max(now.timeIntervalSince(r) / Self.relax, 0), 1)
                return rise * (1 - t * t * (3 - 2 * t))
            }
            let fade = min(max((age - 1.2) / 0.4, 0), 1)
            return rise * exp(-max(age - 0.12, 0) / 0.45) * (1 - fade * fade * (3 - 2 * fade))
        }
        func ended(_ now: Date) -> Bool {
            if held { return false }
            if let r = released { return now.timeIntervalSince(r) >= Self.relax }
            return now.timeIntervalSince(start) >= Self.span
        }
        nonisolated static let span = 1.6, relax = 0.8
    }
    private(set) var weaveTouches: [WeaveTouch] = []
    nonisolated static let weaveResponsivenessKey = "scrivi.keep.weave.responsiveness.v1"

    private var weaveResponds: Bool {
        !Self.reduceMotion && defaults.string(forKey: Self.weaveResponsivenessKey) != WeaveResponsiveness.off.rawValue
    }

    private func centre(of projectID: String) -> CGPoint? {
        guard let w = works.first(where: { $0.id == projectID }) else { return nil }
        let s = size(of: w)
        return CGPoint(x: w.x + s.width / 2, y: w.y + s.height / 2)
    }

    /// A passing disturbance at `at` (surface units).
    func stirWeave(at: CGPoint, strength: Double = 1) {
        guard weaveResponds else { return }
        let now = Date()
        weaveTouches.removeAll { $0.ended(now) }
        weaveTouches.append(WeaveTouch(at: at, start: now, strength: strength, held: false))
        settleWeave(after: WeaveTouch.span)
    }

    /// A drag's disturbance: travels with the dragged Folio's centre (surface units).
    func holdWeave(at: CGPoint) {
        guard weaveResponds else { return }
        if let i = weaveTouches.firstIndex(where: { $0.held }) { weaveTouches[i].at = at; return }
        weaveTouches.append(WeaveTouch(at: at, start: Date(), strength: 1, held: true))
    }

    /// Release: the held disturbance relaxes smoothly where it is.
    func releaseWeave() {
        guard let i = weaveTouches.firstIndex(where: { $0.held }) else { return }
        weaveTouches[i].held = false
        weaveTouches[i].released = Date()
        settleWeave(after: WeaveTouch.relax)
    }

    /// Drops what has ended — the Weave's layer may pause again once nothing stirs it.
    private func settleWeave(after: Double) {
        Task { [weak self] in
            try? await Task.sleep(for: .seconds(after + 0.05))
            guard let self else { return }
            let now = Date()
            if self.weaveTouches.contains(where: { $0.ended(now) }) { self.weaveTouches.removeAll { $0.ended(now) } }
        }
    }

    // MARK: — The Awakening (SP-252, T-0740)

    /// The Keep's first presentation in each launch draws itself in (R2-Q1/Q2): the Ground's lines draw themselves from the centre
    /// out, the Folios arrive. ~2 s, never blocking: a click, a drag or a key ends it there. Reduce Motion: the finished Keep.
    private(set) var awakeningStart: Date?
    /// Folios still to arrive.
    private(set) var arriving: Set<String> = []
    private var awakened = false
    nonisolated static let awakeningDuration = 2.0, groundDrawDuration = 1.6
    /// The Weave's part (SP-253, R2-Q2): its threads trace from `weaveDrawStart` to `groundDrawDuration`; the nodes bloom last.
    nonisolated static let weaveDrawStart = 0.4
    #if os(macOS)
    private var awakeningKeys: Any?
    #endif

    /// Plays the Awakening once per launch, when the Keep has been read and its Ground made.
    func awaken(reduceMotion: Bool) {
        guard !awakened, loaded, ground != nil else { return }
        awakened = true
        guard !reduceMotion else { return }
        let start = Date()
        awakeningStart = start
        let ids = surfaceWorks.map(\.projectID)   // back to front, as they stand
        arriving = Set(ids)
        let step = ids.isEmpty ? 0 : min(0.09, 1.1 / Double(ids.count))
        for (i, id) in ids.enumerated() {
            Task { [weak self] in
                try? await Task.sleep(for: .seconds(0.35 + Double(i) * step))
                guard let self, self.awakeningStart == start else { return }
                _ = withAnimation(.easeOut(duration: 0.5)) { self.arriving.remove(id) }
            }
        }
        Task { [weak self] in
            try? await Task.sleep(for: .seconds(Self.awakeningDuration))
            if self?.awakeningStart == start { self?.endAwakening() }
        }
        #if os(macOS)
        awakeningKeys = NSEvent.addLocalMonitorForEvents(matching: .keyDown) { [weak self] event in
            MainActor.assumeIsolated { self?.endAwakening() }
            return event
        }
        #endif
    }

    /// SP-302 Q9: a new work waits, unseen, for its ceremony — which stands in for the Awakening if the Keep has not shown yet.
    func awaitArrival(of id: String) {
        endAwakening()
        awakened = true
        arriving.insert(id)
    }
    func arrive(_ id: String, over seconds: Double) {
        _ = withAnimation(.easeOut(duration: seconds)) { arriving.remove(id) }
    }

    /// The logical surface fitted to a view: its scale, and where its corner lies.
    nonisolated static func fit(_ size: CGSize) -> (k: Double, x: Double, y: Double) {
        let k = min(size.width / surfaceWidth, size.height / surfaceHeight)
        return (k, (size.width - surfaceWidth * k) / 2, (size.height - surfaceHeight * k) / 2)
    }
    /// A work's first page, as the Keep draws it in a view of `size`.
    func page(of id: String, in size: CGSize) -> CGRect? {
        guard let w = works.first(where: { $0.id == id }) else { return nil }
        let f = Self.fit(size), cell = cardWidth * w.scale / Double(Self.gridWidth) * f.k
        return CGRect(x: f.x + w.x * f.k, y: f.y + w.y * f.k, width: cell * Double(Self.gridWidth),
                      height: cell * Double(folios[id]?.primary.envelopeHeight ?? Self.nascentHeight))
    }

    /// Ends the Awakening where it is: everything shown at once.
    func endAwakening() {
        guard awakeningStart != nil else { return }
        awakeningStart = nil
        withAnimation(.easeOut(duration: 0.2)) { arriving.removeAll() }
        #if os(macOS)
        if let m = awakeningKeys { NSEvent.removeMonitor(m); awakeningKeys = nil }
        #endif
    }

    // MARK: — Artwork (SP-250, T-0730)

    /// A work's committed appearance, as its Folio draws it: the image the core keeps, and its field colour (the volumes behind
    /// take it, darker).
    struct Art: Equatable {
        let entryID: String
        let image: CGImage
        let field: Color, fieldDark: Color, ink: Color
        /// "glyph" | "design" | "cover" — a cover fills the Folio, cut at its `focus` (SP-251 D3).
        var mode = "glyph"
        var focus = CGPoint(x: 0.5, y: 0.5)
        static func == (a: Art, b: Art) -> Bool { a.entryID == b.entryID }   // an entry's image never changes
    }
    private(set) var art: [String: Art] = [:]
    /// T-0732 (D4): a design arriving on a Folio — drawn stroke by stroke for `drawInDuration` from `start`, then its image.
    struct DrawIn { let design: ArtworkDesign; let start: Date }
    private(set) var drawingIn: [String: DrawIn] = [:]
    nonisolated static let drawInDuration = 0.25
    /// Works given an automatic glyph (or tried) this session — a failure is not retried in a loop.
    private var glyphTried: Set<String> = []
    nonisolated static let artworkStyleKey = "scrivi.keep.artworkStyle.v1"
    var engineForArtwork: ScriviEngine { engine }

    /// The colours of the works on this device's Keep and Shelf — a new glyph's colour is the farthest from them (R2-Q3).
    private var takenColours: [String] {
        cards.values.compactMap { if case .ready(let s) = $0 { s.artwork?.field } else { nil } }
    }

    /// Loads each work's committed image when it is new to the Keep or has changed.
    private func loadArt() async {
        let wanted: [(KeepWork, ArtworkRef)] = works.compactMap { w in
            guard case .ready(let s) = cards[w.id], let a = s.artwork, art[w.id]?.entryID != a.entryID else { return nil }
            return (w, a)
        }
        guard !wanted.isEmpty else { return }
        let loaded = await Task.detached { () -> [(String, ArtworkRef, CGImage)] in
            wanted.compactMap { w, a in
                guard let img = try? Self.withProjectPath(of: w, { GlyphArt.load(($0 as NSString).appendingPathComponent(a.image)) })
                else { return nil }
                return (w.id, a, img)
            }
        }.value
        for (id, a, img) in loaded where wanted.contains(where: { $0.0.id == id && isStill($0.0) }) {
            let field = Color(hex: a.field) ?? .gray
            art[id] = Art(entryID: a.entryID, image: img, field: field,
                          fieldDark: Self.darker(a.field) ?? field, ink: Color(hex: a.ink) ?? .black, mode: a.mode,
                          focus: a.focus.map { CGPoint(x: $0.x, y: $0.y) } ?? CGPoint(x: 0.5, y: 0.5))
        }
    }

    nonisolated static func darker(_ hex: String) -> Color? {
        let h = hex.hasPrefix("#") ? String(hex.dropFirst()) : hex
        guard h.count == 6, let v = UInt64(h, radix: 16) else { return nil }
        let f = 0.72
        return Color(red: Double((v >> 16) & 0xFF) / 255 * f, green: Double((v >> 8) & 0xFF) / 255 * f, blue: Double(v & 0xFF) / 255 * f)
    }

    /// Q8 / R2-Q4: every work on the Keep has a glyph — a new one, one just added, and (once) one admitted before this build.
    private func giveGlyphs() async {
        let bare = works.filter { w in
            guard !glyphTried.contains(w.id), case .ready(let s) = cards[w.id] else { return false }
            return s.artwork == nil
        }
        guard !bare.isEmpty else { return }
        for w in bare {
            glyphTried.insert(w.id)
            await commitGenerated(w, design: false)
        }
        await refreshSummaries()
    }

    /// The mode a work's artwork is in ("glyph" when it has none).
    func artworkMode(_ work: KeepWork) -> String {
        if case .ready(let s) = cards[work.id], let m = s.artwork?.mode { m } else { "glyph" }
    }

    /// R2-Q2 / R2-Q5 / D2: Another Symbol — a new one in the mode it is in (from a cover, a glyph), committed at once as a new
    /// History entry; the one replaced is kept there.
    func anotherSymbol(_ work: KeepWork) async {
        await commitGenerated(work, design: artworkMode(work) == "design")
        await refreshSummaries()
    }

    /// D2: Folio Artwork ▸ Glyph / Generated Design — a new one in that mode.
    func newArtwork(_ work: KeepWork, design: Bool) async {
        await commitGenerated(work, design: design)
        await refreshSummaries()
    }

    /// D3: Use This Cover — the writer's image (already ≤ 1600 px), its focus and its average colour, as a new entry.
    func commitCover(_ work: KeepWork, image: CGImage, focus: CGPoint) async {
        let colour = Self.averageColour(image)
        let raw: [String: Any] = ["style": "cover", "focus": ["x": focus.x, "y": focus.y],
                                  "colour": ["field": colour.field, "ink": colour.ink]]
        do {
            let design = try JSONDecoder().decode(ArtworkDesign.self, from: JSONSerialization.data(withJSONObject: raw))
            guard let png = GlyphArt.pngData(image) else { throw ScriviError(code: -1, message: "The cover could not be read.") }
            try await commit(work, mode: "cover", design: design, png: png)
        } catch {
            self.error = artFailure(work, error)
        }
        await refreshSummaries()
    }

    /// The image's average colour as the field (the volumes, the spine and the next work's unique colour use it), and an ink
    /// that reads on it.
    nonisolated static func averageColour(_ image: CGImage) -> (field: String, ink: String) {
        var px = [UInt8](repeating: 0, count: 4)
        let ok = px.withUnsafeMutableBytes { buf -> Bool in
            guard let ctx = CGContext(data: buf.baseAddress, width: 1, height: 1, bitsPerComponent: 8, bytesPerRow: 4,
                                      space: CGColorSpace(name: CGColorSpace.sRGB)!,
                                      bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue) else { return false }
            ctx.interpolationQuality = .medium
            ctx.draw(image, in: CGRect(x: 0, y: 0, width: 1, height: 1))
            return true
        }
        guard ok else { return ("#808080", "#f4f1ea") }
        let lum = (0.2126 * Double(px[0]) + 0.7152 * Double(px[1]) + 0.0722 * Double(px[2])) / 255
        return (String(format: "#%02x%02x%02x", px[0], px[1], px[2]), lum > 0.55 ? "#1e1e1e" : "#f4f1ea")
    }

    /// K24: Use This Design — a new entry copying an earlier one; nothing is lost.
    func restoreArtwork(_ work: KeepWork, entryID: String) async {
        let engine = engine
        let r = await Task.detached {
            Result { try Self.withProjectPath(of: work) { try engine.artworkRestore(projectRootPath: $0, entryID: entryID) } }
        }.value
        if case .failure(let e) = r { error = artFailure(work, e); return }
        // D4: the restored design draws itself in, as a new one does.
        if let h = try? await Task.detached(operation: { try Self.withProjectPath(of: work) { try engine.artworkHistory(projectRootPath: $0) } }).value,
           let e = h.entries.last, e.mode != "cover" {
            drawIn(work.id, e.design)
        }
        await refreshSummaries()
    }

    /// Generates a glyph in the writer's style (Any: the core chooses) or a Generated Design, draws it, and commits the drawing
    /// with its design.
    private func commitGenerated(_ work: KeepWork, design wantsDesign: Bool) async {
        let style = ArtworkStyle(rawValue: defaults.string(forKey: Self.artworkStyleKey) ?? "") ?? .any
        let seed = String(format: "%016llx", UInt64.random(in: .min ... .max))   // never the projectID (K24)
        let own: String? = if case .ready(let s) = cards[work.id] { s.artwork?.field } else { nil }
        let others = takenColours.filter { $0 != own }   // unique among the OTHER works
        do {
            let design = try engine.artworkGenerate(seed: seed, avoid: others, style: wantsDesign ? "design" : style.coreValue)
            guard let png = GlyphArt.png(design) else { throw ScriviError(code: -1, message: "The glyph could not be drawn.") }
            try await commit(work, mode: wantsDesign ? "design" : "glyph", design: design, png: png)
            drawIn(work.id, design)
        } catch {
            self.error = artFailure(work, error)
        }
    }

    /// Hands the drawn image to the core through a temporary file, which the core copies into the package.
    private func commit(_ work: KeepWork, mode: String, design: ArtworkDesign, png: Data) async throws {
        let engine = engine
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent("inkwyn-art-\(UUID().uuidString).png")
        try png.write(to: tmp)   // boundary-ok: a temp file outside any package; scrivi_artwork_commit copies it in
        defer { try? FileManager.default.removeItem(at: tmp) }
        let path = tmp.path(percentEncoded: false)
        try await Task.detached {
            _ = try Self.withProjectPath(of: work) { try engine.artworkCommit(projectRootPath: $0, mode: mode, design: design, imagePath: path) }
        }.value
    }

    /// T-0732: the design draws itself in on its Folio, then gives way to its image. Reduce Motion: it simply appears.
    private func drawIn(_ id: String, _ design: ArtworkDesign) {
        guard !Self.reduceMotion, !design.strokes.isEmpty else { return }
        let start = Date()
        drawingIn[id] = DrawIn(design: design, start: start)
        Task { [weak self] in
            try? await Task.sleep(for: .seconds(Self.drawInDuration + 0.05))
            if self?.drawingIn[id]?.start == start { self?.drawingIn[id] = nil }
        }
    }

    private func artFailure(_ work: KeepWork, _ e: Error) -> String {
        "The artwork of “\((work.lastPath as NSString).lastPathComponent)” could not be changed: \((e as? ScriviError)?.message ?? e.localizedDescription)"
    }

    // MARK: — Changing the Keep

    /// Q4/Q5: puts a work on the Keep — at the centre, jostling the works it lands on (Q11). An admitted work stays put.
    func admit(projectID: String, path: String) async {
        guard !projectID.isEmpty else { return }
        if let existing = works.first(where: { $0.id == projectID }) {
            if existing.lastPath != path { await change(.setPath(projectID: projectID, lastPath: path)).value }
            return
        }
        if let aside = aside(projectID, at: path) {   // SP-314 Q3: the very package set aside — resumed, never a second of it
            await change(.resume(id: aside), undo: "Resume Production").value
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
            await change(.batch(ops), glides: false).value   // one op; Q-E2: a new Folio simply appears, never animated
        } catch {
            self.error = "“\((path as NSString).lastPathComponent)” could not be added to the Keep: \(error.localizedDescription)"
        }
        await refreshSummaries()
    }

    /// The version set aside that is this very package.
    private func aside(_ projectID: String, at path: String) -> String? {
        let here = ProjectBookmarkStore.standard(path)
        return setAsideWorks.first { w in
            guard w.projectID == projectID else { return false }
            let there = try? Self.withProjectPath(of: w) { $0 }   // it may have been moved since
            return ProjectBookmarkStore.standard(there ?? w.lastPath) == here
        }?.version
    }

    /// SP-314 Q9: this version takes the place of the one in the Keep, which goes to the Trunk. One undo entry.
    func admitInstead(projectID: String, path: String) async {
        guard let kept = committed[projectID] else { return await admit(projectID: projectID, path: path) }   // it has gone meanwhile
        await replace(kept, with: aside(projectID, at: path).map { .resume(id: $0, x: kept.x, y: kept.y) }
                          ?? .admit(projectID: projectID, lastPath: path, x: kept.x, y: kept.y, z: kept.z), undo: "Set Aside").value
        await refreshSummaries()
    }

    /// SP-314 Q10: the version in the Trunk and the one in the Keep change places.
    func resumeInstead(_ id: String) {
        guard let w = work(id), let kept = committed[w.projectID] else { return resume(id) }
        replace(kept, with: .resume(id: w.version ?? id, x: kept.x, y: kept.y), undo: "Resume Production")
    }

    @discardableResult
    private func replace(_ kept: KeepWork, with op: KeepOp, undo name: String) -> Task<Void, Never> {
        if selectedID == kept.id { selectedID = nil }
        withdrawsOnSetAside[kept.version ?? kept.id] = false   // the work's editions stay in the Hall
        return change(.batch([.setAside(kept.projectID), op]), undo: name)
    }

    /// Q7: forgets the work's place on the Keep — never the work on disk. Undoable (SP-248 Q11): the inverse brings it back
    /// exactly where it was.
    func remove(projectID: String) {
        change(.remove(projectID: projectID), undo: "Remove from the Keep")
        cards[projectID] = nil
        folios[projectID] = nil
        ghosts[projectID] = nil
        if selectedID == projectID { selectedID = nil }
    }

    /// SP-296 Q9: the work Set Aside… is asking about (the shell's alert).
    var settingAside: KeepWork?

    /// SP-296 Q9: the work goes to the Trunk; nothing in the project changes. Undo puts it back exactly where it was.
    /// `withdraw`: its Hall editions go with it (`followSetAside`).
    func setAside(projectID: String, withdraw: Bool = false) {
        withdrawsOnSetAside[committed[projectID]?.version ?? projectID] = withdraw
        change(.setAside(projectID), undo: "Set Aside")
        if selectedID == projectID { selectedID = nil }
    }

    /// SP-296 Q9: a told work's Hall editions follow its Set Aside — withdrawn with it when the writer chose so (redo too), shown
    /// again whenever it returns (Resume, or the Keep's undo). So the Keep's undo carries the withdrawal, not the Hall's.
    @ObservationIgnored weak var hall: HallModel?
    @ObservationIgnored private var withdrawsOnSetAside: [String: Bool] = [:]   // version → the writer's choice, this launch
    private func followSetAside(from before: [KeepWork], to after: [KeepWork]) {
        guard let hall else { return }
        let was = Set(before.map(\.id)), now = Set(after.map(\.id))
        for w in after where !was.contains(w.id) && withdrawsOnSetAside[w.id] == true { Task { await hall.setWithdrawn(ofProject: w.projectID, true) } }
        for w in before where !now.contains(w.id) { Task { await hall.setWithdrawn(ofProject: w.projectID, false) } }
    }

    /// SP-296 Q9: Resume Production — from the Trunk back to the Keep's surface.
    func resume(_ id: String) {
        change(.resume(id: work(id)?.version ?? id), undo: "Resume Production")
    }

    /// SP-314 Q10: the version in the Trunk whose Resume Production is asking first — another is in the Keep (the shell's alert).
    var resuming: KeepWork?

    /// Q6: a click selects and brings forward — selection, not an undo entry (SP-248 Q1).
    func select(projectID: String) {
        endAwakening()   // any click ends the Awakening there (R2-Q2)
        selectedID = projectID
        if let c = centre(of: projectID) { stirWeave(at: c) }   // T-0739: a selection, a small disturbance
        let top = works.map(\.z).max() ?? 0
        guard let w = works.first(where: { $0.id == projectID }), w.z < top else { return }
        change(.restack(projectID: projectID, z: top + 1))
    }

    /// T-0717: a drag ends here — the work's new top-left, in logical units. Shown at once (the card never snaps back while
    /// the write is queued); soft bounds keep a quarter of the Folio on the surface (K22.1: no total loss, no bounce). With
    /// the drag's bring-forward and any rummaging, ONE write and one undo entry (SP-248 Q1, Q11).
    func move(projectID: String, x: Double, y: Double) {
        place(projectID, x: x, y: y)
        commit("Move")
    }

    /// Moves a work on screen only, within the soft bounds.
    private func place(_ projectID: String, x: Double, y: Double) {
        guard let w = works.first(where: { $0.id == projectID }) else { return }
        let size = size(of: w)
        let fw = size.width, fh = size.height, keep = min(fw, fh) / 4
        let cx = min(max(x, keep - fw), Self.surfaceWidth - keep)
        let cy = min(max(y, keep - fh), Self.surfaceHeight - keep)
        update(projectID) { $0.x = cx; $0.y = cy }
    }

    /// A drag begins: selected and brought forward on screen; written with the drag when it ends (SP-248 Q1).
    func beginDrag(projectID: String) {
        endAwakening()
        selectedID = projectID
        if let c = centre(of: projectID) { holdWeave(at: c) }   // T-0739: the drag's disturbance, travelling with it
        let top = works.map(\.z).max() ?? 0
        if let w = works.first(where: { $0.id == projectID }), w.z < top { update(projectID) { $0.z = top + 1 } }
    }

    /// SP-248 (T-0724): bumped with every change the Folios should GLIDE to — a push, an undo or redo, Organize, a size set
    /// from a menu. What follows a finger (a drag, a pinch, the slider, ⌥-scroll) never bumps it, so it never lags.
    private(set) var glide = 0

    // MARK: — Rummaging (SP-248 Q5, T-0722)

    /// SP-248 Q5 (user, 2026-11-30): a shake while dragging, the dragged work's top-left now at `at`, pushes each Folio it
    /// overlaps aside in X and Y — NEVER a Z change. EP-066 SP-255 Q1: WHERE each goes is the core's (`scrivi_keep_rummage`),
    /// so Linux pushes alike. On screen at once; written with the drag, one undo entry.
    func rummage(projectID: String, at: CGPoint) {
        guard let w = works.first(where: { $0.id == projectID }) else { return }
        glide += 1
        let size = size(of: w)
        stirWeave(at: CGPoint(x: at.x + size.width / 2, y: at.y + size.height / 2), strength: 1.4)   // T-0739: each shake, another disturbance
        let others = surfaceWorks.filter { $0.id != projectID }.map { o in
            let s = self.size(of: o)
            return KeepSizedWork(projectID: o.projectID, x: o.x, y: o.y, width: s.width, height: s.height)
        }
        let dragged = KeepSizedWork(projectID: projectID, x: at.x, y: at.y, width: size.width, height: size.height)
        guard let moves = try? engine.keepRummage(dragged: dragged, works: others) else { return }
        for m in moves { update(m.projectID) { $0.x = m.x; $0.y = m.y } }
    }

    // MARK: — The Shelf (SP-249, T-0725, T-0726)

    /// Q9: the logical width the collapsed Shelf may cover — kept clear by Organize.
    nonisolated static let shelfReserve = 128.0

    // Drag-and-drop with the Shelf (T-0726). The view reports where the Shelf and its spines are, in the "keep" space.
    @ObservationIgnored var shelfFrame: CGRect = .zero
    @ObservationIgnored var spineFrames: [String: CGRect] = [:]
    @ObservationIgnored var gapFrame: CGRect?
    @ObservationIgnored var draggingSpine: String?
    /// Where a dragged work would land on the Shelf (the gap shows there); nil: not over the Shelf.
    var shelfDropIndex: Int?
    /// The Shelf opened because a drag reached it — it closes again when the drag leaves or lands (Q14).
    @ObservationIgnored var shelfExpandedByDrag = false
    /// A Folio being dragged — drawn above the Shelf, so it never disappears under it.
    var draggingFolio: String?

    /// The Shelf slot at `p` ("keep" space): before a spine's left half, after its right; on the gap, the gap; elsewhere on
    /// the Shelf, the current slot or the end. nil when `p` is not on the Shelf.
    func shelfSlot(at p: CGPoint) -> Int? {
        guard shelfFrame.contains(p) else { return nil }
        if let g = gapFrame, g.contains(p), let i = shelfDropIndex { return i }
        for (i, id) in shelf.enumerated() { if let f = spineFrames[id], f.contains(p) { return p.x < f.midX ? i : i + 1 } }
        return shelfDropIndex ?? shelf.count
    }

    /// A drag over the Shelf: it opens and shows the gap; off it again, it closes (if the drag opened it).
    func dragOverShelf(at p: CGPoint?) {
        let slot = p.flatMap(shelfSlot)
        if slot != shelfDropIndex { shelfDropIndex = slot }
        if slot != nil, !shelfExpanded { shelfExpanded = true; shelfExpandedByDrag = true }
        if slot == nil, shelfExpandedByDrag { shelfExpanded = false; shelfExpandedByDrag = false }
    }

    /// A drag ends: the Shelf closes if the drag opened it.
    func endShelfDrag() {
        shelfDropIndex = nil
        gapFrame = nil
        draggingSpine = nil
        if shelfExpandedByDrag { shelfExpanded = false; shelfExpandedByDrag = false }
    }

    /// Q2: onto the Shelf at `index` (0 = the front). Its Keep place and scale stay for its return. From a drag, the
    /// dragged Folio's own move is dropped (it goes to the Shelf, not there) and any pushes on the way ride in the entry.
    func placeOnShelf(projectID: String, at index: Int = 0) {
        guard works.contains(where: { $0.id == projectID }), !shelf.contains(projectID) else { return }
        revert(projectID: projectID)
        if selectedID == projectID { selectedID = nil }
        let at = min(max(index, 0), shelf.count)
        glide += 1
        shelf.insert(projectID, at: at)
        commit("Place on Shelf", with: [.shelve(projectID: projectID, index: at)])
    }

    /// Q3: back onto the Keep, in front, at its old scale — where it was, or with its top-left at `at`. Its growth while
    /// shelved then plays (AC-K21).
    @discardableResult
    func returnToKeep(projectID: String, at: CGPoint? = nil) -> Task<Void, Never>? {
        guard shelf.contains(projectID) else { return nil }
        glide += 1
        shelf.removeAll { $0 == projectID }
        update(projectID) { $0.z = (works.map(\.z).max() ?? 0) + 1 }
        if let at { place(projectID, x: at.x, y: at.y) }
        selectedID = projectID
        let written = commit("Return to the Keep", with: [.unshelve(projectID: projectID)])
        return Task { await written?.value; await refreshSummaries() }
    }

    /// Q4: a shelved work to slot `index`.
    func reorderShelf(projectID: String, to index: Int) {
        guard let from = shelf.firstIndex(of: projectID) else { return }
        let to = min(max(index, 0), shelf.count - 1)
        guard to != from else { return }
        glide += 1
        shelf.remove(at: from)
        shelf.insert(projectID, at: to)
        change(.reorderShelf(projectID: projectID, index: to), undo: "Reorder the Shelf")
    }

    /// Q11: Arrange by… — rewrites the Shelf's order, one entry; manual moves after it are kept. Unread works go last.
    func arrangeShelf(by order: ShelfOrder, descending: Bool) {
        func key(_ w: KeepWork) -> String? {
            guard case .ready(let s) = cards[w.id] else { return nil }
            switch order {
            case .title: return s.title
            case .lastModified: return s.modifiedAt
            case .dateShelved: return w.shelvedAt ?? ""
            case .extent: return String(format: "%012d", s.wordCount)
            case .form: return String(LiteraryForm.allCases.firstIndex { $0.rawValue == s.form } ?? 0)
            case .penName: return s.penName ?? ""
            }
        }
        let keyed = shelfWorks.map { ($0.projectID, key($0)) }
        let known = keyed.filter { $0.1 != nil }.sorted {
            let c = $0.1!.localizedStandardCompare($1.1!)
            return descending ? c == .orderedDescending : c == .orderedAscending
        }
        let target = known.map(\.0) + keyed.filter { $0.1 == nil }.map(\.0)
        guard target != shelf else { return }
        glide += 1
        shelf = target
        change(.batch(target.enumerated().map { .reorderShelf(projectID: $1, index: $0) }), undo: "Arrange the Shelf")
    }

    /// Q5: the Shelf's side — a preference, not an undo entry.
    func setShelfSide(_ side: String) {
        guard side != shelfSide else { return }
        shelfSide = side
        change(.setShelfSide(side))
    }

    // MARK: — Scale and Z (SP-247 Q9, T-0721)

    nonisolated static let minScale = 0.25, maxScale = 4.0   // the core's range (KeepTunables)

    /// Scales a work about its centre, on screen only — a pinch or a run of ⌥-scroll notches; `commit` writes it.
    func scaleLocally(projectID: String, to scale: Double) {
        guard let w = works.first(where: { $0.id == projectID }) else { return }
        let s = min(max(scale, Self.minScale), Self.maxScale)
        let old = size(of: w), new = CGSize(width: old.width * s / w.scale, height: old.height * s / w.scale)
        update(projectID) { $0.scale = s; $0.x += (old.width - new.width) / 2; $0.y += (old.height - new.height) / 2 }
    }

    /// Adjust Size… and Restore Default Size: scaled about its centre and written, one entry.
    func setScale(projectID: String, to scale: Double) {
        glide += 1
        scaleLocally(projectID: projectID, to: scale)
        commit("Change Size")
    }

    /// Q3: ⌥-scroll over a work — each notch ×1.1 (÷1.1 down); a run of notches is one entry, 0.5 s after the last.
    func scroll(projectID: String, notches: Double) {
        guard let w = works.first(where: { $0.id == projectID }) else { return }
        scaleLocally(projectID: projectID, to: w.scale * pow(1.1, notches))
        scrollRun?.cancel()
        scrollRun = Task { [weak self] in
            try? await Task.sleep(for: Self.scrollRunEnd)
            guard !Task.isCancelled else { return }
            self?.commit("Change Size")
        }
    }
    nonisolated static let scrollRunEnd = Duration.milliseconds(500)
    private(set) var scrollRun: Task<Void, Never>?

    /// The topmost work on the surface at a logical point (⌥-scroll scales the Folio under the pointer).
    func work(at p: CGPoint) -> KeepWork? {
        surfaceWorks.last { CGRect(x: $0.x, y: $0.y, width: size(of: $0).width, height: size(of: $0).height).contains(p) }
    }

    func bringToFront(projectID: String) {
        update(projectID) { $0.z = (works.map(\.z).max() ?? 0) + 1 }
        commit("Bring to Front")
    }

    func sendToBack(projectID: String) {
        update(projectID) { $0.z = (works.map(\.z).min() ?? 0) - 1 }
        commit("Send to Back")
    }

    /// Puts what the screen shows back to what the core holds (Adjust Size… cancelled).
    func revert(projectID: String) {
        if let i = works.firstIndex(where: { $0.id == projectID }), let c = committed[projectID] { works[i] = c }
    }

    /// Writes what a gesture changed on screen — each work's Z, scale and place against what the core holds — as ONE op and
    /// one undo entry (Q11). Nothing changed, nothing written.
    @discardableResult
    func commit(_ name: String, with extra: [KeepOp] = []) -> Task<Void, Never>? {
        var ops: [KeepOp] = []
        for w in works {
            guard let c = committed[w.id] else { continue }
            if w.z != c.z { ops.append(.restack(projectID: w.projectID, z: w.z)) }
            if w.scale != c.scale { ops.append(.scale(projectID: w.projectID, scale: w.scale)) }
            if w.x != c.x || w.y != c.y { ops.append(.move(projectID: w.projectID, x: w.x, y: w.y)) }
            committed[w.id] = w
        }
        ops += extra   // a gesture's own op — onto or off the Shelf — rides with what it changed on the way
        guard !ops.isEmpty else { return nil }
        return change(ops.count == 1 ? ops[0] : .batch(ops), undo: name)
    }

    private func update(_ projectID: String, _ body: (inout KeepWork) -> Void) {
        guard let i = works.firstIndex(where: { $0.id == projectID }) else { return }
        var w = works[i]   // a copy: `body` may read `works`
        body(&w)
        works[i] = w
    }

    /// What the core holds — what a gesture shown on screen is written against.
    private var committed: [String: KeepWork] = [:]

    /// T-0716: strews every work on the surface afresh (the core's Organize, with its defaults; S4 adds the options). One
    /// undo entry, so it no longer asks (SP-248).
    func organize(_ options: OrganizeOptions = .current) async {
        let sized = surfaceWorks.map { w in
            let size = size(of: w)
            var k = KeepSizedWork(projectID: w.projectID, width: size.width, height: size.height)
            if case .ready(let s) = cards[w.id] {   // what Organize… orders and groups by (T-0727)
                k.title = s.title; k.created = s.createdAt; k.lastModified = s.modifiedAt; k.form = s.form
                k.penName = s.penName; k.extent = Double(s.wordCount)
            }
            return k
        }
        guard !sized.isEmpty else { return }
        var input = KeepOrganizeInput(works: sized)
        input.order = options.order.rawValue; input.descending = options.descending
        input.group = options.group.rawValue; input.spacing = options.spacing.rawValue
        // Q9: clear of the Shelf's strip, which lies over the Keep's edge.
        input.surface = .init(width: Self.surfaceWidth - Self.shelfReserve, height: Self.surfaceHeight)
        let dx = shelfSide == "left" ? Self.shelfReserve : 0
        let engine = engine
        do {
            let positions = try await Task.detached { try engine.keepOrganize(input) }.value
            glide += 1
            await change(.batch(positions.map { .move(projectID: $0.projectID, x: $0.x + dx, y: $0.y) }), undo: "Organize").value
        } catch {
            self.error = "The Keep could not be organized: \(error.localizedDescription)"
        }
    }

    // MARK: — Spatial undo (SP-247 Q11, SP-248 T-0723)

    /// The Keep's undo stack: its window's own `UndoManager`, set by the surface. Holds the core's inverses; never persisted.
    @ObservationIgnored weak var undoManager: UndoManager? { didSet { undoVersion += 1 } }
    /// Bumped whenever the stack changes, so the menus' Undo / Redo items redraw (an `UndoManager` is not observable).
    private(set) var undoVersion = 0

    /// One entry. Its op — the inverse of what it undoes — is known only once the core has applied that, so the entry is
    /// registered at once and filled when the write lands (a later undo waits for it: writes run in order).
    @MainActor private final class UndoEntry { var op: KeepOp? }
    /// The entries on the stack: an `UndoManager` does not retain its targets.
    private var entries: [ObjectIdentifier: UndoEntry] = [:]

    private func record(_ name: String) -> UndoEntry? {
        guard let um = undoManager else { return nil }
        let e = UndoEntry()
        um.beginUndoGrouping()
        um.registerUndo(withTarget: e) { [weak self] e in self?.replay(e, name) }
        um.setActionName(name)
        um.endUndoGrouping()
        entries[ObjectIdentifier(e)] = e
        undoVersion += 1
        return e
    }

    /// Undo (or redo): applies the entry's op, registering ITS inverse as the redo (or the undo again). Q2: one the core
    /// refuses changes nothing, says so, and is dropped.
    private func replay(_ e: UndoEntry, _ name: String) {
        entries[ObjectIdentifier(e)] = nil   // popped
        undoVersion += 1
        write({ e.op }, entry: record(name), failure: nil)
    }

    private func drop(_ e: UndoEntry?) {
        guard let e else { return }
        undoManager?.removeAllActions(withTarget: e)
        entries[ObjectIdentifier(e)] = nil
        undoVersion += 1
    }

    private var lastChange: Task<Void, Never>?

    @discardableResult
    private func change(_ op: KeepOp, undo name: String? = nil, glides: Bool = true) -> Task<Void, Never> {
        write({ op }, entry: name.flatMap(record), failure: "The Keep could not be changed", glides: glides)
    }

    /// Every write to `keep.json` runs OFF the main thread, in the order made (a click never touches disk on the main thread).
    /// `failure` nil = an undo or redo.
    @discardableResult
    private func write(_ op: @escaping @MainActor () -> KeepOp?, entry: UndoEntry?, failure: String?,
                       glides: Bool = true) -> Task<Void, Never> {
        let previous = lastChange, engine = engine, root = appSupportRoot
        let task = Task { [weak self] in
            await previous?.value
            guard let self else { return }
            guard let op = op() else { self.drop(entry); self.error = "That can no longer be undone."; return }
            let r = await Task.detached { Result { try engine.keepApplyUndoable(appSupportRoot: root, op) } }.value
            switch r {
            case .success(let (state, inverse)):
                entry?.op = inverse
                if glides { self.glide += 1 }   // the core's state arrives after any finger has let go: glide to it
                let asideBefore = self.setAsideWorks
                self.apply(state)
                self.followSetAside(from: asideBefore, to: self.setAsideWorks)
                let returned = self.works.contains { self.cards[$0.id] == nil }   // an undone Remove
                if returned { await self.refreshSummaries() }
            case .failure(let e):
                self.drop(entry)
                self.error = failure.map { "\($0): \(e.localizedDescription)" } ?? "That can no longer be undone."
            }
        }
        lastChange = task
        return task
    }

    /// What the core holds becomes what is shown — except a work with a change on screen not yet committed (an ⌥-scroll run, a
    /// drag's bring-forward), which keeps it whatever write lands meanwhile. T-0753 (SP-256 Q7): an undo landing mid-run threw
    /// the size away (found on Linux in SP-255, reproduced here by `undoDuringScrollRun`).
    private func apply(_ state: KeepState) {
        let now = state.works + state.trunk
        let inHand = Dictionary(works.filter { w in committed[w.id].map { $0 != w } ?? false }.map { ($0.id, $0) },
                                uniquingKeysWith: { a, _ in a })
        // The bookmarks first: whatever is read next must reach each version's own package.
        ProjectBookmarkStore.follow(
            entered: state.works.filter { w in !committed.isEmpty && committed[w.projectID]?.version != w.version },
            stayed: state.works.filter { w in committed[w.projectID].map { $0.version == w.version && $0.lastPath == w.lastPath } ?? false },
            resting: state.trunk.filter { w in now.count { $0.projectID == w.projectID } == 1 })
        rekey(now)
        works = now.map { w in inHand[w.id].flatMap { $0.version == w.version ? $0 : nil } ?? w }
        shelf = state.shelf
        shelfSide = state.shelfSide
        committed = Dictionary(uniqueKeysWithValues: now.map { ($0.id, $0) })
    }

    /// SP-314: a version that changes lists changes its key: what was read of it goes with it, and nothing of another version's
    /// stays under it.
    private func rekey(_ now: [KeepWork]) {
        let keyOf = Dictionary(committed.values.map { ($0.version ?? $0.id, $0.id) }, uniquingKeysWith: { a, _ in a })
        var from: [String: String?] = [:]   // its new key → the one until now; nil when it has just come
        for w in now where keyOf[w.version ?? w.id] != w.id { from.updateValue(keyOf[w.version ?? w.id], forKey: w.id) }
        guard !from.isEmpty else { return }
        func move<T>(_ held: inout [String: T]) {
            let was = held
            for (new, old) in from { held[new] = nil; if let old { held[old] = nil } }
            for (new, old) in from { if let old, let had = was[old] { held[new] = had } }
        }
        for (new, old) in from { for key in [new, old].compactMap(\.self) { growth.removeValue(forKey: key)?.cancel(); drawingIn[key] = nil } }
        move(&cards); move(&folios); move(&ghosts); move(&spines); move(&art)
        let tried = glyphTried
        for (new, old) in from { glyphTried.remove(new); if let old { glyphTried.remove(old) } }
        for (new, old) in from { if let old, tried.contains(old) { glyphTried.insert(new) } }
    }
}

/// SP-247 Q10: a shake while dragging — three direction reversals, on either axis, within 0.6 s. Fed the drag's translation.
struct ShakeDetector {
    nonisolated static let reversals = 3, window = 0.6, minStep = 2.0   // minStep: points; smaller steps are jitter
    private var last: CGPoint?
    private var dx = 0, dy = 0   // the direction last moved on each axis: -1, 0, 1
    private var turns: [Date] = []

    /// True when this sample completes a shake (and starts counting afresh).
    mutating func feed(_ p: CGPoint, at t: Date) -> Bool {
        defer { last = p }
        guard let last else { return false }
        var turned = false
        func step(_ d: Double, _ dir: inout Int) {
            guard abs(d) >= Self.minStep else { return }
            let s = d > 0 ? 1 : -1
            if dir == -s { turned = true }
            dir = s
        }
        step(p.x - last.x, &dx)
        step(p.y - last.y, &dy)
        guard turned else { return false }
        turns = turns.filter { t.timeIntervalSince($0) <= Self.window } + [t]
        guard turns.count >= Self.reversals else { return false }
        turns = []
        return true
    }
}

/// SP-249 Q7 (T-0727): Organize…'s choices, remembered on this device. Defaults: today's arrangement.
/// SP-250 R3: the style a new glyph is drawn in — the writer's choice in Inkwyn Settings ▸ Keep, or Any (one at random).
enum ArtworkStyle: String, CaseIterable, Identifiable, Sendable {
    case any, mixed, kanji, rune
    var id: String { rawValue }
    var name: String {
        switch self { case .any: "Any"; case .mixed: "Mixed"; case .kanji: "Kanji"; case .rune: "Rune" }
    }
    var coreValue: String? { self == .any ? nil : rawValue }
}

struct OrganizeOptions: Codable, Equatable, Sendable {
    enum Order: String, Codable, CaseIterable, Identifiable, Sendable {
        case none, title, lastModified, created, extent
        var id: Self { self }
        var label: String {
            switch self {
            case .none: "None"; case .title: "Title"; case .lastModified: "Last Modified"; case .created: "Created"
            case .extent: "Extent (words)"
            }
        }
    }
    enum Group: String, Codable, CaseIterable, Identifiable, Sendable {
        case none, form, penName
        var id: Self { self }
        var label: String { switch self { case .none: "None"; case .form: "Form"; case .penName: "Pen Name" } }
    }
    enum Spacing: String, Codable, CaseIterable, Identifiable, Sendable {
        case compact, balanced, spacious
        var id: Self { self }
        var label: String { rawValue.capitalized }
    }
    var order = Order.none, descending = false, group = Group.none, spacing = Spacing.balanced

    private static let key = "scrivi.keep.organize.v1"
    static var current: OrganizeOptions {
        get { UserDefaults.standard.data(forKey: key).flatMap { try? JSONDecoder().decode(Self.self, from: $0) } ?? .init() }
        set { UserDefaults.standard.set(try? JSONEncoder().encode(newValue), forKey: key) }
    }
}

/// SP-249 Q11: what Arrange the Shelf by… orders by.
enum ShelfOrder: String, CaseIterable, Identifiable, Sendable {
    case title, lastModified, dateShelved, extent, form, penName
    var id: Self { self }
    var label: String {
        switch self {
        case .title: "Title"; case .lastModified: "Last Modified"; case .dateShelved: "Date Shelved"
        case .extent: "Extent (words)"; case .form: "Form"; case .penName: "Pen Name"
        }
    }
}

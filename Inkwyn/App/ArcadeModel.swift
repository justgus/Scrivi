import Foundation
#if os(iOS)
import UIKit
#endif

// EP-064 S2 (SP-268): the Arcade — the works the writer collects, in arches. Rulings: docs/Sprints/Sprint-SP-268.md.
//   Q2 — an arch is a Collection or one work standing alone; a work in no Collection always has one.
//   Q3, Q4 — the arches are the core's (`arcade.json`); one gesture is one core call and one Undo, across the Collections too.
//   Q7–Q9 — drag Move / Copy / Cancel, convergence, New Collection…, a command for every gesture.
//   Q12 — Remove from the Arcade and Delete Collection ask nothing; each is one Undo.
//   Q13 — Organize… and Find… in the core. Q14 — the Arcade's own undo stack; its Weave seeded by its works.

/// One appearance of a work: in an arch (a Collection, or its own). A Collection's plate is `work == nil`.
struct ArcadeOccurrence: Hashable, Identifiable {
    let arch: String
    let work: String?
    var id: String { arch + "|" + (work ?? "") }
}

/// Q7: a drop that asks Move / Copy / Cancel before anything changes.
struct ArcadeDropChoice: Identifiable, Equatable {
    let work: String
    let from: String          // the arch it was dragged from
    enum Target: Equatable { case collection(String, index: Int), space(index: Int) }
    let target: Target
    var id: String { work + "→" + "\(target)" }
}

/// Q7, Q8: a Collection waiting for its name — from converging two works, from New Collection…, or from Move/Copy to a new one.
struct ArcadeNaming: Identifiable, Equatable {
    enum Origin: Equatable {
        case converge(target: String, dragged: String)
        case selection([ArcadeOccurrence])
        case moveTo(ArcadeOccurrence, copy: Bool)
    }
    let origin: Origin
    let suggested: String
    var id: String { "\(origin)" }
}

/// Q9: Rename… and Describe….
struct ArcadeCollectionEdit: Identifiable, Equatable {
    enum Field { case name, description }
    let collection: ArcadeCollection
    let field: Field
    var id: String { collection.collectionID + "\(field)" }
}

/// Q10: a file Add a Work… is reading.
struct ArcadeAdmission: Identifiable, Equatable {
    let url: URL
    var id: URL { url }
}

@Observable @MainActor final class ArcadeModel: WeaveSource {

    private(set) var works: [CollectedWork] = []
    private(set) var arrangement = ArcadeArrangement()
    var error: String?
    /// Q12: "Removed. Undo" — shown briefly after a removal or a deletion.
    var notice: String?

    /// The chosen occurrences — one by a click, more by ⌘- or ⇧-click (Q8), or Select on iPad and iPhone.
    var selection: [ArcadeOccurrence] = []
    /// iPad and iPhone: Select is on — a tap adds or removes.
    var selecting = false
    /// Q7: what is being dragged — a work where it appears, or a Collection's plate.
    var dragging: ArcadeOccurrence?
    var dropChoice: ArcadeDropChoice?
    var naming: ArcadeNaming?
    var editing: ArcadeCollectionEdit?
    /// Q10: the files chosen, read one sheet at a time.
    var picking = false
    var admitting: ArcadeAdmission?
    private var queue: [URL] = []
    /// Q11: Get Info….
    var informing: CollectedWork?
    var organizing = false
    /// Q13: Find….
    var finding = false
    var query = ""
    private(set) var matches: [ArcadeMatch] = []
    private(set) var matchIndex = 0
    var scrollTarget: String?

    private let engine: ScriviEngine
    let appSupportRoot: String

    init(engine: ScriviEngine, appSupportRoot: String) {
        self.engine = engine
        self.appSupportRoot = appSupportRoot
    }

    func load() async {
        let engine = engine, root = appSupportRoot
        do {
            (works, arrangement) = try await Task.detached {
                (try engine.arcadeList(appSupportRoot: root), try engine.arcadeArrangement(appSupportRoot: root))
            }.value
            selection.removeAll { o in !arrangement.arches.contains { $0.id == o.arch } }
            error = nil
        } catch {
            self.error = "The Arcade could not be read: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }

    func work(_ id: String?) -> CollectedWork? { works.first { $0.collectedID == id } }

    var collections: [ArcadeCollection] {
        arrangement.arches.compactMap { if case .collection(let c) = $0 { c } else { nil } }
    }

    func collection(_ id: String) -> ArcadeCollection? { collections.first { $0.collectionID == id } }

    func archIndex(_ id: String) -> Int? { arrangement.arches.firstIndex { $0.id == id } }

    /// Whether `work` has an arch of its own.
    func standsAlone(_ work: String) -> Bool { archIndex(work) != nil }

    func isSelected(_ o: ArcadeOccurrence) -> Bool { selection.contains(o) }

    /// A click: chooses `o` alone; with `extend` (⌘ or ⇧, or Select on iPad and iPhone) adds or removes it.
    func select(_ o: ArcadeOccurrence, extend: Bool = false) {
        if extend || selecting {
            if let i = selection.firstIndex(of: o) { selection.remove(at: i) } else { selection.append(o) }
        } else {
            selection = [o]
        }
        stirWeave(at: o.id)
    }

    // MARK: — Add a Work… (Q10)

    /// The files chosen: each read in its own sheet, in turn.
    func admit(_ urls: [URL]) {
        queue.append(contentsOf: urls)
        if admitting == nil { next() }
    }

    /// The sheet closed: the next file, if any.
    func next() {
        admitting = queue.isEmpty ? nil : ArcadeAdmission(url: queue.removeFirst())
    }

    /// After an admission: read again, the new work chosen in its arch at the front.
    func admitted(_ work: CollectedWork) async {
        await load()
        selection = [ArcadeOccurrence(arch: work.collectedID, work: work.collectedID)]
        scrollTarget = work.collectedID
    }

    // MARK: — Get Info… (Q11): not on the undo stack — its History is the record

    func update(_ id: String, patch: [String: JSONValue]) async throws {
        guard !patch.isEmpty else { return }
        let engine = engine, root = appSupportRoot
        let w = try await Task.detached { try engine.arcadeUpdate(appSupportRoot: root, collectedID: id, patch: patch) }.value
        replace(w)
    }

    func setCover(_ id: String, _ choice: ArcadeCoverChoice) async throws {
        let engine = engine, root = appSupportRoot
        let w = try await Task.detached { try engine.arcadeSetCover(appSupportRoot: root, collectedID: id, choice) }.value
        replace(w)
    }

    func history(_ id: String) async -> [ArcadeHistoryEntry] {
        let engine = engine, root = appSupportRoot
        return (try? await Task.detached { try engine.arcadeHistory(appSupportRoot: root, objectID: id) }.value) ?? []
    }

    private func replace(_ w: CollectedWork) {
        if let i = works.firstIndex(where: { $0.collectedID == w.collectedID }) { works[i] = w }
        if informing?.collectedID == w.collectedID { informing = w }
    }

    // MARK: — Arranging (Q7–Q9, Q12)

    /// Q7: a work dropped into a Collection's arch at `index` (among its members): reorders within its own Collection; from
    /// anywhere else, asks Move / Copy / Cancel.
    func drop(_ work: String, from: String, into collection: String, at index: Int) {
        guard let c = self.collection(collection) else { return }
        if from == collection {
            guard let i = c.members.firstIndex(of: work) else { return }
            let to = index > i ? index - 1 : index
            guard to != i else { return }
            change(.collection(.reorder(collection: collection, work: work, index: to)), undo: "Reorder")
        } else if !c.members.contains(work) {
            dropChoice = ArcadeDropChoice(work: work, from: from, target: .collection(collection, index: index))
        }
    }

    /// Q7: dropped between arches (`index` among them): an arch of its own there — asked first when it came from a Collection.
    func drop(_ work: String, from: String, atSpace index: Int) {
        if from == work {   // its own arch: the arch moves
            place(work, at: index)
        } else {
            dropChoice = ArcadeDropChoice(work: work, from: from, target: .space(index: index))
        }
    }

    /// Q7: Move or Copy, as chosen.
    func resolve(_ choice: ArcadeDropChoice, copy: Bool) {
        let w = choice.work, from = choice.from
        let fromCollection = from != w
        switch choice.target {
        case .collection(let to, let index):
            if fromCollection {
                change(.collection(copy ? .copy(to: to, work: w, index: index) : .move(from: from, to: to, work: w, index: index)),
                       undo: copy ? "Copy to Collection" : "Move to Collection")
            } else {
                let add = ArcadeArrangeOp.collection(.add(collection: to, work: w, index: index))
                change(copy ? add : .batch([add, .unstand(work: w)]), undo: copy ? "Copy to Collection" : "Move to Collection")
            }
        case .space(let index):
            let stand = ArcadeArrangeOp.standAlone(work: w, index: adjusted(index, moving: w))
            change(copy ? stand : .batch([stand, .collection(.removeMember(collection: from, work: w))]),
                   undo: copy ? "Copy to Its Own Arch" : "Move to Its Own Arch")
        }
    }

    /// Q7: a standalone work dropped onto another standalone work asks for a Collection's name.
    func converge(_ dragged: String, onto target: String) {
        guard dragged != target else { return }
        naming = ArcadeNaming(origin: .converge(target: target, dragged: dragged), suggested: work(target)?.title ?? "")
    }

    /// Q7, Q8, Q9: the name given; the Collection is made as its origin says — one Undo.
    func name(_ n: ArcadeNaming, _ name: String, description: String = "") {
        let name = name.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !name.isEmpty else { return }
        switch n.origin {
        case .converge(let target, let dragged):
            change(.batch([.collection(.create(name: name, description: description, members: [target, dragged], createdBy: createdBy),
                                       index: archIndex(target)),
                           .unstand(work: target), .unstand(work: dragged)]), undo: "New Collection")
        case .selection(let picked):
            var members: [String] = []
            for o in picked { if let w = o.work, !members.contains(w) { members.append(w) } }
            let at = picked.first.flatMap { archIndex($0.arch) }
            // Q8: a work standing alone moves in; one selected inside another Collection is copied.
            let unstands = picked.compactMap { o -> ArcadeArrangeOp? in o.work == o.arch ? o.work.map { .unstand(work: $0) } : nil }
            change(.batch([.collection(.create(name: name, description: description, members: members, createdBy: createdBy), index: at)]
                          + unstands), undo: "New Collection")
            selection = []
        case .moveTo(let o, let copy):
            guard let w = o.work else { return }
            var ops: [ArcadeArrangeOp] = [.collection(.create(name: name, description: description, members: [w], createdBy: createdBy),
                                                      index: archIndex(o.arch).map { $0 + 1 })]
            if !copy { ops.append(o.arch == w ? .unstand(work: w) : .collection(.removeMember(collection: o.arch, work: w))) }
            change(.batch(ops), undo: copy ? "Copy to New Collection" : "Move to New Collection")
        }
    }

    /// Q9: Move to Collection ▸ / Copy to Collection ▸ an existing one (at its end).
    func send(_ o: ArcadeOccurrence, to collection: String, copy: Bool) {
        guard let w = o.work, let c = self.collection(collection), !c.members.contains(w) else { return }
        resolve(ArcadeDropChoice(work: w, from: o.arch, target: .collection(collection, index: c.members.count)), copy: copy)
    }

    /// Q9: Stand Alone — an arch of its own, after the one it is in.
    func standAlone(_ o: ArcadeOccurrence) {
        guard let w = o.work, !standsAlone(w) else { return }
        change(.standAlone(work: w, index: archIndex(o.arch).map { $0 + 1 }), undo: "Stand Alone")
    }

    /// Q9: Remove from Collection — the work stays collected (an arch of its own if it is in no other).
    func removeFromCollection(_ o: ArcadeOccurrence) {
        guard let w = o.work, o.arch != w else { return }
        change(.collection(.removeMember(collection: o.arch, work: w)), undo: "Remove from Collection")
    }

    /// Q9: Move Earlier / Later — a member within its Collection, or an arch among the arches.
    func nudge(_ o: ArcadeOccurrence, by: Int) {
        if let w = o.work, o.arch != w, let c = collection(o.arch), let i = c.members.firstIndex(of: w) {
            let to = i + by
            guard to >= 0, to < c.members.count else { return }
            change(.collection(.reorder(collection: o.arch, work: w, index: to)), undo: by < 0 ? "Move Earlier" : "Move Later")
        } else if let i = archIndex(o.arch) {
            let to = i + by
            guard to >= 0, to < arrangement.arches.count else { return }
            change(.place(arch: o.arch, index: to), undo: by < 0 ? "Move Earlier" : "Move Later")
        }
    }

    /// Q7: an arch to `index` among the arches (its place before it is taken out).
    func place(_ arch: String, at index: Int) {
        guard let from = archIndex(arch) else { return }
        let to = adjusted(index, moving: arch)
        guard to != from else { return }
        change(.place(arch: arch, index: to), undo: "Move")
    }

    func edit(_ e: ArcadeCollectionEdit, _ text: String) {
        switch e.field {
        case .name:
            let name = text.trimmingCharacters(in: .whitespacesAndNewlines)
            guard !name.isEmpty, name != e.collection.name else { return }
            change(.collection(.rename(collection: e.collection.collectionID, name: name)), undo: "Rename Collection")
        case .description:
            guard text != e.collection.description else { return }
            change(.collection(.describe(collection: e.collection.collectionID, description: text)), undo: "Describe Collection")
        }
    }

    /// Q12: its works stay; any left in no arch take its place.
    func deleteCollection(_ id: String) {
        selection.removeAll { $0.arch == id }
        change(.collection(.delete(collection: id)), undo: "Delete Collection", notice: "Collection deleted.")
    }

    /// Q12: the work leaves the Arcade and every Collection; one Undo puts it back where it was.
    func remove(_ work: String) {
        selection.removeAll { $0.work == work }
        let arches = arrangement.arches.map(\.id), spacing = arrangement.spacing
        enqueue([.remove(work, arches: arches, spacing: spacing)], entry: record("Remove from the Arcade"),
                failure: "It could not be removed", notice: "Removed from the Arcade.")
    }

    /// Q13: the arches' order and the spacing, one Undo.
    func organize(key: String, ascending: Bool, spacing: String) {
        var ops: [ArcadeArrangeOp] = [.organize(key: key, ascending: ascending)]
        if spacing != arrangement.spacing { ops.append(.setSpacing(spacing)) }
        change(.batch(ops), undo: "Organize")
    }

    /// Settings ▸ Arcade: the spacing alone — a setting, not on the undo stack.
    func setSpacing(_ spacing: String) {
        guard spacing != arrangement.spacing else { return }
        enqueue([.arrange(.setSpacing(spacing))], entry: nil, failure: "The spacing could not be changed")
    }

    /// Who makes a Collection (S1 Q10: ownership): the identity in use.
    var createdBy = ""

    /// `index` among the arches, as the core reads it once `moving` is taken out of them.
    private func adjusted(_ index: Int, moving: String) -> Int {
        guard let from = archIndex(moving), from < index else { return index }
        return index - 1
    }

    // MARK: — Find… (Q13)

    private var findTask: Task<Void, Never>?

    func runFind() {
        findTask?.cancel()
        let q = query, engine = engine, root = appSupportRoot
        guard !q.trimmingCharacters(in: .whitespaces).isEmpty else { matches = []; matchIndex = 0; return }
        findTask = Task { [weak self] in
            let found = await Task.detached { (try? engine.arcadeFind(appSupportRoot: root, query: q)) ?? [] }.value
            guard let self, !Task.isCancelled else { return }
            self.matches = found
            self.matchIndex = 0
            if !found.isEmpty { self.stepToMatch() }
        }
    }

    func step(_ by: Int) {
        guard !matches.isEmpty else { return }
        matchIndex = (matchIndex + by + matches.count) % matches.count
        stepToMatch()
    }

    private func stepToMatch() {
        guard matchIndex < matches.count else { return }
        let m = matches[matchIndex]
        selection = [ArcadeOccurrence(arch: m.arch, work: m.work.isEmpty ? nil : m.work)]
        scrollTarget = m.arch
    }

    /// Whether `o` recedes: Find… has words and `o` is not a match (a Collection's plate: none of its occurrences match).
    func recedes(_ o: ArcadeOccurrence) -> Bool {
        guard finding, !query.trimmingCharacters(in: .whitespaces).isEmpty else { return false }
        if let w = o.work { return !matches.contains { $0.arch == o.arch && $0.work == w } }
        return !matches.contains { $0.arch == o.arch }
    }

    func endFind() {
        findTask?.cancel()
        finding = false
        query = ""
        matches = []
        matchIndex = 0
    }

    // MARK: — The Ground (Q14): the Weave, seeded by the works shown

    nonisolated static let weaveActivityKey = "scrivi.arcade.weave.activity.v1"
    nonisolated static let weaveDensityKey = "scrivi.arcade.weave.density.v1"
    nonisolated static let weaveResponsivenessKey = "scrivi.arcade.weave.responsiveness.v1"
    /// Rest: in Settings with the sky (S8); read now so the Weave already honours it.
    nonisolated static let restKey = "scrivi.arcade.rest.v1"
    nonisolated static let groundSpace = "arcade.ground"

    static var weaveDensity: String {
        if let d = UserDefaults.standard.string(forKey: weaveDensityKey), !d.isEmpty { return d }
        #if os(iOS)
        return UIDevice.current.userInterfaceIdiom == .phone ? "sparse" : "normal"
        #else
        return "normal"
        #endif
    }

    private(set) var weave: KeepWeave?
    private(set) var previousWeave: KeepWeave?
    private(set) var weaveChangedAt: Date?
    private(set) var weaveRecomposing = false
    private(set) var weaveTouches: [KeepModel.WeaveTouch] = []
    @ObservationIgnored var coverCentres: [String: CGPoint] = [:]
    @ObservationIgnored var coverWidth: CGFloat = 120
    private var groundKey = ""

    var groundInputs: String { Self.weaveDensity + "|" + works.map(\.collectedID).sorted().joined(separator: ",") }

    func refreshGround() {
        let key = groundInputs
        guard key != groundKey else { return }
        groundKey = key
        let next = works.isEmpty ? nil : try? engine.keepWeave(membership: works.map(\.collectedID), density: Self.weaveDensity)
        if weave != nil {   // a change: the old Weave fades as the new one comes, as the Hall's
            previousWeave = weave
            weaveChangedAt = Date()
            weaveRecomposing = true
            Task { [weak self] in
                try? await Task.sleep(for: .seconds(KeepModel.groundRecomposeDuration + 0.1))
                guard let self, let at = self.weaveChangedAt, Date().timeIntervalSince(at) >= KeepModel.groundRecomposeDuration else { return }
                self.weaveRecomposing = false
                self.previousWeave = nil
            }
        }
        weave = next
    }

    private var weaveResponds: Bool {
        !KeepModel.reduceMotion && UserDefaults.standard.string(forKey: Self.weaveResponsivenessKey) != WeaveResponsiveness.off.rawValue
    }

    func stirWeave(at cover: String, strength: Double = 1) {
        guard weaveResponds, let c = coverCentres[cover] else { return }
        let now = Date()
        weaveTouches.removeAll { $0.ended(now) }
        weaveTouches.append(KeepModel.WeaveTouch(at: c, start: now, strength: strength, held: false))
        settleWeave(after: KeepModel.WeaveTouch.span)
    }

    func holdWeave(at cover: String) {
        guard weaveResponds, let c = coverCentres[cover] else { return }
        if let i = weaveTouches.firstIndex(where: { $0.held }) {
            if weaveTouches[i].at == c { return }
            releaseWeave()
        }
        weaveTouches.append(KeepModel.WeaveTouch(at: c, start: Date(), strength: 1, held: true))
    }

    func releaseWeave() {
        guard let i = weaveTouches.firstIndex(where: { $0.held }) else { return }
        weaveTouches[i].held = false
        weaveTouches[i].released = Date()
        settleWeave(after: KeepModel.WeaveTouch.relax)
    }

    private func settleWeave(after: Double) {
        Task { [weak self] in
            try? await Task.sleep(for: .seconds(after + 0.05))
            guard let self else { return }
            let now = Date()
            self.weaveTouches.removeAll { $0.ended(now) }
        }
    }

    // MARK: — The Arcade's own undo stack (Q14)

    /// One step of a change: an arrangement op, or a work leaving or returning (its inverse is the other, and the arches back).
    enum Step: Sendable {
        case arrange(ArcadeArrangeOp)
        case remove(String, arches: [String], spacing: String)
        case restore(String)
    }

    /// Never the window's (the Keep's) nor the Hall's. Never persisted.
    let undoManager: UndoManager = { let u = UndoManager(); u.groupsByEvent = false; return u }()
    private(set) var undoVersion = 0

    @MainActor private final class UndoEntry { var steps: [Step]? }
    private var entries: [ObjectIdentifier: UndoEntry] = [:]
    private var lastChange: Task<Void, Never>?

    private func record(_ name: String) -> UndoEntry {
        let e = UndoEntry()
        undoManager.beginUndoGrouping()
        undoManager.registerUndo(withTarget: e) { [weak self] e in self?.replay(e, name) }
        undoManager.setActionName(name)
        undoManager.endUndoGrouping()
        entries[ObjectIdentifier(e)] = e
        undoVersion += 1
        return e
    }

    private func replay(_ e: UndoEntry, _ name: String) {
        entries[ObjectIdentifier(e)] = nil
        undoVersion += 1
        guard let steps = e.steps else { error = "That can no longer be undone."; return }
        enqueue(steps, entry: record(name), failure: nil)
    }

    private func drop(_ e: UndoEntry?) {
        guard let e else { return }
        undoManager.removeAllActions(withTarget: e)
        entries[ObjectIdentifier(e)] = nil
        undoVersion += 1
    }

    private func change(_ op: ArcadeArrangeOp, undo name: String, notice: String? = nil) {
        enqueue([.arrange(op)], entry: record(name), failure: "The Arcade could not be arranged", notice: notice)
    }

    /// Every change runs off the main thread, in the order made; the steps' inverses, in reverse, are its undo.
    /// `failure` nil: an undo or redo.
    private func enqueue(_ steps: [Step], entry: UndoEntry?, failure: String?, notice: String? = nil) {
        let previous = lastChange, engine = engine, root = appSupportRoot
        lastChange = Task { [weak self] in
            await previous?.value
            guard let self else { return }
            let r = await Task.detached { () -> Result<([Step], ArcadeArrangement?), Error> in
                Result {
                    var inverses: [Step] = []
                    var latest: ArcadeArrangement?
                    for step in steps {
                        switch step {
                        case .arrange(let op):
                            let (a, inverse, _) = try engine.arcadeArrange(appSupportRoot: root, op)
                            latest = a
                            inverses.insert(.arrange(inverse), at: 0)
                        case .remove(let id, let arches, let spacing):
                            try engine.arcadeRemove(appSupportRoot: root, collectedID: id)
                            inverses.insert(contentsOf: [.restore(id), .arrange(.restore(arches: arches, spacing: spacing))], at: 0)
                        case .restore(let id):
                            try engine.arcadeRestore(appSupportRoot: root, collectedID: id)
                            let a = try engine.arcadeArrangement(appSupportRoot: root)
                            inverses.insert(.remove(id, arches: a.arches.map(\.id), spacing: a.spacing), at: 0)
                        }
                    }
                    return (inverses, latest)
                }
            }.value
            switch r {
            case .success(let (inverses, latest)):
                entry?.steps = inverses
                if steps.contains(where: { if case .arrange = $0 { false } else { true } }) || latest == nil {
                    await self.load()
                } else if let latest {
                    self.arrangement = latest
                }
                if let notice { self.show(notice) }
                if self.finding { self.runFind() }
            case .failure(let e):
                self.drop(entry)
                self.error = failure.map { "\($0): \((e as? ScriviError)?.message ?? e.localizedDescription)" } ?? "That can no longer be undone."
                await self.load()
            }
        }
    }

    private func show(_ text: String) {
        notice = text
        Task { [weak self] in
            try? await Task.sleep(for: .seconds(6))
            if self?.notice == text { self?.notice = nil }
        }
    }

    /// Tests: waits for every change made so far.
    func settle() async { await lastChange?.value }

    /// A generated cover's design, from its seed — the same every time.
    @ObservationIgnored private var designs: [String: ArtworkDesign?] = [:]

    func design(_ seed: String) -> ArtworkDesign? {
        if let d = designs[seed] { return d }
        let d = try? engine.artworkGenerate(seed: seed, avoid: [], style: nil)
        designs[seed] = d
        return d
    }

    // MARK: — Pure

    /// What VoiceOver reads for a work.
    nonisolated static func spokenLabel(_ w: CollectedWork, in collection: String?) -> String {
        let by = (w.contributors ?? []).filter { $0.role == "author" }.map(\.name)
        let byline = by.isEmpty ? "" : ", by " + ListFormatter.localizedString(byJoining: by)
        return w.title + byline + (collection.map { ", in \($0)" } ?? "") + (w.protected ? ", protected" : "")
    }

    /// The cover's proportions (width ÷ height), from the image or 2:3 for a generated one — never cropped to portrait (AC-A07).
    nonisolated static func aspect(_ w: CollectedWork) -> CGFloat {
        guard let cw = w.cover.width, let ch = w.cover.height, cw > 0, ch > 0 else { return 2.0 / 3.0 }
        return min(max(CGFloat(cw) / CGFloat(ch), 0.5), 1.6)
    }
}

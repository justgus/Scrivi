import Foundation
#if os(iOS)
import UIKit
#endif

// EP-063 S2 (SP-261): the Hall — the editions the writer has told, by pen name. Rulings: docs/Sprints/Sprint-SP-261.md.
//   Q1 — a tab per pen name, the menu's order with the default first; a coauthored edition is the same object in each tab.
//   Q2 — "Uncredited", last, only while it holds an edition; an author with no pen-name ID joins a pen name whose name matches.
//   Q3 — newest Tell first; no reordering, Groups or search until S4.
// EP-063 S4 (SP-264): the tabs and their arrangement are the core's (`hall.json`, Q2–Q4); drag, named Groups, Organize…, Find…
//   and the Hall's own undo stack (Q11) are kept here. Rulings: docs/Sprints/Sprint-SP-264.md.
//   Q4 — Tell is quiet: a short confirmation, no navigation.
//   Q5 — the reader's place stays on this device (UserDefaults, by edition ID); a character position since SP-262.

/// One of the Hall's tabs: a pen name (by its stable ID), its grid as the core arranged it, and its editions in that order.
struct HallTab: Identifiable, Equatable {
    static let uncreditedID = "uncredited"
    let id: String
    let name: String
    let items: [HallItem]
    let editions: [Edition]
}

/// SP-264 Q6: Group with… — the edition (or Group) being grouped, and with what; the name is asked before anything changes.
struct GroupingRequest: Identifiable, Equatable {
    let tab: String
    let dragged: String   // an edition ID
    var target: String?   // an edition or Group ID; nil: Group with… lets the writer choose
    var id: String { dragged + "→" + (target ?? "") }
}

/// SP-264 Q8: Rename Group….
struct GroupRename: Identifiable, Equatable {
    let tab: String
    let group: String
    let name: String
    var id: String { group }
}

/// SP-263: the file Add a Completed Work… is admitting.
struct AdmissionSource: Identifiable, Equatable {
    let url: URL
    var id: URL { url }
}

/// What Tell this Story… preserves: a work, wherever it was asked from (the Keep, the Shelf, the File menu, the Hall).
struct TellTarget: Identifiable, Equatable {
    let work: KeepWork
    var id: String { work.projectID }
}

@Observable @MainActor final class HallModel {

    private(set) var editions: [Edition] = []
    /// The last failure to read the Hall (shown on its surface; never silent).
    var error: String?
    /// The pen-name tab shown (its ID); nil = the one `hall.json` remembers (Q14), else the first.
    var tabID: String?
    /// SP-264: the core's arrangement of every tab.
    private(set) var arrangement = HallArrangement()
    /// Q7: the cell being dragged (its ID), for the drop targets to judge.
    var dragging: String?
    /// Q5: the Groups opened in place (this session only).
    var openGroups: Set<String> = []
    /// Q6: a Group with… or a drop onto a cover, waiting for its name.
    var grouping: GroupingRequest?
    /// Q8: Rename Group….
    var renaming: GroupRename?
    /// Q9: Organize… is showing.
    var organizing = false
    /// Q10: Find… — the field shown, the words, the matches (edition IDs in grid order), the one stepped to.
    var finding = false
    var query = ""
    private(set) var matches: [String] = []
    private(set) var matchIndex = 0
    /// Q10: the cell the grid scrolls to.
    var scrollTarget: String?
    /// The cover chosen, for the destination menu's Read this Work and Return to Production… (Q10).
    var selectedID: String?
    /// Q8: the Hall's Tell a Story list of the Keep's works.
    var choosingWork = false
    /// Q4: a Tell asked from the Keep or the Shelf — its sheet is the Keep window's.
    var tellTarget: TellTarget?
    /// iPad and iPhone: the edition being read (a sheet; the Mac opens a window — Q5, Q9).
    var reading: Edition?
    /// T-0777: editions identical to the one told before them — offered for removal from the destination menu.
    private(set) var duplicates: [EditionDuplicate] = []
    /// T-0777: Remove Duplicate Editions… is asking.
    var confirmingCollapse = false
    /// SP-262 Q8: Literary Information… is showing this edition.
    var informing: Edition?
    /// SP-262 Q9: Edition History… is showing this edition's work.
    var historyOf: Edition?
    /// SP-263 Q2: Add a Completed Work… — the file chosen, its sheet showing.
    var admitting: AdmissionSource?
    /// SP-263 Q4: iPad and iPhone — a copy of an admitted PDF in Quick Look.
    var lookingAt: URL?

    private let engine: ScriviEngine
    private let appSupportRoot: String

    init(engine: ScriviEngine, appSupportRoot: String) {
        self.engine = engine
        self.appSupportRoot = appSupportRoot
    }

    /// Reads every edition (the Bibliography World is made on first use). Off the main thread.
    func load() async {
        let engine = engine, root = appSupportRoot
        do {
            (editions, duplicates, arrangement) = try await Task.detached {
                (try engine.bibliographyListEditions(appSupportRoot: root).editions,
                 try engine.bibliographyFindDuplicateEditions(appSupportRoot: root),
                 try engine.hallGet(appSupportRoot: root))
            }.value
            error = nil
        } catch {
            self.error = "The Hall could not be read: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }

    func edition(_ id: String?) -> Edition? { editions.first { $0.editionID == id } }

    /// Tells `work` (Q4). On success the Hall is read again; a failure is thrown, leaving no cover. Returns whether nothing
    /// had changed since its last edition, so none was made (T-0777).
    func tell(_ work: KeepWork) async throws -> Bool {
        let engine = engine, root = appSupportRoot
        let told = try await Task.detached {
            try KeepModel.withProjectPath(of: work) { try engine.bibliographyTell(appSupportRoot: root, projectRootPath: $0) }
        }.value
        await load()
        return told.unchanged
    }

    /// T-0777: deletes the duplicates found at the last load (the core removes only what is still a duplicate).
    func collapseDuplicates() async {
        let engine = engine, root = appSupportRoot, ids = duplicates.map(\.editionID)
        do {
            try await Task.detached { _ = try engine.bibliographyCollapseDuplicateEditions(appSupportRoot: root, editionIDs: ids) }.value
            selectedID = nil
        } catch {
            self.error = "The duplicates could not be removed: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
        await load()
    }

    /// The text and its record, for Read this Work.
    func read(_ editionID: String) async throws -> EditionWithText {
        let engine = engine, root = appSupportRoot
        return try await Task.detached { try engine.bibliographyGetEdition(appSupportRoot: root, editionID: editionID) }.value
    }

    // MARK: — The arrangement (SP-264)

    /// The tabs as the core arranged them, each with its editions.
    var tabs: [HallTab] {
        let byID = Dictionary(editions.map { ($0.editionID, $0) }, uniquingKeysWith: { a, _ in a })
        return arrangement.tabs.map { t in
            HallTab(id: t.id, name: t.name, items: t.items, editions: t.items.flatMap(\.editionIDs).compactMap { byID[$0] })
        }
    }

    /// The tab shown: the one chosen, else the one remembered (Q14), else the first.
    var shownTab: HallTab? {
        let all = tabs
        return all.first { $0.id == (tabID ?? arrangement.shownTab) } ?? all.first
    }

    /// Q14: shows `tab` and remembers it on this device (not an undoable change).
    func show(_ tab: String) {
        tabID = tab
        selectedID = nil
        endFind()
        write({ .showTab(tab) }, entry: nil, failure: "The Hall could not remember the tab")
    }

    // MARK: — The Ground (SP-265, T-0791)

    nonisolated static let treeProminenceKey = "scrivi.hall.tree.prominence.v1"
    nonisolated static let treeDetailKey = "scrivi.hall.tree.detail.v1"
    nonisolated static let hemisphereKey = "scrivi.hall.hemisphere.v1"
    nonisolated static let weaveActivityKey = "scrivi.hall.weave.activity.v1"
    nonisolated static let weaveDensityKey = "scrivi.hall.weave.density.v1"
    nonisolated static let restKey = "scrivi.hall.rest.v1"

    /// Q4: Botanical Detail — the setting, else the device's default (as the Keep's complexity: the iPhone one step simpler).
    static var treeDetail: String {
        if let d = UserDefaults.standard.string(forKey: treeDetailKey), !d.isEmpty { return d }
        #if os(iOS)
        return UIDevice.current.userInterfaceIdiom == .phone ? "simple" : "balanced"
        #else
        return "balanced"
        #endif
    }

    /// Q9: the Weave's density — the setting, else the device's default (as the Keep's: the iPhone one step sparser).
    static var weaveDensity: String {
        if let d = UserDefaults.standard.string(forKey: weaveDensityKey), !d.isEmpty { return d }
        #if os(iOS)
        return UIDevice.current.userInterfaceIdiom == .phone ? "sparse" : "normal"
        #else
        return "normal"
        #endif
    }

    /// Q3: the shown tab's tree — none for Uncredited. Q9: its Weave, seeded by its edition IDs (the Keep's engine, its own
    /// membership); the one before it while a change recomposes.
    private(set) var tree: HallTree?
    private(set) var weave: KeepWeave?
    private(set) var previousWeave: KeepWeave?
    private(set) var weaveChangedAt: Date?
    private(set) var weaveRecomposing = false
    private var groundKey = ""
    private var trees: [String: HallTree] = [:]   // by pen name and detail: a tab change back is free

    /// What the Ground depends on: the shown tab, its editions, the detail and the density.
    var groundInputs: String {
        let tab = shownTab
        return [tab?.id ?? "", Self.treeDetail, Self.weaveDensity, (tab?.editions.map(\.editionID) ?? []).sorted().joined(separator: ",")]
            .joined(separator: "|")
    }

    func refreshGround() {
        let key = groundInputs
        guard key != groundKey else { return }
        groundKey = key
        let tab = shownTab, detail = Self.treeDetail
        if let id = tab?.id, id != HallTab.uncreditedID {
            let k = id + "|" + detail
            if trees[k] == nil { trees[k] = try? engine.hallTree(penNameID: id, detail: detail) }
            tree = trees[k]
        } else {
            tree = nil
        }
        let next = tab.flatMap { try? engine.keepWeave(membership: $0.editions.map(\.editionID), density: Self.weaveDensity) }
        if weave != nil {   // a change: the old Weave fades as the new one comes (~1.2 s, as the Keep's)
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

    /// Q6, Q12: the season at `date` (local time), or at `SCRIVI_HALL_DATE` when it is set and well formed.
    func season(at date: Date, hemisphere: String) -> HallSeason? {
        if let test = ProcessInfo.processInfo.environment["SCRIVI_HALL_DATE"],
           let s = try? engine.hallSeason(date: test, hemisphere: hemisphere) { return s }
        return try? engine.hallSeason(date: Self.localStamp(date), hemisphere: hemisphere)
    }

    /// The device's local date and time as the core's season reads it: `YYYY-MM-DDTHH:MM:SS` — Gregorian whatever the writer's
    /// calendar (a Buddhist or Japanese year would put the season in the wrong year's length).
    nonisolated static func localStamp(_ date: Date, timeZone: TimeZone = .current) -> String {
        var calendar = Calendar(identifier: .gregorian)
        calendar.timeZone = timeZone
        let c = calendar.dateComponents([.year, .month, .day, .hour, .minute, .second], from: date)
        return String(format: "%04d-%02d-%02dT%02d:%02d:%02d", c.year ?? 0, c.month ?? 1, c.day ?? 1, c.hour ?? 0, c.minute ?? 0, c.second ?? 0)
    }

    /// The top-level index of `item` in `tab`, or nil.
    func index(of item: String, in tab: HallTab) -> Int? { tab.items.firstIndex { $0.id == item } }

    /// The Group `edition` belongs to in `tab`, if any.
    func group(of edition: String, in tab: HallTab) -> HallItem? {
        tab.items.first { if case .group(_, _, let m) = $0 { m.contains(edition) } else { false } }
    }

    /// Q7, Q8: moves a top-level cell to `index` (its place once taken out).
    func move(_ item: String, to index: Int, in tab: HallTab) {
        guard let from = self.index(of: item, in: tab), index != from, index >= 0, index < tab.items.count else { return }
        change(.reorder(tab: tab.id, item: item, index: index), undo: "Move")
    }

    /// Q8: Move Earlier / Move Later.
    func nudge(_ item: String, by: Int, in tab: HallTab) {
        guard let from = index(of: item, in: tab) else { return }
        move(item, to: from + by, in: tab)
    }

    /// Q6: makes the Group (or, onto a Group, adds to it and takes the name given) — one undo step.
    func makeGroup(_ request: GroupingRequest, name: String) {
        guard let target = request.target, let tab = tabs.first(where: { $0.id == request.tab }) else { return }
        let name = name.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !name.isEmpty else { return }
        if case .group(let g, let old, _)? = tab.items.first(where: { $0.id == target }) {
            var ops: [HallOp] = [.addToGroup(tab: tab.id, group: g, edition: request.dragged, index: nil)]
            if name != old { ops.append(.renameGroup(tab: tab.id, group: g, name: name)) }
            change(.batch(ops), undo: "Add to Group")
        } else {
            change(.group(tab: tab.id, name: name, members: [target, request.dragged]), undo: "Group")
        }
    }

    /// Q7, Q8: takes `edition` out of its Group, to `index` among the tab's cells (after its Group by default).
    func removeFromGroup(_ edition: String, in tab: HallTab, at index: Int? = nil) {
        guard let g = group(of: edition, in: tab), let at = self.index(of: g.id, in: tab) else { return }
        change(.removeFromGroup(tab: tab.id, edition: edition, index: index ?? at + 1), undo: "Remove from Group")
    }

    func ungroup(_ group: String, in tab: HallTab) {
        openGroups.remove(group)
        change(.ungroup(tab: tab.id, group: group), undo: "Ungroup")
    }

    func rename(_ r: GroupRename, to name: String) {
        let name = name.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !name.isEmpty, name != r.name else { return }
        change(.renameGroup(tab: r.tab, group: r.group, name: name), undo: "Rename Group")
    }

    /// Q9: the shown tab's order and the spacing, one undo step.
    func organize(_ tab: HallTab, key: String, ascending: Bool, spacing: String) {
        var ops: [HallOp] = [.organize(tab: tab.id, key: key, ascending: ascending)]
        if spacing != arrangement.spacing { ops.append(.setSpacing(spacing)) }
        change(.batch(ops), undo: "Organize")
    }

    func toggleOpen(_ group: String) {
        if openGroups.contains(group) { openGroups.remove(group) } else { openGroups.insert(group) }
    }

    // MARK: — Find… (Q10)

    private var findTask: Task<Void, Never>?

    /// Asks the core which of the shown tab's editions match the words; nothing moves.
    func runFind() {
        findTask?.cancel()
        let q = query, engine = engine, root = appSupportRoot
        guard let tab = shownTab?.id, !q.trimmingCharacters(in: .whitespaces).isEmpty else { matches = []; matchIndex = 0; return }
        findTask = Task { [weak self] in
            let found = await Task.detached { (try? engine.hallFind(appSupportRoot: root, tabID: tab, query: q)) ?? [] }.value
            guard let self, !Task.isCancelled else { return }
            self.matches = found
            self.matchIndex = 0
            if !found.isEmpty { self.stepToMatch() }
        }
    }

    /// Return, ⌘G (1) and ⇧⌘G (-1): the next or previous match, scrolled to and chosen — its Group, while that is closed.
    func step(_ by: Int) {
        guard !matches.isEmpty else { return }
        matchIndex = (matchIndex + by + matches.count) % matches.count
        stepToMatch()
    }

    private func stepToMatch() {
        guard let tab = shownTab, matchIndex < matches.count else { return }
        let id = matches[matchIndex]
        let cell = group(of: id, in: tab).map { openGroups.contains($0.id) ? id : $0.id } ?? id
        selectedID = cell
        scrollTarget = cell
    }

    /// Whether `item` (a cell) recedes: Find… is showing words, and neither it nor any of its members match.
    func recedes(_ item: HallItem) -> Bool {
        guard finding, !query.trimmingCharacters(in: .whitespaces).isEmpty else { return false }
        return !item.editionIDs.contains { matches.contains($0) }
    }

    func endFind() {
        findTask?.cancel()
        finding = false
        query = ""
        matches = []
        matchIndex = 0
    }

    // MARK: — The Hall's own undo stack (Q11)

    /// Never the window's: the Keep's moves stay on the Keep's stack, the Hall's here (finding 3). Never persisted.
    let undoManager: UndoManager = { let u = UndoManager(); u.groupsByEvent = false; return u }()
    /// Bumped whenever the stack changes, so the menus' Undo / Redo items redraw.
    private(set) var undoVersion = 0

    /// One entry; its op — the inverse — is filled when the core has applied what it undoes.
    @MainActor private final class UndoEntry { var op: HallOp? }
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
        write({ e.op }, entry: record(name), failure: nil)
    }

    private func drop(_ e: UndoEntry?) {
        guard let e else { return }
        undoManager.removeAllActions(withTarget: e)
        entries[ObjectIdentifier(e)] = nil
        undoVersion += 1
    }

    private func change(_ op: HallOp, undo name: String) {
        write({ op }, entry: record(name), failure: "The Hall could not be arranged")
    }

    /// Every write to `hall.json` runs off the main thread, in the order made. `failure` nil: an undo or redo.
    private func write(_ op: @escaping @MainActor () -> HallOp?, entry: UndoEntry?, failure: String?) {
        let previous = lastChange, engine = engine, root = appSupportRoot
        lastChange = Task { [weak self] in
            await previous?.value
            guard let self else { return }
            guard let op = op() else { self.drop(entry); self.error = "That can no longer be undone."; return }
            let r = await Task.detached { Result { try engine.hallApply(appSupportRoot: root, op) } }.value
            switch r {
            case .success(let (hall, inverse)):
                entry?.op = inverse
                self.arrangement = hall
                if self.finding { self.runFind() }
            case .failure(let e):
                self.drop(entry)
                self.error = failure.map { "\($0): \((e as? ScriviError)?.message ?? e.localizedDescription)" } ?? "That can no longer be undone."
            }
        }
    }

    /// Tests: waits for every write made so far.
    func settle() async { await lastChange?.value }

    // MARK: — Pure (tested in HallModelTests)

    /// Q5, SP-262 Q2: where this device keeps an edition's reading place — the character the reader's page begins at, so a
    /// resized window or a rotated iPad opens on the same text. (v1 kept a scroll fraction; it is not read.)
    nonisolated static func readerPlaceKey(editionID: String) -> String { "scrivi.hall.readerPlace.v2.\(editionID)" }

    nonisolated static func readerPlace(editionID: String, defaults: UserDefaults = .standard) -> Int {
        max(defaults.integer(forKey: readerPlaceKey(editionID: editionID)), 0)
    }

    nonisolated static func setReaderPlace(_ location: Int, editionID: String, defaults: UserDefaults = .standard) {
        defaults.set(max(location, 0), forKey: readerPlaceKey(editionID: editionID))
    }

    /// Q7: Return to Production… is offered only while this device can find the edition's project.
    nonisolated static func canReturn(to edition: Edition) -> Bool {
        guard let id = edition.workProjectID, let r = ProjectBookmarkStore.resolve(projectID: id) else { return false }
        defer { if r.didStartAccess { r.url.stopAccessingSecurityScopedResource() } }
        return FileManager.default.fileExists(atPath: r.url.path(percentEncoded: false))
    }

    /// Q10: what VoiceOver reads for a cover.
    nonisolated static func spokenLabel(_ e: Edition) -> String {
        let title = e.displayName.isEmpty ? "Untitled" : e.displayName
        let by = e.authors.isEmpty ? "" : ", by " + ListFormatter.localizedString(byJoining: e.authors.map(\.displayName))
        return "\(title)\(editionLabel(e).map { ", \($0)" } ?? "")\(by), \(toldVerb(e)) on \(toldDate(e))"
    }

    /// T-0777: what Remove Duplicate Editions… says it will delete, and what each repeats.
    nonisolated static func collapseMessage(_ duplicates: [EditionDuplicate], editions: [Edition]) -> String {
        let lines = duplicates.compactMap { d -> String? in
            guard let e = editions.first(where: { $0.editionID == d.editionID }) else { return nil }
            let title = e.displayName.isEmpty ? "Untitled" : e.displayName
            let original = editions.first { $0.editionID == d.sameAs }.map { " — the same as the one told \(toldDate($0))" } ?? ""
            return "“\(title)”, told \(toldDate(e))\(original)"
        }
        return lines.joined(separator: "\n") + "\n\nEach is the same as an earlier edition, which stays. This cannot be undone."
    }

    /// T-0776: "2nd Edition" from the second on; the first says nothing.
    nonisolated static func editionLabel(_ e: Edition) -> String? {
        e.editionNumber > 1 ? ordinalEdition(e) : nil
    }

    /// SP-262 Q9: the editions of `e`'s work, oldest first.
    nonisolated static func history(of e: Edition, in editions: [Edition]) -> [Edition] {
        editions.filter { $0.workID == e.workID }.sorted { ($0.toldAt, $0.editionID) < ($1.toldAt, $1.editionID) }
    }

    /// SP-262 Q8: "1st Edition" — Literary Information names every edition, the first included.
    nonisolated static func ordinalEdition(_ e: Edition) -> String {
        let f = NumberFormatter()
        f.numberStyle = .ordinal
        return "\(f.string(from: e.editionNumber as NSNumber) ?? "\(e.editionNumber)") Edition"
    }

    /// SP-262 Q7: the form recorded at the Tell, or "Not recorded" for an edition told before it was.
    nonisolated static func formName(_ e: Edition) -> String {
        guard let l = e.literary else { return "Not recorded" }
        return LiteraryForm(rawValue: l.form)?.name ?? l.form
    }

    /// SP-263: an admitted work was not told — it was admitted.
    /// A failure, in the words the core gave it.
    nonisolated static func reason(_ error: Error) -> String {
        if let e = error as? ScriviError {
            switch e.detail {
            case "tooLarge": return "it is larger than Inkwyn keeps (512 MB for a PDF or EPUB, 64 MB for anything it reads)."
            case "legacyDoc": return "it is an old Word document (.doc). Save it as .docx in Word, then add that."
            case "notText": return "it is not text Inkwyn can read."
            default: return e.message
            }
        }
        return error.localizedDescription
    }

    nonisolated static func toldVerb(_ e: Edition) -> String { e.isAdmitted ? "admitted" : "told" }

    /// SP-263 Q3: a PDF or EPUB is kept, not read, so its words are not counted.
    nonisolated static func words(_ e: Edition) -> String { e.isRead ? "\(e.wordCount.formatted()) words" : "Not counted" }

    /// SP-263 Q4: the format an admitted original was in, as the writer names it.
    nonisolated static func formatName(_ format: String?) -> String {
        switch format {
        case "markdown": "Markdown"
        case "text": "Plain text"
        case "docx": "Word document"
        case "scrivener": "Scrivener project"
        case "pdf": "PDF"
        case "epub": "EPUB"
        default: format ?? "Unknown"
        }
    }

    nonisolated static func toldDate(_ e: Edition) -> String {
        guard let d = ISO8601DateFormatter().date(from: e.toldAt) else { return e.toldAt }
        return d.formatted(date: .abbreviated, time: .omitted)
    }
}

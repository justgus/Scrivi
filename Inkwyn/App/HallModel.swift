import Foundation

// EP-063 S2 (SP-261): the Hall — the editions the writer has told, by pen name. Rulings: docs/Sprints/Sprint-SP-261.md.
//   Q1 — a tab per pen name, the menu's order with the default first; a coauthored edition is the same object in each tab.
//   Q2 — "Uncredited", last, only while it holds an edition; an author with no pen-name ID joins a pen name whose name matches.
//   Q3 — newest Tell first; no reordering, Groups or search until S4.
//   Q4 — Tell is quiet: a short confirmation, no navigation.
//   Q5 — the reader's place stays on this device (UserDefaults, by edition ID); a character position since SP-262.

/// One of the Hall's tabs: a pen name (by its stable ID) and the editions that credit it.
struct HallTab: Identifiable, Equatable {
    static let uncreditedID = "uncredited"
    let id: String
    let name: String
    let editions: [Edition]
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
    /// The pen-name tab shown (its ID); nil = the first.
    var tabID: String?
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
            (editions, duplicates) = try await Task.detached {
                (try engine.bibliographyListEditions(appSupportRoot: root).editions,
                 try engine.bibliographyFindDuplicateEditions(appSupportRoot: root))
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

    // MARK: — Pure (tested in HallModelTests)

    /// Q1, Q2: the tabs, from the editions and the pen-name menu. Editions newest first in each (Q3).
    nonisolated static func tabs(editions: [Edition], penNames: PenNames) -> [HallTab] {
        let entries = penNames.entries
        let ordered = entries.filter { $0.name == penNames.default } + entries.filter { $0.name != penNames.default }
        let newest = editions.sorted { ($0.toldAt, $0.editionID) > ($1.toldAt, $1.editionID) }
        var tabs = ordered.map { e in
            HallTab(id: e.id, name: e.name, editions: newest.filter { credits($0, e) })
        }
        let uncredited = newest.filter { ed in !entries.contains { credits(ed, $0) } }
        if !uncredited.isEmpty { tabs.append(HallTab(id: HallTab.uncreditedID, name: "Uncredited", editions: uncredited)) }
        return tabs
    }

    /// Whether `edition` credits `penName`: by its ID, or — for an author the Tell could not match — by its name (Q2).
    nonisolated static func credits(_ edition: Edition, _ penName: PenNameEntry) -> Bool {
        edition.authors.contains { a in
            a.penNameID.map { $0 == penName.id } ?? (a.displayName.trimmingCharacters(in: .whitespaces) == penName.name)
        }
    }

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

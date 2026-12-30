import Foundation
import ImageIO
import UniformTypeIdentifiers
#if os(iOS)
import UIKit
#elseif os(macOS)
import AppKit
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
        case moveTo([ArcadeOccurrence], copy: Bool)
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

/// T-0811 (SP-269 Q16): one file of a bulk add — what its preview found.
struct ArcadeBulkItem: Identifiable, Equatable {
    let url: URL
    var id: URL { url }
    var title: String
    var format: String?
    var already = false
    var isProtected = false
    var problem: String?
}

/// T-0812 (SP-269 Q17): where one Add puts what it brings in.
enum ArcadeBulkTarget: Hashable {
    case ownArches
    case newCollection
    case existing(String)
}

/// T-0811: the files of one Add, in file-name order (numbers as numbers), and the name a new Collection is offered.
struct ArcadeBulk: Identifiable {
    let id = UUID()
    var items: [ArcadeBulkItem]
    let suggestedName: String
    var read = 0
}

/// SP-270 Q14: Export Collection… asking — for this Collection, or (nil) one chosen in the sheet.
struct ArcadeExportRequest: Identifiable {
    let id = UUID()
    let collectionID: String?
}

/// SP-270 Q10: a package read and previewed, waiting for Import or Cancel. Its security scope is held until then.
struct ArcadeImportPending: Identifiable {
    let id = UUID()
    let url: URL
    let preview: ArcadeImportPreview
    let scoped: Bool
}

/// SP-270 Q12: a chosen file that is not the one exported — asked about before it is used.
struct ArcadeAssociateMismatch: Identifiable {
    let id = UUID()
    let work: CollectedWork
    let url: URL
}

@Observable @MainActor final class ArcadeModel: WeaveSource {

    private(set) var works: [CollectedWork] = [] {
        didSet { byID = Dictionary(works.map { ($0.collectedID, $0) }, uniquingKeysWith: { first, _ in first }) }
    }
    @ObservationIgnored private var byID: [String: CollectedWork] = [:]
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
    /// SP-269 Q10: the Collections shown as carousels now (the presenter says so).
    var carousels: Set<String> = []
    /// SP-269 Q9: the work Find… has turned a carousel to, until Find… ends — never saved.
    private(set) var findFront: [String: String] = [:]
    var dropChoice: ArcadeDropChoice?
    var naming: ArcadeNaming?
    var editing: ArcadeCollectionEdit?
    /// Q10: the files chosen, read one sheet at a time.
    var picking = false
    var pickingFolder = false   // Add a Folder…: the picker offers folders only
    func pick(folder: Bool = false) { (pickingFolder, picking) = (folder, true) }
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

    let engine: ScriviEngine
    let appSupportRoot: String
    /// SP-273: the app, for the open projects a mark links into and for following a link back.
    @ObservationIgnored weak var app: AppEnvironment?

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

    /// By index: every cover and its menu asks, on every redraw — a scan of `works` each time stalled the Arcade's arrival for
    /// seconds (SP-296 live pass). Reads `works` so a view asking still observes it.
    func work(_ id: String?) -> CollectedWork? { _ = works; return id.flatMap { byID[$0] } }

    // MARK: — Covers (I-0411, SP-280)

    /// Each cover decoded ONCE, off the main thread, and kept for the launch: a cover's view reads this, never the disk. (It read
    /// its file in its body — every redraw, on the main thread: the first showing froze, and the sky's rise redrew it 30× a second.)
    private(set) var coverArt: [String: CGImage] = [:]
    @ObservationIgnored private var coverLoading = Set<String>()
    /// shortcut: kept for the launch — a cover changed outside this app (the same file rewritten) shows on the next launch; only
    /// `setCover` reads one again.
    /// shortcut: one size for every place a cover is drawn (the largest is a band's ~330 pt, 2× on Retina); a larger view would
    /// want its own decode.
    nonisolated static let coverPixels = 720

    func loadCovers(_ paths: [String]) async {
        let todo = Array(Set(paths).subtracting(coverArt.keys).subtracting(coverLoading))
        guard !todo.isEmpty else { return }
        coverLoading.formUnion(todo)
        let decoded = await HallModel.offPool { () -> [String: CGImage] in
            let options = [kCGImageSourceCreateThumbnailFromImageAlways: true, kCGImageSourceCreateThumbnailWithTransform: true,
                           kCGImageSourceShouldCacheImmediately: true,   // decoded HERE, not when first drawn on the main thread
                           kCGImageSourceThumbnailMaxPixelSize: Self.coverPixels] as CFDictionary
            var out: [String: CGImage] = [:]
            for p in todo {
                out[p] = CGImageSourceCreateWithURL(URL(fileURLWithPath: p) as CFURL, nil)
                    .flatMap { CGImageSourceCreateThumbnailAtIndex($0, 0, options) }
            }
            return out
        }
        coverArt.merge(decoded) { $1 }   // one change for the whole batch
        coverLoading.subtract(todo)
    }

    /// SP-280: read the Arcade and its covers at launch, in the background, so its first showing has nothing left to read.
    func preload() async {
        if works.isEmpty { await load() }
        await loadCovers(works.compactMap(\.coverPath))
    }

    var collections: [ArcadeCollection] {
        arrangement.arches.compactMap { if case .collection(let c) = $0 { c } else { nil } }
    }

    func collection(_ id: String) -> ArcadeCollection? { collections.first { $0.collectionID == id } }

    /// SP-269 Q7, Q9: the work at a Collection's front — Find…'s while it runs, else the one kept.
    func featured(_ collection: String) -> String? { findFront[collection] ?? arrangement.featured[collection] }

    /// SP-269 Q7, Q8: the writer turned a carousel — kept when the turn settles, not on the undo stack.
    func feature(_ collection: String, _ work: String) {
        findFront[collection] = nil
        enqueue([.arrange(.setFeatured(collection: collection, work: work))], entry: nil, failure: "The carousel could not be kept")
    }

    /// SP-269 Q10: a work dropped into a carousel comes to its front, in the same Undo.
    private func fronting(_ op: ArcadeArrangeOp, _ collection: String, _ work: String) -> ArcadeArrangeOp {
        carousels.contains(collection) ? .batch([op, .setFeatured(collection: collection, work: work)]) : op
    }

    func archIndex(_ id: String) -> Int? { arrangement.arches.firstIndex { $0.id == id } }

    /// Whether `work` has an arch of its own.
    func standsAlone(_ work: String) -> Bool { archIndex(work) != nil }

    func isSelected(_ o: ArcadeOccurrence) -> Bool { selection.contains(o) }

    /// I-0397: what a work's menu acts on — the whole selection when the clicked work is in it (the Finder's way), else that work.
    /// A selected Collection is not a work: skipped.
    func actedOn(_ o: ArcadeOccurrence) -> [ArcadeOccurrence] {
        isSelected(o) ? selection.filter { $0.work != nil } : [o]
    }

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

    /// The files chosen (or dropped). One file: its own sheet (Q10). More, or a folder: one sheet for them all (SP-269 Q15, Q19).
    func admit(_ urls: [URL]) {
        let scoped = urls.filter { $0.startAccessingSecurityScopedResource() }
        let files = Self.expand(urls)
        if files.count == 1 && !urls.contains(where: Self.isFolder) {
            scoped.forEach { $0.stopAccessingSecurityScopedResource() }   // the single sheet holds its own
            queue.append(contentsOf: files)
            if admitting == nil { next() }
            return
        }
        guard !files.isEmpty else { scoped.forEach { $0.stopAccessingSecurityScopedResource() }; return }
        bulkScopes += scoped
        let folder = urls.count == 1 && Self.isFolder(urls[0]) ? urls[0].lastPathComponent : ""
        let b = ArcadeBulk(items: files.map { ArcadeBulkItem(url: $0, title: $0.deletingPathExtension().lastPathComponent) },
                           suggestedName: folder)
        bulk = b
        previewBulk(b.id, files)
    }

    // MARK: — Many at once (T-0811, T-0812; SP-269 Q15–Q19)

    /// The bulk sheet.
    var bulk: ArcadeBulk?
    /// "Adding 37 of 214…" while a bulk add runs.
    private(set) var bulkProgress: (done: Int, total: Int)?
    /// Q16: what could not be added, listed when the add ends — never silent.
    var bulkFailures: [String] = []
    private var bulkScopes: [URL] = []
    private var bulkPreview: Task<Void, Never>?
    private var bulkRun: Task<Void, Never>?

    /// Q19: a folder brings every file inside it, sub-folders too, hidden files skipped; a Scrivener project is one work.
    /// In file-name order, numbers counted as numbers (Q17: "Book 2" before "Book 10").
    nonisolated static func expand(_ urls: [URL]) -> [URL] {
        var out: [URL] = []
        for url in urls {
            guard isFolder(url) else { out.append(url); continue }
            let keys: [URLResourceKey] = [.isDirectoryKey, .isPackageKey]
            guard let e = FileManager.default.enumerator(at: url, includingPropertiesForKeys: keys,
                                                         options: [.skipsHiddenFiles, .skipsPackageDescendants]) else { continue }
            for case let f as URL in e {
                if isFolder(f) { continue }
                if isScrivener(f) { e.skipDescendants() }
                out.append(f)
            }
        }
        return out.sorted { $0.path.localizedStandardCompare($1.path) == .orderedAscending }
    }

    /// A folder to look inside — not a Scrivener project, which is a work.
    nonisolated static func isFolder(_ url: URL) -> Bool {
        let v = try? url.resourceValues(forKeys: [.isDirectoryKey, .isPackageKey])
        return v?.isDirectory == true && v?.isPackage != true && !isScrivener(url)
    }

    nonisolated static func isScrivener(_ url: URL) -> Bool { url.pathExtension.lowercased() == "scriv" }

    /// Q16: each file previewed in turn, off the main thread, its row filled in as it is read.
    private func previewBulk(_ id: UUID, _ files: [URL]) {
        bulkPreview?.cancel()
        let engine = engine, root = appSupportRoot
        bulkPreview = Task { [weak self] in
            for (i, url) in files.enumerated() {
                guard !Task.isCancelled else { return }
                let r = await Task.detached { () -> Result<ArcadeAdmitResult, Error> in
                    let read = Self.isPDF(url) ? ArcadePDF.read(url, coverWidth: 64) : nil
                    defer { if let p = read?.coverPath { try? FileManager.default.removeItem(atPath: p) } }
                    return Result { try engine.arcadeAdmit(appSupportRoot: root, sourcePath: url.path(percentEncoded: false),
                                                           pdf: read?.facts, preview: true) }
                }.value
                guard let self, self.bulk?.id == id else { return }
                switch r {
                case .success(let p):
                    if let t = p.title, !t.isEmpty { self.bulk?.items[i].title = t }
                    self.bulk?.items[i].format = p.format
                    self.bulk?.items[i].already = p.alreadyCollected != nil
                    self.bulk?.items[i].isProtected = p.protected == true
                case .failure(let e):
                    self.bulk?.items[i].problem = HallModel.reason(e)
                }
                self.bulk?.read = i + 1
            }
        }
    }

    nonisolated static func isPDF(_ url: URL) -> Bool { UTType(filenameExtension: url.pathExtension)?.conforms(to: .pdf) ?? false }

    /// The bulk sheet cancelled: nothing added.
    func cancelBulk() {
        bulkPreview?.cancel()
        bulk = nil
        endBulkScopes()
    }

    /// Q16, Q17: adds them all in the background, in order; then, if asked, makes or fills one Collection with them — one Undo.
    func addBulk(target: ArcadeBulkTarget, name: String, skipDuplicates: Bool) {
        guard let b = bulk else { return }
        bulkPreview?.cancel()
        bulk = nil
        let urls = b.items.map(\.url), total = b.items.count, engine = engine, root = appSupportRoot
        bulkProgress = (0, total)
        bulkFailures = []
        bulkRun = Task { [weak self] in
            var ids: [String] = []
            var failures: [String] = []
            for (i, url) in urls.enumerated() {
                if Task.isCancelled { break }
                let r = await Task.detached { () -> Result<String, Error> in
                    Result {
                        let read = Self.isPDF(url) ? ArcadePDF.read(url) : nil
                        defer { if let p = read?.coverPath { try? FileManager.default.removeItem(atPath: p) } }
                        let path = url.path(percentEncoded: false)
                        let a = try engine.arcadeAdmit(appSupportRoot: root, sourcePath: path, pdf: read?.facts, coverPath: read?.coverPath)
                        if let w = a.work { return w.collectedID }
                        guard let already = a.alreadyCollected else { throw ScriviError(code: -1, message: "nothing was added") }
                        if skipDuplicates { return already }   // Q17: still what was chosen — it joins the Collection
                        let again = try engine.arcadeAdmit(appSupportRoot: root, sourcePath: path, pdf: read?.facts,
                                                           coverPath: read?.coverPath, force: true)
                        guard let w = again.work else { throw ScriviError(code: -1, message: "nothing was added") }
                        return w.collectedID
                    }
                }.value
                guard let self else { return }
                switch r {
                case .success(let id): if !ids.contains(id) { ids.append(id) }
                case .failure(let e): failures.append("\(url.lastPathComponent): \(HallModel.reason(e))")
                }
                self.bulkProgress = (i + 1, total)
                if (i + 1) % 20 == 0 { await self.load() }   // the arches fill in steps, not once per file
            }
            guard let self else { return }
            await self.load()
            self.place(ids, target: target, name: name)
            self.bulkProgress = nil
            self.bulkFailures = failures
            self.endBulkScopes()
        }
    }

    /// Q16: Stop — those added stay (and still go into the Collection asked for).
    func stopBulk() { bulkRun?.cancel() }

    /// Tests: waits for a bulk add, and the change it makes, to finish.
    func settleBulk() async {
        await bulkRun?.value
        await lastChange?.value
    }

    private func endBulkScopes() {
        bulkScopes.forEach { $0.stopAccessingSecurityScopedResource() }
        bulkScopes = []
    }

    /// Q17: a new Collection of them (in the order added), or an existing one they join; any standing alone moves in.
    private func place(_ ids: [String], target: ArcadeBulkTarget, name: String) {
        guard !ids.isEmpty else { return }
        let standing = Set(arrangement.arches.map(\.id))
        switch target {
        case .ownArches:
            return
        case .newCollection:
            let n = name.trimmingCharacters(in: .whitespacesAndNewlines)
            let named = n.isEmpty ? (work(ids[0])?.title ?? "New Collection") : n
            change(.batch([.collection(.create(name: named, members: ids, createdBy: createdBy), index: 0)]
                          + ids.filter(standing.contains).map { .unstand(work: $0) }), undo: "New Collection")
        case .existing(let c):
            guard let col = collection(c) else { return }
            let adds = ids.filter { !col.members.contains($0) }
            guard !adds.isEmpty else { return }
            change(.batch(adds.map { .collection(.add(collection: c, work: $0)) } + adds.filter(standing.contains).map { .unstand(work: $0) }),
                   undo: "Add to Collection")
        }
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

    // MARK: — Export Collection… and Import Collection… (SP-270)

    var exporting: ArcadeExportRequest?
    /// Q14: the file picker for Import Collection….
    var pickingPackage = false
    var importing: ArcadeImportPending?
    /// "Exporting…" or "Importing…" while one runs (one core call: no Stop).
    private(set) var working: String?
    /// Q12: the missing work Associate a File… is choosing a file for, and a file that turned out to differ.
    var associating: CollectedWork?
    /// I-0398: the picker's own flag — dismissing it must not clear `associating` before its result is read.
    var choosingAssociation = false
    var mismatch: ArcadeAssociateMismatch?

    func associateFile(for w: CollectedWork) {
        associating = w
        choosingAssociation = true
    }

    /// Q5: what Export Collection… with its documents would leave out — protected, and missing here.
    func leftOut(_ c: ArcadeCollection) -> (protected: Int, missing: Int) {
        let ws = c.members.compactMap { work($0) }
        return (ws.filter(\.protected).count, ws.filter { !$0.protected && $0.isMissing }.count)
    }

    /// Writes the package at `path` (the caller asked where). Off the main thread.
    func export(_ collectionID: String, to path: String, history: Bool, documents: Bool) async throws -> ArcadeExportResult {
        let engine = engine, root = appSupportRoot
        working = "Exporting…"
        defer { working = nil }
        return try await Task.detached {
            try engine.arcadeExportCollection(appSupportRoot: root, collectionID: collectionID, destPath: path, history: history,
                                              documents: documents)
        }.value
    }

    /// Q10, Q14: a package chosen or opened — its preview, before anything is written.
    func offerImport(_ url: URL) async {
        let scoped = url.startAccessingSecurityScopedResource()
        let engine = engine, root = appSupportRoot, path = url.path(percentEncoded: false)
        do {
            let preview = try await Task.detached { try engine.arcadeImportPreview(appSupportRoot: root, packagePath: path) }.value
            importing = ArcadeImportPending(url: url, preview: preview, scoped: scoped)
        } catch {
            if scoped { url.stopAccessingSecurityScopedResource() }
            self.error = "“\(url.lastPathComponent)” could not be imported: \(HallModel.reason(error))"
        }
    }

    func cancelImport() {
        if let p = importing, p.scoped { p.url.stopAccessingSecurityScopedResource() }
        importing = nil
    }

    /// Q7, Q9, Q13: a new Collection at the front — one Undo takes it away (its works stay).
    func importPackage(_ p: ArcadeImportPending, copies: Bool) {
        importing = nil
        let engine = engine, root = appSupportRoot, path = p.url.path(percentEncoded: false), by = createdBy
        working = "Importing…"
        let previous = lastChange
        lastChange = Task { [weak self] in   // in the queue with every other change, so an Undo cannot overtake it
            await previous?.value
            let r = await Task.detached {
                Result { try engine.arcadeImportCollection(appSupportRoot: root, packagePath: path, copies: copies, createdBy: by) }
            }.value
            if p.scoped { p.url.stopAccessingSecurityScopedResource() }
            guard let self else { return }
            self.working = nil
            switch r {
            case .success(let done):
                self.record("Import Collection").steps = [.arrange(done.inverse)]
                await self.load()
                self.selection = [ArcadeOccurrence(arch: done.collectionID, work: nil)]
                self.scrollTarget = done.collectionID
            case .failure(let e):
                self.error = "“\(p.url.lastPathComponent)” could not be imported: \(HallModel.reason(e))"
            }
        }
    }

    /// Q12: the file chosen for a missing work. The same file makes it whole; a different one is asked about first.
    func associate(_ w: CollectedWork, _ url: URL, force: Bool = false) async {
        let scoped = url.startAccessingSecurityScopedResource()
        defer { if scoped { url.stopAccessingSecurityScopedResource() } }
        let engine = engine, root = appSupportRoot, id = w.collectedID
        let r = await Task.detached {
            Result {
                let facts = Self.isPDF(url) ? ArcadePDF.read(url, coverWidth: 64) : nil
                defer { if let p = facts?.coverPath { try? FileManager.default.removeItem(atPath: p) } }
                return try engine.arcadeAssociate(appSupportRoot: root, collectedID: id, sourcePath: url.path(percentEncoded: false),
                                                  pdf: facts?.facts, force: force)
            }
        }.value
        switch r {
        case .success(let whole?): replace(whole)
        case .success(nil): mismatch = ArcadeAssociateMismatch(work: w, url: url)
        case .failure(let e): error = "The file could not be used: \(HallModel.reason(e))"
        }
    }

    // MARK: — The Reader (EP-064 S5, SP-271): not on the undo stack — reading is not authoring (Q4)

    /// iPad and iPhone: the Reader shown full screen, one at a time (Q11). The Mac opens windows instead.
    var readerSession: ArcadeReaderSession?
    /// Q13: a protected work asked to be read — the sheet that says why.
    var refused: CollectedWork?
    /// iPad and iPhone: a file handed to Quick Look (an `external` work, or Open in… for any).
    var quickLook: URL?
    @ObservationIgnored private var readingSave: Task<Void, Never>?

    /// Q13: Read (the saved place, or the beginning if unread), Open for Reference, or Restart. Missing: nothing (disabled).
    /// `at`: SP-273 Q6 — open there (a mark) rather than at the saved place.
    func read(_ w: CollectedWork, mode: ArcadeReaderMode = .reading, restart: Bool = false, at: ArcadeLocator? = nil) async {
        guard !w.isMissing else { return }
        if w.protected { refused = w; return }
        #if os(macOS)
        if mode == .reading, !restart, ArcadeReaderWindows.focus(w.collectedID) { return }
        #endif
        await readingSave?.value   // a closing window's last place first
        let engine = engine, root = appSupportRoot, id = w.collectedID
        let r = await Task.detached {
            Result {
                if restart {   // from the beginning, and reading
                    try engine.arcadeSetReading(appSupportRoot: root, collectedID: id, status: "unread")
                    try engine.arcadeSetReading(appSupportRoot: root, collectedID: id, fraction: 0, status: "reading")
                }
                let opened = try engine.arcadeOpen(appSupportRoot: root, collectedID: id)
                return (opened, try engine.arcadeGet(appSupportRoot: root, collectedID: id))
            }
        }.value
        switch r {
        case .success(let (opened, fresh)):
            replace(fresh)
            if opened.kind == "external" { openExternally(URL(fileURLWithPath: opened.path)); return }
            let session = ArcadeReaderSession(work: fresh, opened: opened, mode: mode, model: self, at: at)
            #if os(macOS)
            ArcadeReaderWindows.show(session)
            #else
            readerSession = session
            #endif
        case .failure(let e):
            if (e as? ScriviError)?.detail == "protected" { refused = w; return }
            error = "“\(w.title)” could not be opened: \(HallModel.reason(e))"
        }
    }

    /// The Reader's place, written in order (a later page never overtaken by an earlier one).
    func saveReading(_ id: String, position: ArcadeLocator?, fraction: Double?, status: String? = nil) {
        let engine = engine, root = appSupportRoot, previous = readingSave
        readingSave = Task { [weak self] in
            await previous?.value
            let fresh = await Task.detached { () -> CollectedWork? in
                _ = try? engine.arcadeSetReading(appSupportRoot: root, collectedID: id, position: position, fraction: fraction, status: status)
                return try? engine.arcadeGet(appSupportRoot: root, collectedID: id)
            }.value
            if let fresh { self?.replace(fresh) }
        }
    }

    /// Q13: Mark as Read / Unread — the selection, as every multi-work command (SP-270).
    func mark(_ o: ArcadeOccurrence, read: Bool) {
        var ids: [String] = []
        for w in actedOn(o).compactMap(\.work) where !ids.contains(w) { ids.append(w) }
        for id in ids { saveReading(id, position: nil, fraction: read ? 1 : nil, status: read ? "read" : "unread") }
    }

    #if os(macOS)
    private static var externalNames: [String: String] = [:]
    #endif

    /// Q8, Q13: what Inkwyn does not open itself goes to the system — the default app on the Mac, Quick Look elsewhere.
    func openExternally(_ url: URL) {
        #if os(macOS)
        NSWorkspace.shared.open(url)
        #else
        quickLook = url
        #endif
    }

    /// The menu's name for it: "Open in Preview" on the Mac (its default app), "Quick Look" elsewhere. Asked once per file type:
    /// Launch Services per cover per redraw stalled the Arcade's arrival (SP-296 live pass).
    /// shortcut: a changed default app, or one set for a single file, shows its name on the next launch; the file still opens
    /// in the system's current choice.
    static func externalName(_ w: CollectedWork) -> String {
        #if os(macOS)
        guard let path = w.originalPath else { return "Open in Another App" }
        let type = (path as NSString).pathExtension.lowercased()
        if let name = externalNames[type] { return name }
        let name = NSWorkspace.shared.urlForApplication(toOpen: URL(fileURLWithPath: path)).map {
            "Open in \(FileManager.default.displayName(atPath: $0.path).replacingOccurrences(of: ".app", with: ""))"
        } ?? "Open in Another App"
        externalNames[type] = name
        return name
        #else
        return "Quick Look"
        #endif
    }

    /// Tests: waits for every reading write made so far.
    func settleReading() async { await readingSave?.value }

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
        // I-0411: a new cover is written to the same `cover.<ext>` — the kept decode is stale. Read it again.
        if let p = w.coverPath { coverArt[p] = nil; await loadCovers([p]) }
        replace(w)
    }

    func history(_ id: String) async -> [ArcadeHistoryEntry] {
        let engine = engine, root = appSupportRoot
        return (try? await Task.detached { try engine.arcadeHistory(appSupportRoot: root, objectID: id) }.value) ?? []
    }

    // MARK: — Marks (EP-064 S6, SP-272): synchronous, so the Reader's undo registers as it acts (Q10)

    func marks(_ id: String) -> [ArcadeMark] { (try? engine.arcadeMarks(appSupportRoot: appSupportRoot, collectedID: id)) ?? [] }

    /// One mark op; every open window of the work reloads its marks (Q8).
    func applyMark(_ op: ArcadeMarkOp, work id: String) throws -> (mark: ArcadeMark?, inverse: ArcadeMarkOp) {
        let r = try engine.arcadeMarkApply(appSupportRoot: appSupportRoot, op)
        NotificationCenter.default.post(name: .arcadeMarksChanged, object: id)
        return r
    }

    /// Q11: the shared clustering rule (the timeline's).
    func clusters(_ items: [(id: String, at: Int64)], min: Int64, max: Int64, slices: Int) -> [PositionCluster] {
        (try? engine.clusterPositions(items, min: min, max: max, slices: slices)) ?? []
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
            change(fronting(.collection(.reorder(collection: collection, work: work, index: to)), collection, work), undo: "Reorder")
        } else if !c.members.contains(work) {
            dropChoice = ArcadeDropChoice(work: work, from: from, target: .collection(collection, index: index))
        }
    }

    /// Q7: dropped between arches (`index` among them): an arch of its own there — asked first when it came from a Collection.
    /// I-0414: a chosen cover takes every chosen work — each an arch of its own there, side by side, in the selection's order;
    /// asked Move / Copy only when one of them comes from a Collection.
    func drop(_ work: String, from: String, atSpace index: Int) {
        let picked = actedOn(ArcadeOccurrence(arch: from, work: work)).filter { $0.work != nil }
        if picked.count > 1 {
            if picked.allSatisfy({ $0.arch == $0.work }) {
                change(.batch(spaceOps(picked, at: index, copy: false)), undo: "Move")
                selection = []
            } else {
                dropChoice = ArcadeDropChoice(work: work, from: from, target: .space(index: index))
            }
        } else if from == work {   // its own arch: the arch moves
            place(work, at: index)
        } else {
            dropChoice = ArcadeDropChoice(work: work, from: from, target: .space(index: index))
        }
    }

    /// Q7: Move or Copy, as chosen.
    /// I-0414: a chosen cover dragged into a Collection takes every chosen work with it, in the selection's order, one Undo.
    func resolve(_ choice: ArcadeDropChoice, copy: Bool) {
        if case .space(let index) = choice.target {   // I-0414: between arches, every chosen work
            let picked = actedOn(ArcadeOccurrence(arch: choice.from, work: choice.work)).filter { $0.work != nil }
            if picked.count > 1 {
                change(.batch(spaceOps(picked, at: index, copy: copy)), undo: copy ? "Copy to Its Own Arch" : "Move to Its Own Arch")
                selection = []
                return
            }
        }
        guard case .collection(let to, let index) = choice.target, let c = collection(to) else {
            let (op, name) = dropOp(choice, copy: copy)
            change(op, undo: name)
            return
        }
        var sent: [String] = [], ops: [ArcadeArrangeOp] = [], name = ""
        for p in actedOn(ArcadeOccurrence(arch: choice.from, work: choice.work)) {
            guard let w = p.work, !c.members.contains(w), !sent.contains(w) else { continue }
            let (op, n) = dropOp(ArcadeDropChoice(work: w, from: p.arch, target: .collection(to, index: index + sent.count)), copy: copy)
            ops.append(op); name = n; sent.append(w)
        }
        guard !ops.isEmpty else { return }
        if sent.count > 1, carousels.contains(to) { ops.append(.setFeatured(collection: to, work: choice.work)) }   // the one dragged in front
        change(ops.count == 1 ? ops[0] : .batch(ops), undo: name)
        if sent.count > 1 { selection = [] }
    }

    private func dropOp(_ choice: ArcadeDropChoice, copy: Bool) -> (ArcadeArrangeOp, String) {
        let w = choice.work, from = choice.from
        let fromCollection = from != w
        switch choice.target {
        case .collection(let to, let index):
            let name = copy ? "Copy to Collection" : "Move to Collection"
            if fromCollection {
                return (fronting(.collection(copy ? .copy(to: to, work: w, index: index) : .move(from: from, to: to, work: w, index: index)), to, w), name)
            }
            let add = ArcadeArrangeOp.collection(.add(collection: to, work: w, index: index))
            return (fronting(copy ? add : .batch([add, .unstand(work: w)]), to, w), name)
        case .space(let index):
            let stand = ArcadeArrangeOp.standAlone(work: w, index: adjusted(index, moving: w))
            return (copy ? stand : .batch([stand, .collection(.removeMember(collection: from, work: w))]),
                    copy ? "Copy to Its Own Arch" : "Move to Its Own Arch")
        }
    }

    /// I-0414: chosen works dropped between arches (`index` among the arches as shown) — each an arch of its own, side by side
    /// before the first arch at or after `index` that is not one of them, in the selection's order. Simulated one op at a time,
    /// so every index is the one the core reads (the arch's place among the others, itself taken out).
    private func spaceOps(_ picked: [ArcadeOccurrence], at index: Int, copy: Bool) -> [ArcadeArrangeOp] {
        let chosen = Set(picked.compactMap(\.work))
        var arches = arrangement.arches.map(\.id)
        let anchor = arches.indices.first { $0 >= index && !chosen.contains(arches[$0]) }.map { arches[$0] }
        var ops: [ArcadeArrangeOp] = [], seen: [String] = []
        for p in picked {
            guard let w = p.work, !seen.contains(w) else { continue }
            seen.append(w)
            let standing = arches.contains(w)
            arches.removeAll { $0 == w }
            let at = anchor.flatMap { arches.firstIndex(of: $0) } ?? arches.count
            arches.insert(w, at: at)
            ops.append(standing ? .place(arch: w, index: at) : .standAlone(work: w, index: at))
            if !copy && p.arch != w { ops.append(.collection(.removeMember(collection: p.arch, work: w))) }
        }
        return ops
    }

    /// Q7: a standalone work dropped onto another standalone work asks for a Collection's name.
    /// I-0414: a chosen cover brings every chosen work: one Collection of the target and all of them (Q8: those standing alone
    /// move in, those in another Collection are copied).
    func converge(_ dragged: String, onto target: String) {
        guard dragged != target else { return }
        let picked = actedOn(ArcadeOccurrence(arch: dragged, work: dragged)).filter { $0.work != nil && $0.work != target }
        if picked.count > 1 {
            naming = ArcadeNaming(origin: .selection([ArcadeOccurrence(arch: target, work: target)] + picked), suggested: work(target)?.title ?? "")
            return
        }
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
        case .moveTo(let picked, let copy):
            var members: [String] = []
            for o in picked { if let w = o.work, !members.contains(w) { members.append(w) } }
            guard let first = picked.first, !members.isEmpty else { return }
            var ops: [ArcadeArrangeOp] = [.collection(.create(name: name, description: description, members: members, createdBy: createdBy),
                                                      index: archIndex(first.arch).map { $0 + 1 })]
            if !copy {
                for o in picked { if let w = o.work { ops.append(o.arch == w ? .unstand(work: w) : .collection(.removeMember(collection: o.arch, work: w))) } }
            }
            change(.batch(ops), undo: copy ? "Copy to New Collection" : "Move to New Collection")
            if picked.count > 1 { selection = [] }
        }
    }

    /// Q9: Move to Collection ▸ / Copy to Collection ▸ an existing one (at its end).
    /// I-0397: every work the menu acts on, in selection order, one Undo; those already in it are skipped.
    func send(_ o: ArcadeOccurrence, to collection: String, copy: Bool) {
        guard let c = self.collection(collection) else { return }
        var sent: [String] = [], ops: [ArcadeArrangeOp] = [], name = ""
        for p in actedOn(o) {
            guard let w = p.work, !c.members.contains(w), !sent.contains(w) else { continue }
            let (op, n) = dropOp(ArcadeDropChoice(work: w, from: p.arch, target: .collection(collection, index: c.members.count + sent.count)), copy: copy)
            ops.append(op); name = n; sent.append(w)
        }
        guard !ops.isEmpty else { return }
        change(ops.count == 1 ? ops[0] : .batch(ops), undo: name)
        if sent.count > 1 { selection = [] }
    }

    /// Q9: Stand Alone — an arch of its own, after the one it is in.
    /// I-0397: every work acted on; placed from the last arch back, so an earlier insertion never shifts a later place.
    func standAlone(_ o: ArcadeOccurrence) {
        var seen: [String] = []
        let placed = actedOn(o).compactMap { p -> (String, Int?)? in
            guard let w = p.work, !standsAlone(w), !seen.contains(w) else { return nil }
            seen.append(w)
            return (w, archIndex(p.arch).map { $0 + 1 })
        }
        let ops = placed.enumerated().sorted { ($0.element.1 ?? .max, $0.offset) > ($1.element.1 ?? .max, $1.offset) }
                        .map { ArcadeArrangeOp.standAlone(work: $0.element.0, index: $0.element.1) }
        guard !ops.isEmpty else { return }
        change(ops.count == 1 ? ops[0] : .batch(ops), undo: "Stand Alone")
    }

    /// Q9: Remove from Collection — the work stays collected (an arch of its own if it is in no other).
    /// I-0397: every work acted on that is inside a Collection, one Undo.
    func removeFromCollection(_ o: ArcadeOccurrence) {
        let ops = actedOn(o).compactMap { p -> ArcadeArrangeOp? in
            guard let w = p.work, p.arch != w else { return nil }
            return .collection(.removeMember(collection: p.arch, work: w))
        }
        guard !ops.isEmpty else { return }
        change(ops.count == 1 ? ops[0] : .batch(ops), undo: "Remove from Collection")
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
    /// I-0397: every work the menu acts on (`actedOn`), still one Undo.
    func remove(_ o: ArcadeOccurrence) {
        var ids: [String] = []
        for w in actedOn(o).compactMap(\.work) where !ids.contains(w) { ids.append(w) }
        guard !ids.isEmpty else { return }
        selection.removeAll { $0.work.map(ids.contains) ?? false }
        // Each step's arrangement is the one before any removal: undone, the last restore puts it back whole.
        let arches = arrangement.arches.map(\.id), spacing = arrangement.spacing
        enqueue(ids.map { .remove($0, arches: arches, spacing: spacing) }, entry: record("Remove from the Arcade"),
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
        if m.arch != m.work && !m.work.isEmpty { findFront[m.arch] = m.work }   // SP-269 Q9: a carousel turns to it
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
        findFront = [:]   // SP-269 Q9: each carousel turns back to the front it keeps
    }

    // MARK: — The Ground (Q14): the Weave, seeded by the works shown

    nonisolated static let weaveActivityKey = "scrivi.arcade.weave.activity.v1"
    nonisolated static let weaveDensityKey = "scrivi.arcade.weave.density.v1"
    nonisolated static let weaveResponsivenessKey = "scrivi.arcade.weave.responsiveness.v1"
    /// Rest: in Settings with the sky (S8); read now so the Weave already honours it.
    nonisolated static let restKey = "scrivi.arcade.rest.v1"
    nonisolated static let groundSpace = "arcade.ground"

    // MARK: — The sky (SP-275, T-0831): the celestial Ground, from `scrivi_arcade_sky` once a minute while seen

    private(set) var sky: ArcadeSky?
    /// Bumped with each new state, so the layer crossfades between them (Q6).
    private(set) var skyGeneration = 0
    /// What the arches, the covers and the Weave are lit by. SP-280: held through the rise, then taken once (animated by the view) —
    /// changed with every step, it rebuilt the whole Arcade 30× a second and the rise showed ~4 frames.
    private(set) var lighting = ArcadeLighting()
    /// The sky's own light: with every step of the rise.
    private(set) var skyLighting = ArcadeLighting()

    func refreshSky(at now: Date = HallModel.clock()) {
        guard !sweeping else { return }   // SP-280: the rise owns the sky until it ends
        showSky(at: now, newGeneration: true)
    }

    // MARK: — The Awakening (SP-280, T-0850)

    /// The Arcade's first showing in this launch: its Weave drawn in, and the sky rising from midnight to now.
    let arrival = DestinationAwakening()
    /// Whether this launch's first showing has been decided (risen, or Reduce Motion): the sky layer waits for it, so it never
    /// shows now's sky and then jumps back to midnight.
    private(set) var arrivalDecided = false
    @ObservationIgnored private var sweeping = false
    /// Q4: the rise takes 2 s, at 30 fps (the ruling's floor is 24).
    nonisolated static let skySweep = 2.0, sweepFPS = 30.0

    func arrive(reduceMotion: Bool) {
        guard !arrivalDecided else { return }
        arrival.play(reduceMotion: reduceMotion)
        arrivalDecided = true
        guard let start = arrival.start else { return refreshSky() }
        Task { await sweepSky(from: start) }
    }

    /// Q4: the sky's midnight — a reference place's local mean midnight (from its longitude: a reference stores no zone), else
    /// this device's.
    nonisolated static func midnight(before now: Date, longitude: Double?) -> Date {
        var c = Calendar(identifier: .gregorian)
        c.timeZone = longitude.flatMap { TimeZone(secondsFromGMT: Int(($0 / 15 * 3600).rounded())) } ?? .current
        return c.startOfDay(for: now)
    }

    /// SP-280 live pass: where the rise begins — today's midnight, or, within its first hour, the midnight before, so the sky
    /// still turns (a full day) rather than barely moving.
    nonisolated static func sweepStart(now: Date, longitude: Double?) -> Date {
        let m = midnight(before: now, longitude: longitude)
        return now.timeIntervalSince(m) < 3600 ? m.addingTimeInterval(-86_400) : m
    }

    /// Q4: the instant shown `p` (0…1) through the rise — easing out, so it settles gently on now.
    nonisolated static func sweepInstant(_ p: Double, from midnight: Date, to now: Date) -> Date {
        midnight.addingTimeInterval(now.timeIntervalSince(midnight) * (1 - pow(1 - min(max(p, 0), 1), 3)))
    }

    private func sweepSky(from start: Date) async {
        let now = HallModel.clock()
        let midnight = Self.sweepStart(now: now, longitude: ArcadeSkySettings.reference?.longitude)
        sweeping = true
        var tick = Date()
        while arrival.start == start {   // a key or a click (Q5) ends it: then now's sky, crossfaded as any change
            let p = min(1, max(0, Date().timeIntervalSince(start)) / Self.skySweep)   // before `start`: midnight, behind the wipe
            showSky(at: Self.sweepInstant(p, from: midnight, to: now), newGeneration: false)   // one sky, moving — not a crossfade a frame
            if p >= 1 { break }
            tick = max(tick.addingTimeInterval(1 / Self.sweepFPS), Date())   // to the frame's time, not 1/30 s after the work
            try? await Task.sleep(for: .seconds(tick.timeIntervalSinceNow))
        }
        sweeping = false
        refreshSky()
    }

    private func showSky(at now: Date, newGeneration: Bool) {
        let d = UserDefaults.standard
        func strength(_ key: String) -> ArcadeSkySettings.Strength {
            ArcadeSkySettings.Strength(rawValue: d.string(forKey: key) ?? "") ?? .normal
        }
        let factors = ArcadeSkySceneInput(illumination: ArcadeSkySettings.illumination(strength(ArcadeSkySettings.illuminationKey)),
                                          shadow: ArcadeSkySettings.shadow(strength(ArcadeSkySettings.shadowKey)))
        guard let next = try? engine.arcadeSky(instant: now, reference: ArcadeSkySettings.reference, stars: true,
                                               constellations: d.bool(forKey: ArcadeSkySettings.constellationsKey), scene: factors),
              let scene = next.scene else { return }
        let light = ArcadeLighting(scene.lighting)   // SP-291 Q2: the core's
        guard next != sky || light != skyLighting || (!sweeping && light != lighting) else { return }
        sky = next
        skyLighting = light
        if !sweeping { lighting = light }
        if newGeneration { skyGeneration += 1 }
    }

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
            + (w.isMissing ? ", document missing" : "") + readingPhrase(w.reading)
    }

    /// Q12: ", 40 % read" while reading, ", read" when read, nothing when unread.
    nonisolated static func readingPhrase(_ r: ArcadeReading?) -> String {
        guard let r, !r.isUnread else { return "" }
        if r.isRead { return ", read" }
        return ", \(Int(((r.fraction ?? 0) * 100).rounded())) % read"
    }

    /// The cover's proportions (width ÷ height), from the image or 2:3 for a generated one — never cropped to portrait (AC-A07).
    nonisolated static func aspect(_ w: CollectedWork) -> CGFloat {
        guard let cw = w.cover.width, let ch = w.cover.height, cw > 0, ch > 0 else { return 2.0 / 3.0 }
        return min(max(CGFloat(cw) / CGFloat(ch), 0.5), 1.6)
    }
}

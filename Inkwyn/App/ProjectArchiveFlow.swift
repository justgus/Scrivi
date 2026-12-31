import SwiftUI
import UniformTypeIdentifiers
#if os(macOS)
import AppKit
#endif

// File ▸ Import ▸ / Export ▸ (SP-215): the archive (EP-054 S2, SP-206), the manuscript and Copy as HTML (S3, SP-207), the
// timeline (moved here from the Timeline panel, SP-215 Q1). ⚠️ No archive logic here: the flow asks the writer and
// calls `scrivi_export_archive` / `scrivi_import_archive`; a clash comes back as a conflict and the call is made again.
//
// Rulings: SP-206 Q1 — an import whose project is already open (same ID) is unpacked but NOT opened, because the open
// path would raise the original's window (R3); Q2 — Export exports the focused window's project, flushed first; Q3 — a
// double-clicked `.inkwynarchive` starts Import. EP-054 Q4 — a project name clash is Cancel / Rename / Replace; SP-205 Q3
// — a world name clash is Cancel / Rename.

/// A question the archive flow puts to the writer. The Mac answers it with an `NSAlert`; iOS with an `.alert`.
struct ArchivePrompt: Identifiable {
    let id = UUID()
    let title: String
    let message: String
    let buttons: [String]          // the last one cancels
    let destructive: Int?          // the index of a destructive button (Replace)
    var name: String?              // a name field, prefilled, when non-nil
    let reply: (Int, String) -> Void
}

/// SP-215: File ▸ Copy as HTML, Import ▸ and Export ▸ — the Mac's and the iPad's menu bar alike. With no project open only
/// Import ▸ Manuscript… and Archive… are enabled (Point 5; SP-218).
struct ImportExportCommands: View {
    let env: AppEnvironment
    let session: ProjectSession?

    var body: some View {
        Button("Copy as HTML") {
            if let session { Task { await env.copyManuscriptAsHTML(session) } }
        }
        .disabled(session == nil)
        Menu("Import") { ImportMenuItems(env: env, session: session) }
        Menu("Export") { ExportMenuItems(env: env, session: session) }
        // SP-261 Q4: Tell this Story… — the focused project, preserved in the Hall.
        Button("Tell this Story…") {
            if let session, let id = session.openProjectResult?.projectID, let root = session.projectRootPath {
                session.tellTarget = TellTarget(work: KeepWork(projectID: id, lastPath: root, x: 0, y: 0, scale: 1, z: 0))
            }
        }
        .disabled(session?.projectRootPath == nil)
    }
}

/// Import ▸ Manuscript…, Scrivener Project…, Timeline…, Archive… — the File menu's submenu and the toolbar's Import (SP-227 Q2).
/// EP-060 SP-242: the items carry their Inkwyn glyphs (Scrivener Project has none) in both places.
struct ImportMenuItems: View {
    let env: AppEnvironment
    let session: ProjectSession?

    var body: some View {
        // SP-218 Q2: with no project open it makes one.
        Button { env.presentImportManuscript(session) } label: { Label("Manuscript…", image: "inkwyn.manuscript") }
            .disabled(env.inFocus)   // each of these ends in another project
        Button("Scrivener Project…") { env.presentImportManuscript(session, scrivener: true) }   // SP-220 Q6
            .disabled(env.inFocus)
        Button { if let session { env.importTimeline(session) } } label: { Label("Timeline…", image: "inkwyn.timeline") }
            .disabled(session == nil)
        Button { env.presentImportArchive() } label: { Label("Archive…", image: "inkwyn.archive") }
            .disabled(env.inFocus)
    }
}

/// SP-215: Export ▸ Manuscript…, Current Chapter… (the caret's; greyed when there is none, Q3), Timeline…, Archive… — the File
/// menu's submenu and the toolbar's Export button.
struct ExportMenuItems: View {
    let env: AppEnvironment
    let session: ProjectSession?

    var body: some View {
        // AC7: the format is the item (Pages' Export To ▸) — no format dialog; a chapter has no ePub (SP-213 Q7).
        Menu { formats(currentChapter: false) } label: { Label("Manuscript", image: "inkwyn.manuscript") }
            .disabled(session == nil)
        Menu { formats(currentChapter: true) } label: { Label("Current Chapter", image: "inkwyn.chapter") }
            .disabled(session.flatMap { env.caretChapter($0) } == nil)
        Button { if let session { Task { await env.exportTimeline(session) } } } label: { Label("Timeline…", image: "inkwyn.timeline") }
            .disabled(session == nil)
        Button { if let session { Task { await env.exportArchive(session) } } } label: { Label("Archive…", image: "inkwyn.archive") }
            .disabled(session == nil)
    }

    @ViewBuilder private func formats(currentChapter: Bool) -> some View {
        ForEach(ExportFormat.allCases.filter { !currentChapter || $0 != .epub }, id: \.self) { format in
            Button(format.label) {
                if let session { Task { await env.exportManuscript(session, format: format, currentChapter: currentChapter) } }
            }
        }
    }
}

/// The manuscript's export formats, in menu order.
enum ExportFormat: String, CaseIterable {
    case markdown, html, docx, epub, pdf
    var label: String {
        switch self {
        case .markdown: "Markdown…"
        case .html: "HTML…"
        case .docx: "Word Document…"
        case .epub: "ePub…"
        case .pdf: "PDF…"
        }
    }
    var fileExtension: String { self == .markdown ? "md" : rawValue }
}

/// iOS: which file the archive picker is choosing.
enum ArchivePicker: Equatable {
    case archive
    case folder(archive: URL, name: String)   // name: the project folder the writer chose
    case timeline                             // SP-215 Q4: a .scrivi-timeline.json for File ▸ Import ▸ Timeline…
    case manuscript                           // SP-218: a Markdown or text file for File ▸ Import ▸ Manuscript…
    case scrivener                            // SP-220: a .scriv folder or its zipped backup, File ▸ Import ▸ Scrivener Project…
    case manuscriptFolder(source: URL)        // … and the folder its new project goes in
    case completedWork                        // SP-263: the Hall's Add a Completed Work…
    case workingCopyFolder(Edition)           // SP-263 Q7: the folder an admitted work's working copy goes in
}

/// SP-215: a timeline file, read and waiting for its epoch offset (the project window shows the sheet).
struct PendingTimelineImport: Identifiable {
    let id = UUID()
    let json: String
    let sourceName: String
    let epochLabel: String
}

@MainActor
extension AppEnvironment {

    static let archiveType = UTType("com.caposoft.scrivi.archive") ?? .zip

    // MARK: — Export (Q2: the focused window's project)

    func exportArchive(_ session: ProjectSession) async {
        guard let root = session.projectRootPath else { return }
        let engine = session.engine
        let name = URL(fileURLWithPath: root).deletingPathExtension().lastPathComponent
        await session.saveAllDirty()   // the editor's unsaved text; the core then drains the write queue

        var includeWorlds = false
        if let worlds = try? engine.listWorlds(projectRootPath: root).worlds, !worlds.isEmpty {
            let names = worlds.map { "“\($0.displayName)”" }.joined(separator: ", ")
            let r = await ask("Include the world?",
                              "“\(name)” uses \(names). Include \(worlds.count == 1 ? "it" : "them") in the archive, "
                              + "so \(worlds.count == 1 ? "it travels" : "they travel") with the project?",
                              ["Include World", "Project Only", "Cancel"])
            if r.choice == 2 { return }
            includeWorlds = r.choice == 0
        }

        // ⚠️ The core writes the archive through a temporary file beside it, and the sandbox grants only the file the
        // writer named — so the core writes into a folder the app may use, and the result is moved into place.
        let destination: URL
        #if os(macOS)
        let panel = NSSavePanel()
        panel.allowedContentTypes = [Self.archiveType]
        panel.nameFieldStringValue = "\(name).inkwynarchive"
        panel.title = "Export Archive"
        panel.prompt = "Export"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        destination = url
        let staging = stagingFolder(for: url)
        #else
        let staging = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        destination = staging.appendingPathComponent("\(name).inkwynarchive")
        #endif
        try? FileManager.default.createDirectory(at: staging, withIntermediateDirectories: true)
        let written = staging.appendingPathComponent("\(name).inkwynarchive").path(percentEncoded: false)

        let withWorlds = includeWorlds
        do {
            let result = try await offMain("Exporting archive…", show: { session.archiveProgress = $0 }) {
                try engine.exportArchive(projectRootPath: root, archivePath: written, includeWorlds: withWorlds)
            }
            #if os(macOS)
            try moveIntoPlace(URL(fileURLWithPath: written), destination)
            try? FileManager.default.removeItem(at: staging)
            #endif
            if !result.skippedWorlds.isEmpty {
                let ids = Set(result.skippedWorlds.map(\.worldID))
                let names = ((try? engine.listWorlds(projectRootPath: root).worlds) ?? [])
                    .filter { ids.contains($0.worldID) }.map { "“\($0.displayName)”" }.joined(separator: ", ")
                await tell("The archive has no world",
                           "\(names.isEmpty ? "A world" : names) could not be reached, so it was left out. "
                           + "The project is in the archive.")
            }
            #if !os(macOS)
            share(destination)
            #endif
        } catch {
            try? FileManager.default.removeItem(at: staging)
            await tell("The archive could not be exported", message(for: error))
        }
    }

    // MARK: — Manuscript (EP-054 S3, SP-207)

    /// File ▸ Export ▸ Manuscript ▸ / Current Chapter ▸ (SP-215: the items are the scope and the format, AC7): Markdown, HTML
    /// (a whole page), a Word document (S4, SP-208), an ePub (S5, SP-213, the whole manuscript only, Q7) or a PDF (S5b, SP-214).
    func exportManuscript(_ session: ProjectSession, format kind: ExportFormat, currentChapter: Bool = false) async {
        guard let root = session.projectRootPath else { return }
        let engine = session.engine
        let chapter = currentChapter ? caretChapter(session) : nil
        if currentChapter && (chapter == nil || kind == .epub) { return }   // not offered then
        await session.saveAllDirty()   // the editor's unsaved text; the core then drains the write queue
        let projectName = URL(fileURLWithPath: root).deletingPathExtension().lastPathComponent
        let chapterID = chapter?.id
        await exportDocument(kind, name: chapter?.name ?? projectName, panelTitle: "Export Manuscript",
                             failure: "The manuscript could not be exported", titlePage: chapterID == nil,
                             show: { session.archiveProgress = $0 }) { format, printPage, destPath, face, language in
            try engine.exportManuscript(projectRootPath: root, format: format, chapterID: chapterID, printPage: printPage,
                                        destPath: destPath, defaultTypeface: face, language: language)
        }
    }

    /// The core's export of one document, written where the writer chooses: `make(format, printPage, destPath, typeface,
    /// language)` is the core call. Shared by File ▸ Export ▸ Manuscript, and the Hall's Export Work ▸ and Export Bibliography ▸
    /// (SP-263 Q8, Q9).
    private func exportDocument(_ kind: ExportFormat, name: String, panelTitle: String, failure: String, titlePage: Bool,
                                show: @escaping @MainActor (String?) -> Void,
                                make: @escaping @Sendable (String, Bool, String?, String?, String?) throws -> ExportManuscriptResult) async {
        let fileName = "\(Self.fileSafe(name)).\(kind.fileExtension)"
        await exportFile(fileName: fileName, type: UTType(filenameExtension: kind.fileExtension) ?? .plainText,
                         panelTitle: panelTitle, failure: failure) { written in
            let face = BundledFonts.manifest.default
            switch kind {
            case .pdf:
                // SP-214: the core's print page, paginated by WebKit (on the main actor, but WebKit lays out in its own process).
                try await self.showingProgress("Exporting…", show: show) {
                    let page = try await Task.detached(priority: .userInitiated) { try make("html", true, nil, face, nil) }.value
                    try await ManuscriptPDF.write(html: page.text ?? "", typeface: page.typeface ?? face, titlePage: titlePage, to: written)
                }
            case .docx, .epub:
                // The core writes through a file beside the .docx or .epub — into the staging folder (`exportFile`).
                let path = written.path(percentEncoded: false), language = Locale.preferredLanguages.first   // SP-213 Q6
                _ = try await self.offMain("Exporting…", show: show) { try make(kind.rawValue, false, path, face, language) }
            case .markdown, .html:
                let result = try await self.offMain("Exporting…", show: show) { try make(kind.rawValue, false, nil, nil, nil) }
                try (result.text ?? "").write(to: written, atomically: false, encoding: .utf8)  // boundary-ok: an export, outside any package
            }
        }
    }

    /// Asks where (the Mac's save panel; iPad and iPhone write a temporary file and share it), and has `write` make the file.
    /// ⚠️ The sandbox grants only the file the writer named, not the folder beside it, where the core and an atomic write make
    /// their temporary files — so `write` writes into a folder the app may use, and the result is moved into place.
    private func exportFile(fileName: String, type: UTType, panelTitle: String, failure: String,
                            write: (URL) async throws -> Void) async {
        #if os(macOS)
        let panel = NSSavePanel()
        panel.allowedContentTypes = [type]
        panel.nameFieldStringValue = fileName
        panel.title = panelTitle
        panel.prompt = "Export"
        guard panel.runModal() == .OK, let destination = panel.url else { return }
        let staging = stagingFolder(for: destination)
        #else
        let staging = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let destination = staging.appendingPathComponent(fileName)
        #endif
        try? FileManager.default.createDirectory(at: staging, withIntermediateDirectories: true)
        let written = staging.appendingPathComponent(fileName)
        do {
            try await write(written)
            #if os(macOS)
            try moveIntoPlace(written, destination)
            try? FileManager.default.removeItem(at: staging)
            #else
            share(destination)
            #endif
        } catch {
            try? FileManager.default.removeItem(at: staging)
            await tell(failure, message(for: error))
        }
    }

    // MARK: — Export Collection… (EP-064 S4, SP-270)

    static let collectionType = UTType("com.caposoft.scrivi.collection") ?? .zip

    /// Q14: where, as every export asks (the Mac's save panel; iPad and iPhone share it); the core writes the package.
    func exportCollection(_ c: ArcadeCollection, history: Bool, documents: Bool) async {
        await exportFile(fileName: Self.fileSafe(c.name) + ".inkwyncollection", type: Self.collectionType, panelTitle: "Export Collection",
                         failure: "The Collection could not be exported") { url in
            _ = try await arcade.export(c.collectionID, to: url.path(percentEncoded: false), history: history, documents: documents)
        }
    }

    nonisolated static func fileSafe(_ name: String) -> String {
        name.replacingOccurrences(of: "/", with: "-").replacingOccurrences(of: ":", with: "-")
    }

    // MARK: — Export Work ▸ and Export Bibliography ▸ (SP-263 Q8, Q9)

    /// Q8: the edition's frozen text in its recorded typography and byline, through the same exporters.
    func exportWork(_ e: Edition, format kind: ExportFormat) async {
        let engine = engine, support = appSupportRoot, id = e.editionID
        await exportDocument(kind, name: e.displayName.isEmpty ? "Untitled" : e.displayName, panelTitle: "Export Work",
                             failure: "The work could not be exported", titlePage: true,
                             show: { [weak self] in self?.archiveProgress = $0 }) { format, printPage, destPath, face, language in
            try engine.bibliographyExportEdition(appSupportRoot: support, editionID: id, format: format, printPage: printPage,
                                                 destPath: destPath, defaultTypeface: face, language: language)
        }
    }

    /// Q8: The Original… — the admitted file as it was admitted (a .scriv folder whole).
    func exportOriginal(_ e: Edition) async {
        guard let original = e.originalPath else { return }
        let name = e.source.admittedFrom.map { ($0 as NSString).lastPathComponent }
            ?? "\(Self.fileSafe(e.displayName)).\((original as NSString).pathExtension)"
        let ext = (name as NSString).pathExtension
        let engine = engine, support = appSupportRoot, id = e.editionID
        await exportFile(fileName: name, type: UTType(filenameExtension: ext) ?? .data, panelTitle: "Export the Original",
                         failure: "The original could not be exported") { written in
            let path = written.path(percentEncoded: false)
            _ = try await self.offMain("Exporting…", show: { [weak self] in self?.archiveProgress = $0 }) {
                try engine.bibliographyExportEdition(appSupportRoot: support, editionID: id, format: "", destPath: path, original: true)
            }
        }
    }

    /// Q9: the shown pen name's bibliography (nil: every pen name's), oldest work first.
    func exportBibliography(penNameID: String?, name: String?, format kind: ExportFormat) async {
        let engine = engine, support = appSupportRoot
        await exportDocument(kind, name: name.map { "Bibliography — \($0)" } ?? "Bibliography", panelTitle: "Export Bibliography",
                             failure: "The bibliography could not be exported", titlePage: true,
                             show: { [weak self] in self?.archiveProgress = $0 }) { format, printPage, destPath, face, language in
            try engine.bibliographyExport(appSupportRoot: support, penNameID: penNameID, format: format, printPage: printPage,
                                          destPath: destPath, defaultTypeface: face, language: language)
        }
    }

    /// File ▸ Copy as HTML: the HTML SOURCE as plain text, the body alone, for pasting into AO3's box (Q1, Q3).
    func copyManuscriptAsHTML(_ session: ProjectSession) async {
        guard let root = session.projectRootPath else { return }
        let engine = session.engine
        await session.saveAllDirty()
        let scope = await askScope(session, "Copy as HTML")
        guard !scope.cancelled else { return }
        let chapterID = scope.chapterID
        do {
            let result = try await offMain("Copying as HTML…", show: { session.archiveProgress = $0 }) {
                try engine.exportManuscript(projectRootPath: root, format: "html", chapterID: chapterID, wholePage: false)
            }
            #if os(macOS)
            NSPasteboard.general.clearContents()
            NSPasteboard.general.setString(result.text ?? "", forType: .string)
            #else
            UIPasteboard.general.string = result.text ?? ""
            #endif
            await tell("Copied as HTML", "\(scope.chapterName.map { "“\($0)”" } ?? "The manuscript") is on the clipboard "
                       + "as HTML. Paste it into the site's HTML box.")
        } catch {
            await tell("The manuscript could not be copied", message(for: error))
        }
    }

    /// Q2: the whole manuscript, or the chapter the caret is in (asked only when there is one).
    private func askScope(_ session: ProjectSession, _ title: String)
        async -> (cancelled: Bool, chapterID: String?, chapterName: String?) {
        guard let chapter = caretChapter(session) else { return (false, nil, nil) }
        let r = await ask(title, "The whole manuscript, or only “\(chapter.name)”, the chapter the caret is in?",
                          ["Whole Manuscript", "“\(chapter.name)”", "Cancel"])
        switch r.choice {
        case 0: return (false, nil, nil)
        case 1: return (false, chapter.id, chapter.name)
        default: return (true, nil, nil)
        }
    }

    /// The chapter the caret is in, named as the editor names it ("Chapter N" when untitled). Nil enables no Current Chapter….
    func caretChapter(_ session: ProjectSession) -> (id: String, name: String)? {
        guard let loader = session.viewportLoader,
              let sceneID = loader.cursorSceneID ?? loader.viewportSceneID,
              let info = loader.allScenes.first(where: { $0.sceneID == sceneID }) else { return nil }
        let title = info.chapterTitle.trimmingCharacters(in: .whitespaces)
        if !title.isEmpty { return (info.chapterID, title) }
        var chapters: [String] = []
        for s in loader.allScenes where chapters.last != s.chapterID { chapters.append(s.chapterID) }
        return (info.chapterID, "Chapter \((chapters.firstIndex(of: info.chapterID) ?? 0) + 1)")
    }

    // MARK: — Timeline (SP-215 Q1: one flow for the File menu, the toolbar and the Timeline panel)

    /// File ▸ Export ▸ Timeline…: the project's timeline as a `.scrivi-timeline.json`.
    func exportTimeline(_ session: ProjectSession) async {
        guard let root = session.projectRootPath else { return }
        let json: String
        do {
            json = try session.engine.exportProjectTimeline(projectRootPath: root).timelineJSON
        } catch {
            await tell("The timeline could not be exported", message(for: error))
            return
        }
        let fileName = "timeline.scrivi-timeline.json"
        #if os(macOS)
        let panel = NSSavePanel()
        panel.allowedContentTypes = [.json]
        panel.nameFieldStringValue = fileName
        panel.title = "Export Timeline"
        panel.prompt = "Export"
        guard panel.runModal() == .OK, let destination = panel.url else { return }
        #else
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try? FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
        let destination = folder.appendingPathComponent(fileName)
        #endif
        do {
            // Not atomic: an atomic write goes through a file beside the destination, which the sandbox does not grant.
            try json.write(to: destination, atomically: false, encoding: .utf8)  // boundary-ok: Export ▸ Timeline…, the file the writer chose, outside any package
        } catch {
            await tell("The timeline could not be exported", message(for: error))
            return
        }
        #if !os(macOS)
        share(destination)
        #endif
    }

    /// File ▸ Import ▸ Timeline…: a `.scrivi-timeline.json`; its epoch offset is asked by the project window's sheet.
    func importTimeline(_ session: ProjectSession) {
        #if os(macOS)
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [.json]
        panel.allowsMultipleSelection = false
        panel.title = "Import Timeline"
        panel.message = "Select a .scrivi-timeline.json file to import"
        panel.prompt = "Import"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        Task { await readTimeline(url, into: session) }
        #else
        archivePicker = .timeline   // ArchiveFlowHost's picker; the pick comes back to readTimeline
        #endif
    }

    /// Reads the chosen file and asks for its epoch offset (the window's sheet, then `finishTimelineImport`).
    func readTimeline(_ url: URL, into session: ProjectSession) async {
        struct Peek: Decodable { let sourceProjectTitle: String?; let epochLabel: String? }
        let scoped = url.startAccessingSecurityScopedResource()
        defer { if scoped { url.stopAccessingSecurityScopedResource() } }
        guard let json = try? String(contentsOf: url, encoding: .utf8),   // boundary-ok: the picker's file, outside any package
              let peek = try? JSONDecoder().decode(Peek.self, from: Data(json.utf8)) else {
            await tell("The timeline could not be imported", "“\(url.lastPathComponent)” is not an Inkwyn timeline file.")
            return
        }
        session.pendingTimelineImport = PendingTimelineImport(json: json, sourceName: peek.sourceProjectTitle ?? "Imported Timeline",
                                                              epochLabel: peek.epochLabel ?? "Story Open")
    }

    func finishTimelineImport(_ session: ProjectSession, _ pending: PendingTimelineImport, offsetMs: Int64, greyShade: String) async {
        session.pendingTimelineImport = nil
        guard let root = session.projectRootPath else { return }
        do {
            _ = try session.engine.importExternalTimeline(projectRootPath: root, timelineJSON: pending.json,
                                                          epochOffsetMs: offsetMs, assignedGreyShade: greyShade)
        } catch {
            await tell("The timeline could not be imported", message(for: error))
            return
        }
        session.timelineModel?.loadImportedTimelines(projectRootPath: root, engine: session.engine)
    }

    // MARK: — Manuscript import (EP-054 S6a, SP-218)

    static let manuscriptTypes: [UTType] = [.plainText] + ["md", "markdown"].compactMap { UTType(filenameExtension: $0) }
        + [UTType("org.openxmlformats.wordprocessingml.document")].compactMap { $0 } + [.epub]   // SP-219: .docx; T-0784: .epub
    /// SP-220 Q6: a `.scriv` — a package where Scrivener is installed, a plain folder where it is not — or its zipped backup.
    static let scrivenerTypes: [UTType] = [UTType(filenameExtension: "scriv", conformingTo: .package), .folder, .zip].compactMap { $0 }

    /// File ▸ Import ▸ Manuscript…: a Markdown or text file. Q2: a new project, or — on the Mac, with a project open — into it
    /// at the caret as one undo step. ⚠️ The iPad makes a new project only: its editor has no structured paste yet (EP-055).
    /// SP-220: `scrivener` — a Scrivener project instead, by the same road (the core reads the folder or the zip).
    func presentImportManuscript(_ session: ProjectSession?, scrivener: Bool = false) {
        #if os(macOS)
        let panel = NSOpenPanel()
        panel.allowedContentTypes = scrivener ? Self.scrivenerTypes : Self.manuscriptTypes
        panel.canChooseDirectories = scrivener
        panel.allowsMultipleSelection = false
        panel.title = scrivener ? "Import Scrivener Project" : "Import Manuscript"
        panel.message = scrivener ? "Choose a Scrivener project (.scriv), or its zipped backup"
                                  : "Choose a Markdown, plain-text, Word or ePub file"
        panel.prompt = "Import"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        Task { await importManuscript(url, into: session) }
        #else
        // [T-0680] (SP-222 Q5): the picker comes up over the open project; what to do with the pick is asked after it, as on
        // the Mac (`ArchiveFlowHost`).
        archivePicker = scrivener ? .scrivener : .manuscript
        #endif
    }

    #if os(macOS)
    func importManuscript(_ source: URL, into session: ProjectSession?) async {
        let scoped = source.startAccessingSecurityScopedResource()
        defer { if scoped { source.stopAccessingSecurityScopedResource() } }
        let stem = source.deletingPathExtension().lastPathComponent
        let sourcePath = source.path(percentEncoded: false)
        if let session, let paste = session.importRangeAction, let root = session.projectRootPath {
            let name = URL(fileURLWithPath: root).deletingPathExtension().lastPathComponent
            let r = await ask("Import “\(stem)”", "As a new project, or into “\(name)” at the caret?",
                              ["New Project…", "Into This Project", "Cancel"])
            if r.choice == 2 { return }
            if r.choice == 1 { return await importManuscript(source, into: session, paste: paste) }
        }
        // A new project, where the writer names it (as New Project).
        let panel = NSSavePanel()
        panel.title = "Import “\(stem)” as a New Project"
        panel.nameFieldLabel = "Project folder:"
        panel.nameFieldStringValue = stem
        panel.canCreateDirectories = true
        panel.prompt = "Import"
        panel.allowedContentTypes = [UTType("com.caposoft.scrivi.project") ?? .package]
        guard let project = panel.runForInkwynProject() else { return }
        // The panel asked about replacing; the core never writes over a folder, so the old one goes to the Trash first.
        if FileManager.default.fileExists(atPath: project.path(percentEncoded: false)) {
            do { try FileManager.default.trashItem(at: project, resultingItemURL: nil) } catch {
                await tell("The manuscript could not be imported", message(for: error))
                return
            }
        }
        await importManuscriptAsProject(sourcePath, stem, at: project)
    }
    #else
    /// [T-0680] iPad, with a project open: as a new project (this one closes first — one window), or into it at the caret.
    /// Returns true when the writer chose Into This Project or Cancel; false to go on to the new project's folder.
    func importManuscriptIntoOpenProject(_ source: URL) async -> Bool {
        guard let session = activeSession, let paste = session.importRangeAction, let root = session.projectRootPath
        else { return false }
        let stem = source.deletingPathExtension().lastPathComponent
        let name = URL(fileURLWithPath: root).deletingPathExtension().lastPathComponent
        let r = await ask("Import “\(stem)”", "As a new project, or into “\(name)” at the caret? A new project closes this one.",
                          ["New Project…", "Into This Project", "Cancel"])
        if r.choice == 1 { await importManuscript(source, into: session, paste: paste) }
        if r.choice != 0 { return true }
        closeActiveProjectForLanding()
        return false
    }

    /// iPad: the new project goes in the folder the writer picked; the folder's grant is HELD while it is open.
    func importManuscript(_ source: URL, intoFolder folder: URL) async {
        let scoped = source.startAccessingSecurityScopedResource()
        defer { if scoped { source.stopAccessingSecurityScopedResource() } }
        _ = folder.startAccessingSecurityScopedResource()
        let stem = source.deletingPathExtension().lastPathComponent
        await importManuscriptAsProject(source.path(percentEncoded: false), stem,
                                        at: folder.appendingPathComponent("\(stem).inkwyn", isDirectory: true))
    }
    #endif

    /// Into This Project (SP-218 Q2; the iPad's [T-0680]): the core reads the file into a Range off the main thread, and the
    /// editor's structured paste puts it at the caret — its progress, its one undo step.
    private func importManuscript(_ source: URL, into session: ProjectSession, paste: (ScriviRange) -> Void) async {
        let scoped = source.startAccessingSecurityScopedResource()
        defer { if scoped { source.stopAccessingSecurityScopedResource() } }
        let engine = session.engine, sourcePath = source.path(percentEncoded: false)
        do {
            let result = try await offMain("Importing manuscript…", show: { session.archiveProgress = $0 }) {
                try engine.importManuscript(sourcePath: sourcePath)
            }
            guard let range = result.range else {
                await tell("Nothing to import", "“\(source.lastPathComponent)” holds no text.")
                return
            }
            paste(range)
            await tellNotes(result, source.deletingPathExtension().lastPathComponent)
        } catch {
            await tell("The manuscript could not be imported", message(for: error))
        }
    }

    private func importManuscriptAsProject(_ sourcePath: String, _ stem: String, at project: URL) async {
        guard let ref = authorshipRef else { return }
        // The writer's default pen name; none yet → "Scrivi", which the project's author prompt asks about (EP-058).
        let author = AuthorshipRef(identityID: ref.identityID, personaID: ref.personaID,
                                   displayName: penNames.default.isEmpty ? "Scrivi" : penNames.default)
        let engine = engine, root = project.path(percentEncoded: false), support = appSupportRoot
        do {
            let result = try await offMain("Importing manuscript…", show: { [weak self] in self?.archiveProgress = $0 }) {
                try engine.importManuscript(sourcePath: sourcePath, newProject: (root, support, author))
            }
            await tellNotes(result, stem)
            await openProjectFile(at: URL(fileURLWithPath: result.projectRoot ?? root, isDirectory: true), admit: true)   // Q10
        } catch let e as ScriviError where e.detail == "exists" {
            await tell("“\(project.lastPathComponent)” already exists", "Choose another name for the imported project.")
        } catch {
            await tell("The manuscript could not be imported", message(for: error))
        }
    }

    /// Q8: what the import kept only as text, or left out. Nothing to say, no sheet.
    private func tellNotes(_ result: ImportManuscriptResult, _ stem: String) async {
        guard !result.report.isEmpty else { return }
        let lines = ImportNotes.sentences(result.report)
        await tell("“\(stem)” was imported, with notes", lines.joined(separator: "\n\n"))
    }

    // MARK: — Add a Completed Work…, Make a Working Copy, the original (SP-263)

    /// Q2: what Add a Completed Work… admits — what Import ▸ reads, and PDF, kept as it is.
    static let completedWorkTypes: [UTType] = manuscriptTypes + scrivenerTypes + [.pdf]

    /// Q1, Q2: the file first; then the Hall's sheet.
    func presentAddCompletedWork() {
        #if os(macOS)
        let panel = NSOpenPanel()
        panel.allowedContentTypes = Self.completedWorkTypes
        panel.canChooseDirectories = true   // a .scriv where Scrivener is not installed is a plain folder
        panel.allowsMultipleSelection = false
        panel.title = "Add a Completed Work"
        panel.message = "Choose a Markdown, plain-text or Word file, a Scrivener project, a PDF or an EPUB"
        panel.prompt = "Choose"
        guard panel.runModal() == .OK, let url = panel.url else { return }
        hall.admitting = AdmissionSource(url: url)
        #else
        archivePicker = .completedWork
        #endif
    }

    /// Q7: the admitted original as a new project, where the writer chooses (as Import ▸ Manuscript…), admitted to the Keep and
    /// linked to its work — after which the cover offers Return to Production….
    func makeWorkingCopy(_ e: Edition) async {
        let stem = (e.displayName.isEmpty ? "Untitled" : e.displayName).replacingOccurrences(of: "/", with: "-")
            .replacingOccurrences(of: ":", with: "-")
        #if os(macOS)
        let panel = NSSavePanel()
        panel.title = "Make a Working Copy of “\(stem)”"
        panel.nameFieldLabel = "Project folder:"
        panel.nameFieldStringValue = stem
        panel.canCreateDirectories = true
        panel.prompt = "Make"
        panel.allowedContentTypes = [UTType("com.caposoft.scrivi.project") ?? .package]
        guard let project = panel.runForInkwynProject() else { return }
        // The panel asked about replacing; the core never writes over a folder, so the old one goes to the Trash first.
        if FileManager.default.fileExists(atPath: project.path(percentEncoded: false)) {
            do { try FileManager.default.trashItem(at: project, resultingItemURL: nil) } catch {
                await tell("The working copy could not be made", message(for: error))
                return
            }
        }
        await makeWorkingCopy(e, at: project)
        #else
        let r = await ask("Make a Working Copy of “\(stem)”", "It becomes a new project. Choose the folder to put it in.",
                          ["Choose Folder…", "Cancel"])
        guard r.choice == 0 else { return }
        archivePicker = .workingCopyFolder(e)
        #endif
    }

    #if !os(macOS)
    /// iPad and iPhone: the folder the writer picked; its grant is HELD while the project is open.
    func makeWorkingCopy(_ e: Edition, inFolder folder: URL) async {
        _ = folder.startAccessingSecurityScopedResource()
        let stem = (e.displayName.isEmpty ? "Untitled" : e.displayName).replacingOccurrences(of: "/", with: "-")
        await makeWorkingCopy(e, at: folder.appendingPathComponent("\(stem).inkwyn", isDirectory: true))
    }
    #endif

    private func makeWorkingCopy(_ e: Edition, at project: URL) async {
        guard let ref = authorshipRef else { return }
        let engine = engine, root = project.path(percentEncoded: false), support = appSupportRoot, id = e.editionID
        do {
            let made = try await offMain("Making a working copy…", show: { [weak self] in self?.archiveProgress = $0 }) {
                try engine.bibliographyMakeWorkingCopy(appSupportRoot: support, editionID: id, projectRootPath: root, author: ref)
            }
            await hall.load()   // the cover now offers Return to Production…
            await openProjectFile(at: URL(fileURLWithPath: made.projectRoot, isDirectory: true), admit: true)
        } catch let err as ScriviError where err.detail == "exists" {
            await tell("“\(project.lastPathComponent)” already exists", "Choose another name for the working copy.")
        } catch {
            await tell("The working copy could not be made", message(for: error))
        }
    }

    /// Q4: an admitted PDF or EPUB, read in the system's viewer — always a copy; the World's original is never handed out.
    func readOriginal(_ e: Edition) {
        guard let original = e.originalPath else { return }
        let name = e.source.admittedFrom.map { ($0 as NSString).lastPathComponent }
            ?? "\(e.displayName).\((original as NSString).pathExtension)"
        let folder = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        let copy = folder.appendingPathComponent(name)
        do {
            try FileManager.default.createDirectory(at: folder, withIntermediateDirectories: true)
            try FileManager.default.copyItem(at: URL(fileURLWithPath: original), to: copy)
        } catch {
            Task { await tell("“\(e.displayName)” could not be opened", message(for: error)) }
            return
        }
        #if os(macOS)
        NSWorkspace.shared.open(copy)
        #else
        if e.source.format == "pdf" { hall.lookingAt = copy } else { share(copy) }   // Quick Look does not read EPUB
        #endif
    }

    // MARK: — Import

    #if os(macOS)
    /// File ▸ Import Archive…: the archive, then the folder to unpack into.
    func presentImportArchivePanel() {
        let panel = NSOpenPanel()
        panel.allowedContentTypes = [Self.archiveType]
        panel.allowsMultipleSelection = false
        panel.title = "Import Archive"
        panel.prompt = "Choose"
        guard panel.runModal() == .OK, let archive = panel.url else { return }
        chooseFolderAndImport(archive)
    }

    /// Q3: a double-clicked archive arrives here too. The name first (prefilled with the archive's), then the folder.
    func chooseFolderAndImport(_ archive: URL) {
        Task {
            let stem = archive.deletingPathExtension().lastPathComponent
            let r = await ask("Import “\(stem)”", "Name the project, then choose the folder to unpack it into.",
                              ["Choose Folder…", "Cancel"], name: stem)
            guard r.choice == 0 else { return }
            chooseFolder(archive, name: r.name)
        }
    }

    private func chooseFolder(_ archive: URL, name: String) {
        let panel = NSOpenPanel()
        panel.canChooseFiles = false
        panel.canChooseDirectories = true
        panel.canCreateDirectories = true
        panel.allowsMultipleSelection = false
        panel.directoryURL = archive.deletingLastPathComponent()
        panel.title = "Import “\(archive.deletingPathExtension().lastPathComponent)”"
        panel.message = "Choose the folder to unpack the project into."
        panel.prompt = "Import Here"
        guard panel.runModal() == .OK, let folder = panel.url else { return }
        Task { await importArchive(archive, into: folder, name: name) }
    }
    #endif

    func importArchive(_ archive: URL, into folder: URL, name: String) async {
        #if os(macOS)
        // ⚠️ The sandbox: a world already on this Mac is found only if its folder is readable — otherwise the core sees
        // no world there and unpacks a second copy (EP-054 Q8).
        WorldBookmarkStore.activateEverything()
        #endif
        let archiveScoped = archive.startAccessingSecurityScopedResource()
        defer { if archiveScoped { archive.stopAccessingSecurityScopedResource() } }
        // ⚠️ iOS: the folder's grant is HELD — the imported project is read through it while it is open.
        _ = folder.startAccessingSecurityScopedResource()

        let archivePath = archive.path(percentEncoded: false), folderPath = folder.path(percentEncoded: false)
        let host = frontmostSession ?? activeSession
        let show: @MainActor (String?) -> Void = { [weak self] text in
            if let host { host.archiveProgress = text } else { self?.archiveProgress = text }
        }
        var projectFolderName = name, replaceProject = false, worldFolderNames: [String: String] = [:]

        while true {
            let result: ImportArchiveResult
            do {
                let engine = engine, p = projectFolderName, r = replaceProject, w = worldFolderNames
                result = try await offMain("Importing archive…", show: show) {
                    try engine.importArchive(archivePath: archivePath, destFolderPath: folderPath, projectFolderName: p,
                                             replaceProject: r, worldFolderNames: w)
                }
            } catch let e as ScriviError where e.detail == "projectOpen" {
                await tell("Close the project first",
                           "The project in “\(folder.lastPathComponent)” that Replace would delete is open. "
                           + "Close its window, then import again.")
                return
            } catch {
                await tell("The archive could not be imported", message(for: error))
                return
            }

            if let conflict = result.conflict {
                let stem = (conflict.folderName as NSString).deletingPathExtension
                if conflict.kind == "project" {
                    let r = await ask("“\(conflict.folderName)” already exists",
                                      "“\(folder.lastPathComponent)” already holds a project with this name. Rename the "
                                      + "imported project, or replace the one that is there?",
                                      ["Rename", "Replace", "Cancel"], destructive: 1, name: "\(stem) 2")
                    switch r.choice {
                    case 0: projectFolderName = r.name
                    case 1: replaceProject = true
                    default: return
                    }
                } else {
                    let r = await ask("“\(conflict.folderName)” already exists",
                                      "“\(folder.lastPathComponent)” already holds a different world with this name. "
                                      + "Rename the imported world?",
                                      ["Rename", "Cancel"], name: "\(stem) 2")
                    guard r.choice == 0, let id = conflict.worldID else { return }
                    worldFolderNames[id] = r.name
                }
                continue
            }

            for world in result.worlds where world.unpacked {
                WorldBookmarkStore.record(worldID: world.worldID, url: URL(fileURLWithPath: world.packagePath))
            }
            // Q1: the open path would raise the window of the copy that is already open (R3) — say so instead.
            if let open = openProjects.session(for: result.projectID) {
                await tell("A copy of this project is already open",
                           "“\(open.projectRootPath ?? "")” is open. Close it to open the one you imported, "
                           + "at “\(result.projectRoot)”.")
                return
            }
            await openProjectFile(at: URL(fileURLWithPath: result.projectRoot, isDirectory: true), admit: true)   // Q10
            return
        }
    }

    #if os(macOS)
    /// A folder the app may write in, on the destination's volume (the sandbox grants only the file the writer named).
    private func stagingFolder(for url: URL) -> URL {
        (try? FileManager.default.url(for: .itemReplacementDirectory, in: .userDomainMask, appropriateFor: url, create: true))
            ?? FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
    }

    private func moveIntoPlace(_ made: URL, _ destination: URL) throws {
        if FileManager.default.fileExists(atPath: destination.path(percentEncoded: false)) {
            _ = try FileManager.default.replaceItemAt(destination, withItemAt: made)   // the panel asked about overwriting
        } else {
            try FileManager.default.moveItem(at: made, to: destination)
        }
    }
    #endif

    // MARK: — Asking the writer

    func ask(_ title: String, _ message: String, _ buttons: [String], destructive: Int? = nil,
             name: String? = nil) async -> (choice: Int, name: String) {
        #if os(macOS)
        let alert = NSAlert()
        alert.messageText = title
        alert.informativeText = message
        for (i, b) in buttons.enumerated() {
            let button = alert.addButton(withTitle: b)
            button.hasDestructiveAction = i == destructive
        }
        var field: NSTextField?
        if let name {
            let f = NSTextField(string: name)
            f.frame = NSRect(x: 0, y: 0, width: 260, height: 24)
            alert.accessoryView = f
            alert.window.initialFirstResponder = f
            field = f
        }
        let choice = alert.runModal().rawValue - NSApplication.ModalResponse.alertFirstButtonReturn.rawValue
        return (choice, field?.stringValue ?? "")
        #else
        return await withCheckedContinuation { done in
            archivePrompt = ArchivePrompt(title: title, message: message, buttons: buttons, destructive: destructive,
                                          name: name) { [weak self] choice, text in
                self?.archivePrompt = nil
                done.resume(returning: (choice, text))
            }
        }
        #endif
    }

    func tell(_ title: String, _ message: String) async {
        _ = await ask(title, message, ["OK"])
    }

    private func message(for error: Error) -> String {
        (error as? ScriviError)?.message ?? error.localizedDescription
    }

    /// Runs `work` off the main actor; `show` gets `label` once it has run 400 ms, and nil when it ends.
    private func offMain<T: Sendable>(_ label: String, show: @escaping @MainActor (String?) -> Void,
                                      _ work: @escaping @Sendable () throws -> T) async throws -> T {
        try await showingProgress(label, show: show) { try await Task.detached(priority: .userInitiated, operation: work).value }
    }

    /// `show` gets `label` once `work` has run 400 ms, and nil when it ends.
    private func showingProgress<T>(_ label: String, show: @escaping @MainActor (String?) -> Void,
                                    _ work: () async throws -> T) async throws -> T {
        let reveal = Task { @MainActor in
            try? await Task.sleep(for: .milliseconds(400))
            if !Task.isCancelled { show(label) }
        }
        defer { reveal.cancel(); show(nil) }
        return try await work()
    }

    #if !os(macOS)
    /// The share sheet, for the archive just written (AC3).
    private func share(_ url: URL) {
        guard let scene = UIApplication.shared.connectedScenes.first(where: { $0.activationState == .foregroundActive })
                as? UIWindowScene,
              var top = scene.keyWindow?.rootViewController else { return }
        while let presented = top.presentedViewController { top = presented }
        let sheet = UIActivityViewController(activityItems: [url], applicationActivities: nil)
        sheet.popoverPresentationController?.sourceView = top.view
        sheet.popoverPresentationController?.sourceRect = CGRect(x: top.view.bounds.midX, y: top.view.bounds.minY, width: 0, height: 0)
        top.present(sheet, animated: true)
    }
    #endif
}

#if !os(macOS)
/// iOS: the archive picker (File ▸ Import Archive…, Landing, a double-clicked archive) and the archive flow's questions.
struct ArchiveFlowHost: ViewModifier {
    @Bindable var env: AppEnvironment
    @State private var name = ""
    // The step on screen. ⚠️ Not read back from `env.archivePicker`: the binding's setter clears that when the picker
    // closes, which can be BEFORE the completion runs — the pick was then dropped as `nil` (SP-206 AC7, iPad).
    @State private var step: ArchivePicker?

    func body(content: Content) -> some View {
        content
            .onChange(of: env.archivePicker) { _, now in if let now { step = now } }
            .fileImporter(isPresented: Binding(get: { env.archivePicker != nil },
                                               set: { if !$0 { env.archivePicker = nil } }),
                          allowedContentTypes: env.archivePicker == .archive ? [AppEnvironment.archiveType]
                                               : env.archivePicker == .timeline ? [.json]
                                               : env.archivePicker == .manuscript ? AppEnvironment.manuscriptTypes
                                               : env.archivePicker == .scrivener ? AppEnvironment.scrivenerTypes
                                               : env.archivePicker == .completedWork ? AppEnvironment.completedWorkTypes : [.folder],
                          allowsMultipleSelection: false) { result in
                env.archivePicker = nil
                guard case .success(let urls) = result, let url = urls.first else { return }
                switch step {
                case .archive:
                    // Say why a second picker is coming (the Mac's panel has a title and message; this one has neither).
                    // ⚠️ "The same folder" cannot be a button: the picker grants this file, not the folder it is in — the
                    // folder picker opens there instead. Each presentation waits for the last: UIKit drops one made while
                    // another is dismissing.
                    Task { @MainActor in
                        await Self.untilNothingPresented()
                        let stem = url.deletingPathExtension().lastPathComponent
                        let r = await env.ask("Import “\(stem)”",
                                              "Name the project, then choose the folder to unpack it into. The picker "
                                              + "opens in the archive's own folder — tap Open to use it.",
                                              ["Choose Folder…", "Cancel"], name: stem)
                        guard r.choice == 0 else { return }
                        await Self.untilNothingPresented()
                        env.archivePicker = .folder(archive: url, name: r.name)
                    }
                case .folder(let archive, let name):
                    Task { await env.importArchive(archive, into: url, name: name) }
                case .timeline:
                    if let session = env.activeSession { Task { await env.readTimeline(url, into: session) } }
                case .manuscript, .scrivener:
                    // As the archive: say why a second picker is coming, then pick the new project's folder.
                    Task { @MainActor in
                        await Self.untilNothingPresented()
                        if await env.importManuscriptIntoOpenProject(url) { return }   // [T-0680]
                        await Self.untilNothingPresented()
                        let r = await env.ask("Import “\(url.deletingPathExtension().lastPathComponent)”",
                                              "It becomes a new project. Choose the folder to put it in.",
                                              ["Choose Folder…", "Cancel"])
                        guard r.choice == 0 else { return }
                        await Self.untilNothingPresented()
                        env.archivePicker = .manuscriptFolder(source: url)
                    }
                case .manuscriptFolder(let source):
                    Task { await env.importManuscript(source, intoFolder: url) }
                case .completedWork:
                    Task { @MainActor in
                        await Self.untilNothingPresented()
                        env.hall.admitting = AdmissionSource(url: url)
                    }
                case .workingCopyFolder(let e):
                    Task { await env.makeWorkingCopy(e, inFolder: url) }
                case nil:
                    break
                }
            }
            .fileDialogDefaultDirectory({
                guard let picker = env.archivePicker else { return nil }
                if case .folder(let a, _) = picker { return a.deletingLastPathComponent() }
                return ProjectBookmarkStore.startingFolder()   // [I-0377]
            }())
            .alert(env.archivePrompt?.title ?? "", isPresented: Binding(get: { env.archivePrompt != nil }, set: { _ in }),
                   presenting: env.archivePrompt) { prompt in
                if prompt.name != nil { TextField("Name", text: $name) }
                ForEach(Array(prompt.buttons.enumerated()), id: \.offset) { i, title in
                    Button(title, role: i == prompt.destructive ? .destructive
                                      : (i == prompt.buttons.count - 1 && prompt.buttons.count > 1 ? .cancel : nil)) {
                        prompt.reply(i, name)
                    }
                }
            } message: { prompt in
                Text(prompt.message)
            }
            .onChange(of: env.archivePrompt?.id) { _, _ in name = env.archivePrompt?.name ?? "" }
    }

    /// Waits (≤ 2 s) until nothing is presented over the key window — a closing picker or alert included.
    @MainActor private static func untilNothingPresented() async {
        for _ in 0..<40 where UIApplication.shared.connectedScenes.contains(where: {
            ($0 as? UIWindowScene)?.keyWindow?.rootViewController?.presentedViewController != nil
        }) {
            try? await Task.sleep(for: .milliseconds(50))
        }
    }
}
#endif

/// The sentences for an import's `report` — Import ▸ Manuscript…'s notes, Add a Completed Work…'s, and Literary Information…'s
/// for an admitted work (SP-263 finding 8).
enum ImportNotes {
    nonisolated static func sentences(_ report: [ImportManuscriptResult.Note]) -> [String] {
        report.map { n -> String in
            let lines = n.count == 1 ? "1 line" : "\(n.count) lines"
            func many(_ one: String, _ more: String) -> String { n.count == 1 ? "1 \(one)" : "\(n.count) \(more)" }
            switch n.kind {
            case "encodingGuessed": return "It was read as Windows-1252 text. If accented letters look wrong, it used another encoding."
            case "hardWrapped": return "Its lines look hard-wrapped. Every line break was kept, so paragraphs may break mid-sentence."
            case "byline": return "The byline “\(n.example)” was left out: a project’s authors are set in Authors."
            case "link": return "\(lines) with links, kept as text (first: “\(n.example)”)."
            case "image": return "\(lines) with images, kept as text — pictures are not imported (first: “\(n.example)”)."
            case "code": return "\(lines) of code, kept as text (first: “\(n.example)”)."
            case "blockQuote": return "\(lines) quoted with “>”, kept as text (first: “\(n.example)”)."
            case "html": return "\(lines) with HTML, kept as text (first: “\(n.example)”)."
            case "table": return "\(lines) of a table, kept as text (first: “\(n.example)”)."
            // SP-219: a Word document's
            case "picture": return "\(many("picture", "pictures")) left out — pictures are not imported (first: in “\(n.example)”)."
            case "docxTable": return "\(many("table", "tables")): the text was kept, cell by cell, as paragraphs (first: “\(n.example)”)."
            case "footnote": return "\(many("footnote", "footnotes")) left out (first: in “\(n.example)”)."
            case "endnote": return "\(many("endnote", "endnotes")) left out (first: in “\(n.example)”)."
            case "comment": return "\(many("comment", "comments")) left out (first: on “\(n.example)”)."
            case "textBox": return "\(many("text box", "text boxes")) left out, with their text (first: in “\(n.example)”)."
            case "equation": return "\(many("equation", "equations")) left out (first: in “\(n.example)”)."
            case "headerFooter": return "Headers and footers were left out (first: “\(n.example)”)."
            case "formatting": return "\(lines) with formatting Inkwyn does not keep — underline, strikethrough, colour, fonts, sizes or alignment — kept as plain text (first: “\(n.example)”)."
            // SP-220: a Scrivener project's
            case "outsideDraft": return "\(many("item", "items")) left out: only the Draft is imported, not Research, the Trash or anything else outside it (first: “\(n.example)”)."
            case "notCompiled": return "\(many("document", "documents")) marked not to include in compile, imported all the same (first: “\(n.example)”)."
            case "parts": return "\(many("folder", "folders")) above the chapters left out; their chapters are kept (first: “\(n.example)”)."
            case "label": return "\(many("label", "labels")) left out (first: on “\(n.example)”)."
            case "status": return "\(many("status", "statuses")) Inkwyn has no place for left out (first: \(n.example))."
            case "documentNotes": return "Notes on \(many("document", "documents")) left out (first: “\(n.example)”)."
            case "snapshots": return "Snapshots of \(many("document", "documents")) left out (first: “\(n.example)”)."
            case "customMetadata": return "Custom metadata on \(many("document", "documents")) left out (first: “\(n.example)”)."
            case "documentLink": return "\(many("link", "links")) to other documents, kept as text (first: in “\(n.example)”)."
            case "media": return "\(many("file", "files")) in the Draft left out — pictures, PDFs and other files are not imported (first: “\(n.example)”)."
            case "notRtf": return "\(many("document", "documents")) Inkwyn could not read as RTF, left out (first: “\(n.example)”)."
            // T-0784: an ePub's
            case "bookPages": return "\(many("page of the book’s own", "pages of the book’s own")) left out: \(n.example)."
            case "unreadablePart": return "\(many("part", "parts")) of the book could not be read, left out (first: “\(n.example)”)."
            default: return "\(lines): \(n.kind) (first: “\(n.example)”)."
            }
        }
    }
}

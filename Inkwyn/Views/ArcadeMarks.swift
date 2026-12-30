import SwiftUI
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// EP-064 S6 (SP-272, T-0822): marks in the Reader. Rulings: docs/Sprints/Sprint-SP-272.md.
//   Q2  — five kinds; a note on any; a label for a citation.
//   Q7  — colours: highlight yellow, annotation orange, quotation blue, citation green; a bookmark has only its tab.
//   Q8  — a selection offers Highlight, Add Note…, Quotation, Citation…; Add Bookmark needs none. Both modes may mark.
//   Q9  — a mark opens in a popover: kind, note, label, Copy Excerpt, Delete, History.
//   Q10 — the Reader's own undo stack.
//   Q11 — side tabs on the shared clustering rule; Q12 — the Marks list; Q14 — shortcuts and VoiceOver.

extension Notification.Name {
    /// A work's marks changed (object: its collectedID) — every Reader window of it reloads.
    static let arcadeMarksChanged = Notification.Name("inkwyn.arcade.marksChanged")
}

/// What a selection would mark: where it is, how far through the work, its words, and where it is drawn (host coordinates).
struct ArcadeMarkTarget {
    let locator: ArcadeLocator
    let fraction: Double
    let excerpt: String?
    let rect: CGRect
}

struct ArcadeMarkInspection: Identifiable {
    let id = UUID()
    var markIDs: [String]
    let rect: CGRect
}

extension ArcadeMark.Kind {
    var title: String { rawValue.capitalized }
    var color: Color {
        switch self {
        case .bookmark: .red
        case .highlight: .yellow
        case .annotation: .orange
        case .quotation: .blue
        case .citation: .green
        }
    }
    var platformColor: PlatformColor {
        switch self {
        case .bookmark: .systemRed
        case .highlight: .systemYellow
        case .annotation: .systemOrange
        case .quotation: .systemBlue
        case .citation: .systemGreen
        }
    }
    /// The EPUB script's CSS colour for it (Q7).
    var css: String {
        switch self {
        case .bookmark: "transparent"
        case .highlight: "rgba(255,204,0,0.38)"
        case .annotation: "rgba(255,149,0,0.32)"
        case .quotation: "rgba(0,122,255,0.24)"
        case .citation: "rgba(52,199,89,0.28)"
        }
    }
    var symbol: String {
        switch self {
        case .bookmark: "bookmark.fill"
        case .highlight: "highlighter"
        case .annotation: "note.text"
        case .quotation: "quote.opening"
        case .citation: "text.book.closed"
        }
    }
}

extension ArcadeMark {
    /// What a list calls it: the label, else the excerpt's start, else its kind (as the core's index name).
    var name: String {
        if let label, !label.isEmpty { return label }
        if let excerpt, !excerpt.isEmpty { return excerpt.count > 60 ? String(excerpt.prefix(60)) + "…" : excerpt }
        return kind.title
    }
    var hasNote: Bool { !(note ?? "").isEmpty }
    /// VoiceOver: "Highlight: …, with a note".
    var spoken: String { "\(kind.title): \(name)" + (hasNote ? ", with a note" : "") }
}

// MARK: — Q14: the Reader in front, for the menu bar (AppKit windows feed no `@FocusedValue`)

@Observable @MainActor final class ArcadeReaderFocus {
    static let shared = ArcadeReaderFocus()
    var session: ArcadeReaderSession?

    /// A shortcut the Reader's Marks commands take while a Reader is in front (⇧⌘H, ⌥⌘N are the manuscript's otherwise).
    static func yields(_ key: KeyEquivalent, _ modifiers: EventModifiers) -> KeyboardShortcut? {
        shared.session == nil ? KeyboardShortcut(key, modifiers: modifiers) : nil
    }
}

#if os(macOS)
/// The Mac's Marks menu, live while a Reader window is key.
struct ArcadeMarksCommands: Commands {
    var body: some Commands {
        CommandMenu("Marks") {
            let s = ArcadeReaderFocus.shared.session
            Button("Add Bookmark") { Task { await s?.addBookmark() } }.keyboardShortcut("d", modifiers: .command)
            Button("Highlight") { Task { await s?.markSelection(.highlight) } }.keyboardShortcut("h", modifiers: [.command, .shift])
            Button("Add Note…") { Task { await s?.markSelection(.annotation, open: true) } }.keyboardShortcut("n", modifiers: [.command, .option])
            Button("Quotation") { Task { await s?.markSelection(.quotation) } }
            Button("Citation…") { Task { await s?.markSelection(.citation, open: true) } }
            Divider()
            Button("Next Mark") { s?.stepMark(1) }.keyboardShortcut(.downArrow, modifiers: [.command, .option])
            Button("Previous Mark") { s?.stepMark(-1) }.keyboardShortcut(.upArrow, modifiers: [.command, .option])
            Button("Show Marks") { s?.listing = true }.keyboardShortcut("m", modifiers: [.command, .shift])
        }
    }
}
#endif

// MARK: — The session's commands

extension ArcadeReaderSession {
    /// One op, its inverse on the Reader's undo stack (an undo's own inverse becomes the redo).
    @discardableResult
    func perform(_ op: ArcadeMarkOp, _ name: String) -> ArcadeMark? {
        guard let model else { return nil }
        do {
            let r = try model.applyMark(op, work: work.collectedID)
            undo.registerUndo(withTarget: self) { $0.perform(r.inverse, name) }
            undo.setActionName(name)
            return r.mark
        } catch {
            failureNotice = "The mark could not be saved: \(HallModel.reason(error))"
            return nil
        }
    }

    /// Q8: a mark of `kind` on the selection; Add Note… and Citation… open it to write in.
    @discardableResult
    func make(_ kind: ArcadeMark.Kind, on t: ArcadeMarkTarget, open: Bool = false) -> ArcadeMark? {
        // the same kind on the same passage again: the one already there, not a second (live pass, SP-272)
        if let same = marks.first(where: { $0.kind == kind && $0.locator == t.locator }) {
            if open { inspected = ArcadeMarkInspection(markIDs: [same.markID], rect: t.rect) }
            return same
        }
        guard let m = perform(.create(collectedID: work.collectedID, kind: kind, locator: t.locator, fraction: t.fraction,
                                      excerpt: t.excerpt), "Add \(kind.title)") else { return nil }
        if open { inspected = ArcadeMarkInspection(markIDs: [m.markID], rect: t.rect) }
        return m
    }

    func markSelection(_ kind: ArcadeMark.Kind, open: Bool = false) async {
        guard let t = await selectionHandler?() else { return }
        make(kind, on: t, open: open)
    }

    func selectionCommands(_ t: ArcadeMarkTarget) -> [(title: String, run: () -> Void)] {
        [("Highlight", { [weak self] in self?.make(.highlight, on: t) }),
         ("Add Note…", { [weak self] in self?.make(.annotation, on: t, open: true) }),
         ("Quotation", { [weak self] in self?.make(.quotation, on: t) }),
         ("Citation…", { [weak self] in self?.make(.citation, on: t, open: true) }),
         // SP-273 Q7: the passage kept as a quotation, and copied as one
         ("Copy as Quotation", { [weak self] in
             if let m = self?.make(.quotation, on: t) { self?.model?.copyQuotation(m.markID) } })]
    }

    /// ⌘D: the place shown now.
    func addBookmark() async {
        let at = await bookmarkHandler?() ?? place
        guard let at else { return }
        perform(.create(collectedID: work.collectedID, kind: .bookmark, locator: at, fraction: fraction), "Add Bookmark")
    }

    func update(_ m: ArcadeMark, kind: ArcadeMark.Kind? = nil, note: String? = nil, label: String? = nil) {
        guard kind.map({ $0 != m.kind }) ?? false || note.map({ $0 != (m.note ?? "") }) ?? false
                || label.map({ $0 != (m.label ?? "") }) ?? false else { return }
        perform(.update(markID: m.markID, kind: kind, note: note, label: label), kind != nil ? "Change Mark" : "Edit Mark")
    }

    func delete(_ m: ArcadeMark) {
        perform(.delete(markID: m.markID), "Delete \(m.kind.title)")
    }

    func go(to m: ArcadeMark) {
        cursor = m.markID
        goHandler?(m)
    }

    /// ⌥⌘↓ / ⌥⌘↑: the next or previous mark through the work — from the last one gone to, else from the page shown.
    func stepMark(_ by: Int) {
        guard !marks.isEmpty else { return }
        let i: Int?
        if let c = cursor, let at = marks.firstIndex(where: { $0.markID == c }) {
            i = marks.indices.contains(at + by) ? at + by : nil
        } else {
            i = by > 0 ? marks.firstIndex { $0.fraction >= fraction - 1e-9 } : marks.lastIndex { $0.fraction < fraction - 1e-9 }
        }
        if let i { go(to: marks[i]) }
    }

    func mark(_ id: String) -> ArcadeMark? { marks.first { $0.markID == id } }
}

// MARK: — Q9: the popover

struct ArcadeMarkPopover: View {
    let session: ArcadeReaderSession
    @State var markIDs: [String]
    @State private var chosen: String?

    var body: some View {
        Group {
            if let id = chosen ?? (markIDs.count == 1 ? markIDs[0] : nil), let m = session.mark(id) {
                ArcadeMarkEditor(session: session, mark: m)
            } else {
                List(markIDs.compactMap(session.mark), id: \.markID) { m in
                    Button { chosen = m.markID } label: { ArcadeMarkRow(mark: m) }.buttonStyle(.plain)
                }
                .frame(minWidth: 260, minHeight: 160)
            }
        }
        #if os(iOS)
        .presentationCompactAdaptation(.popover)
        #endif
    }
}

struct ArcadeMarkRow: View {
    let mark: ArcadeMark
    /// SP-273 Q5: linked into a project.
    var linked = false
    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 8) {
            Image(systemName: mark.kind.symbol).foregroundStyle(mark.kind.color).frame(width: 18)
            VStack(alignment: .leading, spacing: 2) {
                Text(mark.name).lineLimit(2)
                if let note = mark.note, !note.isEmpty { Text(note).font(.caption).foregroundStyle(.secondary).lineLimit(2) }
            }
            if linked { Spacer(); Image(systemName: "link").font(.caption).foregroundStyle(.secondary) }
        }
        .accessibilityElement(children: .combine)
        .accessibilityLabel(linked ? mark.spoken + ", linked" : mark.spoken)
    }
}

private struct ArcadeMarkEditor: View {
    let session: ArcadeReaderSession
    let mark: ArcadeMark
    @State private var note = ""
    @State private var label = ""
    @State private var history: [ArcadeHistoryEntry]?
    @State private var linking = false
    @FocusState private var focus: Field?
    private enum Field { case note, label }

    var body: some View {
        Form {
            Picker("Kind", selection: Binding(get: { mark.kind }, set: { commit(); session.update(mark, kind: $0) })) {
                ForEach(ArcadeMark.Kind.allCases, id: \.self) { Label($0.title, systemImage: $0.symbol).tag($0) }
            }
            if let excerpt = mark.excerpt, !excerpt.isEmpty {
                Text(excerpt).font(.callout).foregroundStyle(.secondary).lineLimit(6).textSelection(.enabled)
            }
            if mark.kind == .citation {
                TextField("Label", text: $label, prompt: Text("Smith 2004, p. 12")).focused($focus, equals: .label)
                    .onSubmit(commit)
            }
            TextField("Note", text: $note, axis: .vertical).lineLimit(3...8).focused($focus, equals: .note)
            HStack {
                if let excerpt = mark.excerpt, !excerpt.isEmpty {
                    Button("Copy Excerpt") { copy(excerpt) }
                    Button("Copy as Quotation") { session.model?.copyQuotation(mark.markID) }   // SP-273 Q7
                }
                Spacer()
                Button("Delete", role: .destructive) { session.delete(mark); session.inspected = nil }
            }
            // SP-273 Q5: its links, in every project; Link to… an open one (Q4)
            if let model = session.model {
                Section {
                    ArcadeMarkLinks(model: model, markID: mark.markID)
                    Button("Link to…") { commit(); linking = true }
                } header: { Text("Links") }
                .sheet(isPresented: $linking) {
                    ArcadeLinkPicker(model: model, mark: mark) { linking = false }
                }
            }
            DisclosureGroup("History") {
                if let history {
                    ForEach(Array(history.enumerated().reversed()), id: \.offset) { _, e in
                        VStack(alignment: .leading) {
                            Text(Self.title(e)).font(.caption.bold())
                            Text(e.at).font(.caption2).foregroundStyle(.secondary)
                        }
                    }
                } else {
                    ProgressView().task { history = await session.model?.history(mark.markID) ?? [] }
                }
            }
        }
        .formStyle(.grouped)
        .frame(minWidth: 300, idealWidth: 340, minHeight: 260)
        .onAppear {
            note = mark.note ?? ""
            label = mark.label ?? ""
            focus = mark.kind == .citation && label.isEmpty ? .label : (mark.kind == .annotation && note.isEmpty ? .note : nil)
        }
        .onDisappear(perform: commit)   // one undo step for the writing, not one per keystroke
    }

    /// SP-273: a link names its project.
    private static func title(_ e: ArcadeHistoryEntry) -> String {
        let p = e.changes["project"].flatMap { c -> String? in
            if case .string(let s)? = c.after ?? c.before { return s }
            return nil
        }
        switch (e.op, p) {
        case ("link", let p?): return "Linked into \(p)"
        case ("unlink", let p?): return "Unlinked from \(p)"
        default: return e.op.capitalized
        }
    }

    private func commit() {
        guard let m = session.mark(mark.markID) else { return }
        session.update(m, note: note, label: m.kind == .citation ? label : nil)
    }

    private func copy(_ s: String) {
        #if os(macOS)
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(s, forType: .string)
        #else
        UIPasteboard.general.string = s
        #endif
    }
}

// MARK: — Q11: side tabs along the trailing edge

struct ArcadeSideTabs: View {
    let session: ArcadeReaderSession
    @State private var opened: PositionCluster?

    #if os(macOS)
    private let pitch: CGFloat = 28
    #else
    private let pitch: CGFloat = 44
    #endif
    private static let scale: Double = 1_000_000

    var body: some View {
        GeometryReader { g in
            let h = g.size.height, inset = pitch / 2, usable = max(h - pitch, 1)
            let slices = max(Int(h / pitch), 1)
            let groups = session.model?.clusters(session.marks.map { ($0.markID, Int64(($0.fraction * Self.scale).rounded())) },
                                                 min: 0, max: Int64(Self.scale), slices: slices) ?? []
            ZStack(alignment: .topTrailing) {
                Capsule().fill(.secondary.opacity(0.5)).frame(width: 10, height: 2)   // where the page shown is
                    .offset(y: inset + usable * session.fraction - 1)
                    .accessibilityHidden(true)
                ForEach(groups, id: \.slice) { c in
                    tab(c).offset(y: inset + usable * Double(c.anchor) / Self.scale - pitch / 2)
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity, alignment: .topTrailing)
        }
        .frame(width: pitch)
        .popover(item: $opened, arrowEdge: .leading) { c in
            List(c.members.compactMap(session.mark), id: \.markID) { m in
                Button { opened = nil; session.go(to: m) } label: { ArcadeMarkRow(mark: m) }.buttonStyle(.plain)
            }
            .frame(minWidth: 260, minHeight: 160)
            #if os(iOS)
            .presentationCompactAdaptation(.popover)
            #endif
        }
    }

    @ViewBuilder private func tab(_ c: PositionCluster) -> some View {
        let members = c.members.compactMap(session.mark)
        Button {
            if members.count == 1 { session.go(to: members[0]) } else { opened = c }
        } label: {
            ZStack {
                if members.count == 1, let m = members.first {
                    UnevenRoundedRectangle(topLeadingRadius: 4, bottomLeadingRadius: 4).fill(m.kind.color).frame(width: 12, height: 22)
                } else {
                    Text("\(members.count)").font(.caption2.bold()).monospacedDigit().padding(.horizontal, 5).padding(.vertical, 2)
                        .background(.secondary.opacity(0.25), in: Capsule())
                }
            }
            .frame(width: pitch, height: pitch, alignment: .trailing)
            .contentShape(Rectangle())
        }
        .buttonStyle(.plain)
        .accessibilityLabel(Self.spoken(members))
        .help(members.count == 1 ? members[0].name : "\(members.count) marks")
    }
}

extension ArcadeSideTabs {
    /// Q14: "Highlight, 42 %: …"; a cluster "3 marks, 40 to 44 %".
    static func spoken(_ members: [ArcadeMark]) -> String {
        let pct = { (f: Double) in Int((f * 100).rounded()) }
        guard members.count > 1 else {
            return members.first.map { "\($0.kind.title), \(pct($0.fraction)) %: \($0.name)" + ($0.hasNote ? ", with a note" : "") } ?? ""
        }
        let lo = pct(members.map(\.fraction).min() ?? 0), hi = pct(members.map(\.fraction).max() ?? 0)
        return "\(members.count) marks, " + (lo == hi ? "\(lo) %" : "\(lo) to \(hi) %")
    }
}

extension PositionCluster: Identifiable { public var id: Int64 { slice } }

// MARK: — Q12: the Marks list

struct ArcadeMarksList: View {
    let session: ArcadeReaderSession
    @State private var filter: ArcadeMark.Kind?
    @State private var linked: Set<String> = []

    var body: some View {
        let shown = session.marks.filter { filter == nil || $0.kind == filter }
        VStack(spacing: 0) {
            Picker("Show", selection: $filter) {
                Text("All").tag(ArcadeMark.Kind?.none)
                ForEach(ArcadeMark.Kind.allCases, id: \.self) { Text($0.title + "s").tag(Optional($0)) }
            }
            .pickerStyle(.menu)
            .padding(8)
            if shown.isEmpty {
                ContentUnavailableView(session.marks.isEmpty ? "No Marks" : "None of These",
                                       systemImage: "bookmark",
                                       description: Text(session.marks.isEmpty ? "Select a passage to highlight it, or press ⌘D to bookmark the page." : ""))
            } else {
                List(shown, id: \.markID) { m in
                    Button { session.listing = false; session.go(to: m) } label: {
                        ArcadeMarkRow(mark: m, linked: linked.contains(m.markID))
                    }.buttonStyle(.plain)
                }
            }
        }
        .task(id: session.marks.map(\.markID)) {
            let ids = session.marks.map(\.markID)
            linked = Set((await session.model?.links(ids) ?? [:]).filter { !$0.value.isEmpty }.keys)
        }
        .frame(minWidth: 300, minHeight: 360)
        #if os(iOS)
        .presentationDetents([.medium, .large])
        #endif
    }
}

// MARK: — SP-273 (T-0825): a mark linked into a project, and Copy as Quotation

extension Notification.Name {
    /// A mark's links changed (object: its markID) — its popover reloads them.
    static let arcadeLinksChanged = Notification.Name("inkwyn.arcade.linksChanged")
}

/// A scene or object of an open project that a mark can be linked from. `kind` is empty for a scene.
struct ArcadeLinkTarget: Identifiable, Hashable {
    let id: String
    let name: String
    let kind: String
}

/// SP-273 (Q4 amended): a project on the Keep that a mark can be linked into — open or not.
struct ArcadeLinkProject: Identifiable, Hashable {
    let id: String   // its projectID
    let title: String
}

extension ArcadeModel {
    /// Q4 (amended): every project on the Keep that can be read, by title — open or not, since a project's window and the
    /// Landing Page are not up together.
    var linkableProjects: [ArcadeLinkProject] {
        guard let keep = app?.keep else { return [] }
        return keep.works.compactMap { w -> ArcadeLinkProject? in
            guard keep.work(w.projectID)?.version == w.version, case .ready(let s)? = keep.cards[w.id] else { return nil }
            return ArcadeLinkProject(id: w.projectID, title: s.title.isEmpty ? "Untitled" : s.title)
        }
        .sorted { $0.title.localizedStandardCompare($1.title) == .orderedAscending }
    }

    /// The project's folder for `body`: an open project's own, else the Keep's, with the sandbox's grant held.
    private func withProject<T>(_ projectID: String, _ body: (String) throws -> T) throws -> T {
        if let root = app?.openProjects.session(for: projectID)?.projectRootPath { return try body(root) }
        guard let w = app?.keep.work(projectID) else {
            throw ScriviError(code: -1, message: "That project is no longer on the Keep.")
        }
        return try KeepModel.withProjectPath(of: w, body)
    }

    /// Q2: the project's scenes (title, else "Scene N") and its objects — what *Link to…* offers.
    func linkTargets(in projectID: String) throws -> [ArcadeLinkTarget] {
        // The app's own kind table (ObjectCard.swift), so Arcade kinds and sources are not offered.
        let kinds = Set(ObjectCardKind.all.map(\.kind))
        return try withProject(projectID) { root in
            let scenes = try engine.listScenes(projectRootPath: root).enumerated().map { i, s in
                ArcadeLinkTarget(id: s.sceneID, name: s.title.trimmingCharacters(in: .whitespaces).isEmpty ? "Scene \(i + 1)" : s.title,
                                 kind: "")
            }
            let objects = try engine.listObjects(projectRootPath: root).objects.filter { kinds.contains($0.kind) }
                .sorted { $0.displayName.localizedStandardCompare($1.displayName) == .orderedAscending }
                .map { ArcadeLinkTarget(id: $0.objectID, name: $0.displayName, kind: $0.kind) }
            return scenes + objects
        }
    }

    func relationTypes(in projectID: String) -> [RelationTypeEntry] {
        (try? withProject(projectID) { try engine.listRelationTypes(projectRootPath: $0).types }) ?? []
    }

    /// Q2, Q3: the link written into the project (the Arcade World bound on the first); an open one's window refreshes.
    func link(_ markID: String, from t: ArcadeLinkTarget, in projectID: String, type: String) throws {
        _ = try withProject(projectID) { root in
            try engine.arcadeLink(projectRootPath: root, appSupportRoot: appSupportRoot, markID: markID, fromID: t.id,
                                  relationTypeCode: type)
        }
        app?.openProjects.session(for: projectID)?.bumpWorldRevision()   // its Worlds list and inspector cards reload
        NotificationCenter.default.post(name: .arcadeLinksChanged, object: markID)
    }

    /// Q5: Unlink — in any project on the Keep (Q4 amended).
    func unlink(_ l: ArcadeMarkLink, markID: String) throws {
        try withProject(l.projectID) { root in
            try engine.arcadeUnlink(projectRootPath: root, appSupportRoot: appSupportRoot, edgeID: l.edgeID)
        }
        app?.openProjects.session(for: l.projectID)?.bumpWorldRevision()
        NotificationCenter.default.post(name: .arcadeLinksChanged, object: markID)
    }

    /// Q5: the mark's links in every project this device knows — the open ones and every one it has a bookmark for.
    func links(_ markID: String) async -> [ArcadeMarkLink] {
        await links([markID])[markID] ?? []
    }

    /// The same for several marks at once (the Marks list's link glyph).
    // shortcut: reads every known project's graph once per mark; fine for a Reader's marks, revisit if lists grow to hundreds.
    func links(_ markIDs: [String]) async -> [String: [ArcadeMarkLink]] {
        let open = app?.openProjects.sessions.values.compactMap(\.projectRootPath) ?? []
        let engine = engine, root = appSupportRoot
        return await Task.detached {
            var grants: [URL] = []
            var paths = open
            for id in ProjectBookmarkStore.knownProjectIDs() {
                guard let r = ProjectBookmarkStore.resolve(projectID: id) else { continue }
                if r.didStartAccess { grants.append(r.url) }
                paths.append(r.url.path(percentEncoded: false))
            }
            defer { grants.forEach { $0.stopAccessingSecurityScopedResource() } }
            var out: [String: [ArcadeMarkLink]] = [:]
            for id in markIDs {
                var seen = Set<String>()   // one project can arrive by two spellings of its path
                out[id] = ((try? engine.arcadeMarkLinks(appSupportRoot: root, markID: id, projects: paths).links) ?? [])
                    .filter { seen.insert($0.projectID + "/" + $0.edgeID).inserted }
            }
            return out
        }.value
    }

    /// Q5: the project forward (opened if closed), the scene or object selected.
    func follow(_ l: ArcadeMarkLink) async {
        guard let app, let s = await app.ensureOpenAndShow(projectID: l.projectID) else { return }
        if let kind = l.otherKind, !kind.isEmpty {
            s.pendingNavigationObject = ObjectDetailHistory.Entry(objectID: l.otherID, kind: kind, worldID: l.otherWorldID ?? "",
                                                                  displayName: l.otherDisplayName)
        } else {
            s.pendingNavigationSceneID = l.otherID
        }
        #if !os(macOS)
        app.activeSession = s   // the single window shows the project
        #endif
    }

    /// Q6: Open in Reader — the mark's work, for reference, at the mark.
    func openInReader(markID: String) async {
        let engine = engine, root = appSupportRoot
        let r = await Task.detached {
            Result { () -> (CollectedWork, ArcadeLocator) in
                let m = try engine.arcadeMark(appSupportRoot: root, markID: markID)
                return (try engine.arcadeGet(appSupportRoot: root, collectedID: m.collectedID), m.mark.locator)
            }
        }.value
        switch r {
        case .success(let (w, at)): await read(w, mode: .reference, at: at)
        case .failure(let e): error = "The passage could not be opened: \(HallModel.reason(e))"
        }
    }

    /// Q7: Copy as Quotation — plain text and Markdown on the pasteboard.
    func copyQuotation(_ markID: String) {
        guard let q = try? engine.arcadeQuotation(appSupportRoot: appSupportRoot, markID: markID) else { return }
        #if os(macOS)
        let pb = NSPasteboard.general
        pb.clearContents()
        pb.setString(q.text, forType: .string)
        pb.setString(q.markdown, forType: NSPasteboard.PasteboardType("net.daringfireball.markdown"))
        #else
        UIPasteboard.general.items = [["public.utf8-plain-text": q.text, "net.daringfireball.markdown": q.markdown]]
        #endif
    }
}

/// Q2, Q4 (amended): *Link to…* — a project on the Keep, one of its scenes or objects, a relation.
struct ArcadeLinkPicker: View {
    let model: ArcadeModel
    let mark: ArcadeMark
    let done: () -> Void
    @State private var projectID: String?
    @State private var targets: [ArcadeLinkTarget] = []
    @State private var types: [RelationTypeEntry] = []
    @State private var targetID: String?
    @State private var type = ""
    @State private var find = ""
    @State private var failure: String?

    private var target: ArcadeLinkTarget? { targets.first { $0.id == targetID } }
    private var citesScene: Bool { type == "cites" && target?.kind.isEmpty == true }

    var body: some View {
        let projects = model.linkableProjects
        Form {
            if projects.isEmpty {
                Text("There is no project on the Keep to link this passage into.").foregroundStyle(.secondary)
            } else {
                Picker("Project", selection: $projectID) {
                    ForEach(projects) { Text($0.title).tag(Optional($0.id)) }
                }
                Section {
                    TextField("Find", text: $find)
                    ForEach(targets.filter { find.isEmpty || $0.name.localizedStandardContains(find) }) { t in
                        Button { targetID = t.id } label: {
                            HStack {
                                Text(t.name).lineLimit(1)
                                Text(t.kind.isEmpty ? "scene" : t.kind).font(.caption).foregroundStyle(.secondary)
                                Spacer()
                                if t.id == targetID { Image(systemName: "checkmark").accessibilityHidden(true) }
                            }
                            .contentShape(Rectangle())
                        }
                        .buttonStyle(.plain)
                        .accessibilityAddTraits(t.id == targetID ? .isSelected : [])
                    }
                }
                Picker("Relation", selection: $type) {
                    ForEach(types) { Text($0.forwardLabel).tag($0.code) }
                }
                if citesScene { Text("A scene cannot cite: a citation documents an object.").font(.caption).foregroundStyle(.orange) }
                if let failure { Text(failure).font(.caption).foregroundStyle(.orange) }
            }
            HStack {
                Spacer()
                Button("Cancel", action: done).keyboardShortcut(.cancelAction)
                Button("Link") { commit() }.keyboardShortcut(.defaultAction)
                    .disabled(projectID == nil || target == nil || type.isEmpty || citesScene)
            }
        }
        .formStyle(.grouped)
        .frame(minWidth: 360, minHeight: 440)
        .onAppear {
            if projectID == nil { projectID = projects.first?.id }
            if type.isEmpty { type = mark.kind == .citation ? "cites" : "quotes" }
        }
        .task(id: projectID) {
            targetID = nil
            failure = nil
            guard let projectID else { targets = []; types = []; return }
            do { targets = try model.linkTargets(in: projectID) } catch { targets = []; failure = HallModel.reason(error) }
            types = model.relationTypes(in: projectID)
            if !types.contains(where: { $0.code == type }) { type = types.first?.code ?? "" }
        }
    }

    private func commit() {
        guard let projectID, let target else { return }
        do {
            try model.link(mark.markID, from: target, in: projectID, type: type)
            done()
        } catch {
            failure = (error as? ScriviError)?.detail == "duplicateEdge" ? "Already linked so." : HallModel.reason(error)
        }
    }
}

/// Q5: the mark's links, in every project this device knows; choosing one goes there.
struct ArcadeMarkLinks: View {
    let model: ArcadeModel
    let markID: String
    @State private var links: [ArcadeMarkLink]?
    @State private var revision = 0
    @State private var failure: String?

    var body: some View {
        Group {
            if let links {
                if links.isEmpty { Text("Not linked to a project.").font(.callout).foregroundStyle(.secondary) }
                ForEach(links) { l in
                    HStack {
                        Button { Task { await model.follow(l) } } label: {
                            VStack(alignment: .leading, spacing: 2) {
                                Text(l.label.prefix(1).capitalized + l.label.dropFirst() + " " + l.otherDisplayName).lineLimit(2)
                                Text(l.projectTitle).font(.caption).foregroundStyle(.secondary)
                            }
                            .contentShape(Rectangle())
                        }
                        .buttonStyle(.plain)
                        .accessibilityHint("Opens it in its project")
                        Spacer()
                        Button("Unlink", role: .destructive) {
                            do { try model.unlink(l, markID: markID) } catch { failure = HallModel.reason(error) }
                        }
                        .buttonStyle(.borderless)
                    }
                }
                if let failure { Text(failure).font(.caption).foregroundStyle(.orange) }
            } else {
                ProgressView()
            }
        }
        .task(id: revision) { links = await model.links(markID) }
        .onReceive(NotificationCenter.default.publisher(for: .arcadeLinksChanged)) { n in
            if n.object as? String == markID { revision += 1 }
        }
    }
}

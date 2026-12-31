import SwiftUI
#if os(macOS)
import AppKit
#else
import UIKit
#endif

// EP-065 S5 (SP-299, T-0918–T-0920): the Palimpsest — ⚠️ writers see "the Spyglass" (user, 2026-12-21), never this word — a whole work read as it stood at any revision and branch.
// Rulings: docs/Sprints/Closed/Sprint-SP-299.md (Q1–Q12). Read-only (Q9): nothing here writes the work, its history or its
// branch; the core's reads (`trunkWorkAt`, `trunkRevisions`) never open or select anything.

/// Where to open: a revision (nil: the kept session, else the current revision) and a passage in one of its scenes (UTF-8 bytes
/// of that scene's text at the revision).
struct PalimpsestTarget: Equatable, Sendable {
    var eventID: String?
    var sceneID: String? = nil
    var offsetUtf8 = 0
    var lengthUtf8 = 0
    /// The tip of the branch being read ([I-0446]); nil: the one `eventID` is on.
    var through: String? = nil
}

/// One reading of one work: its revision, the pages, and where the reader is.
@Observable @MainActor final class PalimpsestSession: Identifiable {
    let id = UUID()
    let work: KeepWork
    let title: String
    /// Q7: where it opened — Return to the Start goes back here.
    let start: PalimpsestTarget
    @ObservationIgnored private let engine: ScriviEngine
    @ObservationIgnored private let defaults: UserDefaults
    @ObservationIgnored private let keepsSession: Bool
    private(set) var eventID: String?
    private(set) var at = ""
    private(set) var revisions: TrunkRevisions?
    private(set) var pager: ReaderPager?
    private(set) var loading = false
    var failure: String?
    var query = ""
    private(set) var notFound = false
    /// Q6: the second revision read beside this one.
    var comparing: PalimpsestSession?
    /// SP-300 Q7: the passage selected, waiting for a Mosaic to be chosen; and what was said when it was added.
    var adding: MosaicTile?
    var added: String?
    /// The writer's Mosaics; nil where there are none to add to (tests).
    @ObservationIgnored weak var mosaics: MosaicModel?
    @ObservationIgnored private var shown: TrunkWorkAt?
    @ObservationIgnored private var segments: [ReaderTextResult.Segment] = []

    init(work: KeepWork, title: String, start: PalimpsestTarget, engine: ScriviEngine, defaults: UserDefaults = .standard,
         keepsSession: Bool = true) {
        self.work = work
        self.title = title
        self.start = start
        self.engine = engine
        self.defaults = defaults
        self.keepsSession = keepsSession
    }

    // MARK: — Sessions (Q8): per work, on this device

    static let sessionsKey = "scrivi.trunk.palimpsest.v1"
    struct Kept: Codable, Equatable { var eventID: String; var place: Int; var through: String? = nil }

    /// SP-314: each version its own; the work's own from before there were versions.
    private var sessionKey: String { work.version ?? work.projectID }

    static func kept(_ projectID: String, defaults: UserDefaults = .standard) -> Kept? {
        defaults.data(forKey: sessionsKey).flatMap { try? JSONDecoder().decode([String: Kept].self, from: $0) }?[projectID]
    }

    private func keep(_ place: Int) {
        guard keepsSession, let eventID else { return }
        var all = defaults.data(forKey: Self.sessionsKey).flatMap { try? JSONDecoder().decode([String: Kept].self, from: $0) } ?? [:]
        all[sessionKey] = Kept(eventID: eventID, place: place, through: revisions?.tip)
        defaults.set(try? JSONEncoder().encode(all), forKey: Self.sessionsKey)
    }

    // MARK: — Reading a revision

    /// Opens the start: a passage, or the kept session, or the current revision from the beginning.
    func openStart() async {
        if start.eventID == nil, keepsSession, let k = Self.kept(sessionKey, defaults: defaults) ?? Self.kept(work.projectID, defaults: defaults) {
            await load(PalimpsestTarget(eventID: k.eventID, through: k.through), place: k.place)
            if failure != nil { await load(start) }   // SP-314: another version's place
        } else {
            await load(start, mark: start.sceneID != nil)
        }
    }

    /// Q4 / Q5: another revision, at the same scene where it has it.
    /// On the branch being read, unless `through` names another's tip: without it *Later* could leave the branch ([I-0446]).
    func go(to eventID: String, through tip: String? = nil) async {
        await load(PalimpsestTarget(eventID: eventID, sceneID: sceneAtPlace?.sceneID, offsetUtf8: sceneAtPlace?.offset ?? 0,
                                    through: tip ?? revisions?.tip))
    }

    func returnToStart() async { await load(start, mark: start.sceneID != nil) }

    private func load(_ t: PalimpsestTarget, mark: Bool = false, place kept: Int? = nil) async {
        loading = true
        defer { loading = false }
        let engine = engine, work = work
        do {
            let (event, w, rev, reading, settings) = try await Task.detached {
                try KeepModel.withProjectPath(of: work) { path in
                    let rev = try engine.trunkRevisions(projectRootPath: path, through: t.through ?? t.eventID)
                    let event = t.eventID ?? rev.current
                    let w = try engine.trunkWorkAt(projectRootPath: path, eventID: event)
                    return (event, w, rev, try engine.readerText(markdown: w.text),
                            try? engine.getProjectSettings(projectRootPath: path).documentJSON)
                }
            }.value
            let text = EditionReaderText.attributed(reading, Self.typography(settings))
            shown = w
            segments = reading.segments
            eventID = event
            at = w.at
            revisions = rev
            failure = nil
            let range = t.sceneID.flatMap { id in w.scenes.first { $0.sceneID == id } }.map { s in
                let from = drawn(utf8: s.startUtf8 + min(t.offsetUtf8, s.lengthUtf8))
                let to = drawn(utf8: s.startUtf8 + min(t.offsetUtf8 + t.lengthUtf8, s.lengthUtf8))
                return NSRange(location: from, length: max(to - from, 0))
            }
            let made = ReaderPager(text: text, place: kept ?? range?.location ?? 0) { [weak self] p in self?.keep(p) }
            if mark, let range, range.length > 0 {
                made.highlights = [ReaderHighlight(id: "start", range: range, color: PlatformColor.systemYellow.withAlphaComponent(0.35),
                                                   underlined: false, spoken: "the passage it opened at")]
            }
            if mosaics != nil {
                made.selectionCommands = { [weak self, weak made] in
                    guard let self, let made, let r = made.selection, let t = self.passage(r) else { return [] }
                    return [("Add to Mosaic…", { self.adding = t })]
                }
            }
            pager = made
            keep(made.place)
        } catch {
            failure = "This work cannot be read now: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }

    /// The work's typography, as its settings hold it (absent: the defaults) — never written here.
    static func typography(_ settingsJSON: String?) -> ManuscriptTypography {
        let doc = settingsJSON.flatMap { $0.data(using: .utf8) }
            .flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] } ?? [:]
        return ManuscriptTypography(
            faceName: doc[ProjectPreferences.typefaceKey] as? String ?? BundledFonts.manifest.default,
            size: CGFloat(doc[ProjectPreferences.textSizeKey] as? Double ?? Double(ManuscriptTypography.defaultSize)),
            indent: (doc[ProjectPreferences.paragraphIndentKey] as? String).flatMap(ManuscriptTypography.ParagraphIndent.init(rawValue:))
                ?? ManuscriptTypography.defaultIndent,
            indentEm: CGFloat(doc[ProjectPreferences.indentEmKey] as? Double ?? Double(ManuscriptTypography.defaultIndentEm)))
    }

    // MARK: — Where things are on the page

    /// A UTF-8 offset in the work's Markdown → the drawn character there (the core's segments: drawn ↔ source, UTF-16).
    private func drawn(utf8 byte: Int) -> Int {
        guard let md = shown?.text else { return 0 }
        let u8 = md.utf8
        let i = u8.index(u8.startIndex, offsetBy: min(max(byte, 0), u8.count))
        let u16 = md.utf16.distance(from: md.utf16.startIndex, to: i)
        var lo = 0, hi = segments.count
        while lo < hi { let m = (lo + hi) / 2; if segments[m].source <= u16 { lo = m + 1 } else { hi = m } }
        guard lo > 0 else { return segments.first?.drawn ?? 0 }
        let s = segments[lo - 1]
        return s.drawn + min(u16 - s.source, s.length)
    }

    /// The scene at the reader's place, and how far into its text (UTF-8) — kept across a revision change and a comparison.
    var sceneAtPlace: (sceneID: String, offset: Int)? {
        guard let pager, let w = shown else { return nil }
        let d = pager.place
        var lo = 0, hi = segments.count
        while lo < hi { let m = (lo + hi) / 2; if segments[m].drawn <= d { lo = m + 1 } else { hi = m } }
        guard lo > 0 else { return w.scenes.first.map { ($0.sceneID, 0) } }
        let s = segments[lo - 1]
        let u16 = s.source + min(d - s.drawn, s.length)
        let md = w.text
        let idx = md.utf16.index(md.utf16.startIndex, offsetBy: min(u16, md.utf16.count))
        let byte = md.utf8.distance(from: md.utf8.startIndex, to: idx.samePosition(in: md.utf8) ?? md.utf8.endIndex)
        guard let scene = w.scenes.last(where: { $0.startUtf8 <= byte }) else { return w.scenes.first.map { ($0.sceneID, 0) } }
        return (scene.sceneID, min(byte - scene.startUtf8, scene.lengthUtf8))
    }

    /// A drawn character → its UTF-8 offset in the work's Markdown (`after`: the offset just past it).
    private func source(drawn d: Int, after: Bool) -> Int? {
        guard let md = shown?.text else { return nil }
        var lo = 0, hi = segments.count
        while lo < hi { let m = (lo + hi) / 2; if segments[m].drawn <= d { lo = m + 1 } else { hi = m } }
        guard lo > 0 else { return nil }
        let s = segments[lo - 1]
        let u16 = s.source + min(d - s.drawn + (after ? 1 : 0), s.length)
        let i = md.utf16.index(md.utf16.startIndex, offsetBy: min(u16, md.utf16.count))
        return md.utf8.distance(from: md.utf8.startIndex, to: i.samePosition(in: md.utf8) ?? md.utf8.endIndex)
    }

    /// SP-300 Q7: the characters selected on the page as a Mosaic's tile — the work's own text there, and each scene it touches.
    func passage(_ drawn: NSRange) -> MosaicTile? {
        guard let w = shown, let eventID, drawn.length > 0, let from = source(drawn: drawn.location, after: false),
              let to = source(drawn: NSMaxRange(drawn) - 1, after: true), from < to else { return nil }
        let spans = w.scenes.compactMap { s -> TrunkSpan? in
            let a = max(from, s.startUtf8), b = min(to, s.startUtf8 + s.lengthUtf8)
            return a < b ? TrunkSpan(sceneID: s.sceneID, offsetUtf8: a - s.startUtf8, length: b - a) : nil
        }
        guard let first = spans.first, let scene = w.scenes.first(where: { $0.sceneID == first.sceneID }) else { return nil }   // a heading alone
        let bytes = Array(w.text.utf8)
        let chapter = String(decoding: bytes[..<scene.startUtf8], as: UTF8.self).split(separator: "\n").last { $0.hasPrefix("# ") }
        return .passage(String(decoding: bytes[from..<to], as: UTF8.self),
                        .init(projectID: work.projectID, workTitle: title, eventID: eventID, sceneID: first.sceneID,
                              offsetUtf8: first.offsetUtf8, length: first.length, scenes: spans.count > 1 ? spans : nil,
                              chapterTitle: chapter.map { String($0.dropFirst(2)) }))
    }

    // MARK: — Revisions and branches (Q4, Q5)

    /// The session this revision falls in: the one it ends, else the last that began by its time.
    private var sessionIndex: Int? {
        guard let r = revisions else { return nil }
        return r.sessions.firstIndex { $0.lastEventID == eventID } ?? r.sessions.lastIndex { $0.firstAt <= at }
    }

    /// Earlier (-1) or Later (+1): the previous or next writing session's last revision on this branch.
    func step(_ by: Int) -> String? {
        guard let r = revisions, let i = sessionIndex else { return nil }
        let atEnd = r.sessions[i].lastEventID == eventID
        let j = by < 0 ? i - 1 : (atEnd ? i + 1 : i)
        return r.sessions.indices.contains(j) ? r.sessions[j].lastEventID : nil
    }

    /// Not the branch the work is on — shown in the header.
    var otherBranch: Bool {
        guard let r = revisions else { return false }
        return r.branches.first { $0.current == true }?.tipEventID != r.tip
    }

    var heading: String {
        let when = (try? Date(at, strategy: .iso8601)).map { $0.formatted(date: .abbreviated, time: .shortened) } ?? ""
        return [when.isEmpty ? nil : "As it was \(when)", otherBranch ? "another branch" : nil].compactMap { $0 }.joined(separator: " · ")
    }

    // MARK: — Find… and Compare With… (Q3, Q6)

    func find(forward: Bool = true) {
        guard let pager, !query.isEmpty else { return }
        notFound = !ArcadeTextHost.find(query, forward: forward, in: pager)
    }

    /// Q6: `eventID` beside this revision, at the same scene. Its own place is not kept as the work's session.
    func compare(with eventID: String) async {
        let here = sceneAtPlace
        let other = PalimpsestSession(work: work, title: title,
                                      start: PalimpsestTarget(eventID: eventID, sceneID: here?.sceneID, offsetUtf8: here?.offset ?? 0, through: revisions?.tip),
                                      engine: engine, defaults: defaults, keepsSession: false)
        other.mosaics = mosaics
        comparing = other
        await other.load(other.start)
    }
}

// MARK: — The view (Q3)

struct PalimpsestView: View {
    @Bindable var session: PalimpsestSession
    #if os(iOS)
    @Environment(\.dismiss) private var dismiss
    @Environment(\.horizontalSizeClass) private var width
    @State private var showingOther = false
    #endif

    var body: some View {
        #if os(iOS)
        NavigationStack {
            content
                .navigationTitle(session.title)
                .navigationBarTitleDisplayMode(.inline)
                .toolbar {
                    ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } }
                }
        }
        .interactiveDismissDisabled()   // a swipe down turns the page (as the Hall's reader)
        .task { if session.pager == nil { await session.openStart() } }
        #else
        content
            .frame(minWidth: 520, minHeight: 420)
            .task { if session.pager == nil { await session.openStart() } }
        #endif
    }

    @ViewBuilder private var content: some View {
        VStack(spacing: 0) {
            commandBar
            Divider()
            header(session)
            if let other = session.comparing {
                #if os(iOS)
                if width == .compact {   // Q6 on iPhone: one at a time, switched
                    Picker("Revision", selection: $showingOther) {
                        Text("This revision").tag(false)
                        Text("Compared").tag(true)
                    }
                    .pickerStyle(.segmented).padding(.horizontal)
                    reader(showingOther ? other : session)
                } else {
                    sideBySide(other)
                }
                #else
                sideBySide(other)
                #endif
            } else {
                reader(session)
            }
        }
        .background(.background)
    }

    private func sideBySide(_ other: PalimpsestSession) -> some View {
        HStack(spacing: 0) {
            reader(session)
            Divider()
            VStack(spacing: 0) {
                HStack {
                    Text(other.heading).font(.caption).foregroundStyle(.secondary)
                    Spacer()
                    Button("Close Comparison", systemImage: "xmark") { session.comparing = nil }.labelStyle(.iconOnly).buttonStyle(.borderless)
                }
                .padding(.horizontal, 12).padding(.vertical, 6)
                reader(other)
            }
        }
    }

    private func header(_ s: PalimpsestSession) -> some View {
        HStack(spacing: 8) {
            Text(s.heading).font(.callout).foregroundStyle(.secondary).lineLimit(1)
            Spacer()
            TextField("Find", text: $session.query).textFieldStyle(.roundedBorder).frame(maxWidth: 200)
                .onSubmit { session.find() }
            if session.notFound { Text("Not found").font(.caption).foregroundStyle(.secondary) }
        }
        .padding(.horizontal, 12).padding(.vertical, 8)
    }

    @ViewBuilder private func reader(_ s: PalimpsestSession) -> some View {
        Group {
            if let failure = s.failure {
                Text(failure).foregroundStyle(.secondary).padding()   // Q2: honest, nothing invented
            } else if let pager = s.pager {
                PagerView(pager: pager).id(ObjectIdentifier(pager))
            } else {
                ProgressView()
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .overlay(alignment: .bottom) {
            if let added = s.added { MosaicBanner(text: added).padding(16).task(id: added) { try? await Task.sleep(for: .seconds(4)); s.added = nil } }
        }
        .sheet(isPresented: Binding(get: { s.adding != nil }, set: { if !$0 { s.adding = nil } })) {   // SP-300 Q7
            if let mosaics = s.mosaics, let tile = s.adding {
                MosaicChooser(mosaics: mosaics, tile: tile) { head in
                    s.adding = nil
                    if let head { s.added = "Added to \(MosaicModel.name(head))" }
                }
            }
        }
    }

    /// Q4–Q7: the revision commands — no editing command anywhere (Q9). Finding 1: in plain sight above the page, each by name;
    /// where they do not all fit (iPhone, a narrow window), the lists fold into one named menu.
    private var commandBar: some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 8) {
                steps
                Menu("Revisions", systemImage: "clock.arrow.circlepath") { revisionList }
                Menu("Branches", systemImage: "arrow.triangle.branch") { branchList }
                Menu("Compare With…", systemImage: "rectangle.split.2x1") { compareList }
                startButton
            }
            .fixedSize()
            HStack(spacing: 8) {
                steps
                Menu("Revisions", systemImage: "clock.arrow.circlepath") {
                    startButton
                    Menu("Revisions") { revisionList }
                    Menu("Branches") { branchList }
                    Menu("Compare With…") { compareList }
                }
            }
        }
        .labelStyle(.titleAndIcon)
        .buttonStyle(.bordered)
        .menuStyle(.button)
        .lineLimit(1)
        .disabled(session.revisions == nil)
        .frame(maxWidth: .infinity)
        .padding(.horizontal, 12).padding(.vertical, 8)
        .background(.bar)
    }

    @ViewBuilder private var steps: some View {
        Button("Earlier", systemImage: "chevron.left") { go(session.step(-1)) }.disabled(session.step(-1) == nil)
        Button("Later", systemImage: "chevron.right") { go(session.step(1)) }.disabled(session.step(1) == nil)
    }

    private var startButton: some View {
        Button("Return to the Start", systemImage: "arrow.uturn.backward") { Task { await session.returnToStart() } }
    }

    private var revisionList: some View {
        ForEach((session.revisions?.sessions ?? []).reversed()) { v in
            Button(Self.when(v.lastAt)) { go(v.lastEventID) }
        }
    }

    private var branchList: some View {
        ForEach(session.revisions?.branches ?? []) { b in
            Button(Self.when(b.lastAt) + (b.current == true ? " — the work's own" : "")) { go(b.tipEventID, through: b.tipEventID) }
        }
    }

    private var compareList: some View {
        ForEach((session.revisions?.sessions ?? []).reversed()) { v in
            Button(Self.when(v.lastAt)) { Task { await session.compare(with: v.lastEventID) } }
        }
    }

    private func go(_ eventID: String?, through tip: String? = nil) {
        guard let eventID else { return }
        Task { await session.go(to: eventID, through: tip) }
    }

    static func when(_ iso: String) -> String {
        (try? Date(iso, strategy: .iso8601)).map { $0.formatted(date: .abbreviated, time: .shortened) } ?? iso
    }
}

// MARK: — Opening (Q7)

@MainActor enum Palimpsest {
    static func session(_ work: KeepWork, at target: PalimpsestTarget, env: AppEnvironment) -> PalimpsestSession {
        let session = PalimpsestSession(work: work, title: env.trunk.name(of: work), start: target, engine: env.engine)
        session.mosaics = env.trunk.mosaics
        return session
    }

    /// Opens `work` at `target`: on the Mac its window (one per work, reused); on iPad and iPhone full screen.
    static func open(_ work: KeepWork, at target: PalimpsestTarget, env: AppEnvironment) {
        let session = session(work, at: target, env: env)
        #if os(macOS)
        PalimpsestWindows.show(session)
        #else
        env.trunk.palimpsest = session
        #endif
    }

    /// A Trunk object's work and where it opens: an entry at its passage, a Folio at its kept session.
    static func open(_ o: TrunkObject, env: AppEnvironment) {
        if o.kind == .folio || o.kind == .found {
            guard let w = env.keep.work(o.id) else { return }
            return open(w, at: PalimpsestTarget(eventID: nil), env: env)
        }
        guard let e = env.trunk.entry(o.id) else { return }
        open(e.provenance, env: env) { env.trunk.error = $0 }
    }

    /// SP-314 Q12: where a passage came from, in the version whose history holds it.
    static func open(_ p: TrunkEntry.Provenance, env: AppEnvironment, failed: @escaping (String) -> Void) {
        Task {
            guard let w = await env.keep.holding(p) else { return failed("Its work is not in the Keep or the Trunk, so it cannot be read.") }
            open(w, at: PalimpsestTarget(eventID: p.eventID, sceneID: p.sceneID, offsetUtf8: p.offsetUtf8, lengthUtf8: p.length), env: env)
        }
    }
}

#if os(macOS)
/// Q3 on the Mac: one window per work (SP-314: per version), brought forward and moved to the new place when opened again.
@MainActor enum PalimpsestWindows {
    private static var open: [String: (window: NSWindow, session: PalimpsestSession)] = [:]

    static func show(_ s: PalimpsestSession) {
        let id = s.work.version ?? s.work.projectID
        if let o = open[id] { o.window.close() }   // a new place: the new session takes the window's place
        let host = NSHostingController(rootView: PalimpsestView(session: s))
        host.sceneBridgingOptions = [.toolbars, .title]
        let w = NSWindow(contentViewController: host)
        w.title = s.title
        w.subtitle = "Spyglass"
        w.styleMask = [.titled, .closable, .miniaturizable, .resizable]
        w.isReleasedWhenClosed = false
        w.setContentSize(NSSize(width: 820, height: 860))
        w.setFrameAutosaveName("Inkwyn.Palimpsest")
        open[id] = (w, s)
        NotificationCenter.default.addObserver(forName: NSWindow.willCloseNotification, object: w, queue: .main) { _ in
            MainActor.assumeIsolated { if open[id]?.window === w { open[id] = nil } }
        }
        w.makeKeyAndOrderFront(nil)
    }
}
#endif

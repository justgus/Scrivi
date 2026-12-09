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
    func make(_ kind: ArcadeMark.Kind, on t: ArcadeMarkTarget, open: Bool = false) {
        // the same kind on the same passage again: the one already there, not a second (live pass, SP-272)
        if let same = marks.first(where: { $0.kind == kind && $0.locator == t.locator }) {
            inspected = ArcadeMarkInspection(markIDs: [same.markID], rect: t.rect)
            return
        }
        guard let m = perform(.create(collectedID: work.collectedID, kind: kind, locator: t.locator, fraction: t.fraction,
                                      excerpt: t.excerpt), "Add \(kind.title)") else { return }
        if open { inspected = ArcadeMarkInspection(markIDs: [m.markID], rect: t.rect) }
    }

    func markSelection(_ kind: ArcadeMark.Kind, open: Bool = false) async {
        guard let t = await selectionHandler?() else { return }
        make(kind, on: t, open: open)
    }

    func selectionCommands(_ t: ArcadeMarkTarget) -> [(title: String, run: () -> Void)] {
        [("Highlight", { [weak self] in self?.make(.highlight, on: t) }),
         ("Add Note…", { [weak self] in self?.make(.annotation, on: t, open: true) }),
         ("Quotation", { [weak self] in self?.make(.quotation, on: t) }),
         ("Citation…", { [weak self] in self?.make(.citation, on: t, open: true) })]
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
    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 8) {
            Image(systemName: mark.kind.symbol).foregroundStyle(mark.kind.color).frame(width: 18)
            VStack(alignment: .leading, spacing: 2) {
                Text(mark.name).lineLimit(2)
                if let note = mark.note, !note.isEmpty { Text(note).font(.caption).foregroundStyle(.secondary).lineLimit(2) }
            }
        }
        .accessibilityElement(children: .combine)
        .accessibilityLabel(mark.spoken)
    }
}

private struct ArcadeMarkEditor: View {
    let session: ArcadeReaderSession
    let mark: ArcadeMark
    @State private var note = ""
    @State private var label = ""
    @State private var history: [ArcadeHistoryEntry]?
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
                }
                Spacer()
                Button("Delete", role: .destructive) { session.delete(mark); session.inspected = nil }
            }
            DisclosureGroup("History") {
                if let history {
                    ForEach(Array(history.enumerated().reversed()), id: \.offset) { _, e in
                        VStack(alignment: .leading) {
                            Text(e.op.capitalized).font(.caption.bold())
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
                    Button { session.listing = false; session.go(to: m) } label: { ArcadeMarkRow(mark: m) }.buttonStyle(.plain)
                }
            }
        }
        .frame(minWidth: 300, minHeight: 360)
        #if os(iOS)
        .presentationDetents([.medium, .large])
        #endif
    }
}

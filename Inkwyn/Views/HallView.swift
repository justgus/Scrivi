import SwiftUI
import ImageIO
import Synchronization
import UniformTypeIdentifiers
#if os(macOS)
import AppKit
#else
import UIKit
import QuickLook
#endif

// EP-063 S2 (SP-261): the Hall's surface, Tell this Story…, Read this Work, Return to Production…. Rulings: the Sprint.
//   Q3 — a grid of covers (artwork.png, or a title card), newest first; title and date beneath.
//   Q4 — the Tell sheet says what will be preserved and which tabs it joins; quiet afterwards (a word, no navigation).
//   Q5/Q6 — the reader: read-only, the edition's own typography, its place kept on this device; paginated since SP-262.
//   Q8 — Tell a Story, near the bottom like Begin a Story, always; it lists the Keep's works (the Shelf's too).
//   Q9 — at compact width the tabs are a picker; a full-screen reader on iPhone.

struct HallSurface: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.scenePhase) private var scenePhase
    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var sizeClass
    #endif
    @State private var cellWidth: CGFloat = 150   // SP-264 Q7: the adaptive grid's cells share one width
    @State private var dropHint: HallDropHint?
    @State private var gridWidth: CGFloat = 0   // SP-269 Q11: how many columns, so a Group knows whether it fits one row

    var body: some View {
        let hall = env.hall
        let tabs = hall.tabs   // SP-264: the core's, in its arrangement
        let tab = hall.shownTab
        VStack(spacing: 16) {
            if !hall.folder.available {   // SP-277 R7: the Hall says where it is kept, and that it is not there
                Spacer()
                HallFolderUnavailable()
                Spacer()
            } else if let tab {
                picker(tabs, shown: tab).padding(.top, 72).padding(.horizontal, 24)
                if hall.finding { HallFindBar(tab: tab).padding(.horizontal, 24) }   // SP-264 Q10
                grid(tab)
            } else {
                Spacer()
                VStack(spacing: 12) {   // Q8: the glyph, name and invitation above an empty grid
                    Image(Destination.hall.glyph).resizable().scaledToFit().frame(width: 64, height: 64).foregroundStyle(.secondary)
                    Text(Destination.hall.name).font(.largeTitle.weight(.semibold))
                    Text(Destination.hall.invitation).font(.title3).foregroundStyle(.secondary)
                }
                Spacer()
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .coordinateSpace(.named(HallModel.groundSpace))
        .background {   // SP-265 Q5: the Ground — the tree and the Weave, fixed while the grid scrolls over them
            ZStack { Rectangle().fill(.background); HallGroundLayer() }
        }
        .overlay(alignment: .bottom) {
            Button { hall.choosingWork = true } label: { Text("Tell a Story").font(.title3) }
                .buttonStyle(.borderedProminent)
                .padding(.bottom, 24)
        }
        .overlay(alignment: .top) {
            if let error = hall.error {
                Text(error).font(.callout).foregroundStyle(.red).padding(.top, 64).padding(.horizontal)
                    .onTapGesture { hall.error = nil }
            }
        }
        .task {   // each time the Hall is shown (Q4: it refreshes when shown)
            await hall.load()
            hall.arrival.play(reduceMotion: reduceMotion)   // SP-280: the first showing in a launch only
        }
        .endsArrival(hall.arrival)
        .onChange(of: scenePhase) { _, phase in   // SP-277 live pass step 8: the folder may have gone while the app was away
            if phase == .active { Task { await hall.recheckFolder() } }
        }
        .onChange(of: env.penNames) { Task { await hall.load() } }   // I-0409: a renamed pen name renames its tab now
        // SP-264 Q11: the Hall's own undo stack answers Edit ▸ Undo / Redo (and ⌘Z) while the Hall is shown.
        .background(DestinationUndoResponder(undoManager: hall.undoManager, claim: !hall.finding, token: hall.selectedID))
        .background {   // SP-264 Q10: ⌘F (Find… is in the destination menu too)
            Button("Find…") { hall.finding = true }.keyboardShortcut("f", modifiers: .command)
                .opacity(0).frame(width: 0, height: 0).accessibilityHidden(true).disabled(tab == nil)
        }
        .sheet(isPresented: Bindable(hall).choosingFolder) {   // SP-277 R2, Q7: once per device
            HallFolderChoice { hall.choosingFolder = false }.padding(24).frame(minWidth: 420).interactiveDismissDisabled()
        }
        .sheet(item: Bindable(hall).grouping) { HallGroupSheet(request: $0) }   // SP-264 Q6
        .sheet(item: Bindable(hall).renaming) { HallRenameSheet(rename: $0) }   // SP-264 Q8
        .sheet(isPresented: Bindable(hall).organizing) { if let tab { HallOrganizeSheet(tab: tab) } }   // SP-264 Q9
        // T-0777: removing deletes — so it asks, and names what goes.
        .confirmationDialog("Remove \(hall.duplicates.count == 1 ? "a duplicate edition" : "\(hall.duplicates.count) duplicate editions")?",
                            isPresented: Bindable(hall).confirmingCollapse, titleVisibility: .visible) {
            Button("Remove", role: .destructive) { Task { await hall.collapseDuplicates() } }
            Button("Cancel", role: .cancel) {}
        } message: {
            Text(HallModel.collapseMessage(hall.duplicates, editions: hall.editions))
        }
        .sheet(item: Bindable(hall).informing) { LiteraryInformationSheet(edition: $0) }   // SP-262 Q8
        .sheet(item: Bindable(hall).historyOf) { EditionHistorySheet(edition: $0) }        // SP-262 Q9
        #if os(iOS)
        .sheet(item: Binding(get: { Self.phone ? nil : hall.reading }, set: { hall.reading = $0 })) { EditionReaderView(edition: $0) }
        .fullScreenCover(item: Binding(get: { Self.phone ? hall.reading : nil }, set: { hall.reading = $0 })) {
            EditionReaderView(edition: $0)
        }
        .quickLookPreview(Bindable(hall).lookingAt)   // SP-263 Q4: an admitted PDF
        #endif
    }

    #if os(iOS)
    private static var phone: Bool { UIDevice.current.userInterfaceIdiom == .phone }
    #endif

    /// Q1, Q9: a tab per pen name — a segmented control, or a picker at compact width.
    @ViewBuilder private func picker(_ tabs: [HallTab], shown: HallTab) -> some View {
        let hall = env.hall
        let selection = Binding(get: { shown.id }, set: { hall.show($0) })   // SP-264 Q14: remembered
        let p = Picker("Pen Name", selection: selection) {
            ForEach(tabs) { Text($0.name).tag($0.id).accessibilityLabel("\($0.name), \($0.editions.count) told") }
        }
        #if os(iOS)
        if sizeClass == .compact { p.pickerStyle(.menu) } else { p.pickerStyle(.segmented).labelsHidden().frame(maxWidth: 640) }
        #else
        p.pickerStyle(.segmented).labelsHidden().frame(maxWidth: 640)
        #endif
    }

    private func grid(_ tab: HallTab) -> some View {
        let hall = env.hall
        let (lo, hi, gap): (CGFloat, CGFloat, CGFloat) = switch hall.arrangement.spacing {   // SP-264 Q9
        case "compact": (130, 190, 18)
        case "spacious": (180, 260, 44)
        default: (150, 220, 28)
        }
        // SP-269 Q11: an open Group that would need more than one row opens as one band, through the shared presenter.
        let inner = max(lo, gridWidth - 48)
        let columns = max(1, Int((inner + gap) / (lo + gap)))
        let banded = Set(tab.items.compactMap { item -> String? in
            guard case .group(let g, _, let m) = item, hall.openGroups.contains(g), m.count > columns else { return nil }
            return g
        })
        let cells = Self.cells(tab, open: hall.openGroups.subtracting(banded))
        let segments = Self.segments(cells, banded: banded)
        let cellCoverHeight = (inner - gap * CGFloat(columns - 1)) / CGFloat(columns) * 1.5
        return ScrollViewReader { proxy in
            ScrollView {
                LazyVStack(spacing: gap) {
                    ForEach(segments) { segment in
                        if !segment.cells.isEmpty {
                            LazyVGrid(columns: [GridItem(.adaptive(minimum: lo, maximum: hi), spacing: gap)], spacing: gap) {
                                ForEach(segment.cells) { cell in placed(cell, tab: tab, gap: gap) }
                            }
                        }
                        if case .group(let item, let members)? = segment.band {
                            band(item, members, tab: tab, width: inner, coverHeight: min(cellCoverHeight, 330), gap: gap)
                        }
                    }
                }
                .padding(24)
                .padding(.bottom, 64)   // clear of Tell a Story
                .animation(reduceMotion ? nil : .easeInOut(duration: 0.2), value: cells.map(\.id))
            }
            .onGeometryChange(for: CGFloat.self, of: { $0.size.width }) { gridWidth = $0 }
            .onChange(of: hall.scrollTarget) { _, id in   // Q10: Find… steps to a match
                guard let id else { return }
                withAnimation(reduceMotion ? nil : .default) { proxy.scrollTo(id, anchor: .center) }
                hall.scrollTarget = nil
            }
        }
        // A click or tap off every cover deselects (live pass step 10); a cover's own tap wins over this one.
        .contentShape(Rectangle())
        .onTapGesture { hall.selectedID = nil }
        #if os(macOS)
        .onExitCommand { hall.selectedID = nil }
        #endif
        .transaction { if reduceMotion { $0.animation = nil } }   // Q10
    }

    /// One cell in the grid: where the Weave answers it, its drag and its drop.
    private func placed(_ cell: HallCell, tab: HallTab, gap: CGFloat) -> some View {
        let hall = env.hall
        return cellView(cell, tab: tab)
            .onGeometryChange(for: CGFloat.self, of: { $0.size.width }) { cellWidth = $0; hall.coverWidth = $0 }
            // SP-266 Q9: where the Weave answers this cover — its centre in the Ground's space (the grid scrolls over it)
            .onGeometryChange(for: CGPoint.self, of: { let f = $0.frame(in: .named(HallModel.groundSpace)); return CGPoint(x: f.midX, y: f.midY) }) {
                hall.coverCentres[cell.id] = $0
            }
            .overlay { dropMark(cell, gap: gap) }
            .onDrag {   // Q7: one drag, one op; a cancelled one performs nothing
                hall.dragging = cell.id
                return NSItemProvider(object: cell.id as NSString)
            }
            .onDrop(of: [.text], delegate: HallDrop(cell: cell, tab: tab, hall: hall, width: cellWidth, hint: $dropHint))
            .id(cell.id)
    }

    /// SP-269 Q11: a large open Group's members on one band — side by side, overlapping, then a carousel; the front cover
    /// drags out, reads and has its menu as a member's cell does.
    private func band(_ item: HallItem, _ members: [Edition], tab: HallTab, width: CGFloat, coverHeight: CGFloat, gap: CGFloat) -> some View {
        let hall = env.hall
        return GroupPresenter(ids: members.map(\.editionID), aspects: Array(repeating: 2.0 / 3.0, count: members.count),
                              coverHeight: coverHeight, gap: gap / 2, maxWidth: width - 16,
                              featured: hall.featured(item.id, in: tab.id),
                              onFeature: { hall.feature(item.id, $0, in: tab.id) }) { id, _ in
            if let e = members.first(where: { $0.editionID == id }) {
                let cell = HallCell.edition(e, group: item.id)
                editionInteractions(EditionCover(edition: e)
                                        .overlay(RoundedRectangle(cornerRadius: 4).stroke(Color.accentColor, lineWidth: hall.selectedID == id ? 3 : 0)),
                                    e, group: item.id, tab: tab)
                    .onGeometryChange(for: CGPoint.self, of: { let f = $0.frame(in: .named(HallModel.groundSpace)); return CGPoint(x: f.midX, y: f.midY) }) {
                        hall.coverCentres[id] = $0
                    }
                    .overlay { dropMark(cell, gap: gap) }
                    .onDrag {
                        hall.dragging = id
                        return NSItemProvider(object: id as NSString)
                    }
                    .onDrop(of: [.text], delegate: HallDrop(cell: cell, tab: tab, hall: hall, width: coverHeight * 2 / 3, hint: $dropHint))
                    .id(id)
            }
        }
        .padding(8)
        .frame(maxWidth: .infinity)
        .background(RoundedRectangle(cornerRadius: 8).fill(Color.accentColor.opacity(0.07)))
        .accessibilityElement(children: .contain)
        .accessibilityLabel(groupName(item))
    }

    private func groupName(_ item: HallItem) -> String { if case .group(_, let n, _) = item { n } else { "" } }

    /// SP-264 Q5: a tab's cells — its items, and an open Group's members after it.
    static func cells(_ tab: HallTab, open: Set<String>) -> [HallCell] {
        let byID = Dictionary(tab.editions.map { ($0.editionID, $0) }, uniquingKeysWith: { a, _ in a })
        return tab.items.flatMap { item -> [HallCell] in
            switch item {
            case .edition(let id): return byID[id].map { [.edition($0, group: nil)] } ?? []
            case .group(let g, _, let m):
                let members = m.compactMap { byID[$0] }
                return [.group(item, members)] + (open.contains(g) ? members.map { .edition($0, group: g) } : [])
            }
        }
    }

    /// SP-269 Q11: the grid cut after each banded Group's cell, its band following.
    struct Segment: Identifiable {
        let id: String
        var cells: [HallCell]
        var band: HallCell?
    }

    static func segments(_ cells: [HallCell], banded: Set<String>) -> [Segment] {
        var out = [Segment(id: "start", cells: [], band: nil)]
        for cell in cells {
            out[out.count - 1].cells.append(cell)
            if case .group(let item, _) = cell, banded.contains(item.id) {
                out[out.count - 1].band = cell
                out.append(Segment(id: "after:" + item.id, cells: [], band: nil))
            }
        }
        return out
    }

    @ViewBuilder private func cellView(_ cell: HallCell, tab: HallTab) -> some View {
        let hall = env.hall
        let selected = hall.selectedID == cell.id
        switch cell {
        case .edition(let e, let group):
            editionCell(e, group: group, tab: tab, selected: selected)
        case .group(let item, let members):
            let open = hall.openGroups.contains(item.id)
            let name = if case .group(_, let n, _) = item { n } else { "" }
            VStack(spacing: 6) {
                GroupCover(members: members)
                    .overlay(RoundedRectangle(cornerRadius: 4).stroke(Color.accentColor, lineWidth: selected ? 3 : 0))
                Text(name).font(.headline).lineLimit(2).multilineTextAlignment(.center)
                Text("\(members.count) editions").font(.caption).foregroundStyle(.secondary)
            }
            .padding(open ? 8 : 0)
            .background { if open { RoundedRectangle(cornerRadius: 8).fill(Color.accentColor.opacity(0.07)) } }
            .recedes(hall.recedes(item))
            .contentShape(Rectangle())
            .onTapGesture(count: 2) { hall.toggleOpen(item.id) }   // Q5: opens in place; again closes
            .onTapGesture { hall.selectedID = item.id; hall.stirWeave(at: item.id) }   // SP-266 Q9
            .contextMenu { HallActions.arrange(item.id, tab, env) }
            .accessibilityElement(children: .ignore)
            .accessibilityLabel("\(name), a Group of \(members.count) editions, \(open ? "open" : "closed")")
            .accessibilityAddTraits(.isButton)
            .accessibilityAction { hall.toggleOpen(item.id) }
            .accessibilityActions { HallActions.arrange(item.id, tab, env) }
        }
    }

    private func editionCell(_ e: Edition, group: String?, tab: HallTab, selected: Bool) -> some View {
        editionInteractions(VStack(spacing: 6) {
            EditionCover(edition: e)
                .overlay(RoundedRectangle(cornerRadius: 4).stroke(Color.accentColor, lineWidth: selected ? 3 : 0))
            Text(e.displayName.isEmpty ? "Untitled" : e.displayName).font(.headline).lineLimit(2)
                .multilineTextAlignment(.center)
            Text([HallModel.editionLabel(e), HallModel.toldDate(e)].compactMap { $0 }.joined(separator: " · "))
                .font(.caption).foregroundStyle(.secondary)   // T-0776
        }
        .padding(group == nil ? 0 : 8)
        .background {   // Q5: an open Group's members on a faint band
            if group != nil { RoundedRectangle(cornerRadius: 8).fill(Color.accentColor.opacity(0.07)) }
        }, e, group: group, tab: tab)
    }

    /// An edition's taps, menu and VoiceOver actions — its cell's, and its cover's on a band (SP-269 Q11).
    private func editionInteractions(_ content: some View, _ e: Edition, group: String?, tab: HallTab) -> some View {
        let hall = env.hall
        var inGroup = ""
        if let group, case .group(_, let n, _)? = tab.items.first(where: { $0.id == group }) { inGroup = ", in \(n)" }
        return content
        .recedes(hall.recedes(.edition(e.editionID)))
        .contentShape(Rectangle())
        .onTapGesture(count: 2) { HallActions.read(e, env) }   // Q5: double-click (tap on iPad and iPhone)
        .onTapGesture { hall.selectedID = e.editionID; hall.stirWeave(at: e.editionID) }   // SP-266 Q9
        .contextMenu {   // a long press on iPad and iPhone (Q9)
            HallActions.menu(e, env)
            Divider()
            HallActions.arrange(e.editionID, tab, env)
        }
        .accessibilityElement(children: .ignore)
        .accessibilityLabel(HallModel.spokenLabel(e) + inGroup)
        .accessibilityAddTraits(.isButton)
        .accessibilityAction { HallActions.read(e, env) }
        .accessibilityAction(named: "Read this Work") { HallActions.read(e, env) }
        .accessibilityAction(named: "Return to Production") { HallActions.returnToProduction(e, env) }
        .accessibilityAction(named: "Make a Working Copy") { Task { await env.makeWorkingCopy(e) } }
        .accessibilityAction(named: "Edition History") { hall.historyOf = e }
        .accessibilityAction(named: "Literary Information") { hall.informing = e }
        .accessibilityActions { HallActions.arrange(e.editionID, tab, env) }   // Q8: every gesture's command
    }

    /// Q7: where a drop will land — a bar before or after the cell, or a frame round it (grouping).
    @ViewBuilder private func dropMark(_ cell: HallCell, gap: CGFloat) -> some View {
        if let hint = dropHint, hint.cell == cell.id {
            switch hint.zone {
            case .onto: RoundedRectangle(cornerRadius: 8).stroke(Color.accentColor, lineWidth: 3)
            case .before, .after:
                Capsule().fill(Color.accentColor).frame(width: 4)
                    .frame(maxWidth: .infinity, alignment: hint.zone == .before ? .leading : .trailing)
                    .offset(x: (hint.zone == .before ? -1 : 1) * gap / 2)
            }
        }
    }
}

/// SP-264 Q5: one cell of the grid — an edition (a member of `group`, shown while it is open), or a Group.
enum HallCell: Identifiable {
    case edition(Edition, group: String?)
    case group(HallItem, [Edition])
    var id: String {
        switch self { case .edition(let e, _): e.editionID; case .group(let g, _): g.id }
    }
}

/// Q7: where a drop is pointing.
struct HallDropHint: Equatable {
    enum Zone { case before, onto, after }
    let cell: String
    let zone: Zone
}

/// Q7: a cover dropped between covers reorders; onto a cover or a Group, asks for a name (Q6); a member dropped between
/// covers leaves its Group there. Only `performDrop` changes anything, so a cancelled drag changes nothing.
private struct HallDrop: DropDelegate {
    let cell: HallCell
    let tab: HallTab
    let hall: HallModel
    let width: CGFloat
    @Binding var hint: HallDropHint?

    /// The outer quarters are before / after, the middle onto; a member's cell takes only onto (its Group).
    @MainActor private func zone(_ info: DropInfo) -> HallDropHint.Zone? {
        guard let dragged = hall.dragging, dragged != cell.id else { return nil }
        let draggedTop = hall.index(of: dragged, in: tab) != nil
        let draggedEdition = draggedTop && !tab.items.contains { if case .group(let g, _, _) = $0 { g == dragged } else { false } }
        if case .edition(_, let g?) = cell {   // onto an open Group's member: into that Group
            return draggedEdition && g != dragged ? .onto : nil
        }
        let x = info.location.x
        if x < width / 4 { return .before }
        if x > width * 3 / 4 { return .after }
        // Groups do not nest; only a top-level edition is grouped, never into its own Group.
        return draggedEdition ? .onto : nil
    }

    func validateDrop(info: DropInfo) -> Bool { MainActor.assumeIsolated { hall.dragging != nil } }

    func dropUpdated(info: DropInfo) -> DropProposal? {
        MainActor.assumeIsolated {
            let z = zone(info)
            hint = z.map { HallDropHint(cell: cell.id, zone: $0) }
            hall.holdWeave(at: cell.id)   // SP-266 Q9: the drag's disturbance, moving from cover to cover
            return DropProposal(operation: z == nil ? .forbidden : .move)
        }
    }

    func dropExited(info: DropInfo) {
        MainActor.assumeIsolated {
            if hint?.cell == cell.id { hint = nil }
            hall.releaseWeave()   // it relaxes where it is — also when the drag is cancelled outside every cover
        }
    }

    func performDrop(info: DropInfo) -> Bool {
        MainActor.assumeIsolated {
            defer { hint = nil; hall.dragging = nil; hall.releaseWeave() }
            guard let z = zone(info), let dragged = hall.dragging else { return false }
            switch (z, cell) {
            case (.onto, .edition(_, let g?)):
                hall.grouping = GroupingRequest(tab: tab.id, dragged: dragged, target: g)
            case (.onto, _):
                hall.grouping = GroupingRequest(tab: tab.id, dragged: dragged, target: cell.id)
            case (_, _):
                guard let t = hall.index(of: cell.id, in: tab) else { return false }
                let after = z == .after ? 1 : 0
                if let from = hall.index(of: dragged, in: tab) {
                    hall.move(dragged, to: t + after - (from < t ? 1 : 0), in: tab)
                } else {
                    hall.removeFromGroup(dragged, in: tab, at: t + after)
                }
            }
            return true
        }
    }
}

extension View {
    /// Q10: Find… recedes what does not match — faded and desaturated; nothing moves.
    func recedes(_ yes: Bool) -> some View { opacity(yes ? 0.3 : 1).saturation(yes ? 0 : 1) }
}

/// Q5: a Group's cell — up to three of its covers, overlapping, each edge showing; each keeps its own ornament (Q12).
private struct GroupCover: View {
    let members: [Edition]
    var body: some View {
        Color.clear.aspectRatio(2.0 / 3.0, contentMode: .fit).overlay {
            GeometryReader { g in
                let shown = Array(members.prefix(3).enumerated())
                ZStack(alignment: .topLeading) {
                    ForEach(shown.reversed(), id: \.element.editionID) { i, e in   // the first in front
                        EditionCover(edition: e)
                            .frame(width: g.size.width * 0.8)
                            .offset(x: CGFloat(i) * g.size.width * 0.1, y: CGFloat(i) * g.size.height * 0.05)
                    }
                }
            }
        }
    }
}

/// The Hall's commands — the cover's context menu and the destination menu share them (Q10).
@MainActor enum HallActions {
    @ViewBuilder static func menu(_ e: Edition, _ env: AppEnvironment) -> some View {
        Button("Read this Work") { read(e, env) }
        if env.hall.returnable.contains(e.editionID) {   // Q7: only when this device can find the project (found off the main thread)
            Button("Return to Production…") { returnToProduction(e, env) }
        } else if e.isRead && e.originalPath != nil {   // SP-263 Q7: a readable admitted work with no project here
            Button("Make a Working Copy…") { Task { await env.makeWorkingCopy(e) } }
        }
        // SP-263 Q8: File ▸ Export ▸ Manuscript's items and order; an admitted work adds its original, a PDF or EPUB has only that.
        Menu("Export Work") {
            if e.isRead {
                ForEach(ExportFormat.allCases, id: \.self) { f in Button(f.label) { Task { await env.exportWork(e, format: f) } } }
            }
            if e.originalPath != nil {
                if e.isRead { Divider() }
                Button("The Original…") { Task { await env.exportOriginal(e) } }
            }
        }
        Divider()
        Button("Edition History…") { env.hall.historyOf = e }          // SP-262 Q9
        Button("Literary Information…") { env.hall.informing = e }     // SP-262 Q8
    }

    /// SP-264 Q8: the arranging commands for a cell (an edition, a Group's member, or a Group) — its context menu, the
    /// destination menu for the chosen cell, and VoiceOver's actions.
    @ViewBuilder static func arrange(_ id: String, _ tab: HallTab, _ env: AppEnvironment) -> some View {
        let hall = env.hall
        if hall.group(of: id, in: tab) != nil {
            Button("Remove from Group") { hall.removeFromGroup(id, in: tab) }
        } else if let at = hall.index(of: id, in: tab) {
            if case .group(let g, let name, _) = tab.items[at] {
                Button(hall.openGroups.contains(g) ? "Close Group" : "Open Group") { hall.toggleOpen(g) }
                Button("Rename Group…") { hall.renaming = GroupRename(tab: tab.id, group: g, name: name) }
                Button("Ungroup") { hall.ungroup(g, in: tab) }
            } else {
                Button("Group with…") { hall.grouping = GroupingRequest(tab: tab.id, dragged: id, target: nil) }
                    .disabled(tab.items.count < 2)
            }
            Button("Move Earlier") { hall.nudge(id, by: -1, in: tab) }.disabled(at == 0)
            Button("Move Later") { hall.nudge(id, by: 1, in: tab) }.disabled(at == tab.items.count - 1)
        }
    }

    static func read(_ e: Edition, _ env: AppEnvironment) {
        env.hall.selectedID = e.editionID
        guard e.isRead else { return env.readOriginal(e) }   // SP-263 Q4: a PDF or EPUB, in the system's viewer
        #if os(macOS)
        EditionReaderWindows.show(e, env: env)
        #else
        env.hall.reading = e
        #endif
    }

    /// Q7: opens the project as it is now; the edition is untouched. A project gone by now is reported, never crashed on.
    static func returnToProduction(_ e: Edition, _ env: AppEnvironment) {
        guard let id = e.workProjectID else { return }
        Task {
            if await env.ensureOpenAndShow(projectID: id) == nil, env.projectError == nil {
                env.projectError = ScriviError(code: -1, message: "“\(e.displayName)” could not be found.")
            }
        }
    }
}

/// Q3: the edition's artwork, or a plain title card when it has none.
struct EditionCover: View {
    let edition: Edition
    @Environment(\.colorScheme) private var scheme
    @Environment(AppEnvironment.self) private var env
    @State private var art: Image?

    var body: some View {
        // The 2:3 frame is fixed first and the art laid over it: a scaledToFill image inside the sized view grew the view to the
        // image's own proportions, so the clip clipped nothing (live pass step 5).
        Color.clear.aspectRatio(2.0 / 3.0, contentMode: .fit).overlay {
            if let art {
                art.resizable().scaledToFill()
            } else {
                (scheme == .dark ? Color(white: 0.32) : Color(red: 0.985, green: 0.972, blue: 0.945))   // as FolioShape's paper
                VStack(spacing: 8) {
                    Text(edition.displayName.isEmpty ? "Untitled" : edition.displayName)
                        .font(.system(.title3, design: .serif).weight(.semibold))
                    if !edition.subtitle.isEmpty { Text(edition.subtitle).font(.system(.callout, design: .serif)).italic() }
                    if !edition.authors.isEmpty {
                        Text(edition.authors.map(\.displayName).joined(separator: " & ")).font(.system(.caption, design: .serif))
                    }
                }
                .multilineTextAlignment(.center)
                .foregroundStyle(.primary)
                .padding(12)
            }
        }
        .clipShape(RoundedRectangle(cornerRadius: 4))
        .overlay {   // SP-264 Q12: on the edge, the art untouched; one gilt tone, lighter in the dark
            EditionOrnament(coauthored: edition.authors.count > 1)
                .stroke(scheme == .dark ? Color(red: 0.88, green: 0.75, blue: 0.45) : Color(red: 0.66, green: 0.50, blue: 0.20),
                        lineWidth: 1)
                .accessibilityHidden(true)
        }
        .shadow(radius: 2, y: 1)
        // SP-277 live pass step 8: read off the main thread — on a shared folder that stops answering, a read waits there
        // (the title card shows meanwhile); a cover that cannot be read has the Hall ask whether its folder is still there.
        .task(id: edition.artworkPath) {
            guard let path = edition.artworkPath else { art = nil; return }
            let decoded = await HallModel.offPool { () -> CGImage? in   // the path the core gave, decoded as NSImage(contentsOfFile:) did
                CGImageSourceCreateWithURL(URL(fileURLWithPath: path) as CFURL, nil).flatMap { CGImageSourceCreateImageAtIndex($0, 0, nil) }
            }
            art = decoded.map { Image(decorative: $0, scale: 1) }
            if art == nil { await env.hall.recheckFolder() }
        }
    }

    static func image(_ path: String) -> Image? {
        #if os(macOS)
        NSImage(contentsOfFile: path).map { Image(nsImage: $0) }
        #else
        UIImage(contentsOfFile: path).map { Image(uiImage: $0) }
        #endif
    }
}

// MARK: — Literary Information… and Edition History… (SP-262 Q8, Q9)

/// Q8: an edition's record, read-only — an edition never changes.
struct LiteraryInformationSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let edition: Edition

    var body: some View {
        let e = edition
        NavigationStack {
            Form {
                Section {
                    LabeledContent("Title", value: e.displayName.isEmpty ? "Untitled" : e.displayName)
                    if !e.subtitle.isEmpty { LabeledContent("Subtitle", value: e.subtitle) }
                    LabeledContent("Edition", value: HallModel.ordinalEdition(e))
                    LabeledContent(HallModel.toldVerb(e).capitalized, value: HallModel.toldDate(e))
                }
                Section("Authors") {
                    if e.authors.isEmpty { Text("No author is credited.").foregroundStyle(.secondary) }
                    ForEach(Array(e.authors.enumerated()), id: \.offset) { _, a in
                        LabeledContent(a.displayName, value: credit(a))
                    }
                }
                Section("The Work") {
                    LabeledContent("Form", value: HallModel.formName(e))
                    LabeledContent("Bar", value: e.literary.map { "\($0.bar.formatted()) words" } ?? "Not recorded")
                    LabeledContent("Words", value: HallModel.words(e))
                    if let from = e.source.admittedFrom {   // SP-263 AC4
                        LabeledContent("Admitted from", value: (from as NSString).lastPathComponent)
                        LabeledContent("Format", value: HallModel.formatName(e.source.format))
                    } else {
                        LabeledContent("Project at the Tell", value: e.source.projectTitleAtTell.isEmpty ? "Untitled" : e.source.projectTitleAtTell)
                    }
                }
                if !e.source.report.isEmpty {   // SP-263 AC4: what reading the original kept only as text, or left out
                    Section("Notes on the Admission") {
                        ForEach(ImportNotes.sentences(e.source.report), id: \.self) { Text($0) }
                    }
                }
                Section("Typography") {
                    let t = ManuscriptTypography(e.typography)
                    LabeledContent("Typeface", value: t.faceName)
                    LabeledContent("Size", value: "\(Int(t.size)) pt")
                    LabeledContent("Paragraph Indent", value: t.indent.rawValue.capitalized)
                }
            }
            .formStyle(.grouped)
            .navigationTitle("Literary Information")
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
        }
        .frame(minWidth: 420, minHeight: 480)
    }

    /// The pen name the credit is under: its name now, when it was renamed after the Tell.
    private func credit(_ a: Edition.Author) -> String {
        guard let id = a.penNameID else { return "Not a pen name" }
        guard let now = env.penNames.entries.first(where: { $0.id == id }) else { return "Pen name" }
        return now.name == a.displayName ? "Pen name" : "Pen name, now “\(now.name)”"
    }
}

/// Q9: the work's editions, oldest first; choosing one reads it. No comparison.
struct EditionHistorySheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let edition: Edition

    var body: some View {
        let editions = HallModel.history(of: edition, in: env.hall.editions)
        let projectExists = editions.first.map { env.hall.returnable.contains($0.editionID) } ?? false   // one work, one project
        NavigationStack {
            List(editions) { e in
                Button {
                    dismiss()
                    HallActions.read(e, env)
                } label: {
                    VStack(alignment: .leading, spacing: 2) {
                        Text(HallModel.ordinalEdition(e)).font(.headline)
                        Text("\(HallModel.toldVerb(e).capitalized) \(HallModel.toldDate(e)) · “\(from(e))” · \(HallModel.words(e))")
                            .font(.callout).foregroundStyle(.secondary)
                    }
                    .contentShape(Rectangle())
                }
                .buttonStyle(.plain)
                .accessibilityLabel("\(HallModel.ordinalEdition(e)), \(HallModel.toldVerb(e)) \(HallModel.toldDate(e)), \(HallModel.words(e))")
                .accessibilityHint("Reads this edition")
            }
            .safeAreaInset(edge: .bottom) {
                Text(projectExists ? "Its project is in the Keep." : "Its project cannot be found on this device.")
                    .font(.callout).foregroundStyle(.secondary).padding()
            }
            .navigationTitle(edition.displayName.isEmpty ? "Untitled" : edition.displayName)
            .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
        }
        .frame(minWidth: 420, minHeight: 360)
    }

    /// The project it was told from, or — SP-263 — the file it was admitted from.
    private func from(_ e: Edition) -> String {
        if let file = e.source.admittedFrom { return (file as NSString).lastPathComponent }
        return e.source.projectTitleAtTell.isEmpty ? "Untitled" : e.source.projectTitleAtTell
    }
}

// MARK: — Add a Completed Work… (SP-263 Q2, Q3, Q5, Q7)

/// Q2: what the file will be admitted as — filled from a read-only reading where it can be read. Admit or Cancel; afterwards,
/// quietly, what the reading kept only as text or left out. No navigation, unless a working copy was asked for.
struct AdmitSheet: View {
    @Environment(AppEnvironment.self) private var env
    let source: URL
    let done: () -> Void
    @State private var preview: AdmitResult?
    @State private var title = ""
    @State private var subtitle = ""
    @State private var authors: [String] = []
    @State private var newAuthor = ""
    @State private var form = LiteraryForm.novel
    @State private var workingCopy = false
    @State private var failure: String?
    @State private var admitting = false
    @State private var admitted: (edition: Edition, notes: [String])?
    @State private var scoped = false

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if let admitted {
                Text("“\(admitted.edition.displayName)” is in the Hall.").font(.title3)
                if !admitted.notes.isEmpty {
                    Text("Reading it kept some things only as text, or left them out:").foregroundStyle(.secondary)
                    ScrollView {
                        VStack(alignment: .leading, spacing: 8) { ForEach(admitted.notes, id: \.self) { Text($0) } }
                            .frame(maxWidth: .infinity, alignment: .leading)
                    }
                    .frame(maxHeight: 220)
                }
                HStack {
                    Spacer()
                    Button(workingCopy ? "Make the Working Copy…" : "Done") { finish(admitted.edition) }.keyboardShortcut(.defaultAction)
                }
            } else {
                Text("Add a Completed Work").font(.title2.weight(.semibold))
                Text(source.lastPathComponent).foregroundStyle(.secondary)
                if let p = preview {
                    Form {
                        TextField("Title", text: $title)
                        TextField("Subtitle", text: $subtitle)
                        Section("Authors") {
                            ForEach(Array(authors.enumerated()), id: \.offset) { i, name in
                                HStack {
                                    Text(name)
                                    Spacer()
                                    Button { authors.remove(at: i) } label: { Image(systemName: "minus.circle") }
                                        .buttonStyle(.borderless).accessibilityLabel("Remove \(name)")
                                }
                            }
                            HStack {
                                TextField("Add an author", text: $newAuthor).onSubmit(addAuthor)
                                Button("Add", action: addAuthor)
                                    .disabled(newAuthor.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                            }
                        }
                        Picker("Form", selection: $form) { ForEach(LiteraryForm.allCases) { Text($0.name).tag($0) } }
                        LabeledContent("Words", value: p.wordCount.map { $0.formatted() } ?? "Not counted")
                        if p.wordCount != nil {   // Q2: absent for a PDF or EPUB, which is not read
                            Toggle("Make a working copy", isOn: $workingCopy)
                        } else {
                            Text("A \(HallModel.formatName(p.format)) is kept as it is, not read: it opens in the system’s viewer.")
                                .font(.callout).foregroundStyle(.secondary)
                        }
                    }
                    .formStyle(.grouped)
                    if p.alreadyAdmitted != nil {   // Q5
                        Text("“\(source.lastPathComponent)” is already in the Hall.").foregroundStyle(.orange)
                    }
                } else if failure == nil {
                    ProgressView("Reading the file…")
                }
                if let failure { Text(failure).foregroundStyle(.red).fixedSize(horizontal: false, vertical: true) }
                HStack {
                    Spacer()
                    Button("Cancel", action: done).keyboardShortcut(.cancelAction)
                    Button(preview?.alreadyAdmitted == nil ? "Admit" : "Admit Again") { admit() }
                        .keyboardShortcut(.defaultAction).disabled(preview == nil || admitting)
                }
            }
        }
        .padding(24)
        .frame(minWidth: 440, minHeight: 420)
        .task { await load() }
        .onDisappear { if scoped { source.stopAccessingSecurityScopedResource() } }
    }

    private func addAuthor() {
        let name = newAuthor.trimmingCharacters(in: .whitespacesAndNewlines)
        if !name.isEmpty && !authors.contains(name) { authors.append(name) }
        newAuthor = ""
    }

    private func load() async {
        scoped = source.startAccessingSecurityScopedResource()   // held while the sheet is up (iOS's picker grants it)
        let engine = env.engine, root = env.appSupportRoot, path = source.path(percentEncoded: false)
        if !env.penNames.default.isEmpty { authors = [env.penNames.default] }   // Q2: the default pen name
        do {
            let p = try await Task.detached { try engine.bibliographyAdmit(appSupportRoot: root, sourcePath: path, preview: true) }.value
            title = p.title
            subtitle = p.subtitle
            form = LiteraryForm(rawValue: p.form) ?? .novel
            preview = p
        } catch {
            failure = "This file cannot be admitted: \(HallModel.reason(error))"
        }
    }

    private func admit() {
        admitting = true
        failure = nil
        let engine = env.engine, root = env.appSupportRoot, path = source.path(percentEncoded: false)
        let title = title, subtitle = subtitle, authors = authors, form = form.rawValue, force = preview?.alreadyAdmitted != nil
        Task {
            do {
                let r = try await Task.detached {
                    try engine.bibliographyAdmit(appSupportRoot: root, sourcePath: path, title: title, subtitle: subtitle,
                                                 authors: authors, form: form, force: force)
                }.value
                // A new author joined the pen-name menu (as a Tell's does): read it again, so the tab appears.
                env.penNames = (try? env.engine.getPenNames(appSupportRoot: env.appSupportRoot)) ?? env.penNames
                await env.hall.load()
                if let e = r.edition {
                    let notes = ImportNotes.sentences(r.report)
                    if notes.isEmpty { finish(e) } else { admitted = (e, notes) }
                }
            } catch {
                failure = "It was not admitted: \(HallModel.reason(error))"
            }
            admitting = false
        }
    }

    private func finish(_ e: Edition) {
        done()
        if workingCopy { Task { await env.makeWorkingCopy(e) } }
    }
}

// MARK: — Tell this Story… (Q4, Q8)

/// Q8: the Keep's works — the Shelf's included — to choose one to tell.
struct KeepWorkChooser: View {
    @Environment(AppEnvironment.self) private var env
    let done: () -> Void

    var body: some View {
        let keep = env.keep
        NavigationStack {
            Group {
                if keep.works.isEmpty {
                    Text("There are no works in the Keep.").foregroundStyle(.secondary)
                        .frame(maxWidth: .infinity, maxHeight: .infinity)
                } else {
                    List(keep.works) { w in
                        let summary: ProjectSummary? = if case .ready(let s) = keep.cards[w.projectID] { s } else { nil }
                        NavigationLink {
                            TellSheet(work: w) { _ in done() }   // SP-279 Q6: already in the Hall
                        } label: {
                            VStack(alignment: .leading) {
                                Text(summary.map { $0.title.isEmpty ? "Untitled" : $0.title } ?? (w.lastPath as NSString).lastPathComponent)
                                if let pen = summary?.penName { Text(pen).font(.caption).foregroundStyle(.secondary) }
                            }
                        }
                        .disabled(summary == nil)   // a work the Keep cannot reach cannot be told
                    }
                }
            }
            .navigationTitle("Tell a Story")
            .toolbar { ToolbarItem(placement: .cancellationAction) { Button("Cancel", action: done) } }
        }
        .frame(minWidth: 420, minHeight: 360)
        .task { if !keep.loaded { await keep.load() } }   // a launch straight into the Hall has not read the Keep yet
    }
}

/// Q4: what the Tell will preserve, and which pen names' tabs it joins; Cancel or Tell. Afterwards, a word. `done` says whether
/// a NEW edition was made — SP-279: the Keep's Tell then shows the Hall; the File menu's and the Hall's own do nothing more.
struct TellSheet: View {
    @Environment(AppEnvironment.self) private var env
    let work: KeepWork
    let done: (_ madeEdition: Bool) -> Void
    @State private var summary: ProjectSummary?
    @State private var subtitle = ""
    @State private var failure: String?
    @State private var telling = false
    @State private var told: String?
    @State private var madeEdition = false

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if env.hall.choosingFolder {   // SP-277 Q7: a first Tell asks where the Hall is kept, as the Hall's first opening does
                HallFolderChoice { env.hall.choosingFolder = false }
            } else if let told {
                Text(told).font(.title3)
                HStack { Spacer(); Button("Done") { done(madeEdition) }.keyboardShortcut(.defaultAction) }
            } else {
                Text("Tell this Story").font(.title2.weight(.semibold))
                if let s = summary {
                    let named = s.authors.filter { !$0.unnamed }.map(\.displayName)
                    Text(s.title.isEmpty ? "Untitled" : s.title).font(.title3)
                    if !subtitle.isEmpty { Text(subtitle).italic() }
                    Text("\(s.wordCount.formatted()) words")
                    Text(named.isEmpty ? "No author is credited." : "By " + ListFormatter.localizedString(byJoining: named))
                    Text("It will join: " + joins(named)).foregroundStyle(.secondary)
                    Text("The text and artwork are preserved as they are now. Later changes to the work never change it.")
                        .font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
                } else if failure == nil {
                    ProgressView()
                }
                if let failure { Text(failure).foregroundStyle(.red).fixedSize(horizontal: false, vertical: true) }
                HStack {
                    Spacer()
                    Button("Cancel") { done(false) }.keyboardShortcut(.cancelAction)
                    Button("Tell") { tell() }.keyboardShortcut(.defaultAction).disabled(summary == nil || telling)
                }
            }
        }
        .padding(24)
        .frame(minWidth: 400)
        .task {
            await env.hall.load()   // SP-277: where the Hall is kept, and whether this device has been asked
            await load()
        }
    }

    /// The tabs this Tell joins: each credited author's (the Tell adds a name the pen-name menu lacks), else Uncredited.
    private func joins(_ named: [String]) -> String {
        let pens = named.map { $0.trimmingCharacters(in: .whitespacesAndNewlines) }.filter { !$0.isEmpty }
        return pens.isEmpty ? "Uncredited" : ListFormatter.localizedString(byJoining: pens)
    }

    private func load() async {
        let engine = env.engine, work = work
        do {
            let (s, settings) = try await Task.detached {
                try KeepModel.withProjectPath(of: work) { path in
                    (try engine.projectSummary(projectRootPath: path), try? engine.getProjectSettings(projectRootPath: path).documentJSON)
                }
            }.value
            subtitle = settings.flatMap { $0.data(using: .utf8) }
                .flatMap { try? JSONSerialization.jsonObject(with: $0) as? [String: Any] }?[ProjectPreferences.subtitleKey] as? String ?? ""
            summary = s
        } catch {
            failure = "This work cannot be told: \((error as? ScriviError)?.message ?? error.localizedDescription)"
        }
    }

    private func tell() {
        telling = true
        Task {
            do {
                let unchanged = try await env.hall.tell(work)
                madeEdition = !unchanged
                // The Tell may have added a co-author to the pen-name menu: read it again, so the tab appears.
                env.penNames = (try? env.engine.getPenNames(appSupportRoot: env.appSupportRoot)) ?? env.penNames
                let title = "“\(summary.map { $0.title.isEmpty ? "Untitled" : $0.title } ?? "Untitled")”"
                told = unchanged ? "Nothing in \(title) has changed since it was last told, so no new edition was made."   // T-0777
                                 : "\(title) was told. It is in the Hall."
            } catch {
                failure = "It was not told: \((error as? ScriviError)?.message ?? error.localizedDescription)"
            }
            telling = false
        }
    }
}

// MARK: — Read this Work (Q5, Q6)

/// The edition's typography (Q6 (a)): what the Tell recorded, else the defaults.
extension ManuscriptTypography {
    init(_ t: Edition.Typography?) {
        self.init(faceName: t?.typeface ?? BundledFonts.manifest.default,
                  size: CGFloat(t?.textSize ?? Double(Self.defaultSize)),
                  indent: t?.paragraphIndent.flatMap(ParagraphIndent.init(rawValue:)) ?? Self.defaultIndent,
                  indentEm: CGFloat(t?.indentEm ?? Double(Self.defaultIndentEm)))
    }
}

extension NSAttributedString.Key {
    /// SP-273 Q11: a link's target ("https://…", "#name") on its words.
    static let readerLink = NSAttributedString.Key("inkwyn.reader.link")
    /// The names a link inside the text can go to, on the first character there: its `<a id>` anchors, a heading's slug.
    static let readerTargets = NSAttributedString.Key("inkwyn.reader.targets")
}

/// SP-273 Q10–Q11: a block's links and anchors taken out of its Markdown before it is styled — `[words](target)` leaves its
/// words (a `\]` in them is a `]`), `<a id="name"></a>` (or `name=`) leaves nothing — so a target's `_` or `*` is never read
/// as emphasis. An image (`![…](…)`) is left as it is.
struct ReaderLinkScan {
    var text: [UInt16] = []
    /// Per character of `text`: the index into `targets` of the link it is part of.
    var linkOf: [Int?] = []
    var targets: [String] = []
    /// Anchor names, by the index in `text` they precede.
    var anchors: [Int: [String]] = [:]
    /// Per character of `text`: its index in the block scanned (SP-289: styles found here land on the core's drawn text).
    var source: [Int] = []

    init(_ b: [UInt16]) {
        let n = b.count
        var i = 0
        func matches(_ s: String, at k: Int) -> Bool {
            let u = Array(s.utf16)
            return k + u.count <= n && Array(b[k..<k + u.count]) == u
        }
        while i < n {
            let c = b[i]
            if c == 0x5C, i + 1 < n { append(b[i], at: i); append(b[i + 1], at: i + 1); i += 2; continue }   // an escape stays for the styling
            if c == 0x3C, let (name, end) = anchor(b, at: i, matches) {   // <a id="…"></a>
                anchors[text.count, default: []].append(name)
                i = end
                continue
            }
            if c == 0x5B, i == 0 || b[i - 1] != 0x21, let (words, target, end) = link(b, at: i) {
                targets.append(target)
                for (w, at) in words { append(w, at: at, link: targets.count - 1) }
                i = end
                continue
            }
            append(c, at: i)
            i += 1
        }
    }

    private mutating func append(_ u: UInt16, at: Int, link: Int? = nil) { text.append(u); linkOf.append(link); source.append(at) }

    private func anchor(_ b: [UInt16], at i: Int, _ matches: (String, Int) -> Bool) -> (String, Int)? {
        guard matches("<a ", i) else { return nil }
        var k = i + 3
        guard matches("id=\"", k) || matches("name=\"", k) else { return nil }
        k += matches("id=\"", k) ? 4 : 6
        guard let close = b[k...].firstIndex(of: 0x22) else { return nil }
        let name = String(decoding: b[k..<close], as: UTF16.self)
        k = close + 1
        if matches("></a>", k) { return (name, k + 5) }
        if matches("/>", k) { return (name, k + 2) }
        return nil
    }

    private func link(_ b: [UInt16], at i: Int) -> ([(UInt16, Int)], String, Int)? {
        var words: [(UInt16, Int)] = []
        var k = i + 1
        while k < b.count, b[k] != 0x5D, b[k] != 0x0A {
            if b[k] == 0x5C, k + 1 < b.count, b[k + 1] == 0x5D { words.append((0x5D, k + 1)); k += 2; continue }
            words.append((b[k], k))
            k += 1
        }
        guard k + 1 < b.count, b[k] == 0x5D, b[k + 1] == 0x28, !words.isEmpty,
              let close = b[(k + 2)...].firstIndex(where: { $0 == 0x29 || $0 == 0x0A || $0 == 0x20 }), b[close] == 0x29, close > k + 2
        else { return nil }
        return (words, String(decoding: b[(k + 2)..<close], as: UTF16.self), close + 1)
    }

    /// GitHub's heading slug, as the core's `headingSlug`: ASCII letters lowercased, digits, `-` and `_` kept, a space a `-`,
    /// other ASCII left out, anything else kept.
    static func slug(_ heading: String) -> String {
        var out = ""
        for u in heading.unicodeScalars {
            if !u.isASCII { out.unicodeScalars.append(u) }
            else if u.properties.isAlphabetic || ("0"..."9").contains(u) { out += String(u).lowercased() }
            else if u == " " { out += "-" }
            else if u == "-" || u == "_" { out.unicodeScalars.append(u) }
        }
        return out
    }
}

/// The edition's Markdown, drawn read-only: headings and emphasis through `MarkdownBlocks`, markers and heading prefixes
/// hidden, the body indented as the writer chose. SP-273: links underlined in the link colour, carrying their target.
/// ✅ SP-289 Q2: WHICH characters are drawn is the core's (`scrivi_reader_text`) — the rule a readable mark's offsets count in,
/// the same on every platform. Swift only dresses them: each drawn character is styled by the source character it came from.
enum EditionReaderText {
    static func attributed(_ markdown: String, _ t: ManuscriptTypography) -> NSAttributedString {
        let color = PlatformColor.manuscriptText
        guard let drawn = try? ScriviEngine().readerText(markdown: markdown) else {   // the core unreachable: the text as written
            return NSAttributedString(string: markdown, attributes: [.font: t.bodyFont, .foregroundColor: color, .paragraphStyle: t.paragraphStyle()])
        }
        let u = Array(markdown.utf16)
        // Each source character's attributes, as an index into `table` (one entry per line, style and link: a book of millions
        // of characters keeps a few thousand); the anchors, each waiting for the next character drawn at or after its source.
        var table: [[NSAttributedString.Key: Any]] = []
        var of = [Int32](repeating: -1, count: u.count)
        var anchors: [(source: Int, names: [String])] = []
        var headings: [(first: Int, last: Int)] = []   // a heading line's first and last source character drawn
        var previousBody = false
        for r in MarkdownEmphasis.blocks(of: u) {
            var end = NSMaxRange(r)
            if end > r.location, u[end - 1] == 0x0A { end -= 1 }
            let scan = ReaderLinkScan(Array(u[r.location..<end]))
            let b = scan.text
            let a = MarkdownBlocks.analyze(String(decoding: b, as: UTF16.self))
            let at = { (k: Int) in r.location + (k < b.count ? scan.source[k] : end - r.location) }
            for (k, names) in scan.anchors.sorted(by: { $0.key < $1.key }) { anchors.append((at(k), names)) }
            var hidden = Set<Int>()
            for m in a.markers { hidden.formUnion(m.range.location..<NSMaxRange(m.range)) }
            for h in a.headings { hidden.formUnion(h.prefix.location..<NSMaxRange(h.prefix)) }
            var lineStart = 0
            while lineStart < b.count {
                var lineEnd = lineStart
                while lineEnd < b.count, b[lineEnd] != 0x0A { lineEnd += 1 }
                let level = a.headings.first { $0.line.location == lineStart }?.level
                let indent = level == nil && lineStart == 0 && (t.indent == .every || (t.indent == .book && previousBody))
                let style = level.map { t.paragraphStyle(lineFor: t.headingSize(level: $0), heading: true) }
                    ?? t.paragraphStyle(firstLineIndent: indent ? t.firstLineIndent : 0)
                var entries: [Int: Int32] = [:]   // this line's (style, link) → table index
                for k in lineStart..<lineEnd {
                    let st = a.style(at: k), l = scan.linkOf[k]
                    let key = Int(st) << 32 | ((l ?? -1) & 0xFFFF_FFFF)
                    if entries[key] == nil {
                        var attributes: [NSAttributedString.Key: Any] = [.font: t.font(level: level, style: st), .paragraphStyle: style,
                                                                         .foregroundColor: color]
                        if let l {
                            attributes[.readerLink] = scan.targets[l]
                            attributes[.underlineStyle] = NSUnderlineStyle.single.rawValue
                            attributes[.foregroundColor] = PlatformColor.linkColorCompat
                        }
                        table.append(attributes)
                        entries[key] = Int32(table.count - 1)
                    }
                    of[at(k)] = entries[key]!
                }
                if level != nil, let first = (lineStart..<lineEnd).first(where: { !hidden.contains($0) }),
                   let last = (lineStart..<lineEnd).last(where: { !hidden.contains($0) }) {
                    headings.append((at(first), at(last)))
                }
                if lineEnd < b.count {   // the line's own end
                    table.append([.font: t.bodyFont, .paragraphStyle: style])
                    of[at(lineEnd)] = Int32(table.count - 1)
                }
                lineStart = lineEnd + 1
            }
            previousBody = a.headings.isEmpty
        }

        let text = drawn.text as NSString
        let n = text.length
        var source = [Int](repeating: -1, count: n)
        for s in drawn.segments { for i in 0..<s.length where s.drawn + i < n { source[s.drawn + i] = s.source + i } }
        let gapFirst: [NSAttributedString.Key: Any] = [.font: t.bodyFont, .foregroundColor: color]
        let gapSecond: [NSAttributedString.Key: Any] = [.font: t.bodyFont,
                                                        .paragraphStyle: t.firstLineIndent > 0 ? t.gapParagraphStyle : t.paragraphStyle()]
        let gap = -2, gap2 = -3
        let kind = { (d: Int) -> Int in   // a table index, or one of the blank line's two newlines
            let s = source[d]
            if s < 0 { return d > 0 && source[d - 1] < 0 ? gap2 : gap }
            return s < of.count && of[s] >= 0 ? Int(of[s]) : gap
        }
        let out = NSMutableAttributedString(string: drawn.text)
        out.beginEditing()
        var d = 0
        while d < n {   // runs of one table entry
            let k = kind(d)
            var e = d + 1
            while e < n, kind(e) == k { e += 1 }
            out.setAttributes(k == gap2 ? gapSecond : k < 0 ? gapFirst : table[k], range: NSRange(location: d, length: e - d))
            d = e
        }
        var nextAnchor = 0
        for d in 0..<n where source[d] >= 0 && text.character(at: d) != 0x0A {
            var names: [String] = []
            while nextAnchor < anchors.count, anchors[nextAnchor].source <= source[d] { names += anchors[nextAnchor].names; nextAnchor += 1 }
            if !names.isEmpty { out.addAttribute(.readerTargets, value: names, range: NSRange(location: d, length: 1)) }
            if nextAnchor == anchors.count { break }
        }
        // A heading is a target by its slug, on its first character drawn (after any anchor there).
        func drawnOf(_ s: Int) -> Int? {
            var lo = 0, hi = drawn.segments.count - 1
            while lo <= hi {
                let m = (lo + hi) / 2, g = drawn.segments[m]
                if s < g.source { hi = m - 1 } else if s >= g.source + g.length { lo = m + 1 } else { return g.drawn + s - g.source }
            }
            return nil
        }
        for h in headings {
            guard let first = drawnOf(h.first), let last = drawnOf(h.last), last >= first else { continue }
            let had = out.attribute(.readerTargets, at: first, effectiveRange: nil) as? [String] ?? []
            out.addAttribute(.readerTargets, value: had + [ReaderLinkScan.slug(text.substring(with: NSRange(location: first, length: last - first + 1)))],
                             range: NSRange(location: first, length: 1))
        }
        out.endEditing()
        return out
    }
}

/// Q5: the reader — the edition's text, its typography, and where it was left on this device.
struct EditionReaderView: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let edition: Edition
    @State private var text: NSAttributedString?
    @State private var failure: String?

    var body: some View {
        #if os(iOS)
        NavigationStack {
            content
                .navigationTitle((edition.displayName.isEmpty ? "Untitled" : edition.displayName)
                                 + (HallModel.editionLabel(edition).map { ", \($0)" } ?? ""))
                .navigationBarTitleDisplayMode(.inline)
                .toolbar { ToolbarItem(placement: .confirmationAction) { Button("Done") { dismiss() } } }
        }
        .interactiveDismissDisabled()   // SP-262 Q3: a swipe down is the previous page, not a dismissal; Done closes
        #else
        content.frame(minWidth: 480, minHeight: 400)
        #endif
    }

    @ViewBuilder private var content: some View {
        Group {
            if let text {
                PagedReader(text: text, editionID: edition.editionID)
            } else if let failure {
                Text(failure).foregroundStyle(.red).padding()
            } else {
                ProgressView()
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background)
        .task {
            do {
                let got = try await env.hall.read(edition.editionID)
                text = EditionReaderText.attributed(got.text, ManuscriptTypography(got.edition.typography))
            } catch {
                failure = "This edition could not be read: \((error as? ScriviError)?.message ?? error.localizedDescription)"
            }
        }
    }
}

// MARK: — The paginated reader (SP-262 T-0775; Q2–Q4)

/// Q2: the edition laid out ONCE in a single column-wide container, then cut into pages at line boundaries, so no line is ever
/// cut across two. (One container per page was ~30× slower: 10.6 s against 0.33 s for 3.3 million characters — SP-262 live
/// pass, step 5.) Built off the main thread; read only on it once built.
final class ReaderPages: @unchecked Sendable {
    private let storage: NSTextStorage
    private let layout = NSLayoutManager()
    /// Each page's characters, in order; together, the whole text.
    private(set) var ranges: [NSRange] = []
    /// SP-271 live pass: a page wider than tall is two columns side by side, so a line stays short enough to follow.
    let columns: Int
    /// From one column's left edge to the next's.
    let columnStep: CGFloat
    nonisolated static let gutter: CGFloat = 48
    private var glyphs: [NSRange] = []   // per column
    private var tops: [CGFloat] = []     // each column's top within the one container
    private var columnHeight: CGFloat = 0

    /// Nil when `keepGoing` says stop (a newer size, or the reader closed). `keepGoing` hears the fraction laid out so far.
    init?(text: NSAttributedString, pageSize: CGSize, keepGoing: (Double) -> Bool = { _ in true }) {
        storage = NSTextStorage(attributedString: text)
        storage.addLayoutManager(layout)
        columns = pageSize.width > pageSize.height ? 2 : 1
        let columnWidth = (pageSize.width - CGFloat(columns - 1) * Self.gutter) / CGFloat(columns)
        columnStep = columnWidth + Self.gutter
        let size = CGSize(width: max(columnWidth, 120), height: max(pageSize.height, 120))
        columnHeight = size.height
        layout.addTextContainer(NSTextContainer(size: CGSize(width: size.width, height: .greatestFiniteMagnitude)))
        let n = storage.length
        var laid = 0
        while laid < n {   // in steps, so the progress bar moves and a cancel is heard
            laid = min(laid + 100_000, n)
            layout.ensureLayout(forCharacterRange: NSRange(location: 0, length: laid))
            if !keepGoing(Double(laid) / Double(n)) { return nil }
        }
        var starts: [(top: CGFloat, glyph: Int)] = [(0, 0)]
        layout.enumerateLineFragments(forGlyphRange: NSRange(location: 0, length: layout.numberOfGlyphs)) { rect, _, _, g, _ in
            // A line that would cross the page's foot starts the next page; one taller than a page has a page to itself.
            if rect.maxY - starts[starts.count - 1].top > size.height, rect.minY > starts[starts.count - 1].top {
                starts.append((rect.minY, g.location))
            }
        }
        for (k, st) in starts.enumerated() {
            let end = k + 1 < starts.count ? starts[k + 1].glyph : layout.numberOfGlyphs
            glyphs.append(NSRange(location: st.glyph, length: end - st.glyph))
            tops.append(st.top)
        }
        for first in stride(from: 0, to: glyphs.count, by: columns) {
            let last = min(first + columns, glyphs.count) - 1
            let g = NSRange(location: glyphs[first].location, length: NSMaxRange(glyphs[last]) - glyphs[first].location)
            ranges.append(layout.characterRange(forGlyphRange: g, actualGlyphRange: nil))
        }
    }

    var count: Int { ranges.count }

    /// The page holding the character at `location` (the last page for a place past the end).
    func page(containing location: Int) -> Int {
        ranges.firstIndex { location < NSMaxRange($0) } ?? ranges.count - 1
    }

    func string(_ page: Int) -> String { (storage.string as NSString).substring(with: ranges[page]) }

    /// Draws `page` with its top-left at `origin`, in a flipped (text-view) context; `marks` (SP-272) behind the glyphs.
    func draw(_ page: Int, at origin: CGPoint, marks: [ReaderHighlight] = []) {
        for (i, c) in pageColumns(page).enumerated() {
            let at = CGPoint(x: origin.x + CGFloat(i) * columnStep, y: origin.y - tops[c])
            layout.drawBackground(forGlyphRange: glyphs[c], at: at)
            for m in marks {
                for r in columnRects(m.range, column: c) {
                    let box = r.offsetBy(dx: at.x, dy: at.y)
                    m.color.setFill()
                    currentGraphicsContext()?.fill(box)
                    if m.underlined {   // SP-272 Q7: a mark with a note is underlined, dotted
                        let cg = currentGraphicsContext()
                        cg?.saveGState()
                        cg?.setStrokeColor(m.color.withAlphaComponent(1).cgColor)
                        cg?.setLineWidth(1.5)
                        cg?.setLineDash(phase: 0, lengths: [2, 2])
                        cg?.move(to: CGPoint(x: box.minX, y: box.maxY - 1))
                        cg?.addLine(to: CGPoint(x: box.maxX, y: box.maxY - 1))
                        cg?.strokePath()
                        cg?.restoreGState()
                    }
                }
            }
            layout.drawGlyphs(forGlyphRange: glyphs[c], at: at)
        }
    }

    private func pageColumns(_ page: Int) -> Range<Int> { page * columns..<min(page * columns + columns, glyphs.count) }

    /// The boxes the characters `chars` fill within column `c`, in the container's coordinates.
    private func columnRects(_ chars: NSRange, column c: Int) -> [CGRect] {
        let g = NSIntersectionRange(layout.glyphRange(forCharacterRange: chars, actualCharacterRange: nil), glyphs[c])
        guard g.length > 0, let container = layout.textContainers.first else { return [] }
        var out: [CGRect] = []
        layout.enumerateEnclosingRects(forGlyphRange: g, withinSelectedGlyphRange: NSRange(location: NSNotFound, length: 0),
                                       in: container) { r, _ in out.append(r) }
        return out
    }

    /// SP-272: the boxes `chars` fill on `page`, relative to the page's top-left.
    func rects(for chars: NSRange, page: Int) -> [CGRect] {
        pageColumns(page).enumerated().flatMap { i, c in
            columnRects(chars, column: c).map { $0.offsetBy(dx: CGFloat(i) * columnStep, dy: -tops[c]) }
        }
    }

    /// SP-272: the character nearest `p` (relative to the page's top-left) on `page`; nil outside the page's columns.
    func characterIndex(at p: CGPoint, page: Int) -> Int? {
        let cols = pageColumns(page)
        guard !cols.isEmpty, let container = layout.textContainers.first, p.y >= 0, p.y <= columnHeight, p.x >= 0 else { return nil }
        let i = min(Int(p.x / columnStep), cols.count - 1)
        let c = cols.lowerBound + i
        var fraction: CGFloat = 0
        let point = CGPoint(x: p.x - CGFloat(i) * columnStep, y: p.y + tops[c])
        let g = layout.glyphIndex(for: point, in: container, fractionOfDistanceThroughGlyph: &fraction)
        let clamped = min(max(g, glyphs[c].location), max(NSMaxRange(glyphs[c]) - 1, glyphs[c].location))
        return layout.characterIndexForGlyph(at: clamped) + (fraction > 0.5 && g == clamped ? 1 : 0)
    }

    /// SP-272: the word around character `i` (a double-click, a long press).
    func wordRange(at i: Int) -> NSRange {
        let ns = storage.string as NSString
        guard ns.length > 0 else { return NSRange(location: 0, length: 0) }
        let at = min(max(i, 0), ns.length - 1)
        var found = NSRange(location: at, length: 1)
        let para = ns.paragraphRange(for: NSRange(location: at, length: 0))
        ns.enumerateSubstrings(in: para, options: .byWords) { _, r, _, stop in
            if NSLocationInRange(at, r) { found = r; stop.pointee = true }
        }
        return found
    }

    func text(_ r: NSRange) -> String { (storage.string as NSString).substring(with: NSIntersectionRange(r, NSRange(location: 0, length: storage.length))) }
}

/// SP-272 Q7: a passage drawn marked — its characters, its kind's colour, and whether it has a note (dotted underline).
struct ReaderHighlight {
    let id: String
    let range: NSRange
    let color: PlatformColor
    let underlined: Bool
    let spoken: String
}

func currentGraphicsContext() -> CGContext? {
    #if os(macOS)
    NSGraphicsContext.current?.cgContext
    #else
    UIGraphicsGetCurrentContext()
    #endif
}

/// The reader's state, shared by the Mac and iOS hosts: the pages at the current size, the page shown, and the place kept.
/// Pagination runs in the background; the host waits for a resize to finish before asking (user, 2026-12-03).
@MainActor final class ReaderPager {
    let text: NSAttributedString
    /// Where the place is kept as pages turn: the Hall's on this device, the Arcade's in its World (SP-271).
    private let keep: @MainActor (Int) -> Void
    private(set) var pages: ReaderPages?
    private(set) var current = 0
    /// The character the reader arrived at: kept across re-layouts, so repeated resizes never drift.
    private(set) var place: Int
    /// While paginating: the fraction done (0…1); nil otherwise.
    private(set) var progress: Double?
    /// Called on the main thread whenever pages or progress change: the host redraws.
    var changed: () -> Void = {}
    /// SP-272 Q6: the characters selected on this page, if any. A turn clears it.
    var selection: NSRange? { didSet { if selection != oldValue { changed() } } }
    /// SP-272 Q7: the marked passages (the Arcade's); none in the Hall.
    var highlights: [ReaderHighlight] = [] { didSet { changed() } }
    /// SP-272 Q9: a click or tap on marked passages — their IDs and where they are (host coordinates).
    var marksHit: (([String], CGRect) -> Void)?
    /// SP-272 Q8: the commands a selection offers beyond Copy (the Arcade's marks); nil in the Hall.
    var selectionCommands: (() -> [(title: String, run: () -> Void)])?
    private var size = CGSize.zero
    private var started = Date.distantPast
    private var job: Task<Void, Never>?
    private var stop: Stop?

    private final class Stop: Sendable { let flag = Atomic<Bool>(false) }

    convenience init(text: NSAttributedString, editionID: String, defaults: UserDefaults = .standard) {
        self.init(text: text, place: HallModel.readerPlace(editionID: editionID, defaults: defaults)) { place in
            HallModel.setReaderPlace(place, editionID: editionID, defaults: defaults)
        }
    }

    init(text: NSAttributedString, place: Int, keep: @escaping @MainActor (Int) -> Void) {
        self.text = text
        self.place = min(max(place, 0), max(text.length - 1, 0))
        self.keep = keep
    }

    deinit { stop?.flag.store(true, ordering: .relaxed) }

    /// Paginates for pages of `pageSize` in the background, then shows the page that holds the place; a newer size cancels
    /// an older one. Nil when the size is unchanged.
    @discardableResult func layout(_ pageSize: CGSize) -> Task<Void, Never>? {
        guard pageSize != size, pageSize.width > 0, pageSize.height > 0 else { return nil }
        size = pageSize
        stop?.flag.store(true, ordering: .relaxed)
        job?.cancel()
        let stop = Stop()
        self.stop = stop
        pages = nil
        progress = 0
        started = Date()
        changed()
        let report: @Sendable (Double) -> Void = { [weak self] f in
            Task { @MainActor in
                guard let self, !stop.flag.load(ordering: .relaxed) else { return }
                self.progress = f
                self.changed()
            }
        }
        nonisolated(unsafe) let text = text   // immutable; read by the one background task only
        job = Task { [weak self] in
            let built = await Task.detached(priority: .userInitiated) {
                ReaderPages(text: text, pageSize: pageSize) { f in
                    report(f)
                    return !stop.flag.load(ordering: .relaxed)
                }
            }.value
            guard let self, let built, !stop.flag.load(ordering: .relaxed) else { return }
            self.pages = built
            self.current = built.page(containing: self.place)
            self.progress = nil
            self.changed()
        }
        return job
    }

    /// The progress bar shows only when paginating takes a moment, so a short work never flashes one.
    var visibleProgress: Double? {
        guard let progress, Date().timeIntervalSince(started) > 0.25 else { return nil }
        return progress
    }

    /// Q3: moves `by` pages, never past the first or the last; the new page's first character is the place kept.
    func turn(_ by: Int) -> Bool {
        guard let p = pages else { return false }
        let next = min(max(current + by, 0), p.count - 1)
        guard next != current else { return false }
        selection = nil
        current = next
        place = p.ranges[next].location
        keep(place)
        return true
    }

    /// SP-271 Q9: Find… — shows the page holding `location`, which becomes the place kept.
    func go(to location: Int) {
        place = min(max(location, 0), max(text.length - 1, 0))
        if let p = pages { current = p.page(containing: place) }
        keep(place)
        changed()
    }

    /// The whole work's fraction read: the last page's start is the end (1).
    var fraction: Double {
        guard let p = pages, p.count > 1 else { return pages == nil ? 0 : 1 }
        return Double(current) / Double(p.count - 1)
    }

    var isLastPage: Bool { pages.map { current == $0.count - 1 } ?? false }

    // MARK: SP-272 — selection and marks (host coordinates: the page's top-left is `inset`)

    func characterIndex(at p: CGPoint, inset: CGSize) -> Int? {
        pages?.characterIndex(at: CGPoint(x: p.x - inset.width, y: p.y - inset.height), page: current)
    }

    func wordRange(at i: Int) -> NSRange { pages?.wordRange(at: i) ?? NSRange(location: i, length: 0) }

    /// The selection from `anchor` to `i`, either way.
    func extendSelection(from anchor: Int, to i: Int) {
        let r = NSRange(location: min(anchor, i), length: abs(i - anchor))
        selection = r.length > 0 ? r : nil
    }

    var selectedText: String? { selection.flatMap { r in pages?.text(r) } }

    /// The box around `chars` on this page, in host coordinates (empty when none of it is here).
    /// The first line of `chars` on this page — what a menu or popover points at (a union spans lines and column gaps).
    func box(for chars: NSRange, inset: CGSize) -> CGRect {
        (pages?.rects(for: chars, page: current).first ?? .null).offsetBy(dx: inset.width, dy: inset.height)
    }

    /// The marked passages holding character `i`.
    func highlights(at i: Int) -> [ReaderHighlight] {
        highlights.filter { NSLocationInRange(i, $0.range) || (i == NSMaxRange($0.range) && $0.range.length == 0) }
    }

    /// Find…'s match: shown selected, on its page.
    func show(_ r: NSRange) {
        go(to: r.location)
        selection = r
    }

    // MARK: SP-273 Q11 — links inside the text

    /// The link at character `i`, when the point `p` (host coordinates) is on its words — not merely nearest to them.
    func link(at p: CGPoint, inset: CGSize) -> String? {
        guard let i = characterIndex(at: p, inset: inset), let pages else { return nil }
        for k in [i, i - 1] where k >= 0 && k < text.length {
            guard let target = text.attribute(.readerLink, at: k, effectiveRange: nil) as? String else { continue }
            let box = pages.rects(for: NSRange(location: k, length: 1), page: current)
                .map { $0.offsetBy(dx: inset.width, dy: inset.height).insetBy(dx: -2, dy: -2) }
            if box.contains(where: { $0.contains(p) }) { return target }
        }
        return nil
    }

    /// The links on the page shown: each one's words, target and boxes (host coordinates).
    func links(inset: CGSize) -> [(words: String, target: String, boxes: [CGRect])] {
        guard let pages else { return [] }
        var out: [(String, String, [CGRect])] = []
        text.enumerateAttribute(.readerLink, in: pages.ranges[current]) { value, r, _ in
            guard let target = value as? String else { return }
            let boxes = pages.rects(for: r, page: current).map { $0.offsetBy(dx: inset.width, dy: inset.height) }
            out.append(((text.string as NSString).substring(with: r), target, boxes))
        }
        return out
    }

    /// Q11: a link followed — another place in the work turns to its page (→ the direction turned, 0 when already there);
    /// `http`, `https` and `mailto` go to the system (the default browser, mail); anything else, or a name found nowhere, does
    /// nothing (nil).
    func follow(_ target: String) -> Int? {
        if target.hasPrefix("#") {
            let name = String(target.dropFirst()).removingPercentEncoding ?? String(target.dropFirst())
            var found: Int?
            text.enumerateAttribute(.readerTargets, in: NSRange(location: 0, length: text.length)) { value, r, stop in
                if (value as? [String])?.contains(name) == true { found = r.location; stop.pointee = true }
            }
            guard let found, let pages else { return nil }
            let before = current
            selection = nil
            go(to: found)
            return pages.page(containing: found) - before
        }
        guard let url = URL(string: target), ["http", "https", "mailto"].contains(url.scheme?.lowercased() ?? "") else { return nil }
        #if os(macOS)
        NSWorkspace.shared.open(url)
        #else
        UIApplication.shared.open(url)
        #endif
        return 0
    }

    /// VoiceOver: the page's marks, after its text.
    var spokenMarks: String {
        guard let p = pages else { return "" }
        let page = p.ranges[current]
        let here = highlights.filter { NSIntersectionRange($0.range, page).length > 0 || NSLocationInRange($0.range.location, page) }
        return here.isEmpty ? "" : "\n" + here.map(\.spoken).joined(separator: "\n")
    }

    /// Q4: the quiet "page 3 of 41".
    var label: String { pages.map { "Page \(current + 1) of \($0.count)" } ?? "Laying out the pages" }

    nonisolated static let footer: CGFloat = 28

    /// The page area inside `bounds`, and the page with its label drawn there (a flipped context).
    nonisolated static func pageSize(_ bounds: CGSize, inset: CGSize) -> CGSize {
        CGSize(width: bounds.width - 2 * inset.width, height: bounds.height - 2 * inset.height - footer)
    }

    func draw(in bounds: CGRect, inset: CGSize) {
        guard let p = pages else { return }
        var marks = highlights
        if let sel = selection {
            #if os(macOS)
            let color = PlatformColor.selectedTextBackgroundColor
            #else
            let color = PlatformColor.tintColor.withAlphaComponent(0.3)
            #endif
            marks.append(ReaderHighlight(id: "", range: sel, color: color, underlined: false, spoken: ""))
        }
        p.draw(current, at: CGPoint(x: inset.width, y: inset.height), marks: marks)
        let label = NSAttributedString(string: self.label, attributes: [.font: PlatformFont.systemFont(ofSize: 11),
                                                                         .foregroundColor: PlatformColor.secondaryLabelColorCompat])
        let s = label.size()
        label.draw(at: CGPoint(x: (bounds.width - s.width) / 2, y: bounds.height - inset.height / 2 - s.height))
    }
}

private extension PlatformColor {
    #if os(macOS)
    static var secondaryLabelColorCompat: NSColor { .secondaryLabelColor }
    static var linkColorCompat: NSColor { .linkColor }
    #else
    static var secondaryLabelColorCompat: UIColor { .secondaryLabel }
    static var linkColorCompat: UIColor { .link }
    #endif
}

#if os(macOS)
/// Q3 on the Mac: the arrows, Page Up / Down, Space and ⇧Space; a two-finger trackpad swipe (or a mouse wheel).
final class PagedReaderHost: NSView, NSMenuItemValidation {
    private let pager: ReaderPager
    private var swipe = CGPoint.zero
    private var anchor: Int?        // SP-272 Q6: where a drag began
    private var dragged = false
    private var lastWheelTurn = Date.distantPast
    private let bar = NSProgressIndicator()
    static let inset = CGSize(width: 48, height: 40)

    init(pager: ReaderPager) {
        self.pager = pager
        super.init(frame: .zero)
        wantsLayer = true
        bar.style = .bar
        bar.isIndeterminate = false
        bar.maxValue = 1
        bar.isHidden = true
        bar.setAccessibilityLabel("Laying out the pages")
        addSubview(bar)
        pager.changed = { [weak self] in self?.refresh(nil) }
        setAccessibilityElement(true)
        setAccessibilityRole(.staticText)
        setAccessibilityCustomActions([
            NSAccessibilityCustomAction(name: "Next Page") { [weak self] in self?.turn(1); return true },
            NSAccessibilityCustomAction(name: "Previous Page") { [weak self] in self?.turn(-1); return true },
        ])
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) is not used") }

    override var isFlipped: Bool { true }
    override var acceptsFirstResponder: Bool { true }
    override func viewDidMoveToWindow() { super.viewDidMoveToWindow(); window?.makeFirstResponder(self) }

    override func layout() {
        super.layout()
        bar.frame = CGRect(x: (bounds.width - 240) / 2, y: bounds.height / 2 - 10, width: 240, height: 20)
        guard !inLiveResize else { return }   // the old page stays while the window is dragged; pages once it is let go
        pager.layout(ReaderPager.pageSize(bounds.size, inset: Self.inset))
    }

    override func viewDidEndLiveResize() {
        super.viewDidEndLiveResize()
        needsLayout = true
    }

    override func draw(_ dirtyRect: NSRect) { pager.draw(in: bounds, inset: Self.inset) }

    override func keyDown(with e: NSEvent) {
        switch e.specialKey {
        case .rightArrow?, .downArrow?, .pageDown?: turn(1)
        case .leftArrow?, .upArrow?, .pageUp?: turn(-1)
        default:
            if e.charactersIgnoringModifiers == " " { turn(e.modifierFlags.contains(.shift) ? -1 : 1) } else { super.keyDown(with: e) }
        }
    }

    /// The system's scrolling direction decides: content moving left or up is the next page — a swipe left or up with natural
    /// scrolling, the wheel turned down.
    override func scrollWheel(with e: NSEvent) {
        guard e.momentumPhase.isEmpty else { return }   // a flick's coasting never turns a second page
        if e.phase.isEmpty {   // a mouse wheel: one page per turn of it
            let d = abs(e.scrollingDeltaX) > abs(e.scrollingDeltaY) ? e.scrollingDeltaX : e.scrollingDeltaY
            guard d != 0, Date().timeIntervalSince(lastWheelTurn) > 0.3 else { return }
            lastWheelTurn = Date()
            turn(d < 0 ? 1 : -1)
            return
        }
        if e.phase.contains(.began) { swipe = .zero }
        swipe.x += e.scrollingDeltaX
        swipe.y += e.scrollingDeltaY
        if e.phase.contains(.ended) {
            let d = abs(swipe.x) > abs(swipe.y) ? swipe.x : swipe.y
            if abs(d) > 30 { turn(d < 0 ? 1 : -1) }
        }
    }

    func turn(_ by: Int) { if pager.turn(by) { refresh(by) } }

    // MARK: SP-272 Q6 — selecting: drag, double-click a word, Shift-click to extend; ⌘C. A click on a marked passage opens it.

    override func mouseDown(with e: NSEvent) {
        window?.makeFirstResponder(self)
        let p = convert(e.locationInWindow, from: nil)
        dragged = false
        guard let i = pager.characterIndex(at: p, inset: Self.inset) else { anchor = nil; pager.selection = nil; return }
        if e.clickCount >= 2 {
            let w = pager.wordRange(at: i)
            pager.selection = w.length > 0 ? w : nil
            anchor = w.location
            dragged = true
        } else if e.modifierFlags.contains(.shift), let sel = pager.selection {
            anchor = i < sel.location ? NSMaxRange(sel) : sel.location
            pager.extendSelection(from: anchor!, to: i)
            dragged = true
        } else {
            anchor = i
            pager.selection = nil
        }
    }

    override func mouseDragged(with e: NSEvent) {
        guard let anchor, let i = pager.characterIndex(at: convert(e.locationInWindow, from: nil), inset: Self.inset) else { return }
        dragged = true
        pager.extendSelection(from: anchor, to: i)
    }

    override func mouseUp(with e: NSEvent) {
        defer { anchor = nil }
        guard !dragged, e.clickCount == 1, let i = anchor else { return }
        if let target = pager.link(at: convert(e.locationInWindow, from: nil), inset: Self.inset) {   // SP-273 Q11, Q12
            if let by = pager.follow(target), by != 0 { refresh(by) }
            return
        }
        let hits = pager.highlights(at: i)
        guard !hits.isEmpty else { return }
        let at = convert(e.locationInWindow, from: nil)   // I-0402: the popover points where the click was
        pager.marksHit?(hits.map(\.id), CGRect(x: at.x, y: at.y, width: 1, height: 1))
    }

    /// SP-273 Q11: the pointing hand over a link.
    override func resetCursorRects() {
        for l in pager.links(inset: Self.inset) { for r in l.boxes { addCursorRect(r, cursor: .pointingHand) } }
    }

    override func menu(for event: NSEvent) -> NSMenu? {
        let m = NSMenu()
        if pager.selection != nil {
            m.addItem(withTitle: "Copy", action: #selector(copy(_:)), keyEquivalent: "")
            for c in pager.selectionCommands?() ?? [] { m.addItem(ReaderMenuItem(c.title, c.run)) }
        }
        return m.items.isEmpty ? nil : m
    }

    @objc func copy(_ sender: Any?) {
        guard let t = pager.selectedText else { return }
        NSPasteboard.general.clearContents()
        NSPasteboard.general.setString(t, forType: .string)
    }

    func validateMenuItem(_ item: NSMenuItem) -> Bool {
        item.action == #selector(copy(_:)) ? pager.selection != nil : true
    }

    private func refresh(_ by: Int?) {
        if let by, !NSWorkspace.shared.accessibilityDisplayShouldReduceMotion, let layer {   // Q3: a short slide
            let t = CATransition()
            t.type = .push
            t.subtype = by > 0 ? .fromRight : .fromLeft
            t.duration = 0.2
            layer.add(t, forKey: "turn")
        }
        needsDisplay = true
        bar.isHidden = pager.visibleProgress == nil
        bar.doubleValue = pager.progress ?? 0
        setAccessibilityLabel(pager.label)
        setAccessibilityValue(pager.pages.map { $0.string(pager.current) + pager.spokenMarks })
        setAccessibilityCustomActions(pageActions())
        window?.invalidateCursorRects(for: self)
        if by != nil { NSAccessibility.post(element: self, notification: .valueChanged) }
    }

    /// Next / Previous Page, then each link on the page (SP-273 Q11: VoiceOver reads it as a link and follows it).
    private func pageActions() -> [NSAccessibilityCustomAction] {
        [NSAccessibilityCustomAction(name: "Next Page") { [weak self] in self?.turn(1); return true },
         NSAccessibilityCustomAction(name: "Previous Page") { [weak self] in self?.turn(-1); return true }]
        + pager.links(inset: Self.inset).map { l in
            NSAccessibilityCustomAction(name: "Link: \(l.words)") { [weak self] in
                guard let self, let by = self.pager.follow(l.target) else { return false }
                if by != 0 { self.refresh(by) }
                return true
            }
        }
    }
}

/// A menu item that runs a closure (SP-272: the selection's mark commands).
final class ReaderMenuItem: NSMenuItem {
    private let run: () -> Void
    init(_ title: String, _ run: @escaping () -> Void) {
        self.run = run
        super.init(title: title, action: #selector(fire), keyEquivalent: "")
        target = self
    }
    required init(coder: NSCoder) { fatalError("init(coder:) is not used") }
    @objc private func fire() { run() }
}

private struct PagedReader: NSViewRepresentable {
    let text: NSAttributedString
    let editionID: String
    func makeNSView(context: Context) -> PagedReaderHost { PagedReaderHost(pager: ReaderPager(text: text, editionID: editionID)) }
    func updateNSView(_ nsView: PagedReaderHost, context: Context) {}
}

/// SP-271: the same reader over a pager its owner keeps (the Arcade's Reader, for Find… and the text size).
struct PagerView: NSViewRepresentable {
    let pager: ReaderPager
    func makeNSView(context: Context) -> PagedReaderHost { PagedReaderHost(pager: pager) }
    func updateNSView(_ nsView: PagedReaderHost, context: Context) {}
}

/// Q5: one reader window per edition, reused when it is read again.
@MainActor enum EditionReaderWindows {
    private static var open: [String: NSWindow] = [:]

    static func show(_ e: Edition, env: AppEnvironment) {
        if let w = open[e.editionID] { w.makeKeyAndOrderFront(nil); return }
        let w = NSWindow(contentViewController: NSHostingController(rootView: EditionReaderView(edition: e).environment(env)))
        w.title = e.displayName.isEmpty ? "Untitled" : e.displayName
        w.subtitle = [HallModel.editionLabel(e), "Told " + HallModel.toldDate(e)].compactMap { $0 }.joined(separator: " · ")
        w.styleMask = [.titled, .closable, .miniaturizable, .resizable]
        w.isReleasedWhenClosed = false
        w.setContentSize(NSSize(width: 720, height: 820))
        w.setFrameAutosaveName("Inkwyn.EditionReader")
        w.center()
        open[e.editionID] = w
        let id = e.editionID
        NotificationCenter.default.addObserver(forName: NSWindow.willCloseNotification, object: w, queue: .main) { _ in
            MainActor.assumeIsolated { open[id] = nil }
        }
        w.makeKeyAndOrderFront(nil)
    }
}
#else
/// Q3 on iPad and iPhone: a one-finger swipe, a tap in the right or left third, and a keyboard's arrows, Page keys and Space.
final class PagedReaderHost: UIView, @preconcurrency UIEditMenuInteractionDelegate {
    private let pager: ReaderPager
    private let bar = UIProgressView(progressViewStyle: .default)
    private var anchor: Int?   // SP-272 Q6: the long press's first word
    private lazy var editMenu = UIEditMenuInteraction(delegate: self)
    private var resize: Task<Void, Never>?
    static let inset = CGSize(width: 24, height: 32)

    init(pager: ReaderPager) {
        self.pager = pager
        super.init(frame: .zero)
        bar.isHidden = true
        bar.accessibilityLabel = "Laying out the pages"
        addSubview(bar)
        pager.changed = { [weak self] in self?.refresh(nil) }
        backgroundColor = .clear
        contentMode = .redraw
        isAccessibilityElement = true
        accessibilityTraits = [.staticText, .causesPageTurn]
        accessibilityCustomActions = [
            UIAccessibilityCustomAction(name: "Next Page") { [weak self] _ in self?.turn(1); return true },
            UIAccessibilityCustomAction(name: "Previous Page") { [weak self] _ in self?.turn(-1); return true },
        ]
        for d in [UISwipeGestureRecognizer.Direction.left, .up, .right, .down] {
            let s = UISwipeGestureRecognizer(target: self, action: #selector(swiped(_:)))
            s.direction = d
            addGestureRecognizer(s)
        }
        addGestureRecognizer(UITapGestureRecognizer(target: self, action: #selector(tapped(_:))))
        let press = UILongPressGestureRecognizer(target: self, action: #selector(pressed(_:)))
        press.minimumPressDuration = 0.4
        addGestureRecognizer(press)
        addInteraction(editMenu)
    }
    required init?(coder: NSCoder) { fatalError("init(coder:) is not used") }

    override func layoutSubviews() {
        super.layoutSubviews()
        bar.frame = CGRect(x: (bounds.width - 240) / 2, y: bounds.height / 2, width: 240, height: 4)
        // A size that keeps changing (a rotation, Stage Manager) paginates once it has settled; the first, at once.
        let size = ReaderPager.pageSize(bounds.size, inset: Self.inset)
        resize?.cancel()
        if pager.pages == nil && pager.progress == nil { pager.layout(size); return }
        resize = Task { [weak self] in
            try? await Task.sleep(for: .milliseconds(300))
            if !Task.isCancelled { self?.pager.layout(size) }
        }
    }

    override func draw(_ rect: CGRect) { pager.draw(in: bounds, inset: Self.inset) }

    @objc private func swiped(_ s: UISwipeGestureRecognizer) { turn(s.direction == .left || s.direction == .up ? 1 : -1) }

    @objc private func tapped(_ t: UITapGestureRecognizer) {
        let p = t.location(in: self)
        if pager.selection != nil { pager.selection = nil; editMenu.dismissMenu(); return }   // a tap clears a selection
        if let target = pager.link(at: p, inset: Self.inset) {   // SP-273 Q11, Q12: a link wins over a mark and a turn
            if let by = pager.follow(target), by != 0 { refresh(by) }
            return
        }
        if let i = pager.characterIndex(at: p, inset: Self.inset) {   // SP-272 Q9: a tap on a marked passage opens it
            let hits = pager.highlights(at: i)
            if !hits.isEmpty {
                pager.marksHit?(hits.map(\.id), CGRect(x: p.x, y: p.y, width: 1, height: 1))   // I-0402: where the tap was
                return
            }
        }
        if p.x > bounds.width * 2 / 3 { turn(1) } else if p.x < bounds.width / 3 { turn(-1) }
    }

    /// SP-272 Q6: a long press selects a word; dragging on extends it; letting go shows Copy and the marks.
    @objc private func pressed(_ g: UILongPressGestureRecognizer) {
        let p = g.location(in: self)
        switch g.state {
        case .began:
            guard let i = pager.characterIndex(at: p, inset: Self.inset) else { return }
            let w = pager.wordRange(at: i)
            pager.selection = w.length > 0 ? w : nil
            anchor = w.location
        case .changed:
            guard let anchor, let i = pager.characterIndex(at: p, inset: Self.inset) else { return }
            pager.extendSelection(from: anchor, to: i)
        case .ended:
            anchor = nil
            guard let sel = pager.selection else { return }
            let box = pager.box(for: sel, inset: Self.inset)
            editMenu.presentEditMenu(with: UIEditMenuConfiguration(identifier: nil, sourcePoint: CGPoint(x: box.midX, y: box.minY)))
        default: anchor = nil
        }
    }

    func editMenuInteraction(_ interaction: UIEditMenuInteraction, menuFor configuration: UIEditMenuConfiguration,
                             suggestedActions: [UIMenuElement]) -> UIMenu? {
        guard pager.selection != nil else { return nil }
        let copy = UIAction(title: "Copy", image: UIImage(systemName: "doc.on.doc")) { [weak self] _ in
            UIPasteboard.general.string = self?.pager.selectedText
        }
        let more = (pager.selectionCommands?() ?? []).map { c in UIAction(title: c.title) { _ in c.run() } }
        return UIMenu(children: [copy] + more)
    }

    override var canBecomeFirstResponder: Bool { true }
    override func didMoveToWindow() { super.didMoveToWindow(); if window != nil { becomeFirstResponder() } }

    override var keyCommands: [UIKeyCommand]? {
        let next = [UIKeyCommand.inputRightArrow, UIKeyCommand.inputDownArrow, UIKeyCommand.inputPageDown, " "]
        let previous = [UIKeyCommand.inputLeftArrow, UIKeyCommand.inputUpArrow, UIKeyCommand.inputPageUp]
        let commands = next.map { UIKeyCommand(input: $0, modifierFlags: [], action: #selector(nextPage)) }
            + previous.map { UIKeyCommand(input: $0, modifierFlags: [], action: #selector(previousPage)) }
            + [UIKeyCommand(input: " ", modifierFlags: .shift, action: #selector(previousPage))]
        commands.forEach { $0.wantsPriorityOverSystemBehavior = true }
        return commands
    }
    @objc private func nextPage() { turn(1) }
    @objc private func previousPage() { turn(-1) }

    /// VoiceOver's three-finger swipe: left or up (scrolling down) is the next page.
    override func accessibilityScroll(_ direction: UIAccessibilityScrollDirection) -> Bool {
        switch direction {
        case .left, .down, .next: turn(1)
        case .right, .up, .previous: turn(-1)
        @unknown default: return false
        }
        UIAccessibility.post(notification: .pageScrolled, argument: pager.label)
        return true
    }

    func turn(_ by: Int) { if pager.turn(by) { refresh(by) } }

    private func refresh(_ by: Int?) {
        if let by, !UIAccessibility.isReduceMotionEnabled {   // Q3: a short slide
            let t = CATransition()
            t.type = .push
            t.subtype = by > 0 ? .fromRight : .fromLeft
            t.duration = 0.2
            layer.add(t, forKey: "turn")
        }
        setNeedsDisplay()
        bar.isHidden = pager.visibleProgress == nil
        bar.progress = Float(pager.progress ?? 0)
        accessibilityLabel = pager.label
        accessibilityValue = pager.pages.map { $0.string(pager.current) + pager.spokenMarks }
        accessibilityCustomActions = [
            UIAccessibilityCustomAction(name: "Next Page") { [weak self] _ in self?.turn(1); return true },
            UIAccessibilityCustomAction(name: "Previous Page") { [weak self] _ in self?.turn(-1); return true },
        ] + pager.links(inset: Self.inset).map { l in   // SP-273 Q11: each link on the page
            UIAccessibilityCustomAction(name: "Link: \(l.words)") { [weak self] _ in
                guard let self, let by = self.pager.follow(l.target) else { return false }
                if by != 0 { self.refresh(by) }
                return true
            }
        }
    }
}

private struct PagedReader: UIViewRepresentable {
    let text: NSAttributedString
    let editionID: String
    func makeUIView(context: Context) -> PagedReaderHost { PagedReaderHost(pager: ReaderPager(text: text, editionID: editionID)) }
    func updateUIView(_ uiView: PagedReaderHost, context: Context) {}
}

/// SP-271: the same reader over a pager its owner keeps (the Arcade's Reader, for Find… and the text size).
struct PagerView: UIViewRepresentable {
    let pager: ReaderPager
    func makeUIView(context: Context) -> PagedReaderHost { PagedReaderHost(pager: pager) }
    func updateUIView(_ uiView: PagedReaderHost, context: Context) {}
}
#endif

// MARK: — Arranging the Hall (EP-063 S4, SP-264)

/// Q12 (H11, AC-H03): ornament, not rank. Authored — one fine rule inset from the edge, a small diamond at each corner.
/// Coauthored — two strands interlacing along each edge, crossing at the corners: the same for two authors or nine, and for any
/// length of work. Measures are TU-19 tunables.
struct EditionOrnament: Shape {
    let coauthored: Bool
    var inset: CGFloat = 5
    var amplitude: CGFloat = 2
    var wave: CGFloat = 24   // about one crossing per this many points along an edge

    func path(in rect: CGRect) -> Path {
        let r = rect.insetBy(dx: inset, dy: inset)
        guard r.width > 0, r.height > 0 else { return Path() }
        let corners = [CGPoint(x: r.minX, y: r.minY), CGPoint(x: r.maxX, y: r.minY), CGPoint(x: r.maxX, y: r.maxY), CGPoint(x: r.minX, y: r.maxY)]
        var p = Path()
        guard coauthored else {
            p.addRect(r)
            let d: CGFloat = 2.5
            for c in corners {
                p.move(to: CGPoint(x: c.x, y: c.y - d)); p.addLine(to: CGPoint(x: c.x + d, y: c.y))
                p.addLine(to: CGPoint(x: c.x, y: c.y + d)); p.addLine(to: CGPoint(x: c.x - d, y: c.y)); p.closeSubpath()
            }
            return p
        }
        for sign in [CGFloat(1), -1] {   // the two strands, mirrored about the edge
            for i in 0..<4 {
                let a = corners[i], b = corners[(i + 1) % 4]
                let len = hypot(b.x - a.x, b.y - a.y)
                let k = max(1, (len / wave).rounded())   // an integer: every edge's strands meet at its corners
                let n = CGPoint(x: -(b.y - a.y) / len, y: (b.x - a.x) / len)
                let steps = max(8, Int(len / 2))
                for j in 0...steps {
                    let s = len * CGFloat(j) / CGFloat(steps)
                    let off = sign * amplitude * sin(.pi * k * s / len)
                    let q = CGPoint(x: a.x + (b.x - a.x) * s / len + n.x * off, y: a.y + (b.y - a.y) * s / len + n.y * off)
                    if j == 0 { p.move(to: q) } else { p.addLine(to: q) }
                }
            }
        }
        return p
    }
}

/// Q6: a Group is made deliberately, and named — the target's title by default — before anything changes; Cancel changes nothing.
/// Group with… (no target yet) chooses it here.
struct HallGroupSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let request: GroupingRequest
    @State private var target: String?
    @State private var name = ""

    var body: some View {
        let hall = env.hall
        let items = hall.tabs.first { $0.id == request.tab }?.items ?? []
        NavigationStack {
            Form {
                if request.target == nil {
                    Picker("Group with", selection: $target) {
                        Text("Choose…").tag(String?.none)
                        ForEach(items.filter { $0.id != request.dragged }) { Text(label($0)).tag(Optional($0.id)) }
                    }
                }
                TextField("Name", text: $name)
            }
            .formStyle(.grouped)
            .navigationTitle("Name the Group")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Group") {
                        var r = request
                        r.target = target
                        hall.makeGroup(r, name: name)
                        dismiss()
                    }
                    .disabled(target == nil || name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                }
            }
        }
        .frame(minWidth: 380, minHeight: 200)
        .onAppear { target = request.target; name = defaultName(items) }
        .onChange(of: target) { name = defaultName(items) }
    }

    private func label(_ item: HallItem) -> String {
        switch item {
        case .edition(let id): env.hall.edition(id).map { $0.displayName.isEmpty ? "Untitled" : $0.displayName } ?? "Untitled"
        case .group(_, let n, let m): "\(n) (\(m.count) editions)"
        }
    }

    /// The target's title, or a Group's own name.
    private func defaultName(_ items: [HallItem]) -> String {
        guard let target, let item = items.first(where: { $0.id == target }) else { return "" }
        if case .group(_, let n, _) = item { return n }
        return label(item)
    }
}

/// Q8: Rename Group….
struct HallRenameSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let rename: GroupRename
    @State private var name = ""

    var body: some View {
        NavigationStack {
            Form { TextField("Name", text: $name) }
                .formStyle(.grouped)
                .navigationTitle("Rename Group")
                .toolbar {
                    ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                    ToolbarItem(placement: .confirmationAction) {
                        Button("Rename") { env.hall.rename(rename, to: name); dismiss() }
                            .disabled(name.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
                    }
                }
        }
        .frame(minWidth: 340, minHeight: 160)
        .onAppear { name = rename.name }
    }
}

/// Q9: the shown tab's order and this device's spacing — one undoable step, computed in the core.
struct HallOrganizeSheet: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss
    let tab: HallTab
    @State private var key: String
    @State private var ascending: Bool
    @State private var spacing = "balanced"
    @State private var groupEditions: Bool

    /// SP-281 Q10: opens on how the tab was last organized (the shared hall.json), on every platform.
    init(tab: HallTab) {
        self.tab = tab
        _key = State(initialValue: tab.order)
        _ascending = State(initialValue: tab.ascending)
        _groupEditions = State(initialValue: tab.groupEditions)
    }

    var body: some View {
        NavigationStack {
            Form {
                Picker("Order by", selection: $key) {
                    Text("Manual").tag("manual"); Text("Told").tag("told"); Text("Title").tag("title"); Text("Form").tag("form"); Text("Length").tag("length")
                }
                Picker("Order", selection: $ascending) {
                    Text(Self.direction(key, ascending: false)).tag(false)
                    Text(Self.direction(key, ascending: true)).tag(true)
                }
                .disabled(key == "manual")   // Q11: Manual keeps the order as it is
                Toggle("Group each work’s editions, the latest on top", isOn: $groupEditions)
                Section {
                    Picker("Spacing", selection: $spacing) {
                        Text("Compact").tag("compact"); Text("Balanced").tag("balanced"); Text("Spacious").tag("spacious")
                    }
                } footer: {
                    Text("Groups move as one, keeping their own order. Spacing is this device's, for every pen name.")
                }
            }
            .formStyle(.grouped)
            .navigationTitle("Organize \(tab.name)")
            .toolbar {
                ToolbarItem(placement: .cancellationAction) { Button("Cancel") { dismiss() } }
                ToolbarItem(placement: .confirmationAction) {
                    Button("Organize") { env.hall.organize(tab, key: key, ascending: ascending, spacing: spacing, groupEditions: groupEditions); dismiss() }
                }
            }
        }
        .frame(minWidth: 380, minHeight: 300)
        .onAppear { spacing = env.hall.arrangement.spacing }
        .onChange(of: key) { ascending = key != "told" }   // newest first; A to Z; shortest first
    }

    /// The direction, named for the key.
    static func direction(_ key: String, ascending: Bool) -> String {
        switch key {
        case "told": ascending ? "Oldest First" : "Newest First"
        case "length": ascending ? "Shortest First" : "Longest First"
        default: ascending ? "A to Z" : "Z to A"
        }
    }
}

/// Q10: Find… — every word must match; the rest recede and nothing moves. Return and ⌘G step forward, ⇧⌘G back; Escape ends it.
private struct HallFindBar: View {
    @Environment(AppEnvironment.self) private var env
    @FocusState private var focused: Bool
    let tab: HallTab

    var body: some View {
        let hall = env.hall
        HStack(spacing: 8) {
            Image(systemName: "magnifyingglass").foregroundStyle(.secondary)
            TextField("Find in \(tab.name)", text: Bindable(hall).query)
                .textFieldStyle(.roundedBorder)
                .focused($focused)
                .onSubmit { hall.step(1); focused = true }
                .onKeyPress(.escape) { hall.endFind(); return .handled }
                .onChange(of: hall.query) { hall.runFind() }
            Text(hall.matches.isEmpty ? (hall.query.trimmingCharacters(in: .whitespaces).isEmpty ? "" : "No matches")
                 : "\(hall.matchIndex + 1) of \(hall.matches.count)")
                .font(.callout).foregroundStyle(.secondary).monospacedDigit()
            Button { hall.step(-1) } label: { Image(systemName: "chevron.left") }
                .keyboardShortcut("g", modifiers: [.command, .shift]).accessibilityLabel("Previous Match")
                .disabled(hall.matches.isEmpty)
            Button { hall.step(1) } label: { Image(systemName: "chevron.right") }
                .keyboardShortcut("g", modifiers: .command).accessibilityLabel("Next Match")
                .disabled(hall.matches.isEmpty)
            Button("Done") { hall.endFind() }
        }
        .frame(maxWidth: 640)
        .onAppear { focused = true }
    }
}

/// Q11: a destination's own undo stack — never the window's, which is the Keep's (finding 3). A view that is first responder while
/// the destination shows (and nothing is being typed) and answers Undo / Redo from `undoManager`. The Hall's and the Arcade's.
#if os(macOS)
struct DestinationUndoResponder: NSViewRepresentable {
    let undoManager: UndoManager
    let claim: Bool
    let token: String?   // a new selection: a click on the grid may have taken first responder
    func makeNSView(context: Context) -> Responder { Responder(undo: undoManager) }
    func updateNSView(_ view: Responder, context: Context) { if claim { view.claim() } }

    final class Responder: NSView, NSMenuItemValidation {
        private let undo: UndoManager
        init(undo: UndoManager) { self.undo = undo; super.init(frame: .zero) }
        required init?(coder: NSCoder) { fatalError("init(coder:) is not used") }
        override var acceptsFirstResponder: Bool { true }
        override var undoManager: UndoManager? { undo }
        override func viewDidMoveToWindow() { super.viewDidMoveToWindow(); claim() }

        func claim() {
            DispatchQueue.main.async { [weak self] in
                guard let self, let w = self.window, w.firstResponder !== self, !(w.firstResponder is NSText) else { return }
                w.makeFirstResponder(self)
            }
        }

        @objc func undo(_ sender: Any?) { undo.undo() }
        @objc func redo(_ sender: Any?) { undo.redo() }

        func validateMenuItem(_ item: NSMenuItem) -> Bool {
            switch item.action {
            case #selector(undo(_:)): item.title = undo.undoMenuItemTitle; return undo.canUndo
            case #selector(redo(_:)): item.title = undo.redoMenuItemTitle; return undo.canRedo
            default: return false
            }
        }
    }
}
#else
struct DestinationUndoResponder: UIViewRepresentable {
    let undoManager: UndoManager
    let claim: Bool
    let token: String?
    func makeUIView(context: Context) -> Responder { Responder(undo: undoManager) }
    func updateUIView(_ view: Responder, context: Context) { if claim { view.claim() } }

    final class Responder: UIView {
        private let undo: UndoManager
        init(undo: UndoManager) { self.undo = undo; super.init(frame: .zero) }
        required init?(coder: NSCoder) { fatalError("init(coder:) is not used") }
        override var canBecomeFirstResponder: Bool { true }
        override var undoManager: UndoManager? { undo }
        override func didMoveToWindow() { super.didMoveToWindow(); claim() }

        func claim() {
            DispatchQueue.main.async { [weak self] in
                guard let self, self.window != nil, !self.isFirstResponder else { return }
                self.becomeFirstResponder()
            }
        }
    }
}
#endif

// MARK: — The Hall's folder (SP-277, T-0842)

/// R2, Q7: where the Hall keeps its editions — asked once per device (the Hall's first opening, or a first Tell). A folder that
/// lacks this device's editions offers to copy them in (R4); nothing is ever removed.
struct HallFolderChoice: View {
    @Environment(AppEnvironment.self) private var env
    let done: () -> Void
    @State private var picking = false
    @State private var toCopy = 0
    @State private var busy = false
    @State private var failure: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if toCopy > 0 {
                Text("Copy Your Editions?").font(.title2.weight(.semibold))
                Text("This device has \(toCopy == 1 ? "an edition" : "\(toCopy) editions") the folder does not. Copy them in? "
                     + "They stay on this device too.").fixedSize(horizontal: false, vertical: true)
                HStack {
                    Spacer()
                    Button("Not Now", action: done)
                    Button("Copy") {
                        busy = true
                        Task { await env.hall.copyIn(); done() }
                    }.keyboardShortcut(.defaultAction)
                }
            } else {
                Text("Where should the Hall keep your editions?").font(.title2.weight(.semibold))
                Text("On this device, or in a folder you choose. Point Inkwyn on your other computers and devices at the same "
                     + "shared folder, and they share one Hall. You can change this later in Settings ▸ Hall.")
                    .fixedSize(horizontal: false, vertical: true)
                if let failure { Text(failure).foregroundStyle(.red).fixedSize(horizontal: false, vertical: true) }
                HStack {
                    Spacer()
                    Button("Keep Editions on This Device") { choose(nil) }
                    Button("Choose a Folder…") { picking = true }.keyboardShortcut(.defaultAction)
                }
            }
        }
        .disabled(busy)
        .overlay { if busy { ProgressView() } }
        .fileImporter(isPresented: $picking, allowedContentTypes: [.folder]) { result in
            if case .success(let url) = result { choose(url) }
        }
    }

    private func choose(_ url: URL?) {
        busy = true
        Task {
            do {
                let n = try await env.hall.chooseFolder(url)
                env.penNames = (try? env.engine.getPenNames(appSupportRoot: env.appSupportRoot)) ?? env.penNames   // Q4: merged
                if n > 0 { toCopy = n } else { done() }
            } catch {
                failure = "That folder cannot be used: \((error as? ScriviError)?.message ?? error.localizedDescription)"
            }
            busy = false
        }
    }
}

/// R7: the chosen folder is not there — the Hall says so, and where it looks.
struct HallFolderUnavailable: View {
    @Environment(AppEnvironment.self) private var env

    var body: some View {
        VStack(spacing: 12) {
            Image(systemName: "externaldrive.badge.questionmark").font(.system(size: 48)).foregroundStyle(.secondary)
            Text("The Hall's folder is not available").font(.title2.weight(.semibold))
            Text(env.hall.folder.folder).font(.callout.monospaced()).foregroundStyle(.secondary).textSelection(.enabled)
            Text("Connect the drive or share it is on, or choose another folder in Settings ▸ Hall. Nothing is told or changed "
                 + "until it is back.").multilineTextAlignment(.center).frame(maxWidth: 420)
            Button("Try Again") { Task { await env.hall.load() } }
        }
        .padding()
    }
}

/// Q9: Settings ▸ Hall ▸ Editions folder — where it is, Change…, Use This Device. A change offers the copy (R4); nothing is ever
/// removed from the old place.
struct HallFolderSettings: View {
    @Environment(AppEnvironment.self) private var env
    @State private var picking = false
    @State private var toCopy = 0
    @State private var failure: String?

    var body: some View {
        let folder = env.hall.folder
        Section("Editions Folder") {
            LabeledContent("Kept in") {
                Text(folder.folder.isEmpty ? "This device" : folder.folder).textSelection(.enabled)
                    .foregroundStyle(folder.available ? .primary : .secondary)
            }
            if !folder.available { Text("Not available").foregroundStyle(.red) }
            HStack {
                Button("Change…") { picking = true }
                Button("Use This Device") { choose(nil) }.disabled(folder.folder.isEmpty)
            }
            if let failure { Text(failure).foregroundStyle(.red).fixedSize(horizontal: false, vertical: true) }
            Text("Point Inkwyn on each of your computers and devices at one shared folder to share one Hall. If two of them change "
                 + "the pen names or the arrangement at the same moment, the last change is kept.")
                .font(.callout).foregroundStyle(.secondary).fixedSize(horizontal: false, vertical: true)
        }
        .fileImporter(isPresented: $picking, allowedContentTypes: [.folder]) { result in
            if case .success(let url) = result { choose(url) }
        }
        .confirmationDialog("Copy your editions?", isPresented: Binding(get: { toCopy > 0 }, set: { if !$0 { toCopy = 0 } })) {
            Button("Copy") { Task { await env.hall.copyIn() } }
            Button("Not Now", role: .cancel) {}
        } message: {
            Text("This device has \(toCopy == 1 ? "an edition" : "\(toCopy) editions") the folder does not. They stay on this device too.")
        }
        .task { await env.hall.load() }
    }

    private func choose(_ url: URL?) {
        Task {
            do {
                toCopy = try await env.hall.chooseFolder(url)
                env.penNames = (try? env.engine.getPenNames(appSupportRoot: env.appSupportRoot)) ?? env.penNames
                failure = nil
            } catch {
                failure = "That folder cannot be used: \((error as? ScriviError)?.message ?? error.localizedDescription)"
            }
        }
    }
}

import SwiftUI
#if os(macOS)
import AppKit
#endif

// EP-061 S2 (SP-246): the destination shell and the Keep. Rulings: docs/Sprints/Sprint-SP-246.md.
//   Q2 — the current destination's glyph IS its Menu Expansion: one control, top-leading; the four destinations are items in it.
//   Q3 — the Hall, the Arcade and the Trunk are skeletons: glyph, name, invitation, an empty surface, no buttons.
//   Q6 — a work is a plain 3:2 card (title, pen name, words) until S3 draws the Folio.
//   Q7 — an unreachable work stays, dimmed, and can be removed from the Keep (its place only — never the work).
//   Q8 — the Keep's menu: Begin a Story…, Add a Work ▸, Inkwyn Settings…, and the four destinations.

/// What the shell asks its host to do: the host (LandingView) owns the sheets and pickers.
struct DestinationActions {
    var beginStory: () -> Void
    var addWork: () -> Void
    var addManuscript: () -> Void
    var addScrivener: () -> Void
    var addArchive: () -> Void
    var openSettings: () -> Void
}

struct DestinationShell: View {
    @Environment(AppEnvironment.self) private var env
    let actions: DestinationActions

    var body: some View {
        let keep = env.keep
        ZStack(alignment: .topLeading) {
            Group {
                switch keep.destination {
                case .keep: KeepSurface(actions: actions)
                default: SkeletonSurface(destination: keep.destination)
                }
            }
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .contextMenu { menuItems }   // Q8: the same commands on the exposed Ground
            DestinationMenu(destination: keep.destination) { menuItems }
                .padding(16)
        }
        .animation(.easeInOut(duration: 0.2), value: keep.destination)   // S03: a quiet, ordinary transition
    }

    @ViewBuilder private var menuItems: some View {
        let keep = env.keep
        if keep.destination == .keep {
            // SP-248 Q4: the Keep's own Undo / Redo, named as the Edit menu names them; disabled when there is nothing.
            let _ = keep.undoVersion
            let um = keep.undoManager
            Button(um?.undoMenuItemTitle ?? "Undo") { um?.undo() }.disabled(!(um?.canUndo ?? false))
            Button(um?.redoMenuItemTitle ?? "Redo") { um?.redo() }.disabled(!(um?.canRedo ?? false))
            Divider()
            Button("Begin a Story…", action: actions.beginStory)
            Menu("Add a Work") {
                Button("Open…", action: actions.addWork)
                Button("Manuscript…", action: actions.addManuscript)
                Button("Scrivener Project…", action: actions.addScrivener)
                Button("Archive…", action: actions.addArchive)
            }
            Button("Organize") { Task { await keep.organize() } }   // undoable, so it no longer asks (SP-248)
        }
        Button("Inkwyn Settings…", action: actions.openSettings)
        Divider()
        // Choosing the current one again only dismisses the menu (UX-03).
        ForEach(Destination.allCases) { d in
            Toggle(isOn: Binding(get: { keep.destination == d }, set: { if $0 { keep.destination = d } })) {
                Label(d.name, glyph: d.glyph)
            }
        }
    }
}

/// Q2/Q12: the current destination's glyph and name, top-leading; a click or tap opens its menu.
private struct DestinationMenu<Items: View>: View {
    let destination: Destination
    @ViewBuilder let items: () -> Items

    var body: some View {
        Menu { items() } label: {
            HStack(spacing: 8) {
                Image(destination.glyph).resizable().scaledToFit().frame(width: 32, height: 32)
                Text(destination.name).font(.title3.weight(.semibold))
            }
            .contentShape(Rectangle())
        }
        .menuStyle(.button)
        .buttonStyle(.plain)
        .menuIndicator(.hidden)
        .fixedSize()
        .accessibilityLabel("\(destination.name) menu")
    }
}

/// Q3: a destination not built yet.
private struct SkeletonSurface: View {
    let destination: Destination
    var body: some View {
        VStack(spacing: 12) {
            Image(destination.glyph).resizable().scaledToFit().frame(width: 64, height: 64).foregroundStyle(.secondary)
            Text(destination.name).font(.largeTitle.weight(.semibold))
            Text(destination.invitation).font(.title3).foregroundStyle(.secondary)
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
        .background(.background)
    }
}

/// The Keep: the core's 1600 × 1000 logical surface, fitted to the window (finite, never scrolling — K01).
private struct KeepSurface: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.undoManager) private var undoManager
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    let actions: DestinationActions
    #if os(macOS)
    @State private var pointer = Pointer()
    #endif

    var body: some View {
        let keep = env.keep
        GeometryReader { geo in
            let k = min(geo.size.width / KeepModel.surfaceWidth, geo.size.height / KeepModel.surfaceHeight)
            let ox = (geo.size.width - KeepModel.surfaceWidth * k) / 2
            let oy = (geo.size.height - KeepModel.surfaceHeight * k) / 2
            ZStack(alignment: .topLeading) {
                Color.clear.contentShape(Rectangle())
                    .onTapGesture { keep.selectedID = nil }
                ForEach(keep.surfaceWorks) { work in
                    let size = keep.size(of: work)   // SP-247 Q2: grows downward from its top-left
                    WorkCard(work: work, card: keep.cards[work.projectID] ?? .loading, folio: keep.folios[work.projectID],
                             selected: keep.selectedID == work.projectID, k: k * work.scale, surfaceK: k)
                        .position(x: ox + (work.x + size.width / 2) * k, y: oy + (work.y + size.height / 2) * k)
                }
            }
            // T-0724: Folios glide to a place the Keep sets — never a bounce; Reduce Motion shows the final state (AC13).
            .animation(reduceMotion ? nil : .easeOut(duration: 0.25), value: keep.glide)
            #if os(macOS)
            .onContinuousHover { phase in   // where ⌥-scroll scales (Q9: the Folio under the pointer)
                if case .active(let p) = phase { pointer.at = CGPoint(x: (p.x - ox) / k, y: (p.y - oy) / k) } else { pointer.at = nil }
            }
            #endif
        }
        .overlay(alignment: .bottom) {
            // §3.7: Begin a Story, persistent, near the bottom.
            Button(action: actions.beginStory) { Text("Begin a Story").font(.title3) }
                .buttonStyle(.borderedProminent)
                .padding(.bottom, 24)
        }
        .overlay(alignment: .top) {
            if let error = keep.error {
                Text(error).font(.callout).foregroundStyle(.red).padding(.top, 64).padding(.horizontal)
                    .onTapGesture { keep.error = nil }
            }
        }
        .task { await keep.load() }   // each time the Keep appears: a Mac reopen, an iOS return (Q1, AC5)
        .onAppear { keep.undoManager = undoManager }   // SP-248 Q11: the Keep's window's own undo stack
        #if os(macOS)
        .onAppear { pointer.monitor(keep) }
        .onDisappear { pointer.stop() }
        #endif
    }
}

#if os(macOS)
/// SP-247 Q9 / SP-248 Q3: ⌥-scroll has no SwiftUI modifier — a local scroll-wheel monitor while the Keep shows, scaling the
/// Folio under the pointer (an event anywhere else passes through).
@MainActor private final class Pointer {
    var at: CGPoint?
    private var token: Any?

    func monitor(_ keep: KeepModel) {
        guard token == nil else { return }
        token = NSEvent.addLocalMonitorForEvents(matching: .scrollWheel) { [weak self, weak keep] e in
            guard e.modifierFlags.contains(.option) else { return e }
            let notches = e.hasPreciseScrollingDeltas ? e.scrollingDeltaY / 10 : e.scrollingDeltaY   // a trackpad's points
            let consumed = MainActor.assumeIsolated { () -> Bool in
                guard let p = self?.at, let keep, let w = keep.work(at: p) else { return false }
                if notches != 0 { keep.scroll(projectID: w.projectID, notches: notches) }
                return true
            }
            return consumed ? nil : e
        }
    }

    func stop() {
        if let token { NSEvent.removeMonitor(token) }
        token = nil
    }
}
#endif

/// A work on the Keep: its Folio, drawn from its construction (SP-247 Q2, Q3), its information by size (Q4), and its
/// commands (Q6, SP-246 Q7).
private struct WorkCard: View {
    @Environment(AppEnvironment.self) private var env
    let work: KeepWork
    let card: KeepModel.Card
    let folio: FolioConstruction?
    let selected: Bool
    let k: Double   // logical units → points, at this Folio's scale
    let surfaceK: Double   // logical units → points, for the surface (a drag's distance)
    @State private var drag: CGSize = .zero
    @State private var shake = ShakeDetector()
    @State private var pinchBase: Double?
    @State private var changingBar = false
    @State private var adjustingSize = false
    private static let nudge = 40.0   // logical units moved by each keyboard / VoiceOver Move command
    // Q4 (TU-14): the information tiers, by the Folio's width on screen.
    private static let detailTier = 100.0, fullTier = 200.0

    var body: some View {
        let keep = env.keep
        let width = keep.cardWidth * k
        let cell = width / Double(KeepModel.gridWidth)
        let notched = !(folio?.primary.notches.isEmpty ?? true)
        ZStack(alignment: .topLeading) {
            if let ghost = keep.ghosts[work.projectID] {   // Q12: the suggestion, apart — up and to the left, behind the work
                SuggestionGhost(volume: ghost, cell: cell)
                    .offset(x: -SuggestionGhost.lift * cell, y: -SuggestionGhost.lift * cell)
                    .allowsHitTesting(false)
            }
            FolioShape(folio: folio, selected: selected)
                .shadow(color: .black.opacity(0.18), radius: 6 * k, y: 2 * k)
            // The writing sits in the nascent 3:2 area, below any notch: inside the Folio at every stage (K24).
            info(width: width)
                .padding(.horizontal, 3 * cell)
                .padding(.top, (notched ? 7.2 : 2.4) * cell)
                .padding(.bottom, 2.4 * cell)
                .frame(width: width, height: Double(KeepModel.nascentHeight) * cell)
        }
        .frame(width: cell * Double(KeepModel.gridWidth + KeepModel.volumeOffset(folio)),
               height: cell * Double(KeepModel.rowSpan(folio)), alignment: .topLeading)
        .opacity(isUnavailable ? 0.55 : 1)
        .contentShape(Rectangle())
        .offset(drag)
        .animation(nil, value: drag)   // the dragged Folio follows the finger exactly, even while a shake pushes others
        // T-0717 (K22.1): drag repositions; it brings the work forward as a click does. The default 10 pt threshold keeps
        // a click from becoming a drag (Interaction §1). A shake on the way rummages — pushes the Folios under it aside (SP-248 Q5); the whole drag is one
        // write and one undo entry (SP-248 Q1).
        .gesture(DragGesture()
            .onChanged { v in
                if drag == .zero { keep.beginDrag(projectID: work.projectID); shake = ShakeDetector() }
                drag = v.translation
                if shake.feed(CGPoint(x: v.translation.width, y: v.translation.height), at: v.time) {
                    keep.rummage(projectID: work.projectID, at: CGPoint(x: work.x + v.translation.width / surfaceK,
                                                                        y: work.y + v.translation.height / surfaceK))
                }
            }
            .onEnded { v in
                keep.move(projectID: work.projectID, x: work.x + v.translation.width / surfaceK,
                          y: work.y + v.translation.height / surfaceK)
                drag = .zero
            })
        // SP-247 Q9: a pinch scales about the centre, live; one entry when it ends (SP-248 Q3).
        .simultaneousGesture(MagnifyGesture()
            .onChanged { v in
                let base = pinchBase ?? work.scale
                pinchBase = base
                keep.scaleLocally(projectID: work.projectID, to: base * v.magnification)
            }
            .onEnded { _ in
                pinchBase = nil
                keep.commit("Change Size")
            })
        .onTapGesture(count: 2) {   // selects (and brings forward) first, then opens — never another work (user, 2026-11-29)
            keep.select(projectID: work.projectID)
            open()
        }
        .onTapGesture { keep.select(projectID: work.projectID) }
        .contextMenu { menu }   // opening the menu never restacks (K22.3)
        .sheet(isPresented: $changingBar) {
            if case .ready(let s) = card {
                BarSheet(summary: s) { bar in Task { await keep.setLiterary(work, bar: bar) } }
            }
        }
        // A popover beside the Folio, never over it: the writer watches the size change (user, 2026-11-30). A popover
        // on the phone too, not a sheet.
        .popover(isPresented: $adjustingSize, arrowEdge: .trailing) {
            SizeSheet(scale: work.scale,
                      preview: { keep.scaleLocally(projectID: work.projectID, to: $0) },
                      done: { keep.commit("Change Size") },
                      cancel: { keep.revert(projectID: work.projectID) })
                .presentationCompactAdaptation(.popover)
        }
        .accessibilityElement(children: .combine)
        .accessibilityAddTraits(.isButton)
        .accessibilityAction(named: "Open Manuscript") { open() }
        // AC13: every gesture has a command — the drag's.
        .accessibilityAction(named: "Move Left") { nudge(-Self.nudge, 0) }
        .accessibilityAction(named: "Move Right") { nudge(Self.nudge, 0) }
        .accessibilityAction(named: "Move Up") { nudge(0, -Self.nudge) }
        .accessibilityAction(named: "Move Down") { nudge(0, Self.nudge) }
        .accessibilityAction(named: "Make Larger") { keep.setScale(projectID: work.projectID, to: work.scale * 1.1) }
        .accessibilityAction(named: "Make Smaller") { keep.setScale(projectID: work.projectID, to: work.scale / 1.1) }
        .accessibilityAction(named: "Bring to Front") { keep.bringToFront(projectID: work.projectID) }
        .accessibilityAction(named: "Send to Back") { keep.sendToBack(projectID: work.projectID) }
    }

    @ViewBuilder private func info(width: Double) -> some View {
        VStack(spacing: 5 * k) {
            switch card {
            case .loading:
                ProgressView().controlSize(.small)
            case .ready(let s):
                Text(s.title.isEmpty ? "Untitled" : s.title)
                    .font(.system(size: 22 * k, weight: .semibold, design: .serif))
                    .multilineTextAlignment(.center)
                    .lineLimit(3).minimumScaleFactor(0.4)   // the title always inside its boundary (K24)
                if width >= Self.detailTier {
                    if let pen = s.penName { Text(pen).font(.system(size: 14 * k)).foregroundStyle(.secondary).lineLimit(1) }
                    Text(words(s.wordCount)).font(.system(size: 12 * k)).foregroundStyle(.secondary)
                }
                if width >= Self.fullTier, let detail = detail(s) {
                    Text(detail).font(.system(size: 11 * k)).foregroundStyle(.tertiary)
                        .multilineTextAlignment(.center).lineLimit(2).minimumScaleFactor(0.6)
                }
            case .unavailable(let reason):
                Text((work.lastPath as NSString).lastPathComponent).font(.system(size: 18 * k, weight: .semibold))
                    .lineLimit(2).minimumScaleFactor(0.5)
                Text("Not available").font(.system(size: 13 * k, weight: .medium))
                Text(reason).font(.system(size: 11 * k)).foregroundStyle(.secondary)
                    .multilineTextAlignment(.center).lineLimit(3).minimumScaleFactor(0.5)
            }
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    private func words(_ n: Int) -> String { n.formatted() + (n == 1 ? " word" : " words") }

    /// SP-247 Q14: past its bar, how many times over — the Folio shows it may be finished; the menu says by how much.
    private func timesTheBar(_ s: ProjectSummary) -> String {
        guard s.bar > 0, s.wordCount > s.bar else { return "" }
        return " — " + (Double(s.wordCount) / Double(s.bar)).formatted(.number.precision(.fractionLength(1))) + " × its bar"
    }

    /// The largest tier: chapters and scenes, the volumes, and a suggestion — quietly (Q4, Q6, Q8).
    private func detail(_ s: ProjectSummary) -> String? {
        var parts = ["\(s.chapterCount) \(s.chapterCount == 1 ? "chapter" : "chapters")",
                     "\(s.sceneCount) \(s.sceneCount == 1 ? "scene" : "scenes")"]
        if let v = folio?.volumeCount, v > 1 { parts.append("\(v) volumes") }
        var line = parts.joined(separator: " · ")
        if let next = LiteraryForm(rawValue: s.suggestion) { line += "\ncould be a \(next.name.lowercased())" }
        return line
    }

    @ViewBuilder private var menu: some View {
        let keep = env.keep
        if case .ready(let s) = card {
            Text("\(s.title.isEmpty ? "Untitled" : s.title) — \(words(s.wordCount))\(timesTheBar(s))")   // K22.5, Q14
            Button("Open Manuscript") { open() }
            Divider()
            Menu("Literary Form") {
                ForEach(LiteraryForm.allCases) { f in
                    Toggle(f.name, isOn: Binding(get: { s.form == f.rawValue },
                                                 set: { if $0 { Task { await keep.setLiterary(work, form: f) } } }))
                }
            }
            Button("Change the Bar…") { changingBar = true }
            if let next = LiteraryForm(rawValue: s.suggestion) {   // only while there is a suggestion (K21.4–9)
                Button("Make It a \(next.name)") { Task { await keep.setLiterary(work, form: next) } }
                Button("Dismiss the Suggestion") { Task { await keep.setLiterary(work, dismissSuggestion: true) } }
            }
        } else {
            Button("Open Manuscript") { open() }
        }
        Divider()   // SP-247 Q9
        Button("Bring to Front") { keep.bringToFront(projectID: work.projectID) }
        Button("Send to Back") { keep.sendToBack(projectID: work.projectID) }
        Button("Adjust Size…") { adjustingSize = true }
        Button("Restore Default Size") { keep.setScale(projectID: work.projectID, to: 1) }
            .disabled(work.scale == 1)
        if isUnavailable {
            Button("Remove from the Keep") { keep.remove(projectID: work.projectID) }
        }
    }

    private var isUnavailable: Bool { if case .unavailable = card { true } else { false } }

    private func nudge(_ dx: Double, _ dy: Double) {
        env.keep.move(projectID: work.projectID, x: work.x + dx, y: work.y + dy)
    }

    private func open() {
        let id = work.projectID
        Task {
            if await env.ensureOpenAndShow(projectID: id) == nil, env.projectError == nil {
                env.projectError = ScriviError(code: -1, message: "This work could not be opened.")
            }
        }
    }
}

/// SP-247 Q3: the Folio before artwork (S5) — its cells as one quiet paper shape: notches cut from the top, the frontier
/// ragged at the bottom; the envelope's empty cells faint, so a work with no words yet still has its 3:2 place. Past the
/// bar, further volumes stand behind, each offset right and down, the hindmost growing (Q13).
private struct FolioShape: View {
    let folio: FolioConstruction?
    let selected: Bool
    @Environment(\.colorScheme) private var scheme

    var body: some View {
        Canvas { ctx, size in
            let w = folio?.grid.width ?? KeepModel.gridWidth
            let c = size.width / Double(w + KeepModel.volumeOffset(folio))
            let dark = scheme == .dark
            let paper = dark ? Color(white: 0.24) : Color(red: 0.985, green: 0.972, blue: 0.945)
            let volumePaper = dark ? Color(white: 0.16) : Color(red: 0.87, green: 0.84, blue: 0.79)
            let edge = selected ? Color.accentColor : Color.secondary.opacity(0.45)
            let edgeWidth = selected ? 2.5 : 1.0
            guard let f = folio else {   // not read yet: the nascent envelope
                let r = Path(CGRect(x: 0, y: 0, width: Double(w) * c, height: Double(KeepModel.nascentHeight) * c))
                ctx.fill(r, with: .color(paper.opacity(0.5)))
                ctx.stroke(r, with: .color(edge), lineWidth: edgeWidth)
                return
            }
            // Q13 (user, 2026-11-30): volumes stand behind, each `behindStep` cells right and down; the hindmost grows, one at a
            // time, and shows complete only at the next multiple of the bar. Back to front.
            // Q15 (user, 2026-11-30): more than six behind — sheets 1–3, an ellipsis, then the hindmost, which is always the last
            // volume and keeps building in a cycle.
            let step = Double(KeepModel.behindStep) * c
            let hindmost = f.retiredCount + (f.growing == nil ? 0 : 1)
            if let g = f.growing {
                draw(g, offset: Double(hindmost) * step, fill: volumePaper, faint: nil,
                     edge: Color.secondary.opacity(0.45), edgeWidth: 1, w: w, c: c, in: &ctx)
            }
            for i in stride(from: f.retiredCount, to: 0, by: -1) where !f.elided || i <= 3 || i == hindmost {
                let o = Double(i) * step
                let sheet = SuggestionGhost.outline(width: w, height: f.grid.height, notches: f.primary.notches, c: c)
                    .offsetBy(dx: o, dy: o)
                ctx.fill(sheet, with: .color(volumePaper))
                ctx.stroke(sheet, with: .color(Color.secondary.opacity(0.45)), lineWidth: 1)
            }
            if f.elided {   // ⋱ down the stack's diagonal, from sheet 3's corner toward the hindmost's
                for t in [3.75, 4.5, 5.25] {
                    let p = CGPoint(x: Double(w) * c + t * step, y: Double(f.grid.height) * c + t * step)
                    ctx.fill(Path(ellipseIn: CGRect(x: p.x - 0.6 * c, y: p.y - 0.6 * c, width: 1.2 * c, height: 1.2 * c)),
                             with: .color(Color.secondary.opacity(0.8)))
                }
            }
            draw(f.primary, offset: 0, fill: paper, faint: paper.opacity(0.45), edge: edge, edgeWidth: edgeWidth, w: w, c: c,
                 in: &ctx)
        }
    }

    /// One volume's cells. Its notches are drawn as clean Vs: they never grow (K21.2), so they are not pixels — each cell the
    /// core cut is drawn with its row, and the true V is then cut from the whole.
    private func draw(_ v: FolioConstruction.Volume, offset o: Double, fill: Color, faint: Color?, edge: Color, edgeWidth: Double,
                      w: Int, c: Double, in ctx: inout GraphicsContext) {
        let rows = v.envelopeHeight
        var rowHasFill = [Bool](repeating: false, count: rows)
        for r in 0..<rows { rowHasFill[r] = (0..<w).contains { v.cell(row: r, col: $0) == .filled } }
        // A cut cell takes its row's state; the outline follows what is drawn — the whole envelope when its empty cells show
        // faint (the primary), else only the filled cells (a volume in front, whose empty envelope would cut a line across).
        func state(_ r: Int, _ col: Int) -> FolioConstruction.Volume.Cell {
            let cell = v.cell(row: r, col: col)
            return cell == .cut ? (rowHasFill[r] ? .filled : .empty) : cell
        }
        func drawn(_ r: Int, _ col: Int) -> Bool {
            guard r >= 0, r < rows, col >= 0, col < w else { return false }
            return faint == nil ? state(r, col) == .filled : true
        }
        var filled = Path(), empty = Path(), outline = Path()
        for r in 0..<rows {
            for col in 0..<w where drawn(r, col) || state(r, col) == .empty {
                let x = Double(col) * c + o, y = Double(r) * c + o
                // A hair over each cell, so neighbours never show a seam.
                let rect = CGRect(x: x - 0.25, y: y - 0.25, width: c + 0.5, height: c + 0.5)
                if state(r, col) == .filled { filled.addRect(rect) } else { empty.addRect(rect) }
                guard drawn(r, col) else { continue }
                if !drawn(r - 1, col) { outline.move(to: CGPoint(x: x, y: y)); outline.addLine(to: CGPoint(x: x + c, y: y)) }
                if !drawn(r + 1, col) { outline.move(to: CGPoint(x: x, y: y + c)); outline.addLine(to: CGPoint(x: x + c, y: y + c)) }
                if !drawn(r, col - 1) { outline.move(to: CGPoint(x: x, y: y)); outline.addLine(to: CGPoint(x: x, y: y + c)) }
                if !drawn(r, col + 1) { outline.move(to: CGPoint(x: x + c, y: y)); outline.addLine(to: CGPoint(x: x + c, y: y + c)) }
            }
        }
        // The notches: the core's 90° V — mouth 2·depth on the top edge, point `depth` rows down at its centre.
        var vees = Path(), cut = Path(CGRect(x: o - c, y: o - c, width: Double(w + 2) * c, height: Double(rows + 2) * c))
        for n in v.notches where rows > 0 && (faint != nil || rowHasFill[0]) {
            let l = CGPoint(x: Double(n.centre - n.depth) * c + o, y: o), r = CGPoint(x: Double(n.centre + n.depth) * c + o, y: o)
            let tip = CGPoint(x: Double(n.centre) * c + o, y: Double(n.depth) * c + o)
            cut.move(to: l); cut.addLine(to: tip); cut.addLine(to: r); cut.closeSubpath()
            vees.move(to: l); vees.addLine(to: tip); vees.addLine(to: r)
        }
        ctx.drawLayer { layer in
            layer.clip(to: cut, style: FillStyle(eoFill: true))
            if let faint { layer.fill(empty, with: .color(faint)) }
            layer.fill(filled, with: .color(fill))
            layer.stroke(outline, with: .color(edge), lineWidth: edgeWidth)
        }
        ctx.stroke(vees, with: .color(edge), lineWidth: edgeWidth)
    }
}

/// SP-247 Q12 (user, 2026-11-30): the suggested form as a ghost — its mature outline and notches, dashed, translucent and
/// tinted, set apart behind the work rather than over it. Gone when the suggestion is dismissed or taken.
private struct SuggestionGhost: View {
    let volume: FolioConstruction.Volume
    let cell: Double
    /// How far up and left of the work it stands, in cells: the volumes' own step (user, 2026-11-30).
    static let lift = Double(KeepModel.behindStep)

    var body: some View {
        let w = KeepModel.gridWidth, h = volume.envelopeHeight
        let shape = Self.outline(width: w, height: h, notches: volume.notches, c: cell)
        ZStack {
            shape.fill(Color.accentColor.opacity(0.07))
            shape.stroke(Color.accentColor.opacity(0.55), style: StrokeStyle(lineWidth: 1.2, dash: [5, 4]))
        }
        .frame(width: Double(w) * cell, height: Double(h) * cell)
        .accessibilityHidden(true)
    }

    /// A whole volume's edge: the rectangle, with each notch's V cut into the top.
    static func outline(width w: Int, height h: Int, notches: [FolioConstruction.Notch], c: Double) -> Path {
        var p = Path()
        p.move(to: .zero)
        for n in notches.sorted(by: { $0.centre < $1.centre }) {
            p.addLine(to: CGPoint(x: Double(n.centre - n.depth) * c, y: 0))
            p.addLine(to: CGPoint(x: Double(n.centre) * c, y: Double(n.depth) * c))
            p.addLine(to: CGPoint(x: Double(n.centre + n.depth) * c, y: 0))
        }
        p.addLine(to: CGPoint(x: Double(w) * c, y: 0))
        p.addLine(to: CGPoint(x: Double(w) * c, y: Double(h) * c))
        p.addLine(to: CGPoint(x: 0, y: Double(h) * c))
        p.closeSubpath()
        return p
    }
}

/// SP-247 Q9 / SP-248 Q3: Adjust Size… — 25 %–400 %, shown live on the Keep; one undo entry on Done, or when the popover
/// is dismissed by a click or tap elsewhere (what the writer sees is kept).
private struct SizeSheet: View {
    let preview: (Double) -> Void
    let done: () -> Void
    let cancel: () -> Void
    @Environment(\.dismiss) private var dismiss
    @State private var scale: Double
    @State private var finished = false

    init(scale: Double, preview: @escaping (Double) -> Void, done: @escaping () -> Void, cancel: @escaping () -> Void) {
        self.preview = preview; self.done = done; self.cancel = cancel
        _scale = State(initialValue: scale)
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("Adjust Size").font(.title2).fontWeight(.semibold)
            HStack {
                Slider(value: $scale, in: KeepModel.minScale...KeepModel.maxScale)
                Text(scale.formatted(.percent.precision(.fractionLength(0)))).monospacedDigit().frame(minWidth: 52, alignment: .trailing)
            }
            HStack {
                Spacer()
                Button("Cancel", role: .cancel) { finished = true; cancel(); dismiss() }
                Button("Done") { finished = true; done(); dismiss() }.keyboardShortcut(.defaultAction)
            }
        }
        .padding(24)
        .onChange(of: scale) { preview(scale) }
        .onDisappear { if !finished { done() } }
        #if os(macOS)
        .frame(minWidth: 360)
        #endif
    }
}

/// Q6: Change the Bar… — the words at which the work's Folio is mature. Never changes the form (K21.4–9).
private struct BarSheet: View {
    let summary: ProjectSummary
    let set: (Int) -> Void
    @Environment(\.dismiss) private var dismiss
    @State private var words: Int

    init(summary: ProjectSummary, set: @escaping (Int) -> Void) {
        self.summary = summary
        self.set = set
        _words = State(initialValue: summary.bar)
    }

    var body: some View {
        let form = LiteraryForm(rawValue: summary.form) ?? .novel
        VStack(alignment: .leading, spacing: 16) {
            Text("Change the Bar").font(.title2).fontWeight(.semibold)
            Text("The number of words at which “\(summary.title.isEmpty ? "Untitled" : summary.title)” has grown into a full \(form.name.lowercased()). It changes how its Folio grows, never its form.")
                .foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)
            LabeledContent("Words") {
                TextField("Words", value: $words, format: .number)
                    #if os(iOS)
                    .keyboardType(.numberPad)
                    #endif
            }
            HStack {
                Button("Use the Default") { set(0); dismiss() }
                    .disabled(summary.barIsDefault)
                Spacer()
                Button("Cancel", role: .cancel) { dismiss() }
                Button("Change") { set(words); dismiss() }
                    .keyboardShortcut(.defaultAction)
                    .disabled(words <= 0)
            }
        }
        .padding(24)
        #if os(macOS)
        .frame(minWidth: 420)
        #endif
    }
}

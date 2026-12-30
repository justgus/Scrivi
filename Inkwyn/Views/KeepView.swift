import SwiftUI
import UniformTypeIdentifiers
#if os(macOS)
import AppKit
#endif

// EP-061 S2 (SP-246): the destination shell and the Keep. Rulings: docs/Sprints/Sprint-SP-246.md.
//   Q2 — the current destination's glyph IS its Menu Expansion: one control, top-leading; the four destinations are items in it.
//   Q3 — the Trunk is a skeleton (the Hall is drawn since SP-261 — HallView.swift; the Arcade since SP-268 — ArcadeView.swift): glyph, name, invitation, an empty surface, no buttons.
//   Q6 — a work is a plain 3:2 card (title, pen name, words) until S3 draws the Folio.
//   Q7 — an unreachable work stays, dimmed, and can be removed from the Keep (its place only — never the work).
//   Q8 — the Keep's menu: the four destinations first (SP-314), then Begin a Story…, Add a Work ▸, and Inkwyn Settings… last.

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
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    @Environment(\.colorScheme) private var scheme
    let actions: DestinationActions
    @State private var organizing = false

    var body: some View {
        let keep = env.keep
        ZStack(alignment: .topLeading) {
            Group {
                switch keep.destination {
                case .keep: KeepSurface(actions: actions)
                case .hall: HallSurface()   // EP-063 S2 (SP-261)
                case .arcade: ArcadeSurface()   // EP-064 S2 (SP-268)
                case .trunk: TrunkSurface()     // EP-065 S3 (SP-296)
                }
            }
            .transition(arrivalTransition)
            .frame(maxWidth: .infinity, maxHeight: .infinity)
            .contextMenu { menuItems }   // Q8: the same commands on the exposed Ground
            #if os(macOS)
            .background(DestinationSwipe(keep: keep))   // SP-262 Q6: a two-finger trackpad swipe
            #elseif os(iOS)
            .gesture(DestinationSwipe(keep: keep))      // SP-262 Q6: a two-finger pan (visionOS: the destination menu)
            #endif
            DestinationMenu(destination: keep.destination) { menuItems }
                .padding(16)
                // I-0421: over the Arcade's sky, the label takes the sky's palette (as its Weave does), not the system's.
                .environment(\.colorScheme, keep.destination == .arcade && env.arcade.sky != nil
                             ? (env.arcade.lighting.skyDark ? .dark : .light) : scheme)
                // Q7: from the Keep's menu or the Ground's — a popover on the Mac and iPad, a sheet on the phone.
                .popover(isPresented: $organizing, arrowEdge: .bottom) {
                    OrganizeSheet { options in Task { await keep.organize(options) } }
                }
            BeginCeremonyLayer()   // SP-302 Q9
        }
        // SP-261 Q4, Q8: Tell this Story… from a Folio or a spine, and the Hall's list of the Keep's works.
        // SP-279 (T-0848): a new edition told from the Keep shows the Hall — the forward swipe's wipe (Q5); its tree then awakens.
        .sheet(item: Bindable(env.hall).tellTarget) { t in
            TellSheet(work: t.work) { made in
                env.hall.tellTarget = nil
                if made && env.keep.destination == .keep { env.keep.goToDestination(1) }
            }
        }
        .sheet(isPresented: Bindable(env.hall).choosingWork) { KeepWorkChooser { env.hall.choosingWork = false } }
        // SP-296 Q9: Set Aside… — an alert, so Cancel always shows (iOS hides a dialog's). A told work asks about its edition.
        .alert("Set Aside \"\(setAsideTitle)\"?", isPresented: Binding(get: { keep.settingAside != nil }, set: { if !$0 { keep.settingAside = nil } }),
               presenting: keep.settingAside) { w in
            let told = env.hall.editions(ofProject: w.projectID).map(\.editionID)
            if told.isEmpty {
                Button("Set Aside") { keep.setAside(projectID: w.projectID) }
            } else {
                Button("Set Aside, Keep in the Hall") { keep.setAside(projectID: w.projectID) }
                Button("Set Aside and Withdraw from the Hall") { keep.setAside(projectID: w.projectID, withdraw: true) }
            }
            Button("Cancel", role: .cancel) {}
        } message: { w in
            Text(env.hall.editions(ofProject: w.projectID).isEmpty
                 ? "It leaves the Keep and rests in the Trunk. Nothing in the work changes; Resume Production brings it back."
                 : "It leaves the Keep and rests in the Trunk. Its edition in the Hall can stay shown or be withdrawn; the edition itself never changes.")
        }
        // SP-314 Q10: Resume Production while another version is in the Keep — they change places.
        .alert(AppEnvironment.CopyQuestion.title, isPresented: Binding(get: { keep.resuming != nil }, set: { if !$0 { keep.resuming = nil } }),
               presenting: keep.resuming) { w in
            Button("Set the Other Aside") { keep.resumeInstead(w.id) }
            Button("Cancel", role: .cancel) {}
        } message: { w in
            Text("Another version of this work is \(keep.whereabouts(of: w.projectID)), at \(keep.work(w.projectID)?.lastPath ?? ""). "
                 + "Set it aside in the Trunk and resume “\((w.lastPath as NSString).lastPathComponent)” in its place?")
        }
        .sheet(item: Bindable(env.hall).admitting) { s in AdmitSheet(source: s.url) { env.hall.admitting = nil } }   // SP-263 Q2
        // SP-280: the Arcade and its covers read at launch, in the background — its first showing has nothing left to read.
        .task { await env.arcade.preload() }
        .clipped()   // T-0810: a wipe never shows outside the window
        #if os(iOS)
        .background { Rectangle().fill(Destination.surface).ignoresSafeArea() }   // [I-0441] after the clip: under the status bar too
        #endif
        .animation(reduceMotion ? nil : .easeInOut(duration: keep.arrival == 0 ? 0.2 : 0.35), value: keep.destination)   // S03; none under Reduce Motion
    }

    private var setAsideTitle: String {
        guard let w = env.keep.settingAside, case .ready(let s) = env.keep.cards[w.projectID], !s.title.isEmpty else { return "Untitled" }
        return s.title
    }

    /// T-0810: a swipe forward (fingers left) brings the next destination in from the trailing edge and the one shown leaves by
    /// the leading edge; back, the reverse. The destination menu fades (S03).
    private var arrivalTransition: AnyTransition {
        switch env.keep.arrival {
        case 1: .asymmetric(insertion: .move(edge: .trailing), removal: .move(edge: .leading))
        case -1: .asymmetric(insertion: .move(edge: .leading), removal: .move(edge: .trailing))
        default: .opacity
        }
    }

    @ViewBuilder private var menuItems: some View {
        let keep = env.keep
        // SP-314 (T-0980): the four destinations first, above the place's own commands.
        // Choosing the current one again only dismisses the menu (UX-03). These are the swipe's commands too (H14): Next /
        // Previous Destination were removed as redundant (SP-262 live pass, user 2026-12-03).
        ForEach(Destination.allCases) { d in
            Toggle(isOn: Binding(get: { keep.destination == d }, set: { if $0 { keep.choose(d) } })) {
                Label(d.name, glyph: d.glyph)
            }
        }
        Divider()
        if keep.destination == .keep {
            // SP-248 Q4: the Keep's own Undo / Redo, named as the Edit menu names them; disabled when there is nothing.
            let _ = keep.undoVersion
            let um = keep.undoManager
            Button(um?.undoMenuItemTitle ?? "Undo") { um?.undo() }.disabled(!(um?.canUndo ?? false))
            Button(um?.redoMenuItemTitle ?? "Redo") { um?.redo() }.disabled(!(um?.canRedo ?? false))
            Divider()
            Button("Begin a Story…", action: actions.beginStory)
            Menu("Add a Work") {
                Button("Inkwyn Project…", action: actions.addWork)
                Button("External Document…", action: actions.addManuscript)
                Button("Scrivener Project…", action: actions.addScrivener)
                Button("Archive…", action: actions.addArchive)
            }
            Button("Organize…") { organizing = true }   // SP-249 Q7: its options; one undo entry
            Menu("Shelf") {   // Q5: never hidden — expanded or collapsed, left or right
                Button(keep.shelfExpanded ? "Collapse" : "Expand") { keep.shelfExpanded.toggle() }
                Divider()
                Toggle("On the Left", isOn: Binding(get: { keep.shelfSide == "left" }, set: { if $0 { keep.setShelfSide("left") } }))
                Toggle("On the Right", isOn: Binding(get: { keep.shelfSide == "right" }, set: { if $0 { keep.setShelfSide("right") } }))
            }
            Divider()
        }
        if keep.destination == .hall {   // SP-261 Q8, Q10: the Hall's commands
            let hall = env.hall
            // SP-264 Q11: the Hall's own Undo / Redo — never the Keep's.
            let _ = hall.undoVersion
            Button(hall.undoManager.undoMenuItemTitle) { hall.undoManager.undo() }.disabled(!hall.undoManager.canUndo)
            Button(hall.undoManager.redoMenuItemTitle) { hall.undoManager.redo() }.disabled(!hall.undoManager.canRedo)
            Divider()
            Button("Tell a Story…") { hall.choosingWork = true }
            Button("Add a Completed Work…") { env.presentAddCompletedWork() }   // SP-263 Q1
            // SP-263 Q9: the shown pen name's, or every pen name's.
            let shown = hall.shownTab
            Menu("Export Bibliography") {
                if let shown, shown.id != HallTab.uncreditedID {
                    Section(shown.name) { bibliographyFormats(shown.id, shown.name) }
                }
                Section("All Pen Names") { bibliographyFormats(nil, nil) }
            }
            .disabled(hall.editions.isEmpty)
            if !hall.duplicates.isEmpty {   // T-0777
                Button("Remove Duplicate Editions…") { hall.confirmingCollapse = true }
            }
            Button("Organize…") { hall.organizing = true }.disabled(shown == nil)   // SP-264 Q9
            Button("Find…") { hall.finding = true }.disabled(shown == nil)          // SP-264 Q10
            if let e = hall.edition(hall.selectedID) {
                Divider()
                HallActions.menu(e, env)
            }
            if let shown, let id = hall.selectedID, hall.index(of: id, in: shown) != nil || hall.group(of: id, in: shown) != nil {
                Divider()
                HallActions.arrange(id, shown, env)   // SP-264 Q8: the chosen cover's or Group's
            }
            Divider()
        }
        if keep.destination == .arcade {   // SP-268 Q9: the Arcade's commands
            let arcade = env.arcade
            let _ = arcade.undoVersion   // Q14: the Arcade's own Undo / Redo
            Button(arcade.undoManager.undoMenuItemTitle) { arcade.undoManager.undo() }.disabled(!arcade.undoManager.canUndo)
            Button(arcade.undoManager.redoMenuItemTitle) { arcade.undoManager.redo() }.disabled(!arcade.undoManager.canRedo)
            Divider()
            Button("Add a Work…") { arcade.pick() }   // Q10
            Button("Add a Folder…") { arcade.pick(folder: true) }
            Button("Import Collection…") { arcade.pickingPackage = true }   // SP-270 Q14
            Button("Export Collection…") {
                arcade.exporting = ArcadeExportRequest(collectionID: arcade.selection.first.flatMap { arcade.collection($0.arch) }?.collectionID)
            }
            .disabled(arcade.collections.isEmpty)
            Button("New Collection…") {   // Q8: from the chosen works
                arcade.naming = ArcadeNaming(origin: .selection(arcade.selection.filter { $0.work != nil }), suggested: "")
            }
            Button("Organize…") { arcade.organizing = true }.disabled(arcade.arrangement.arches.isEmpty)   // Q13
            Button("Find…") { arcade.finding = true }.disabled(arcade.arrangement.arches.isEmpty)
            #if os(iOS)
            Button(arcade.selecting ? "Done Selecting" : "Select Works") { arcade.selecting.toggle() }   // Q8
            #endif
            if arcade.selection.count == 1, let o = arcade.selection.first {
                Divider()
                if o.work != nil { ArcadeActions.work(o, arcade) }
                else if let c = arcade.collection(o.arch) { ArcadeActions.collection(c, arcade) }
            }
            Divider()
        }
        if keep.destination == .trunk {   // SP-296 Q6: the camera's commands
            let trunk = env.trunk
            TrunkDestinationCommands(trunk: trunk)
            if trunk.mosaics.mosaic == nil, let id = trunk.selectedID, let o = trunk.objects.first(where: { $0.id == id }) {
                Divider()
                TrunkActions.menu(o, env)
            }
            Divider()
        }
        Button("Inkwyn Settings…", action: actions.openSettings)
    }

    @ViewBuilder private func bibliographyFormats(_ penNameID: String?, _ name: String?) -> some View {
        ForEach(ExportFormat.allCases, id: \.self) { f in
            Button(f.label) { Task { await env.exportBibliography(penNameID: penNameID, name: name, format: f) } }
        }
    }
}

#if os(macOS)
/// SP-262 Q6: a two-finger horizontal trackpad swipe moves between destinations — fingers left goes forward, as a browser's
/// back / forward, whatever the scrolling direction. Watched, never consumed (the Hall's grid still scrolls); only in this
/// window; ignored while ⌥ is held (the Keep's scaling) or a Folio is dragged.
private struct DestinationSwipe: NSViewRepresentable {
    let keep: KeepModel
    func makeNSView(context: Context) -> Watcher { Watcher(keep: keep) }
    func updateNSView(_ nsView: Watcher, context: Context) {}

    final class Watcher: NSView {
        private weak var keep: KeepModel?
        private var token: Any?
        private var swipe = CGPoint.zero
        init(keep: KeepModel) { self.keep = keep; super.init(frame: .zero) }
        required init?(coder: NSCoder) { fatalError("init(coder:) is not used") }

        override func viewDidMoveToWindow() {
            super.viewDidMoveToWindow()
            if let token { NSEvent.removeMonitor(token) }
            token = nil
            guard window != nil else { return }
            token = NSEvent.addLocalMonitorForEvents(matching: .scrollWheel) { [weak self] e in
                MainActor.assumeIsolated { self?.watch(e) }
                return e
            }
        }

        private func watch(_ e: NSEvent) {
            guard e.window === window, e.momentumPhase.isEmpty, !e.phase.isEmpty else { return }   // a trackpad gesture, here
            if e.phase.contains(.began) { swipe = .zero }
            if e.modifierFlags.contains(.option) || keep?.draggingFolio != nil { swipe = CGPoint(x: 0, y: CGFloat.infinity); return }
            let k: CGFloat = e.isDirectionInvertedFromDevice ? 1 : -1   // the fingers' own direction
            swipe.x += k * e.scrollingDeltaX
            swipe.y += abs(e.scrollingDeltaY)
            if e.phase.contains(.ended), abs(swipe.x) > 60, abs(swipe.x) > 2 * swipe.y {
                keep?.goToDestination(swipe.x < 0 ? 1 : -1)
            }
        }
    }
}
#elseif os(iOS)
/// SP-262 Q6: a two-finger horizontal pan moves between destinations (one finger moves Folios and scrolls); it completes on
/// release past a threshold. Alongside every other gesture — a pinch that wanders sideways is refused by the threshold.
private struct DestinationSwipe: UIGestureRecognizerRepresentable {
    let keep: KeepModel

    func makeUIGestureRecognizer(context: Context) -> UIPanGestureRecognizer {
        let pan = UIPanGestureRecognizer()
        pan.minimumNumberOfTouches = 2
        pan.maximumNumberOfTouches = 2
        pan.delegate = context.coordinator
        return pan
    }

    func handleUIGestureRecognizerAction(_ pan: UIPanGestureRecognizer, context: Context) {
        guard pan.state == .ended, keep.draggingFolio == nil, let view = pan.view else { return }
        let t = pan.translation(in: view)
        if abs(t.x) > 80, abs(t.x) > 2 * abs(t.y) { keep.goToDestination(t.x < 0 ? 1 : -1) }
    }

    func makeCoordinator(converter: CoordinateSpaceConverter) -> Coordinator { Coordinator() }

    final class Coordinator: NSObject, UIGestureRecognizerDelegate {
        func gestureRecognizer(_ g: UIGestureRecognizer, shouldRecognizeSimultaneouslyWith other: UIGestureRecognizer) -> Bool { true }
    }
}
#endif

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

/// The Keep: the core's 1600 × 1000 logical surface, fitted to the window (finite, never scrolling — K01).
private struct KeepSurface: View {
    @Environment(AppEnvironment.self) private var env
    @AppStorage(KeepModel.groundComplexityKey) private var groundComplexity = ""   // "" — the device's default (Q11)
    @AppStorage(KeepModel.weaveDensityKey) private var weaveDensity = ""   // "" — the device's default (SP-253 Q2)
    @Environment(\.undoManager) private var undoManager
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    let actions: DestinationActions
    @Namespace private var morph   // SP-249 Q6: a Folio and its spine are one view in two forms
    #if os(macOS)
    @State private var pointer = Pointer()
    #endif

    var body: some View {
        let keep = env.keep
        GeometryReader { geo in
            let (k, ox, oy) = KeepModel.fit(geo.size)
            let left = keep.shelfSide == "left"
            ZStack(alignment: left ? .topLeading : .topTrailing) {
                // SP-252 (T-0735): beneath everything, the whole window, never answering a tap. SP-253: where the surface lies in
                // it, so the Weave answers a touch where the Folio is.
                GroundLayer(surface: CGAffineTransform(a: k, b: 0, c: 0, d: k, tx: ox, ty: oy))
                ZStack(alignment: .topLeading) {
                    Color.clear.contentShape(Rectangle())
                        .onTapGesture { keep.endAwakening(); keep.selectedID = nil; keep.shelfExpanded = false }
                    ForEach(keep.surfaceWorks) { work in
                        let size = keep.size(of: work)   // SP-247 Q2: grows downward from its top-left
                        WorkCard(work: work, card: keep.cards[work.projectID] ?? .loading, folio: keep.folios[work.projectID],
                                 selected: keep.selectedID == work.projectID, k: k * work.scale, surfaceK: k)
                            .matchedGeometryEffect(id: work.projectID, in: morph)
                            // T-0740: arriving with the Awakening — faded up, settling from slightly smaller.
                            .opacity(keep.arriving.contains(work.projectID) ? 0 : 1)
                            .scaleEffect(keep.arriving.contains(work.projectID) ? 0.92 : 1)
                            .position(x: ox + (work.x + size.width / 2) * k, y: oy + (work.y + size.height / 2) * k)
                    }
                }
                #if os(macOS)
                .onContinuousHover { phase in   // where ⌥-scroll scales (Q9: the Folio under the pointer)
                    if case .active(let p) = phase { pointer.at = CGPoint(x: (p.x - ox) / k, y: (p.y - oy) / k) } else { pointer.at = nil }
                }
                #endif
                .zIndex(keep.draggingFolio == nil ? 0 : 2)   // a dragged Folio passes over the Shelf, never under it
                // SP-249 Q9: the Shelf, over the Keep's edge, never hidden.
                ShelfView(morph: morph, spine: ShelfView.spineSize(windowWidth: geo.size.width), height: geo.size.height - 64)
                    .padding(.top, 64)   // clear of the destination menu
                    .zIndex(1)
            }
            .coordinateSpace(.named(KeepSurface.space))
            // A spine dragged off the Shelf: onto the Keep, or to another slot (T-0726).
            .onDrop(of: [.keepWork], delegate: ShelfDrop(keep: keep) { p in
                guard let id = keep.draggingSpine, let w = keep.works.first(where: { $0.projectID == id }) else { return nil }
                let size = keep.size(of: w)
                return CGPoint(x: (p.x - ox) / k - size.width / 2, y: (p.y - oy) / k - size.height / 2)
            })
            // T-0724: Folios glide to a place the Keep sets — never a bounce; Reduce Motion shows the final state (AC13).
            .animation(reduceMotion ? nil : .easeOut(duration: 0.25), value: keep.glide)
            // K19: the Ground follows the presented membership (a cancelled Shelf drag never changes it) and its complexity.
            .onAppear { keep.refreshGround(); keep.awaken(reduceMotion: reduceMotion) }
            .onChange(of: keep.loaded) { keep.refreshGround(); keep.awaken(reduceMotion: reduceMotion) }   // T-0740: once read
            .onChange(of: keep.surfaceWorks.map(\.projectID)) { keep.refreshGround() }
            .onChange(of: groundComplexity) { keep.refreshGround() }
            .onChange(of: weaveDensity) { keep.refreshGround() }
        }
        .overlay(alignment: .bottom) {
            // §3.7: Begin a Story, persistent, near the bottom.
            Inscription(words: Destination.keep.invitation, place: .keep, action: actions.beginStory)   // SP-303
        }
        .overlay(alignment: .top) {
            if let error = keep.error {
                // [SP-293] on a material, not bare red: unreadable over the weave (the user, 2026-12-17).
                Text(error).font(.callout).foregroundStyle(.red)
                    .padding(.horizontal, 12).padding(.vertical, 8)
                    .background(.regularMaterial, in: RoundedRectangle(cornerRadius: 8))
                    .padding(.top, 64).padding(.horizontal)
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

extension KeepSurface {
    nonisolated static let space = "keep"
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
    @State private var artworkHistory = false
    @State private var choosingCover = false
    private static let nudge = 40.0   // logical units moved by each keyboard / VoiceOver Move command
    // Q4 (TU-14): the information tiers, by the Folio's width on screen.
    private static let detailTier = 100.0, fullTier = 200.0

    /// SP-250 Q7: with its glyph, the writing sits at the Folio's foot on a soft scrim, the glyph above it. The scrim HUGS its
    /// writing (a fixed box let a three-line title and the tiers spill out of it as the size changed — SP-250 live pass, iPad)
    /// and stands on the Folio's foot, growing upward. (Its own function: in `body` it was too much for visionOS's type-checker.)
    private func scrimmedInfo(width: Double, cell: Double, height: Double) -> some View {
        info(width: width, compact: true)
            .padding(.horizontal, 1.5 * cell).padding(.vertical, 0.8 * cell)
            .frame(width: width - 4 * cell)
            .background(.regularMaterial.opacity(0.9), in: RoundedRectangle(cornerRadius: 1.2 * cell))
            .padding(.bottom, cell)
            .frame(width: width, height: height, alignment: .bottom)
    }

    /// The writing sits in the nascent 3:2 area, below any notch: inside the Folio at every stage (K24).
    private func nascentInfo(width: Double, cell: Double, notched: Bool) -> some View {
        let top: Double = (notched ? 7.2 : 2.4) * cell
        return info(width: width)
            .padding(.horizontal, 3 * cell)
            .padding(.top, top)
            .padding(.bottom, 2.4 * cell)
            .frame(width: width, height: Double(KeepModel.nascentHeight) * cell)
    }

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
            Group {
                if let d = keep.drawingIn[work.projectID] {   // T-0732: drawn in, stroke by stroke
                    TimelineView(.animation) { t in
                        FolioShape(folio: folio, selected: selected, art: art,
                                   drawIn: (d.design, min(1, t.date.timeIntervalSince(d.start) / KeepModel.drawInDuration)))
                    }
                } else {
                    FolioShape(folio: folio, selected: selected, art: art)
                }
            }
            .shadow(color: .black.opacity(0.18), radius: 6 * k, y: 2 * k)
            if art != nil, let f = folio {
                scrimmedInfo(width: width, cell: cell, height: Double(f.primary.envelopeHeight) * cell)
            } else {
                nascentInfo(width: width, cell: cell, notched: notched)
            }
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
        .gesture(DragGesture(coordinateSpace: .named(KeepSurface.space))
            .onChanged { v in
                if drag == .zero {
                    keep.beginDrag(projectID: work.projectID); shake = ShakeDetector(); keep.draggingFolio = work.projectID
                }
                drag = v.translation
                let size = keep.size(of: work)   // T-0739: the Weave's disturbance travels under the dragged Folio's centre
                keep.holdWeave(at: CGPoint(x: work.x + size.width / 2 + v.translation.width / surfaceK,
                                           y: work.y + size.height / 2 + v.translation.height / surfaceK))
                keep.dragOverShelf(at: v.location)   // SP-249 Q14: over the Shelf it opens and shows the gap
                if shake.feed(CGPoint(x: v.translation.width, y: v.translation.height), at: v.time) {
                    keep.rummage(projectID: work.projectID, at: CGPoint(x: work.x + v.translation.width / surfaceK,
                                                                        y: work.y + v.translation.height / surfaceK))
                }
            }
            .onEnded { v in
                if let slot = keep.shelfDropIndex {   // dropped on the Shelf: there, and nothing else moves (Q2)
                    keep.placeOnShelf(projectID: work.projectID, at: slot)
                } else {
                    keep.move(projectID: work.projectID, x: work.x + v.translation.width / surfaceK,
                              y: work.y + v.translation.height / surfaceK)
                }
                drag = .zero
                keep.draggingFolio = nil
                keep.releaseWeave()
                keep.endShelfDrag()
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
        .sheet(isPresented: $artworkHistory) { ArtworkHistorySheet(work: work) }
        .sheet(isPresented: $choosingCover) { CoverSheet(work: work) }
        .accessibilityAction(named: "Another Symbol") { Task { await keep.anotherSymbol(work) } }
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
        .accessibilityAction(named: "Place on Shelf") { keep.placeOnShelf(projectID: work.projectID) }
    }

    private var art: KeepModel.Art? { env.keep.art[work.projectID] }

    /// `compact`: on a glyph's scrim — a two-line title and no chapter/scene tier, at its natural height.
    @ViewBuilder private func info(width: Double, compact: Bool = false) -> some View {
        VStack(spacing: 5 * k) {
            switch card {
            case .loading:
                ProgressView().controlSize(.small)
            case .ready(let s):
                Text(s.title.isEmpty ? "Untitled" : s.title)
                    .font(.system(size: 22 * k, weight: .semibold, design: .serif))
                    .multilineTextAlignment(.center)
                    .lineLimit(compact ? 2 : 3).minimumScaleFactor(0.4)   // the title always inside its boundary (K24)
                if let folder = env.keep.folder(of: work) {   // SP-314 Q11
                    Text(folder).font(.system(size: 13 * k)).foregroundStyle(.secondary).lineLimit(1).truncationMode(.middle)
                }
                if width >= Self.detailTier {
                    if let pen = s.penName { Text(pen).font(.system(size: 14 * k)).foregroundStyle(.secondary).lineLimit(1) }
                    Text(words(s.wordCount)).font(.system(size: 12 * k)).foregroundStyle(.secondary)
                }
                if !compact, width >= Self.fullTier, let detail = detail(s) {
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
        .frame(maxWidth: .infinity, maxHeight: compact ? nil : .infinity)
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
            FolioArtworkMenu(work: work, history: $artworkHistory, cover: $choosingCover)
            Button("Tell this Story…") { env.hall.tellTarget = TellTarget(work: work) }   // SP-261 Q4
            if let next = LiteraryForm(rawValue: s.suggestion) {   // only while there is a suggestion (K21.4–9)
                Button("Make It a \(next.name)") { Task { await keep.setLiterary(work, form: next) } }
                Button("Dismiss the Suggestion") { Task { await keep.setLiterary(work, dismissSuggestion: true) } }
            }
        } else {
            Button("Open Manuscript") { open() }
        }
        Divider()   // SP-247 Q9
        Button("Place on Shelf") { keep.placeOnShelf(projectID: work.projectID) }   // SP-249 Q2: the front
        Button("Bring to Front") { keep.bringToFront(projectID: work.projectID) }
        Button("Send to Back") { keep.sendToBack(projectID: work.projectID) }
        Button("Adjust Size…") { adjustingSize = true }
        Button("Restore Default Size") { keep.setScale(projectID: work.projectID, to: 1) }
            .disabled(work.scale == 1)
        // SP-276 live pass: any work, not only a dimmed one — the project stays on disk and can be added again.
        Button("Remove from the Keep") { keep.remove(projectID: work.projectID) }
        Button("Set Aside…") { Task { await env.hall.load(); keep.settingAside = work } }   // SP-296 Q9: to the Trunk (asks about its Hall edition)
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
struct FolioShape: View {   // SP-296: the Trunk draws a set-aside work as its Folio too
    let folio: FolioConstruction?
    let selected: Bool
    var art: KeepModel.Art? = nil   // SP-250: the committed glyph; nil — the paper Folio
    /// T-0732: a design drawing itself in, and how far (0…1) — drawn stroke by stroke in place of its image.
    var drawIn: (design: ArtworkDesign, progress: Double)? = nil
    /// Rows at the Folio's foot kept for the title's scrim; the glyph sits in the rows above (Q7).
    static let scrimRows = 11
    @Environment(\.colorScheme) private var scheme

    var body: some View {
        Canvas { ctx, size in
            let w = folio?.grid.width ?? KeepModel.gridWidth
            let c = size.width / Double(w + KeepModel.volumeOffset(folio))
            let dark = scheme == .dark
            let paper = dark ? Color(white: 0.32) : Color(red: 0.985, green: 0.972, blue: 0.945)
            // SP-254 step 4 (user, 2026-12-01: "stronger contrast on both platforms" — mostly in Dark Mode): the envelope's
            // unwritten cells in a tone of their own, not the paper made faint (which was ~9 levels from it), so growth shows.
            let unwritten = dark ? Color(white: 0.17).opacity(0.6) : Color(red: 0.86, green: 0.83, blue: 0.78).opacity(0.6)
            let volumePaper = art?.fieldDark ?? (dark ? Color(white: 0.16) : Color(red: 0.87, green: 0.84, blue: 0.79))
            let edge = selected ? Color.accentColor : Color.secondary.opacity(0.45)
            let edgeWidth = selected ? 2.5 : 1.0
            guard let f = folio else {   // not read yet: the nascent envelope
                let r = Path(CGRect(x: 0, y: 0, width: Double(w) * c, height: Double(KeepModel.nascentHeight) * c))
                ctx.fill(r, with: .color(unwritten))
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
            let field = drawIn.flatMap { Color(hex: $0.design.colour.field) } ?? art?.field ?? paper
            draw(f.primary, offset: 0, fill: field, faint: unwritten, edge: edge, edgeWidth: edgeWidth,
                 w: w, c: c, paint: painter(f.primary, w: w, c: c), in: &ctx)
        }
    }

    /// What fills the Folio's grown cells over its field: a design drawing itself in, a cover cut at its focus, or the
    /// committed glyph or design in its square.
    private func painter(_ v: FolioConstruction.Volume, w: Int, c: Double) -> ((inout GraphicsContext) -> Void)? {
        let square = glyphSquare(v, w: w, c: c)
        if let d = drawIn {
            let shown = Int((d.progress * Double(d.design.strokes.count)).rounded(.up))
            return { GlyphArt.drawStrokes(d.design, upTo: shown, in: square, &$0) }
        }
        guard let a = art else { return nil }
        if a.mode == "cover" {   // D3: the whole Folio, aspect-fill, the overflow cut at the focus — never stretched
            let fw = Double(w) * c, fh = Double(v.envelopeHeight) * c
            let iw = Double(a.image.width), ih = Double(a.image.height)
            let k = max(fw / iw, fh / ih), dw = iw * k, dh = ih * k
            let rect = CGRect(x: -(dw - fw) * a.focus.x, y: -(dh - fh) * a.focus.y, width: dw, height: dh)
            return { $0.draw(Image(decorative: a.image, scale: 1), in: rect) }
        }
        return { $0.draw(Image(decorative: a.image, scale: 1), in: square) }
    }

    /// The glyph's square: centred across the Folio, in the rows between any notch and the title's scrim at the foot (Q7).
    private func glyphSquare(_ v: FolioConstruction.Volume, w: Int, c: Double) -> CGRect {
        let top = v.notches.isEmpty ? 2.0 : Double(v.notches.map(\.depth).max() ?? 0) + 1
        let side = max(min(Double(w) - 4, Double(v.envelopeHeight) - top - Double(Self.scrimRows)), 8) * c
        return CGRect(x: (Double(w) * c - side) / 2, y: top * c, width: side, height: side)
    }

    /// One volume's cells. Its notches are drawn as clean Vs: they never grow (K21.2), so they are not pixels — each cell the
    /// core cut is drawn with its row, and the true V is then cut from the whole.
    private func draw(_ v: FolioConstruction.Volume, offset o: Double, fill: Color, faint: Color?, edge: Color, edgeWidth: Double,
                      w: Int, c: Double, paint: ((inout GraphicsContext) -> Void)? = nil, in ctx: inout GraphicsContext) {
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
            if let paint {   // the artwork, only where the Folio has grown (K24: revealed progressively)
                layer.drawLayer { g in
                    g.clip(to: filled)
                    g.translateBy(x: o, y: o)
                    paint(&g)
                }
            }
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

// MARK: — The Shelf (SP-249)

extension UTType {
    /// T-0726: a work dragged off the Shelf — private (Info.plist), so a manuscript or another app never accepts it.
    static let keepWork = UTType(exportedAs: "com.caposoft.scrivi.keep-work")
}

/// T-0726: a spine dropped on the Keep returns there; on the Shelf, it moves to that slot.
private struct ShelfDrop: DropDelegate {
    let keep: KeepModel
    /// A drop point ("keep" space) → the returning Folio's top-left, in logical units (centred on the point).
    let topLeft: (CGPoint) -> CGPoint?

    func validateDrop(info: DropInfo) -> Bool { keep.draggingSpine != nil }
    func dropUpdated(info: DropInfo) -> DropProposal? {
        keep.dragOverShelf(at: info.location)
        return DropProposal(operation: .move)
    }
    func dropExited(info: DropInfo) { keep.dragOverShelf(at: nil) }
    func performDrop(info: DropInfo) -> Bool {
        defer { keep.endShelfDrag() }
        guard let id = keep.draggingSpine else { return false }
        if let slot = keep.shelfDropIndex {
            let from = keep.shelf.firstIndex(of: id) ?? slot
            keep.reorderShelf(projectID: id, to: slot > from ? slot - 1 : slot)
        } else if let p = topLeft(info.location) {
            keep.returnToKeep(projectID: id, at: p)
        }
        return true
    }
}

/// SP-249 Q1 (user, 2026-11-30): a bookshelf along the Keep's edge, never hidden — the most recent spines 4 across and as
/// many rows as fit at rest; pulled out, the whole Shelf 10 across, with search and Arrange by…. Over the Keep (Q9).
private struct ShelfView: View {
    @Environment(AppEnvironment.self) private var env
    @Environment(\.accessibilityReduceMotion) private var reduceMotion
    let morph: Namespace.ID
    let spine: CGSize
    let height: Double
    @State private var query = ""
    @State private var descending = false
    @State private var barWork: KeepWork?
    @State private var historyWork: KeepWork?
    @State private var coverWork: KeepWork?
    static let collapsedColumns = 4, expandedColumns = 10
    static let pad = 6.0, plank = 3.0, rowGap = 6.0, header = 30.0

    /// Spines one width: 4 fill the collapsed Shelf, about 8 % of the window (Q9).
    static func spineSize(windowWidth: Double) -> CGSize {
        let w = min(max(windowWidth * 0.08, 72), 140) / Double(collapsedColumns)
        return CGSize(width: w, height: w * 5.5)
    }

    private enum Slot: Identifiable {
        case work(KeepWork), gap
        var id: String { if case .work(let w) = self { w.projectID } else { "gap" } }
    }

    var body: some View {
        let keep = env.keep
        let open = keep.shelfExpanded
        let cols = open ? Self.expandedColumns : Self.collapsedColumns
        let rowsFit = max(1, Int((height - Self.header) / (spine.height + Self.plank + Self.rowGap)))
        let works = open ? keep.shelfWorks : Array(keep.shelfWorks.prefix(cols * rowsFit))
        var slots = works.map(Slot.work)
        if let i = keep.shelfDropIndex, open { slots.insert(.gap, at: min(i, slots.count)) }
        let rows = stride(from: 0, to: slots.count, by: cols).map { Array(slots[$0..<min($0 + cols, slots.count)]) }
        return VStack(spacing: 0) {
            header(open: open, count: keep.shelf.count)
            if open {
                ScrollView { grid(rows) }
            } else {
                grid(rows)
                Spacer(minLength: 0)
            }
        }
        .frame(width: Double(cols) * spine.width + 2 * Self.pad, height: max(height, 0), alignment: .top)
        .background(RoundedRectangle(cornerRadius: 8).fill(.thinMaterial))
        .overlay(RoundedRectangle(cornerRadius: 8).stroke(Color.secondary.opacity(0.3)))
        .onGeometryChange(for: CGRect.self) { $0.frame(in: .named(KeepSurface.space)) } action: { keep.shelfFrame = $0 }
        .contentShape(Rectangle())
        .onTapGesture { if !keep.shelfExpanded { keep.shelfExpanded = true } }
        .animation(reduceMotion ? nil : .easeOut(duration: 0.2), value: open)
        .accessibilityElement(children: .contain)
        .accessibilityLabel("Shelf")
        .sheet(item: $historyWork) { w in ArtworkHistorySheet(work: w) }
        .sheet(item: $coverWork) { w in CoverSheet(work: w) }
        .sheet(item: $barWork) { w in
            if case .ready(let s) = keep.cards[w.projectID] {
                BarSheet(summary: s) { bar in Task { await keep.setLiterary(w, bar: bar) } }
            }
        }
    }

    @ViewBuilder private func header(open: Bool, count: Int) -> some View {
        let keep = env.keep
        let toward = (keep.shelfSide == "left") == open ? "chevron.left" : "chevron.right"
        HStack(spacing: 6) {
            if open {
                // Q12: by title only, never inside the works.
                TextField("Search titles", text: $query)
                    .textFieldStyle(.roundedBorder)
                    .onSubmit { query = "" }
                Menu {   // Q11: rewrites the Shelf's order — one undo entry
                    ForEach(ShelfOrder.allCases) { o in Button(o.label) { keep.arrangeShelf(by: o, descending: descending) } }
                    Divider()
                    Toggle("Descending", isOn: $descending)
                } label: { Image(systemName: "arrow.up.arrow.down") }
                .menuIndicator(.hidden)
                .fixedSize()
                .accessibilityLabel("Arrange the Shelf by")
            } else {
                Text("\(count)").font(.caption).foregroundStyle(.secondary).accessibilityLabel("\(count) on the Shelf")
                Spacer(minLength: 0)
            }
            Button { keep.shelfExpanded.toggle(); if !keep.shelfExpanded { query = "" } } label: { Image(systemName: toward) }
                .buttonStyle(.plain)
                .keyboardShortcut(open ? .cancelAction : nil)
                .accessibilityLabel(open ? "Collapse the Shelf" : "Expand the Shelf")
        }
        .padding(.horizontal, Self.pad)
        .frame(height: Self.header)
    }

    private func grid(_ rows: [[Slot]]) -> some View {
        VStack(alignment: .leading, spacing: Self.rowGap) {
            ForEach(rows.indices, id: \.self) { r in
                VStack(spacing: 0) {
                    HStack(alignment: .bottom, spacing: 0) {
                        ForEach(rows[r]) { slot in cell(slot) }
                    }
                    Rectangle().fill(Color.secondary.opacity(0.35)).frame(height: Self.plank)   // the plank
                }
            }
        }
        .padding(.horizontal, Self.pad)
    }

    @ViewBuilder private func cell(_ slot: Slot) -> some View {
        let keep = env.keep
        switch slot {
        case .gap:
            RoundedRectangle(cornerRadius: 2)
                .stroke(Color.accentColor, style: StrokeStyle(lineWidth: 1.5, dash: [3, 2]))
                .frame(width: spine.width, height: spine.height)
                .onGeometryChange(for: CGRect.self) { $0.frame(in: .named(KeepSurface.space)) } action: { keep.gapFrame = $0 }
        case .work(let w):
            let summary: ProjectSummary? = if case .ready(let s) = keep.cards[w.projectID] { s } else { nil }
            let title = summary.map { $0.title.isEmpty ? "Untitled" : $0.title } ?? (w.lastPath as NSString).lastPathComponent
            let called = KeepModel.called(title, keep.folder(of: w))   // SP-314 Q11
            let matches = query.isEmpty || title.localizedCaseInsensitiveContains(query)
            SpineView(title: title, penName: summary?.penName, form: keep.spines[w.projectID]?.form ?? summary?.form ?? "novel",
                      volumes: keep.spines[w.projectID]?.volumeCount ?? keep.folios[w.projectID]?.volumeCount ?? 1,
                      art: keep.art[w.projectID])
                .frame(width: spine.width, height: spine.height)
                .contentShape(Rectangle())   // its own slot only: the art's square and the turned title overflow it, and clipShape never clips a hit
                .opacity(matches ? 1 : 0.25)
                .matchedGeometryEffect(id: w.projectID, in: morph)
                .onGeometryChange(for: CGRect.self) { $0.frame(in: .named(KeepSurface.space)) } action: { keep.spineFrames[w.projectID] = $0 }
                .help(summary.map { "\(called)\($0.penName.map { " — " + $0 } ?? "") — \($0.wordCount.formatted()) words" } ?? title)
                .onTapGesture(count: 2) { open(w.projectID) }   // Q13: opened, and still on the Shelf
                .onTapGesture { if !keep.shelfExpanded { keep.shelfExpanded = true } }
                .onDrag {   // T-0726: out onto the Keep, or to another slot
                    keep.draggingSpine = w.projectID
                    let p = NSItemProvider()
                    let id = w.projectID
                    p.registerDataRepresentation(forTypeIdentifier: UTType.keepWork.identifier, visibility: .ownProcess) { done in
                        done(Data(id.utf8), nil)
                        return nil
                    }
                    return p
                }
                .contextMenu { spineMenu(w, summary) }
                .accessibilityElement(children: .ignore)
                .accessibilityLabel(summary.map { "\(called), \($0.wordCount.formatted()) words" } ?? called)
                .accessibilityAddTraits(.isButton)
                .accessibilityAction(named: "Open Manuscript") { open(w.projectID) }
                .accessibilityAction(named: "Return to the Keep") { keep.returnToKeep(projectID: w.projectID) }
                .accessibilityAction(named: "Remove from the Keep") { keep.remove(projectID: w.projectID) }
                .accessibilityAction(named: "Move Up") { move(w.projectID, by: -1) }
                .accessibilityAction(named: "Move Down") { move(w.projectID, by: 1) }
        }
    }

    /// Q13: a shelved work's commands — the Keep's own (size, Z) are not here.
    @ViewBuilder private func spineMenu(_ w: KeepWork, _ s: ProjectSummary?) -> some View {
        let keep = env.keep
        if let s { Text("\(s.title.isEmpty ? "Untitled" : s.title) — \(s.wordCount.formatted()) words") }
        Button("Open Manuscript") { open(w.projectID) }
        Button("Return to the Keep") { keep.returnToKeep(projectID: w.projectID) }
        Button("Remove from the Keep") { keep.remove(projectID: w.projectID) }   // SP-276 live pass: any work
        Button("Set Aside…") { Task { await env.hall.load(); keep.settingAside = w } }   // SP-296 Q9: to the Trunk (asks about its Hall edition)
        if let s {
            Divider()
            Menu("Literary Form") {
                ForEach(LiteraryForm.allCases) { f in
                    Toggle(f.name, isOn: Binding(get: { s.form == f.rawValue },
                                                 set: { if $0 { Task { await keep.setLiterary(w, form: f) } } }))
                }
            }
            Button("Change the Bar…") { barWork = w }
            FolioArtworkMenu(work: w, history: Binding(get: { historyWork != nil }, set: { historyWork = $0 ? w : nil }),
                             cover: Binding(get: { coverWork != nil }, set: { coverWork = $0 ? w : nil }))
            Button("Tell this Story…") { env.hall.tellTarget = TellTarget(work: w) }   // SP-261 Q4
        }
    }

    private func move(_ id: String, by d: Int) {
        let keep = env.keep
        guard let i = keep.shelf.firstIndex(of: id) else { return }
        keep.reorderShelf(projectID: id, to: i + d)
    }

    private func open(_ id: String) {
        Task {
            if await env.ensureOpenAndShow(projectID: id) == nil, env.projectError == nil {
                env.projectError = ScriviError(code: -1, message: "This work could not be opened.")
            }
        }
    }
}

/// SP-249 Q10: a work as a book spine — the title down its length, the form's notches at its head (the Folio's own
/// discriminator), a band for each volume past the first, the pen name at its foot when there is room.
private struct SpineView: View {
    let title: String
    let penName: String?
    let form: String
    let volumes: Int
    var art: KeepModel.Art? = nil   // SP-250 Q11: the glyph, a slice through its centre down the spine
    @Environment(\.colorScheme) private var scheme

    var body: some View {
        GeometryReader { g in
            let w = g.size.width, h = g.size.height
            let notches = form == LiteraryForm.shortStory.rawValue ? 2 : form == LiteraryForm.novella.rawValue ? 1 : 0
            let depth = w * 0.22, head = w * 0.5
            let bands = min(max(volumes - 1, 0), 6), bandStep = w * 0.16
            let foot = Double(bands) * bandStep + w * 0.25
            let shape = Self.outline(w: w, h: h, notches: notches, depth: depth)
            let paper = scheme == .dark ? Color(white: 0.32) : Color(red: 0.985, green: 0.972, blue: 0.945)   // as FolioShape
            ZStack(alignment: .topLeading) {
                shape.fill(art?.field ?? paper)
                if let art {   // the glyph's centre, as tall as the spine — clipped to its shape
                    Image(decorative: art.image, scale: 1).resizable().scaledToFill()
                        .frame(width: h, height: h).position(x: w / 2, y: h / 2)
                        .clipShape(shape)
                    shape.fill(.regularMaterial.opacity(0.55))   // a scrim, so the title reads down it
                }
                shape.stroke(Color.secondary.opacity(0.5), lineWidth: 0.75)
                ForEach(0..<bands, id: \.self) { i in   // the volumes behind, as bands at the foot
                    Rectangle().fill(Color.secondary.opacity(0.45))
                        .frame(width: w - 2, height: 1)
                        .offset(x: 1, y: h - w * 0.2 - Double(i) * bandStep)
                }
                HStack(spacing: 4) {
                    Text(title).font(.system(size: w * 0.42, weight: .semibold, design: .serif))
                        .lineLimit(1).minimumScaleFactor(0.5)
                    Spacer(minLength: 2)
                    if let penName, h - head - foot > w * 4 {
                        Text(penName).font(.system(size: w * 0.3)).foregroundStyle(.secondary).lineLimit(1)
                    }
                }
                .frame(width: max(h - head - foot, 1), height: w)
                .rotationEffect(.degrees(90))
                .position(x: w / 2, y: head + (h - head - foot) / 2)
            }
        }
    }

    /// The spine's edge, each notch a V cut into its head.
    static func outline(w: Double, h: Double, notches: Int, depth: Double) -> Path {
        var p = Path()
        p.move(to: .zero)
        for i in 0..<notches {
            let c = w * Double(i + 1) / Double(notches + 1), half = min(depth, w / Double(2 * (notches + 1)))
            p.addLine(to: CGPoint(x: c - half, y: 0))
            p.addLine(to: CGPoint(x: c, y: depth))
            p.addLine(to: CGPoint(x: c + half, y: 0))
        }
        p.addLine(to: CGPoint(x: w, y: 0))
        p.addLine(to: CGPoint(x: w, y: h))
        p.addLine(to: CGPoint(x: 0, y: h))
        p.closeSubpath()
        return p
    }
}

/// SP-249 Q7: Organize… — order, group and spacing; one undo entry; the choices remembered on this device.
private struct OrganizeSheet: View {
    let run: (OrganizeOptions) -> Void
    @Environment(\.dismiss) private var dismiss
    @State private var o = OrganizeOptions.current

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            Text("Organize").font(.title2).fontWeight(.semibold)
            Picker("Order", selection: $o.order) { ForEach(OrganizeOptions.Order.allCases) { Text($0.label).tag($0) } }
            Picker("Direction", selection: $o.descending) {
                Text("Ascending").tag(false)
                Text("Descending").tag(true)
            }
            .pickerStyle(.segmented)
            .disabled(o.order == .none)
            Picker("Group", selection: $o.group) { ForEach(OrganizeOptions.Group.allCases) { Text($0.label).tag($0) } }
            Picker("Spacing", selection: $o.spacing) { ForEach(OrganizeOptions.Spacing.allCases) { Text($0.label).tag($0) } }
                .pickerStyle(.segmented)
            HStack {
                Spacer()
                Button("Cancel", role: .cancel) { dismiss() }
                Button("Organize") { OrganizeOptions.current = o; run(o); dismiss() }.keyboardShortcut(.defaultAction)
            }
        }
        .padding(20)
        .frame(minWidth: 340)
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

import SwiftUI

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
    @State private var confirmOrganize = false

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
        // shortcut: confirmed because spatial undo does not exist yet; S3's undo replaces the question.
        .confirmationDialog("Organize the Keep?", isPresented: $confirmOrganize) {
            Button("Organize") { Task { await keep.organize() } }
        } message: {
            Text("Every work is strewn afresh across the Keep. This cannot be undone yet.")
        }
    }

    @ViewBuilder private var menuItems: some View {
        let keep = env.keep
        if keep.destination == .keep {
            Button("Begin a Story…", action: actions.beginStory)
            Menu("Add a Work") {
                Button("Open…", action: actions.addWork)
                Button("Manuscript…", action: actions.addManuscript)
                Button("Scrivener Project…", action: actions.addScrivener)
                Button("Archive…", action: actions.addArchive)
            }
            Button("Organize…") { confirmOrganize = true }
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
    let actions: DestinationActions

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
                    WorkCard(work: work, card: keep.cards[work.projectID] ?? .loading,
                             selected: keep.selectedID == work.projectID, k: k * work.scale, surfaceK: k)
                        .position(x: ox + (work.x + keep.cardWidth * work.scale / 2) * k,
                                  y: oy + (work.y + keep.cardHeight * work.scale / 2) * k)
                }
            }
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
    }
}

/// Q6/Q7: a work's placeholder card.
private struct WorkCard: View {
    @Environment(AppEnvironment.self) private var env
    let work: KeepWork
    let card: KeepModel.Card
    let selected: Bool
    let k: Double   // logical units → points, at this Folio's scale
    let surfaceK: Double   // logical units → points, for the surface (a drag's distance)
    @State private var drag: CGSize = .zero
    private static let nudge = 40.0   // logical units moved by each keyboard / VoiceOver Move command

    var body: some View {
        let keep = env.keep
        VStack(spacing: 6 * k) {
            switch card {
            case .loading:
                ProgressView().controlSize(.small)
            case .ready(let s):
                Text(s.title.isEmpty ? "Untitled" : s.title)
                    .font(.system(size: 22 * k, weight: .semibold, design: .serif))
                    .multilineTextAlignment(.center)
                    .lineLimit(3).minimumScaleFactor(0.5)   // the title always inside its boundary (K24)
                if let pen = s.penName { Text(pen).font(.system(size: 14 * k)).foregroundStyle(.secondary).lineLimit(1) }
                Text(s.wordCount.formatted() + (s.wordCount == 1 ? " word" : " words"))
                    .font(.system(size: 12 * k)).foregroundStyle(.tertiary)
            case .unavailable(let reason):
                Text((work.lastPath as NSString).lastPathComponent).font(.system(size: 18 * k, weight: .semibold))
                    .lineLimit(2).minimumScaleFactor(0.5)
                Text("Not available").font(.system(size: 13 * k, weight: .medium))
                Text(reason).font(.system(size: 11 * k)).foregroundStyle(.secondary)
                    .multilineTextAlignment(.center).lineLimit(3).minimumScaleFactor(0.5)
            }
        }
        .padding(14 * k)
        .frame(width: keep.cardWidth * k, height: keep.cardHeight * k)
        .background(RoundedRectangle(cornerRadius: 10 * k).fill(.background))
        .overlay(RoundedRectangle(cornerRadius: 10 * k)
            .strokeBorder(selected ? Color.accentColor : Color.secondary.opacity(0.4), lineWidth: selected ? 2.5 : 1))
        .shadow(color: .black.opacity(0.15), radius: 6 * k, y: 2 * k)
        .opacity(isUnavailable ? 0.55 : 1)
        .contentShape(RoundedRectangle(cornerRadius: 10 * k))
        .offset(drag)
        // T-0717 (K22.1): drag repositions; it brings the work forward as a click does. The default 10 pt threshold keeps
        // a click from becoming a drag (Interaction §1).
        .gesture(DragGesture()
            .onChanged { v in
                if drag == .zero { keep.select(projectID: work.projectID) }
                drag = v.translation
            }
            .onEnded { v in
                keep.move(projectID: work.projectID, x: work.x + v.translation.width / surfaceK,
                          y: work.y + v.translation.height / surfaceK)
                drag = .zero
            })
        .onTapGesture(count: 2) {   // selects (and brings forward) first, then opens — never another work (user, 2026-11-29)
            keep.select(projectID: work.projectID)
            open()
        }
        .onTapGesture { keep.select(projectID: work.projectID) }
        .contextMenu {   // opening the menu never restacks (K22.3)
            Button("Open Manuscript") { open() }
            if isUnavailable {
                Button("Remove from the Keep") { keep.remove(projectID: work.projectID) }
            }
        }
        .accessibilityElement(children: .combine)
        .accessibilityAddTraits(.isButton)
        .accessibilityAction(named: "Open Manuscript") { open() }
        // AC13: every gesture has a command — the drag's.
        .accessibilityAction(named: "Move Left") { nudge(-Self.nudge, 0) }
        .accessibilityAction(named: "Move Right") { nudge(Self.nudge, 0) }
        .accessibilityAction(named: "Move Up") { nudge(0, -Self.nudge) }
        .accessibilityAction(named: "Move Down") { nudge(0, Self.nudge) }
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

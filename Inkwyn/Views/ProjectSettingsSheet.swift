import SwiftUI

struct ProjectSettingsSheet: View {

    var prefs: ProjectPreferences
    @Environment(\.dismiss) private var dismiss
    @Environment(AppEnvironment.self) private var env
    @Environment(ProjectSession.self) private var session

    // Undo-history capacity (Trade T1), loaded from the engine on appear.
    @State private var historyCapacity: Int = 20000
    // Stale-branch age threshold (§5, T-0212); a branch untouched this many days
    // is offered for purge. Loaded from the engine on appear.
    @State private var staleBranchDays: Int = 7
    @State private var historyLoaded = false
    @State private var archiveBytes: Int = 0   // [SP-293] Q4: read-only

    // [SP-293] T-0898: one page per section, laid out as Settings is — a sidebar beside the page where there is room
    // (Mac, iPad), a list that pushes each page where there is not (iPhone). NavigationSplitView collapses by itself.
    enum Page: String, CaseIterable, Identifiable {
        case project = "Project", authors = "Authors", relationTypes = "Relationship Types"
        case writingSurface = "Writing Surface", undoHistory = "Undo History"
        var id: Self { self }
        var symbol: String {
            switch self {
            case .project: "doc.text"
            case .authors: "person.2"
            case .relationTypes: "point.3.connected.trianglepath.dotted"
            case .writingSurface: "textformat"
            case .undoHistory: "clock.arrow.circlepath"
            }
        }
    }
    @State private var page: Page?
    #if !os(macOS)
    @Environment(\.horizontalSizeClass) private var sizeClass
    #endif

    private var pages: [Page] {
        session.projectRootPath == nil ? Page.allCases.filter { $0 != .authors && $0 != .relationTypes } : Page.allCases
    }

    var body: some View {
        NavigationSplitView {
            List(pages, selection: $page) { p in
                NavigationLink(value: p) { Label(p.rawValue, systemImage: p.symbol) }
            }
            .navigationTitle("Project Settings")
            #if os(macOS)
            .navigationSplitViewColumnWidth(190)
            #else
            .toolbar { if sizeClass == .compact { done } }   // the list is the root on iPhone: Done lives on it
            #endif
        } detail: {
            Form { content(page ?? .project) }
                // I-0254: grouped rows put label and value on one line at a width the sheet can hold.
                // ⚠️ `.labelsHidden()` on each field: a TextField inside LabeledContent
                // otherwise draws its title as a SECOND label beside the row's own.
                .formStyle(.grouped)
                .navigationTitle((page ?? .project).rawValue)
                #if !os(macOS)
                .toolbar { if sizeClass != .compact { done } }
                #else
                .toolbar { done }
                #endif
        }
        .onAppear {
            loadHistorySettings()
            #if !os(macOS)
            if sizeClass != .compact { page = .project }   // iPhone opens on the list, as Settings does
            #else
            page = .project
            #endif
        }
        #if os(macOS)
        .frame(minWidth: 680, idealWidth: 700, minHeight: 440, idealHeight: 480)
        #endif
    }

    private var done: some ToolbarContent {
        ToolbarItem(placement: .confirmationAction) {
            Button("Done") { saveHistorySettings(); dismiss() }
        }
    }

    @ViewBuilder private func content(_ page: Page) -> some View {
        switch page {
        case .project:
            Section("Project") {
                LabeledContent("Title") {
                    TextField("Title", text: Bindable(prefs).projectTitle, prompt: Text("Untitled"))
                        .multilineTextAlignment(.trailing)
                        .labelsHidden()
                }
                LabeledContent("Subtitle") {
                    TextField("Subtitle", text: Bindable(prefs).projectSubtitle, prompt: Text("Optional"))
                        .multilineTextAlignment(.trailing)
                        .labelsHidden()
                }
            }
        case .authors:
            // EP-058 S2 (SP-210): who wrote this project, and who this machine writes as.
            if let root = session.projectRootPath { AuthorsSection(rootPath: root, onWritingAs: session.adoptWritingAs) }
        case .relationTypes:
            // [SP-237] (EP-059 C5): the project's relationship types.
            if let root = session.projectRootPath { RelationTypesSection(engine: env.engine, rootPath: root) }
        case .writingSurface:
            Section("Writing Surface") {
                Toggle("Show chapter titles in manuscript", isOn: Bindable(prefs).showChapterTitles)
            }
            // ✅ EP-047 S2 (P2, P5a, P8): the manuscript's type — a BUNDLED face and a size, per project (it travels).
            Section("Typography") {
                Picker("Typeface", selection: Bindable(prefs).typeface) {
                    ForEach(BundledFonts.faces) { face in
                        Text(face.name).font(.custom(face.name, size: 14)).tag(face.name)
                    }
                    // A face from a later Scrivi stays selected (and stored) — drawn in the default meanwhile.
                    if !BundledFonts.faces.contains(where: { $0.name == prefs.typeface }) {
                        Text("\(prefs.typeface) (not in this version)").tag(prefs.typeface)
                    }
                }
                Stepper(value: Bindable(prefs).textSize,
                        in: Double(ManuscriptTypography.sizeRange.lowerBound)...Double(ManuscriptTypography.sizeRange.upperBound),
                        step: 1) {
                    LabeledContent("Text size", value: "\(Int(prefs.textSize)) pt")
                }
                // ✅ EP-047 S3 (P3, P10): drawn, never typed — zero characters in the manuscript.
                Picker("Paragraph indent", selection: Bindable(prefs).paragraphIndent) {
                    Text("Book convention").tag(ManuscriptTypography.ParagraphIndent.book.rawValue)
                    Text("Every paragraph").tag(ManuscriptTypography.ParagraphIndent.every.rawValue)
                    Text("None").tag(ManuscriptTypography.ParagraphIndent.none.rawValue)
                }
                Stepper(value: Bindable(prefs).indentEm,
                        in: Double(ManuscriptTypography.indentEmRange.lowerBound)...Double(ManuscriptTypography.indentEmRange.upperBound),
                        step: 0.5) {
                    LabeledContent("Indent", value: String(format: "%.1f em", prefs.indentEm))
                }
                .disabled(prefs.paragraphIndent == ManuscriptTypography.ParagraphIndent.none.rawValue)
            }
        case .undoHistory:
            Section("Undo History") {
                LabeledContent("Undo reaches back") {   // [SP-293] Q3
                    TextField("Undo reaches back", value: $historyCapacity, format: .number)
                        .multilineTextAlignment(.trailing)
                        .labelsHidden()
                        #if os(macOS)
                        .frame(width: 100)
                        #endif
                }
                Text("Older edits leave undo but stay in the project's archived history. The current text is always kept.")
                    .font(.caption)
                    .foregroundStyle(.secondary)
                LabeledContent("Stale after (days)") {
                    TextField("Stale after (days)", value: $staleBranchDays, format: .number)
                        .multilineTextAlignment(.trailing)
                        .labelsHidden()
                        #if os(macOS)
                        .frame(width: 100)
                        #endif
                }
                Text("Branches untouched for this many days are listed in Project ▸ Stale History Branches….")
                    .font(.caption)
                    .foregroundStyle(.secondary)
                // [SP-293] Q4 (EP-062 Q7): shown, never capped, no command to delete it.
                LabeledContent("Archived history",
                               value: archiveBytes > 0
                                   ? ByteCountFormatter.string(fromByteCount: Int64(archiveBytes), countStyle: .file)
                                   : "None")
            }
        }
    }

    private func loadHistorySettings() {
        guard let root = session.projectRootPath else { return }
        if let s = try? env.engine.historyGetSettings(projectRootPath: root) {
            historyCapacity = s.capacityEvents
            staleBranchDays = s.staleBranchDays
            archiveBytes = s.archiveBytes
            historyLoaded = true
        }
    }

    private func saveHistorySettings() {
        guard historyLoaded, let root = session.projectRootPath else { return }
        let capacity = max(0, historyCapacity)
        // Preserve idleRolloverHours; capacity and stale threshold are user-editable here.
        let current = try? env.engine.historyGetSettings(projectRootPath: root)
        _ = try? env.engine.historySetSettings(
            projectRootPath: root,
            capacityEvents: capacity,
            staleBranchDays: max(0, staleBranchDays),
            idleRolloverHours: current?.idleRolloverHours ?? 8)
    }
}

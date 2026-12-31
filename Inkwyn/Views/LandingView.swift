import SwiftUI
import UniformTypeIdentifiers

struct LandingView: View {

    @Environment(AppEnvironment.self) private var env
    @State private var showNewProjectSheet = false
    @State private var showErrorAlert = false
    #if !os(macOS)
    @State private var showOpenImporter = false
    // The .inkwyn package UTI (declared in Info.plist), with a folder/package fallback.
    private var scriviProjectType: UTType {
        UTType("com.caposoft.scrivi.project") ?? .package
    }
    #endif

    #if os(macOS)
    @Environment(\.openSettings) private var openSettings
    #else
    /// SP-246 Q4: the importer admits the pick only when Add a Work ▸ Inkwyn Project… raised it — not File ▸ Open.
    @State private var importerAdmits = false
    #endif

    /// EP-061 S2 (SP-246): the Keep is the launch panel; the commands it asks for are hosted here, with their sheets and pickers.
    private var actions: DestinationActions {
        DestinationActions(
            beginStory: { showNewProjectSheet = true },
            addWork: {
                #if os(macOS)
                env.presentOpenProjectPanel(admit: true)
                #else
                importerAdmits = true
                showOpenImporter = true
                #endif
            },
            addManuscript: { env.presentImportManuscript(nil) },          // a new project: admitted (Q10)
            addScrivener: { env.presentImportManuscript(nil, scrivener: true) },
            addArchive: { env.presentImportArchive() },
            openSettings: {
                #if os(macOS)
                openSettings()
                #else
                env.showAppSettings = true
                #endif
            })
    }

    var body: some View {
        DestinationShell(actions: actions)
            .overlay(alignment: .bottom) { status.padding(.bottom, 84) }
            .overlay(alignment: .bottomLeading) { StoryNotice().padding(16).padding(.bottom, 90) }   // above the words at the foot
            #if os(macOS)
            .frame(minWidth: 640, minHeight: 420)
            #endif
            .sheet(isPresented: $showNewProjectSheet) {
                NewProjectSheet()
                    .environment(env)
            }
            #if !os(macOS)
            // iOS/iPadOS/visionOS: pick the .inkwyn package via the document browser.
            .fileImporter(
                isPresented: $showOpenImporter,
                allowedContentTypes: [scriviProjectType],
                allowsMultipleSelection: false
            ) { result in
                let admit = importerAdmits
                importerAdmits = false
                switch result {
                case .success(let urls):
                    if let url = urls.first {
                        Task { await env.openProjectFromPickedURL(url, admit: admit) }
                    }
                case .failure(let error):
                    env.projectError = ScriviError(code: -1, message: error.localizedDescription)
                }
            }
            .fileDialogDefaultDirectory(showOpenImporter ? ProjectBookmarkStore.startingFolder() : nil)   // [I-0377]
            #endif
            // File ▸ New Project… (menu) sets this; present the sheet and clear the request.
            .onChange(of: env.requestNewProject) { _, requested in
                if requested {
                    showNewProjectSheet = true
                    env.requestNewProject = false
                }
            }
            #if !os(macOS)
            // File ▸ Open Project… (iPad menu) sets this; raise the importer and clear the request.
            .onChange(of: env.requestOpenImporter) { _, requested in
                if requested {
                    importerAdmits = false
                    showOpenImporter = true
                    env.requestOpenImporter = false
                }
            }
            #endif
            .onAppear {
                if env.requestNewProject {
                    showNewProjectSheet = true
                    env.requestNewProject = false
                }
                #if !os(macOS)
                if env.requestOpenImporter {
                    importerAdmits = false
                    showOpenImporter = true
                    env.requestOpenImporter = false
                }
                #endif
            }
    }

    @ViewBuilder private var status: some View {
        VStack(spacing: 12) {
            // T-0523 / AC6 — the load's progress bar.
            //
            // ⚠️ **[I-0199] IS WHY IT IS HERE.** Linux put the equivalent bar inside
            // the editor shell, which was NOT the visible page until the load
            // finished — so it rendered where nobody could see it, at any project
            // size. On Apple the editor WINDOW does not exist during a load (every
            // caller awaits `loadProject` and only then calls `requestOpenWindow`),
            // so this landing window is the surface actually on screen.
            if let progress = env.loadProgress, progress.isVisible {
                VStack(spacing: 8) {
                    Text("Opening \(progress.projectName)…")
                        .font(.callout)
                    // Determinate whenever the scene count is known (AC6). Before the
                    // count arrives it is indeterminate rather than a false 0%.
                    if progress.sceneCount > 0 {
                        ProgressView(value: progress.fraction)
                            .progressViewStyle(.linear)
                        Text("\(progress.scenesLoaded) of \(progress.sceneCount) scenes")
                            .font(.caption)
                            .foregroundStyle(.secondary)
                    } else {
                        ProgressView().progressViewStyle(.linear)
                    }
                }
                .frame(maxWidth: 320)
                .transition(.opacity)
            }

            if let working = env.archiveProgress {   // [SP-206] an import started here
                HStack(spacing: 6) {
                    ProgressView().controlSize(.small)
                    Text(working).font(.callout)
                }
            }

            if let err = env.projectError {
                Text(err.message)
                    .foregroundStyle(.red)
                    .font(.callout)
                    .multilineTextAlignment(.center)
                    .padding(.horizontal)
            }
        }
        .padding(.horizontal, 24)
    }

}

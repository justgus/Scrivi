import SwiftUI
import UniformTypeIdentifiers

struct NewProjectSheet: View {

    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss

    @State private var title: String = ""
    @State private var slug: String = ""
    // SP-210 Q3: the project's first author — the default pen name, editable.
    @State private var author: String = ""
    // SP-247 Q5 (SP-245 Q5): the writer's intended form; a Novel unless chosen.
    @State private var form: LiteraryForm = .novel
    // macOS: full <name>.inkwyn path from NSSavePanel. iOS: nil here; the picked parent
    // directory is held in `chosenDirectory` and the project folder is composed at create.
    @State private var chosenPath: String? = nil
    @State private var slugError: String? = nil
    #if !os(macOS)
    @State private var chosenDirectory: URL? = nil
    @State private var showDirImporter = false
    #endif

    // A location is chosen when macOS has a save path, or iOS has a parent directory.
    private var hasLocation: Bool {
        #if os(macOS)
        chosenPath != nil
        #else
        chosenDirectory != nil
        #endif
    }

    var body: some View {
        VStack(alignment: .leading, spacing: 20) {
            Text("New Project")
                .font(.title2)
                .fontWeight(.semibold)

            LabeledContent("Title") {
                TextField("My Novel", text: $title)
                    .onChange(of: title) { _, newValue in
                        slug = newValue
                            .lowercased()
                            .replacingOccurrences(of: " ", with: "-")
                            .filter { $0.isLetter || $0.isNumber || $0 == "-" }
                    }
            }

            LabeledContent("Slug") {
                TextField("my-novel", text: $slug)
                if let err = slugError {
                    Text(err).foregroundStyle(.red).font(.caption)
                }
            }

            LabeledContent("Author") {
                HStack {
                    TextField("Your pen name", text: $author)
                    if !env.penNames.penNames.isEmpty {
                        Menu {
                            ForEach(env.penNames.penNames, id: \.self) { name in Button(name) { author = name } }
                        } label: { Image(systemName: "person.crop.circle") }
                        .menuStyle(.button)
                        .buttonStyle(.borderless)
                        .fixedSize()
                        .help("Choose a pen name")
                    }
                }
            }

            LabeledContent("Form") {
                Picker("Form", selection: $form) {
                    ForEach(LiteraryForm.allCases) { Text($0.name).tag($0) }
                }
                .labelsHidden()
                .fixedSize()
            }

            LabeledContent("Location") {
                HStack {
                    Text(locationLabel)
                        .foregroundStyle(hasLocation ? .primary : .secondary)
                        .lineLimit(1)
                        .truncationMode(.middle)
                    Spacer()
                    Button("Choose…") {
                        #if os(macOS)
                        choosePath()
                        #else
                        showDirImporter = true
                        #endif
                    }
                }
            }

            if let err = env.projectError {
                Text(err.message)
                    .foregroundStyle(.red)
                    .font(.callout)
            }

            HStack {
                Spacer()
                Button("Cancel", role: .cancel) { dismiss() }
                Button("Create") { createProject() }
                    .keyboardShortcut(.defaultAction)
                    .disabled(title.isEmpty || !hasLocation || trimmedAuthor.isEmpty)
            }
        }
        .padding(24)
        #if os(macOS)
        .frame(minWidth: 420)   // SP-227: Mac-only; wider than an iPhone
        #endif
        .onAppear { if author.isEmpty { author = env.penNames.default } }
        #if !os(macOS)
        // iOS/iPadOS/visionOS: pick the parent folder; the project is created as
        // <folder>/<slug>.inkwyn at Create time.
        .fileImporter(
            isPresented: $showDirImporter,
            allowedContentTypes: [.folder],
            allowsMultipleSelection: false
        ) { result in
            if case .success(let urls) = result, let dir = urls.first {
                chosenDirectory = dir
            } else if case .failure(let error) = result {
                env.projectError = ScriviError(code: -1, message: error.localizedDescription)
            }
        }
        #endif
    }

    private var trimmedAuthor: String { author.trimmingCharacters(in: .whitespacesAndNewlines) }

    private var locationLabel: String {
        #if os(macOS)
        chosenPath.map { URL(fileURLWithPath: $0).lastPathComponent } ?? "Not chosen"
        #else
        chosenDirectory.map { "\($0.lastPathComponent)/\(slug.isEmpty ? "my-project" : slug).inkwyn" } ?? "Not chosen"
        #endif
    }

    #if os(macOS)
    private func choosePath() {
        let panel = NSSavePanel()
        panel.title = "Choose Project Location"
        panel.nameFieldLabel = "Project folder:"
        panel.nameFieldStringValue = slug.isEmpty ? "my-project" : slug
        panel.canCreateDirectories = true
        panel.prompt = "Choose"
        // Make the panel a .inkwyn *package* save (I-0092): with the package UTID set, the panel
        // appends/enforces the `.inkwyn` extension instead of taking the name field verbatim —
        // otherwise the project folder was created with no suffix. Matches the Open panel's type.
        let scriviType = UTType("com.caposoft.scrivi.project") ?? .package
        panel.allowedContentTypes = [scriviType]

        guard let url = panel.runForInkwynProject() else { return }
        chosenPath = url.path(percentEncoded: false)
        if slug.isEmpty {
            slug = url.deletingPathExtension().lastPathComponent
        }
    }
    #endif

    private func createProject() {
        slugError = nil
        let trimmedSlug = slug.trimmingCharacters(in: .whitespaces)
        guard !trimmedSlug.isEmpty else {
            slugError = "Slug cannot be empty."
            return
        }

        #if os(macOS)
        // macOS: NSSavePanel already produced the full <name>.inkwyn path.
        guard let path = chosenPath else { return }
        Task {
            await env.createProject(at: path, title: title, slug: trimmedSlug, author: trimmedAuthor, form: form)
            if env.projectError == nil { dismiss() }
        }
        #else
        // iOS: compose <picked directory>/<slug>.inkwyn (handles security scope).
        guard let dir = chosenDirectory else { return }
        Task {
            await env.createProjectInPickedDirectory(dir, title: title, slug: trimmedSlug, author: trimmedAuthor, form: form)
            if env.projectError == nil { dismiss() }
        }
        #endif
    }
}

#if os(macOS)
extension NSSavePanel {
    /// [I-0366]: runs the panel until it returns a `.inkwyn` URL, or nil on Cancel. The sandbox grants only the URL the
    /// panel returned, so a wrong extension is never rewritten (that path was never granted: "operation not permitted");
    /// the writer is told, and the panel opens again with the name they typed.
    func runForInkwynProject() -> URL? {
        while runModal() == .OK, let url {
            if url.pathExtension == "inkwyn" { return url }
            let alert = NSAlert()
            alert.messageText = "An Inkwyn project's name must end in .inkwyn."
            alert.informativeText = "“\(url.lastPathComponent)” does not. Choose the location again."
            alert.runModal()
            nameFieldStringValue = url.deletingPathExtension().lastPathComponent + ".inkwyn"
        }
        return nil
    }
}
#endif

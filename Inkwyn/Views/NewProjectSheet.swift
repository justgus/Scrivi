import SwiftUI
import UniformTypeIdentifiers

struct NewProjectSheet: View {

    @Environment(AppEnvironment.self) private var env
    @Environment(\.dismiss) private var dismiss

    /// SP-302 Q7: the new work comes from this Mosaic's order. `began`: its projectID and title, once it is in the Keep.
    var begin: MosaicModel? = nil
    var began: (String, String) -> Void = { _, _ in }
    @State private var preview: MosaicBegun?
    @State private var skipped: [MosaicBegun.Skipped] = []
    @State private var working = false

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
        if skipped.isEmpty { fields(titled: begin == nil ? "New Project" : "Begin a Story") } else { notCarried }
    }

    /// SP-302 Q5: the story has begun; what could not come with it is said.
    private var notCarried: some View {
        VStack(alignment: .leading, spacing: 16) {
            Text("“\(title)” Has Begun").font(.title2).fontWeight(.semibold)
            Text("Every word is in it. These could not be linked:")
            ScrollView {
                VStack(alignment: .leading, spacing: 6) {
                    ForEach(skipped, id: \.self) { s in
                        switch s.why {
                        case .work: Text("\(s.name): the work is not available, so its characters and places could not be read.")
                        case .world: Text("\(s.name): its World is not available.")
                        case .link: Text("\(s.name): the link could not be made.")
                        }
                    }
                }
                .frame(maxWidth: .infinity, alignment: .leading)
            }
            .frame(maxHeight: 260)
            HStack { Spacer(); Button("Done") { dismiss() }.keyboardShortcut(.defaultAction) }
        }
        .padding(24)
        .frame(minWidth: 320, idealWidth: 420)
    }

    /// Q2, Q4, Q7: what goes in, and what does not.
    @ViewBuilder private func contents(_ p: MosaicBegun, newer: Int) -> some View {
        VStack(alignment: .leading, spacing: 4) {
            Text("^[\(p.sceneCount) scene](inflect: true) in ^[\(p.chapterCount) chapter](inflect: true), ^[\(p.words) word](inflect: true)")
            Group {
                if p.planned > 0 { Text("^[\(p.planned) scene](inflect: true) planned from your notes, not yet written") }
                if p.works > 0 { Text("Including all of ^[\(p.works) work](inflect: true)") }
                ForEach(p.unread ?? [], id: \.self) { Text("“\($0)” cannot be read now. To begin, make it available or take it out of the order.") }   // SP-312 Q3
                if p.leftOut.notes > 0 { Text("Not included: ^[\(p.leftOut.notes) note](inflect: true) not in the order or connected to it") }
                if newer > 0 { Text("Newer revision not adopted: ^[\(newer) passage](inflect: true). The words the Mosaic shows go in.") }
            }
            .font(.callout).foregroundStyle(.secondary)
        }
        .fixedSize(horizontal: false, vertical: true)
    }

    private func fields(titled heading: String) -> some View {
        VStack(alignment: .leading, spacing: 20) {
            Text(heading)
                .font(.title2)
                .fontWeight(.semibold)

            if let begin, let preview { contents(preview, newer: begin.newerInOrder) }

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
                if working { ProgressView().controlSize(.small) }
                Button(begin == nil ? "Create" : "Begin") { createProject() }
                    .keyboardShortcut(.defaultAction)
                    .disabled(title.isEmpty || !hasLocation || trimmedAuthor.isEmpty || (begin != nil && (preview == nil || preview?.unread != nil)))
            }
        }
        .padding(24)
        #if os(macOS)
        .frame(minWidth: 420)   // SP-227: Mac-only; wider than an iPhone
        #endif
        .disabled(working)
        .interactiveDismissDisabled(working)
        .onAppear {
            if author.isEmpty { author = env.penNames.default }
            if let begin, title.isEmpty { env.projectError = nil; title = begin.mosaic?.name ?? "" }
        }
        .task {
            guard let begin else { return }
            do { preview = try await begin.previewBegin() } catch {
                env.projectError = error as? ScriviError ?? ScriviError(code: -1, message: error.localizedDescription)
            }
        }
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

    private func beginStory(from mosaics: MosaicModel, at path: String, slug: String, scope: URL? = nil) {
        working = true
        Task {
            let made = await env.beginStory(from: mosaics, at: path, title: title, slug: slug, author: trimmedAuthor, form: form, scope: scope)
            working = false
            guard let made, let id = made.projectID else { return }
            began(id, title)
            skipped = made.skipped ?? []
            if skipped.isEmpty { dismiss() }
        }
    }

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
        if let begin { return beginStory(from: begin, at: path, slug: trimmedSlug) }
        Task {
            await env.createProject(at: path, title: title, slug: trimmedSlug, author: trimmedAuthor, form: form)
            if env.projectError == nil { dismiss() }
        }
        #else
        // iOS: compose <picked directory>/<slug>.inkwyn (handles security scope).
        guard let dir = chosenDirectory else { return }
        if let begin {
            let path = dir.appendingPathComponent("\(trimmedSlug).inkwyn", isDirectory: true).path(percentEncoded: false)
            return beginStory(from: begin, at: path, slug: trimmedSlug, scope: dir)
        }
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

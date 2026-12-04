import SwiftUI
import Synchronization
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
    #if os(iOS)
    @Environment(\.horizontalSizeClass) private var sizeClass
    #endif

    var body: some View {
        let hall = env.hall
        let tabs = HallModel.tabs(editions: hall.editions, penNames: env.penNames)
        let tab = tabs.first { $0.id == hall.tabID } ?? tabs.first
        VStack(spacing: 16) {
            if let tab {
                picker(tabs, shown: tab).padding(.top, 72).padding(.horizontal, 24)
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
        .background(.background)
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
        .task { await hall.load() }   // each time the Hall is shown (Q4: it refreshes when shown)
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
        let selection = Binding(get: { shown.id }, set: { hall.tabID = $0; hall.selectedID = nil })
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
        return ScrollView {
            LazyVGrid(columns: [GridItem(.adaptive(minimum: 150, maximum: 220), spacing: 28)], spacing: 28) {
                ForEach(tab.editions) { e in
                    VStack(spacing: 6) {
                        EditionCover(edition: e)
                            .overlay(RoundedRectangle(cornerRadius: 4)
                                .stroke(Color.accentColor, lineWidth: hall.selectedID == e.editionID ? 3 : 0))
                        Text(e.displayName.isEmpty ? "Untitled" : e.displayName).font(.headline).lineLimit(2)
                            .multilineTextAlignment(.center)
                        Text([HallModel.editionLabel(e), HallModel.toldDate(e)].compactMap { $0 }.joined(separator: " · "))
                            .font(.caption).foregroundStyle(.secondary)   // T-0776
                    }
                    .contentShape(Rectangle())
                    .onTapGesture(count: 2) { HallActions.read(e, env) }   // Q5: double-click (tap on iPad and iPhone)
                    .onTapGesture { hall.selectedID = e.editionID }
                    .contextMenu { HallActions.menu(e, env) }   // a long press on iPad and iPhone (Q9)
                    .accessibilityElement(children: .ignore)
                    .accessibilityLabel(HallModel.spokenLabel(e))
                    .accessibilityAddTraits(.isButton)
                    .accessibilityAction { HallActions.read(e, env) }
                    .accessibilityAction(named: "Read this Work") { HallActions.read(e, env) }
                    .accessibilityAction(named: "Return to Production") { HallActions.returnToProduction(e, env) }
                    .accessibilityAction(named: "Make a Working Copy") { Task { await env.makeWorkingCopy(e) } }
                    .accessibilityAction(named: "Edition History") { hall.historyOf = e }
                    .accessibilityAction(named: "Literary Information") { hall.informing = e }
                }
            }
            .padding(24)
            .padding(.bottom, 64)   // clear of Tell a Story
        }
        // A click or tap off every cover deselects (live pass step 10); a cover's own tap wins over this one.
        .contentShape(Rectangle())
        .onTapGesture { hall.selectedID = nil }
        #if os(macOS)
        .onExitCommand { hall.selectedID = nil }
        #endif
        .transaction { if reduceMotion { $0.animation = nil } }   // Q10
    }
}

/// The Hall's commands — the cover's context menu and the destination menu share them (Q10).
@MainActor enum HallActions {
    @ViewBuilder static func menu(_ e: Edition, _ env: AppEnvironment) -> some View {
        Button("Read this Work") { read(e, env) }
        if HallModel.canReturn(to: e) {   // Q7: only when this device can find the project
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

    var body: some View {
        // The 2:3 frame is fixed first and the art laid over it: a scaledToFill image inside the sized view grew the view to the
        // image's own proportions, so the clip clipped nothing (live pass step 5).
        Color.clear.aspectRatio(2.0 / 3.0, contentMode: .fit).overlay {
            if let path = edition.artworkPath, let image = Self.image(path) {
                image.resizable().scaledToFill()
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
        .shadow(radius: 2, y: 1)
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
        let projectExists = editions.first.map(HallModel.canReturn(to:)) ?? false   // one work, one project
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
                            TellSheet(work: w, done: done)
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

/// Q4: what the Tell will preserve, and which pen names' tabs it joins; Cancel or Tell. Afterwards, a word (no navigation).
struct TellSheet: View {
    @Environment(AppEnvironment.self) private var env
    let work: KeepWork
    let done: () -> Void
    @State private var summary: ProjectSummary?
    @State private var subtitle = ""
    @State private var failure: String?
    @State private var telling = false
    @State private var told: String?

    var body: some View {
        VStack(alignment: .leading, spacing: 14) {
            if let told {
                Text(told).font(.title3)
                HStack { Spacer(); Button("Done", action: done).keyboardShortcut(.defaultAction) }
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
                    Button("Cancel", action: done).keyboardShortcut(.cancelAction)
                    Button("Tell") { tell() }.keyboardShortcut(.defaultAction).disabled(summary == nil || telling)
                }
            }
        }
        .padding(24)
        .frame(minWidth: 400)
        .task { await load() }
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

/// The edition's Markdown, drawn read-only: headings and emphasis through `MarkdownBlocks`, markers and heading prefixes
/// hidden, the body indented as the writer chose.
enum EditionReaderText {
    static func attributed(_ markdown: String, _ t: ManuscriptTypography) -> NSAttributedString {
        let out = NSMutableAttributedString()
        let u = Array(markdown.utf16)
        let color = PlatformColor.manuscriptText
        var previousBody = false
        for (i, r) in MarkdownEmphasis.blocks(of: u).enumerated() {
            var end = NSMaxRange(r)
            if end > r.location, u[end - 1] == 0x0A { end -= 1 }   // a block keeps its last line's newline; the gap is added below
            let b = Array(u[r.location..<end])
            let a = MarkdownBlocks.analyze(String(decoding: b, as: UTF16.self))
            var hidden = Set<Int>()
            for m in a.markers { hidden.formUnion(m.range.location..<NSMaxRange(m.range)) }
            for h in a.headings { hidden.formUnion(h.prefix.location..<NSMaxRange(h.prefix)) }
            if i > 0 {   // end the last paragraph; the blank line between, small when an indent is on (P10)
                out.append(NSAttributedString(string: "\n", attributes: [.font: t.bodyFont, .foregroundColor: color]))
                out.append(NSAttributedString(string: "\n", attributes: [.font: t.bodyFont,
                    .paragraphStyle: t.firstLineIndent > 0 ? t.gapParagraphStyle : t.paragraphStyle()]))
            }
            var lineStart = 0
            while lineStart < b.count {
                var lineEnd = lineStart
                while lineEnd < b.count, b[lineEnd] != 0x0A { lineEnd += 1 }
                let level = a.headings.first { $0.line.location == lineStart }?.level
                let indent = level == nil && lineStart == 0 && (t.indent == .every || (t.indent == .book && previousBody))
                let style = level.map { t.paragraphStyle(lineFor: t.headingSize(level: $0), heading: true) }
                    ?? t.paragraphStyle(firstLineIndent: indent ? t.firstLineIndent : 0)
                var k = lineStart
                while k < lineEnd {   // runs of one style, skipping what the reader never sees
                    if hidden.contains(k) { k += 1; continue }
                    let s = a.style(at: k)
                    var j = k
                    var run: [UInt16] = []
                    while j < lineEnd, hidden.contains(j) || a.style(at: j) == s {
                        if !hidden.contains(j) { run.append(b[j]) }
                        j += 1
                    }
                    out.append(NSAttributedString(string: String(decoding: run, as: UTF16.self),
                                                  attributes: [.font: t.font(level: level, style: s), .paragraphStyle: style,
                                                               .foregroundColor: color]))
                    k = j
                }
                if lineEnd < b.count {
                    out.append(NSAttributedString(string: "\n", attributes: [.font: t.bodyFont, .paragraphStyle: style]))
                }
                lineStart = lineEnd + 1
            }
            previousBody = a.headings.isEmpty
        }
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

/// Q2: the edition laid out ONCE in a single page-wide container, then cut into pages at line boundaries, so no line is ever
/// cut across two. (One container per page was ~30× slower: 10.6 s against 0.33 s for 3.3 million characters — SP-262 live
/// pass, step 5.) Built off the main thread; read only on it once built.
final class ReaderPages: @unchecked Sendable {
    private let storage: NSTextStorage
    private let layout = NSLayoutManager()
    /// Each page's characters, in order; together, the whole text.
    private(set) var ranges: [NSRange] = []
    private var glyphs: [NSRange] = []
    private var tops: [CGFloat] = []   // each page's top within the one container

    /// Nil when `keepGoing` says stop (a newer size, or the reader closed). `keepGoing` hears the fraction laid out so far.
    init?(text: NSAttributedString, pageSize: CGSize, keepGoing: (Double) -> Bool = { _ in true }) {
        storage = NSTextStorage(attributedString: text)
        storage.addLayoutManager(layout)
        let size = CGSize(width: max(pageSize.width, 120), height: max(pageSize.height, 120))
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
            let g = NSRange(location: st.glyph, length: end - st.glyph)
            glyphs.append(g)
            tops.append(st.top)
            ranges.append(layout.characterRange(forGlyphRange: g, actualGlyphRange: nil))
        }
    }

    var count: Int { ranges.count }

    /// The page holding the character at `location` (the last page for a place past the end).
    func page(containing location: Int) -> Int {
        ranges.firstIndex { location < NSMaxRange($0) } ?? ranges.count - 1
    }

    func string(_ page: Int) -> String { (storage.string as NSString).substring(with: ranges[page]) }

    /// Draws `page` with its top-left at `origin`, in a flipped (text-view) context.
    func draw(_ page: Int, at origin: CGPoint) {
        let at = CGPoint(x: origin.x, y: origin.y - tops[page])
        layout.drawBackground(forGlyphRange: glyphs[page], at: at)
        layout.drawGlyphs(forGlyphRange: glyphs[page], at: at)
    }
}

/// The reader's state, shared by the Mac and iOS hosts: the pages at the current size, the page shown, and the place kept.
/// Pagination runs in the background; the host waits for a resize to finish before asking (user, 2026-12-03).
@MainActor final class ReaderPager {
    let text: NSAttributedString
    let editionID: String
    private let defaults: UserDefaults
    private(set) var pages: ReaderPages?
    private(set) var current = 0
    /// The character the reader arrived at: kept across re-layouts, so repeated resizes never drift.
    private(set) var place: Int
    /// While paginating: the fraction done (0…1); nil otherwise.
    private(set) var progress: Double?
    /// Called on the main thread whenever pages or progress change: the host redraws.
    var changed: () -> Void = {}
    private var size = CGSize.zero
    private var started = Date.distantPast
    private var job: Task<Void, Never>?
    private var stop: Stop?

    private final class Stop: Sendable { let flag = Atomic<Bool>(false) }

    init(text: NSAttributedString, editionID: String, defaults: UserDefaults = .standard) {
        self.text = text
        self.editionID = editionID
        self.defaults = defaults
        place = HallModel.readerPlace(editionID: editionID, defaults: defaults)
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
        current = next
        place = p.ranges[next].location
        HallModel.setReaderPlace(place, editionID: editionID, defaults: defaults)
        return true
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
        p.draw(current, at: CGPoint(x: inset.width, y: inset.height))
        let label = NSAttributedString(string: self.label, attributes: [.font: PlatformFont.systemFont(ofSize: 11),
                                                                         .foregroundColor: PlatformColor.secondaryLabelColorCompat])
        let s = label.size()
        label.draw(at: CGPoint(x: (bounds.width - s.width) / 2, y: bounds.height - inset.height / 2 - s.height))
    }
}

private extension PlatformColor {
    #if os(macOS)
    static var secondaryLabelColorCompat: NSColor { .secondaryLabelColor }
    #else
    static var secondaryLabelColorCompat: UIColor { .secondaryLabel }
    #endif
}

#if os(macOS)
/// Q3 on the Mac: the arrows, Page Up / Down, Space and ⇧Space; a two-finger trackpad swipe (or a mouse wheel).
final class PagedReaderHost: NSView {
    private let pager: ReaderPager
    private var swipe = CGPoint.zero
    private var lastWheelTurn = Date.distantPast
    private let bar = NSProgressIndicator()
    private static let inset = CGSize(width: 48, height: 40)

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
        setAccessibilityValue(pager.pages.map { $0.string(pager.current) })
        if by != nil { NSAccessibility.post(element: self, notification: .valueChanged) }
    }
}

private struct PagedReader: NSViewRepresentable {
    let text: NSAttributedString
    let editionID: String
    func makeNSView(context: Context) -> PagedReaderHost { PagedReaderHost(pager: ReaderPager(text: text, editionID: editionID)) }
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
final class PagedReaderHost: UIView {
    private let pager: ReaderPager
    private let bar = UIProgressView(progressViewStyle: .default)
    private var resize: Task<Void, Never>?
    private static let inset = CGSize(width: 24, height: 32)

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
        let x = t.location(in: self).x
        if x > bounds.width * 2 / 3 { turn(1) } else if x < bounds.width / 3 { turn(-1) }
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
        accessibilityValue = pager.pages.map { $0.string(pager.current) }
    }
}

private struct PagedReader: UIViewRepresentable {
    let text: NSAttributedString
    let editionID: String
    func makeUIView(context: Context) -> PagedReaderHost { PagedReaderHost(pager: ReaderPager(text: text, editionID: editionID)) }
    func updateUIView(_ uiView: PagedReaderHost, context: Context) {}
}
#endif

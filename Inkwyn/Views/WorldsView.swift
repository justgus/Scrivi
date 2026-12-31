import SwiftUI
import UniformTypeIdentifiers

// T-0408 — the Worlds manager (EP-031 SP-099).
// Design: Scrivi_World_Data_Separation_v0_1.md §4.1, §4.4 + Card Framework §7.3.
//
// ⚠️ Added mid-sprint (R4) after live verification: `scrivi_list_worlds` had no UI
// call site anywhere in the app, so a writer could not see which worlds a project
// used, could not create one, and had no way to reach the four world-scoped kinds.
// Doc 2 §7.3 scoped the Worlds menu as the *warning surface* for unavailable
// worlds; nobody scoped how a writer acquires a world in the first place.
//
// What is NOT here, deliberately (SP-102): the pending/warning surface, and
// "Remove All World References" — destructive to pending links, and it must be
// sought out rather than sitting next to routine actions.

struct WorldsView: View {
    let engine: ScriviEngine
    let projectRootPath: String
    /// Re-acquires world access across open projects and refreshes every surface that
    /// reports world state — the warning strip and the inspector cards (I-0123, I-0130).
    /// Injected rather than reached for, because this view is handed its engine
    /// explicitly.
    ///
    /// ⚠️ **Every mutating action here must call this, not just `load()`.** `load()`
    /// refreshes *this sheet's own list* and nothing else, so a relink repaired the
    /// world while the project-wide warning kept insisting it was missing until the
    /// writer changed scenes (I-0130).
    var onWorldsChanged: () -> Void = {}

    @Environment(\.dismiss) private var dismiss

    @State private var worlds: [WorldEntry] = []
    @State private var loadError: String?
    @State private var actionError: String?
    @State private var newWorldName: String = ""
    @State private var isCreating = false
    /// Non-nil while the remove confirmation is up. Holds the world itself rather
    /// than a Bool so the prompt can name it.
    @State private var pendingRemoval: WorldEntry?
    /// EP-058 S2 (SP-210): the world whose authors are being edited.
    @State private var authorsFor: WorldEntry?
    #if !os(macOS)
    /// [SP-225] What the open Files picker is for. Kept apart from `showPicker`, which the importer clears before it reports.
    private enum WorldPick { case createIn(name: String), addExisting, relink(WorldEntry) }
    @State private var pick: WorldPick?
    @State private var showPicker = false
    #endif

    private var sheet: some View {
        VStack(alignment: .leading, spacing: 12) {
            Text("Worlds")
                .font(.title3.weight(.semibold))

            Text("A world holds your characters, locations, items, and everything else "
                 + "you invent, and can be shared between projects. Only sources — your "
                 + "research and references — belong to the project itself.")
                .font(.caption)
                .foregroundStyle(.secondary)
                .fixedSize(horizontal: false, vertical: true)

            if let loadError {
                CardErrorView(message: loadError)
            }
            if let actionError {
                CardErrorView(message: actionError)
            }

            Divider()

            // ⛔ [I-0262] — only a SUCCESSFUL read may say "no worlds". After a failed
            // one the list is empty because nothing could be read, and saying "uses no
            // worlds" beside the error told the writer something false.
            if worlds.isEmpty && loadError == nil {
                Text("This project uses no worlds yet.")
                    .font(.callout)
                    .foregroundStyle(.secondary)
                    .frame(maxWidth: .infinity, alignment: .leading)
            } else {
                ScrollView {
                    LazyVStack(alignment: .leading, spacing: 6) {
                        ForEach(worlds) { world in
                            worldRow(world)
                        }
                    }
                }
                .frame(maxHeight: 220)
            }

            Divider()

            // Create — the path that did not exist before T-0408.
            HStack(spacing: 8) {
                TextField("New world name", text: $newWorldName)
                    .textFieldStyle(.roundedBorder)
                    .onSubmit { createWorld() }
                Button("Create…", action: createWorld)
                    .disabled(newWorldName.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty
                              || isCreating)
            }

            // Bind an existing package — a world is shareable, so a project must be
            // able to attach one it did not create.
            // SP-227 Q1: one line where it fits; at iPhone width the two actions stack beside Done.
            ViewThatFits(in: .horizontal) {
                HStack { worldActions; Spacer(); doneButton }
                HStack(alignment: .bottom) { VStack(alignment: .leading, spacing: 8) { worldActions }; Spacer(); doneButton }
            }
        }
        .padding(16)
    }

    @ViewBuilder private var worldActions: some View {
            Button("Add Existing World…", action: bindExistingWorld)

            // ⚠️ I-0123, and the writer's own proposed remedy: *"An option on the
            // world menu to 'refresh' this links would be a minimal intervention
            // here and allow the app to relink easily."*
            //
            // Re-takes the sandbox grant for every bound world and re-reads their
            // status, so a drive plugged in after launch is picked up WITHOUT a
            // relaunch. Foregrounding does this automatically now; this is the
            // explicit control for when it is needed on demand.
            Button("Reconnect Worlds") {
                onWorldsChanged()
                load()
            }
            .help("Re-check worlds that were unavailable — use after reconnecting a drive.")
    }

    private var doneButton: some View {
        Button("Done") { dismiss() }
            .keyboardShortcut(.defaultAction)
    }

    private var sized: some View {
        #if os(macOS)
        sheet.frame(width: 460)
        #else
        // SP-227: the sheet is the screen's width on an iPhone, and taller than the screen in landscape.
        ScrollView { sheet }
        #endif
    }

    var body: some View {
        sized
        .task { load() }
        #if !os(macOS)
        // [SP-225] Create picks a folder (Q1, as New Project does); Add Existing and Relink pick the package.
        .fileImporter(isPresented: $showPicker,
                      allowedContentTypes: { if case .createIn = pick { return [.folder] } else { return [scriviWorldType] } }(),
                      allowsMultipleSelection: false) { result in
            handlePicked(result)
        }
        .fileDialogDefaultDirectory(showPicker ? ProjectBookmarkStore.startingFolder() : nil)   // [I-0377]
        #endif
        // §4.4: naming the consequence concretely is the whole job here. A generic
        // "Are you sure?" leaves the writer to guess whether the package dies too.
        .sheet(item: $authorsFor) { world in
            WorldAuthorsSheet(worldName: world.displayName, worldPath: world.packagePath, projectRootPath: projectRootPath)
        }
        .confirmationDialog("Remove this world from the project?",
                            isPresented: Binding(get: { pendingRemoval != nil },
                                                 set: { if !$0 { pendingRemoval = nil } }),
                            presenting: pendingRemoval) { world in
            Button("Remove Reference", role: .destructive) { removeWorld(world) }
            Button("Cancel", role: .cancel) { pendingRemoval = nil }
        } message: { world in
            Text(removalWarning(for: world))
        }
    }

    /// Built as a plain String rather than inline in the `Text`: concatenated
    /// interpolation inside a `confirmationDialog` closure is what pushed this
    /// view past the type-checker's time budget.
    private func removalWarning(for world: WorldEntry) -> String {
        let name = world.displayName
        var text = "“\(name)” will no longer be part of this project, and anything "
        text += "in this project that refers to it will stop resolving. "
        text += "The world package itself is not deleted — it stays on disk and can "
        text += "be added back."
        return text
    }

    /// SP-227 Q1: one line where it fits; at iPhone width the controls go under the name. The name's ideal width is fixed, so a
    /// long path (which truncates) never decides the layout.
    private func worldRow(_ world: WorldEntry) -> some View {
        ViewThatFits(in: .horizontal) {
            HStack(spacing: 8) {
                worldName(world)
                    .frame(minWidth: 0, idealWidth: 160, maxWidth: .infinity, alignment: .leading)
                worldControls(world)
            }
            VStack(alignment: .leading, spacing: 4) {
                worldName(world)
                HStack(spacing: 8) { Spacer(); worldControls(world) }
            }
        }
        .padding(.vertical, 2)
    }

    private func worldName(_ world: WorldEntry) -> some View {
        let isAvailable: Bool = world.worldStatus == .available
        let symbol: String = isAvailable ? "globe" : "inkwyn.warnings"
        let tint: Color = isAvailable ? Color.secondary : Color.orange

        return HStack(spacing: 8) {
            Image(glyph: symbol)
                .foregroundStyle(tint)

            VStack(alignment: .leading, spacing: 1) {
                Text(world.displayName)
                    .font(.callout)
                Text(world.packagePath)
                    .font(.caption2)
                    .foregroundStyle(.secondary)
                    .lineLimit(1)
                    .truncationMode(.middle)
            }
        }
    }

    @ViewBuilder
    private func worldControls(_ world: WorldEntry) -> some View {
        if world.worldStatus != .available {
            // Says what is actually wrong, and never guesses: a wrong "missing"
            // would invite restoring from backup when the volume was merely
            // disconnected (Doc 2 §7.2.1).
            Text(world.worldStatus.writerDescription)
                .font(.caption2)
                .foregroundStyle(.orange)

            // Only offered when there is something to fix. Relinking a world
            // that resolves fine is not a repair, it is a way to bind the
            // wrong package.
            Button("Locate…") { relinkWorld(world) }
                .font(.caption2)
                .buttonStyle(.borderless)
        } else {
            Button("Authors…") { authorsFor = world }
                .font(.caption2)
                .buttonStyle(.borderless)
                .help("Who wrote this world")
        }

        // ⚠️ Removes THIS PROJECT'S REFERENCE ONLY — the package on disk is
        // never touched (scrivi.h:264). The confirmation says so explicitly,
        // because "Remove" next to a world a writer just built reads as
        // "delete my world" unless the copy rules it out.
        Button(role: .destructive) {
            pendingRemoval = world
        } label: {
            // ✅ Red (user request, 2026-09-30) — ⚠️ `role: .destructive` alone does
            // NOT tint a BORDERLESS image button on macOS, so it rendered grey.
            Image("inkwyn.remove.delete")
                .foregroundStyle(.red)
        }
        .buttonStyle(.borderless)
        .help("Remove this world from the project")
    }

    // MARK: — Actions

    private func load() {
        do {
            worlds = try engine.listWorlds(projectRootPath: projectRootPath).worlds
            loadError = nil
        } catch {
            worlds = []
            // ⚠️ [I-0260] — the ruled wording when the project's drive is gone.
            loadError = ProjectAvailability.writerMessage(for: error,
                                                          projectRootPath: projectRootPath)
        }
    }

    /// The `.inkwynworld` package UTI (declared in Info.plist), with a package
    /// fallback if Launch Services has not registered it yet.
    ///
    /// ⚠️ WHY THE PANELS NEED THIS. A `.inkwynworld` is a DIRECTORY. Without a
    /// content-type filter an `NSOpenPanel` with `canChooseDirectories = true`
    /// lets the writer DESCEND INTO the package — `index.json`, the kind
    /// subdirectories, `world.json` — instead of choosing it.
    ///
    /// ⚠️ That is [I-0185] on the world side: *"the writer must perceive the
    /// folder structure as if it were a single file… in the app it must appear
    /// as if it were an atomic thing."* The project's panels were fixed; the
    /// world's were not, because a world is picked from a different sheet.
    private var scriviWorldType: UTType {
        UTType("com.caposoft.scrivi.world") ?? .package
    }

    private func createWorld() {
        let name = newWorldName.trimmingCharacters(in: .whitespacesAndNewlines)
        guard !name.isEmpty else { return }

        // `NSSavePanel` is AppKit; iOS picks a folder in Files and the world is created inside it ([SP-225] Q1).
        #if os(macOS)
        // The writer chooses where the package lives — a world is a real, movable,
        // shareable package on disk, not hidden project-internal state (Doc 3 §4.1).
        let panel = NSSavePanel()
        panel.title = "Create World"
        panel.nameFieldStringValue = "\(name).inkwynworld"
        // ⚠️ Declaring the type keeps the `.inkwynworld` extension attached even
        // if the writer edits the name field, so a world cannot be born as a
        // plain directory the app will not recognise later.
        panel.allowedContentTypes = [scriviWorldType]
        panel.canCreateDirectories = true
        guard panel.runModal() == .OK, let url = panel.url else { return }
        createWorld(at: url, name: name)
        #else
        pick = .createIn(name: name)
        showPicker = true
        #endif
    }

    private func createWorld(at url: URL, name: String) {
        isCreating = true
        defer { isCreating = false }
        do {
            let created = try engine.createWorld(
                projectRootPath: projectRootPath,
                packagePath: url.path(percentEncoded: false),
                displayName: name,
                epochLabel: ""
            )
            // ⚠️ Persist the sandbox grant the panel just gave us. Without this the
            // world is readable only until the app quits, after which ScriviCore
            // cannot open the package at all (SP-104).
            WorldBookmarkStore.record(worldID: created.worldID, url: url)
            newWorldName = ""
            actionError = nil
            // ⚠️ I-0130: refresh the WHOLE app, not just this sheet. `load()` only
            // re-reads the list in this panel; the warning strip and the inspector
            // cards live elsewhere and would keep reporting the old state.
            onWorldsChanged()
            load()
        } catch {
            actionError = error.localizedDescription
        }
    }

    /// Drops this project's reference. The package on disk is untouched, which is
    /// what makes this recoverable via "Add Existing World…".
    private func removeWorld(_ world: WorldEntry) {
        pendingRemoval = nil
        do {
            _ = try engine.removeWorldReference(
                projectRootPath: projectRootPath,
                worldID: world.worldID
            )
            // Drop the sandbox grant with the reference — keeping it would leave
            // this app holding access to a package nothing here binds any more.
            WorldBookmarkStore.forget(worldID: world.worldID)
            actionError = nil
            // ⚠️ I-0130: refresh the WHOLE app, not just this sheet. `load()` only
            // re-reads the list in this panel; the warning strip and the inspector
            // cards live elsewhere and would keep reporting the old state.
            onWorldsChanged()
            load()
        } catch {
            actionError = error.localizedDescription
        }
    }

    /// Re-points a world that moved. ScriviCore verifies the `worldID` before
    /// accepting the package, so picking the wrong one is refused rather than
    /// silently substituted (AC8) — the error surfaces in place.
    private func relinkWorld(_ world: WorldEntry) {
        #if os(macOS)
        let panel = NSOpenPanel()
        panel.title = "Locate “\(world.displayName)”"
        // ⚠️ The package must be pickable AS AN ATOM, not traversed into.
        // `allowedContentTypes` is what stops the panel descending; leaving
        // `canChooseDirectories` true alone made every `.inkwynworld` a folder
        // the writer could open and get lost inside (I-0185's class).
        //
        // ⚠️ I-0217: `canChooseFiles` MUST be `true`. A `.inkwynworld` conforms to
        // `com.apple.package`, so AppKit presents it as a FILE — with
        // `canChooseFiles = false` every package greyed out and only a
        // double-click could force selection. `treatsFilePackagesAsDirectories
        // = false` is what actually keeps it an atom, and it is the pattern the
        // working Open Project panel already uses (AppEnvironment.swift).
        panel.allowedContentTypes = [scriviWorldType]
        panel.canChooseFiles = true
        panel.canChooseDirectories = true
        panel.treatsFilePackagesAsDirectories = false
        panel.allowsMultipleSelection = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        relinkWorld(world, to: url)
        #else
        pick = .relink(world)
        showPicker = true
        #endif
    }

    private func relinkWorld(_ world: WorldEntry, to url: URL) {
        do {
            _ = try engine.relinkWorld(
                projectRootPath: projectRootPath,
                worldID: world.worldID,
                newPackagePath: url.path(percentEncoded: false)
            )
            // The relinked package is a freshly-picked path, so it carries a NEW
            // grant — record it or the repair would last only this session. The old
            // held scope goes first, or `activate` keeps reporting the old path as held.
            WorldBookmarkStore.forget(worldID: world.worldID)
            WorldBookmarkStore.record(worldID: world.worldID, url: url)
            actionError = nil
            // ⚠️ I-0130: refresh the WHOLE app, not just this sheet. `load()` only
            // re-reads the list in this panel; the warning strip and the inspector
            // cards live elsewhere and would keep reporting the old state.
            onWorldsChanged()
            load()
        } catch {
            actionError = error.localizedDescription
        }
    }

    private func bindExistingWorld() {
        #if os(macOS)
        let panel = NSOpenPanel()
        panel.title = "Add Existing World"
        // ⚠️ Same as relink: choose the package, never wander inside it —
        // including I-0217's `canChooseFiles = true` (a package IS a file to
        // AppKit; see the fuller note in `relinkWorld`).
        panel.allowedContentTypes = [scriviWorldType]
        panel.canChooseFiles = true
        panel.canChooseDirectories = true
        panel.treatsFilePackagesAsDirectories = false
        panel.allowsMultipleSelection = false
        guard panel.runModal() == .OK, let url = panel.url else { return }
        bindExistingWorld(at: url)
        #else
        pick = .addExisting
        showPicker = true
        #endif
    }

    private func bindExistingWorld(at url: URL) {
        do {
            // ScriviCore verifies the package's worldID; a same-named package with a
            // different identity is refused rather than substituted (AC8).
            let bound = try engine.addWorld(
                projectRootPath: projectRootPath,
                packagePath: url.path(percentEncoded: false)
            )
            // Recorded only AFTER ScriviCore accepts the package, so a refused bind
            // never leaves a grant behind for a world this project does not use.
            WorldBookmarkStore.record(worldID: bound.worldID, url: url)
            actionError = nil
            // ⚠️ I-0130: refresh the WHOLE app, not just this sheet. `load()` only
            // re-reads the list in this panel; the warning strip and the inspector
            // cards live elsewhere and would keep reporting the old state.
            onWorldsChanged()
            load()
        } catch {
            actionError = error.localizedDescription
        }
    }

    #if !os(macOS)
    /// [SP-225] The picked URL is readable only inside its scope. Each action records the world's bookmark, and
    /// `onWorldsChanged` activates it, before the picker's own scope is released here.
    private func handlePicked(_ result: Result<[URL], Error>) {
        guard let action = pick else { return }
        pick = nil
        switch result {
        case .failure(let error):
            actionError = error.localizedDescription
        case .success(let urls):
            guard let picked = urls.first else { return }
            let scoped = picked.startAccessingSecurityScopedResource()
            defer { if scoped { picked.stopAccessingSecurityScopedResource() } }
            switch action {
            case .createIn(let name):
                createWorld(at: picked.appendingPathComponent("\(name).inkwynworld", isDirectory: true), name: name)
            case .addExisting:
                bindExistingWorld(at: picked)
            case .relink(let world):
                relinkWorld(world, to: picked)
            }
        }
    }
    #endif
}

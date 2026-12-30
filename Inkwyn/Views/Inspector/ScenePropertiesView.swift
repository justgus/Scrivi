import SwiftUI

// T-0367 — the Properties tab.
// Design: Scrivi_Scene_Inspector_Card_Framework_v0_1.md §4.8, §4.8.1, AC14–AC15.
//
// NOT a card stack (AC14): a fixed view of facts about the scene.
//
// This is the one legitimate exception to §2's manual-surfacing principle — §2 governs
// what the app proposes about *worlds and objects*, not whether a file may show its own
// metadata.
//
// FIELD-DRIVEN by construction (§4.8.1, AC15): every row is a `SceneProperty` that
// declares its own editability, so adding an editable property later is a field-level
// change rather than a rewrite. Read-only content today — but deliberately not a
// read-only architecture.

/// Why a property cannot be edited. The two cases diverge as soon as the first editable
/// property lands, so they are distinguished from the start rather than collapsed into
/// one "read-only" flag.
enum PropertyEditability: Equatable {
    /// Derived from other data — editing it would be meaningless (metrics, timestamps).
    case derived
    /// Editable in principle; this build has no editor for it yet.
    case noEditorYet
    /// Editable now, writing through the supplied action.
    case editable
}

struct SceneProperty: Identifiable {
    let id: String
    let label: String
    let value: String
    let editability: PropertyEditability
    /// Set only when `editability == .editable`. Unused today; present so the row
    /// renderer already has the hook.
    var commit: ((String) -> Void)? = nil

    var isEditable: Bool { editability == .editable }
}

struct ScenePropertiesView: View {

    let sceneID: String?
    let projectRootPath: String?
    let engine: ScriviEngine
    /// SP-197: the Inspector's one read for the scene; nil in a host that has none (this view then reads for itself).
    var reader: SceneInspectorReader? = nil

    @State private var notes: SceneNotesResult?
    @State private var loadFailed = false
    /// T-0647: the scene's own links (nil: not read).
    @State private var sceneLinks: Int?
    /// T-0647: the project's and its worlds' figures, read off the main actor.
    @State private var metrics: ProjectMetrics?
    /// [SP-293] T-0663: the file facts the session read at open (absent in a host without a session).
    @Environment(ProjectSession.self) private var session: ProjectSession?

    var body: some View {
        Group {
            if sceneID == nil {
                message("No scene selected.")
            } else if loadFailed {
                message("Couldn't read this scene's properties.")
            } else if let notes {
                ScrollView {
                    VStack(alignment: .leading, spacing: 0) {
                        section("Scene", properties(for: notes).filter { $0.id.hasPrefix("scene.") })
                        if let origin = notes.origin { SceneOriginRow(origin: origin) }   // SP-302 Q6
                        section("Authorship", properties(for: notes).filter { $0.id.hasPrefix("author.") })
                        section("Metrics", properties(for: notes).filter { $0.id.hasPrefix("metric.") })
                        if let metrics {
                            section("Project", projectProperties(metrics))
                            ForEach(metrics.worlds, id: \.worldID) { world in
                                section(worldTitle(world), worldProperties(world))
                            }
                        }
                    }
                    .padding(12)
                }
            } else {
                ProgressView().controlSize(.small)
            }
        }
        .opacity(waiting ? 0.45 : 1)
        .task(id: "\(sceneID ?? "")#\(reader?.readCount ?? 0)#\(reader?.failure != nil)") {
            load()
            await loadMetrics()
        }
    }

    /// SP-197 Q2: the last scene's properties, dimmed, while this scene's read is out.
    private var waiting: Bool {
        guard let reader, let sceneID else { return false }
        return reader.read?.sceneID != sceneID && reader.failure?.sceneID != sceneID
    }

    // MARK: — Fields

    private func properties(for n: SceneNotesResult) -> [SceneProperty] {
        [
            SceneProperty(id: "scene.title", label: "Title",
                          value: n.title.isEmpty ? "Untitled" : n.title,
                          // The title IS editable — via the Scene Navigator's rename,
                          // which owns the file-rename side effects. Not duplicated here.
                          editability: .noEditorYet),
            SceneProperty(id: "scene.id", label: "Scene ID",
                          value: n.sceneID, editability: .derived),

            SceneProperty(id: "author.createdBy", label: "Author",
                          value: n.createdByDisplayName.isEmpty ? "—" : n.createdByDisplayName,
                          editability: .derived),
            SceneProperty(id: "author.createdAt", label: "Created",
                          value: format(n.createdAt), editability: .derived),
            SceneProperty(id: "author.modifiedBy", label: "Last edited by",
                          value: n.modifiedByDisplayName.isEmpty ? "—" : n.modifiedByDisplayName,
                          editability: .derived),
            SceneProperty(id: "author.modifiedAt", label: "Modified",
                          value: format(n.modifiedAt), editability: .derived),

            SceneProperty(id: "metric.words", label: "Words",
                          value: "\(n.wordCount)", editability: .derived),
            SceneProperty(id: "metric.characters", label: "Characters",
                          value: "\(n.characterCount)", editability: .derived),
        ] + (sceneLinks.map { [SceneProperty(id: "metric.links", label: "Links",
                                             value: $0.formatted(), editability: .derived)] } ?? [])
    }

    private func projectProperties(_ m: ProjectMetrics) -> [SceneProperty] {
        var rows = [
            // [SP-293] T-0663: which package is open — a copy and its original look alike.
            SceneProperty(id: "project.folder", label: "Folder", value: session?.fileInfo?.folderName
                          ?? ((projectRootPath ?? "") as NSString).lastPathComponent, editability: .derived),
            SceneProperty(id: "project.location", label: "Location", value: projectRootPath ?? "", editability: .derived),
            SceneProperty(id: "project.scenes", label: "Scenes", value: m.sceneCount.formatted(), editability: .derived),
            SceneProperty(id: "project.chapters", label: "Chapters", value: m.chapterCount.formatted(), editability: .derived),
            SceneProperty(id: "project.links", label: "Links", value: m.links.total.formatted(), editability: .derived),
            SceneProperty(id: "project.worldLinks", label: "World links", value: m.links.world.formatted(), editability: .derived),
        ]
        rows.insert(contentsOf: fileFacts, at: 2)   // the file facts beside the folder and path
        if m.history.open, let steps = m.history.steps, let bytes = m.history.bytes {
            rows.append(SceneProperty(id: "project.history", label: "History",
                                      value: "\(steps.formatted()) steps · \(ByteCountFormatter.string(fromByteCount: Int64(bytes), countStyle: .file))",
                                      editability: .derived))
        }
        return rows
    }

    /// [SP-293] T-0663 Q1–Q3, Q5: Created, Last modified before this session, Size — "Unknown" when the walk gave up.
    private var fileFacts: [SceneProperty] {
        guard let f = session?.fileInfo else {
            return [SceneProperty(id: "project.size", label: "Size", value: "Reading…", editability: .derived)]
        }
        var rows: [SceneProperty] = []
        if let created = f.createdAt {
            rows.append(SceneProperty(id: "project.created", label: "Created", value: format(created), editability: .derived))
        }
        rows.append(SceneProperty(id: "project.modified", label: "Last modified before this session",
                                  value: f.lastModified.map(format) ?? "Unknown", editability: .derived))
        rows.append(SceneProperty(id: "project.size", label: "Size",
                                  value: f.sizeBytes.map { "≈ " + ByteCountFormatter.string(fromByteCount: Int64($0), countStyle: .file) + " on disk" } ?? "Unknown",
                                  editability: .derived))
        return rows
    }

    private func worldTitle(_ w: ProjectMetrics.World) -> String {
        let name = w.displayName.isEmpty ? w.worldID : w.displayName
        return w.fromCache ? "World — \(name) (unavailable; last known)" : "World — \(name)"
    }

    private func worldProperties(_ w: ProjectMetrics.World) -> [SceneProperty] {
        (w.path.map { [SceneProperty(id: "world.\(w.worldID).path", label: "Location", value: $0, editability: .derived)] } ?? [])   // T-0663 Q4
        + [SceneProperty(id: "world.\(w.worldID).total", label: "Objects", value: w.total.formatted(), editability: .derived)]
            + w.kinds.map { SceneProperty(id: "world.\(w.worldID).\($0.kind)", label: $0.kind.capitalized,
                                          value: $0.count.formatted(), editability: .derived) }
    }

    // MARK: — Rendering

    @ViewBuilder
    private func section(_ title: String, _ rows: [SceneProperty]) -> some View {
        if !rows.isEmpty {
            Text(title)
                .font(.caption.weight(.semibold))
                .foregroundStyle(.secondary)
                .padding(.bottom, 4)

            VStack(spacing: 6) {
                ForEach(rows) { PropertyRow(property: $0) }
            }
            .padding(.bottom, 14)
        }
    }

    private func message(_ text: String) -> some View {
        VStack {
            Spacer()
            Text(text).font(.callout).foregroundStyle(.secondary)
            Spacer()
        }
        .frame(maxWidth: .infinity, maxHeight: .infinity)
    }

    // MARK: — Loading

    private func load() {
        guard let sceneID, let projectRootPath else { return }
        if let reader {
            if let read = reader.read, read.sceneID == sceneID {
                switch read.parts.notes {
                case .success(let n): notes = n; loadFailed = false
                case .failure:        loadFailed = true
                }
                sceneLinks = try? read.parts.edges.get().edges.count
            } else if reader.failure?.sceneID == sceneID {
                loadFailed = true
            }
            return   // otherwise the read is out: keep the last
        }
        do {
            notes = try engine.getSceneNotes(projectRootPath: projectRootPath, sceneID: sceneID)
            sceneLinks = try? engine.listEdgesFor(projectRootPath: projectRootPath, endpointID: sceneID).edges.count
            loadFailed = false
        } catch {
            loadFailed = true
        }
    }

    /// T-0647: refreshed whenever the scene's read lands. A failed read keeps the last figures.
    private func loadMetrics() async {
        guard let projectRootPath else { return }
        let engine = engine
        if let m = await Task.detached(priority: .utility, operation: {
            try? engine.getProjectMetrics(projectRootPath: projectRootPath)
        }).value {
            metrics = m
        }
    }

    /// ISO-8601 → a form a writer reads. Falls back to the raw string rather than
    /// showing nothing when the stored value is not parseable.
    private func format(_ iso: String) -> String {
        guard !iso.isEmpty else { return "—" }
        let parser = ISO8601DateFormatter()
        parser.formatOptions = [.withInternetDateTime, .withFractionalSeconds]
        let date = parser.date(from: iso) ?? ISO8601DateFormatter().date(from: iso)
        guard let date else { return iso }
        let out = DateFormatter()
        out.dateStyle = .medium
        out.timeStyle = .short
        return out.string(from: date)
    }
}

/// SP-302 Q6: where the scene's first words came from, and the way back to them. Read-only.
struct SceneOriginRow: View {
    let origin: SceneOrigin
    @Environment(AppEnvironment.self) private var env: AppEnvironment?
    @State private var away = false
    #if !os(macOS)
    @State private var reading: PalimpsestSession?
    #endif

    var body: some View {
        VStack(alignment: .leading, spacing: 6) {
            Text("Begun from").font(.caption.weight(.semibold)).foregroundStyle(.secondary)
            Text(Self.says(origin)).font(.callout).textSelection(.enabled)
            if away {
                Text("Not available: the work is not in the Keep or the Trunk, or cannot be reached.").font(.caption).foregroundStyle(.secondary)
            } else if env != nil {
                Button("See It in the Spyglass") { Task { await look() } }.controlSize(.small)
            }
        }
        .padding(.bottom, 14)
        .onChange(of: origin) { away = false }
        #if os(iOS)
        .fullScreenCover(item: $reading) { PalimpsestView(session: $0) }
        #endif
    }

    /// "From The Road · Chapter 3, 4 Dec 2026"
    static func says(_ o: SceneOrigin) -> String {
        let place = [o.workTitle.isEmpty ? "Untitled" : o.workTitle, o.chapterTitle, o.sceneTitle].compactMap { $0 }.joined(separator: " · ")
        let day = o.takenAt.flatMap { try? Date($0, strategy: .iso8601) }?.formatted(date: .abbreviated, time: .omitted)
        return "From " + place + (day.map { ", \($0)" } ?? "")
    }

    private func look() async {
        guard let env else { return }
        if !env.keep.loaded { await env.keep.load() }
        guard let w = await env.keep.holding(origin.projectID, event: origin.eventID, scene: origin.sceneID),
              await Task.detached(operation: { (try? KeepModel.withProjectPath(of: w) { _ in true }) ?? false }).value else { away = true; return }
        let at = PalimpsestTarget(eventID: origin.eventID, sceneID: origin.sceneID, offsetUtf8: origin.offsetUtf8, lengthUtf8: origin.length)
        #if os(macOS)
        Palimpsest.open(w, at: at, env: env)
        #else
        reading = Palimpsest.session(w, at: at, env: env)
        #endif
    }
}

private struct PropertyRow: View {
    let property: SceneProperty

    var body: some View {
        HStack(alignment: .firstTextBaseline, spacing: 8) {
            Text(property.label)
                .font(.caption)
                .foregroundStyle(.secondary)
                .frame(width: 92, alignment: .leading)

            Text(property.value)
                .font(.callout)
                .textSelection(.enabled)
                .frame(maxWidth: .infinity, alignment: .leading)
        }
    }
}

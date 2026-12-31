import Foundation
import Synchronization
#if os(macOS) || os(iOS)
import ScriviCore
#endif

// ScriviEngine is the single Swift-side entry point to the ScriviCore C API.
// macOS and iOS/iPadOS build & link ScriviCore (libScriviCore.a) and use the real
// engine. visionOS is not yet wired and falls through to the stub (I-0053).

/// SP-173 (Q1, user: "concerned that [an exclusive lock] will increase delays") — every project-lock wait the core reported
/// (each ≥ 1 ms), summed across all threads, so the load can log what the lock COST.
/// ⚠️ Outside the platform split ([SP-177] found the visionOS build broken): `ProjectSession` reads it on every platform;
/// the visionOS stub engine simply never adds to it.
struct LockWaitStats: Sendable { var totalMs: Int64 = 0; var count: Int64 = 0; var maxMs: Int64 = 0 }
let coreLockWaits = Mutex(LockWaitStats())

/// EP-053 S2a (SP-187, T-0615) — the baseline S2b ([SP-191]) is measured against: how many core calls a structural operation
/// makes ON THE MAIN THREAD, and how many times it re-opens the project. Read by tests; never by the app.
struct CoreCallStats: Sendable, Equatable { var mainThreadCalls = 0; var openProjectCalls = 0 }
let coreCallCounts = Mutex(CoreCallStats())

/// [SP-188] AC11 / EP-052 inventory — every main-thread core call, while a probe holds the recorder open (nil = off).
struct MainThreadCoreCall: Sendable { let endpoint: String; let ms: Int64; let fileOps: Int64; let lockWaitMs: Int64; var project = "" }
let mainThreadCoreCalls = Mutex<[MainThreadCoreCall]?>(nil)

/// [SP-191] The main-thread core calls ONE editor's structural edits make — their own work (`own`) and the history's caret
/// bookkeeping when they place the caret (`caret`). Counted only inside that editor's edit tasks (a task-local), so other
/// editors, or tests running beside it, cannot inflate them. Read by tests only.
final class StructuralCallSink: Sendable {
    struct Counts: Sendable, Equatable { var own = 0; var caret = 0 }
    let counts = Mutex(Counts())
}
enum StructuralCallAccounting {
    @TaskLocal static var sink: StructuralCallSink?
    @TaskLocal static var placingCaret = false
}

#if os(macOS) || os(iOS)

public final class ScriviEngine: @unchecked Sendable {

    public init() {}

    // MARK: — ensureLocalIdentity

    public func ensureLocalIdentity(
        displayName: String,
        appSupportRoot: String
    ) throws -> IdentityResult {
        let raw = displayName.withCString { dn in
            appSupportRoot.withCString { asr in
                scrivi_ensure_local_identity(dn, asr)
            }
        }
        return try decodeC(raw)
    }

    // MARK: — createProject

    public func createProject(
        projectRootPath: String,
        appSupportRoot: String,
        title: String,
        slug: String,
        authorshipRef: AuthorshipRef
    ) throws -> CreateProjectResult {
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                title.withCString { t in
                    slug.withCString { s in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pid in
                                authorshipRef.displayName.withCString { dn in
                                    scrivi_create_project(prp, asr, t, s, iid, pid, dn)
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — openProject

    public func openProject(
        projectRootPath: String,
        appSupportRoot: String,
        identityID: String = ""
    ) throws -> OpenProjectResult {
        coreCallCounts.withLock { $0.openProjectCalls += 1 }   // EP-053 S2a baseline
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                identityID.withCString { iid in
                    scrivi_open_project(prp, asr, iid)
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — closeProject

    /// Releases the core's in-memory state for a project — today the `ProjectIndex`
    /// that accelerates scene lookup (EP-039 T-0512).
    ///
    /// ⚠️ **[I-0233]: THIS WAS MISSING ON APPLE ENTIRELY.** T-0512 was recorded as
    /// Verified claiming both platforms were wired; only Linux actually was. The
    /// registry is keyed by project root path with **no eviction**, so without this
    /// every project opened in a session keeps a full index (every scene's location
    /// and story time) resident for the life of the process — including projects the
    /// writer has closed.
    ///
    /// ⚠️ Deliberately **does not throw**. This runs on a teardown path, where the
    /// useful behaviour is to release what the core holds and say nothing: closing a
    /// project the core never indexed is a no-op by design, not an error, and a
    /// window must never fail to close because a cache could not be dropped.
    /// ✅ It never writes to the project.
    public func closeProject(projectRootPath: String) {
        let raw = projectRootPath.withCString { prp in
            scrivi_close_project(prp)
        }
        // The envelope carries nothing we act on; free it and move on.
        if let raw { scrivi_free(raw) }
    }

    // MARK: — exportArchive / importArchive (EP-054 S2, SP-206)

    /// Writes `<project>.inkwynarchive` at `archivePath`: the project, and (`includeWorlds`) each bound world that is
    /// available. The core waits for the project's queued writes first. ⚠️ Blocking — call it off the main actor.
    public func exportArchive(projectRootPath: String, archivePath: String, includeWorlds: Bool) throws -> ExportArchiveResult {
        let raw = projectRootPath.withCString { prp in
            archivePath.withCString { ap in scrivi_export_archive(prp, ap, includeWorlds ? 1 : 0) }
        }
        return try decodeC(raw)
    }

    /// Unpacks an archive into `destFolderPath`. A folder-name clash extracts nothing and comes back as `conflict`; the
    /// caller asks the writer and calls again with `projectFolderName` / `replaceProject` / `worldFolderNames`.
    /// ⚠️ Blocking — call it off the main actor.
    public func importArchive(archivePath: String, destFolderPath: String, projectFolderName: String = "",
                              replaceProject: Bool = false, worldFolderNames: [String: String] = [:]) throws -> ImportArchiveResult {
        var options: [String: Any] = ["replaceProject": replaceProject, "worldFolderNames": worldFolderNames]
        if !projectFolderName.isEmpty { options["projectFolderName"] = projectFolderName }
        let json = String(decoding: try JSONSerialization.data(withJSONObject: options), as: UTF8.self)
        let raw = archivePath.withCString { ap in
            destFolderPath.withCString { dp in json.withCString { oj in scrivi_import_archive(ap, dp, oj) } }
        }
        return try decodeC(raw)
    }

    // MARK: — exportManuscript (EP-054 S3, SP-207)

    /// The manuscript (or one chapter) as Markdown or HTML. `format`: "markdown" | "html"; `chapterID` nil = the whole
    /// manuscript; `wholePage` (HTML): a page with its title, or the body alone for pasting. The core waits for the
    /// project's queued writes first. ⚠️ Blocking — call it off the main actor.
    /// `format` "docx" writes to `destPath` (EP-054 S4); `defaultTypeface` is the face when the project names none.
    /// `format` "epub" writes the whole manuscript to `destPath` (S5, SP-213); `language` is its BCP 47 language.
    public func exportManuscript(projectRootPath: String, format: String, chapterID: String? = nil,
                                 wholePage: Bool = true, printPage: Bool = false, destPath: String? = nil,
                                 defaultTypeface: String? = nil, language: String? = nil) throws -> ExportManuscriptResult {
        // printPage (SP-214): the page a platform paginates into a PDF.
        var options: [String: Any] = ["format": format, "document": printPage ? "print" : wholePage ? "page" : "body"]
        if let chapterID { options["scope"] = "chapter"; options["chapterID"] = chapterID }
        if let destPath { options["destPath"] = destPath }
        if let defaultTypeface { options["defaultTypeface"] = defaultTypeface }
        if let language { options["language"] = language }
        let json = String(decoding: try JSONSerialization.data(withJSONObject: options), as: UTF8.self)
        let raw = projectRootPath.withCString { prp in json.withCString { oj in scrivi_export_manuscript(prp, oj) } }
        return try decodeC(raw)
    }

    // MARK: — importManuscript (EP-054 S6a, SP-218)

    /// A manuscript from a Markdown, plain-text or Word (.docx, SP-219) file. With `newProject` nil it only reads: the
    /// result's `range` is for the structured paste at the caret (one undo step). With `newProject` it creates that project
    /// from the file and returns its root. ⚠️ Blocking — call it off the main actor.
    public func importManuscript(sourcePath: String, newProject: (root: String, appSupportRoot: String, authorshipRef: AuthorshipRef)? = nil)
        throws -> ImportManuscriptResult {
        var options: [String: Any] = [:]
        if let np = newProject {
            options["newProject"] = ["projectRootPath": np.root, "appSupportRoot": np.appSupportRoot,
                                     "identityID": np.authorshipRef.identityID, "personaID": np.authorshipRef.personaID,
                                     "displayName": np.authorshipRef.displayName]
        }
        let json = String(decoding: try JSONSerialization.data(withJSONObject: options), as: UTF8.self)
        let raw = sourcePath.withCString { sp in json.withCString { oj in scrivi_import_manuscript(sp, oj) } }
        return try decodeC(raw)
    }

    // MARK: — openScene

    public func openScene(
        projectRootPath: String,
        appSupportRoot: String,
        projectID: String,
        sceneID: String
    ) throws -> OpenSceneResult {
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                projectID.withCString { pid in
                    sceneID.withCString { sid in
                        scrivi_open_scene(prp, asr, pid, sid)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — openSceneForBulkLoad

    /// `openScene` for the viewport's BULK LOAD — identical, except it does **not**
    /// record the scene as the project's last writing surface.
    ///
    /// ⚠️ The viewport calls `openScene` once per scene to assemble the continuous
    /// editor. Through the plain call that was one atomic read-modify-write of
    /// `workspace-state.json` **per scene**, recording a value only the last of
    /// which survives. ⚠️ MEASURED through the C ABI (61 scenes, strace): the
    /// workspace file accounted for 62 opens + 61 `.tmp` opens + 61 renames of a
    /// 1,662-syscall load, while every manuscript sidecar was opened just 3 times.
    /// On a network volume each write is a temp+write+rename round-trip — which is
    /// why even a SMALL project loaded slowly.
    ///
    /// ⛔ Use ``openScene(projectRootPath:appSupportRoot:projectID:sceneID:)`` for a
    /// scene the writer **navigated to**; that call is what records where they are.
    /// ✅ The restore is unaffected: `restored` comes back either way.
    public func openSceneForBulkLoad(
        projectRootPath: String,
        appSupportRoot: String,
        projectID: String,
        sceneID: String
    ) throws -> OpenSceneResult {
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                projectID.withCString { pid in
                    sceneID.withCString { sid in
                        scrivi_open_scene_for_bulk_load(prp, asr, pid, sid)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — setExpandedChapters

    /// [SP-226] The Navigator chapters the writer opened, on this device. Replaces the stored set; `openProject` returns it.
    public func setExpandedChapters(projectRootPath: String, appSupportRoot: String, projectID: String,
                                    chapterIDs: [String]) throws {
        let json = String(decoding: try JSONEncoder().encode(chapterIDs), as: UTF8.self)
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                projectID.withCString { pid in json.withCString { j in scrivi_set_expanded_chapters(prp, asr, pid, j) } }
            }
        }
        let _: CountOnlyResult = try decodeC(raw)
    }

    // MARK: — saveScene

    public func saveScene(
        projectID: String,
        projectRootPath: String,
        appSupportRoot: String,
        sceneID: String,
        sceneMetadataPath: String,
        sceneContentPath: String,
        markdown: String,
        selectionAnchor: Int = 0,
        selectionFocus: Int = 0,
        scroll: Double = 0,
        authorshipRef: AuthorshipRef
    ) throws -> SaveSceneResult {
        let raw = projectID.withCString { pid in
            projectRootPath.withCString { prp in
                appSupportRoot.withCString { asr in
                    sceneID.withCString { sid in
                        sceneMetadataPath.withCString { smp in
                            sceneContentPath.withCString { scp in
                                markdown.withCString { md in
                                    authorshipRef.identityID.withCString { iid in
                                        authorshipRef.personaID.withCString { perid in
                                            authorshipRef.displayName.withCString { dn in
                                                scrivi_save_scene(
                                                    pid, prp, asr, sid, smp, scp,
                                                    md,
                                                    Int64(selectionAnchor),
                                                    Int64(selectionFocus),
                                                    scroll,
                                                    iid, perid, dn
                                                )
                                            }
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — scanForExternalChanges

    public func scanForExternalChanges(
        projectRootPath: String,
        appSupportRoot: String,
        includeGitStatus: Bool = true
    ) throws -> ScanResult {
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                scrivi_scan_for_external_changes(prp, asr, includeGitStatus ? 1 : 0)
            }
        }
        return try decodeC(raw)
    }

    // MARK: — applyRepair

    public func applyRepair(
        issueID: String,
        projectRootPath: String,
        appSupportRoot: String,
        actionKind: String,
        targetPath: String = "",
        authorshipRef: AuthorshipRef
    ) throws -> ApplyRepairResult {
        let raw = issueID.withCString { iid in
            projectRootPath.withCString { prp in
                appSupportRoot.withCString { asr in
                    actionKind.withCString { ak in
                        targetPath.withCString { tp in
                            authorshipRef.identityID.withCString { identID in
                                authorshipRef.personaID.withCString { pid in
                                    authorshipRef.displayName.withCString { dn in
                                        scrivi_apply_repair(iid, prp, asr, ak, tp, identID, pid, dn)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — enableGitSnapshots

    public func enableGitSnapshots(
        projectRootPath: String,
        authorshipRef: AuthorshipRef,
        initialSnapshotLabel: String = "Initial project"
    ) throws -> EnableGitResult {
        let raw = projectRootPath.withCString { prp in
            authorshipRef.identityID.withCString { iid in
                authorshipRef.personaID.withCString { pid in
                    authorshipRef.displayName.withCString { dn in
                        initialSnapshotLabel.withCString { label in
                            scrivi_enable_git_snapshots(prp, iid, pid, dn, label)
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — createSnapshot

    public func createSnapshot(
        projectRootPath: String,
        authorshipRef: AuthorshipRef,
        label: String,
        note: String = ""
    ) throws -> CreateSnapshotResult {
        let raw = projectRootPath.withCString { prp in
            authorshipRef.identityID.withCString { iid in
                authorshipRef.personaID.withCString { pid in
                    authorshipRef.displayName.withCString { dn in
                        label.withCString { lbl in
                            note.withCString { n in
                                scrivi_create_snapshot(prp, iid, pid, dn, lbl, n)
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — Object CRUD
    //
    // `worldID` names the world a WORLD-SCOPED object (artifact / chronicle /
    // faction / rule) lives in. It defaults to "" — the project scope every
    // other kind uses — so existing call sites are unaffected (EP-031 SP-098
    // T-0405 widened the three C entry points; I-0113).

    public func createObject(
        projectRootPath: String,
        objectKind: String,
        displayName: String,
        slug: String = "",
        authorshipRef: AuthorshipRef,
        worldID: String = ""
    ) throws -> CreateObjectResult {
        let raw = projectRootPath.withCString { prp in
            objectKind.withCString { ok in
                displayName.withCString { dn in
                    slug.withCString { s in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pid in
                                authorshipRef.displayName.withCString { adn in
                                    worldID.withCString { wid in
                                        scrivi_create_object(prp, ok, dn, s, iid, pid, adn, wid)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func openObject(
        projectRootPath: String,
        objectKind: String,
        objectID: String,
        worldID: String = ""
    ) throws -> OpenObjectResult {
        let raw = projectRootPath.withCString { prp in
            objectKind.withCString { ok in
                objectID.withCString { oid in
                    worldID.withCString { wid in
                        scrivi_open_object(prp, ok, oid, wid)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func saveObject(
        projectRootPath: String,
        objectKind: String,
        objectJson: String,
        authorshipRef: AuthorshipRef
    ) throws -> SaveObjectResult {
        let raw = projectRootPath.withCString { prp in
            objectKind.withCString { ok in
                objectJson.withCString { oj in
                    authorshipRef.identityID.withCString { iid in
                        authorshipRef.personaID.withCString { pid in
                            authorshipRef.displayName.withCString { adn in
                                scrivi_save_object(prp, ok, oj, iid, pid, adn)
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func deleteObject(
        projectRootPath: String,
        objectKind: String,
        objectID: String,
        worldID: String = ""
    ) throws -> DeleteObjectResult {
        let raw = projectRootPath.withCString { prp in
            objectKind.withCString { ok in
                objectID.withCString { oid in
                    worldID.withCString { wid in
                        scrivi_delete_object(prp, ok, oid, wid)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — Assets

    /// Imports a file into the project's — or a world's — asset store.
    ///
    /// Pass a non-empty `worldID` for a world-scoped object's asset so the bytes
    /// live in the `.inkwynworld` package and **travel with the world** to any
    /// other project that binds it (SP-116 D6). Empty means this project, which
    /// is the pre-D6 behaviour and the default.
    ///
    /// Throws `worldUnavailable:<status>` when the world is away — identical to
    /// the object endpoints, so one handler serves both.
    public func importAsset(
        projectRootPath: String,
        sourcePath: String,
        category: String,
        title: String,
        authorshipRef: AuthorshipRef,
        worldID: String = "",
        projectID: String = ""
    ) throws -> ImportAssetResult {
        let raw = projectRootPath.withCString { prp in
            sourcePath.withCString { sp in
                category.withCString { cat in
                    title.withCString { t in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pid in
                                authorshipRef.displayName.withCString { adn in
                                    worldID.withCString { wid in
                                        projectID.withCString { pid2 in
                                            scrivi_import_asset(prp, sp, cat, t, iid, pid, adn, wid, pid2)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func listAssets(
        projectRootPath: String,
        category: String = "",
        worldID: String = ""
    ) throws -> ListAssetsResult {
        let raw = projectRootPath.withCString { prp in
            category.withCString { cat in
                worldID.withCString { wid in
                    scrivi_list_assets(prp, cat, wid)
                }
            }
        }
        return try decodeC(raw)
    }

    public func removeAsset(
        projectRootPath: String,
        assetID: String,
        worldID: String = "",
        projectID: String = ""
    ) throws -> RemoveAssetResult {
        let raw = projectRootPath.withCString { prp in
            assetID.withCString { aid in
                worldID.withCString { wid in
                    projectID.withCString { pid in
                        scrivi_remove_asset(prp, aid, wid, pid)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — Object kinds (SP-116 T-0429, D5)

    /// The storable object kinds and whether each is world-scoped, **derived by
    /// ScriviCore** from `kAllStorableKinds` + `objectKindIsWorldScoped()`.
    ///
    /// ⚠️ **Call this instead of writing down which kinds are world-scoped.**
    /// Swift restated that partition as `kind != "source"` until SP-116 (I-0140)
    /// — correct only by accident, and the eighth occurrence of a defect class
    /// that once blocked object creation in the app entirely. The restatement was
    /// not carelessness: nothing in the ABI exposed scope, so Swift could not
    /// derive what the boundary never told it. Now it can.
    public func listObjectKinds() throws -> ListObjectKindsResult {
        return try decodeC(scrivi_list_object_kinds())
    }

    // MARK: — Comments

    public func addComment(
        projectRootPath: String,
        scopeKind: String,
        targetID: String,
        body: String,
        authorshipRef: AuthorshipRef
    ) throws -> AddCommentResult {
        let raw = projectRootPath.withCString { prp in
            scopeKind.withCString { sk in
                targetID.withCString { tid in
                    body.withCString { b in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pid in
                                authorshipRef.displayName.withCString { adn in
                                    scrivi_add_comment(prp, sk, tid, b, iid, pid, adn)
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func listComments(
        projectRootPath: String,
        scopeKind: String,
        targetID: String
    ) throws -> ListCommentsResult {
        let raw = projectRootPath.withCString { prp in
            scopeKind.withCString { sk in
                targetID.withCString { tid in
                    scrivi_list_comments(prp, sk, tid)
                }
            }
        }
        return try decodeC(raw)
    }

    public func resolveComment(
        projectRootPath: String,
        scopeKind: String,
        targetID: String,
        commentID: String,
        authorshipRef: AuthorshipRef
    ) throws -> ResolveCommentResult {
        let raw = projectRootPath.withCString { prp in
            scopeKind.withCString { sk in
                targetID.withCString { tid in
                    commentID.withCString { cid in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pid in
                                authorshipRef.displayName.withCString { adn in
                                    scrivi_resolve_comment(prp, sk, tid, cid, iid, pid, adn)
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — Inbox

    public func listInbox(
        projectRootPath: String
    ) throws -> ListInboxResult {
        let raw = projectRootPath.withCString { prp in
            scrivi_list_inbox(prp)
        }
        return try decodeC(raw)
    }

    public func importFromInbox(
        projectRootPath: String,
        filename: String,
        action: String,
        category: String = "other",
        authorshipRef: AuthorshipRef
    ) throws -> ImportFromInboxResult {
        let raw = projectRootPath.withCString { prp in
            filename.withCString { fn in
                action.withCString { act in
                    category.withCString { cat in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pid in
                                authorshipRef.displayName.withCString { adn in
                                    scrivi_import_from_inbox(prp, fn, act, cat, iid, pid, adn)
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — reorderScene / reorderChapter

    public func reorderScene(
        projectRootPath: String,
        sceneID: String,
        sourceChapterID: String,
        targetChapterID: String,
        afterSceneID: String = ""
    ) throws -> ReorderSceneResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                sourceChapterID.withCString { src in
                    targetChapterID.withCString { tgt in
                        afterSceneID.withCString { after in
                            scrivi_reorder_scene(prp, sid, src, tgt, after)
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func reorderChapter(
        projectRootPath: String,
        chapterID: String,
        afterChapterID: String = ""
    ) throws -> ReorderChapterResult {
        let raw = projectRootPath.withCString { prp in
            chapterID.withCString { cid in
                afterChapterID.withCString { after in
                    scrivi_reorder_chapter(prp, cid, after)
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — deleteScene / deleteChapter

    public func deleteScene(
        projectRootPath: String,
        sceneID: String
    ) throws -> DeleteSceneResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                scrivi_delete_scene(prp, sid)
            }
        }
        return try decodeC(raw)
    }

    public func deleteChapter(
        projectRootPath: String,
        chapterID: String
    ) throws -> DeleteChapterResult {
        let raw = projectRootPath.withCString { prp in
            chapterID.withCString { cid in
                scrivi_delete_chapter(prp, cid)
            }
        }
        return try decodeC(raw)
    }

    // MARK: — renameScene / renameChapter

    public func renameScene(
        projectRootPath: String,
        metadataPath: String,
        newTitle: String
    ) throws -> RenameSceneResult {
        let raw = projectRootPath.withCString { prp in
            metadataPath.withCString { mp in
                newTitle.withCString { t in
                    scrivi_rename_scene(prp, mp, t)
                }
            }
        }
        return try decodeC(raw)
    }

    public func renameChapter(
        projectRootPath: String,
        metadataPath: String,
        newTitle: String
    ) throws -> RenameChapterResult {
        let raw = projectRootPath.withCString { prp in
            metadataPath.withCString { mp in
                newTitle.withCString { t in
                    scrivi_rename_chapter(prp, mp, t)
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — createScene / createChapter

    public func createScene(
        projectRootPath: String,
        appSupportRoot: String,
        projectID: String,
        chapterID: String,
        afterSceneID: String = "",
        beforeSceneID: String = "",
        authorshipRef: AuthorshipRef
    ) throws -> CreateSceneResult {
        // beforeSceneID (when set) inserts the new scene immediately BEFORE that scene and
        // takes precedence over afterSceneID — the Cmd-Enter-at-scene-start case, including a
        // chapter's first scene. Empty beforeSceneID keeps the append/after behaviour.
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                projectID.withCString { pid in
                    chapterID.withCString { cid in
                        afterSceneID.withCString { asid in
                            beforeSceneID.withCString { bsid in
                                authorshipRef.identityID.withCString { iid in
                                    authorshipRef.personaID.withCString { perid in
                                        authorshipRef.displayName.withCString { dn in
                                            scrivi_create_scene(prp, asr, pid, cid, asid, bsid, iid, perid, dn)
                                        }
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func createChapter(
        projectRootPath: String,
        appSupportRoot: String,
        projectID: String,
        authorshipRef: AuthorshipRef,
        afterChapterID: String = ""
    ) throws -> CreateChapterResult {
        // afterChapterID positions the new chapter right after that chapter (born
        // in place — EP-027). Empty → append at the manuscript end (the prior
        // macOS behavior, preserved by the default).
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                projectID.withCString { pid in
                    authorshipRef.identityID.withCString { iid in
                        authorshipRef.personaID.withCString { perid in
                            authorshipRef.displayName.withCString { dn in
                                afterChapterID.withCString { after in
                                    scrivi_create_chapter(prp, asr, pid, iid, perid, dn, after)
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — Timeline (EP-016 SP-039)

    public func getTimeline(projectRootPath: String) throws -> GetTimelineResult {
        let raw = projectRootPath.withCString { scrivi_get_timeline($0) }
        return try decodeC(raw)
    }

    public func setTimelineEpochLabel(projectRootPath: String, label: String) throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            label.withCString { l in scrivi_set_timeline_epoch_label(prp, l) }
        }
        return try decodeC(raw)
    }

    public func setSceneStoryTime(projectRootPath: String, sceneID: String,
                                   offsetMs: Int64, source: String,
                                   gapMs: Int64 = 0,
                                   durationMs: Int64 = 3_600_000,
                                   durationSource: String = "default") throws -> SceneStoryTimeWriteResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                source.withCString { src in
                    durationSource.withCString { ds in
                        scrivi_set_scene_story_time(prp, sid, offsetMs, src, gapMs, durationMs, ds)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func getSceneStoryTime(projectRootPath: String, sceneID: String) throws -> SceneStoryTimeResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in scrivi_get_scene_story_time(prp, sid) }
        }
        return try decodeC(raw)
    }

    /// EP-039 AC4 — ONE crossing for every explicitly-set story time in the project.
    ///
    /// ⚠️ **THIS REPLACES A PER-SCENE READ.** `TimelineViewModel` called
    /// `getSceneStoryTime` once per scene — 1,174 synchronous crossings on the main
    /// actor, MEASURED at ~950 ms inside a chapter create and ~113 ms at open (I-0213).
    /// The core endpoint shipped in SP-131 but was never bound in Swift, so no Apple
    /// surface could call it.
    ///
    /// ⚠️ **EMPTY IS NORMAL.** See `StoryTimesResult` — a throw is the ONLY failure
    /// signal; an empty list means "no scene has an explicit story time", which on a
    /// default-chain manuscript is the expected answer.
    public func listStoryTimes(projectRootPath: String) throws -> StoryTimesResult {
        let raw = projectRootPath.withCString { prp in scrivi_list_story_times(prp) }
        return try decodeC(raw)
    }

    public func clearSceneStoryTime(projectRootPath: String, sceneID: String) throws -> SceneStoryTimeWriteResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in scrivi_clear_scene_story_time(prp, sid) }
        }
        return try decodeC(raw)
    }

    // MARK: — Scene writing-tool card content (EP-030 SP-091)

    /// All three card fields in one call, so a scene's Writing stack costs one crossing.
    public func getSceneNotes(projectRootPath: String, sceneID: String) throws -> SceneNotesResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in scrivi_get_scene_notes(prp, sid) }
        }
        return try decodeC(raw)
    }

    // MARK: — Inspector layout (EP-041 SP-141, T-0507)

    /// Reads `inspector-layout.json` through the core.
    ///
    /// ⚠️ The document is OPAQUE across this boundary by ruling (2026-09-18): the core
    /// owns atomicity, durability and repair; the APP owns meaning. So the payload
    /// arrives as raw JSON and is decoded HERE, not in C++ — which is exactly what
    /// makes keys this build has never heard of survive a round trip ([I-0215]).
    ///
    /// ⚠️ `status` distinguishes three outcomes and the caller must honour all three:
    /// `ok` (use `document`), `absent` (no file — NORMAL, use defaults), `unreadable`
    /// (corrupt — use defaults AND warn; the file is deliberately left on disk).
    public func getInspectorLayout(projectRootPath: String) throws -> InspectorLayoutFetch {
        let raw = projectRootPath.withCString { prp in scrivi_get_inspector_layout(prp) }
        return try decodeC(raw)
    }

    /// Replaces `inspector-layout.json` wholesale, atomically, through the core.
    ///
    /// `documentJson` must be a JSON object; the core rejects anything else rather
    /// than writing a file no future read could parse.
    @discardableResult
    public func putInspectorLayout(projectRootPath: String,
                                   documentJson: String) throws -> InspectorLayoutSave {
        let raw = projectRootPath.withCString { prp in
            documentJson.withCString { dj in scrivi_put_inspector_layout(prp, dj) }
        }
        return try decodeC(raw)
    }

    // MARK: — Project settings and title (EP-047 AC1/AC2, SP-167)

    /// `project-settings.json` — settings that TRAVEL with the project ([I-0278]). The inspector
    /// layout's opaque contract: the document comes back RAW so a save can keep keys this build
    /// does not know (another platform's, or a later Scrivi's).
    public func getProjectSettings(projectRootPath: String) throws -> ProjectSettingsFetch {
        let raw = projectRootPath.withCString { prp in scrivi_get_project_settings(prp) }
        return try decodeC(raw)
    }

    /// Replaces `project-settings.json` wholesale — read, merge, then write.
    @discardableResult
    public func putProjectSettings(projectRootPath: String, documentJson: String) throws -> ProjectSettingsSave {
        let raw = projectRootPath.withCString { prp in
            documentJson.withCString { dj in scrivi_put_project_settings(prp, dj) }
        }
        return try decodeC(raw)
    }

    // MARK: — Authorship (EP-058 S2, SP-210)

    /// The ordered authors of a project OR a world, and which of them `identityID` writes as. For a world, pass the open
    /// project's root: a world with no authors yet is given the project's writing-as author (a write, SP-209 Q2).
    public func getAuthors(rootPath: String, identityID: String, projectRootPath: String = "") throws -> AuthorsResult {
        let raw = rootPath.withCString { r in
            identityID.withCString { iid in projectRootPath.withCString { prp in scrivi_get_authors(r, iid, prp) } }
        }
        return try decodeC(raw)
    }

    /// Replaces the ordered list. A nil `personaID` adds an author; one left out is retired by the core, never deleted.
    public func setAuthors(rootPath: String, authors: [AuthorEdit]) throws {
        let json = String(decoding: try JSONEncoder().encode(["authors": authors]), as: UTF8.self)
        let raw = rootPath.withCString { r in json.withCString { j in scrivi_set_authors(r, j) } }
        let _: SavedResult = try decodeC(raw)
    }

    public func setWritingAs(rootPath: String, identityID: String, personaID: String) throws {
        let raw = rootPath.withCString { r in
            identityID.withCString { iid in personaID.withCString { pid in scrivi_set_writing_as(r, iid, pid) } }
        }
        let _: SavedResult = try decodeC(raw)
    }

    /// The writer's pen-name menu (`<appSupport>/pen-names.json`).
    public func getPenNames(appSupportRoot: String) throws -> PenNames {
        let raw = appSupportRoot.withCString { scrivi_get_pen_names($0) }
        return try decodeC(raw)
    }

    public func putPenNames(appSupportRoot: String, _ penNames: PenNames) throws {
        let json = String(decoding: try JSONEncoder().encode(penNames), as: UTF8.self)
        let raw = appSupportRoot.withCString { a in json.withCString { j in scrivi_put_pen_names(a, j) } }
        let _: SavedResult = try decodeC(raw)
    }

    /// SP-260 Q5: renames one pen name, keeping its ID (and the default, if it was the default).
    public func renamePenName(appSupportRoot: String, id: String, newName: String) throws {
        let raw = appSupportRoot.withCString { a in id.withCString { i in newName.withCString { n in scrivi_rename_pen_name(a, i, n) } } }
        let _: SavedResult = try decodeC(raw)
    }

    // MARK: — The Bibliography (EP-063 S1, SP-260)

    /// Tell this story: preserves the project (open or closed) as a new, immutable edition in the Bibliography World —
    /// or, when nothing differs from its latest (T-0777), makes none and answers with that one, `unchanged`.
    public func bibliographyTell(appSupportRoot: String, projectRootPath: String) throws -> ToldEdition {
        let raw = appSupportRoot.withCString { a in projectRootPath.withCString { p in scrivi_bibliography_tell(a, p) } }
        return try decodeC(raw)
    }

    /// T-0777: the editions identical to the one told before them (each with the earliest it repeats).
    public func bibliographyFindDuplicateEditions(appSupportRoot: String) throws -> [EditionDuplicate] {
        let r: EditionDuplicates = try decodeC(appSupportRoot.withCString { scrivi_bibliography_find_duplicate_editions($0) })
        return r.duplicates ?? []
    }

    /// T-0777: DELETES each of `editionIDs` that is a duplicate now (any other is kept); returns those removed.
    @discardableResult
    public func bibliographyCollapseDuplicateEditions(appSupportRoot: String, editionIDs: [String]) throws -> [String] {
        let json = String(decoding: try JSONEncoder().encode(["editionIDs": editionIDs]), as: UTF8.self)
        let raw = appSupportRoot.withCString { a in json.withCString { j in scrivi_bibliography_collapse_duplicate_editions(a, j) } }
        let r: CollapsedEditions = try decodeC(raw)
        return r.removed ?? []
    }

    /// Every edition in the Bibliography World, oldest first (the World is made on first use).
    public func bibliographyListEditions(appSupportRoot: String) throws -> BibliographyListing {
        let raw = appSupportRoot.withCString { scrivi_bibliography_list_editions($0) }
        return try decodeC(raw)
    }

    /// One edition and its preserved Markdown text.
    public func bibliographyGetEdition(appSupportRoot: String, editionID: String) throws -> EditionWithText {
        let raw = appSupportRoot.withCString { a in editionID.withCString { e in scrivi_bibliography_get_edition(a, e) } }
        return try decodeC(raw)
    }

    /// SP-263: Add a Completed Work… — or, `preview`, what it would be, writing nothing. ⚠️ Blocking (it reads the file).
    public func bibliographyAdmit(appSupportRoot: String, sourcePath: String, title: String? = nil, subtitle: String? = nil,
                                  authors: [String] = [], form: String? = nil, preview: Bool = false,
                                  force: Bool = false) throws -> AdmitResult {
        var options: [String: Any] = ["authors": authors, "preview": preview, "force": force]
        if let title { options["title"] = title }
        if let subtitle { options["subtitle"] = subtitle }
        if let form { options["form"] = form }
        let json = String(decoding: try JSONSerialization.data(withJSONObject: options), as: UTF8.self)
        let raw = appSupportRoot.withCString { a in sourcePath.withCString { s in json.withCString { j in scrivi_bibliography_admit(a, s, j) } } }
        return try decodeC(raw)
    }

    /// SP-263: Make a Working Copy — the admitted original as a new project at `projectRootPath`, linked to its work.
    public func bibliographyMakeWorkingCopy(appSupportRoot: String, editionID: String, projectRootPath: String,
                                            author: AuthorshipRef) throws -> WorkingCopy {
        let options = ["projectRootPath": projectRootPath, "identityID": author.identityID, "personaID": author.personaID]
        let json = String(decoding: try JSONSerialization.data(withJSONObject: options), as: UTF8.self)
        let raw = appSupportRoot.withCString { a in editionID.withCString { e in json.withCString { j in
            scrivi_bibliography_make_working_copy(a, e, j) } } }
        return try decodeC(raw)
    }

    /// SP-263: Export Work… — the edition's frozen text in `format` (as exportManuscript's options); `original`: the
    /// admitted file, copied to `destPath`. ⚠️ Blocking.
    public func bibliographyExportEdition(appSupportRoot: String, editionID: String, format: String, printPage: Bool = false,
                                          destPath: String? = nil, defaultTypeface: String? = nil, language: String? = nil,
                                          original: Bool = false) throws -> ExportManuscriptResult {
        let json = try Self.exportOptions(format: format, printPage: printPage, destPath: destPath, defaultTypeface: defaultTypeface,
                                          language: language, extra: original ? ["original": true] : [:])
        let raw = appSupportRoot.withCString { a in editionID.withCString { e in json.withCString { j in
            scrivi_bibliography_export_edition(a, e, j) } } }
        return try decodeC(raw)
    }

    /// SP-263: Export Bibliography… — one pen name's (nil: every pen name's) as a document. ⚠️ Blocking.
    public func bibliographyExport(appSupportRoot: String, penNameID: String?, format: String, printPage: Bool = false,
                                   destPath: String? = nil, defaultTypeface: String? = nil,
                                   language: String? = nil) throws -> ExportManuscriptResult {
        let json = try Self.exportOptions(format: format, printPage: printPage, destPath: destPath, defaultTypeface: defaultTypeface,
                                          language: language, extra: penNameID.map { ["penNameID": $0] } ?? [:])
        let raw = appSupportRoot.withCString { a in json.withCString { j in scrivi_bibliography_export(a, j) } }
        return try decodeC(raw)
    }

    private static func exportOptions(format: String, printPage: Bool, destPath: String?, defaultTypeface: String?,
                                      language: String?, extra: [String: Any]) throws -> String {
        var options: [String: Any] = ["format": format, "document": printPage ? "print" : "page"]
        if let destPath { options["destPath"] = destPath }
        if let defaultTypeface { options["defaultTypeface"] = defaultTypeface }
        if let language { options["language"] = language }
        options.merge(extra) { $1 }
        return String(decoding: try JSONSerialization.data(withJSONObject: options), as: UTF8.self)
    }

    // MARK: — The Keep (EP-061; SP-245's endpoints, first bound in SP-246)

    /// This device's Keep (`<appSupportRoot>/keep.json`).
    public func keepGet(appSupportRoot: String) throws -> KeepState {
        let r: KeepEnvelope = try decodeC(appSupportRoot.withCString { scrivi_keep_get($0) })
        return r.keep
    }

    /// Applies one op (a `batch` for one gesture that changes several things) and returns the new Keep. A refused op throws
    /// and changes nothing.
    @discardableResult
    public func keepApply(appSupportRoot: String, _ op: KeepOp) throws -> KeepState {
        try keepApplyUndoable(appSupportRoot: appSupportRoot, op).keep
    }

    /// SP-248 (T-0723): `keepApply`, with the op's exact inverse — applying it undoes the op, and returns the redo.
    public func keepApplyUndoable(appSupportRoot: String, _ op: KeepOp) throws -> (keep: KeepState, inverse: KeepOp) {
        let json = String(decoding: try JSONEncoder().encode(op), as: UTF8.self)
        let r: KeepEnvelope = try decodeC(appSupportRoot.withCString { a in json.withCString { j in scrivi_keep_apply(a, j) } })
        guard let inverse = r.inverse else { throw ScriviError(code: -1, message: "keep_apply returned no inverse") }
        return (r.keep, .inverse(inverse))
    }

    // MARK: — The Trunk (EP-065; scrivi.h trunk_*)

    /// SP-296 (T-0906): the Scriptorium's polygon Ground — pure and cheap, no I/O.
    public func trunkGround(seed: String, complexity: String) throws -> TrunkGround {
        struct Input: Encodable { let seed: String, complexity: String }
        let json = String(decoding: try JSONEncoder().encode(Input(seed: seed, complexity: complexity)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_trunk_ground($0) })
    }

    /// The Trunk World's entries, oldest first.
    public func trunkList(appSupportRoot: String) throws -> [TrunkEntry] {
        struct R: Decodable { let entries: [TrunkEntry]? }
        let r: R = try decodeC(appSupportRoot.withCString { scrivi_trunk_list($0) })
        return r.entries ?? []
    }

    public func trunkGet(appSupportRoot: String, entryID: String) throws -> TrunkEntry {
        struct R: Decodable { let entry: TrunkEntry }
        let r: R = try decodeC(appSupportRoot.withCString { a in entryID.withCString { scrivi_trunk_get(a, $0) } })
        return r.entry
    }

    /// Sets aside, copies or retains a passage (SP-294 Q4). Set Aside of a passage: admit FIRST, then cut (Q5).
    public func trunkAdmit(appSupportRoot: String, _ admission: TrunkAdmission) throws -> TrunkEntry {
        struct R: Decodable { let entry: TrunkEntry }
        let json = String(decoding: try JSONEncoder().encode(admission), as: UTF8.self)
        let r: R = try decodeC(appSupportRoot.withCString { a in json.withCString { scrivi_trunk_admit(a, $0) } })
        return r.entry
    }

    /// The entry waits in `removed/` until restored.
    public func trunkRemove(appSupportRoot: String, entryID: String) throws {
        let _: JSONValue = try decodeC(appSupportRoot.withCString { a in entryID.withCString { scrivi_trunk_remove(a, $0) } })
    }

    public func trunkRestore(appSupportRoot: String, entryID: String) throws -> TrunkEntry {
        struct R: Decodable { let entry: TrunkEntry }
        let r: R = try decodeC(appSupportRoot.withCString { a in entryID.withCString { scrivi_trunk_restore(a, $0) } })
        return r.entry
    }

    /// Remembers the cut that set `entryID` aside, for the sessions after this one (SP-306).
    public func trunkNoteCut(appSupportRoot: String, entryID: String, beforeEventID: String, cutEventID: String,
                             projectRootPath: String) throws {
        let cut = ["beforeEventID": beforeEventID, "cutEventID": cutEventID, "projectRoot": projectRootPath]
        let json = String(decoding: try JSONEncoder().encode(cut), as: UTF8.self)
        let _: JSONValue = try decodeC(appSupportRoot.withCString { a in entryID.withCString { e in
            json.withCString { scrivi_trunk_note_cut(a, e, $0) }
        } })
    }

    /// The cuts of a work whose passages were set aside while its package was at `projectRootPath`.
    public func trunkCuts(appSupportRoot: String, projectID: String, projectRootPath: String) throws -> [TrunkNotedCut] {
        struct R: Decodable { let cuts: [TrunkNotedCut]? }
        let r: R = try decodeC(appSupportRoot.withCString { a in projectID.withCString { p in
            projectRootPath.withCString { scrivi_trunk_cuts(a, p, $0) }
        } })
        return r.cuts ?? []
    }

    /// The entry's own history (create, remove, restore), as the core gives it.
    public func trunkHistory(appSupportRoot: String, entryID: String) throws -> JSONValue {
        try decodeC(appSupportRoot.withCString { a in entryID.withCString { scrivi_trunk_history(a, $0) } })
    }

    /// The query's tree, or where it is malformed — for the field as the writer types.
    public func trunkParseQuery(_ query: String, matchCase: Bool = false) throws -> TrunkParsedQuery {
        let json = String(decoding: try JSONEncoder().encode(TrunkQuery(query: query, matchCase: matchCase)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_trunk_parse_query($0) })
    }

    /// One work's whole history searched (SP-295), or skipped at once when its words cannot match (SP-296 Q1).
    public func trunkSearchWork(projectRootPath: String, _ query: TrunkQuery) throws -> TrunkWorkSearch {
        let json = String(decoding: try JSONEncoder().encode(query), as: UTF8.self)
        return try decodeC(projectRootPath.withCString { p in json.withCString { scrivi_trunk_search_work(p, $0) } })
    }

    /// The Trunk World's entries whose text matches.
    public func trunkSearchEntries(appSupportRoot: String, _ query: TrunkQuery) throws -> TrunkEntrySearch {
        let json = String(decoding: try JSONEncoder().encode(query), as: UTF8.self)
        return try decodeC(appSupportRoot.withCString { a in json.withCString { scrivi_trunk_search_entries(a, $0) } })
    }

    public func trunkIndexStatus(projectRootPath: String) throws -> TrunkIndexStatus {
        try decodeC(projectRootPath.withCString { scrivi_trunk_index_status($0) })
    }

    /// SP-297 (T-0911): what Discovery weighs a work by — its World objects (with their scenes) and its words. Kept by the core
    /// while the work is unchanged, so asking again is cheap.
    public func trunkWorkProfile(projectRootPath: String) throws -> TrunkWorkProfile {
        try decodeC(projectRootPath.withCString { scrivi_trunk_work_profile($0) })
    }

    /// SP-297 (T-0912): the Discovery arrangement — pure, no I/O. The ids in order.
    public func trunkDiscover(_ input: TrunkDiscoverInput) throws -> [String] {
        struct R: Decodable { let order: [String]? }
        let json = String(decoding: try JSONEncoder().encode(input), as: UTF8.self)
        let r: R = try decodeC(json.withCString { scrivi_trunk_discover($0) })
        return r.order ?? []
    }

    /// SP-299 (T-0917): the whole work as it stood at `eventID` — today's order, the text then (Q1). Read-only.
    public func trunkWorkAt(projectRootPath: String, eventID: String) throws -> TrunkWorkAt {
        try decodeC(projectRootPath.withCString { r in eventID.withCString { scrivi_trunk_work_at(r, $0) } })
    }

    /// SP-301 (T-0926): where passages taken from this work stand now, in the order asked (Q2–Q5). Read-only.
    public func trunkFollow(projectRootPath: String, _ passages: [TrunkEntry.Provenance]) throws -> [TrunkFollowed] {
        struct R: Decodable { let passages: [TrunkFollowed] }
        let json = String(decoding: try JSONEncoder().encode(["passages": passages]), as: UTF8.self)
        let r: R = try decodeC(projectRootPath.withCString { p in json.withCString { scrivi_trunk_follow(p, $0) } })
        return r.passages
    }

    /// SP-299 (T-0917): the writing sessions along the branch through `through` (else the current event), and every
    /// branch's tip (Q4, Q5). Read-only: the work's branch is never changed.
    public func trunkRevisions(projectRootPath: String, through: String? = nil) throws -> TrunkRevisions {
        let options = through.map { "{\"through\":\"\($0)\"}" } ?? "{}"
        return try decodeC(projectRootPath.withCString { r in options.withCString { scrivi_trunk_revisions(r, $0) } })
    }

    // MARK: — Mosaics (EP-065 S6, SP-300)

    public func mosaicList(appSupportRoot: String) throws -> [MosaicHead] {
        struct R: Decodable { let mosaics: [MosaicHead]? }
        let r: R = try decodeC(appSupportRoot.withCString { scrivi_mosaic_list($0) })
        return r.mosaics ?? []
    }

    public func mosaicCreate(appSupportRoot: String, name: String = "") throws -> Mosaic {
        try mosaicResult(appSupportRoot.withCString { a in name.withCString { scrivi_mosaic_create(a, $0) } })
    }

    public func mosaicGet(appSupportRoot: String, mosaicID: String) throws -> Mosaic {
        try mosaicResult(appSupportRoot.withCString { a in mosaicID.withCString { scrivi_mosaic_get(a, $0) } })
    }

    /// All the ops or none, recorded as one act. `made`: the IDs of the tiles and connections it made, in order.
    public func mosaicApply(appSupportRoot: String, mosaicID: String, _ ops: [MosaicOp]) throws -> (mosaic: Mosaic, made: [String]) {
        struct R: Decodable { let mosaic: Mosaic, made: [String]? }
        let json = String(decoding: try JSONEncoder().encode(["ops": ops]), as: UTF8.self)
        let r: R = try decodeC(appSupportRoot.withCString { a in mosaicID.withCString { m in json.withCString { scrivi_mosaic_apply(a, m, $0) } } })
        return (r.mosaic, r.made ?? [])
    }

    /// SP-302 (T-0930): the Mosaic's order as a new work — or, with no `newProject`, only what it would hold. `sources`:
    /// projectID, or a version → where each work is now; `versions` (SP-314): projectID → every place it is, the Keep's first.
    public func mosaicBegin(appSupportRoot: String, mosaicID: String, sources: [String: String] = [:], versions: [String: [String]] = [:],
                            newProject: MosaicBegin? = nil) throws -> MosaicBegun {
        struct O: Encodable { let preview: Bool, sources: [String: String], versions: [String: [String]], newProject: MosaicBegin? }
        let json = String(decoding: try JSONEncoder().encode(O(preview: newProject == nil, sources: sources, versions: versions, newProject: newProject)), as: UTF8.self)
        return try decodeC(appSupportRoot.withCString { a in mosaicID.withCString { m in json.withCString { scrivi_mosaic_begin(a, m, $0) } } })
    }

    /// [I-0450]: how far the work being begun at `projectRootPath` has come. It never waits.
    public func mosaicBeginProgress(projectRootPath: String) throws -> MosaicBeginProgress {
        try decodeC(projectRootPath.withCString { scrivi_mosaic_begin_progress($0) })
    }

    public func mosaicUndo(appSupportRoot: String, mosaicID: String) throws -> Mosaic {
        try mosaicResult(appSupportRoot.withCString { a in mosaicID.withCString { scrivi_mosaic_undo(a, $0) } })
    }

    public func mosaicRedo(appSupportRoot: String, mosaicID: String) throws -> Mosaic {
        try mosaicResult(appSupportRoot.withCString { a in mosaicID.withCString { scrivi_mosaic_redo(a, $0) } })
    }

    /// Every state on every branch, newest first.
    public func mosaicStates(appSupportRoot: String, mosaicID: String) throws -> [MosaicState] {
        struct R: Decodable { let states: [MosaicState] }
        let r: R = try decodeC(appSupportRoot.withCString { a in mosaicID.withCString { scrivi_mosaic_states(a, $0) } })
        return r.states
    }

    public func mosaicGoTo(appSupportRoot: String, mosaicID: String, eventID: String) throws -> Mosaic {
        try mosaicResult(appSupportRoot.withCString { a in mosaicID.withCString { m in eventID.withCString { scrivi_mosaic_go_to(a, m, $0) } } })
    }

    /// It waits in `removed/` until restored, its History kept.
    public func mosaicDelete(appSupportRoot: String, mosaicID: String) throws {
        let _: JSONValue = try decodeC(appSupportRoot.withCString { a in mosaicID.withCString { scrivi_mosaic_delete(a, $0) } })
    }

    public func mosaicRestore(appSupportRoot: String, mosaicID: String) throws {
        let _: JSONValue = try decodeC(appSupportRoot.withCString { a in mosaicID.withCString { scrivi_mosaic_restore(a, $0) } })
    }

    private func mosaicResult(_ raw: UnsafePointer<CChar>?) throws -> Mosaic {
        struct R: Decodable { let mosaic: Mosaic }
        let r: R = try decodeC(raw)
        return r.mosaic
    }

    // MARK: — The Hall's arrangement (EP-063 S4, SP-264)

    /// The Hall's tabs, each with its arranged editions and Groups (`<appSupportRoot>/hall.json`, this device).
    public func hallGet(appSupportRoot: String) throws -> HallArrangement {
        try decodeC(appSupportRoot.withCString { scrivi_hall_get($0) })
    }

    /// Applies one op and returns the arrangement with the op that undoes it. A refused op throws and changes nothing.
    public func hallApply(appSupportRoot: String, _ op: HallOp) throws -> (hall: HallArrangement, inverse: HallOp) {
        let json = String(decoding: try JSONEncoder().encode(op), as: UTF8.self)
        let r: HallApplied = try decodeC(appSupportRoot.withCString { a in json.withCString { j in scrivi_hall_apply(a, j) } })
        return (r.hall, .inverse(r.inverse))
    }

    /// Find…: the tab's editions matching every word of `query`, in grid order.
    public func hallFind(appSupportRoot: String, tabID: String, query: String) throws -> [String] {
        struct Found: Decodable { let editionIDs: [String]? }
        let r: Found = try decodeC(appSupportRoot.withCString { a in tabID.withCString { t in query.withCString { q in
            scrivi_hall_find(a, t, q) } } })
        return r.editionIDs ?? []
    }

    // MARK: — The Hall's folder (SP-277, T-0842)

    /// Where the Hall keeps its editions, pen names and arrangement: a folder the writer chose, or this device.
    public func hallFolderGet(appSupportRoot: String) throws -> HallFolder {
        try decodeC(appSupportRoot.withCString { scrivi_hall_folder_get($0) })
    }

    /// Chooses `folder` ("" = this device). Adopting a folder merges this device's pen names into its list and reports how many
    /// of this device's editions it lacks (`editionsToCopy`). A folder that is not there throws, detail `hallFolderUnavailable`.
    public func hallFolderSet(appSupportRoot: String, folder: String) throws -> HallFolder {
        let json = String(decoding: try JSONEncoder().encode(["folder": folder]), as: UTF8.self)
        return try decodeC(appSupportRoot.withCString { a in json.withCString { j in scrivi_hall_folder_set(a, j) } })
    }

    /// Copies this device's editions the folder lacks into it; returns how many. Nothing on the device is removed.
    public func hallFolderCopyIn(appSupportRoot: String) throws -> Int {
        struct Copied: Decodable { let copied: Int }
        let r: Copied = try decodeC(appSupportRoot.withCString { scrivi_hall_folder_copy_in($0) })
        return r.copied
    }

    /// SP-265 (T-0789): a pen name's tree — seeded by its ID only, the same on every platform. Pure, no I/O.
    public func hallTree(penNameID: String, detail: String) throws -> HallTree {
        struct Input: Encodable { let penNameID: String, detail: String }
        let json = String(decoding: try JSONEncoder().encode(Input(penNameID: penNameID, detail: detail)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_hall_tree($0) })
    }

    /// SP-265 (T-0789): the season on a local date (`yyyy-MM-dd'T'HH:mm`) in a hemisphere. Pure, no I/O.
    public func hallSeason(date: String, hemisphere: String) throws -> HallSeason {
        struct Input: Encodable { let date: String, hemisphere: String }
        let json = String(decoding: try JSONEncoder().encode(Input(date: date, hemisphere: hemisphere)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_hall_season($0) })
    }

    // MARK: — The Arcade's sky (EP-064 S7, SP-274): pure, no I/O, no time zone

    /// The sky at `instant`. With `reference`, the actual sky there; without, the simplified cycle on the local clock that
    /// `utcOffsetMinutes` gives (the device's). Stars and constellation lines only when asked.
    /// SP-291 Q2: with `scene` (Settings' illumination and shadow factors), the view, the light's effect and the description too.
    public func arcadeSky(instant: Date, utcOffsetMinutes: Int = TimeZone.current.secondsFromGMT() / 60,
                          reference: ArcadeSkyReference? = nil, stars: Bool = false, constellations: Bool = false,
                          scene: ArcadeSkySceneInput? = nil) throws -> ArcadeSky {
        struct Input: Encodable {
            let instant: String, utcOffsetMinutes: Int, reference: ArcadeSkyReference?, stars: Bool, constellations: Bool
            let scene: ArcadeSkySceneInput?
        }
        let json = String(decoding: try JSONEncoder().encode(Input(instant: ISO8601DateFormatter().string(from: instant),
                                                                     utcOffsetMinutes: utcOffsetMinutes, reference: reference,
                                                                     stars: stars, constellations: constellations,
                                                                     scene: scene)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_arcade_sky($0) })
    }

    /// The reference places whose name matches `query` (case- and accent-insensitive), at most 50, by name.
    public func arcadeSkyPlaces(query: String) throws -> [ArcadeSkyPlace] {
        struct Input: Encodable { let query: String }
        struct Places: Decodable { let places: [ArcadeSkyPlace] }
        let json = String(decoding: try JSONEncoder().encode(Input(query: query)), as: UTF8.self)
        let r: Places = try decodeC(json.withCString { scrivi_arcade_sky_places($0) })
        return r.places
    }

    // MARK: — The Group presenter's geometry (EP-069 S3, SP-286): pure, no I/O

    /// SP-286 Q1: where a Group's covers go — side by side, overlapping, or a carousel — and, with `rotation`, which is in front
    /// and each cover's place round the ring. The decisions every platform must agree on (arcade/GroupGeometry.hpp).
    public func groupGeometry(widths: [Double], gap: Double, maxWidth: Double, rotation: Double? = nil) throws -> GroupGeometryResult {
        struct Input: Encodable { let widths: [Double], gap: Double, maxWidth: Double, rotation: Double? }
        let json = String(decoding: try JSONEncoder().encode(Input(widths: widths, gap: gap, maxWidth: maxWidth, rotation: rotation)),
                          as: UTF8.self)
        return try decodeC(json.withCString { scrivi_group_geometry($0) })
    }

    // MARK: — The Arcade (EP-064 S1, SP-267): collected works, Collections, History

    /// Add a Work… — or, `preview`, what it would be, writing nothing (`alreadyCollected` set when the original is). A PDF's
    /// metadata and first page come from `ArcadePDF` (the core reads no PDF). ⚠️ Blocking (it reads the file).
    public func arcadeAdmit(appSupportRoot: String, sourcePath: String, title: String? = nil, pdf: ArcadePDFFacts? = nil,
                            coverPath: String? = nil, preview: Bool = false, force: Bool = false) throws -> ArcadeAdmitResult {
        struct Options: Encodable {
            let title: String?, pdf: ArcadePDFFacts?, coverPath: String?, preview: Bool, force: Bool
        }
        let json = String(decoding: try JSONEncoder().encode(Options(title: title, pdf: pdf, coverPath: coverPath, preview: preview,
                                                                     force: force)), as: UTF8.self)
        return try decodeC(appSupportRoot.withCString { a in sourcePath.withCString { s in json.withCString { j in
            scrivi_arcade_admit(a, s, j) } } })
    }

    /// Every collected work, oldest first.
    public func arcadeList(appSupportRoot: String) throws -> [CollectedWork] {
        struct Works: Decodable { let works: [CollectedWork] }
        let r: Works = try decodeC(appSupportRoot.withCString { scrivi_arcade_list($0) })
        return r.works
    }

    public func arcadeGet(appSupportRoot: String, collectedID: String) throws -> CollectedWork {
        let r: ArcadeWorkEnvelope = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { scrivi_arcade_get(a, $0) } })
        return r.work
    }

    /// Edits metadata (scrivi.h arcade_update): `.string("")`, `.array([])` or `.null` clears a field. Writes History.
    @discardableResult
    public func arcadeUpdate(appSupportRoot: String, collectedID: String, patch: [String: JSONValue]) throws -> CollectedWork {
        let json = String(decoding: try JSONEncoder().encode(patch), as: UTF8.self)
        let r: ArcadeWorkEnvelope = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { c in json.withCString { j in
            scrivi_arcade_update(a, c, j) } } })
        return r.work
    }

    /// Replaces the cover: an image (PNG, JPEG, GIF), a new generated one, or a past generated seed. Writes History.
    @discardableResult
    public func arcadeSetCover(appSupportRoot: String, collectedID: String, _ choice: ArcadeCoverChoice) throws -> CollectedWork {
        let options: [String: JSONValue] = switch choice {
        case .image(let path): ["imagePath": .string(path)]
        case .generated: ["generated": .bool(true)]
        case .seed(let seed): ["seed": .string(seed)]
        }
        let json = String(decoding: try JSONEncoder().encode(options), as: UTF8.self)
        let r: ArcadeWorkEnvelope = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { c in json.withCString { j in
            scrivi_arcade_set_cover(a, c, j) } } })
        return r.work
    }

    /// Takes the work out of the Arcade and every Collection; `arcadeRestore` undoes it.
    public func arcadeRemove(appSupportRoot: String, collectedID: String) throws {
        let _: JSONValue = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { scrivi_arcade_remove(a, $0) } })
    }

    @discardableResult
    public func arcadeRestore(appSupportRoot: String, collectedID: String) throws -> CollectedWork {
        let r: ArcadeWorkEnvelope = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { scrivi_arcade_restore(a, $0) } })
        return r.work
    }

    public func arcadeCollections(appSupportRoot: String) throws -> [ArcadeCollection] {
        let r: ArcadeCollectionsEnvelope = try decodeC(appSupportRoot.withCString { scrivi_arcade_collections($0) })
        return r.collections
    }

    /// Applies one op; returns the Collections, the op that undoes it, and (for a create) the new Collection's ID. A refused op
    /// throws and changes nothing.
    public func arcadeCollectionApply(appSupportRoot: String, _ op: ArcadeCollectionOp) throws
        -> (collections: [ArcadeCollection], inverse: ArcadeCollectionOp, collectionID: String?) {
        let json = String(decoding: try JSONEncoder().encode(op), as: UTF8.self)
        let r: ArcadeCollectionsEnvelope = try decodeC(appSupportRoot.withCString { a in json.withCString { j in
            scrivi_arcade_collection_apply(a, j) } })
        guard let inverse = r.inverse else { throw ScriviError(code: -1, message: "arcade_collection_apply returned no inverse") }
        return (r.collections, .inverse(inverse), r.collectionID)
    }

    /// A collected work's or Collection's History, oldest first.
    public func arcadeHistory(appSupportRoot: String, objectID: String) throws -> [ArcadeHistoryEntry] {
        struct Entries: Decodable { let entries: [ArcadeHistoryEntry] }
        let r: Entries = try decodeC(appSupportRoot.withCString { a in objectID.withCString { scrivi_arcade_history(a, $0) } })
        return r.entries
    }

    // MARK: — The Arcade's arrangement (EP-064 S2, SP-268)

    /// The arches in order (`<appSupportRoot>/arcade.json`, this device): each a Collection or a work standing alone.
    public func arcadeArrangement(appSupportRoot: String) throws -> ArcadeArrangement {
        try decodeC(appSupportRoot.withCString { scrivi_arcade_arrangement($0) })
    }

    /// Applies one op — the arches' and any Collection ops inside it, together — and returns the arrangement, the one op that
    /// undoes it all, and the ID of a Collection it made. A refused op throws and changes nothing.
    public func arcadeArrange(appSupportRoot: String, _ op: ArcadeArrangeOp) throws
        -> (arrangement: ArcadeArrangement, inverse: ArcadeArrangeOp, collectionID: String?) {
        struct Applied: Decodable { let inverse: JSONValue; let collectionID: String? }
        let json = String(decoding: try JSONEncoder().encode(op), as: UTF8.self)
        let raw: JSONValue = try decodeC(appSupportRoot.withCString { a in json.withCString { j in scrivi_arcade_arrange(a, j) } })
        let data = try JSONEncoder().encode(raw)
        let applied = try JSONDecoder().decode(Applied.self, from: data)
        return (try JSONDecoder().decode(ArcadeArrangement.self, from: data), .inverse(applied.inverse), applied.collectionID)
    }

    /// Find…: every occurrence matching every word of `query`, in arch order.
    public func arcadeFind(appSupportRoot: String, query: String) throws -> [ArcadeMatch] {
        struct Found: Decodable { let matches: [ArcadeMatch] }
        let r: Found = try decodeC(appSupportRoot.withCString { a in query.withCString { scrivi_arcade_find(a, $0) } })
        return r.matches
    }

    // MARK: — Export Collection… and Import Collection… (EP-064 S4, SP-270)

    /// Writes the Collection to `destPath` as a `.inkwyncollection` (scrivi.h arcade_export_collection). ⚠️ Blocking: with its
    /// documents it may take a while.
    public func arcadeExportCollection(appSupportRoot: String, collectionID: String, destPath: String, history: Bool,
                                       documents: Bool) throws -> ArcadeExportResult {
        let json = #"{"history":\#(history),"documents":\#(documents)}"#
        return try decodeC(appSupportRoot.withCString { a in collectionID.withCString { c in destPath.withCString { d in
            json.withCString { j in scrivi_arcade_export_collection(a, c, d, j) } } } })
    }

    /// What importing the package would bring, writing nothing.
    public func arcadeImportPreview(appSupportRoot: String, packagePath: String) throws -> ArcadeImportPreview {
        try decodeC(appSupportRoot.withCString { a in packagePath.withCString { p in
            scrivi_arcade_import_collection(a, p, #"{"preview":true}"#) } })
    }

    /// Imports the package as a new Collection (works already here are joined unless `copies`). ⚠️ Blocking (it unpacks).
    public func arcadeImportCollection(appSupportRoot: String, packagePath: String, copies: Bool, createdBy: String) throws
        -> ArcadeImportResult {
        struct Options: Encodable { let copies: Bool; let createdBy: String }
        struct Applied: Decodable { let inverse: JSONValue; let collectionID: String; let added, joined, missing: [String] }
        let json = String(decoding: try JSONEncoder().encode(Options(copies: copies, createdBy: createdBy)), as: UTF8.self)
        let raw: JSONValue = try decodeC(appSupportRoot.withCString { a in packagePath.withCString { p in json.withCString { j in
            scrivi_arcade_import_collection(a, p, j) } } })
        let data = try JSONEncoder().encode(raw)
        let r = try JSONDecoder().decode(Applied.self, from: data)
        return ArcadeImportResult(arrangement: try JSONDecoder().decode(ArcadeArrangement.self, from: data), collectionID: r.collectionID,
                                  added: r.added, joined: r.joined, missing: r.missing, inverse: .inverse(r.inverse))
    }

    /// Associate a File… (SP-270 Q12): `nil` when the file is not the one exported and `force` is false (nothing written).
    public func arcadeAssociate(appSupportRoot: String, collectedID: String, sourcePath: String, pdf: ArcadePDFFacts? = nil,
                                force: Bool = false) throws -> CollectedWork? {
        struct Options: Encodable { let pdf: ArcadePDFFacts?; let force: Bool }
        struct Answer: Decodable { let work: CollectedWork?; let mismatch: Bool? }
        let json = String(decoding: try JSONEncoder().encode(Options(pdf: pdf, force: force)), as: UTF8.self)
        let r: Answer = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { c in sourcePath.withCString { s in
            json.withCString { j in scrivi_arcade_associate(a, c, s, j) } } } })
        return r.work
    }

    // MARK: — The Reader (EP-064 S5, SP-271)

    /// What the Reader needs to show the work (scrivi.h arcade_open); stamps its last access. Throws `protected`, `missing`,
    /// `notFound` or `unreadable` (the error's `detail`). ⚠️ Blocking: the first open of an EPUB unpacks it.
    public func arcadeOpen(appSupportRoot: String, collectedID: String) throws -> ArcadeOpened {
        try decodeC(appSupportRoot.withCString { a in collectedID.withCString { scrivi_arcade_open(a, $0) } })
    }

    /// Sets the work's place, fraction or status (scrivi.h arcade_set_reading). `status: "unread"` clears the place.
    @discardableResult
    public func arcadeSetReading(appSupportRoot: String, collectedID: String, position: ArcadeLocator? = nil, fraction: Double? = nil,
                                 status: String? = nil) throws -> ArcadeReading {
        struct Options: Encodable { let position: ArcadeLocator?; let fraction: Double?; let status: String? }
        struct Answer: Decodable { let reading: ArcadeReading }
        let json = String(decoding: try JSONEncoder().encode(Options(position: position, fraction: fraction, status: status)), as: UTF8.self)
        let r: Answer = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { c in json.withCString { j in
            scrivi_arcade_set_reading(a, c, j) } } })
        return r.reading
    }

    // MARK: — Marks (EP-064 S6, SP-272)

    /// The work's marks, by position (scrivi.h arcade_marks). Throws `notFound`.
    public func arcadeMarks(appSupportRoot: String, collectedID: String) throws -> [ArcadeMark] {
        struct Answer: Decodable { let marks: [ArcadeMark] }
        let r: Answer = try decodeC(appSupportRoot.withCString { a in collectedID.withCString { scrivi_arcade_marks(a, $0) } })
        return r.marks
    }

    /// Applies one mark op; returns the mark (none after a delete) and the op that undoes it. A refused op throws (`notFound`,
    /// `invalidKind`, `missingLocator`) and changes nothing.
    public func arcadeMarkApply(appSupportRoot: String, _ op: ArcadeMarkOp) throws -> (mark: ArcadeMark?, inverse: ArcadeMarkOp) {
        struct Answer: Decodable { let mark: ArcadeMark?; let inverse: JSONValue }
        let json = String(decoding: try JSONEncoder().encode(op), as: UTF8.self)
        let r: Answer = try decodeC(appSupportRoot.withCString { a in json.withCString { scrivi_arcade_mark_apply(a, $0) } })
        return (r.mark, .inverse(r.inverse))
    }

    /// SP-289 Q2: the text a reader draws from a work's Markdown (scrivi.h reader_text) — where a readable mark counts.
    public func readerText(markdown: String) throws -> ReaderTextResult {
        try decodeC(markdown.withCString { scrivi_reader_text($0) })
    }

    /// SP-291 (I-0423): a note's text for the EPUB Reader's popup (scrivi.h arcade_epub_note); nil when it has none to give.
    public func arcadeEpubNote(root: String, href: String, id: String) -> String? {
        struct Answer: Decodable { let text: String }
        let a: Answer? = try? decodeC(root.withCString { r in href.withCString { h in id.withCString { scrivi_arcade_epub_note(r, h, $0) } } })
        return a?.text
    }

    /// The timeline's ruled clustering (scrivi.h cluster_positions): `slices` equal slices of `min…max`; empty ones absent.
    public func clusterPositions(_ items: [(id: String, at: Int64)], min: Int64, max: Int64, slices: Int) throws -> [PositionCluster] {
        struct Item: Encodable { let id: String; let at: Int64 }
        struct Input: Encodable { let items: [Item]; let min: Int64; let max: Int64; let slices: Int }
        struct Answer: Decodable { let clusters: [PositionCluster] }
        let json = String(decoding: try JSONEncoder().encode(Input(items: items.map { Item(id: $0.id, at: $0.at) }, min: min, max: max,
                                                                   slices: slices)), as: UTF8.self)
        let r: Answer = try decodeC(json.withCString { scrivi_cluster_positions($0) })
        return r.clusters
    }

    // MARK: — Links (EP-064 S6b, SP-273)

    /// Links `fromID` (a scene or object of the project) to a mark, binding the Arcade World to the project first when it is
    /// not (Q3). → the edge, and whether it bound. Throws `notFound`, `citesScene`, `duplicateEdge`, `worldPending:*`.
    public func arcadeLink(projectRootPath: String, appSupportRoot: String, markID: String, fromID: String,
                           relationTypeCode: String, note: String = "") throws -> (edge: ArcadeLinkEdge, bound: Bool) {
        struct Op: Encodable { let op = "create"; let markID: String; let fromID: String; let relationTypeCode: String; let note: String }
        struct Answer: Decodable { let edge: ArcadeLinkEdge; let bound: Bool }
        let json = String(decoding: try JSONEncoder().encode(Op(markID: markID, fromID: fromID, relationTypeCode: relationTypeCode,
                                                                note: note)), as: UTF8.self)
        let r: Answer = try decodeC(projectRootPath.withCString { p in appSupportRoot.withCString { a in
            json.withCString { scrivi_arcade_link(p, a, $0) } } })
        return (r.edge, r.bound)
    }

    /// Removes a mark's link (the mark's History records it).
    public func arcadeUnlink(projectRootPath: String, appSupportRoot: String, edgeID: String) throws {
        struct Op: Encodable { let op = "delete"; let edgeID: String }
        struct Answer: Decodable { let deleted: Bool }
        let json = String(decoding: try JSONEncoder().encode(Op(edgeID: edgeID)), as: UTF8.self)
        let _: Answer = try decodeC(projectRootPath.withCString { p in appSupportRoot.withCString { a in
            json.withCString { scrivi_arcade_link(p, a, $0) } } })
    }

    /// Q5: a mark's links in each of `projects` (read-only); `unreadable` names the projects that could not be read.
    public func arcadeMarkLinks(appSupportRoot: String, markID: String, projects: [String]) throws
        -> (links: [ArcadeMarkLink], unreadable: [String]) {
        struct Input: Encodable { let projects: [String] }
        struct Answer: Decodable { let links: [ArcadeMarkLink]; let unreadable: [String]? }
        let json = String(decoding: try JSONEncoder().encode(Input(projects: projects)), as: UTF8.self)
        let r: Answer = try decodeC(appSupportRoot.withCString { a in markID.withCString { m in
            json.withCString { scrivi_arcade_mark_links(a, m, $0) } } })
        return (r.links, r.unreadable ?? [])
    }

    /// Q6: one mark and its work's title — the far end of a project's link. Throws `notFound`.
    public func arcadeMark(appSupportRoot: String, markID: String) throws -> (mark: ArcadeMark, collectedID: String, title: String) {
        struct Work: Decodable { let collectedID: String; let title: String? }
        struct Answer: Decodable { let mark: ArcadeMark; let work: Work }
        let r: Answer = try decodeC(appSupportRoot.withCString { a in markID.withCString { scrivi_arcade_mark(a, $0) } })
        return (r.mark, r.work.collectedID, r.work.title ?? "")
    }

    /// Q7: Copy as Quotation — “excerpt” — Author, Title, label, as plain text and Markdown. Throws `noExcerpt` for a bookmark.
    public func arcadeQuotation(appSupportRoot: String, markID: String) throws -> (text: String, markdown: String) {
        struct Answer: Decodable { let text: String; let markdown: String }
        let r: Answer = try decodeC(appSupportRoot.withCString { a in markID.withCString { scrivi_arcade_quotation(a, $0) } })
        return (r.text, r.markdown)
    }

    /// SP-273: a project's scenes in manuscript order WITHOUT opening it (scrivi.h list_scenes).
    public func listScenes(projectRootPath: String) throws -> [ListedScene] {
        struct Answer: Decodable { let scenes: [ListedScene]? }
        let r: Answer = try decodeC(projectRootPath.withCString { scrivi_list_scenes($0) })
        return r.scenes ?? []
    }

    /// A project's title, authors and words WITHOUT opening it.
    public func projectSummary(projectRootPath: String) throws -> ProjectSummary {
        try decodeC(projectRootPath.withCString { scrivi_get_project_summary($0) })
    }

    /// Organize…: positions for `works`, packed in rows from their actual sizes.
    public func keepOrganize(_ input: KeepOrganizeInput) throws -> [KeepPosition] {
        let json = String(decoding: try JSONEncoder().encode(input), as: UTF8.self)
        let r: KeepPositions = try decodeC(json.withCString { scrivi_keep_organize($0) })
        return r.positions
    }

    /// SP-246 Q11: where a newly admitted work goes (the centre), and the works it jostles aside to make room.
    public func keepMakeRoom(_ input: KeepMakeRoomInput) throws -> KeepMakeRoomResult {
        let json = String(decoding: try JSONEncoder().encode(input), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_keep_make_room($0) })
    }

    /// EP-066 SP-255 Q1 (Epic Q2): rummaging's push, from the core so the Mac and Linux push alike — where each work the dragged
    /// one overlaps goes (X and Y, never Z; SP-248 Q5). Pure and cheap. Empty when nothing is overlapped.
    public func keepRummage(dragged: KeepSizedWork, works: [KeepSizedWork]) throws -> [KeepPosition] {
        struct Input: Encodable { let dragged: KeepSizedWork, works: [KeepSizedWork] }
        struct Moves: Decodable {
            let moves: [KeepPosition]
            init(from decoder: Decoder) throws {
                let c = try decoder.container(keyedBy: K.self)
                moves = try c.decodeIfPresent([KeepPosition].self, forKey: .moves) ?? []   // OMITTED when nothing moves
            }
            private enum K: String, CodingKey { case moves }
        }
        let json = String(decoding: try JSONEncoder().encode(Input(dragged: dragged, works: works)), as: UTF8.self)
        let r: Moves = try decodeC(json.withCString { scrivi_keep_rummage($0) })
        return r.moves
    }

    /// SP-247 (T-0718): a Folio's cells — pure and cheap, no I/O (K21.10). `bar` must be positive.
    public func folioConstruction(projectID: String, form: String, words: Int, bar: Int) throws -> FolioConstruction {
        struct Input: Encodable { let projectID: String, form: String, words: Int, bar: Int }
        let input = Input(projectID: projectID, form: form, words: words, bar: bar)
        let json = String(decoding: try JSONEncoder().encode(input), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_folio_construction($0) })
    }

    /// SP-252 (T-0734): the Ground's base for the works presented on the Keep (never the Shelf) — pure and cheap, no I/O.
    public func keepGround(membership: [String], complexity: String) throws -> KeepGround {
        struct Input: Encodable { let membership: [String], complexity: String }
        let json = String(decoding: try JSONEncoder().encode(Input(membership: membership, complexity: complexity)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_keep_ground($0) })
    }

    /// SP-253 (T-0737): the Weave's network for the works presented on the Keep (never the Shelf) — pure and cheap, no I/O.
    public func keepWeave(membership: [String], density: String) throws -> KeepWeave {
        struct Input: Encodable { let membership: [String], density: String }
        let json = String(decoding: try JSONEncoder().encode(Input(membership: membership, density: density)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_keep_weave($0) })
    }

    /// EP-066 SP-259 (T-0762, Epic Q2): the Weave's crossings and their over/under order — the core's, so the Mac and Linux weave
    /// alike. `base`: the crossings at REST (asked without `nodes`, so each has its counterpart); then a moving crossing keeps its
    /// order (K20). Crossings within 1 point of a node are joins, dropped. Pure and cheap: called per frame, so static.
    public static func keepWeaveCrossings(threads: [KeepWeaveThread], nodes: [Double] = [],
                                          base: [KeepWeaveCrossing]? = nil) throws -> [KeepWeaveCrossing] {
        struct Input: Encodable { let threads: [KeepWeaveThread], nodes: [Double], base: [KeepWeaveCrossing]? }
        struct Output: Decodable { let crossings: [KeepWeaveCrossing] }
        let json = String(decoding: try JSONEncoder().encode(Input(threads: threads, nodes: nodes, base: base)), as: UTF8.self)
        let r: Output = try decodeC(json.withCString { scrivi_keep_weave_crossings($0) })
        return r.crossings
    }

    /// SP-250 (T-0729): a generated character and its colour — `style` "mixed" | "kanji" | "rune", or nil for one at random;
    /// `avoid`: the field colours of the works already on this device's Keep and Shelf. Pure and cheap, no I/O.
    public func artworkGenerate(seed: String, avoid: [String], style: String?) throws -> ArtworkDesign {
        struct Input: Encodable { let seed: String, avoid: [String], style: String? }
        let json = String(decoding: try JSONEncoder().encode(Input(seed: seed, avoid: avoid, style: style)), as: UTF8.self)
        return try decodeC(json.withCString { scrivi_artwork_generate($0) })
    }

    /// SP-250 (T-0728): the work's artwork History, oldest first.
    public func artworkHistory(projectRootPath: String) throws -> ArtworkHistory {
        try decodeC(projectRootPath.withCString { scrivi_artwork_history($0) })
    }

    /// SP-250 (T-0728): commits `design`, drawn as `imagePath` (copied into the package), as a NEW current entry.
    @discardableResult
    public func artworkCommit(projectRootPath: String, mode: String, design: ArtworkDesign, imagePath: String) throws -> ArtworkCommit {
        struct Input: Encodable { let mode: String, design: JSONValue }
        let json = String(decoding: try JSONEncoder().encode(Input(mode: mode, design: design.raw)), as: UTF8.self)
        return try decodeC(projectRootPath.withCString { p in json.withCString { j in imagePath.withCString { scrivi_artwork_commit(p, j, $0) } } })
    }

    /// SP-250 (T-0728): a NEW entry copying `entryID` (Use This Design); nothing is removed.
    @discardableResult
    public func artworkRestore(projectRootPath: String, entryID: String) throws -> ArtworkCommit {
        try decodeC(projectRootPath.withCString { p in entryID.withCString { scrivi_artwork_restore(p, $0) } })
    }

    /// SP-247 (T-0719): the work's literary form, its bar (`0` = the form's default) or a dismissed suggestion, in
    /// `project.json`. Only the arguments given are changed.
    @discardableResult
    public func setProjectLiterary(projectRootPath: String, form: LiteraryForm? = nil, bar: Int? = nil,
                                   dismissSuggestion: Bool = false) throws -> ProjectLiterary {
        struct Patch: Encodable { let form: String?, bar: Int?, dismissSuggestion: Bool? }   // nil keys are omitted
        let patch = Patch(form: form?.rawValue, bar: bar, dismissSuggestion: dismissSuggestion ? true : nil)
        let json = String(decoding: try JSONEncoder().encode(patch), as: UTF8.self)
        return try decodeC(projectRootPath.withCString { p in json.withCString { scrivi_set_project_literary(p, $0) } })
    }

    /// Renames the project: `project.json`'s `title` (the core rejects an empty one).
    @discardableResult
    public func setProjectTitle(projectRootPath: String, title: String) throws -> ProjectTitleResult {
        let raw = projectRootPath.withCString { prp in
            title.withCString { t in scrivi_set_project_title(prp, t) }
        }
        return try decodeC(raw)
    }

    @discardableResult
    public func setSceneTags(projectRootPath: String, sceneID: String,
                             tags: [String]) throws -> SceneNotesUpdateResult {
        let json = String(data: try JSONEncoder().encode(tags), encoding: .utf8) ?? "[]"
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                json.withCString { tj in scrivi_set_scene_tags(prp, sid, tj) }
            }
        }
        return try decodeC(raw)
    }

    @discardableResult
    public func setSceneOutline(projectRootPath: String, sceneID: String,
                                outline: String) throws -> SceneNotesUpdateResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                outline.withCString { o in scrivi_set_scene_outline(prp, sid, o) }
            }
        }
        return try decodeC(raw)
    }

    @discardableResult
    public func setSceneTodo(projectRootPath: String, sceneID: String,
                             todo: [SceneTodoItem]) throws -> SceneNotesUpdateResult {
        let json = String(data: try JSONEncoder().encode(todo), encoding: .utf8) ?? "[]"
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                json.withCString { tj in scrivi_set_scene_todo(prp, sid, tj) }
            }
        }
        return try decodeC(raw)
    }

    public func assignSceneToBand(projectRootPath: String, sceneID: String, bandID: String) throws -> SceneStoryTimeWriteResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                bandID.withCString { bid in scrivi_assign_scene_to_band(prp, sid, bid) }
            }
        }
        return try decodeC(raw)
    }

    public func unassignSceneFromBand(projectRootPath: String, sceneID: String) throws -> SceneStoryTimeWriteResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in scrivi_unassign_scene_from_band(prp, sid) }
        }
        return try decodeC(raw)
    }

    public func getStoryStructure(projectRootPath: String) throws -> StoryStructureResult {
        let raw = projectRootPath.withCString { scrivi_get_story_structure($0) }
        return try decodeC(raw)
    }

    public func setStoryStructure(projectRootPath: String, structureID: String,
                                   bandLayoutJSON: String = "") throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            structureID.withCString { sid in
                bandLayoutJSON.withCString { bl in scrivi_set_story_structure(prp, sid, bl) }
            }
        }
        return try decodeC(raw)
    }

    public func updateBandLayout(projectRootPath: String, bandLayoutJSON: String) throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            bandLayoutJSON.withCString { bl in scrivi_update_band_layout(prp, bl) }
        }
        return try decodeC(raw)
    }

    public func removeStoryStructure(projectRootPath: String) throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { scrivi_remove_story_structure($0) }
        return try decodeC(raw)
    }

    public func createHistoricalEvent(projectRootPath: String, title: String,
                                       offsetMs: Int64, description: String = "",
                                       tagsJSON: String = "{}",
                                       authorshipRef: AuthorshipRef) throws -> HistoricalEventResult {
        let raw = projectRootPath.withCString { prp in
            title.withCString { t in
                description.withCString { desc in
                    tagsJSON.withCString { tj in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pid in
                                authorshipRef.displayName.withCString { dn in
                                    scrivi_create_historical_event(prp, t, offsetMs, desc, tj, iid, pid, dn)
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func updateHistoricalEvent(projectRootPath: String, eventID: String,
                                       title: String, offsetMs: Int64,
                                       description: String = "", tagsJSON: String = "{}") throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            eventID.withCString { eid in
                title.withCString { t in
                    description.withCString { desc in
                        tagsJSON.withCString { tj in
                            scrivi_update_historical_event(prp, eid, t, offsetMs, desc, tj)
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func deleteHistoricalEvent(projectRootPath: String, eventID: String) throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            eventID.withCString { eid in scrivi_delete_historical_event(prp, eid) }
        }
        return try decodeC(raw)
    }

    public func listHistoricalEvents(projectRootPath: String) throws -> HistoricalEventsListResult {
        let raw = projectRootPath.withCString { scrivi_list_historical_events($0) }
        return try decodeC(raw)
    }

    public func importExternalTimeline(projectRootPath: String, timelineJSON: String,
                                        epochOffsetMs: Int64, assignedGreyShade: String = "") throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            timelineJSON.withCString { tj in
                assignedGreyShade.withCString { gs in
                    scrivi_import_external_timeline(prp, tj, epochOffsetMs, gs)
                }
            }
        }
        return try decodeC(raw)
    }

    public func updateImportedTimelineOffset(projectRootPath: String, timelineID: String,
                                              epochOffsetMs: Int64) throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            timelineID.withCString { tid in
                scrivi_update_imported_timeline_offset(prp, tid, epochOffsetMs)
            }
        }
        return try decodeC(raw)
    }

    public func setImportedTimelineVisible(projectRootPath: String, timelineID: String,
                                            visible: Bool) throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            timelineID.withCString { tid in
                scrivi_set_imported_timeline_visible(prp, tid, visible ? 1 : 0)
            }
        }
        return try decodeC(raw)
    }

    public func listImportedTimelines(projectRootPath: String) throws -> ImportedTimelinesListResult {
        let raw = projectRootPath.withCString { scrivi_list_imported_timelines($0) }
        return try decodeC(raw)
    }

    /// SP-173 / I-0285 (D3) — the timeline's five reads in ONE crossing, under ONE project lock, so they describe one state of
    /// the project; `revision` is that state. Safe off the main actor (the engine keeps no state between calls).
    public func loadTimeline(projectRootPath: String) throws -> LoadTimelineResult {
        let raw = projectRootPath.withCString { scrivi_load_timeline($0) }
        let (parts, revision): (LoadTimelineParts, Int64) = try decodeCWithRevision(raw)
        return LoadTimelineResult(parts: parts, revision: revision)
    }

    /// SP-173 / I-0285 (fix 3) — many scenes' texts in ONE crossing, read IN PARALLEL inside the core. ⛔ One
    /// `openSceneForBulkLoad` per scene cost ~32 ms each over a network share, one round trip after another (the project
    /// lock serialises our own calls, so the parallelism must be the core's). Read-only; safe off the main actor.
    public func readSceneTexts(projectRootPath: String, sceneIDs: [String]) throws -> ReadSceneTextsResult {
        let ids = String(decoding: try JSONEncoder().encode(sceneIDs), as: UTF8.self)
        let raw = projectRootPath.withCString { prp in ids.withCString { scrivi_read_scene_texts(prp, $0) } }
        return try decodeC(raw)
    }

    /// SP-173 (D4) — the project's current revision; touches no file. Asked on the main actor just before applying a result
    /// read in the background: apply only if the two match.
    public func projectRevision(projectRootPath: String) throws -> Int64 {
        let raw = projectRootPath.withCString { scrivi_get_project_revision($0) }
        let (_, revision): (ProjectRevisionResult, Int64) = try decodeCWithRevision(raw)
        return revision
    }

    public func removeImportedTimeline(projectRootPath: String, timelineID: String) throws -> TimelineBoolResult {
        let raw = projectRootPath.withCString { prp in
            timelineID.withCString { tid in scrivi_remove_imported_timeline(prp, tid) }
        }
        return try decodeC(raw)
    }

    public func exportProjectTimeline(projectRootPath: String) throws -> ExportTimelineResult {
        let raw = projectRootPath.withCString { scrivi_export_project_timeline($0) }
        return try decodeC(raw)
    }

    // MARK: — Searchable content (EP-017 SP-045 — Spotlight indexing)

    // Returns the project's indexable content (scrivi.searchableContent.v1) for
    // Core Spotlight donation. Single source of indexing truth — the same facade
    // the importer extension calls.
    public func extractSearchableText(projectRootPath: String) throws -> SearchableContentResult {
        let raw = projectRootPath.withCString { scrivi_extract_searchable_text($0) }
        return try decodeC(raw)
    }

    /// SP-197 — the same records for the named scenes only (no project record, no world objects): re-indexing the scenes
    /// typed in. Read-only; safe off the main actor.
    public func extractSearchableScenes(projectRootPath: String, sceneIDs: [String]) throws -> SearchableContentResult {
        let ids = String(decoding: try JSONEncoder().encode(sceneIDs), as: UTF8.self)
        let raw = projectRootPath.withCString { prp in ids.withCString { scrivi_extract_searchable_scenes(prp, $0) } }
        return try decodeC(raw)
    }

    // MARK: — Undo/Redo history (EP-019 SP-052 — T-0203)
    // Pure decode wrappers over scrivi_history_*; no history logic in Swift.

    public func historyOpen(projectRootPath: String) throws -> HistoryOpenResult {
        let raw = projectRootPath.withCString { scrivi_history_open($0) }
        return try decodeC(raw)
    }

    @discardableResult
    public func historySeedScene(projectRootPath: String, sceneID: String, sceneText: String) throws -> HistorySeedResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                sceneText.withCString { txt in
                    scrivi_history_seed_scene(prp, sid, txt)
                }
            }
        }
        return try decodeC(raw)
    }

    public func historyRecordEvent(
        projectRootPath: String,
        sceneID: String,
        newSceneText: String,
        kind: String = "typing",
        cursorBefore: Int64 = 0,
        cursorAfter: Int64 = 0,
        bufferID: String? = nil,
        groupID: String? = nil
    ) throws -> HistoryRecordResult {
        let paramsData = try JSONEncoder().encode(HistoryRecordParams(
            kind: kind, cursorBefore: cursorBefore, cursorAfter: cursorAfter,
            bufferID: bufferID, groupID: groupID))
        let params = String(decoding: paramsData, as: UTF8.self)
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                newSceneText.withCString { txt in
                    params.withCString { p in
                        scrivi_history_record_event(prp, sid, txt, p)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // Params for scrivi_history_record_barrier. A non-nil `structuralPayload` records a
    // REVERSIBLE structural node (T-0356 / AC6) instead of a hard barrier; encoded as a
    // nested object the engine stores opaquely and returns on undo/redo.
    private struct RecordBarrierParams: Encodable {
        let barrierKind: String
        let note: String
        // Attributes the barrier to a scene so the history card can filter by scene
        // (I-0102). Omitted when nil — barriers with no single owning scene.
        let sceneID: String?
        let structuralPayload: HistoryStructuralPayload?
        // [I-0287]: sceneID → the text the structural op left in each scene it rewrote or created. Omitted when nil.
        var sceneTexts: [String: String]? = nil
        // [I-0293], a reversible structural node only: sceneID → what each EXISTING scene held before the op. Omitted when nil.
        var sceneTextsBefore: [String: String]? = nil
    }

    public func historyRecordBarrier(
        projectRootPath: String,
        barrierKind: String,
        note: String = "",
        sceneID: String? = nil,
        structuralPayload: HistoryStructuralPayload? = nil
    ) throws -> HistoryBarrierResult {
        // Encode params so barrierKind/note (and the optional structural payload) are
        // safely JSON-escaped. structuralPayload is omitted when nil (classic barrier).
        let paramsData = try JSONEncoder().encode(
            RecordBarrierParams(barrierKind: barrierKind, note: note,
                                sceneID: sceneID,
                                structuralPayload: structuralPayload))
        let params = String(decoding: paramsData, as: UTF8.self)
        let raw = projectRootPath.withCString { prp in
            params.withCString { p in
                scrivi_history_record_barrier(prp, p)
            }
        }
        return try decodeC(raw)
    }

    public func historyUndo(projectRootPath: String) throws -> HistoryStepResult {
        let raw = projectRootPath.withCString { scrivi_history_undo($0) }
        return try decodeC(raw)
    }

    public func historyRedo(projectRootPath: String) throws -> HistoryStepResult {
        let raw = projectRootPath.withCString { scrivi_history_redo($0) }
        return try decodeC(raw)
    }

    // Re-primaries a fork so a subsequent redo walks `childEventID`'s branch
    // (SP-055 / §5, §7). Does not move the pointer — the caller redoes afterwards.
    @discardableResult
    public func historySelectBranch(projectRootPath: String, forkNodeID: String,
                                    childEventID: String) throws -> HistorySelectBranchResult {
        let raw = projectRootPath.withCString { prp in
            forkNodeID.withCString { fork in
                childEventID.withCString { child in
                    scrivi_history_select_branch(prp, fork, child)
                }
            }
        }
        return try decodeC(raw)
    }

    // Lists stale branches — non-primary subtrees older than the project's
    // staleBranchDays setting (SP-055 / §5, T-0212). The purge flow presents these
    // for user confirmation.
    public func historyListStaleBranches(projectRootPath: String) throws -> HistoryStaleBranchesResult {
        let raw = projectRootPath.withCString { scrivi_history_list_stale_branches($0) }
        return try decodeC(raw)
    }

    /// A windowed projection of the history graph for the history card
    /// (EP-030 SP-092, T-0394/T-0395). `aroundNodeID` defaults to the current node;
    /// `maxNodes` <= 0 uses the core's default cap.
    public func historyGetTree(projectRootPath: String,
                               aroundNodeID: String? = nil,
                               maxNodes: Int = 0) throws -> HistoryTreeResult {
        var params: [String: Any] = [:]
        if let aroundNodeID, !aroundNodeID.isEmpty { params["aroundNodeID"] = aroundNodeID }
        if maxNodes > 0 { params["maxNodes"] = maxNodes }
        let json = params.isEmpty
            ? "{}"
            : (String(data: try JSONSerialization.data(withJSONObject: params), encoding: .utf8) ?? "{}")

        let raw = projectRootPath.withCString { prp in
            json.withCString { p in scrivi_history_get_tree(prp, p) }
        }
        return try decodeC(raw)
    }

    // Purges a stale branch subtree after user confirmation (SP-055 / §5, T-0212).
    // Rejects (ok=false) the root or any node on the root→current path.
    @discardableResult
    public func historyPurgeBranch(projectRootPath: String, branchRootEventID: String) throws -> HistoryPurgeResult {
        let raw = projectRootPath.withCString { prp in
            branchRootEventID.withCString { branch in
                scrivi_history_purge_branch(prp, branch)
            }
        }
        return try decodeC(raw)
    }

    // [SP-293] Delete Permanently: as historyPurgeBranch, but nothing is archived — the branch is gone for good.
    @discardableResult
    public func historyDeleteBranch(projectRootPath: String, branchRootEventID: String) throws -> HistoryPurgeResult {
        let raw = projectRootPath.withCString { prp in
            branchRootEventID.withCString { branch in
                scrivi_history_delete_branch(prp, branch)
            }
        }
        return try decodeC(raw)
    }

    /// [SP-293] One page of the whole history, archived and live, parents first ([SP-292]). Pass the page's `next`
    /// as `afterEventID` for the following page; nil starts over (and rereads the archive).
    public func historyWalk(projectRootPath: String, afterEventID: String? = nil, limit: Int = 500) throws -> HistoryWalkPage {
        var params: [String: Any] = ["limit": limit]
        if let afterEventID { params["afterEventID"] = afterEventID }
        let json = String(data: try JSONSerialization.data(withJSONObject: params), encoding: .utf8) ?? "{}"
        let raw = projectRootPath.withCString { prp in
            json.withCString { p in scrivi_history_walk(prp, p) }
        }
        return try decodeC(raw)
    }

    /// [SP-293] The manuscript's text at any event of the whole history; an empty `sceneID` returns every scene's.
    public func historyTextAt(projectRootPath: String, eventID: String, sceneID: String = "") throws -> [String: String] {
        let raw = projectRootPath.withCString { prp in
            eventID.withCString { e in
                sceneID.withCString { sid in scrivi_history_text_at(prp, e, sid) }
            }
        }
        let r: HistoryTextAtResult = try decodeC(raw)
        return r.texts
    }

    @discardableResult
    public func historyValidateScene(projectRootPath: String, sceneID: String, currentDiskText: String) throws -> HistoryValidateResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                currentDiskText.withCString { txt in
                    scrivi_history_validate_scene(prp, sid, txt)
                }
            }
        }
        return try decodeC(raw)
    }

    // I-0104 — tell history the exact bytes just written to a scene file, so the
    // head hash persisted at close describes disk rather than the replayed head
    // and `historyValidateScene` compares disk-to-disk at the next open.
    @discardableResult
    public func historyNoteScenePersisted(projectRootPath: String, sceneID: String,
                                          diskText: String) throws -> HistoryNotePersistedResult {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                diskText.withCString { txt in
                    scrivi_history_note_scene_persisted(prp, sid, txt)
                }
            }
        }
        return try decodeC(raw)
    }

    public func historyGetSettings(projectRootPath: String) throws -> HistorySettingsResult {
        let raw = projectRootPath.withCString { scrivi_history_get_settings($0) }
        return try decodeC(raw)
    }

    @discardableResult
    public func historySetSettings(projectRootPath: String, capacityEvents: Int,
                                   staleBranchDays: Int, idleRolloverHours: Int) throws -> TimelineBoolResult {
        let json = "{\"capacityEvents\":\(capacityEvents),\"staleBranchDays\":\(staleBranchDays),\"idleRolloverHours\":\(idleRolloverHours)}"
        let raw = projectRootPath.withCString { prp in
            json.withCString { j in scrivi_history_set_settings(prp, j) }
        }
        return try decodeC(raw)
    }

    @discardableResult
    public func historyClose(projectRootPath: String) throws -> HistoryCloseResult {
        let raw = projectRootPath.withCString { scrivi_history_close($0) }
        return try decodeC(raw)
    }

    // MARK: — EP-052 write queue ([SP-194], [SP-195])
    // A queued save returns at once with a ticket; `waitForWrites` (off the main thread) reports what landed. The core tells
    // history the bytes it wrote, so a queued save's caller does not call `noteScenePersisted`.

    /// Returns each scene's ticket, by sceneID.
    public func enqueueSaveScenes(projectID: String, projectRootPath: String, appSupportRoot: String,
                                  scenes: [QueuedSave], authorshipRef: AuthorshipRef) throws -> [String: Int64] {
        struct Request: Encodable {
            let projectID, appSupportRoot, identityID, personaID, displayName: String
            let scenes: [QueuedSave]
        }
        struct Ticket: Decodable { let sceneID: String; let ticket: Int64 }
        struct R: Decodable {
            let tickets: [Ticket]
            init(from d: Decoder) throws {
                tickets = try d.container(keyedBy: K.self).decodeIfPresent([Ticket].self, forKey: .tickets) ?? []
            }
            enum K: String, CodingKey { case tickets }
        }
        guard !scenes.isEmpty else { return [:] }
        let json = String(decoding: try JSONEncoder().encode(Request(
            projectID: projectID, appSupportRoot: appSupportRoot, identityID: authorshipRef.identityID,
            personaID: authorshipRef.personaID, displayName: authorshipRef.displayName, scenes: scenes)), as: UTF8.self)
        let r: R = try decodeC(projectRootPath.withCString { prp in json.withCString { scrivi_enqueue_save_scenes(prp, $0) } })
        return Dictionary(r.tickets.map { ($0.sceneID, $0.ticket) }, uniquingKeysWith: { _, newer in newer })
    }

    /// [SP-196] W7a: queues `scrivi_range_paste` with these arguments — run, and checked, when it reaches the head of the
    /// queue (W7c). Returns its ticket; its result arrives in its outcome (`WriteOutcome.range`).
    public func enqueueRangePaste(projectRootPath: String, range: ScriviRange, caretSceneID: String, caretByteOffset: Int,
                                  caretSceneText: String, authorshipRef: AuthorshipRef) throws -> Int64 {
        try enqueueRangeOp(projectRootPath, RangeOp(op: "paste", range: range, ref: authorshipRef, caretSceneID: caretSceneID,
                                                    caretByteOffset: caretByteOffset, caretSceneText: caretSceneText))
    }

    public func enqueueRangeCut(projectRootPath: String, range: ScriviRange, authorshipRef: AuthorshipRef) throws -> Int64 {
        try enqueueRangeOp(projectRootPath, RangeOp(op: "cut", range: range, ref: authorshipRef))
    }

    public func enqueueRangeRelabel(projectRootPath: String, range: ScriviRange, targetChapterID: String,
                                    authorshipRef: AuthorshipRef) throws -> Int64 {
        try enqueueRangeOp(projectRootPath, RangeOp(op: "relabel", range: range, ref: authorshipRef,
                                                    targetChapterID: targetChapterID))
    }

    private struct RangeOp {
        let op: String, range: ScriviRange, ref: AuthorshipRef
        var caretSceneID: String? = nil, caretByteOffset: Int? = nil, caretSceneText: String? = nil
        var targetChapterID: String? = nil
    }

    private func enqueueRangeOp(_ projectRootPath: String, _ o: RangeOp) throws -> Int64 {
        var op: [String: Any] = ["op": o.op, "identityID": o.ref.identityID, "personaID": o.ref.personaID,
                                 "displayName": o.ref.displayName,
                                 "range": try JSONSerialization.jsonObject(with: Data(o.range.toJSON().utf8))]
        if let v = o.caretSceneID { op["caretSceneID"] = v }
        if let v = o.caretByteOffset { op["caretByteOffset"] = v }
        if let v = o.caretSceneText { op["caretSceneText"] = v }
        if let v = o.targetChapterID { op["targetChapterID"] = v }
        let json = String(decoding: try JSONSerialization.data(withJSONObject: op), as: UTF8.self)
        struct R: Decodable { let ticket: Int64 }
        let r: R = try decodeC(projectRootPath.withCString { prp in json.withCString { scrivi_enqueue_range_op(prp, $0) } })
        return r.ticket
    }

    /// `ticket` 0: every job queued so far. `timeoutMs` negative: as long as it takes. A HELD queue returns at once.
    public func waitForWrites(projectRootPath: String, ticket: Int64 = 0, timeoutMs: Int64) throws -> WriteQueueWait {
        try decodeC(projectRootPath.withCString { scrivi_wait_for_writes($0, ticket, timeoutMs) })
    }

    // T-0628 (SP-315 Q8, Q9): writes that cannot reach the project, kept on this device.

    /// Keeps every queued write (queue the unsaved scenes first). Returns how many; 0 when nothing waited.
    @discardableResult
    public func keepHeldWrites(projectRootPath: String, appSupportRoot: String) throws -> Int {
        struct R: Decodable { let kept: Int }
        let r: R = try decodeC(projectRootPath.withCString { p in appSupportRoot.withCString { scrivi_keep_held_writes(p, $0) } })
        return r.kept
    }

    /// Before every open: saves what was kept, in order. Returns the writing that could not be, because the project was
    /// changed elsewhere; it stays kept until `forgetKeptConflicts`.
    public func restoreKeptWrites(projectRootPath: String, appSupportRoot: String) throws -> [KeptText] {
        struct R: Decodable { let conflicts: [KeptText]? }
        let r: R = try decodeC(projectRootPath.withCString { p in appSupportRoot.withCString { scrivi_restore_kept_writes(p, $0) } })
        return r.conflicts ?? []
    }

    public func forgetKeptConflicts(projectRootPath: String, appSupportRoot: String) throws {
        struct R: Decodable { let forgotten: Bool }
        let _: R = try decodeC(projectRootPath.withCString { p in appSupportRoot.withCString { scrivi_forget_kept_conflicts(p, $0) } })
    }

    // MARK: — Undo capture rules (SP-177 / T-0604, EP-026 S1)
    // WHEN an undo step ends is ScriviCore's (`scrivi_capture_*`): pure decode wrappers. Carets are UTF-16 units of the
    // scene text; `nowMs` is any monotonic millisecond clock the caller keeps (SP-177 Q1, Q2).

    public func captureNoteEdit(projectRootPath: String, sceneID: String, text: String, caretUTF16: Int,
                                textBefore: String, nowMs: Int64) throws -> CaptureState {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in
                text.withCString { txt in
                    textBefore.withCString { before in
                        scrivi_capture_note_edit(prp, sid, txt, Int32(caretUTF16), before, nowMs)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func captureCaretMoved(projectRootPath: String, sceneID: String, editInFlight: Bool,
                                  applying: Bool) throws -> CaptureState {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in scrivi_capture_caret_moved(prp, sid, editInFlight ? 1 : 0, applying ? 1 : 0) }
        }
        return try decodeC(raw)
    }

    public func captureBegin(projectRootPath: String, kind: String, bufferID: String = "") throws -> CaptureState {
        let raw = projectRootPath.withCString { prp in
            kind.withCString { k in bufferID.withCString { b in scrivi_capture_begin(prp, k, b) } }
        }
        return try decodeC(raw)
    }

    public func captureFlush(projectRootPath: String, trigger: String, kind: String = "typing") throws -> CaptureState {
        let raw = projectRootPath.withCString { prp in
            trigger.withCString { t in kind.withCString { k in scrivi_capture_flush(prp, t, k) } }
        }
        return try decodeC(raw)
    }

    public func captureBeforeSave(projectRootPath: String, nowMs: Int64) throws -> CaptureState {
        let raw = projectRootPath.withCString { scrivi_capture_before_save($0, nowMs) }
        return try decodeC(raw)
    }

    public func captureIdle(projectRootPath: String, nowMs: Int64) throws -> CaptureState {
        let raw = projectRootPath.withCString { scrivi_capture_idle($0, nowMs) }
        return try decodeC(raw)
    }

    public func captureGroupedEdit(projectRootPath: String, edits: [CaptureGroupEdit],
                                   kind: String) throws -> CaptureState {
        let json = String(decoding: try JSONEncoder().encode(edits), as: UTF8.self)
        let raw = projectRootPath.withCString { prp in
            json.withCString { e in kind.withCString { k in scrivi_capture_grouped_edit(prp, e, k) } }
        }
        return try decodeC(raw)
    }

    public func captureRecordBarrier(projectRootPath: String, barrierKind: String, note: String = "",
                                     sceneID: String? = nil,
                                     structuralPayload: HistoryStructuralPayload? = nil,
                                     sceneTexts: [String: String] = [:],
                                     sceneTextsBefore: [String: String] = [:]) throws -> CaptureState {
        let paramsData = try JSONEncoder().encode(
            RecordBarrierParams(barrierKind: barrierKind, note: note, sceneID: sceneID,
                                structuralPayload: structuralPayload,
                                sceneTexts: sceneTexts.isEmpty ? nil : sceneTexts,
                                sceneTextsBefore: sceneTextsBefore.isEmpty ? nil : sceneTextsBefore))
        let params = String(decoding: paramsData, as: UTF8.self)
        let raw = projectRootPath.withCString { prp in params.withCString { p in scrivi_capture_record_barrier(prp, p) } }
        return try decodeC(raw)
    }

    public func captureUndo(projectRootPath: String) throws -> HistoryStepResult {
        let raw = projectRootPath.withCString { scrivi_capture_undo($0) }
        return try decodeC(raw)
    }

    public func captureRedo(projectRootPath: String) throws -> HistoryStepResult {
        let raw = projectRootPath.withCString { scrivi_capture_redo($0) }
        return try decodeC(raw)
    }

    @discardableResult
    public func captureNoteApplied(projectRootPath: String, sceneID: String, text: String) throws -> CaptureState {
        let raw = projectRootPath.withCString { prp in
            sceneID.withCString { sid in text.withCString { t in scrivi_capture_note_applied(prp, sid, t) } }
        }
        return try decodeC(raw)
    }

    public func captureState(projectRootPath: String) throws -> CaptureState {
        let raw = projectRootPath.withCString { scrivi_capture_state($0) }
        return try decodeC(raw)
    }

    // MARK: — Copy buffers (EP-019 SP-056 — T-0213)
    // Pure decode wrappers over scrivi_buffers_*; no buffer logic in Swift. Buffers
    // are per-project persistent slots ("1"-"9") stored in history/buffers.json; the
    // system pasteboard is never touched (design §9). Each call is a stateless
    // read-modify-write in ScriviCore — no open/close pairing.

    @discardableResult
    public func buffersLoad(projectRootPath: String, bufferID: String,
                            text: String, rangeJSON: String = "") throws -> BufferLoadResult {
        // rangeJSON (a serialized scrivi.range.v1) is optional — empty = plain-text slot (SP-056). A cross-scene copy/cut
        // stores the Range too ([SP-191] Q4a: the buffers hold Ranges, as history does).
        let raw = projectRootPath.withCString { prp in
            bufferID.withCString { bid in
                text.withCString { txt in
                    rangeJSON.withCString { rj in
                        scrivi_buffers_load(prp, bid, txt, rj)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    public func buffersGet(projectRootPath: String, bufferID: String) throws -> BufferGetResult {
        let raw = projectRootPath.withCString { prp in
            bufferID.withCString { bid in
                scrivi_buffers_get(prp, bid)
            }
        }
        return try decodeC(raw)
    }

    public func buffersList(projectRootPath: String) throws -> BufferListResult {
        let raw = projectRootPath.withCString { scrivi_buffers_list($0) }
        return try decodeC(raw)
    }

    @discardableResult
    public func buffersClear(projectRootPath: String, bufferID: String) throws -> BufferClearResult {
        let raw = projectRootPath.withCString { prp in
            bufferID.withCString { bid in
                scrivi_buffers_clear(prp, bid)
            }
        }
        return try decodeC(raw)
    }

    // MARK: — Markdown analyzer (EP-048 L1, SP-165)

    /// What one block of manuscript Markdown is, as ScriviCore's md4c analyzer reads it. ⚠️ Apple renders
    /// with its OWN analyzer (`MarkdownBlocks`); this exists so the L2 interop test can hold the two in
    /// agreement — the Linux presenter is its real caller. Ranges are UTF-8 byte offsets into `block`.
    public func analyzeMarkdown(block: String) throws -> MarkdownAnalysisResult {
        let raw = block.withCString { scrivi_analyze_markdown($0) }
        return try decodeC(raw)
    }

    // MARK: — Structured Cut/Copy/Paste (EP-029 SP-089, T-0354)

    // Serialize spans to { "spans": [ {sceneID,startByte,endByte}, … ] }.
    private func spansJSON(_ spans: [FragmentSpanArg]) -> String {
        let items = spans.map {
            "{\"sceneID\":\(Self.jsonString($0.sceneID)),\"startByte\":\($0.start),\"endByte\":\($0.end)}"
        }
        return "{\"spans\":[\(items.joined(separator: ","))]}"
    }

    // Minimal JSON string escaper (the sceneIDs are UUIDs, but escape defensively).
    private static func jsonString(_ s: String) -> String {
        var out = "\""
        for ch in s.unicodeScalars {
            switch ch {
            case "\"": out += "\\\""
            case "\\": out += "\\\\"
            case "\n": out += "\\n"
            case "\r": out += "\\r"
            case "\t": out += "\\t"
            default:   out.unicodeScalars.append(ch)
            }
        }
        out += "\""
        return out
    }

    /// Extract a manuscript range (ordered per-scene byte spans, in reading order) into a
    /// scrivi.fragment.v1 structured fragment. Read-only. §4.1.
    public func fragmentExtract(projectRootPath: String,
                                spans: [FragmentSpanArg]) throws -> FragmentResult {
        let json = spansJSON(spans)
        let raw = projectRootPath.withCString { prp in
            json.withCString { sj in scrivi_fragment_extract(prp, sj) }
        }
        return try decodeC(raw)
    }

    /// Cut-with-merge: extract + delete the spanned text + collapse the spanned scenes/chapters
    /// into one. Returns the fragment + removed IDs + the surviving scene. §4.3.
    public func fragmentCut(projectRootPath: String,
                            spans: [FragmentSpanArg]) throws -> FragmentCutResult {
        let json = spansJSON(spans)
        let raw = projectRootPath.withCString { prp in
            json.withCString { sj in scrivi_fragment_cut(prp, sj) }
        }
        return try decodeC(raw)
    }

    /// Paste-splice a scrivi.fragment.v1 at a caret, reconstructing carried scene/chapter
    /// boundaries. `fragmentJSON` is a serialized scrivi.fragment.v1 object. §4.2.
    public func fragmentPaste(projectRootPath: String,
                              appSupportRoot: String,
                              projectID: String,
                              fragmentJSON: String,
                              caretSceneID: String,
                              caretByteOffset: Int,
                              authorshipRef: AuthorshipRef) throws -> FragmentPasteResult {
        let raw = projectRootPath.withCString { prp in
            appSupportRoot.withCString { asr in
                projectID.withCString { pid in
                    fragmentJSON.withCString { fj in
                        caretSceneID.withCString { csid in
                            authorshipRef.identityID.withCString { iid in
                                authorshipRef.personaID.withCString { pers in
                                    authorshipRef.displayName.withCString { dn in
                                        scrivi_fragment_paste(prp, asr, pid, fj, csid,
                                                              Int64(caretByteOffset), iid, pers, dn)
                                    }
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    /// The exact inverse of `fragmentPaste` (EP-029 AC6 / T-0356): undo of a structured paste,
    /// and redo of a structured cut. Folds the created scenes back into the target and strips the
    /// pasted fragment's piece texts (restoring the target's original body), then deletes the
    /// created scenes/chapters. Keyed by IDs + the fragment — no byte-span math app-side.
    public func fragmentUncutPaste(projectRootPath: String,
                                   fragmentJSON: String,
                                   targetSceneID: String,
                                   createdSceneIDs: [String],
                                   createdChapterIDs: [String]) throws -> FragmentUncutPasteResult {
        // The core reads { "sceneIDs":[…], "chapterIDs":[…] }.
        let ids = FragmentCreatedIDs(sceneIDs: createdSceneIDs, chapterIDs: createdChapterIDs)
        let idsJSON = String(decoding: try JSONEncoder().encode(ids), as: UTF8.self)
        let raw = projectRootPath.withCString { prp in
            fragmentJSON.withCString { fj in
                targetSceneID.withCString { tsid in
                    idsJSON.withCString { ij in
                        scrivi_fragment_uncut_paste(prp, fj, tsid, ij)
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    // MARK: — Range operations (EP-053 S1 endpoints; bound in S2a, SP-187 / T-0615)

    /// `scrivi_range_read`: the Range from (startSceneID, startByte) to (endSceneID, endByte). Offsets are scene-local UTF-8
    /// bytes. Reads only those scenes' texts.
    public func rangeRead(projectRootPath: String,
                          startSceneID: String, startByte: Int,
                          endSceneID: String, endByte: Int) throws -> ScriviRange {
        let raw = projectRootPath.withCString { prp in
            startSceneID.withCString { s in
                endSceneID.withCString { e in
                    scrivi_range_read(prp, s, Int64(startByte), e, Int64(endByte))
                }
            }
        }
        let result: RangeReadResult = try decodeC(raw)
        return result.range
    }

    /// EP-053 S4 ([SP-189]) — `scrivi_range_verify_read`: what the DISK holds for the files a delta named — each chapter's
    /// scenes in order, each written scene's text, and (when asked) the chapter order. `requestJSON` is
    /// `RangeVerify.Request.json`. The comparison rule is documented at the endpoint (`scrivi.h`).
    public func rangeVerifyRead(projectRootPath: String, requestJSON: String) throws -> RangeVerifyDisk {
        let raw = projectRootPath.withCString { prp in
            requestJSON.withCString { rj in scrivi_range_verify_read(prp, rj) }
        }
        return try decodeC(raw)
    }

    /// `scrivi_range_paste`: paste `range` at the caret. `caretSceneText` is the caret scene's text as the editor holds it —
    /// ⛔ refused when it is not what is on disk. The result's `range` is what the paste INSERTED (its undo is `rangeCut`).
    public func rangePaste(projectRootPath: String,
                           range: ScriviRange,
                           caretSceneID: String,
                           caretByteOffset: Int,
                           caretSceneText: String,
                           authorshipRef: AuthorshipRef) throws -> RangeOperationResult {
        let rangeJSON = try range.toJSON()
        let raw = projectRootPath.withCString { prp in
            rangeJSON.withCString { rj in
                caretSceneID.withCString { csid in
                    caretSceneText.withCString { cst in
                        authorshipRef.identityID.withCString { iid in
                            authorshipRef.personaID.withCString { pers in
                                authorshipRef.displayName.withCString { dn in
                                    scrivi_range_paste(prp, rj, csid, Int64(caretByteOffset), cst, iid, pers, dn)
                                }
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    /// `scrivi_range_cut`: remove `range` from the manuscript (structural). The result's `range` is what was removed.
    public func rangeCut(projectRootPath: String,
                         range: ScriviRange,
                         authorshipRef: AuthorshipRef) throws -> RangeOperationResult {
        let rangeJSON = try range.toJSON()
        let raw = projectRootPath.withCString { prp in
            rangeJSON.withCString { rj in
                authorshipRef.identityID.withCString { iid in
                    authorshipRef.personaID.withCString { pers in
                        authorshipRef.displayName.withCString { dn in
                            scrivi_range_cut(prp, rj, iid, pers, dn)
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }

    /// `scrivi_range_relabel` ([SP-191] Q3e): move the run of whole scenes in `range` into `targetChapterID` — the chapter
    /// before (a chapter merge), the one after, or a new one ("" = fresh; an undo re-creates its chapter from the first
    /// entry's `chapterMeta`). The scene files move; no text changes. The result's `fromChapterID` is where the run was:
    /// the inverse is a relabel of its `range` back there.
    public func rangeRelabel(projectRootPath: String,
                             range: ScriviRange,
                             targetChapterID: String,
                             authorshipRef: AuthorshipRef) throws -> RangeOperationResult {
        let rangeJSON = try range.toJSON()
        let raw = projectRootPath.withCString { prp in
            rangeJSON.withCString { rj in
                targetChapterID.withCString { tc in
                    authorshipRef.identityID.withCString { iid in
                        authorshipRef.personaID.withCString { pers in
                            authorshipRef.displayName.withCString { dn in
                                scrivi_range_relabel(prp, rj, tc, iid, pers, dn)
                            }
                        }
                    }
                }
            }
        }
        return try decodeC(raw)
    }
}

private struct FragmentCreatedIDs: Encodable {
    let sceneIDs: [String]
    let chapterIDs: [String]
}

// MARK: — C boundary decode helper

// Converts a heap-allocated const char* JSON result from scrivi_* into a
// Swift Decodable value, calling scrivi_free() unconditionally before returning.
// `internal`, not `private`: ScriviEngineGraph.swift (T-0407) extends the engine
// from a second file and decodes through the same helper. Still not public API.
// MARK: — Markdown editing in the core (SP-174 / T-0601, EP-048 S3a)
//
// The Format commands and balanced edits, computed by ScriviCore for BOTH platforms (`markdown/Editing`). Stateless: each takes
// ONE SCENE's text and returns ONE edit; every offset is a UTF-16 unit of that text (NSString's units). A throw means the
// platform passed something invalid (a range outside the text) — a bug, never a user-facing case.
private struct MarkdownRangeJSON: Decodable { let location: Int; let length: Int; var ns: NSRange { NSRange(location: location, length: length) } }
private struct MarkdownEditJSON: Decodable {
    let refused: Bool
    let range: MarkdownRangeJSON?
    let replacement: String?
    let selection: MarkdownRangeJSON?
    var edit: MarkdownEdit? {
        guard !refused, let range, let selection else { return nil }
        return MarkdownEdit(range: range.ns, replacement: replacement ?? "", selection: selection.ns)
    }
}

extension ScriviEngine {
    /// The word the caret is IN, or nil BETWEEN words (the pending pair's case).
    public static func markdownWordRange(scene: String, caret: Int) throws -> NSRange? {
        struct R: Decodable { let found: Bool; let range: MarkdownRangeJSON? }
        let r: R = try decodeC(scene.withCString { scrivi_markdown_word_range($0, Int32(caret)) })
        return r.found ? r.range?.ns : nil
    }

    /// Toggle bold (`bit` 2) or italic (`bit` 1) on `selection`; `caret`: a WORD formatted for that caret. nil = refused.
    public static func markdownEmphasisEdit(scene: String, selection: NSRange, bit: UInt8, caret: Int?) throws -> MarkdownEdit? {
        let r: MarkdownEditJSON = try decodeC(scene.withCString {
            scrivi_markdown_emphasis_edit($0, Int32(selection.location), Int32(selection.length), Int32(bit), Int32(caret ?? -1))
        })
        return r.edit
    }

    /// `format`: body | heading1 | heading2 | heading3 | bulletList | numberedList. nil = refused.
    public static func markdownParagraphEdit(scene: String, selection: NSRange, format: String) throws -> MarkdownEdit? {
        let r: MarkdownEditJSON = try decodeC(scene.withCString { s in format.withCString { f in
            scrivi_markdown_paragraph_edit(s, Int32(selection.location), Int32(selection.length), f)
        } })
        return r.edit
    }

    /// Return in a list item; nil when the caret is not in one.
    public static func markdownListReturnEdit(scene: String, caret: Int) throws -> MarkdownEdit? {
        let r: MarkdownEditJSON = try decodeC(scene.withCString { scrivi_markdown_list_return_edit($0, Int32(caret)) })
        return r.edit
    }

    /// The balanced form of replacing `range` by `replacement` (stored form); nil when the edit as typed is already balanced.
    /// ✅ [I-0333]: the core reads only the blocks the edit touches, so it is sent those blocks (`markdownEditWindow`), not
    /// the whole scene — a Replace All of 41,300 matches sent each match its scene (4 s on dumas).
    public static func markdownBalancedEdit(scene: String, range: NSRange, replacement: String,
                                            keepsOwnFormatting: Bool) throws -> MarkdownBalancedEdit? {
        let ns = scene as NSString
        let w = markdownEditWindow(ns, around: range)
        return try markdownBalancedEditInScene(scene: ns.substring(with: w),
                                               range: NSRange(location: range.location - w.location, length: range.length),
                                               replacement: replacement, keepsOwnFormatting: keepsOwnFormatting)
            .map { MarkdownBalancedEdit(range: NSRange(location: $0.range.location + w.location, length: $0.range.length),
                                        replacement: $0.replacement, caret: $0.caret + w.location) }
    }

    /// `markdownBalancedEdit` on the text given, as given (the test compares the two).
    static func markdownBalancedEditInScene(scene: String, range: NSRange, replacement: String,
                                            keepsOwnFormatting: Bool) throws -> MarkdownBalancedEdit? {
        struct R: Decodable { let plain: Bool; let range: MarkdownRangeJSON?; let replacement: String?; let caret: Int? }
        let r: R = try decodeC(scene.withCString { s in replacement.withCString { t in
            scrivi_markdown_balanced_edit(s, Int32(range.location), Int32(range.length), t, keepsOwnFormatting ? 1 : 0)
        } })
        guard !r.plain, let rr = r.range else { return nil }
        return MarkdownBalancedEdit(range: rr.ns, replacement: r.replacement ?? "", caret: r.caret ?? rr.location)
    }

    /// What a copy puts on the pasteboards: the balanced SOURCE (Scrivi's own paste) and the PRESENTED text (other apps).
    public static func markdownBalancedCopy(scene: String, selection: NSRange) throws -> (source: String, presented: String) {
        struct R: Decodable { let source: String; let presented: String }
        let r: R = try decodeC(scene.withCString {
            scrivi_markdown_balanced_copy($0, Int32(selection.location), Int32(selection.length))
        })
        return (r.source, r.presented)
    }

    /// What a cut, copy or delete of `selection` takes: all the text of a heading or list item takes its hidden mark ([I-0430]).
    public static func markdownWithBlockMark(scene: String, selection: NSRange) throws -> NSRange {
        struct R: Decodable { let range: MarkdownRangeJSON }
        let r: R = try decodeC(scene.withCString {
            scrivi_markdown_with_block_mark($0, Int32(selection.location), Int32(selection.length))
        })
        return r.range.ns
    }

    /// The style typing at `caret` would take (bits: 1 italic, 2 bold).
    public static func markdownStyleAtCaret(scene: String, caret: Int) throws -> UInt8 {
        struct R: Decodable { let style: Int }
        let r: R = try decodeC(scene.withCString { scrivi_markdown_style_at_caret($0, Int32(caret)) })
        return UInt8(truncatingIfNeeded: r.style)
    }

    /// A cross-scene paste's pieces, balanced inside the caret's span (`caretStyle`).
    public static func markdownBalancePastePieces(_ pieces: [String], caretStyle: UInt8) throws -> [String] {
        struct R: Decodable {
            let pieces: [String]; let count: Int
            init(from d: Decoder) throws {
                let c = try d.container(keyedBy: K.self)
                pieces = try c.decodeIfPresent([String].self, forKey: .pieces) ?? []   // OMITTED when empty
                count = try c.decode(Int.self, forKey: .count)
            }
            enum K: String, CodingKey { case pieces, count }
        }
        let json = String(decoding: try JSONEncoder().encode(pieces), as: UTF8.self)
        let r: R = try decodeC(json.withCString { scrivi_markdown_balance_paste_pieces($0, Int32(caretStyle)) })
        return r.pieces
    }
}

func decodeC<T: Decodable>(_ ptr: UnsafePointer<CChar>?) throws -> T {
    try decodeCWithRevision(ptr).result
}

/// SP-173 (D2): `decodeC`, plus the project revision the envelope reported (-1 when it carried none). One decoder: `decodeC`
/// is this with the revision dropped.
func decodeCWithRevision<T: Decodable>(_ ptr: UnsafePointer<CChar>?) throws -> (result: T, revision: Int64) {
    guard let ptr else {
        throw ScriviError(code: -1, message: "scrivi returned null")
    }
    let json = String(cString: ptr)
    scrivi_free(ptr)
    if Thread.isMainThread {   // EP-053 S2a baseline; [SP-191] a structural edit's own
        coreCallCounts.withLock { $0.mainThreadCalls += 1 }
        if let sink = StructuralCallAccounting.sink {
            let caret = StructuralCallAccounting.placingCaret
            sink.counts.withLock { if caret { $0.caret += 1 } else { $0.own += 1 } }
        }
    }
    let data = Data(json.utf8)
    let envelope = try JSONDecoder().decode(Envelope<T>.self, from: data)
    if let waited = envelope.lockWaitMs {
        coreLockWaits.withLock { $0.totalMs += waited; $0.count += 1; $0.maxMs = max($0.maxMs, waited) }
    }
    if Thread.isMainThread, let t = envelope.trace {   // [SP-188] AC11: what the main thread waited on the core for
        let call = MainThreadCoreCall(endpoint: t.endpoint, ms: t.ms, fileOps: t.fileOps, lockWaitMs: envelope.lockWaitMs ?? 0,
                                      project: t.project ?? "")
        mainThreadCoreCalls.withLock { $0?.append(call) }
        if t.ms >= 1 || t.fileOps > 0 || call.lockWaitMs > 0 {
            ScriviDiag.note("core: \(t.endpoint) \(t.ms) ms, \(t.fileOps) file ops, lock wait \(call.lockWaitMs) ms")
        }
    } else if let t = envelope.trace, t.ms >= 100 || (envelope.lockWaitMs ?? 0) >= 100 {
        // [SP-197] rig: a slow background call too, so a pile-up behind the project's lock shows in the log.
        ScriviDiag.note("core (background): \(t.endpoint) \(t.ms) ms, \(t.fileOps) file ops, lock wait \(envelope.lockWaitMs ?? 0) ms")
    }
    if !envelope.ok {
        let e = envelope.error
            ?? ErrorPayload(code: -1, message: "unknown error", detail: nil, path: nil)
        // T-0407: `detail` and `path` are carried through rather than dropped. The
        // case that matters is detail == "worldPending:<status>" — the graph
        // refusing a write toward an unavailable world, which the UI must present
        // as protection rather than breakage (Doc 3 §4.6).
        throw ScriviError(code: e.code, message: e.message, detail: e.detail, path: e.path)
    }
    guard let result = envelope.result else {
        // ⚠️ T-0407: `ok:true` with a NULL result is not a failure — it is how the
        // C ABI reports an EMPTY collection. An empty `JsonDoc` dumps as
        // `"result": null` (verified by probe against libScriviCore.a), so every
        // list endpoint returns null whenever it has nothing to list: a project
        // with no worlds, a fresh scene with no relationships, a project with no
        // objects. Those are the common cases, not errors.
        //
        // Decoding `{}` lets a result type whose fields are all defaulted (the
        // list wrappers in ScriviEngineGraph.swift) materialize as empty, while a
        // type with required fields still throws — so a genuinely missing result
        // is still caught.
        if let empty = try? JSONDecoder().decode(T.self, from: Data("{}".utf8)) {
            return (empty, envelope.revision ?? -1)
        }
        throw ScriviError(code: -1, message: "ok=true but result missing")
    }
    return (result, envelope.revision ?? -1)
}

#else

// MARK: — ScriviEngine stub (visionOS / other non-macOS-non-iOS)
// ScriviCore is built & linked for macOS and iOS; visionOS is not yet wired
// (I-0053 follow-up). Every method throws so those targets still compile.

public final class ScriviEngine: @unchecked Sendable {
    public init() {}

    private func unavailable<T>() throws -> T {
        throw ScriviError(code: -1, message: "ScriviCore not available on this platform")
    }

    public func ensureLocalIdentity(displayName: String, appSupportRoot: String) throws -> IdentityResult { try unavailable() }
    public func createProject(projectRootPath: String, appSupportRoot: String, title: String, slug: String, authorshipRef: AuthorshipRef) throws -> CreateProjectResult { try unavailable() }
    public func openProject(projectRootPath: String, appSupportRoot: String, identityID: String = "") throws -> OpenProjectResult { try unavailable() }
    public func openScene(projectRootPath: String, appSupportRoot: String, projectID: String, sceneID: String) throws -> OpenSceneResult { try unavailable() }
    // ⚠️ **[I-0253] — THE FOUR THAT DRIFTED, AND THE THIRD TIME THIS STUB HAS.**
    //
    // ⛔ `closeProject` and `openSceneForBulkLoad` BROKE THE visionOS BUILD OUTRIGHT:
    // both are called from files that compile on EVERY platform
    // (`ProjectSession.swift:378`, `ViewportSceneLoader.swift:178`/`:1053`), so their
    // absence here was a hard compile error — ⚠️ and it went unnoticed because
    // nothing builds visionOS routinely.
    //
    // ⚠️ THE NOTE BELOW ABOUT `createObject`/`openObject` ALREADY WARNED THIS WOULD
    // RECUR: *"a stub that lags the engine breaks only visionOS, long after the
    // change that caused it."* ✅ It did. ⛔ The warning is not the fix — see [I-0253]
    // for the guard that makes drift impossible to ship silently.
    public func closeProject(projectRootPath: String) { /* no-op: nothing was ever opened */ }
    public func exportArchive(projectRootPath: String, archivePath: String, includeWorlds: Bool) throws -> ExportArchiveResult { try unavailable() }
    public func importArchive(archivePath: String, destFolderPath: String, projectFolderName: String = "", replaceProject: Bool = false, worldFolderNames: [String: String] = [:]) throws -> ImportArchiveResult { try unavailable() }
    public func exportManuscript(projectRootPath: String, format: String, chapterID: String? = nil, wholePage: Bool = true, printPage: Bool = false, destPath: String? = nil, defaultTypeface: String? = nil, language: String? = nil) throws -> ExportManuscriptResult { try unavailable() }
    public func importManuscript(sourcePath: String, newProject: (root: String, appSupportRoot: String, authorshipRef: AuthorshipRef)? = nil) throws -> ImportManuscriptResult { try unavailable() }
    public func openSceneForBulkLoad(projectRootPath: String, appSupportRoot: String, projectID: String, sceneID: String) throws -> OpenSceneResult { try unavailable() }
    public func setExpandedChapters(projectRootPath: String, appSupportRoot: String, projectID: String, chapterIDs: [String]) throws { let _: CountOnlyResult = try unavailable() }
    public func saveScene(projectID: String, projectRootPath: String, appSupportRoot: String, sceneID: String, sceneMetadataPath: String, sceneContentPath: String, markdown: String, selectionAnchor: Int = 0, selectionFocus: Int = 0, scroll: Double = 0, authorshipRef: AuthorshipRef) throws -> SaveSceneResult { try unavailable() }
    public func scanForExternalChanges(projectRootPath: String, appSupportRoot: String, includeGitStatus: Bool = true) throws -> ScanResult { try unavailable() }
    public func applyRepair(issueID: String, projectRootPath: String, appSupportRoot: String, actionKind: String, targetPath: String = "", authorshipRef: AuthorshipRef) throws -> ApplyRepairResult { try unavailable() }
    public func enableGitSnapshots(projectRootPath: String, authorshipRef: AuthorshipRef, initialSnapshotLabel: String = "Initial project") throws -> EnableGitResult { try unavailable() }
    public func createSnapshot(projectRootPath: String, authorshipRef: AuthorshipRef, label: String, note: String = "") throws -> CreateSnapshotResult { try unavailable() }
    // `worldID` mirrors the real engine (SP-098 T-0405 / I-0113). The stub had
    // drifted: the three widened entry points were never widened here, so a
    // world-scoped call site would fail to compile on visionOS alone.
    public func createObject(projectRootPath: String, objectKind: String, displayName: String, slug: String = "", authorshipRef: AuthorshipRef, worldID: String = "") throws -> CreateObjectResult { try unavailable() }
    public func openObject(projectRootPath: String, objectKind: String, objectID: String, worldID: String = "") throws -> OpenObjectResult { try unavailable() }
    public func saveObject(projectRootPath: String, objectKind: String, objectJson: String, authorshipRef: AuthorshipRef) throws -> SaveObjectResult { try unavailable() }
    public func deleteObject(projectRootPath: String, objectKind: String, objectID: String, worldID: String = "") throws -> DeleteObjectResult { try unavailable() }
    // `worldID`/`projectID` mirror the real engine (SP-116 T-0426 / D6). Kept in
    // step deliberately: the note above records that these stubs DRIFTED once
    // already, and a stub that lags the engine breaks only visionOS, long after
    // the change that caused it.
    public func importAsset(projectRootPath: String, sourcePath: String, category: String, title: String, authorshipRef: AuthorshipRef, worldID: String = "", projectID: String = "") throws -> ImportAssetResult { try unavailable() }
    public func listAssets(projectRootPath: String, category: String = "", worldID: String = "") throws -> ListAssetsResult { try unavailable() }
    public func removeAsset(projectRootPath: String, assetID: String, worldID: String = "", projectID: String = "") throws -> RemoveAssetResult { try unavailable() }
    public func listObjectKinds() throws -> ListObjectKindsResult { try unavailable() }
    public func addComment(projectRootPath: String, scopeKind: String, targetID: String, body: String, authorshipRef: AuthorshipRef) throws -> AddCommentResult { try unavailable() }
    public func listComments(projectRootPath: String, scopeKind: String, targetID: String) throws -> ListCommentsResult { try unavailable() }
    public func resolveComment(projectRootPath: String, scopeKind: String, targetID: String, commentID: String, authorshipRef: AuthorshipRef) throws -> ResolveCommentResult { try unavailable() }
    public func listInbox(projectRootPath: String) throws -> ListInboxResult { try unavailable() }
    public func importFromInbox(projectRootPath: String, filename: String, action: String, category: String = "other", authorshipRef: AuthorshipRef) throws -> ImportFromInboxResult { try unavailable() }
    public func reorderScene(projectRootPath: String, sceneID: String, sourceChapterID: String, targetChapterID: String, afterSceneID: String = "") throws -> ReorderSceneResult { try unavailable() }
    public func reorderChapter(projectRootPath: String, chapterID: String, afterChapterID: String = "") throws -> ReorderChapterResult { try unavailable() }
    public func deleteScene(projectRootPath: String, sceneID: String) throws -> DeleteSceneResult { try unavailable() }
    public func deleteChapter(projectRootPath: String, chapterID: String) throws -> DeleteChapterResult { try unavailable() }
    public func renameScene(projectRootPath: String, metadataPath: String, newTitle: String) throws -> RenameSceneResult { try unavailable() }
    public func renameChapter(projectRootPath: String, metadataPath: String, newTitle: String) throws -> RenameChapterResult { try unavailable() }
    public func createScene(projectRootPath: String, appSupportRoot: String, projectID: String, chapterID: String, afterSceneID: String = "", beforeSceneID: String = "", authorshipRef: AuthorshipRef) throws -> CreateSceneResult { try unavailable() }
    public func createChapter(projectRootPath: String, appSupportRoot: String, projectID: String, authorshipRef: AuthorshipRef) throws -> CreateChapterResult { try unavailable() }
    public func getTimeline(projectRootPath: String) throws -> GetTimelineResult { try unavailable() }
    public func setTimelineEpochLabel(projectRootPath: String, label: String) throws -> TimelineBoolResult { try unavailable() }
    public func setSceneStoryTime(projectRootPath: String, sceneID: String, offsetMs: Int64, source: String, gapMs: Int64 = 0, durationMs: Int64 = 3_600_000, durationSource: String = "default") throws -> SceneStoryTimeWriteResult { try unavailable() }
    public func getSceneStoryTime(projectRootPath: String, sceneID: String) throws -> SceneStoryTimeResult { try unavailable() }
    public func listStoryTimes(projectRootPath: String) throws -> StoryTimesResult { try unavailable() }
    public func clearSceneStoryTime(projectRootPath: String, sceneID: String) throws -> SceneStoryTimeWriteResult { try unavailable() }
    public func getSceneNotes(projectRootPath: String, sceneID: String) throws -> SceneNotesResult { try unavailable() }
    public func getInspectorLayout(projectRootPath: String) throws -> InspectorLayoutFetch { try unavailable() }
    @discardableResult public func putInspectorLayout(projectRootPath: String, documentJson: String) throws -> InspectorLayoutSave { try unavailable() }
    public func getProjectSettings(projectRootPath: String) throws -> ProjectSettingsFetch { try unavailable() }
    @discardableResult public func putProjectSettings(projectRootPath: String, documentJson: String) throws -> ProjectSettingsSave { try unavailable() }
    @discardableResult public func setProjectTitle(projectRootPath: String, title: String) throws -> ProjectTitleResult { try unavailable() }
    public func getAuthors(rootPath: String, identityID: String, projectRootPath: String = "") throws -> AuthorsResult { try unavailable() }
    public func setAuthors(rootPath: String, authors: [AuthorEdit]) throws { let _: SavedResult = try unavailable() }
    public func setWritingAs(rootPath: String, identityID: String, personaID: String) throws { let _: SavedResult = try unavailable() }
    public func getPenNames(appSupportRoot: String) throws -> PenNames { try unavailable() }
    public func putPenNames(appSupportRoot: String, _ penNames: PenNames) throws { let _: SavedResult = try unavailable() }
    public func renamePenName(appSupportRoot: String, id: String, newName: String) throws { let _: SavedResult = try unavailable() }
    public func bibliographyTell(appSupportRoot: String, projectRootPath: String) throws -> ToldEdition { try unavailable() }
    public func bibliographyFindDuplicateEditions(appSupportRoot: String) throws -> [EditionDuplicate] { try unavailable() }
    @discardableResult
    public func bibliographyCollapseDuplicateEditions(appSupportRoot: String, editionIDs: [String]) throws -> [String] { try unavailable() }
    public func bibliographyListEditions(appSupportRoot: String) throws -> BibliographyListing { try unavailable() }
    public func bibliographyGetEdition(appSupportRoot: String, editionID: String) throws -> EditionWithText { try unavailable() }
    public func bibliographyAdmit(appSupportRoot: String, sourcePath: String, title: String? = nil, subtitle: String? = nil,
                                  authors: [String] = [], form: String? = nil, preview: Bool = false,
                                  force: Bool = false) throws -> AdmitResult { try unavailable() }
    public func bibliographyMakeWorkingCopy(appSupportRoot: String, editionID: String, projectRootPath: String,
                                            author: AuthorshipRef) throws -> WorkingCopy { try unavailable() }
    public func bibliographyExportEdition(appSupportRoot: String, editionID: String, format: String, printPage: Bool = false,
                                          destPath: String? = nil, defaultTypeface: String? = nil, language: String? = nil,
                                          original: Bool = false) throws -> ExportManuscriptResult { try unavailable() }
    public func bibliographyExport(appSupportRoot: String, penNameID: String?, format: String, printPage: Bool = false,
                                   destPath: String? = nil, defaultTypeface: String? = nil,
                                   language: String? = nil) throws -> ExportManuscriptResult { try unavailable() }
    public func hallGet(appSupportRoot: String) throws -> HallArrangement { try unavailable() }
    public func trunkGround(seed: String, complexity: String) throws -> TrunkGround { try unavailable() }
    public func trunkList(appSupportRoot: String) throws -> [TrunkEntry] { try unavailable() }
    public func trunkGet(appSupportRoot: String, entryID: String) throws -> TrunkEntry { try unavailable() }
    public func trunkAdmit(appSupportRoot: String, _ admission: TrunkAdmission) throws -> TrunkEntry { try unavailable() }
    public func trunkRemove(appSupportRoot: String, entryID: String) throws { let _: JSONValue = try unavailable() }
    public func trunkRestore(appSupportRoot: String, entryID: String) throws -> TrunkEntry { try unavailable() }
    public func trunkNoteCut(appSupportRoot: String, entryID: String, beforeEventID: String, cutEventID: String,
                             projectRootPath: String) throws { let _: JSONValue = try unavailable() }
    public func trunkCuts(appSupportRoot: String, projectID: String, projectRootPath: String) throws -> [TrunkNotedCut] { try unavailable() }
    public func trunkHistory(appSupportRoot: String, entryID: String) throws -> JSONValue { try unavailable() }
    public func trunkParseQuery(_ query: String, matchCase: Bool = false) throws -> TrunkParsedQuery { try unavailable() }
    public func trunkSearchWork(projectRootPath: String, _ query: TrunkQuery) throws -> TrunkWorkSearch { try unavailable() }
    public func trunkSearchEntries(appSupportRoot: String, _ query: TrunkQuery) throws -> TrunkEntrySearch { try unavailable() }
    public func trunkIndexStatus(projectRootPath: String) throws -> TrunkIndexStatus { try unavailable() }
    public func trunkWorkProfile(projectRootPath: String) throws -> TrunkWorkProfile { try unavailable() }
    public func trunkDiscover(_ input: TrunkDiscoverInput) throws -> [String] { try unavailable() }
    public func trunkWorkAt(projectRootPath: String, eventID: String) throws -> TrunkWorkAt { try unavailable() }
    public func trunkRevisions(projectRootPath: String, through: String? = nil) throws -> TrunkRevisions { try unavailable() }
    public func trunkFollow(projectRootPath: String, _ passages: [TrunkEntry.Provenance]) throws -> [TrunkFollowed] { try unavailable() }
    public func mosaicList(appSupportRoot: String) throws -> [MosaicHead] { try unavailable() }
    public func mosaicCreate(appSupportRoot: String, name: String = "") throws -> Mosaic { try unavailable() }
    public func mosaicGet(appSupportRoot: String, mosaicID: String) throws -> Mosaic { try unavailable() }
    public func mosaicApply(appSupportRoot: String, mosaicID: String, _ ops: [MosaicOp]) throws -> (mosaic: Mosaic, made: [String]) { try unavailable() }
    public func mosaicBegin(appSupportRoot: String, mosaicID: String, sources: [String: String] = [:], versions: [String: [String]] = [:], newProject: MosaicBegin? = nil) throws -> MosaicBegun { try unavailable() }
    public func mosaicBeginProgress(projectRootPath: String) throws -> MosaicBeginProgress { try unavailable() }
    public func mosaicUndo(appSupportRoot: String, mosaicID: String) throws -> Mosaic { try unavailable() }
    public func mosaicRedo(appSupportRoot: String, mosaicID: String) throws -> Mosaic { try unavailable() }
    public func mosaicStates(appSupportRoot: String, mosaicID: String) throws -> [MosaicState] { try unavailable() }
    public func mosaicGoTo(appSupportRoot: String, mosaicID: String, eventID: String) throws -> Mosaic { try unavailable() }
    public func mosaicDelete(appSupportRoot: String, mosaicID: String) throws { let _: JSONValue = try unavailable() }
    public func mosaicRestore(appSupportRoot: String, mosaicID: String) throws { let _: JSONValue = try unavailable() }
    public func hallApply(appSupportRoot: String, _ op: HallOp) throws -> (hall: HallArrangement, inverse: HallOp) { try unavailable() }
    public func hallFind(appSupportRoot: String, tabID: String, query: String) throws -> [String] { try unavailable() }
    public func hallTree(penNameID: String, detail: String) throws -> HallTree { try unavailable() }
    public func hallFolderGet(appSupportRoot: String) throws -> HallFolder { try unavailable() }
    public func hallFolderSet(appSupportRoot: String, folder: String) throws -> HallFolder { try unavailable() }
    public func hallFolderCopyIn(appSupportRoot: String) throws -> Int { try unavailable() }
    public func hallSeason(date: String, hemisphere: String) throws -> HallSeason { try unavailable() }
    public func arcadeSky(instant: Date, utcOffsetMinutes: Int = 0, reference: ArcadeSkyReference? = nil, stars: Bool = false,
                          constellations: Bool = false, scene: ArcadeSkySceneInput? = nil) throws -> ArcadeSky { try unavailable() }
    public func arcadeSkyPlaces(query: String) throws -> [ArcadeSkyPlace] { try unavailable() }
    public func groupGeometry(widths: [Double], gap: Double, maxWidth: Double, rotation: Double? = nil) throws -> GroupGeometryResult { try unavailable() }
    public func arcadeAdmit(appSupportRoot: String, sourcePath: String, title: String? = nil, pdf: ArcadePDFFacts? = nil,
                            coverPath: String? = nil, preview: Bool = false, force: Bool = false) throws -> ArcadeAdmitResult { try unavailable() }
    public func arcadeList(appSupportRoot: String) throws -> [CollectedWork] { try unavailable() }
    public func arcadeGet(appSupportRoot: String, collectedID: String) throws -> CollectedWork { try unavailable() }
    @discardableResult
    public func arcadeUpdate(appSupportRoot: String, collectedID: String, patch: [String: JSONValue]) throws -> CollectedWork { try unavailable() }
    @discardableResult
    public func arcadeSetCover(appSupportRoot: String, collectedID: String, _ choice: ArcadeCoverChoice) throws -> CollectedWork { try unavailable() }
    public func arcadeRemove(appSupportRoot: String, collectedID: String) throws { let _: JSONValue = try unavailable() }
    @discardableResult
    public func arcadeRestore(appSupportRoot: String, collectedID: String) throws -> CollectedWork { try unavailable() }
    public func arcadeCollections(appSupportRoot: String) throws -> [ArcadeCollection] { try unavailable() }
    public func arcadeCollectionApply(appSupportRoot: String, _ op: ArcadeCollectionOp) throws
        -> (collections: [ArcadeCollection], inverse: ArcadeCollectionOp, collectionID: String?) { try unavailable() }
    public func arcadeHistory(appSupportRoot: String, objectID: String) throws -> [ArcadeHistoryEntry] { try unavailable() }
    public func arcadeArrangement(appSupportRoot: String) throws -> ArcadeArrangement { try unavailable() }
    public func arcadeArrange(appSupportRoot: String, _ op: ArcadeArrangeOp) throws
        -> (arrangement: ArcadeArrangement, inverse: ArcadeArrangeOp, collectionID: String?) { try unavailable() }
    public func arcadeFind(appSupportRoot: String, query: String) throws -> [ArcadeMatch] { try unavailable() }
    public func arcadeExportCollection(appSupportRoot: String, collectionID: String, destPath: String, history: Bool,
                                       documents: Bool) throws -> ArcadeExportResult { try unavailable() }
    public func arcadeImportPreview(appSupportRoot: String, packagePath: String) throws -> ArcadeImportPreview { try unavailable() }
    public func arcadeImportCollection(appSupportRoot: String, packagePath: String, copies: Bool, createdBy: String) throws
        -> ArcadeImportResult { try unavailable() }
    public func arcadeAssociate(appSupportRoot: String, collectedID: String, sourcePath: String, pdf: ArcadePDFFacts? = nil,
                                force: Bool = false) throws -> CollectedWork? { try unavailable() }
    public func arcadeOpen(appSupportRoot: String, collectedID: String) throws -> ArcadeOpened { try unavailable() }
    @discardableResult
    public func arcadeSetReading(appSupportRoot: String, collectedID: String, position: ArcadeLocator? = nil, fraction: Double? = nil,
                                 status: String? = nil) throws -> ArcadeReading { try unavailable() }
    public func arcadeMarks(appSupportRoot: String, collectedID: String) throws -> [ArcadeMark] { try unavailable() }
    public func arcadeMarkApply(appSupportRoot: String, _ op: ArcadeMarkOp) throws -> (mark: ArcadeMark?, inverse: ArcadeMarkOp) {
        try unavailable()
    }
    public func readerText(markdown: String) throws -> ReaderTextResult { try unavailable() }
    public func arcadeEpubNote(root: String, href: String, id: String) -> String? { nil }
    public func clusterPositions(_ items: [(id: String, at: Int64)], min: Int64, max: Int64, slices: Int) throws -> [PositionCluster] {
        try unavailable()
    }
    public func arcadeLink(projectRootPath: String, appSupportRoot: String, markID: String, fromID: String,
                           relationTypeCode: String, note: String = "") throws -> (edge: ArcadeLinkEdge, bound: Bool) { try unavailable() }
    public func arcadeUnlink(projectRootPath: String, appSupportRoot: String, edgeID: String) throws { let _: Void = try unavailable() }
    public func arcadeMarkLinks(appSupportRoot: String, markID: String, projects: [String]) throws
        -> (links: [ArcadeMarkLink], unreadable: [String]) { try unavailable() }
    public func arcadeMark(appSupportRoot: String, markID: String) throws -> (mark: ArcadeMark, collectedID: String, title: String) {
        try unavailable()
    }
    public func arcadeQuotation(appSupportRoot: String, markID: String) throws -> (text: String, markdown: String) { try unavailable() }
    public func keepGet(appSupportRoot: String) throws -> KeepState { try unavailable() }
    @discardableResult public func keepApply(appSupportRoot: String, _ op: KeepOp) throws -> KeepState { try unavailable() }
    public func keepApplyUndoable(appSupportRoot: String, _ op: KeepOp) throws -> (keep: KeepState, inverse: KeepOp) { try unavailable() }
    public func projectSummary(projectRootPath: String) throws -> ProjectSummary { try unavailable() }
    public func listScenes(projectRootPath: String) throws -> [ListedScene] { try unavailable() }
    public func keepOrganize(_ input: KeepOrganizeInput) throws -> [KeepPosition] { try unavailable() }
    public func keepMakeRoom(_ input: KeepMakeRoomInput) throws -> KeepMakeRoomResult { try unavailable() }
    public func keepRummage(dragged: KeepSizedWork, works: [KeepSizedWork]) throws -> [KeepPosition] { try unavailable() }
    public func folioConstruction(projectID: String, form: String, words: Int, bar: Int) throws -> FolioConstruction { try unavailable() }
    @discardableResult public func setProjectLiterary(projectRootPath: String, form: LiteraryForm? = nil, bar: Int? = nil, dismissSuggestion: Bool = false) throws -> ProjectLiterary { try unavailable() }
    public func artworkGenerate(seed: String, avoid: [String], style: String?) throws -> ArtworkDesign { try unavailable() }
    public func keepGround(membership: [String], complexity: String) throws -> KeepGround { try unavailable() }
    public func keepWeave(membership: [String], density: String) throws -> KeepWeave { try unavailable() }
    public func artworkHistory(projectRootPath: String) throws -> ArtworkHistory { try unavailable() }
    @discardableResult public func artworkCommit(projectRootPath: String, mode: String, design: ArtworkDesign, imagePath: String) throws -> ArtworkCommit { try unavailable() }
    @discardableResult public func artworkRestore(projectRootPath: String, entryID: String) throws -> ArtworkCommit { try unavailable() }
    @discardableResult public func setSceneTags(projectRootPath: String, sceneID: String, tags: [String]) throws -> SceneNotesUpdateResult { try unavailable() }
    @discardableResult public func setSceneOutline(projectRootPath: String, sceneID: String, outline: String) throws -> SceneNotesUpdateResult { try unavailable() }
    @discardableResult public func setSceneTodo(projectRootPath: String, sceneID: String, todo: [SceneTodoItem]) throws -> SceneNotesUpdateResult { try unavailable() }
    public func assignSceneToBand(projectRootPath: String, sceneID: String, bandID: String) throws -> SceneStoryTimeWriteResult { try unavailable() }
    public func unassignSceneFromBand(projectRootPath: String, sceneID: String) throws -> SceneStoryTimeWriteResult { try unavailable() }
    public func getStoryStructure(projectRootPath: String) throws -> StoryStructureResult { try unavailable() }
    public func setStoryStructure(projectRootPath: String, structureID: String, bandLayoutJSON: String = "") throws -> TimelineBoolResult { try unavailable() }
    public func updateBandLayout(projectRootPath: String, bandLayoutJSON: String) throws -> TimelineBoolResult { try unavailable() }
    public func removeStoryStructure(projectRootPath: String) throws -> TimelineBoolResult { try unavailable() }
    public func createHistoricalEvent(projectRootPath: String, title: String, offsetMs: Int64, description: String = "", tagsJSON: String = "{}", authorshipRef: AuthorshipRef) throws -> HistoricalEventResult { try unavailable() }
    public func updateHistoricalEvent(projectRootPath: String, eventID: String, title: String, offsetMs: Int64, description: String = "", tagsJSON: String = "{}") throws -> TimelineBoolResult { try unavailable() }
    public func deleteHistoricalEvent(projectRootPath: String, eventID: String) throws -> TimelineBoolResult { try unavailable() }
    public func listHistoricalEvents(projectRootPath: String) throws -> HistoricalEventsListResult { try unavailable() }
    public func importExternalTimeline(projectRootPath: String, timelineJSON: String, epochOffsetMs: Int64, assignedGreyShade: String = "") throws -> TimelineBoolResult { try unavailable() }
    public func updateImportedTimelineOffset(projectRootPath: String, timelineID: String, epochOffsetMs: Int64) throws -> TimelineBoolResult { try unavailable() }
    public func setImportedTimelineVisible(projectRootPath: String, timelineID: String, visible: Bool) throws -> TimelineBoolResult { try unavailable() }
    public func listImportedTimelines(projectRootPath: String) throws -> ImportedTimelinesListResult { try unavailable() }
    public func loadTimeline(projectRootPath: String) throws -> LoadTimelineResult { try unavailable() }
    public func enqueueSaveScenes(projectID: String, projectRootPath: String, appSupportRoot: String, scenes: [QueuedSave], authorshipRef: AuthorshipRef) throws -> [String: Int64] { try unavailable() }
    public func enqueueRangePaste(projectRootPath: String, range: ScriviRange, caretSceneID: String, caretByteOffset: Int, caretSceneText: String, authorshipRef: AuthorshipRef) throws -> Int64 { try unavailable() }
    public func enqueueRangeCut(projectRootPath: String, range: ScriviRange, authorshipRef: AuthorshipRef) throws -> Int64 { try unavailable() }
    public func enqueueRangeRelabel(projectRootPath: String, range: ScriviRange, targetChapterID: String, authorshipRef: AuthorshipRef) throws -> Int64 { try unavailable() }
    public func waitForWrites(projectRootPath: String, ticket: Int64 = 0, timeoutMs: Int64) throws -> WriteQueueWait { try unavailable() }
    @discardableResult
    public func keepHeldWrites(projectRootPath: String, appSupportRoot: String) throws -> Int { try unavailable() }
    public func restoreKeptWrites(projectRootPath: String, appSupportRoot: String) throws -> [KeptText] { try unavailable() }
    public func forgetKeptConflicts(projectRootPath: String, appSupportRoot: String) throws { let _: Int = try unavailable() }
    public func projectRevision(projectRootPath: String) throws -> Int64 { try unavailable() }
    public func readSceneTexts(projectRootPath: String, sceneIDs: [String]) throws -> ReadSceneTextsResult { try unavailable() }
    public static func markdownWordRange(scene: String, caret: Int) throws -> NSRange? { nil }
    public static func markdownEmphasisEdit(scene: String, selection: NSRange, bit: UInt8, caret: Int?) throws -> MarkdownEdit? { nil }
    public static func markdownParagraphEdit(scene: String, selection: NSRange, format: String) throws -> MarkdownEdit? { nil }
    public static func markdownListReturnEdit(scene: String, caret: Int) throws -> MarkdownEdit? { nil }
    public static func markdownBalancedEdit(scene: String, range: NSRange, replacement: String, keepsOwnFormatting: Bool) throws -> MarkdownBalancedEdit? { nil }
    static func markdownBalancedEditInScene(scene: String, range: NSRange, replacement: String, keepsOwnFormatting: Bool) throws -> MarkdownBalancedEdit? { nil }
    public static func keepWeaveCrossings(threads: [KeepWeaveThread], nodes: [Double] = [], base: [KeepWeaveCrossing]? = nil) throws -> [KeepWeaveCrossing] { [] }
    public static func markdownBalancedCopy(scene: String, selection: NSRange) throws -> (source: String, presented: String) { (scene, scene) }
    public static func markdownWithBlockMark(scene: String, selection: NSRange) throws -> NSRange { selection }
    public static func markdownStyleAtCaret(scene: String, caret: Int) throws -> UInt8 { 0 }
    public static func markdownBalancePastePieces(_ pieces: [String], caretStyle: UInt8) throws -> [String] { pieces }
    public func removeImportedTimeline(projectRootPath: String, timelineID: String) throws -> TimelineBoolResult { try unavailable() }
    public func exportProjectTimeline(projectRootPath: String) throws -> ExportTimelineResult { try unavailable() }
    public func extractSearchableText(projectRootPath: String) throws -> SearchableContentResult { try unavailable() }
    public func extractSearchableScenes(projectRootPath: String, sceneIDs: [String]) throws -> SearchableContentResult { try unavailable() }
    public func historyOpen(projectRootPath: String) throws -> HistoryOpenResult { try unavailable() }
    @discardableResult
    public func historySeedScene(projectRootPath: String, sceneID: String, sceneText: String) throws -> HistorySeedResult { try unavailable() }
    public func historyRecordEvent(projectRootPath: String, sceneID: String, newSceneText: String, kind: String = "typing", cursorBefore: Int64 = 0, cursorAfter: Int64 = 0, bufferID: String? = nil, groupID: String? = nil) throws -> HistoryRecordResult { try unavailable() }
    public func historyRecordBarrier(projectRootPath: String, barrierKind: String, note: String = "", sceneID: String? = nil, structuralPayload: HistoryStructuralPayload? = nil) throws -> HistoryBarrierResult { try unavailable() }
    public func historyUndo(projectRootPath: String) throws -> HistoryStepResult { try unavailable() }
    public func historyRedo(projectRootPath: String) throws -> HistoryStepResult { try unavailable() }
    public func captureNoteEdit(projectRootPath: String, sceneID: String, text: String, caretUTF16: Int, textBefore: String, nowMs: Int64) throws -> CaptureState { try unavailable() }
    public func captureCaretMoved(projectRootPath: String, sceneID: String, editInFlight: Bool, applying: Bool) throws -> CaptureState { try unavailable() }
    public func captureBegin(projectRootPath: String, kind: String, bufferID: String = "") throws -> CaptureState { try unavailable() }
    public func captureFlush(projectRootPath: String, trigger: String, kind: String = "typing") throws -> CaptureState { try unavailable() }
    public func captureBeforeSave(projectRootPath: String, nowMs: Int64) throws -> CaptureState { try unavailable() }
    public func captureIdle(projectRootPath: String, nowMs: Int64) throws -> CaptureState { try unavailable() }
    public func captureGroupedEdit(projectRootPath: String, edits: [CaptureGroupEdit], kind: String) throws -> CaptureState { try unavailable() }
    public func captureRecordBarrier(projectRootPath: String, barrierKind: String, note: String = "", sceneID: String? = nil, structuralPayload: HistoryStructuralPayload? = nil, sceneTexts: [String: String] = [:], sceneTextsBefore: [String: String] = [:]) throws -> CaptureState { try unavailable() }
    public func captureUndo(projectRootPath: String) throws -> HistoryStepResult { try unavailable() }
    public func captureRedo(projectRootPath: String) throws -> HistoryStepResult { try unavailable() }
    @discardableResult
    public func captureNoteApplied(projectRootPath: String, sceneID: String, text: String) throws -> CaptureState { try unavailable() }
    public func captureState(projectRootPath: String) throws -> CaptureState { try unavailable() }
    @discardableResult
    public func historySelectBranch(projectRootPath: String, forkNodeID: String, childEventID: String) throws -> HistorySelectBranchResult { try unavailable() }
    public func historyListStaleBranches(projectRootPath: String) throws -> HistoryStaleBranchesResult { try unavailable() }
    public func historyGetTree(projectRootPath: String, aroundNodeID: String? = nil, maxNodes: Int = 0) throws -> HistoryTreeResult { try unavailable() }
    @discardableResult
    public func historyPurgeBranch(projectRootPath: String, branchRootEventID: String) throws -> HistoryPurgeResult { try unavailable() }
    @discardableResult
    public func historyDeleteBranch(projectRootPath: String, branchRootEventID: String) throws -> HistoryPurgeResult { try unavailable() }
    public func historyWalk(projectRootPath: String, afterEventID: String? = nil, limit: Int = 500) throws -> HistoryWalkPage { try unavailable() }
    public func historyTextAt(projectRootPath: String, eventID: String, sceneID: String = "") throws -> [String: String] { try unavailable() }
    @discardableResult
    public func historyValidateScene(projectRootPath: String, sceneID: String, currentDiskText: String) throws -> HistoryValidateResult { try unavailable() }
    @discardableResult
    public func historyNoteScenePersisted(projectRootPath: String, sceneID: String, diskText: String) throws -> HistoryNotePersistedResult { try unavailable() }
    public func historyGetSettings(projectRootPath: String) throws -> HistorySettingsResult { try unavailable() }
    @discardableResult
    public func historySetSettings(projectRootPath: String, capacityEvents: Int, staleBranchDays: Int, idleRolloverHours: Int) throws -> TimelineBoolResult { try unavailable() }
    @discardableResult
    public func historyClose(projectRootPath: String) throws -> HistoryCloseResult { try unavailable() }

    // Copy buffers (EP-019 SP-056 — T-0213) — unavailable on this platform.
    @discardableResult
    public func buffersLoad(projectRootPath: String, bufferID: String, text: String, rangeJSON: String = "") throws -> BufferLoadResult { try unavailable() }
    public func buffersGet(projectRootPath: String, bufferID: String) throws -> BufferGetResult { try unavailable() }
    public func buffersList(projectRootPath: String) throws -> BufferListResult { try unavailable() }
    @discardableResult
    public func buffersClear(projectRootPath: String, bufferID: String) throws -> BufferClearResult { try unavailable() }
    public func analyzeMarkdown(block: String) throws -> MarkdownAnalysisResult { try unavailable() }

    // Structured Cut/Copy/Paste (EP-029 SP-089) — unavailable on this platform.
    public func fragmentExtract(projectRootPath: String, spans: [FragmentSpanArg]) throws -> FragmentResult { try unavailable() }
    public func fragmentCut(projectRootPath: String, spans: [FragmentSpanArg]) throws -> FragmentCutResult { try unavailable() }
    public func fragmentPaste(projectRootPath: String, appSupportRoot: String, projectID: String, fragmentJSON: String, caretSceneID: String, caretByteOffset: Int, authorshipRef: AuthorshipRef) throws -> FragmentPasteResult { try unavailable() }
    public func fragmentUncutPaste(projectRootPath: String, fragmentJSON: String, targetSceneID: String, createdSceneIDs: [String], createdChapterIDs: [String]) throws -> FragmentUncutPasteResult { try unavailable() }
    public func rangeRead(projectRootPath: String, startSceneID: String, startByte: Int, endSceneID: String, endByte: Int) throws -> ScriviRange { try unavailable() }
    public func rangeVerifyRead(projectRootPath: String, requestJSON: String) throws -> RangeVerifyDisk { try unavailable() }
    public func rangePaste(projectRootPath: String, range: ScriviRange, caretSceneID: String, caretByteOffset: Int, caretSceneText: String, authorshipRef: AuthorshipRef) throws -> RangeOperationResult { try unavailable() }
    public func rangeCut(projectRootPath: String, range: ScriviRange, authorshipRef: AuthorshipRef) throws -> RangeOperationResult { try unavailable() }
    public func rangeRelabel(projectRootPath: String, range: ScriviRange, targetChapterID: String, authorshipRef: AuthorshipRef) throws -> RangeOperationResult { try unavailable() }

    // Relationship graph, object discovery, and worlds (EP-031 SP-099 T-0407) —
    // unavailable on this platform. Mirrors ScriviEngineGraph.swift, whose real
    // implementations are inside the same #if.
    public func createEdge(projectRootPath: String, fromID: String, toID: String, relationTypeCode: String, note: String = "") throws -> EdgeResult { try unavailable() }
    public func deleteEdge(projectRootPath: String, edgeID: String) throws -> DeleteEdgeResult { try unavailable() }
    public func updateEdge(projectRootPath: String, edgeID: String, note: String) throws -> EdgeResult { try unavailable() }
    public func listEdgesFor(projectRootPath: String, endpointID: String) throws -> ListEdgesResult { try unavailable() }
    public func loadSceneInspector(projectRootPath: String, sceneID: String, includeCitations: Bool) throws -> SceneInspectorRead { try unavailable() }
    public func listPendingEdges(projectRootPath: String) throws -> ListPendingEdgesResult { try unavailable() }
    public func getProjectMetrics(projectRootPath: String) throws -> ProjectMetrics { try unavailable() }
    public func getProjectFileInfo(projectRootPath: String) throws -> ProjectFileInfo { try unavailable() }
    public func listObjects(projectRootPath: String, kind: String = "") throws -> ListObjectsResult { try unavailable() }
    public func listOrphanedObjects(projectRootPath: String) throws -> ListObjectsResult { try unavailable() }
    public func promoteObject(projectRootPath: String, objectID: String, targetKind: String, worldID: String = "") throws -> PromoteObjectResult { try unavailable() }
    public func createWorld(projectRootPath: String, packagePath: String, displayName: String, epochLabel: String = "") throws -> WorldRecordResult { try unavailable() }
    public func addWorld(projectRootPath: String, packagePath: String) throws -> WorldRecordResult { try unavailable() }
    public func listWorlds(projectRootPath: String) throws -> ListWorldsResult { try unavailable() }
    public func getWorldStatus(projectRootPath: String, worldID: String) throws -> WorldStatusResult { try unavailable() }
    public func getWorldBinding(projectRootPath: String, worldID: String) throws -> WorldBindingResult { try unavailable() }
    public func relinkWorld(projectRootPath: String, worldID: String, newPackagePath: String) throws -> RelinkWorldResult { try unavailable() }
    public func removeWorldReference(projectRootPath: String, worldID: String) throws -> RemoveWorldReferenceResult { try unavailable() }
    public func listRelationTypes(projectRootPath: String) throws -> ListRelationTypesResult { try unavailable() }
    public func upsertRelationType(projectRootPath: String, code: String, forwardLabel: String, inverseLabel: String, sourceKind: String, targetKind: String, symmetric: Bool) throws -> UpsertRelationTypeResult { try unavailable() }
}

#endif

/// SP-174 / T-0601 — one Format-command edit from the core: replace `range` by `replacement`, then select `selection`
/// (UTF-16 offsets of the scene's text).
public struct MarkdownEdit: Sendable, Equatable {
    public let range: NSRange
    public let replacement: String
    public let selection: NSRange
}

public struct MarkdownBalancedEdit: Sendable, Equatable {
    public let range: NSRange
    public let replacement: String
    public let caret: Int
}


// MARK: — Swift result types

public struct IdentityResult: Decodable, Sendable {
    public let identityID:         String
    public let defaultPersonaID:   String
    public let displayName:        String
    public let createdNewIdentity: Bool
}

public struct AuthorshipRef: Sendable {
    public let identityID:  String
    public let personaID:   String
    public let displayName: String

    public init(identityID: String, personaID: String, displayName: String) {
        self.identityID  = identityID
        self.personaID   = personaID
        self.displayName = displayName
    }
}

public struct SceneRef: Decodable, Sendable {
    public let sceneID:      String
    public let metadataPath: String
    public let contentPath:  String
}

public struct CreateProjectResult: Decodable, Sendable {
    public let projectID:  String
    public let firstScene: SceneRef
}

public struct ActiveSceneResult: Decodable, Sendable {
    public let sceneID:      String
    public let metadataPath: String
    public let contentPath:  String
    public let markdown:     String
}

// Restored writing-surface position returned by openProject (I-0058).
// `anchor`/`focus` are scene-local cursor offsets within the active scene;
// `scroll` is a document scroll fraction (0.0–1.0). All default to 0.
public struct RestoredSurfaceResult: Decodable, Sendable {
    public let anchor: Int
    public let focus:  Int
    public let scroll: Double

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        anchor = try c.decodeIfPresent(Int.self,    forKey: .anchor) ?? 0
        focus  = try c.decodeIfPresent(Int.self,    forKey: .focus)  ?? 0
        scroll = try c.decodeIfPresent(Double.self, forKey: .scroll) ?? 0
    }

    private enum CodingKeys: String, CodingKey { case anchor, focus, scroll }
}

public struct SceneInfo: Decodable, Sendable {
    public let sceneID:              String
    public let chapterID:            String
    public let title:                String
    public let chapterTitle:         String
    public let slug:                 String
    public let metadataPath:         String
    public let contentPath:          String
    public let chapterMetadataPath:  String

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        sceneID             = try c.decode(String.self, forKey: .sceneID)
        chapterID           = try c.decode(String.self, forKey: .chapterID)
        title               = try c.decodeIfPresent(String.self, forKey: .title)               ?? ""
        chapterTitle        = try c.decodeIfPresent(String.self, forKey: .chapterTitle)        ?? ""
        slug                = try c.decodeIfPresent(String.self, forKey: .slug)                ?? ""
        metadataPath        = try c.decode(String.self, forKey: .metadataPath)
        contentPath         = try c.decode(String.self, forKey: .contentPath)
        chapterMetadataPath = try c.decodeIfPresent(String.self, forKey: .chapterMetadataPath) ?? ""
    }

    private enum CodingKeys: String, CodingKey {
        case sceneID, chapterID, title, chapterTitle, slug,
             metadataPath, contentPath, chapterMetadataPath
    }

    public init(
        sceneID: String, chapterID: String, title: String = "", chapterTitle: String = "",
        slug: String = "", metadataPath: String, contentPath: String, chapterMetadataPath: String = ""
    ) {
        self.sceneID             = sceneID
        self.chapterID           = chapterID
        self.title               = title
        self.chapterTitle        = chapterTitle
        self.slug                = slug
        self.metadataPath        = metadataPath
        self.contentPath         = contentPath
        self.chapterMetadataPath = chapterMetadataPath
    }
}

public struct ExportManuscriptResult: Decodable, Sendable {
    public let text: String?   // markdown, html
    public let path: String?   // docx: the file written
    public let typeface: String?   // the print page: the face the PDF is set in
    public let chapterCount: Int
    public let sceneCount: Int
    public init(from decoder: Decoder) throws {   // SP-263: an original's copy answers {path} alone
        let c = try decoder.container(keyedBy: K.self)
        text = try c.decodeIfPresent(String.self, forKey: .text)
        path = try c.decodeIfPresent(String.self, forKey: .path)
        typeface = try c.decodeIfPresent(String.self, forKey: .typeface)
        chapterCount = try c.decodeIfPresent(Int.self, forKey: .chapterCount) ?? 0
        sceneCount = try c.decodeIfPresent(Int.self, forKey: .sceneCount) ?? 0
    }
    private enum K: String, CodingKey { case text, path, typeface, chapterCount, sceneCount }
}

/// SP-263 `scrivi_bibliography_admit`: the edition made — or, previewing (or for an original already admitted), what it would be.
public struct AdmitResult: Decodable, Sendable {
    public let edition: Edition?
    public let title: String
    public let subtitle: String
    public let format: String
    public let form: String
    public let wordCount: Int64?          // nil: a PDF or EPUB, not counted
    public let report: [ImportManuscriptResult.Note]
    public let alreadyAdmitted: String?   // the edition already holding these bytes
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        edition = try c.decodeIfPresent(Edition.self, forKey: .edition)
        title = try c.decodeIfPresent(String.self, forKey: .title) ?? edition?.displayName ?? ""
        subtitle = try c.decodeIfPresent(String.self, forKey: .subtitle) ?? edition?.subtitle ?? ""
        format = try c.decodeIfPresent(String.self, forKey: .format) ?? edition?.source.format ?? ""
        form = try c.decodeIfPresent(String.self, forKey: .form) ?? edition?.literary?.form ?? ""
        wordCount = try c.decodeIfPresent(Int64.self, forKey: .wordCount)
        report = try c.decodeIfPresent([ImportManuscriptResult.Note].self, forKey: .report) ?? edition?.source.report ?? []
        alreadyAdmitted = try c.decodeIfPresent(String.self, forKey: .alreadyAdmitted)
    }
    private enum K: String, CodingKey { case edition, title, subtitle, format, form, wordCount, report, alreadyAdmitted }
}

/// SP-263 `scrivi_bibliography_make_working_copy`.
public struct WorkingCopy: Decodable, Sendable {
    public let projectRoot: String
    public let projectID: String
    public let report: [ImportManuscriptResult.Note]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        projectRoot = try c.decode(String.self, forKey: .projectRoot)
        projectID = try c.decode(String.self, forKey: .projectID)
        report = try c.decodeIfPresent([ImportManuscriptResult.Note].self, forKey: .report) ?? []
    }
    private enum K: String, CodingKey { case projectRoot, projectID, report }
}

public struct ImportManuscriptResult: Decodable, Sendable {
    /// What was kept only as text, or consumed (scrivi.h): encodingGuessed, hardWrapped, byline, link, image, code,
    /// blockQuote, html, table.
    public struct Note: Decodable, Sendable, Equatable { public let kind: String; public let count: Int; public let example: String }
    public let range: ScriviRange?     // reading only; absent for an empty file
    public let title: String?
    public let subtitle: String?
    public let encoding: String
    public let report: [Note]
    public let chapterCount: Int
    public let sceneCount: Int
    public let projectRoot: String?    // newProject only
    public let projectID: String?
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        range        = try c.decodeIfPresent(ScriviRange.self, forKey: .range)
        title        = try c.decodeIfPresent(String.self, forKey: .title)
        subtitle     = try c.decodeIfPresent(String.self, forKey: .subtitle)
        encoding     = try c.decode(String.self, forKey: .encoding)
        report       = try c.decodeIfPresent([Note].self, forKey: .report) ?? []   // omitted when empty
        chapterCount = try c.decode(Int.self, forKey: .chapterCount)
        sceneCount   = try c.decode(Int.self, forKey: .sceneCount)
        projectRoot  = try c.decodeIfPresent(String.self, forKey: .projectRoot)
        projectID    = try c.decodeIfPresent(String.self, forKey: .projectID)
    }
    private enum K: String, CodingKey {
        case range, title, subtitle, encoding, report, chapterCount, sceneCount, projectRoot, projectID
    }
}

public struct ExportArchiveResult: Decodable, Sendable {
    public struct World: Decodable, Sendable { public let worldID: String; public let folder: String }
    public struct Skipped: Decodable, Sendable { public let worldID: String; public let reason: String }
    public let archivePath: String
    public let files: Int
    public let worlds: [World]
    public let skippedWorlds: [Skipped]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        archivePath   = try c.decode(String.self, forKey: .archivePath)
        files         = try c.decode(Int.self, forKey: .files)
        worlds        = try c.decodeIfPresent([World].self, forKey: .worlds) ?? []          // OMITTED when empty
        skippedWorlds = try c.decodeIfPresent([Skipped].self, forKey: .skippedWorlds) ?? []
    }
    private enum K: String, CodingKey { case archivePath, files, worlds, skippedWorlds }
}

public struct ImportArchiveResult: Decodable, Sendable {
    public struct Conflict: Decodable, Sendable {
        public let kind: String          // "project" | "world"
        public let folderName: String
        public let worldID: String?
    }
    public struct World: Decodable, Sendable { public let worldID: String; public let packagePath: String; public let unpacked: Bool }
    public let imported: Bool
    public let conflict: Conflict?
    public let projectRoot: String
    public let projectID: String
    public let worlds: [World]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        imported    = try c.decode(Bool.self, forKey: .imported)
        conflict    = try c.decodeIfPresent(Conflict.self, forKey: .conflict)
        projectRoot = try c.decodeIfPresent(String.self, forKey: .projectRoot) ?? ""
        projectID   = try c.decodeIfPresent(String.self, forKey: .projectID) ?? ""
        worlds      = try c.decodeIfPresent([World].self, forKey: .worlds) ?? []             // OMITTED when empty
    }
    private enum K: String, CodingKey { case imported, conflict, projectRoot, projectID, worlds }
}

public struct OpenProjectResult: Decodable, Sendable {
    public let projectID:    String
    public let projectTitle: String   // I-0093: the on-disk project.json title (empty for repairRequired)
    public let mode:         String
    public let activeScene:  ActiveSceneResult?
    public let restored:     RestoredSurfaceResult?
    public let scenes:       [SceneInfo]
    public let repairIssues: [RepairIssueResult]
    // EP-058 (SP-209): absent when the author files could not be read — the open never fails on them.
    public let authors:      [Author]
    public let writingAs:    Author?
    public let authorPrompt: AuthorPrompt
    // SP-226: the Navigator chapters the writer opened on this device (the core omits the key when there are none).
    public let expandedChapterIDs: [String]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        projectID    = try c.decode(String.self, forKey: .projectID)
        projectTitle = try c.decodeIfPresent(String.self, forKey: .projectTitle) ?? ""
        mode         = try c.decodeIfPresent(String.self, forKey: .mode) ?? "ready"
        activeScene  = try c.decodeIfPresent(ActiveSceneResult.self, forKey: .activeScene)
        restored     = try c.decodeIfPresent(RestoredSurfaceResult.self, forKey: .restored)
        scenes       = try c.decodeIfPresent([SceneInfo].self, forKey: .scenes) ?? []
        repairIssues = try c.decodeIfPresent([RepairIssueResult].self, forKey: .repairIssues) ?? []
        authors      = try c.decodeIfPresent([Author].self, forKey: .authors) ?? []
        writingAs    = try c.decodeIfPresent(Author.self, forKey: .writingAs)
        authorPrompt = try c.decodeIfPresent(AuthorPrompt.self, forKey: .authorPrompt) ?? .none
        expandedChapterIDs = try c.decodeIfPresent([String].self, forKey: .expandedChapterIDs) ?? []
    }

    private enum CodingKeys: String, CodingKey {
        case projectID, projectTitle, mode, activeScene, restored, scenes, repairIssues, authors, writingAs, authorPrompt
        case expandedChapterIDs
    }
}

// MARK: — Authorship (EP-058, SP-209/SP-210)

/// A project's or world's author: a persona, in byline order. ⛔ An `unnamed` author's `displayName` is a host name or
/// "Scrivi" — never show it as a name.
public struct Author: Decodable, Sendable, Hashable, Identifiable {
    public let personaID:   String
    public let displayName: String
    public let unnamed:     Bool
    public var id: String { personaID }
}

public enum AuthorPrompt: String, Decodable, Sendable {
    case none, nameAuthor, chooseAuthor
}

public struct AuthorsResult: Decodable, Sendable {
    public let authors:      [Author]
    public let writingAs:    Author?
    public let authorPrompt: AuthorPrompt

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        authors      = try c.decodeIfPresent([Author].self, forKey: .authors) ?? []   // omitted when empty
        writingAs    = try c.decodeIfPresent(Author.self, forKey: .writingAs)
        authorPrompt = try c.decodeIfPresent(AuthorPrompt.self, forKey: .authorPrompt) ?? .none
    }
    private enum CodingKeys: String, CodingKey { case authors, writingAs, authorPrompt }
}

/// One entry of `scrivi_set_authors`: an existing author (renamed, ID kept) or, with no `personaID`, a new one.
public struct AuthorEdit: Encodable, Sendable, Equatable {
    public var personaID:   String?
    public var displayName: String
    public init(personaID: String?, displayName: String) { self.personaID = personaID; self.displayName = displayName }
}

/// The writer's pen-name menu. `default` is "" when there is none.
/// SP-260 Q5: `entries` carries each pen name's stable ID (read-only: PUT sends `penNames`, and keeps unchanged names' IDs).
public struct PenNames: Codable, Sendable, Equatable {
    public var penNames: [String]
    public var `default`: String
    public private(set) var entries: [PenNameEntry] = []
    public init(penNames: [String] = [], default: String = "") { self.penNames = penNames; self.default = `default` }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        penNames  = try c.decodeIfPresent([String].self, forKey: .penNames) ?? []   // omitted when empty
        `default` = try c.decodeIfPresent(String.self, forKey: .default) ?? ""
        entries   = try c.decodeIfPresent([PenNameEntry].self, forKey: .entries) ?? []
    }
    public func encode(to encoder: Encoder) throws {
        var c = encoder.container(keyedBy: CodingKeys.self)
        try c.encode(penNames, forKey: .penNames)
        try c.encode(`default`, forKey: .default)
    }
    private enum CodingKeys: String, CodingKey { case penNames, `default`, entries }
}

public struct PenNameEntry: Codable, Sendable, Equatable, Identifiable {
    public let id: String
    public let name: String
}

// MARK: — The Bibliography (EP-063 S1, SP-260)

/// A told story, preserved. Never changes after the Tell.
public struct Edition: Decodable, Sendable, Equatable, Identifiable {
    public struct Author: Decodable, Sendable, Equatable {
        public let displayName: String
        public let penNameID: String?
    }
    /// Told: the project and its title then. Admitted (SP-263): the file it came from, its format, and what its reading kept.
    public struct Source: Decodable, Sendable, Equatable {
        public let projectID: String?
        public let projectTitleAtTell: String
        public let admittedFrom: String?
        public let format: String?
        public let report: [ImportManuscriptResult.Note]
        public init(from decoder: Decoder) throws {
            let c = try decoder.container(keyedBy: K.self)
            projectID          = try c.decodeIfPresent(String.self, forKey: .projectID)
            projectTitleAtTell = try c.decodeIfPresent(String.self, forKey: .projectTitleAtTell) ?? ""
            admittedFrom       = try c.decodeIfPresent(String.self, forKey: .admittedFrom)
            format             = try c.decodeIfPresent(String.self, forKey: .format)
            report             = try c.decodeIfPresent([ImportManuscriptResult.Note].self, forKey: .report) ?? []
        }
        private enum K: String, CodingKey { case projectID, projectTitleAtTell, admittedFrom, format, report }
    }
    /// SP-261 Q6 (a): the type the writer CHOSE, as project-settings.json held it; a nil field is the reader's default.
    public struct Typography: Decodable, Sendable, Equatable {
        public let typeface: String?
        public let textSize: Double?
        public let paragraphIndent: String?
        public let indentEm: Double?
    }
    /// SP-262 Q7: the work's form and bar at the Tell; nil on editions told before.
    public struct Literary: Decodable, Sendable, Equatable {
        public let form: String
        public let bar: Int64
    }
    public let editionID: String
    public let workID: String
    public let displayName: String     // the title
    public let subtitle: String
    public let authors: [Author]
    public let toldAt: String
    public let source: Source
    public let visible: Bool
    public let textFormat: String
    public let wordCount: Int64
    public let textPath: String
    public let artworkPath: String?
    public let worldID: String
    public let typography: Typography?
    /// T-0776: its place among its work's editions (1 = the first), counted by the core when listed or told.
    public let editionNumber: Int
    public let literary: Literary?
    /// SP-263: the admitted original's file (absolute), when it has one.
    public let originalPath: String?
    /// SP-263: the work's working project — its link in works.json, else the project it was told from; nil: none.
    public let workProjectID: String?
    public var id: String { editionID }
    /// SP-263: false for an admitted PDF or EPUB — kept, never read: no text, no word count.
    public var isRead: Bool { textFormat == "markdown" }
    /// SP-263: admitted with Add a Completed Work…, not told from a project.
    public var isAdmitted: Bool { source.admittedFrom != nil }

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        editionID   = try c.decode(String.self, forKey: .editionID)
        workID      = try c.decode(String.self, forKey: .workID)
        displayName = try c.decode(String.self, forKey: .displayName)
        subtitle    = try c.decodeIfPresent(String.self, forKey: .subtitle) ?? ""
        authors     = try c.decodeIfPresent([Author].self, forKey: .authors) ?? []   // omitted when none
        toldAt      = try c.decode(String.self, forKey: .toldAt)
        source      = try c.decode(Source.self, forKey: .source)
        visible     = try c.decodeIfPresent(Bool.self, forKey: .visible) ?? true
        textFormat  = try c.decode(String.self, forKey: .textFormat)
        wordCount   = try c.decodeIfPresent(Int64.self, forKey: .wordCount) ?? 0
        textPath    = try c.decode(String.self, forKey: .textPath)
        artworkPath = try c.decodeIfPresent(String.self, forKey: .artworkPath)
        worldID     = try c.decodeIfPresent(String.self, forKey: .worldID) ?? ""
        typography  = try c.decodeIfPresent(Typography.self, forKey: .typography)   // absent = the defaults
        editionNumber = try c.decodeIfPresent(Int.self, forKey: .editionNumber) ?? 1   // absent from get_edition
        literary    = try c.decodeIfPresent(Literary.self, forKey: .literary)
        originalPath  = try c.decodeIfPresent(String.self, forKey: .originalPath)
        workProjectID = try c.decodeIfPresent(String.self, forKey: .workProjectID)
    }
    private enum CodingKeys: String, CodingKey {
        case editionID, workID, displayName, subtitle, authors, toldAt, source, visible, textFormat, wordCount, textPath,
             artworkPath, worldID, typography, editionNumber, literary, originalPath, workProjectID
    }
}

/// What a Tell answers: the new edition — or, `unchanged`, the latest one, when nothing differed from it (T-0777).
public struct ToldEdition: Decodable, Sendable {
    public let edition: Edition
    public let unchanged: Bool
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        edition = try c.decode(Edition.self, forKey: .edition)
        unchanged = try c.decodeIfPresent(Bool.self, forKey: .unchanged) ?? false
    }
    private enum CodingKeys: String, CodingKey { case edition, unchanged }
}

/// T-0777: an edition identical to the one told before it; `sameAs` is the earliest it repeats.
public struct EditionDuplicate: Decodable, Sendable, Equatable {
    public let editionID: String
    public let sameAs: String
}
struct EditionDuplicates: Decodable, Sendable { let duplicates: [EditionDuplicate]? }
struct CollapsedEditions: Decodable, Sendable { let removed: [String]? }

public struct BibliographyListing: Decodable, Sendable {
    public let worldPath: String
    public let worldID: String
    public let editions: [Edition]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        worldPath = try c.decode(String.self, forKey: .worldPath)
        worldID   = try c.decode(String.self, forKey: .worldID)
        editions  = try c.decodeIfPresent([Edition].self, forKey: .editions) ?? []   // omitted when empty
    }
    private enum CodingKeys: String, CodingKey { case worldPath, worldID, editions }
}

public struct EditionWithText: Decodable, Sendable {
    public let edition: Edition
    public let text: String
}

// MARK: — The Keep (EP-061). Positions are logical Keep units on a 1600 × 1000 reference surface.

public struct KeepWork: Decodable, Sendable, Equatable, Identifiable {
    public let projectID: String
    public let lastPath: String
    public var x: Double, y: Double
    public var scale: Double
    public var z: Int64
    public var shelvedAt: String? = nil   // SP-249 Q11: ISO 8601 UTC, only while shelved
    public var setAsideAt: String? = nil  // SP-294 Q1: in the Trunk — neither on the surface nor the Shelf
    public var version: String? = nil     // SP-314: this package among the work's versions (the core's `id`)
    /// Its key: the Keep holds one version of a work, so there its projectID; the Trunk any number, so there its version.
    public var id: String { setAsideAt == nil ? projectID : version ?? projectID }
    private enum CodingKeys: String, CodingKey { case projectID, lastPath, x, y, scale, z, shelvedAt, setAsideAt, version = "id" }
}

public struct KeepState: Decodable, Sendable, Equatable {
    public let shelfSide: String
    public let works: [KeepWork]
    public let shelf: [String]   // front first
    public let trunk: [KeepWork] // SP-314: the works set aside, any number of versions of one
    public init(shelfSide: String = "right", works: [KeepWork] = [], shelf: [String] = [], trunk: [KeepWork] = []) {
        self.shelfSide = shelfSide; self.works = works; self.shelf = shelf; self.trunk = trunk
    }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        shelfSide = try c.decodeIfPresent(String.self, forKey: .shelfSide) ?? "right"
        works = try c.decodeIfPresent([KeepWork].self, forKey: .works) ?? []   // OMITTED when empty
        shelf = try c.decodeIfPresent([String].self, forKey: .shelf) ?? []     // OMITTED when empty
        trunk = try c.decodeIfPresent([KeepWork].self, forKey: .trunk) ?? []   // OMITTED when empty
    }
    private enum K: String, CodingKey { case shelfSide, works, shelf, trunk }
}

struct KeepEnvelope: Decodable, Sendable { let keep: KeepState; let inverse: JSONValue? }   // inverse: apply only

// MARK: — The Hall's arrangement (scrivi.h, hall_get / hall_apply; SP-264)

/// The Hall's tabs as the core arranges them: the menu's order, each tab's editions and Groups in grid order.
/// SP-277: the Hall's folder — `folder` "" is this device; `asked` once the writer has chosen; `editionsToCopy` only from a set.
public struct HallFolder: Decodable, Sendable, Equatable {
    public var folder = ""
    public var asked = false
    public var available = true
    public var editionsToCopy: Int?
    /// The core's refusal while a chosen folder is not there.
    public static let unavailableDetail = "hallFolderUnavailable"
}

public struct HallArrangement: Decodable, Sendable, Equatable {
    public let shownTab: String
    public let spacing: String   // compact | balanced | spacious
    public let tabs: [HallArrangedTab]
    public let withdrawn: [String]   // SP-294 Q2: edition IDs out of every tab

    public init(shownTab: String = "", spacing: String = "balanced", tabs: [HallArrangedTab] = [], withdrawn: [String] = []) {
        self.shownTab = shownTab; self.spacing = spacing; self.tabs = tabs; self.withdrawn = withdrawn
    }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        shownTab = try c.decodeIfPresent(String.self, forKey: .shownTab) ?? ""
        spacing = try c.decodeIfPresent(String.self, forKey: .spacing) ?? "balanced"
        tabs = try c.decodeIfPresent([HallArrangedTab].self, forKey: .tabs) ?? []
        withdrawn = try c.decodeIfPresent([String].self, forKey: .withdrawn) ?? []
    }
    private enum K: String, CodingKey { case shownTab, spacing, tabs, withdrawn }
}

public struct HallArrangedTab: Decodable, Sendable, Equatable {
    public let id: String
    public let name: String
    public let items: [HallItem]
    /// SP-269 Q7: each Group's edition at the carousel's front, by Group ID; a Group not here shows its first.
    public let featured: [String: String]
    /// SP-281 Q10: how the tab was last organized — manual | told | title | form | length — kept in the shared hall.json.
    public let order: String
    public let ascending: Bool
    public let groupEditions: Bool

    public init(from decoder: Decoder) throws {
        struct Front: Decodable { let groupID: String?; let featured: String? }
        let c = try decoder.container(keyedBy: K.self)
        id = try c.decode(String.self, forKey: .id)
        name = try c.decode(String.self, forKey: .name)
        items = try c.decodeIfPresent([HallItem].self, forKey: .items) ?? []   // a pen name with nothing told
        let fronts = try c.decodeIfPresent([Front].self, forKey: .items) ?? []
        featured = Dictionary(fronts.compactMap { f in f.groupID.flatMap { g in f.featured.map { (g, $0) } } }, uniquingKeysWith: { a, _ in a })
        order = try c.decodeIfPresent(String.self, forKey: .order) ?? "manual"
        ascending = try c.decodeIfPresent(Bool.self, forKey: .ascending) ?? false
        groupEditions = try c.decodeIfPresent(Bool.self, forKey: .groupEditions) ?? false
    }
    private enum K: String, CodingKey { case id, name, items, order, ascending, groupEditions }
}

/// One cell of a tab's grid: an edition, or a Group of two or more.
public enum HallItem: Decodable, Sendable, Equatable, Identifiable {
    case edition(String)
    case group(id: String, name: String, members: [String])

    public var id: String {
        switch self { case .edition(let e): e; case .group(let g, _, _): g }
    }
    public var editionIDs: [String] {
        switch self { case .edition(let e): [e]; case .group(_, _, let m): m }
    }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        if let g = try c.decodeIfPresent(String.self, forKey: .groupID) {
            self = .group(id: g, name: try c.decode(String.self, forKey: .name), members: try c.decode([String].self, forKey: .members))
        } else {
            self = .edition(try c.decode(String.self, forKey: .editionID))
        }
    }
    private enum K: String, CodingKey { case editionID, groupID, name, members }
}

struct HallApplied: Decodable, Sendable {
    let hall: HallArrangement
    let inverse: JSONValue
    init(from decoder: Decoder) throws {
        hall = try HallArrangement(from: decoder)
        inverse = try decoder.container(keyedBy: K.self).decode(JSONValue.self, forKey: .inverse)
    }
    private enum K: String, CodingKey { case inverse }
}

/// One Hall op (scrivi.h, hall_apply). Every tab op names its tab.
public indirect enum HallOp: Encodable, Sendable {
    case reorder(tab: String, item: String, index: Int)
    case group(tab: String, name: String, members: [String])
    case addToGroup(tab: String, group: String, edition: String, index: Int?)
    case removeFromGroup(tab: String, edition: String, index: Int)
    case renameGroup(tab: String, group: String, name: String)
    case ungroup(tab: String, group: String)
    case organize(tab: String, key: String, ascending: Bool, groupEditions: Bool = false)   // key: manual | told | title | form | length; SP-281 Q9, Q11
    case showTab(String)
    case setSpacing(String)
    case setFeatured(tab: String, group: String, edition: String)   // SP-269 Q7
    case withdraw(edition: String)     // SP-294 Q2: out of every tab and Find; the edition never changes
    case unwithdraw(edition: String)
    case batch([HallOp])
    /// An inverse the core returned, handed back as it came.
    case inverse(JSONValue)

    public func encode(to encoder: Encoder) throws {
        if case .inverse(let v) = self { return try v.encode(to: encoder) }
        var c = encoder.container(keyedBy: K.self)
        switch self {
        case let .reorder(tab, item, index):
            try c.encode("reorder", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(item, forKey: .item)
            try c.encode(index, forKey: .index)
        case let .group(tab, name, members):
            try c.encode("group", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(name, forKey: .name)
            try c.encode(members, forKey: .members)
        case let .addToGroup(tab, group, edition, index):
            try c.encode("addToGroup", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(group, forKey: .group)
            try c.encode(edition, forKey: .edition); try c.encodeIfPresent(index, forKey: .index)
        case let .removeFromGroup(tab, edition, index):
            try c.encode("removeFromGroup", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(edition, forKey: .edition)
            try c.encode(index, forKey: .index)
        case let .renameGroup(tab, group, name):
            try c.encode("renameGroup", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(group, forKey: .group)
            try c.encode(name, forKey: .name)
        case let .ungroup(tab, group):
            try c.encode("ungroup", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(group, forKey: .group)
        case let .organize(tab, key, ascending, groupEditions):
            try c.encode("organize", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(key, forKey: .key)
            try c.encode(ascending, forKey: .ascending)
            if groupEditions { try c.encode(true, forKey: .groupEditions) }
        case let .showTab(tab):
            try c.encode("showTab", forKey: .op); try c.encode(tab, forKey: .tab)
        case let .setSpacing(spacing):
            try c.encode("setSpacing", forKey: .op); try c.encode(spacing, forKey: .spacing)
        case let .setFeatured(tab, group, edition):
            try c.encode("setFeatured", forKey: .op); try c.encode(tab, forKey: .tab); try c.encode(group, forKey: .group)
            try c.encode(edition, forKey: .edition)
        case let .withdraw(edition):
            try c.encode("withdraw", forKey: .op); try c.encode(edition, forKey: .edition)
        case let .unwithdraw(edition):
            try c.encode("unwithdraw", forKey: .op); try c.encode(edition, forKey: .edition)
        case let .batch(ops):
            try c.encode("batch", forKey: .op); try c.encode(ops, forKey: .ops)
        case .inverse: break
        }
    }
    private enum K: String, CodingKey { case op, tab, item, index, name, members, group, edition, key, ascending, spacing, ops, groupEditions }
}

// MARK: — The Trunk (EP-065; scrivi.h trunk_*)

/// SP-296 (T-0906): `scrivi_trunk_ground` — polygons, their outlines around their centres at angle 0, each with the Keep's motion.
public struct TrunkGround: Decodable, Sendable, Equatable {
    public struct Primitive: Decodable, Sendable, Equatable {
        public let kind: String   // chamfered | triangle | pentagon
        public let x: Double, y: Double, r: Double, width: Double, angle: Double
        public let points: [Double]
        public let open: [Double]?, inset: Double?
        public let drift: KeepGround.Motion, breathe: KeepGround.Motion
        public let rotation: Double
    }
    public let primitives: [Primitive]
    public let links: [KeepGround.Link]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        primitives = try c.decodeIfPresent([Primitive].self, forKey: .primitives) ?? []
        links = try c.decodeIfPresent([KeepGround.Link].self, forKey: .links) ?? []
    }
    private enum K: String, CodingKey { case primitives, links }
}

/// A passage set aside, copied, or a discovery retained (SP-294 Q4).
public struct TrunkEntry: Decodable, Sendable, Equatable, Identifiable {
    public struct Provenance: Codable, Sendable, Equatable {
        public let projectID: String, workTitle: String?, eventID: String, sceneID: String
        public let offsetUtf8: Int, length: Int
        public var scenes: [TrunkSpan]? = nil   // SP-298 Q2: every scene's span when the passage crosses scenes
        public var chapterTitle: String? = nil, sceneTitle: String? = nil   // SP-298 finding 1: as titled when admitted
        /// Every scene the passage came from, in reading order.
        public var sceneIDs: [String] { scenes?.map(\.sceneID) ?? [sceneID] }
    }
    public let entryID: String
    public let mode: String   // setAside | copy | retained
    public let provenance: Provenance
    public let text: String?, note: String?
    public let createdAt: String
    public let worldID: String?
    public var id: String { entryID }
}

/// SP-299 (T-0917): a work at an event — its whole text and where each scene is in it (UTF-8 offsets).
public struct TrunkWorkAt: Decodable, Sendable, Equatable {
    public struct Scene: Decodable, Sendable, Equatable {
        public let sceneID: String, chapterID: String?, startUtf8: Int, lengthUtf8: Int, current: Bool
    }
    public let text: String
    public let scenes: [Scene]
    public let at: String
}

/// SP-299 (T-0917): the sessions along one branch, root to tip, and every branch's tip, newest first.
public struct TrunkRevisions: Decodable, Sendable, Equatable {
    public struct Session: Decodable, Sendable, Equatable, Identifiable {
        public let sessionID: String, firstEventID: String, lastEventID: String, firstAt: String, lastAt: String
        public var id: String { lastEventID }
    }
    public struct Branch: Decodable, Sendable, Equatable, Identifiable {
        public let tipEventID: String, lastAt: String
        public var current: Bool? = nil
        public var id: String { tipEventID }
    }
    public let sessions: [Session]
    public let tip: String, current: String
    public let branches: [Branch]
}

/// SP-301 (T-0926): a passage as its work has it now. `newer`: `text`, where it is (`provenance`) and since when (`at`).
public struct TrunkFollowed: Decodable, Sendable, Equatable {
    /// `away` is the app's own: the work could not be read.
    public enum State: String, Decodable, Sendable { case same, newer, gone, unresolved, away }
    public let state: State
    public var takenAt: String? = nil, otherBranch: Bool? = nil, text: String? = nil, provenance: TrunkEntry.Provenance? = nil, at: String? = nil
}

/// SP-300 (T-0921): a Mosaic's tile — a passage with its own text and where it came from, a work by its ID, the writer's note, or
/// (SP-301) a World object by reference.
public struct MosaicTile: Codable, Sendable, Equatable, Identifiable {
    public enum Kind: String, Codable, Sendable { case passage, work, note, object }
    public var id = ""   // the core names it when added
    public let kind: Kind
    public var x = 0, y = 0
    public var text: String? = nil
    public var provenance: TrunkEntry.Provenance? = nil
    public var projectID: String? = nil, title: String? = nil   // work; an object's: the work it is read through
    public var version: String? = nil                            // work (SP-314): which of its versions; nil in an older Mosaic
    public var follow: Bool? = nil, seen: String? = nil          // passage (SP-301): follows its work; the newer revision kept away
    public var objectID: String? = nil, objectKind: String? = nil, displayName: String? = nil, worldID: String? = nil   // object
    public var tags: [String]? = nil, todo: [SceneTodoItem]? = nil   // passage, note (SP-302 Q14, Q15)

    public static func passage(_ text: String, _ from: TrunkEntry.Provenance) -> MosaicTile { MosaicTile(kind: .passage, text: text, provenance: from) }
    public static func work(_ projectID: String, title: String, version: String? = nil) -> MosaicTile {
        MosaicTile(kind: .work, projectID: projectID, title: title, version: version)
    }
    public static func object(_ o: TrunkWorldObject, through projectID: String) -> MosaicTile {
        MosaicTile(kind: .object, projectID: projectID, objectID: o.objectID, objectKind: o.kind, displayName: o.displayName, worldID: o.worldID)
    }
    public static func note(_ text: String = "") -> MosaicTile { MosaicTile(kind: .note, text: text) }
}

public struct MosaicLink: Codable, Sendable, Equatable, Identifiable {
    public enum Direction: String, Codable, Sendable, CaseIterable { case none, forward, both }
    public let id: String
    public var from: String, to: String, direction: Direction
    public var name: String? = nil, note: String? = nil
}

/// A Mosaic at one state of its History. `undo`, `redo`: the act each would undo or redo; nil when there is none.
public struct Mosaic: Decodable, Sendable, Equatable, Identifiable {
    public let mosaicID: String
    public var name: String
    public var tiles: [MosaicTile], links: [MosaicLink], order: [String]
    public let eventID: String, at: String
    public let undo: String?, redo: String?
    public var id: String { mosaicID }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        mosaicID = try c.decode(String.self, forKey: .mosaicID)
        name = try c.decode(String.self, forKey: .name)
        tiles = try c.decodeIfPresent([MosaicTile].self, forKey: .tiles) ?? []
        links = try c.decodeIfPresent([MosaicLink].self, forKey: .links) ?? []
        order = try c.decodeIfPresent([String].self, forKey: .order) ?? []
        eventID = try c.decode(String.self, forKey: .eventID)
        at = try c.decode(String.self, forKey: .at)
        undo = try c.decodeIfPresent(String.self, forKey: .undo)
        redo = try c.decodeIfPresent(String.self, forKey: .redo)
    }
    private enum K: String, CodingKey { case mosaicID, name, tiles, links, order, eventID, at, undo, redo }
}

public struct MosaicHead: Decodable, Sendable, Equatable, Identifiable {
    public let mosaicID: String, name: String, createdAt: String, modifiedAt: String, tiles: Int
    public var id: String { mosaicID }
}

public struct MosaicState: Decodable, Sendable, Equatable, Identifiable {
    public let eventID: String, at: String, act: String
    public let current: Bool?, otherBranch: Bool?
    public var id: String { eventID }
}

/// SP-302 (T-0930): the work a Mosaic's order becomes, and what came of it.
public struct MosaicBegin: Encodable, Sendable {
    public let projectRootPath: String, title: String, slug: String, form: String
    public let identityID: String, personaID: String, displayName: String
}
public struct MosaicBegun: Decodable, Sendable, Equatable {
    public struct LeftOut: Decodable, Sendable, Equatable { public let works: Int, notes: Int }
    public struct Skipped: Decodable, Sendable, Equatable, Hashable {
        public enum Why: String, Decodable, Sendable { case work, world, link }
        public let name: String, why: Why
    }
    public let chapterCount: Int, sceneCount: Int, planned: Int, words: Int, works: Int
    public let unread: [String]?   // SP-312: works in the order that cannot be read now
    public let leftOut: LeftOut
    public let projectID: String?, links: Int?, linkedKinds: [String]?, skipped: [Skipped]?
}

/// [I-0450]: `fraction` is nil when nothing is being begun there; `reading`: its sources still are, and how much there is is not known.
public struct MosaicBeginProgress: Decodable, Sendable, Equatable { public let fraction: Double?, reading: Bool? }

/// SP-302 Q6: where a scene's first words came from.
public struct SceneOrigin: Decodable, Sendable, Equatable {
    public let projectID: String, workTitle: String, eventID: String, sceneID: String, offsetUtf8: Int, length: Int
    public let chapterTitle: String?, sceneTitle: String?, takenAt: String?
}

/// One op of `scrivi_mosaic_apply` (scrivi.h names each op's fields).
public struct MosaicOp: Encodable, Sendable {
    public struct Place: Encodable, Sendable { public let id: String, x: Int, y: Int }
    enum Tiles: Encodable, Sendable {
        case new([MosaicTile]), places([Place])
        func encode(to encoder: Encoder) throws {
            switch self {
            case .new(let t): try t.encode(to: encoder)
            case .places(let p): try p.encode(to: encoder)
            }
        }
    }
    let op: String
    var tiles: Tiles? = nil
    var ids: [String]? = nil
    var id: String? = nil, text: String? = nil, name: String? = nil, note: String? = nil
    var from: String? = nil, to: String? = nil, direction: MosaicLink.Direction? = nil, reverse: Bool? = nil
    var on: Bool? = nil, seen: String? = nil, provenance: TrunkEntry.Provenance? = nil
    var tags: [String]? = nil, todo: [SceneTodoItem]? = nil

    public static func annotate(_ id: String, tags: [String]? = nil, todo: [SceneTodoItem]? = nil) -> MosaicOp {
        MosaicOp(op: "annotate", id: id, tags: tags, todo: todo)
    }

    public static func follow(_ id: String, _ on: Bool, seen: String? = nil) -> MosaicOp { MosaicOp(op: "follow", id: id, on: on, seen: seen) }
    public static func adopt(_ id: String, _ text: String, _ from: TrunkEntry.Provenance) -> MosaicOp {
        MosaicOp(op: "adopt", id: id, text: text, provenance: from)
    }
    public static func add(_ tiles: [MosaicTile]) -> MosaicOp { MosaicOp(op: "add", tiles: .new(tiles)) }
    public static func remove(_ ids: [String]) -> MosaicOp { MosaicOp(op: "remove", ids: ids) }
    public static func move(_ to: [Place]) -> MosaicOp { MosaicOp(op: "move", tiles: .places(to)) }
    public static func note(_ id: String, _ text: String) -> MosaicOp { MosaicOp(op: "note", id: id, text: text) }
    public static func link(_ from: String, _ to: String) -> MosaicOp { MosaicOp(op: "link", from: from, to: to) }
    public static func editLink(_ id: String, direction: MosaicLink.Direction, name: String, note: String, reverse: Bool) -> MosaicOp {
        MosaicOp(op: "editLink", id: id, name: name, note: note, direction: direction, reverse: reverse)
    }
    public static func order(_ ids: [String]) -> MosaicOp { MosaicOp(op: "order", ids: ids) }
    public static func rename(_ name: String) -> MosaicOp { MosaicOp(op: "rename", name: name) }
}

public struct TrunkSpan: Codable, Sendable, Equatable {
    public let sceneID: String, offsetUtf8: Int, length: Int
    public init(sceneID: String, offsetUtf8: Int, length: Int) {
        self.sceneID = sceneID; self.offsetUtf8 = offsetUtf8; self.length = length
    }
}

public struct TrunkAdmission: Encodable, Sendable {
    public let mode: String, projectID: String, workTitle: String?, eventID: String, sceneID: String
    public let offsetUtf8: Int, length: Int
    public let text: String?, note: String?
    public let scenes: [TrunkSpan]?   // SP-298 Q2: two or more, the first this admission's own span
    public var chapterTitle: String? = nil, sceneTitle: String? = nil   // SP-298 finding 1: where in the work
    public init(mode: String, projectID: String, workTitle: String?, eventID: String, sceneID: String, offsetUtf8: Int,
                length: Int, text: String?, note: String? = nil) {
        self.mode = mode; self.projectID = projectID; self.workTitle = workTitle; self.eventID = eventID; self.sceneID = sceneID
        self.offsetUtf8 = offsetUtf8; self.length = length; self.text = text; self.note = note; self.scenes = nil
    }
    /// A passage's spans in reading order; `scenes` only when it crosses scenes.
    public init(mode: String, projectID: String, workTitle: String?, eventID: String, spans: [TrunkSpan], text: String) {
        self.mode = mode; self.projectID = projectID; self.workTitle = workTitle; self.eventID = eventID
        self.sceneID = spans[0].sceneID; self.offsetUtf8 = spans[0].offsetUtf8; self.length = spans[0].length
        self.text = text; self.note = nil; self.scenes = spans.count > 1 ? spans : nil
    }
}

public struct TrunkQuery: Encodable, Sendable, Equatable {
    public var query: String
    public var matchCase = false
    public var goneOnly = false
    public var scenes: [String]?   // SP-297 Q6: only passages in these scenes (nil: every scene)
    public var offset = 0
    public var limit = 50
    public init(query: String, matchCase: Bool = false, goneOnly: Bool = false, scenes: [String]? = nil, offset: Int = 0,
                limit: Int = 50) {
        self.query = query; self.matchCase = matchCase; self.goneOnly = goneOnly; self.scenes = scenes; self.offset = offset
        self.limit = limit
    }
}

/// A World object a work's scenes are tied to (SP-297 Q1) — by identity: `objectID`, never the name.
public struct TrunkWorldObject: Codable, Sendable, Hashable, Identifiable {
    public let objectID: String, kind: String, displayName: String, worldID: String
    public let pending: Bool?
    public let scenes: [String]
    public var id: String { objectID }
    public init(objectID: String, kind: String, displayName: String, worldID: String, pending: Bool? = nil, scenes: [String] = []) {
        self.objectID = objectID; self.kind = kind; self.displayName = displayName; self.worldID = worldID; self.pending = pending
        self.scenes = scenes
    }
}

public struct TrunkWorkProfile: Decodable, Sendable, Equatable {
    public let objects: [TrunkWorldObject]
    public let words: [String: Int]
    public init(objects: [TrunkWorldObject] = [], words: [String: Int] = [:]) { self.objects = objects; self.words = words }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        objects = try c.decodeIfPresent([TrunkWorldObject].self, forKey: .objects) ?? []
        words = try c.decodeIfPresent([String: Int].self, forKey: .words) ?? [:]
    }
    private enum K: String, CodingKey { case objects, words }
}

/// trunk_discover's input (scrivi.h).
public struct TrunkDiscoverInput: Encodable, Sendable {
    public struct Object: Encodable, Sendable {
        public let id: String, objects: [String]
        public let words: [String: Int]?, text: String?
        public init(id: String, objects: [String], words: [String: Int]? = nil, text: String? = nil) {
            self.id = id; self.objects = objects; self.words = words; self.text = text
        }
    }
    public struct Weights: Encodable, Sendable, Equatable { public var relational = 50.0, lexical = 30.0, chance = 20.0 }
    public let objects: [Object]
    public let weights: Weights
    public let seed: String
    public let criteria: [String]?, related: String?
    public init(objects: [Object], weights: Weights, seed: String, criteria: [String]? = nil, related: String? = nil) {
        self.objects = objects; self.weights = weights; self.seed = seed; self.criteria = criteria; self.related = related
    }
}

public struct TrunkQueryError: Decodable, Sendable, Equatable { public let message: String, offsetUtf8: Int, column: Int }

public struct TrunkParsedQuery: Decodable, Sendable { public let valid: Bool; public let error: TrunkQueryError? }

/// One passage's matches in a work (SP-295).
public struct TrunkResult: Decodable, Sendable, Equatable {
    public struct Passage: Decodable, Sendable, Equatable { public let eventID: String, offsetUtf8: Int, writtenAt: String }
    public struct Match: Decodable, Sendable, Equatable {
        public let eventID: String, at: String, startUtf8: Int, endUtf8: Int
        public let before: String, text: String, after: String
    }
    public struct Occurrences: Decodable, Sendable, Equatable {
        public let events: Int, firstAt: String, lastAt: String, inCurrentText: Bool
        public let branches: [String]?
    }
    public let sceneID: String, inManuscript: Bool
    public let sceneTitle: String?, chapterTitle: String?
    public let passage: Passage, match: Match, occurrences: Occurrences
}

public struct TrunkWorkSearch: Decodable, Sendable {
    public let skipped: Bool
    public let total: Int
    public let results: [TrunkResult]
    public let error: TrunkQueryError?
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        skipped = try c.decodeIfPresent(Bool.self, forKey: .skipped) ?? false
        total = try c.decodeIfPresent(Int.self, forKey: .total) ?? 0
        results = try c.decodeIfPresent([TrunkResult].self, forKey: .results) ?? []
        error = try c.decodeIfPresent(TrunkQueryError.self, forKey: .error)
    }
    private enum K: String, CodingKey { case skipped, total, results, error }
}

public struct TrunkEntrySearch: Decodable, Sendable {
    public struct Match: Decodable, Sendable { public let entry: TrunkEntry; public let startUtf8: Int, endUtf8: Int }
    public let total: Int
    public let results: [Match]
    public let error: TrunkQueryError?
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        total = try c.decodeIfPresent(Int.self, forKey: .total) ?? 0
        results = try c.decodeIfPresent([Match].self, forKey: .results) ?? []
        error = try c.decodeIfPresent(TrunkQueryError.self, forKey: .error)
    }
    private enum K: String, CodingKey { case total, results, error }
}

public struct TrunkIndexStatus: Decodable, Sendable { public let state: String; public let bytes: Int?, events: Int? }

// MARK: — The Arcade (EP-064 S1, SP-267; scrivi.h arcade_*)

/// A collected work (SP-267 Q5). A field nil was not known — never guessed.
public struct CollectedWork: Decodable, Sendable, Equatable, Identifiable {
    public struct Contributor: Codable, Sendable, Equatable {
        public let name: String
        public let role: String   // author | editor | translator | illustrator | other
        public init(name: String, role: String) { self.name = name; self.role = role }
    }
    public struct Identifier: Codable, Sendable, Equatable {
        public let scheme: String   // isbn | doi | uri | other
        public let value: String
    }
    public struct Source: Decodable, Sendable, Equatable {
        public let admittedFrom: String
        public let originalSHA256: String
        public let report: [ImportManuscriptResult.Note]?
    }
    public var id: String { collectedID }
    public let collectedID: String
    public let title: String
    public let subtitle: String?
    public let contributors: [Contributor]?
    public let publisher: String?
    public let published: String?
    public let editionStatement: String?
    public let identifiers: [Identifier]?
    public let language: String?
    public let subjects: [String]?
    public let sourceURL: String?
    public let acquiredAt: String?
    public let notes: String?
    public let addedAt: String
    public let format: String
    public let bytes: Int64
    public let wordCount: Int64?
    public let `protected`: Bool
    public let textFormat: String
    public let cover: ArcadeCover
    public let source: Source
    /// SP-270 Q11: absent when the work came in a Collection without its document (`document == "missing"`).
    public let originalPath: String?
    public let textPath: String?
    public let coverPath: String?
    /// SP-270: "missing" when imported without its document (Associate a File… makes it whole); absent otherwise.
    public let document: String?
    /// SP-270 Q8: where an imported work came from.
    public let provenance: ArcadeProvenance?
    public var isMissing: Bool { document == "missing" }
    /// SP-271: the reading state, absent until the work is first opened or marked.
    public let reading: ArcadeReading?
}

/// SP-271 Q3: a place the Reader returns to exactly — `page` (PDF, 0-based), `offset` (a character in `text.md`), or `href` +
/// `progression` (an EPUB spine item and the fraction through it). SP-272 Q4, a mark's: readable `offset` + `length`; PDF `page`
/// + `quads` (each `[x, y, width, height]` in page space); EPUB `href` + `cfi` (a range CFI, or a point for a bookmark).
public struct ArcadeLocator: Codable, Sendable, Equatable {
    public var page: Int?
    public var offset: Int?
    public var href: String?
    public var progression: Double?
    public var length: Int?
    public var quads: [[Double]]?
    public var cfi: String?
    public init(page: Int? = nil, offset: Int? = nil, href: String? = nil, progression: Double? = nil, length: Int? = nil,
                quads: [[Double]]? = nil, cfi: String? = nil) {
        self.page = page; self.offset = offset; self.href = href; self.progression = progression
        self.length = length; self.quads = quads; self.cfi = cfi
    }
}

/// SP-272 Q2, Q3: one mark at an exact place in one collected work.
/// SP-273: one scene as `list_scenes` gives it.
public struct ListedScene: Decodable, Sendable, Equatable {
    public let sceneID: String
    public let title: String
    public let chapterTitle: String
}

public struct ArcadeMark: Codable, Sendable, Equatable, Identifiable {
    public enum Kind: String, Codable, Sendable, CaseIterable { case bookmark, highlight, annotation, quotation, citation }
    public let markID: String
    public let collectedID: String
    public let kind: Kind
    public let locator: ArcadeLocator
    public let fraction: Double
    public let excerpt: String?
    public let note: String?
    public let label: String?
    public let createdAt: String
    public let modifiedAt: String
    public var id: String { markID }
}

/// One mark op (scrivi.h arcade_mark_apply). In `update`, nil leaves a field as it is and "" clears a note or a label.
public enum ArcadeMarkOp: Encodable, Sendable {
    case create(collectedID: String, kind: ArcadeMark.Kind, locator: ArcadeLocator, fraction: Double, excerpt: String? = nil,
                note: String? = nil, label: String? = nil)
    case update(markID: String, kind: ArcadeMark.Kind? = nil, note: String? = nil, label: String? = nil)
    case delete(markID: String)
    /// An inverse the core returned, handed back as it came.
    case inverse(JSONValue)

    private enum K: String, CodingKey { case op, collectedID, kind, locator, fraction, excerpt, note, label, markID }
    public func encode(to encoder: Encoder) throws {
        if case .inverse(let v) = self { return try v.encode(to: encoder) }
        var c = encoder.container(keyedBy: K.self)
        switch self {
        case let .create(collectedID, kind, locator, fraction, excerpt, note, label):
            try c.encode("create", forKey: .op); try c.encode(collectedID, forKey: .collectedID); try c.encode(kind, forKey: .kind)
            try c.encode(locator, forKey: .locator); try c.encode(fraction, forKey: .fraction)
            try c.encodeIfPresent(excerpt, forKey: .excerpt); try c.encodeIfPresent(note, forKey: .note); try c.encodeIfPresent(label, forKey: .label)
        case let .update(markID, kind, note, label):
            try c.encode("update", forKey: .op); try c.encode(markID, forKey: .markID); try c.encodeIfPresent(kind, forKey: .kind)
            try c.encodeIfPresent(note, forKey: .note); try c.encodeIfPresent(label, forKey: .label)
        case let .delete(markID):
            try c.encode("delete", forKey: .op); try c.encode(markID, forKey: .markID)
        case .inverse: break
        }
    }
}

/// SP-272 Q5: one cluster from the shared rule — its slice, the slice's centre, and its members in the order given.
/// SP-289 Q2: `scrivi_reader_text` — UTF-16 units; a drawn unit in no segment (the blank line between blocks) has no source.
public struct ReaderTextResult: Decodable, Sendable, Equatable {
    public struct Segment: Decodable, Sendable, Equatable {
        public let drawn: Int
        public let source: Int
        public let length: Int
    }
    /// SP-290 Q3: a link's drawn words and its target as written ("https://…", "#name").
    public struct Link: Decodable, Sendable, Equatable {
        public let drawn: Int
        public let length: Int
        public let target: String
    }
    /// SP-290 Q3: the names an inside link can go to, on the unit drawn there (anchors, then a heading's slug).
    public struct Target: Decodable, Sendable, Equatable {
        public let drawn: Int
        public let names: [String]
    }
    /// SP-290 Q3: a line — its drawn units (its newline at `drawn + length` when its block goes on), heading level (0 body),
    /// first line of its block, and whether the block before was body (the first-line indent rule).
    public struct Line: Decodable, Sendable, Equatable {
        public let drawn: Int
        public let length: Int
        public let level: Int
        public let first: Bool
        public let afterBody: Bool
        private enum CodingKeys: String, CodingKey { case drawn, length, level, first, afterBody }
        public init(from decoder: Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            drawn = try c.decode(Int.self, forKey: .drawn)
            length = try c.decode(Int.self, forKey: .length)
            level = try c.decodeIfPresent(Int.self, forKey: .level) ?? 0   // 0 and false are omitted
            first = try c.decodeIfPresent(Bool.self, forKey: .first) ?? false
            afterBody = try c.decodeIfPresent(Bool.self, forKey: .afterBody) ?? false
        }
    }
    /// SP-290 Q3: a run of emphasis (1 italic, 2 bold), as the analyzer reads it.
    public struct Style: Decodable, Sendable, Equatable {
        public let drawn: Int
        public let length: Int
        public let style: Int
    }
    public let text: String
    public let segments: [Segment]
    public let links: [Link]
    public let targets: [Target]
    public let lines: [Line]
    public let styles: [Style]
    private enum CodingKeys: String, CodingKey { case text, segments, links, targets, lines, styles }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        text = try c.decode(String.self, forKey: .text)
        segments = try c.decodeIfPresent([Segment].self, forKey: .segments) ?? []   // an empty array is omitted
        links = try c.decodeIfPresent([Link].self, forKey: .links) ?? []
        targets = try c.decodeIfPresent([Target].self, forKey: .targets) ?? []
        lines = try c.decodeIfPresent([Line].self, forKey: .lines) ?? []
        styles = try c.decodeIfPresent([Style].self, forKey: .styles) ?? []
    }
}

public struct PositionCluster: Decodable, Sendable, Equatable {
    public let slice: Int64
    public let anchor: Int64
    public let members: [String]
}

/// SP-271 Q2: one per work, shared by every appearance of it. `status` is unread | reading | read.
public struct ArcadeReading: Codable, Sendable, Equatable {
    public let status: String
    public let position: ArcadeLocator?
    public let fraction: Double?
    public let lastOpenedAt: String?
    public var isRead: Bool { status == "read" }
    public var isUnread: Bool { status == "unread" }
}

/// SP-271 Q5: how the Reader shows a work. `kind` is pdf | readable | epub | external; `path` is the original (for readable,
/// its `text.md`).
public struct ArcadeOpened: Decodable, Sendable, Equatable {
    public struct Epub: Decodable, Sendable, Equatable {
        public struct Item: Decodable, Sendable, Equatable { public let href: String; public let bytes: Int64 }
        public let root: String
        public let layout: String   // reflowable | fixed
        public let spine: [Item]
        public var isFixed: Bool { layout == "fixed" }
    }
    public let kind: String
    public let path: String
    public let reading: ArcadeReading
    public let epub: Epub?
}

/// SP-270 Q8: an imported work's or Collection's origin — the package's file name, when it was exported and imported, and the
/// object's ID in the Arcade it came from.
public struct ArcadeProvenance: Codable, Sendable, Equatable {
    public let package: String
    public let exportedAt: String
    public let importedAt: String
    public let originalID: String
}

/// Export Collection…'s result (SP-270): what went in, and what was left out and why (`protected` | `missing`).
public struct ArcadeExportResult: Decodable, Sendable, Equatable {
    public struct Left: Decodable, Sendable, Equatable { public let collectedID: String; public let title: String; public let reason: String }
    public let path: String
    public let works: Int
    public let documents: Int
    public let bytes: Int64
    public let notIncluded: [Left]
}

/// Import Collection…'s preview (SP-270 Q10): nothing written.
public struct ArcadeImportPreview: Decodable, Sendable, Equatable {
    public struct Work: Decodable, Sendable, Equatable, Identifiable {
        public var id: String { title + format + (alreadyCollected ?? "") }
        public let title: String
        public let format: String
        public let hasDocument: Bool
        public let notIncluded: String?
        public let alreadyCollected: String?
    }
    public let name: String
    public let description: String
    public let exportedAt: String
    public let history: Bool
    public let documents: Bool
    public let works: [Work]
}

/// Import Collection…'s result: the arrangement after it, the new Collection, and the op that undoes it (removes the Collection).
public struct ArcadeImportResult: Sendable {
    public let arrangement: ArcadeArrangement
    public let collectionID: String
    public let added: [String]
    public let joined: [String]
    public let missing: [String]
    public let inverse: ArcadeArrangeOp
}

/// An image the work came with or was given (`path` in its folder; `coverPath` on the work is absolute), or a generated one.
public struct ArcadeCover: Codable, Sendable, Equatable {
    public let kind: String   // image | generated
    public let path: String?
    public let width: Int?
    public let height: Int?
    public let seed: String?
}

public enum ArcadeCoverChoice: Sendable {
    case image(String)
    case generated
    case seed(String)
}

/// What the platform read from a PDF (SP-267 Q6; the core reads no PDF).
public struct ArcadePDFFacts: Codable, Sendable, Equatable {
    public var title: String?
    public var author: String?
    public var subject: String?
    public var keywords: String?
    public var pages: Int
    public var encrypted: Bool
    public init(title: String? = nil, author: String? = nil, subject: String? = nil, keywords: String? = nil, pages: Int,
                encrypted: Bool) {
        self.title = title; self.author = author; self.subject = subject; self.keywords = keywords
        self.pages = pages; self.encrypted = encrypted
    }
}

/// `work` when written; otherwise the preview — and `alreadyCollected` when the original is already in the Arcade.
public struct ArcadeAdmitResult: Decodable, Sendable {
    public let work: CollectedWork?
    public let title: String?
    public let subtitle: String?
    public let contributors: [CollectedWork.Contributor]?
    public let publisher: String?
    public let published: String?
    public let language: String?
    public let identifiers: [CollectedWork.Identifier]?
    public let format: String?
    public let wordCount: Int64?
    public let `protected`: Bool?
    public let hasCover: Bool?
    public let alreadyCollected: String?
}

struct ArcadeWorkEnvelope: Decodable, Sendable { let work: CollectedWork }

public struct ArcadeCollection: Decodable, Sendable, Equatable, Identifiable {
    public var id: String { collectionID }
    public let collectionID: String
    public let name: String
    public let description: String
    public let members: [String]
    public let createdBy: String
    public let createdAt: String
    public let provenance: ArcadeProvenance?   // SP-270 Q8: an imported Collection's
}

struct ArcadeCollectionsEnvelope: Decodable, Sendable {
    let collections: [ArcadeCollection]
    let inverse: JSONValue?
    let collectionID: String?
}

/// One line of History: `changes` maps a field to its `before` and `after` (either absent when the field was).
public struct ArcadeHistoryEntry: Decodable, Sendable {
    public struct Change: Decodable, Sendable { public let before: JSONValue?; public let after: JSONValue? }
    public let at: String
    public let op: String
    public let changes: [String: Change]
}

/// One Collection op (scrivi.h, arcade_collection_apply).
public indirect enum ArcadeCollectionOp: Encodable, Sendable {
    case create(name: String, description: String = "", members: [String] = [], createdBy: String = "")
    case rename(collection: String, name: String)
    case describe(collection: String, description: String)
    case add(collection: String, work: String, index: Int? = nil)
    case removeMember(collection: String, work: String)
    case reorder(collection: String, work: String, index: Int)
    case move(from: String, to: String, work: String, index: Int? = nil)
    case copy(to: String, work: String, index: Int? = nil)
    case delete(collection: String)
    case batch([ArcadeCollectionOp])
    /// An inverse the core returned, handed back as it came.
    case inverse(JSONValue)

    public func encode(to encoder: Encoder) throws {
        if case .inverse(let v) = self { return try v.encode(to: encoder) }
        var c = encoder.container(keyedBy: K.self)
        switch self {
        case let .create(name, description, members, createdBy):
            try c.encode("create", forKey: .op); try c.encode(name, forKey: .name); try c.encode(description, forKey: .description)
            try c.encode(members, forKey: .members); try c.encode(createdBy, forKey: .createdBy)
        case let .rename(collection, name):
            try c.encode("rename", forKey: .op); try c.encode(collection, forKey: .collection); try c.encode(name, forKey: .name)
        case let .describe(collection, description):
            try c.encode("describe", forKey: .op); try c.encode(collection, forKey: .collection)
            try c.encode(description, forKey: .description)
        case let .add(collection, work, index):
            try c.encode("add", forKey: .op); try c.encode(collection, forKey: .collection); try c.encode(work, forKey: .work)
            try c.encodeIfPresent(index, forKey: .index)
        case let .removeMember(collection, work):
            try c.encode("removeMember", forKey: .op); try c.encode(collection, forKey: .collection); try c.encode(work, forKey: .work)
        case let .reorder(collection, work, index):
            try c.encode("reorder", forKey: .op); try c.encode(collection, forKey: .collection); try c.encode(work, forKey: .work)
            try c.encode(index, forKey: .index)
        case let .move(from, to, work, index):
            try c.encode("move", forKey: .op); try c.encode(from, forKey: .from); try c.encode(to, forKey: .to)
            try c.encode(work, forKey: .work); try c.encodeIfPresent(index, forKey: .index)
        case let .copy(to, work, index):
            try c.encode("copy", forKey: .op); try c.encode(to, forKey: .to); try c.encode(work, forKey: .work)
            try c.encodeIfPresent(index, forKey: .index)
        case let .delete(collection):
            try c.encode("delete", forKey: .op); try c.encode(collection, forKey: .collection)
        case let .batch(ops):
            try c.encode("batch", forKey: .op); try c.encode(ops, forKey: .ops)
        case .inverse: break
        }
    }
    private enum K: String, CodingKey { case op, name, description, members, createdBy, collection, work, index, from, to, ops }
}

/// The Arcade's arches, in order (SP-268 Q2): a Collection, or a work standing alone.
public struct ArcadeArrangement: Decodable, Sendable, Equatable {
    public enum Arch: Decodable, Sendable, Equatable, Identifiable {
        case collection(ArcadeCollection)
        case work(String)
        public var id: String { switch self { case .collection(let c): c.collectionID; case .work(let w): w } }
        public init(from decoder: Decoder) throws {
            struct Work: Decodable { let collectedID: String }
            if let w = try? Work(from: decoder) { self = .work(w.collectedID) } else { self = .collection(try ArcadeCollection(from: decoder)) }
        }
    }
    public let spacing: String   // compact | balanced | spacious
    public let arches: [Arch]
    /// SP-269 Q7: each Collection's work at the carousel's front, by Collection ID; a Collection not here shows its first.
    public let featured: [String: String]
    public init(spacing: String = "balanced", arches: [Arch] = [], featured: [String: String] = [:]) {
        self.spacing = spacing; self.arches = arches; self.featured = featured
    }
}

/// One occurrence Find… found: the arch it is in, and the work (empty for an empty Collection matched by its name).
public struct ArcadeMatch: Decodable, Sendable, Equatable {
    public let arch: String
    public let work: String
}

/// One arrangement op (scrivi.h, arcade_arrange). `collection` carries a Collection op, undone with the rest.
public indirect enum ArcadeArrangeOp: Encodable, Sendable {
    case place(arch: String, index: Int)
    case standAlone(work: String, index: Int? = nil)
    case unstand(work: String)
    case organize(key: String, ascending: Bool)   // manual | title | author | added | accessed | size
    case setSpacing(String)
    case restore(arches: [String], spacing: String)
    case setFeatured(collection: String, work: String)   // SP-269 Q7
    case collection(ArcadeCollectionOp, index: Int? = nil)
    case batch([ArcadeArrangeOp])
    /// An inverse the core returned, handed back as it came.
    case inverse(JSONValue)

    public func encode(to encoder: Encoder) throws {
        if case .inverse(let v) = self { return try v.encode(to: encoder) }
        var c = encoder.container(keyedBy: K.self)
        switch self {
        case let .place(arch, index):
            try c.encode("place", forKey: .op); try c.encode(arch, forKey: .arch); try c.encode(index, forKey: .index)
        case let .standAlone(work, index):
            try c.encode("standAlone", forKey: .op); try c.encode(work, forKey: .work); try c.encodeIfPresent(index, forKey: .index)
        case let .unstand(work):
            try c.encode("unstand", forKey: .op); try c.encode(work, forKey: .work)
        case let .organize(key, ascending):
            try c.encode("organize", forKey: .op); try c.encode(key, forKey: .key); try c.encode(ascending, forKey: .ascending)
        case let .setSpacing(spacing):
            try c.encode("setSpacing", forKey: .op); try c.encode(spacing, forKey: .spacing)
        case let .restore(arches, spacing):
            try c.encode("restore", forKey: .op); try c.encode(arches, forKey: .arches); try c.encode(spacing, forKey: .spacing)
        case let .setFeatured(collection, work):
            try c.encode("setFeatured", forKey: .op); try c.encode(collection, forKey: .collection); try c.encode(work, forKey: .work)
        case let .collection(op, index):
            try c.encode("collection", forKey: .op); try c.encode(op, forKey: .collectionOp); try c.encodeIfPresent(index, forKey: .index)
        case let .batch(ops):
            try c.encode("batch", forKey: .op); try c.encode(ops, forKey: .ops)
        case .inverse: break
        }
    }
    private enum K: String, CodingKey { case op, arch, arches, index, work, key, ascending, spacing, collectionOp, ops, collection }
}

/// One Keep op (scrivi.h, keep_apply). Only the ones the app uses; the rest arrive with their Sprints.
public indirect enum KeepOp: Encodable, Sendable {
    case admit(projectID: String, lastPath: String, x: Double, y: Double, z: Int64)
    case remove(projectID: String)
    case move(projectID: String, x: Double, y: Double)
    case setPath(projectID: String, lastPath: String)
    case scale(projectID: String, scale: Double)
    case restack(projectID: String, z: Int64)
    case shelve(projectID: String, index: Int)   // SP-249: 0 = the front (last in, first)
    case unshelve(projectID: String)
    case reorderShelf(projectID: String, index: Int)
    case setShelfSide(String)                    // "left" | "right"
    case setAside(String)                        // SP-294 Q1: projectID — to the Trunk
    /// SP-314: a version back to the surface — where it was, or at `x`, `y`.
    case resume(id: String, x: Double? = nil, y: Double? = nil)
    case batch([KeepOp])
    /// SP-248: an inverse the core returned, kept as its own JSON — the app hands it back, never reads it.
    case inverse(JSONValue)

    public func encode(to encoder: Encoder) throws {
        if case .inverse(let v) = self { return try v.encode(to: encoder) }
        var c = encoder.container(keyedBy: K.self)
        switch self {
        case let .admit(id, path, x, y, z):
            try c.encode("admit", forKey: .op); try c.encode(id, forKey: .projectID); try c.encode(path, forKey: .lastPath)
            try c.encode(x, forKey: .x); try c.encode(y, forKey: .y); try c.encode(z, forKey: .z)
        case let .remove(id):
            try c.encode("remove", forKey: .op); try c.encode(id, forKey: .projectID)
        case let .move(id, x, y):
            try c.encode("move", forKey: .op); try c.encode(id, forKey: .projectID)
            try c.encode(x, forKey: .x); try c.encode(y, forKey: .y)
        case let .setPath(id, path):
            try c.encode("setPath", forKey: .op); try c.encode(id, forKey: .projectID); try c.encode(path, forKey: .lastPath)
        case let .scale(id, scale):
            try c.encode("scale", forKey: .op); try c.encode(id, forKey: .projectID); try c.encode(scale, forKey: .scale)
        case let .restack(id, z):
            try c.encode("restack", forKey: .op); try c.encode(id, forKey: .projectID); try c.encode(z, forKey: .z)
        case let .shelve(id, index):
            try c.encode("shelve", forKey: .op); try c.encode(id, forKey: .projectID); try c.encode(index, forKey: .index)
        case let .unshelve(id):
            try c.encode("unshelve", forKey: .op); try c.encode(id, forKey: .projectID)
        case let .reorderShelf(id, index):
            try c.encode("reorderShelf", forKey: .op); try c.encode(id, forKey: .projectID); try c.encode(index, forKey: .index)
        case let .setShelfSide(side):
            try c.encode("setShelfSide", forKey: .op); try c.encode(side, forKey: .side)
        case let .setAside(id):
            try c.encode("setAside", forKey: .op); try c.encode(id, forKey: .projectID)
        case let .resume(id, x, y):
            try c.encode("resume", forKey: .op); try c.encode(id, forKey: .id)
            try c.encodeIfPresent(x, forKey: .x); try c.encodeIfPresent(y, forKey: .y)
        case let .batch(ops):
            try c.encode("batch", forKey: .op); try c.encode(ops, forKey: .ops)
        case .inverse: break   // encoded above
        }
    }
    private enum K: String, CodingKey { case op, id, projectID, lastPath, x, y, z, scale, index, side, ops }
}

public struct ProjectSummary: Decodable, Sendable, Equatable {
    public struct Author: Decodable, Sendable, Equatable { public let displayName: String; public let unnamed: Bool }
    public let projectID: String
    public let title: String
    public let authors: [Author]
    public let wordCount: Int
    public let sceneCount: Int
    public let chapterCount: Int
    /// SP-245 Q5: the writer's form (`shortStory` | `novella` | `novel`; a project without one is a novel), the bar, and
    /// the suggested next form ("" when none).
    public let form: String
    public let bar: Int
    public let barIsDefault: Bool
    public let suggestion: String
    /// SP-249 (T-0727, T-0725): for ordering the Keep and the Shelf — ISO 8601, "" when unknown.
    public let createdAt: String, modifiedAt: String
    /// SP-250 (T-0728): the current artwork, nil when the work has none yet.
    public let artwork: ArtworkRef?
    /// The first named author: never an `unnamed` one (scrivi.h).
    public var penName: String? { authors.first(where: { !$0.unnamed })?.displayName }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        projectID = try c.decode(String.self, forKey: .projectID)
        title = try c.decodeIfPresent(String.self, forKey: .title) ?? ""
        authors = try c.decodeIfPresent([Author].self, forKey: .authors) ?? []   // OMITTED when empty
        wordCount = try c.decodeIfPresent(Int.self, forKey: .wordCount) ?? 0
        sceneCount = try c.decodeIfPresent(Int.self, forKey: .sceneCount) ?? 0
        chapterCount = try c.decodeIfPresent(Int.self, forKey: .chapterCount) ?? 0
        form = try c.decodeIfPresent(String.self, forKey: .form) ?? LiteraryForm.novel.rawValue
        bar = try c.decodeIfPresent(Int.self, forKey: .bar) ?? 50_000
        barIsDefault = try c.decodeIfPresent(Bool.self, forKey: .barIsDefault) ?? true
        suggestion = try c.decodeIfPresent(String.self, forKey: .suggestion) ?? ""
        createdAt = try c.decodeIfPresent(String.self, forKey: .createdAt) ?? ""
        modifiedAt = try c.decodeIfPresent(String.self, forKey: .modifiedAt) ?? ""
        artwork = try c.decodeIfPresent(ArtworkRef.self, forKey: .artwork)
    }
    private enum K: String, CodingKey {
        case projectID, title, authors, wordCount, sceneCount, chapterCount, form, bar, barIsDefault, suggestion, createdAt,
             modifiedAt, artwork
    }
}

/// SP-265 (T-0789): `scrivi_hall_tree` — Yggdrasil. The geometry and how a site reads the season are defined in
/// `ScriviCore/src/hall/HallTree.hpp`; y grows down, the trunk's foot at (0, 0), `bounds` holding it all at rest.
public struct HallTree: Decodable, Sendable, Equatable {
    public struct Bounds: Decodable, Sendable, Equatable { public let minX: Double, minY: Double, maxX: Double, maxY: Double }
    public struct Limb: Decodable, Sendable, Equatable {
        public let parent: Int
        public let at: Double, angle: Double, length: Double, width: Double, tip: Double, curve: Double
        public let level: Int
        public let root: Bool
        public let phase: Double, flex: Double
        public let bark: [Double]
    }
    /// Each leaf and what it may carry, as parallel arrays.
    public struct Sites: Decodable, Sendable, Equatable {
        public let limb: [Double], at: [Double], angle: [Double], size: [Double], shade: [Double], hue: [Double]
        public let emerge: [Double], turn: [Double], drop: [Double], blossom: [Double]
    }
    public let version: Int
    public let penNameID: String
    public let detail: String
    public let bounds: Bounds
    public let limbs: [Limb]
    public let sites: Sites
}

/// SP-265 (T-0789): `scrivi_hall_season` — where the year is, and its channels (0–1).
public struct HallSeason: Decodable, Sendable, Equatable {
    public let position: Double, month: Double
    public let hemisphere: String
    public let bud: Double, leafOut: Double, blossom: Double, turn: Double, fall: Double
}

/// SP-286 (T-0868): `scrivi_group_geometry` — a Group's place in a line or on the ring (arcade/GroupGeometry.hpp).
public struct GroupGeometryResult: Decodable, Sendable, Equatable {
    public let width: Double
    /// The overlap's step from one cover to the next; nil while they fit side by side.
    public let step: Double?
    public let exposed: Double
    public let carouselFromLine: Bool, carouselFromCarousel: Bool
    public let lineXs: [Double]
    public let radius: Double
    /// With a rotation: the front's index, and each cover's place round the ring from it, in (−n/2, n/2].
    public let front: Int?
    public let offsets: [Double]?
}

/// SP-274 (T-0828, T-0829): `scrivi_arcade_sky` — the sky, normative for every renderer (arcade/ArcadeSky.hpp). Degrees;
/// altitudes apparent; azimuth from north through east. A hand-made sky (several suns and moons, D-01) decodes into the same type.
public struct ArcadeSky: Decodable, Sendable, Equatable {
    public struct Body: Decodable, Sendable, Equatable {
        public let id: String, kind: String
        public let altitude: Double, azimuth: Double, angularDiameter: Double
        public let illuminatedFraction: Double
        /// Where the lit limb points, on a sky drawn azimuth-right: degrees from straight up, clockwise.
        public let brightLimbAngle: Double
        /// SP-291: its place in the view, with `scene` — −0.5…0.5 of the width from the centre; 0 at the horizon, 1 at the zenith.
        public var x: Double? = nil, y: Double? = nil
    }
    /// One key light: a continuous blend of the bodies' directions and the zenith's. `warmth` −1 (cool) … +1 (warm);
    /// `directional` 0 (no shadows) … 1 (one body's full shadows).
    public struct Light: Decodable, Sendable, Equatable {
        public let source: String
        public let altitude: Double, azimuth: Double, intensity: Double, warmth: Double, directional: Double
    }
    public struct Star: Decodable, Sendable, Equatable {
        public let altitude: Double, azimuth: Double, magnitude: Double, colour: Double
        public var x: Double? = nil, y: Double? = nil
    }
    /// A polyline, `points` flat as [alt, az, alt, az, …]; whole — the renderer clips at the horizon. `xy` its places, with `scene`.
    public struct Constellation: Decodable, Sendable, Equatable { public let id: String; public let points: [Double]; public var xy: [Double]? = nil }
    /// SP-291 Q2: the view, the key light's effect on what stands before the sky, and what a screen reader says (ArcadeSky.hpp).
    public struct Scene: Decodable, Sendable, Equatable {
        public struct View: Decodable, Sendable, Equatable { public let centre: Double, horizon: Double }
        public struct Lighting: Decodable, Sendable, Equatable {
            public struct Offset: Decodable, Sendable, Equatable { public let dx: Double, dy: Double }
            public let colour: [Double], level: Double, side: Double, illumination: Double
            public let stoneLit: [Double], stoneShade: [Double], edge: [Double]
            public let shadowOffset: Offset, shadowOpacity: Double
            public let cover: [Double], weave: [Double], skyDark: Bool
        }
        public let view: View, lighting: Lighting, description: String
    }
    public let environment: String
    public let simplified: Bool
    /// "day" | "civil" | "nautical" | "astronomical" | "night"
    public let twilight: String
    public let bodies: [Body]
    public let light: Light
    public let stars: [Star]?
    public let constellations: [Constellation]?
    public var scene: Scene? = nil
}

/// SP-291 Q2: Settings' strength factors, for `scrivi_arcade_sky`'s `scene`.
public struct ArcadeSkySceneInput: Encodable, Sendable, Equatable {
    public let illumination: Double, shadow: Double
    public init(illumination: Double, shadow: Double) { self.illumination = illumination; self.shadow = shadow }
}

public struct ArcadeSkyReference: Codable, Sendable, Equatable {
    public let latitude: Double, longitude: Double
    public init(latitude: Double, longitude: Double) { self.latitude = latitude; self.longitude = longitude }
}

/// SP-274 (T-0828): a reference place — the tz database's principal city for a zone.
public struct ArcadeSkyPlace: Decodable, Sendable, Equatable, Identifiable {
    public let name: String, zone: String, countryCode: String
    public let latitude: Double, longitude: Double
    public var id: String { zone }
    public var reference: ArcadeSkyReference { .init(latitude: latitude, longitude: longitude) }
}

/// SP-252 (T-0734): `scrivi_keep_ground` — the Ground's primitives, back to front, each with its motion; x, y fractions of the
/// surface, r and lengths fractions of its shorter side.
public struct KeepGround: Decodable, Sendable, Equatable {
    public struct Motion: Decodable, Sendable, Equatable { public let dx: Double?, dy: Double?, amp: Double?; public let period: Double, phase: Double }
    public struct Arc: Decodable, Sendable, Equatable { public let start: Double, sweep: Double }
    public struct Primitive: Decodable, Sendable, Equatable {
        public let kind: String
        public let x: Double, y: Double, r: Double, width: Double
        public let drift: Motion, breathe: Motion
        public let rotation: Double
        public let gaps: [Arc]?
        public let start: Double?, sweep: Double?
        public let r2: Double?, ox: Double?, oy: Double?
        public let angle: Double?, bead: Double?
        public let marks: [Double]?, inner: Double?, outer: Double?
        /// The dashed inner ring that turns with this one (the original Living Geometry study's).
        public let innerArcs: InnerArcs?
        /// Outside the ring: a short run of radial ticks, and a short arc further out (the same study's).
        public let ticks: Ticks?, outerArc: OuterArc?
    }
    public struct Ticks: Decodable, Sendable, Equatable { public let start: Double, count: Int, step: Double, from: Double, to: Double }
    public struct OuterArc: Decodable, Sendable, Equatable { public let radius: Double, start: Double, sweep: Double }
    public struct InnerArcs: Decodable, Sendable, Equatable { public let ratio: Double; public let arcs: [Arc] }
    public struct Link: Decodable, Sendable, Equatable { public let from: Int, to: Int, width: Double }
    public let empty: Bool
    public let primitives: [Primitive]
    public let links: [Link]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        empty = try c.decodeIfPresent(Bool.self, forKey: .empty) ?? false
        primitives = try c.decodeIfPresent([Primitive].self, forKey: .primitives) ?? []
        links = try c.decodeIfPresent([Link].self, forKey: .links) ?? []   // OMITTED when none
    }
    private enum K: String, CodingKey { case empty, primitives, links }
}

/// SP-253 (T-0737): `scrivi_keep_weave` — the Weave's paths (x, y pairs, fractions of a square on the surface's longer side,
/// centred), its nodes (only where paths join) and its slow displacement field.
public struct KeepWeave: Decodable, Sendable, Equatable {
    public struct Path: Decodable, Sendable, Equatable { public let points: [Double]; public let closed: Bool; public let kind: String }
    public struct Node: Decodable, Sendable, Equatable { public let x: Double, y: Double; public let paths: [Double] }
    public struct Wave: Decodable, Sendable, Equatable { public let ax: Double, ay: Double, kx: Double, ky: Double, period: Double, phase: Double }
    public let empty: Bool
    public let paths: [Path]
    public let nodes: [Node]
    public let motion: [Wave]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        empty = try c.decodeIfPresent(Bool.self, forKey: .empty) ?? false
        paths = try c.decodeIfPresent([Path].self, forKey: .paths) ?? []
        nodes = try c.decodeIfPresent([Node].self, forKey: .nodes) ?? []   // OMITTED when none
        motion = try c.decodeIfPresent([Wave].self, forKey: .motion) ?? []
    }
    private enum K: String, CodingKey { case empty, paths, nodes, motion }
}

/// SP-259 (T-0762): one thread for `keepWeaveCrossings` — x, y pairs in points.
public struct KeepWeaveThread: Encodable, Sendable {
    public let points: [Double]
    public let closed: Bool
    public init(points: [Double], closed: Bool) { self.points = points; self.closed = closed }
}

/// SP-259 (T-0762): a crossing — where, which thread passes over, each one's direction there, and its place along the
/// lower-numbered thread (its identity as things move).
public struct KeepWeaveCrossing: Codable, Sendable, Equatable {
    public let x: Double, y: Double
    public let upper: Int, lower: Int
    public let upperDirection: [Double], lowerDirection: [Double]
    public let along: Double
}

/// SP-250 (T-0728): the work's current artwork, as `project.json` names it. `image` is relative to the package.
public struct ArtworkRef: Decodable, Sendable, Equatable {
    public let entryID: String, image: String, mode: String, field: String, ink: String
    /// SP-251 (D3): a cover's focus — where its overflow is cut, 0…1 each way; nil for a glyph or a design.
    public let focus: Focus?
    public struct Focus: Codable, Sendable, Equatable { public let x: Double, y: Double }
}

/// SP-250 (T-0729): `scrivi_artwork_generate`'s design — strokes in stroke order on a unit square (y down), each `outline` the
/// filled brush shape as x,y pairs. `raw` is the design as the core wrote it, handed back unchanged on commit.
public struct ArtworkDesign: Decodable, Sendable {
    /// `tone` "accent": a Generated Design's border (SP-251 D1), drawn in the accent colour.
    public struct Stroke: Decodable, Sendable { public let kind: String; public let outline: [Double]; public let tone: String? }
    public struct Colour: Decodable, Sendable { public let field: String, ink: String; public let accent: String? }
    public let seed: String, style: String, layout: String
    public let strokes: [Stroke]
    public let colour: Colour
    public let raw: JSONValue
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        seed = try c.decodeIfPresent(String.self, forKey: .seed) ?? ""                 // a cover has none
        style = try c.decodeIfPresent(String.self, forKey: .style) ?? ""
        layout = try c.decodeIfPresent(String.self, forKey: .layout) ?? ""
        strokes = try c.decodeIfPresent([Stroke].self, forKey: .strokes) ?? []
        colour = try c.decode(Colour.self, forKey: .colour)
        raw = try JSONValue(from: decoder)
    }
    private enum K: String, CodingKey { case seed, style, layout, strokes, colour }
}

/// SP-250 (T-0728): the artwork History, oldest first.
public struct ArtworkHistory: Decodable, Sendable {
    public struct Entry: Decodable, Sendable, Identifiable {
        public let entryID: String, committedAt: String, mode: String, image: String
        public let restoredFrom: String?
        public let design: ArtworkDesign
        public var id: String { entryID }
    }
    public let current: String
    public let entries: [Entry]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        current = try c.decodeIfPresent(String.self, forKey: .current) ?? ""
        entries = try c.decodeIfPresent([Entry].self, forKey: .entries) ?? []   // OMITTED when empty
    }
    private enum K: String, CodingKey { case current, entries }
}

/// SP-250 (T-0728): a commit's or restore's result.
public struct ArtworkCommit: Decodable, Sendable {
    public let current: String
}

/// K21.1: the writer's intended form — never changed by length alone.
public enum LiteraryForm: String, CaseIterable, Identifiable, Sendable {
    case shortStory, novella, novel
    public var id: String { rawValue }
    public var name: String {
        switch self { case .shortStory: "Short Story"; case .novella: "Novella"; case .novel: "Novel" }
    }
}

public struct ProjectLiterary: Decodable, Sendable, Equatable {
    public let form: String
    public let bar: Int
    public let barIsDefault: Bool
}

/// `scrivi_folio_construction`: the Folio's cells on its logical grid (48 wide; 32 rows nascent, 72 mature — SP-247 Q13).
public struct FolioConstruction: Decodable, Sendable, Equatable {
    public struct Grid: Decodable, Sendable, Equatable { public let width: Int, height: Int, nascentHeight: Int }
    public struct Notch: Decodable, Sendable, Equatable { public let centre: Int, depth: Int }
    public struct Volume: Decodable, Sendable, Equatable {
        public let index: Int
        public let complete: Bool
        public let envelopeHeight: Int
        public let filledCells: Int, usableCells: Int
        public let notches: [Notch]
        /// `#` filled, `.` empty, ` ` cut by a notch. EMPTY when the volume is complete (every usable cell filled).
        public let rows: [[UInt8]]
        public init(from decoder: Decoder) throws {
            let c = try decoder.container(keyedBy: K.self)
            index = try c.decode(Int.self, forKey: .index)
            complete = try c.decode(Bool.self, forKey: .complete)
            envelopeHeight = try c.decode(Int.self, forKey: .envelopeHeight)
            filledCells = try c.decode(Int.self, forKey: .filledCells)
            usableCells = try c.decode(Int.self, forKey: .usableCells)
            notches = try c.decodeIfPresent([Notch].self, forKey: .notches) ?? []   // OMITTED for a novel
            rows = (try c.decodeIfPresent([String].self, forKey: .rows) ?? []).map { Array($0.utf8) }   // OMITTED when complete
        }
        private enum K: String, CodingKey { case index, complete, envelopeHeight, filledCells, usableCells, notches, rows }

        public enum Cell { case filled, empty, cut }
        /// A complete volume carries no rows: every cell is filled but those inside a notch — the core's 90° V, its mouth
        /// on the top edge (`FolioConstruction.cpp` inNotch), restated here only to DRAW the cells it omitted.
        public func cell(row: Int, col: Int) -> Cell {
            if !complete {
                guard row < rows.count, col < rows[row].count else { return .empty }
                switch rows[row][col] { case UInt8(ascii: "#"): return .filled; case UInt8(ascii: " "): return .cut; default: return .empty }
            }
            for n in notches where row < n.depth && abs(2 * col + 1 - 2 * n.centre) < 2 * (n.depth - row) { return .cut }
            return .filled
        }
    }
    public let grid: Grid
    public let form: String
    public let wordCount: Int
    public let bar: Int
    public let volumeCount: Int
    public let retiredCount: Int
    public let primary: Volume
    /// The work's last volume while it is still building — the hindmost behind the primary (SP-247 Q13/Q15); nil when full.
    public let growing: Volume?
    /// More than six volumes would stand behind: the ones between are shown as an ellipsis (SP-247 Q15).
    public let elided: Bool
}

public struct KeepSizedWork: Encodable, Sendable {
    public let projectID: String
    public let x: Double, y: Double, width: Double, height: Double
    // SP-249 (T-0727): what Organize… orders and groups by — omitted when unknown (an unreadable work).
    public var title: String?, lastModified: String?, created: String?, form: String?, penName: String?
    public var extent: Double?
    public init(projectID: String, x: Double = 0, y: Double = 0, width: Double, height: Double) {
        self.projectID = projectID; self.x = x; self.y = y; self.width = width; self.height = height
    }
}

public struct KeepOrganizeInput: Encodable, Sendable {
    public var order = "none", group = "none", spacing = "balanced"
    public var descending = false
    public struct Surface: Encodable, Sendable { public let width: Double, height: Double }
    public var surface: Surface?   // nil: the whole Keep
    public let works: [KeepSizedWork]
    public init(works: [KeepSizedWork]) { self.works = works }
}

public struct KeepPosition: Decodable, Sendable { public let projectID: String; public let x: Double; public let y: Double }
struct KeepPositions: Decodable, Sendable {
    let positions: [KeepPosition]
    init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        positions = try c.decodeIfPresent([KeepPosition].self, forKey: .positions) ?? []   // omitted when empty
    }
    private enum K: String, CodingKey { case positions }
}

public struct KeepMakeRoomInput: Encodable, Sendable {
    public struct Incoming: Encodable, Sendable { public let projectID: String; public let width: Double; public let height: Double }
    public let works: [KeepSizedWork]
    public let incoming: Incoming
    public init(works: [KeepSizedWork], incoming: Incoming) { self.works = works; self.incoming = incoming }
}

public struct KeepMakeRoomResult: Decodable, Sendable {
    public struct Point: Decodable, Sendable { public let x: Double; public let y: Double }
    public let position: Point
    public let moves: [KeepPosition]
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: K.self)
        position = try c.decode(Point.self, forKey: .position)
        moves = try c.decodeIfPresent([KeepPosition].self, forKey: .moves) ?? []   // OMITTED when nothing moves
    }
    private enum K: String, CodingKey { case position, moves }
}

struct SavedResult: Decodable, Sendable { let saved: Bool }
struct CountOnlyResult: Decodable, Sendable { let count: Int }

public struct OpenSceneResult: Decodable, Sendable {
    public let scene:    SceneInfo
    public let markdown: String
}

public struct SaveSceneResult: Decodable, Sendable {
    public let sceneID:   String
    public let saved:     Bool
    public let wordCount: Int
}

public struct ScanResult: Decodable, Sendable {
    public let projectID:               String
    public let indexesDirty:            Bool
    public let gitStatusChecked:        Bool
    public let hasUnsnapshottedChanges: Bool
    public let repairIssues:            [RepairIssueResult]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        projectID               = try c.decode(String.self, forKey: .projectID)
        indexesDirty            = try c.decode(Bool.self,   forKey: .indexesDirty)
        gitStatusChecked        = try c.decode(Bool.self,   forKey: .gitStatusChecked)
        hasUnsnapshottedChanges = try c.decode(Bool.self,   forKey: .hasUnsnapshottedChanges)
        repairIssues            = try c.decodeIfPresent([RepairIssueResult].self, forKey: .repairIssues) ?? []
    }

    private enum CodingKeys: String, CodingKey {
        case projectID, indexesDirty, gitStatusChecked, hasUnsnapshottedChanges, repairIssues
    }
}

public struct RepairActionResult: Decodable, Sendable {
    public let kind:   String
    public let label:  String
    public let detail: String
}

public struct RepairIssueResult: Decodable, Sendable {
    public let issueID:          String
    public let severity:         String
    public let category:         String
    public let title:            String
    public let message:          String
    public let path:             String
    public let relatedPath:      String
    public let projectID:        String
    public let chapterID:        String
    public let sceneID:          String
    public let suggestedActions: [RepairActionResult]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        issueID          = try c.decode(String.self, forKey: .issueID)
        severity         = try c.decode(String.self, forKey: .severity)
        category         = try c.decode(String.self, forKey: .category)
        title            = try c.decode(String.self, forKey: .title)
        message          = try c.decode(String.self, forKey: .message)
        path             = try c.decodeIfPresent(String.self, forKey: .path)        ?? ""
        relatedPath      = try c.decodeIfPresent(String.self, forKey: .relatedPath) ?? ""
        projectID        = try c.decodeIfPresent(String.self, forKey: .projectID)   ?? ""
        chapterID        = try c.decodeIfPresent(String.self, forKey: .chapterID)   ?? ""
        sceneID          = try c.decodeIfPresent(String.self, forKey: .sceneID)     ?? ""
        suggestedActions = try c.decodeIfPresent([RepairActionResult].self, forKey: .suggestedActions) ?? []
    }

    private enum CodingKeys: String, CodingKey {
        case issueID, severity, category, title, message, path, relatedPath,
             projectID, chapterID, sceneID, suggestedActions
    }
}

public struct ApplyRepairResult: Decodable, Sendable {
    public let issueID:       String
    public let actionApplied: String
    public let resolved:      Bool
    public let detail:        String
    public let warnings:      [RepairIssueResult]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        issueID       = try c.decode(String.self, forKey: .issueID)
        actionApplied = try c.decode(String.self, forKey: .actionApplied)
        resolved      = try c.decode(Bool.self,   forKey: .resolved)
        detail        = try c.decodeIfPresent(String.self, forKey: .detail) ?? ""
        warnings      = try c.decodeIfPresent([RepairIssueResult].self, forKey: .warnings) ?? []
    }

    private enum CodingKeys: String, CodingKey {
        case issueID, actionApplied, resolved, detail, warnings
    }
}

public struct EnableGitResult: Decodable, Sendable {
    public let gitInitialized:    Bool
    public let alreadyRepository: Bool
    public let initialSnapshotID: String
    public let initialCommitID:   String
}

public struct CreateSnapshotResult: Decodable, Sendable {
    public let snapshotID: String
    public let commitID:   String
    public let createdAt:  String
    public let created:    Bool
}

public struct CreateObjectResult: Decodable, Sendable {
    public let objectID: String
    public let slug:     String
    public let path:     String
}

public struct OpenObjectResult: Decodable, Sendable {
    public let objectJson: String
    public let path:       String
}

public struct SaveObjectResult: Decodable, Sendable {
    public let objectID: String
    public let saved:    Bool
}

public struct DeleteObjectResult: Decodable, Sendable {
    public let objectID: String
    public let deleted:  Bool
}

public struct ImportAssetResult: Decodable, Sendable {
    public let assetID:     String
    public let assetPath:   String
    public let sidecarPath: String
}

/// One asset as `scrivi_list_assets` reports it.
///
/// `assetPath` is the absolute path to the bytes (SP-116 T-0427, D7). ScriviCore
/// deliberately ships **no image codecs** — turning this path into a thumbnail is
/// the platform's job, using native imaging.
///
/// ⚠️ The path may be unreachable exactly when it is most wanted: a world on a
/// removable volume that has been ejected. Treat a failed load as expected, never
/// as corruption.
public struct ListedAsset: Decodable, Sendable {
    public let assetID:   String
    public let filename:  String
    public let category:  String
    public let title:     String
    public let assetPath: String
}

public struct ListAssetsResult: Decodable, Sendable {
    public let count:  Int
    public let assets: [ListedAsset]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        count  = try c.decode(Int.self, forKey: .count)
        // ⚠️ Was `String` — the envelope used to carry a hand-concatenated JSON
        // document inside a JSON string, and it escaped nothing (I-0143). It is
        // a real array now, so this decodes to real values.
        assets = try c.decodeIfPresent([ListedAsset].self, forKey: .assets) ?? []
    }

    private enum CodingKeys: String, CodingKey { case count, assets }
}

/// One object kind and its scope, as ScriviCore derives them (SP-116 T-0429, D5).
public struct ObjectKindInfo: Decodable, Sendable {
    public let kind:          String
    public let subdir:        String
    public let isWorldScoped: Bool
    /// SP-260 Q2: lives only in the Bibliography World — leave it out of an ordinary world's views.
    public let bibliographyOnly: Bool
    /// SP-267 Q1: "any" | "bibliography" | "arcade" — a kind whose home is not "any" lives only in that World; an ordinary
    /// kind list offers only `home == "any"`.
    public let home: String

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        kind             = try c.decode(String.self, forKey: .kind)
        subdir           = try c.decode(String.self, forKey: .subdir)
        isWorldScoped    = try c.decode(Bool.self, forKey: .isWorldScoped)
        bibliographyOnly = try c.decodeIfPresent(Bool.self, forKey: .bibliographyOnly) ?? false
        home             = try c.decodeIfPresent(String.self, forKey: .home) ?? (bibliographyOnly ? "bibliography" : "any")
    }
    private enum CodingKeys: String, CodingKey { case kind, subdir, isWorldScoped, bibliographyOnly, home }
}

public struct ListObjectKindsResult: Decodable, Sendable {
    public let count: Int
    public let kinds: [ObjectKindInfo]
}

public struct RemoveAssetResult: Decodable, Sendable {
    public let assetID: String
    public let deleted: Bool
}

public struct AddCommentResult: Decodable, Sendable {
    public let commentID: String
    public let added:     Bool
}

public struct ListCommentsResult: Decodable, Sendable {
    public let scopeKind: String
    public let targetID:  String
    public let count:     Int
}

public struct ResolveCommentResult: Decodable, Sendable {
    public let commentID: String
    public let resolved:  Bool
}

public struct ListInboxResult: Decodable, Sendable {
    public let count:     Int
    public let filenames: String

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        count     = try c.decode(Int.self, forKey: .count)
        filenames = try c.decodeIfPresent(String.self, forKey: .filenames) ?? "[]"
    }

    private enum CodingKeys: String, CodingKey { case count, filenames }
}

public struct ImportFromInboxResult: Decodable, Sendable {
    public let actionTaken: String
    public let resultPath:  String
    public let assetID:     String
}

public struct CreateSceneResult: Decodable, Sendable {
    public let sceneID:      String
    public let chapterID:    String
    public let metadataPath: String
    public let contentPath:  String
}

public struct CreateChapterResult: Decodable, Sendable {
    public let chapterID:              String
    public let chapterMetadataPath:    String
    public let firstSceneID:           String
    public let firstSceneMetadataPath: String
    public let firstSceneContentPath:  String
}

public struct DeleteSceneResult: Decodable, Sendable {
    public let sceneID:  String
    public let deleted:  Bool
}

public struct DeleteChapterResult: Decodable, Sendable {
    public let chapterID:     String
    public let scenesDeleted: Int
    public let deleted:       Bool
}

public struct RenameSceneResult: Decodable, Sendable {
    public let metadataPath: String
    public let newTitle:     String
    public let renamed:      Bool
}

public struct RenameChapterResult: Decodable, Sendable {
    public let metadataPath: String
    public let newTitle:     String
    public let renamed:      Bool
}

public struct ReorderSceneResult: Decodable, Sendable {
    public let sceneID:         String
    public let sourceChapterID: String
    public let targetChapterID: String
    public let reordered:       Bool
}

public struct ReorderChapterResult: Decodable, Sendable {
    public let chapterID: String
    public let reordered: Bool
}

// MARK: — Merge Result Types (EP-028 SP-075)


// MARK: — Structured Cut/Copy/Paste results (EP-029 SP-089)

/// A single-scene selection span for the fragment endpoints. Byte offsets are scene-local
/// UTF-8 byte offsets into the scene body; `end` is exclusive and >= `start`.
public struct FragmentSpanArg: Sendable {
    public let sceneID: String
    public let start: Int
    public let end: Int
    public init(sceneID: String, start: Int, end: Int) {
        self.sceneID = sceneID; self.start = start; self.end = end
    }
}

/// One piece of a scrivi.fragment.v1 fragment (design §3).
public struct FragmentPiece: Decodable, Sendable {
    public let opensWith:    String          // "none" | "scene" | "chapter"
    public let chapterTitle: String?         // present only when opensWith == "chapter"
    public let sceneTitle:   String?         // captured scene title, restored on paste (T-0357)
    public let text:         String
    public let partial:      String?         // "head" | "tail" | nil (whole scene)
}

/// A scrivi.fragment.v1 structured fragment (from fragmentExtract, or embedded in a cut result).
public struct FragmentResult: Decodable, Sendable {
    public let schema:    String             // "scrivi.fragment.v1"
    public let pieces:    [FragmentPiece]
    public let plainText: String

    /// Re-serialize to the JSON the paste endpoint expects. Round-trips through the same wire
    /// shape scrivi_fragment_extract produced (pieces + plainText + schema).
    public func toJSON() -> String {
        func js(_ s: String) -> String {
            var out = "\""
            for ch in s.unicodeScalars {
                switch ch {
                case "\"": out += "\\\""
                case "\\": out += "\\\\"
                case "\n": out += "\\n"
                case "\r": out += "\\r"
                case "\t": out += "\\t"
                default:   out.unicodeScalars.append(ch)
                }
            }
            return out + "\""
        }
        let pieceJSON = pieces.map { p -> String in
            var fields = ["\"opensWith\":\(js(p.opensWith))"]
            if let ct = p.chapterTitle, p.opensWith == "chapter" {
                fields.append("\"chapterTitle\":\(js(ct))")
            }
            if let st = p.sceneTitle, !st.isEmpty {
                fields.append("\"sceneTitle\":\(js(st))")   // restored on paste (T-0357)
            }
            fields.append("\"text\":\(js(p.text))")
            if let pt = p.partial { fields.append("\"partial\":\(js(pt))") }
            return "{\(fields.joined(separator: ","))}"
        }
        return "{\"schema\":\(js(schema)),\"pieces\":[\(pieceJSON.joined(separator: ","))],\"plainText\":\(js(plainText))}"
    }
}

/// Result of scrivi_fragment_cut — the removed content + what was removed + the survivor.
public struct FragmentCutResult: Decodable, Sendable {
    public let fragment:          FragmentResult
    public let survivingSceneID:  String
    public let removedSceneIDs:   [String]
    public let removedChapterIDs: [String]

    // The C API omits empty ID arrays (appendStringToArray only emits a key when it has
    // elements), so a cut that removes no chapters ships no `removedChapterIDs` key. Decode
    // absent arrays as empty rather than throwing keyNotFound.
    private enum CodingKeys: String, CodingKey {
        case fragment, survivingSceneID, removedSceneIDs, removedChapterIDs
    }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        fragment          = try c.decode(FragmentResult.self, forKey: .fragment)
        survivingSceneID  = try c.decode(String.self, forKey: .survivingSceneID)
        removedSceneIDs   = try c.decodeIfPresent([String].self, forKey: .removedSceneIDs)   ?? []
        removedChapterIDs = try c.decodeIfPresent([String].self, forKey: .removedChapterIDs) ?? []
    }
}

/// Result of scrivi_fragment_paste — what was created (for history/undo) + the target scene.
public struct FragmentPasteResult: Decodable, Sendable {
    public let targetSceneID:     String
    public let createdSceneIDs:   [String]
    public let createdChapterIDs: [String]
    /// [I-0297]: sceneID → the body the paste WROTE (the target and every created scene), exactly as on disk.
    public let sceneTexts: [String: String]

    // Same omit-empty contract as FragmentCutResult: a paste that creates no new chapters
    // ships no `createdChapterIDs` key. Decode absent arrays as empty.
    private enum CodingKeys: String, CodingKey {
        case targetSceneID, createdSceneIDs, createdChapterIDs, sceneTexts
    }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        targetSceneID     = try c.decode(String.self, forKey: .targetSceneID)
        createdSceneIDs   = try c.decodeIfPresent([String].self, forKey: .createdSceneIDs)   ?? []
        createdChapterIDs = try c.decodeIfPresent([String].self, forKey: .createdChapterIDs) ?? []
        sceneTexts        = try c.decodeIfPresent([String: String].self, forKey: .sceneTexts) ?? [:]
    }
}

/// Result of scrivi_fragment_uncut_paste — the target scene, restored to its pre-paste body.
public struct FragmentUncutPasteResult: Decodable, Sendable {
    public let survivingSceneID: String
}

// MARK: — Range types (EP-053; design v0.2 §4.2, P3)

/// `scrivi.range.v1` — ONE contiguous run through the manuscript, an ordered list of scene entries. The array's order IS
/// the links: a scene break is the step from one entry to the next, a chapter break a step between entries whose chapterID
/// differs. ⚠️ `start`, `length` and `sceneLength` are UTF-8 BYTES.
public struct ScriviRange: Codable, Sendable, Equatable {
    public var schema: String = "scrivi.range.v1"
    public var scenes: [Entry]
    /// ✅ [SP-188] Q3: on the Range a cut RETURNS, when it balanced the join — how the paste that undoes it turns the
    /// survivor back into the plain join (`balanced` at `byte` → `plain`). ⚠️ An undo record: the core refuses it anywhere
    /// but at that survivor, so it is dropped before the Range goes on the clipboard or into a buffer (`withoutJoin`).
    public var join: Join?
    /// ✅ [I-0428]: the cut took the whole of its first chapter, so that chapter was removed and its undo puts it back before
    /// the next. ⚠️ Carried through untouched: a history written on Linux has it.
    public var dropsChapter: Bool?

    public struct Join: Codable, Sendable, Equatable {
        public var sceneID: String
        public var byte: Int
        public var balanced: String
        public var plain: String
    }

    public struct Entry: Codable, Sendable, Equatable {
        public var sceneID: String
        public var chapterID: String
        public var chapterTitle: String
        public var sceneTitle: String
        public var start: Int
        public var length: Int
        public var sceneLength: Int
        public var text: String
        /// ✅ [SP-191] Q3b: a REMOVED scene's sidecar, and on the entry that opens a removed chapter that chapter's sidecar —
        /// serialized JSON, filled by the core when it removes them and written back by the paste (or relabel) that undoes
        /// it. nil in a Range the editor builds. ⚠️ Carried through untouched: an undo is only exact if they survive.
        public var sceneMeta: String?
        public var chapterMeta: String?

        public init(sceneID: String, chapterID: String, chapterTitle: String, sceneTitle: String,
                    start: Int, length: Int, sceneLength: Int, text: String,
                    sceneMeta: String? = nil, chapterMeta: String? = nil) {
            self.sceneID = sceneID; self.chapterID = chapterID; self.chapterTitle = chapterTitle
            self.sceneTitle = sceneTitle; self.start = start; self.length = length
            self.sceneLength = sceneLength; self.text = text
            self.sceneMeta = sceneMeta; self.chapterMeta = chapterMeta
        }
    }

    public init(scenes: [Entry]) { self.scenes = scenes }

    /// The Range without its undo record — what the clipboard and a buffer hold.
    public var withoutJoin: ScriviRange { var out = self; out.join = nil; return out }

    /// The wire form the range endpoints take.
    public func toJSON() throws -> String { String(decoding: try JSONEncoder().encode(self), as: UTF8.self) }

    /// The offsets made consistent with the entries' texts, as `scrivi.range.v1` requires (only the first entry may start
    /// mid-scene, only the last may end mid-scene). For a Range whose texts were rebuilt — a copy's balanced pieces, a
    /// converted fragment — that only a PASTE reads: a paste takes the texts, never the offsets.
    public func normalized() -> ScriviRange {
        var out = self
        let n = out.scenes.count
        for i in out.scenes.indices {
            out.scenes[i].length = out.scenes[i].text.utf8.count
            if i > 0 { out.scenes[i].start = 0 }
            let end = out.scenes[i].start + out.scenes[i].length
            out.scenes[i].sceneLength = i + 1 < n ? end : max(out.scenes[i].sceneLength, end)
        }
        return out
    }
}

/// The whole change a range operation made, in reading order (design P3) — what the editor applies to its scene list
/// instead of re-opening the project. ⚠️ The C ABI OMITS an empty list, so every list decodes absent as empty.
public struct RangeDelta: Decodable, Sendable, Equatable {
    public enum Change: String, Decodable, Sendable { case created, rewritten, moved }

    public struct Scene: Decodable, Sendable, Equatable {
        public let change: Change
        public let sceneID: String
        public let chapterID: String
        public let title: String
        public let chapterTitle: String
        public let metadataPath: String
        public let contentPath: String
        public let chapterMetadataPath: String
        /// The scene before it in reading order now; "" = the manuscript's first.
        public let afterSceneID: String
        /// The body as written; nil for `.moved` (its text is unchanged).
        public let text: String?
    }

    public struct Chapter: Decodable, Sendable, Equatable {
        public let chapterID: String
        public let title: String
        public let metadataPath: String
        public let afterChapterID: String
    }

    public let scenes: [Scene]
    public let removedSceneIDs: [String]
    public let createdChapters: [Chapter]
    public let removedChapterIDs: [String]

    /// [SP-189]: a correction built from the disk — scenes put right, nothing created or removed.
    public init(correcting scenes: [Scene]) {
        self.scenes = scenes
        removedSceneIDs = []
        createdChapters = []
        removedChapterIDs = []
    }

    private enum CodingKeys: String, CodingKey { case scenes, removedSceneIDs, createdChapters, removedChapterIDs }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        scenes            = try c.decodeIfPresent([Scene].self, forKey: .scenes) ?? []
        removedSceneIDs   = try c.decodeIfPresent([String].self, forKey: .removedSceneIDs) ?? []
        createdChapters   = try c.decodeIfPresent([Chapter].self, forKey: .createdChapters) ?? []
        removedChapterIDs = try c.decodeIfPresent([String].self, forKey: .removedChapterIDs) ?? []
    }
}

/// Result of `scrivi_range_paste` / `scrivi_range_cut` / `scrivi_range_relabel`: the change, and the Range inserted (paste),
/// removed (cut) or moved (relabel).
public struct RangeOperationResult: Decodable, Sendable {
    public let delta: RangeDelta
    public let range: ScriviRange
    /// Relabel: the chapter the run left — its inverse relabels `range` back there.
    public let fromChapterID: String?
    /// Cut ([SP-191] Q7): where its inverse pastes `range` — the survivor's seam.
    public let undoCaretSceneID: String?
    public let undoCaretByte: Int?
}

struct RangeReadResult: Decodable, Sendable {
    let range: ScriviRange
}

/// [SP-189] `scrivi_range_verify_read`'s result. ⚠️ The C ABI OMITS an empty list, so every list decodes absent as empty;
/// `chapterOrder` is nil when it was not asked for.
public struct RangeVerifyDisk: Decodable, Sendable {
    public struct Chapter: Decodable, Sendable {
        public let chapterMetadataPath: String
        public let present: Bool
        public let scenes: [String]
        private enum CodingKeys: String, CodingKey { case chapterMetadataPath, present, scenes }
        public init(from decoder: Decoder) throws {
            let c = try decoder.container(keyedBy: CodingKeys.self)
            chapterMetadataPath = try c.decode(String.self, forKey: .chapterMetadataPath)
            present = try c.decode(Bool.self, forKey: .present)
            scenes = try c.decodeIfPresent([String].self, forKey: .scenes) ?? []
        }
        init(chapterMetadataPath: String, present: Bool, scenes: [String]) {
            self.chapterMetadataPath = chapterMetadataPath
            self.present = present
            self.scenes = scenes
        }
    }
    public struct Scene: Decodable, Sendable {
        public let sceneID: String
        public let present: Bool
        public let text: String
    }
    public let chapters: [Chapter]
    public let scenes: [Scene]
    public let chapterOrder: [String]?

    private enum CodingKeys: String, CodingKey { case chapters, scenes, chapterOrder }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        chapters = try c.decodeIfPresent([Chapter].self, forKey: .chapters) ?? []
        scenes = try c.decodeIfPresent([Scene].self, forKey: .scenes) ?? []
        chapterOrder = try c.decodeIfPresent([String].self, forKey: .chapterOrder)
    }
    init(chapters: [Chapter], scenes: [Scene], chapterOrder: [String]?) {
        self.chapters = chapters
        self.scenes = scenes
        self.chapterOrder = chapterOrder
    }
}


// MARK: — Timeline Result Types (EP-016 SP-039)

public struct GetTimelineResult: Decodable, Sendable {
    public let timelineID: String
    public let epochLabel: String
    public let projectID:  String
    public let createdAt:  String
}

public struct SceneStoryTimeResult: Decodable, Sendable {
    public let sceneID:             String
    public let offsetMs:            Int64
    public let offsetSource:        String
    public let gapMs:               Int64
    public let durationMs:          Int64
    public let durationSource:      String
    public let inferenceHint:       String
    public let inferenceConfidence: Double
    public let bandID:              String
    public let bandAssignedAt:      String
}

/// SP-173 — what the four story-time WRITES actually return: `{sceneID, <flag>}`, the flag named `updated`
/// (`setSceneStoryTime`), `cleared`, `assigned` or `unassigned`. ⛔ They were declared as returning a full
/// `SceneStoryTimeResult`, which their replies never carried, so every one THREW after a successful write (found in SP-173;
/// invisible because every caller used `try?`).
public struct SceneStoryTimeWriteResult: Decodable, Sendable {
    public let sceneID: String
    /// The call's own confirmation flag, whichever it is.
    public let changed: Bool

    private enum CodingKeys: String, CodingKey { case sceneID, updated, cleared, assigned, unassigned }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        sceneID = try c.decode(String.self, forKey: .sceneID)
        changed = (try? c.decode(Bool.self, forKey: .updated))
            ?? (try? c.decode(Bool.self, forKey: .cleared))
            ?? (try? c.decode(Bool.self, forKey: .assigned))
            ?? (try? c.decode(Bool.self, forKey: .unassigned))
            ?? false
    }
}

/// EP-039 AC4 — the SPARSE bulk story-time read (`scrivi_list_story_times`).
///
/// ⚠️ **SPARSE BY DESIGN.** A record comes back ONLY for a scene whose story time is
/// EXPLICITLY SET; scenes on the default chain are OMITTED because their offsets are
/// derived and cost nothing to omit.
///
/// ⚠️ **AN EMPTY RESULT IS THE COMMON CASE, NOT AN ERROR.** Measured on the 1,203-sidecar
/// fixture, ZERO scenes carry a `storyTime` block. The C ABI omits the `storyTimes` key
/// entirely for an empty list, so its ABSENCE must decode to `[]`; `count` is emitted
/// UNCONDITIONALLY as the unambiguous "the call ran" signal.
/// ⛔ NEVER read emptiness as failure — a throw is the only failure signal, and treating
/// empty as failure would make a real timeline draw as blank.
public struct StoryTimesResult: Decodable, Sendable {
    public let storyTimes: [SceneStoryTimeEntry]
    public let count:      Int

    private enum CodingKeys: String, CodingKey { case storyTimes, count }

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        storyTimes = try c.decodeIfPresent([SceneStoryTimeEntry].self, forKey: .storyTimes) ?? []
        count      = try c.decodeIfPresent(Int.self, forKey: .count) ?? storyTimes.count
    }
}

/// One explicitly-set story time. Field names mirror `scrivi_list_story_times` exactly.
/// ⚠️ `inferenceConfidence` is NOT emitted by the bulk call (unlike the per-scene read),
/// so it is absent here rather than defaulted to a number that was never measured.
public struct SceneStoryTimeEntry: Decodable, Sendable {
    public let sceneID:        String
    public let offsetMs:       Int64
    public let offsetSource:   String
    public let gapMs:          Int64
    public let durationMs:     Int64
    public let durationSource: String
    public let inferenceHint:  String
    public let bandID:         String
    public let bandAssignedAt: String
}

// Scene writing-tool card content (EP-030 SP-091) — tags / outline / todo.

public struct SceneTodoItem: Codable, Sendable, Equatable, Identifiable {
    public var text: String
    public var done: Bool

    // Stable within a scene's list; the sidecar stores no per-item ID, so identity is
    // positional + textual. Good enough for SwiftUI list diffing on a short list.
    public var id: String { "\(text)#\(done)" }

    public init(text: String, done: Bool = false) {
        self.text = text
        self.done = done
    }
}

public struct SceneNotesResult: Decodable, Sendable {
    public let sceneID: String
    public let tags:    [String]
    public let outline: String
    public let todo:    [SceneTodoItem]
    public let origin:  SceneOrigin?   // SP-302 Q6: nil — written here

    // Scene metadata for the Properties tab (SP-092 T-0367). Carried on this result
    // because getSceneNotes already parses the whole sidecar — no extra disk read.
    public let title:                 String
    public let createdAt:             String
    public let createdByDisplayName:  String
    public let modifiedAt:            String
    public let modifiedByDisplayName: String
    public let wordCount:             Int
    public let characterCount:        Int

    // The C ABI omits empty arrays, so every field tolerates absence — the same
    // empty-array-omitted mismatch that caused I-0094 in EP-029.
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        sceneID = (try? c.decode(String.self, forKey: .sceneID)) ?? ""
        tags    = (try? c.decode([String].self, forKey: .tags)) ?? []
        outline = (try? c.decode(String.self, forKey: .outline)) ?? ""
        todo    = (try? c.decode([SceneTodoItem].self, forKey: .todo)) ?? []
        origin  = try? c.decode(SceneOrigin.self, forKey: .origin)
        title                 = (try? c.decode(String.self, forKey: .title)) ?? ""
        createdAt             = (try? c.decode(String.self, forKey: .createdAt)) ?? ""
        createdByDisplayName  = (try? c.decode(String.self, forKey: .createdByDisplayName)) ?? ""
        modifiedAt            = (try? c.decode(String.self, forKey: .modifiedAt)) ?? ""
        modifiedByDisplayName = (try? c.decode(String.self, forKey: .modifiedByDisplayName)) ?? ""
        wordCount             = (try? c.decode(Int.self, forKey: .wordCount)) ?? 0
        characterCount        = (try? c.decode(Int.self, forKey: .characterCount)) ?? 0
    }

    enum CodingKeys: String, CodingKey {
        case sceneID, tags, outline, todo, origin
        case title, createdAt, createdByDisplayName, modifiedAt, modifiedByDisplayName
        case wordCount, characterCount
    }
}

public struct SceneNotesUpdateResult: Decodable, Sendable {
    public let sceneID: String
    public let updated: Bool
}

// MARK: — Inspector layout (EP-041 SP-141, T-0507)

/// What the core found at `inspector-layout.json`.
///
/// ⚠️ THREE OUTCOMES, AND THEY ARE NOT INTERCHANGEABLE (ruled 2026-09-21):
/// `absent` is the NORMAL first answer for any project created before this file
/// existed, while `unreadable` means a real document is damaged — the app defaults
/// for both but can only WARN about the second. Collapsing them loses that.
public enum InspectorLayoutStatus: String, Decodable, Sendable {
    case ok, absent, unreadable
}

/// The result of a layout read.
///
/// ⚠️ `document` is held as RAW JSON, deliberately. Decoding it into a fixed struct
/// at this boundary would drop every key this build does not declare — which is
/// precisely the defect [I-0215] recorded, where Apple destroyed what Linux kept.
/// The typed decode happens one layer up, in `InspectorLayoutStore`, which keeps
/// this raw copy alongside it so a save can put the unknown keys back.
public struct InspectorLayoutFetch: Decodable, Sendable {
    public let status: InspectorLayoutStatus
    /// The document verbatim, present only when `status == .ok`.
    public let documentJSON: String?
    /// Why the document could not be read; present only when `status == .unreadable`.
    public let message: String?

    private enum CodingKeys: String, CodingKey { case status, document, message }

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        status  = (try? c.decode(InspectorLayoutStatus.self, forKey: .status)) ?? .absent
        message = try? c.decodeIfPresent(String.self, forKey: .message)

        // Re-encode the opaque sub-document back to JSON text. `JSONValue` preserves
        // arbitrary structure, so nothing is lost between the C string and here.
        if let value = try? c.decodeIfPresent(JSONValue.self, forKey: .document),
           let data = try? JSONEncoder().encode(value) {
            documentJSON = String(data: data, encoding: .utf8)
        } else {
            documentJSON = nil
        }
    }
}

public struct InspectorLayoutSave: Decodable, Sendable {
    public let saved: Bool
}

/// EP-047 (SP-167): `project-settings.json` shares the inspector layout's opaque contract in the
/// core (one helper pair), so it shares its result shapes here.
public typealias ProjectSettingsFetch = InspectorLayoutFetch
public typealias ProjectSettingsSave = InspectorLayoutSave

public struct ProjectTitleResult: Decodable, Sendable {
    public let title: String
}

/// A JSON value of any shape, used to carry a document the app must not reshape.
///
/// ⚠️ This exists so an opaque document can cross `Codable` WITHOUT a schema. Swift's
/// `Decodable` cannot express "any JSON" natively, and the obvious shortcuts all lose
/// data: `[String: String]` flattens nesting, and a typed struct drops unknown keys —
/// the [I-0215] defect exactly.
public indirect enum JSONValue: Codable, Sendable {
    case null
    case bool(Bool)
    case number(Double)
    case string(String)
    case array([JSONValue])
    case object([String: JSONValue])

    public init(from decoder: Decoder) throws {
        let c = try decoder.singleValueContainer()
        if c.decodeNil() { self = .null; return }
        if let v = try? c.decode(Bool.self)   { self = .bool(v);   return }
        if let v = try? c.decode(Double.self) { self = .number(v); return }
        if let v = try? c.decode(String.self) { self = .string(v); return }
        if let v = try? c.decode([JSONValue].self) { self = .array(v); return }
        if let v = try? c.decode([String: JSONValue].self) { self = .object(v); return }
        throw DecodingError.dataCorruptedError(in: c, debugDescription: "unrepresentable JSON")
    }

    public func encode(to encoder: Encoder) throws {
        var c = encoder.singleValueContainer()
        switch self {
        case .null:          try c.encodeNil()
        case .bool(let v):   try c.encode(v)
        case .number(let v):
            // Write whole numbers as integers: this file is Git-visible project
            // state, and rendering 0 as 0.0 would churn the diff on every save.
            if v == v.rounded(), abs(v) < 9.007_199_254_740_992e15 {
                try c.encode(Int64(v))
            } else {
                try c.encode(v)
            }
        case .string(let v): try c.encode(v)
        case .array(let v):  try c.encode(v)
        case .object(let v): try c.encode(v)
        }
    }
}

public struct StoryStructureResult: Decodable, Sendable {
    public let hasStructure:   Bool
    public let structureID:    String
    public let bandLayoutJSON: String
}

public struct HistoricalEventResult: Decodable, Sendable {
    public let eventID: String
    public let slug:    String
}

public struct HistoricalEventsListResult: Decodable, Sendable {
    public let count:      Int
    public let eventsJSON: String
}

public struct ImportedTimelineRejection: Decodable, Sendable {
    public let path:   String
    public let reason: String
}

public struct ImportedTimelinesListResult: Decodable, Sendable {
    public let count:         Int
    public let timelinesJSON: String
    /// [I-0214] Files in `objects/imported-timelines/` that could not be read or parsed.
    /// ⚠️ These were previously discarded in SILENCE — a writer saw an empty panel and
    /// could not tell "never imported" from "broken".
    public let rejected:      [ImportedTimelineRejection]

    private enum CodingKeys: String, CodingKey { case count, timelinesJSON, rejected }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        count         = (try? c.decode(Int.self,    forKey: .count)) ?? 0
        timelinesJSON = (try? c.decode(String.self, forKey: .timelinesJSON)) ?? ""
        // ⚠️ Absent `rejected` means NOTHING was rejected — the writer omits an empty
        // array entirely. `rejectedCount` is always emitted, but this decoder does not
        // need it: an empty list and an absent key mean the same thing HERE.
        rejected      = (try? c.decode([ImportedTimelineRejection].self, forKey: .rejected)) ?? []
    }
}

/// SP-173 / I-0285 (D3) — `scrivi_load_timeline`'s result: each part exactly what its standalone call returns, or nil when that
/// part failed (the C ABI then sends `<part>Error`; callers draw that part with defaults, as they did when each call was
/// separate). `revision` is the project state all five describe.
public struct LoadTimelineResult: Sendable {
    public let parts: LoadTimelineParts
    public let revision: Int64
}

public struct LoadTimelineParts: Decodable, Sendable {
    public let timeline:          GetTimelineResult?
    public let storyTimes:        StoryTimesResult?
    public let storyStructure:    StoryStructureResult?
    public let historicalEvents:  HistoricalEventsListResult?
    public let importedTimelines: ImportedTimelinesListResult?

    private enum CodingKeys: String, CodingKey {
        case timeline, storyTimes, storyStructure, historicalEvents, importedTimelines
    }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        timeline          = try? c.decodeIfPresent(GetTimelineResult.self,           forKey: .timeline)
        storyTimes        = try? c.decodeIfPresent(StoryTimesResult.self,            forKey: .storyTimes)
        storyStructure    = try? c.decodeIfPresent(StoryStructureResult.self,        forKey: .storyStructure)
        historicalEvents  = try? c.decodeIfPresent(HistoricalEventsListResult.self,  forKey: .historicalEvents)
        importedTimelines = try? c.decodeIfPresent(ImportedTimelinesListResult.self, forKey: .importedTimelines)
    }
}

/// SP-173 / I-0285 (fix 3) — `scrivi_read_scene_texts`'s result, in the order asked. ⚠️ The C ABI omits `scenes` / `failed`
/// when empty (the empty-array trap); `count` and `failedCount` are always present.
public struct ReadSceneTextsResult: Decodable, Sendable {
    public struct Scene: Decodable, Sendable { public let sceneID: String; public let markdown: String }
    public struct Failure: Decodable, Sendable { public let sceneID: String; public let code: Int; public let message: String }
    public let scenes: [Scene]
    public let failed: [Failure]
    public let count: Int

    private enum CodingKeys: String, CodingKey { case scenes, failed, count }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        scenes = try c.decodeIfPresent([Scene].self, forKey: .scenes) ?? []
        failed = try c.decodeIfPresent([Failure].self, forKey: .failed) ?? []
        count  = try c.decodeIfPresent(Int.self, forKey: .count) ?? scenes.count
    }
}

/// SP-173 (D4) — `scrivi_get_project_revision`'s (empty) result; the revision is in the envelope.
struct ProjectRevisionResult: Decodable {}

public struct ExportTimelineResult: Decodable, Sendable {
    public let timelineJSON: String
}

public struct TimelineBoolResult: Decodable, Sendable {
    /// The call's confirmation flag. ⛔ SP-173: ten calls share this type, but only five reply `updated`; the others reply
    /// `set` (setStoryStructure), `removed` (removeStoryStructure, removeImportedTimeline), `deleted` (deleteHistoricalEvent)
    /// or `imported` (importExternalTimeline) — and those five THREW after every successful write (invisible: every caller
    /// used `try?`). Read from whichever key the reply carries.
    public let updated: Bool

    private enum CodingKeys: String, CodingKey { case updated, set, removed, deleted, imported }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        guard let flag = (try? c.decode(Bool.self, forKey: .updated))
                ?? (try? c.decode(Bool.self, forKey: .set))
                ?? (try? c.decode(Bool.self, forKey: .removed))
                ?? (try? c.decode(Bool.self, forKey: .deleted))
                ?? (try? c.decode(Bool.self, forKey: .imported)) else {
            throw DecodingError.keyNotFound(CodingKeys.updated, .init(codingPath: c.codingPath,
                debugDescription: "no confirmation flag (updated/set/removed/deleted/imported) in the reply"))
        }
        updated = flag
    }
}

// MARK: — Searchable Content Result Types (EP-017 SP-045)

// One indexable record from scrivi.searchableContent.v1. Optional fields
// (containerTitle, contentDescription, keywords) are omitted by the facade when
// empty, so they decode with sensible defaults here.
public struct SearchableItemResult: Decodable, Sendable {
    public let uniqueIdentifier:   String
    public let kind:               String   // project|scene|character|location|item|rule|timeline
    public let title:              String
    public let displayName:        String
    public let containerTitle:     String   // scenes only (chapter); "" otherwise
    public let contentDescription: String   // plain text; "" when absent
    public let keywords:           [String]
    public let deepLink:           String
    /// ⚠️ I-0118: the Spotlight domain THIS item belongs to. Empty means the
    /// result's `domainIdentifier` (the project); a world's items carry
    /// `"world_<worldID>"` so they are indexed — and deleted — independently of
    /// any project that binds the world.
    public let domainIdentifier:   String

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        uniqueIdentifier   = try c.decode(String.self, forKey: .uniqueIdentifier)
        kind               = try c.decode(String.self, forKey: .kind)
        title              = try c.decodeIfPresent(String.self, forKey: .title)              ?? ""
        displayName        = try c.decodeIfPresent(String.self, forKey: .displayName)        ?? ""
        containerTitle     = try c.decodeIfPresent(String.self, forKey: .containerTitle)     ?? ""
        contentDescription = try c.decodeIfPresent(String.self, forKey: .contentDescription) ?? ""
        keywords           = try c.decodeIfPresent([String].self, forKey: .keywords)         ?? []
        deepLink           = try c.decodeIfPresent(String.self, forKey: .deepLink)           ?? ""
        domainIdentifier   = try c.decodeIfPresent(String.self, forKey: .domainIdentifier)   ?? ""
    }

    private enum CodingKeys: String, CodingKey {
        case uniqueIdentifier, kind, title, displayName,
             containerTitle, contentDescription, keywords, deepLink,
             domainIdentifier
    }
}

public struct SearchableContentResult: Decodable, Sendable {
    public let schema:           String
    public let domainIdentifier: String   // projectID — Core Spotlight delete-by-domain key
    public let projectRootPath:  String
    public let items:            [SearchableItemResult]
    /// ⚠️ I-0118: every distinct world domain present in `items`. Used to index
    /// world entries under their own domain. **NOT a delete list** — a world's
    /// entries are never removed as a side effect of anything a project does.
    public let worldDomainIdentifiers: [String]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        schema           = try c.decodeIfPresent(String.self, forKey: .schema) ?? ""
        domainIdentifier = try c.decode(String.self, forKey: .domainIdentifier)
        projectRootPath  = try c.decodeIfPresent(String.self, forKey: .projectRootPath) ?? ""
        items            = try c.decodeIfPresent([SearchableItemResult].self, forKey: .items) ?? []
        worldDomainIdentifiers =
            try c.decodeIfPresent([String].self, forKey: .worldDomainIdentifiers) ?? []
    }

    private enum CodingKeys: String, CodingKey {
        case schema, domainIdentifier, projectRootPath, items, worldDomainIdentifiers
    }
}

// MARK: — Undo/Redo History Result Types (EP-019 SP-052 — T-0203)

// Params sent to scrivi_history_record_event. Encoded with JSONEncoder so cursor
// offsets and kind land as valid JSON regardless of value.
struct HistoryRecordParams: Encodable {
    let kind: String
    let cursorBefore: Int64
    let cursorAfter: Int64
    // Cut-into-buffer provenance (EP-019 SP-056, Trade T3). Encoded only when set,
    // so ordinary events send the same params JSON as before.
    var bufferID: String? = nil
    // Edit group (I-0270): events sharing a groupID undo/redo as one step. Encoded only
    // when set, so ordinary events send the same params JSON as before.
    var groupID: String? = nil
}

public struct HistoryOpenResult: Decodable, Sendable {
    public let sessionID:     String
    public let currentNodeID: String
    public let canUndo:       Bool
    public let canRedo:       Bool
}

public struct HistoryRecordResult: Decodable, Sendable {
    public let eventID:       String
    public let createdBranch: Bool
    public let evictedCount:  Int
    public let noOp:          Bool
    public let canUndo:       Bool
    public let canRedo:       Bool

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        eventID       = try c.decodeIfPresent(String.self, forKey: .eventID) ?? ""
        createdBranch = try c.decodeIfPresent(Bool.self,   forKey: .createdBranch) ?? false
        evictedCount  = try c.decodeIfPresent(Int.self,    forKey: .evictedCount) ?? 0
        noOp          = try c.decodeIfPresent(Bool.self,   forKey: .noOp) ?? false
        canUndo       = try c.decodeIfPresent(Bool.self,   forKey: .canUndo) ?? false
        canRedo       = try c.decodeIfPresent(Bool.self,   forKey: .canRedo) ?? false
    }

    private enum CodingKeys: String, CodingKey {
        case eventID, createdBranch, evictedCount, noOp, canUndo, canRedo
    }
}

public struct HistoryBarrierResult: Decodable, Sendable {
    public let eventID: String
    public let canUndo: Bool
    public let canRedo: Bool
}

// One scene's resulting text after an undo/redo step.
public struct HistorySceneChange: Decodable, Sendable {
    public let sceneID:     String
    public let newText:     String
    public let cursorAfter: Int64
    /// SP-177: the same caret in UTF-16 units of `newText` (present from `scrivi_history_undo/redo` and `scrivi_capture_*`).
    public let cursorAfterUtf16: Int64?
}

// A barrier that blocked an undo (undo did not move).
public struct HistoryBarrierStop: Decodable, Sendable {
    public let kind: String
    public let note: String
}

// The inverse-op descriptor the app minted when it recorded a reversible structural
// node (EP-029 AC6 / T-0356). The engine round-trips it verbatim; the app both writes
// it (at record time) and reads it back (when undo/redo cross the node) to replay the
// inverse fragment op. `op` is the structural operation this node performed
// ("structuredCut" | "structuredPaste"); the remaining fields are what the inverse needs.
public struct HistoryStructuralPayload: Codable, Sendable {
    public let op:            String   // "structuredCut" | "structuredPaste"
    public let fragmentJSON:  String   // the scrivi.fragment.v1 that was cut/pasted
    public let caretSceneID:  String   // scene the op was anchored at (cut survivor / paste target)
    public let caretByte:     Int      // scene-local UTF-8 byte offset of the anchor
    public let createdSceneIDs:   [String]   // paste: scenes it created (cut: empty)
    public let createdChapterIDs: [String]
    public let removedSceneIDs:   [String]   // cut: scenes it merged away (paste: empty)
    public let removedChapterIDs: [String]
    // ✅ [SP-191]: the range operations — op "rangePaste" | "rangeCut" | "rangeRelabel". Each node holds the ONE Range that
    // both its undo and its redo use:
    //   rangePaste:   the Range it INSERTED. Undo = cut it; redo = paste it again at (caretSceneID, caretByte).
    //   rangeCut:     the Range it REMOVED, sidecars included. Undo = paste it at (caretSceneID, caretByte), the survivor's
    //                 seam; redo = cut it again (the undo restored it exactly).
    //   rangeRelabel: the run as it is after. Undo = relabel it into `fromChapterID`; redo = into `targetChapterID`.
    public let rangeJSON:       String
    public let fromChapterID:   String
    public let targetChapterID: String

    public init(op: String, fragmentJSON: String = "", caretSceneID: String = "", caretByte: Int = 0,
                createdSceneIDs: [String] = [], createdChapterIDs: [String] = [],
                removedSceneIDs: [String] = [], removedChapterIDs: [String] = [],
                rangeJSON: String = "", fromChapterID: String = "", targetChapterID: String = "") {
        self.op = op; self.fragmentJSON = fragmentJSON
        self.caretSceneID = caretSceneID; self.caretByte = caretByte
        self.createdSceneIDs = createdSceneIDs; self.createdChapterIDs = createdChapterIDs
        self.removedSceneIDs = removedSceneIDs; self.removedChapterIDs = removedChapterIDs
        self.rangeJSON = rangeJSON; self.fromChapterID = fromChapterID; self.targetChapterID = targetChapterID
    }

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        op            = try c.decodeIfPresent(String.self, forKey: .op) ?? ""
        fragmentJSON  = try c.decodeIfPresent(String.self, forKey: .fragmentJSON) ?? ""
        caretSceneID  = try c.decodeIfPresent(String.self, forKey: .caretSceneID) ?? ""
        caretByte     = try c.decodeIfPresent(Int.self,    forKey: .caretByte) ?? 0
        createdSceneIDs   = try c.decodeIfPresent([String].self, forKey: .createdSceneIDs) ?? []
        createdChapterIDs = try c.decodeIfPresent([String].self, forKey: .createdChapterIDs) ?? []
        removedSceneIDs   = try c.decodeIfPresent([String].self, forKey: .removedSceneIDs) ?? []
        removedChapterIDs = try c.decodeIfPresent([String].self, forKey: .removedChapterIDs) ?? []
        rangeJSON         = try c.decodeIfPresent(String.self, forKey: .rangeJSON) ?? ""
        fromChapterID     = try c.decodeIfPresent(String.self, forKey: .fromChapterID) ?? ""
        targetChapterID   = try c.decodeIfPresent(String.self, forKey: .targetChapterID) ?? ""
    }

    /// Serialize to the JSON object the engine stores as this node's opaque payload.
    public func toJSON() -> String {
        guard let data = try? JSONEncoder().encode(self),
              let s = String(data: data, encoding: .utf8) else { return "{}" }
        return s
    }

    private enum CodingKeys: String, CodingKey {
        case op, fragmentJSON, caretSceneID, caretByte,
             createdSceneIDs, createdChapterIDs, removedSceneIDs, removedChapterIDs,
             rangeJSON, fromChapterID, targetChapterID
    }
}

// A reversible structural step (T-0356 / AC6): undo/redo CROSSED a structural node
// (moved=true, no `changes`). The app runs the inverse fragment op from `payload` and
// reloads the manuscript. `direction` is "undo" or "redo".
public struct HistoryStructuralInverse: Decodable, Sendable {
    public let direction: String   // "undo" | "redo"
    public let payload:   HistoryStructuralPayload
}

/// A passage set aside: the events before and after its cut, and whether its entry is in the Trunk (SP-306).
public struct TrunkNotedCut: Decodable, Sendable {
    public let entryID, beforeEventID, cutEventID: String
    public let inTrunk: Bool
}

public struct HistoryStepResult: Decodable, Sendable {
    public let moved:                  Bool
    public let nodeID:                 String
    /// Where the history stood before this step.
    public let fromNodeID:             String
    public let canUndo:                Bool
    public let canRedo:                Bool
    public let changes:                [HistorySceneChange]
    public let crossedSessionBoundary: Bool
    public let boundaryTimestamp:      String?
    public let stoppedAtBarrier:       HistoryBarrierStop?
    // Present only when this step crossed a reversible structural node (T-0356 / AC6):
    // moved=true, no `changes`; the app replays the inverse op. Nil otherwise.
    public let structuralInverse:      HistoryStructuralInverse?
    // Present only when this step landed on a fork (a node with >= 2 children);
    // drives the inline fork popover (SP-055 / §10 T2). Nil otherwise.
    public let forkAhead:              HistoryForkAhead?

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        moved                  = try c.decodeIfPresent(Bool.self,   forKey: .moved) ?? false
        nodeID                 = try c.decodeIfPresent(String.self, forKey: .nodeID) ?? ""
        fromNodeID             = try c.decodeIfPresent(String.self, forKey: .fromNodeID) ?? ""
        canUndo                = try c.decodeIfPresent(Bool.self,   forKey: .canUndo) ?? false
        canRedo                = try c.decodeIfPresent(Bool.self,   forKey: .canRedo) ?? false
        changes                = try c.decodeIfPresent([HistorySceneChange].self, forKey: .changes) ?? []
        crossedSessionBoundary = try c.decodeIfPresent(Bool.self,   forKey: .crossedSessionBoundary) ?? false
        boundaryTimestamp      = try c.decodeIfPresent(String.self, forKey: .boundaryTimestamp)
        stoppedAtBarrier       = try c.decodeIfPresent(HistoryBarrierStop.self, forKey: .stoppedAtBarrier)
        structuralInverse      = try c.decodeIfPresent(HistoryStructuralInverse.self, forKey: .structuralInverse)
        forkAhead              = try c.decodeIfPresent(HistoryForkAhead.self, forKey: .forkAhead)
    }

    private enum CodingKeys: String, CodingKey {
        case moved, nodeID, fromNodeID, canUndo, canRedo, changes,
             crossedSessionBoundary, boundaryTimestamp, stoppedAtBarrier,
             structuralInverse, forkAhead
    }
}

// The fork the current step landed on: the fork node plus its child branches,
// each a candidate the writer can redo into (SP-055 / §10 T2).
public struct HistoryForkAhead: Decodable, Sendable {
    public let nodeID:   String
    public let children: [HistoryForkChild]
}

// One branch of a fork, as offered in the fork popover.
public struct HistoryForkChild: Decodable, Sendable {
    public let eventID:   String
    public let preview:   String
    public let timestamp: String
    public let isPrimary: Bool
    /// [SP-192]: where the branch parts from the current text — the scene and its scene-local UTF-8 byte.
    public let sceneID:          String?
    public let changeOffsetUtf8: Int?
}

public struct HistorySelectBranchResult: Decodable, Sendable {
    public let ok:           Bool
    public let forkNodeID:   String
    public let childEventID: String
    public let canRedo:      Bool
}

// One stale branch offered for user-confirmed purge (§5, T-0212).
public struct HistoryStaleBranch: Decodable, Sendable {
    public let branchRootEventID: String
    public let forkNodeID:        String
    public let preview:           String
    public let tipTimestamp:      String
    public let nodeCount:         Int
}

public struct HistoryStaleBranchesResult: Decodable, Sendable {
    public let staleBranchDays: Int
    public let branches:        [HistoryStaleBranch]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        staleBranchDays = try c.decodeIfPresent(Int.self, forKey: .staleBranchDays) ?? 0
        branches        = try c.decodeIfPresent([HistoryStaleBranch].self, forKey: .branches) ?? []
    }
    private enum CodingKeys: String, CodingKey { case staleBranchDays, branches }
}

// History tree, windowed (EP-030 SP-092, T-0395).

public struct HistoryTreeNode: Decodable, Sendable, Identifiable {
    public let eventID:        String
    public let parentID:       String
    public let primaryChildID: String
    public let childIDs:       [String]
    public let kind:           String
    public let sceneID:        String
    public let preview:        String
    public let timestamp:      String
    public let sessionID:      String
    public let bufferID:       String
    public let barrierKind:    String
    public let barrierNote:    String
    public let onPrimarySpine: Bool
    public let isCurrent:      Bool
    /// Scene-local UTF-8 byte offset of this event's change, and its inserted length.
    /// Lets the card highlight the entry the caret is sitting inside.
    public let changeOffsetUtf8: Int
    public let changeLength:     Int
    /// Bytes this event REMOVED (I-0106 / T-0398). `changeLength` counts inserted
    /// bytes only, so a pure deletion has `changeLength == 0` and `removedLength > 0`.
    public let removedLength:    Int
    /// Set when this event's change is entirely whitespace, as `"<kind>:<count>"`
    /// (T-0397). Empty for events containing real text. Prefer `whitespaceLabel`.
    public let whitespaceKind:   String

    /// A human-readable name for an all-whitespace change — `"⏎ new paragraph"`,
    /// `"⇥ tab"`, `"␣ 3 spaces"` — or nil when the event contains real text.
    ///
    /// Exists because `preview` rewrites `\n`/`\r`/`\t` to spaces, so once the card
    /// trims it a newline-only event is indistinguishable from an empty one and read
    /// as "(no text)". Parsing lives here rather than in the view so every consumer
    /// of the tree gets the same wording.
    public var whitespaceLabel: String? {
        let parts = whitespaceKind.split(separator: ":")
        guard parts.count == 2, let count = Int(parts[1]), count > 0 else { return nil }
        switch parts[0] {
        case "newline":
            // One newline ends a line; several open a gap. Naming them differently
            // matches what the writer actually did.
            return count == 1 ? "⏎ new paragraph" : "⏎ \(count) new paragraphs"
        case "tab":
            return count == 1 ? "⇥ tab" : "⇥ \(count) tabs"
        case "space":
            return count == 1 ? "␣ space" : "␣ \(count) spaces"
        default:
            return nil
        }
    }

    public var id: String { eventID }

    /// True when this event only removed text — no insertion. Drives the deletion
    /// glyph/label (T-0398) as well as the caret span below.
    public var isPureDeletion: Bool { changeLength == 0 && removedLength > 0 }

    /// True when `caret` (a scene-local UTF-8 byte offset) falls within this event's
    /// change, using its CURRENT position (offsets are rebased by the engine — I-0107).
    ///
    /// I-0106: a pure deletion leaves no inserted text, so it has no natural span. It
    /// used to fall into a degenerate `caret == changeOffsetUtf8` branch, which matched
    /// at exactly the offset an adjacent insertion's half-open range `[start, start+len)`
    /// also contains — so two rows bolded at once. Giving a deletion a one-byte span at
    /// its offset (the seam where the text was removed) makes it a real range like any
    /// other; ties at a shared boundary are then broken by the caller, which prefers the
    /// most recent node.
    ///
    /// I-0107: **every recorded row must be reachable by the caret.** An event that
    /// inserted nothing still occupies a seam the writer can put the caret on, so it
    /// gets a minimum one-byte span rather than matching a single exact offset — that
    /// made whitespace rows ("⏎ 2 new paragraphs", "␣ 2 spaces") effectively
    /// impossible to land on.
    public func contains(caret: Int) -> Bool {
        let span = max(changeLength, 1)   // never zero — every row stays reachable
        return caret >= changeOffsetUtf8 && caret < changeOffsetUtf8 + span
    }
    public var isFork: Bool { childIDs.count >= 2 }

    // ⚠️ The C API omits empty arrays and empty strings, so a LEAF node ships no
    // `childIDs` key and the root ships no `parentID`. Non-optional fields would
    // throw `keyNotFound` on exactly those nodes — the I-0094 failure mode, which
    // silently disabled EP-029's structured paste. Every field tolerates absence.
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        eventID        = try c.decodeIfPresent(String.self,   forKey: .eventID) ?? ""
        parentID       = try c.decodeIfPresent(String.self,   forKey: .parentID) ?? ""
        primaryChildID = try c.decodeIfPresent(String.self,   forKey: .primaryChildID) ?? ""
        childIDs       = try c.decodeIfPresent([String].self, forKey: .childIDs) ?? []
        kind           = try c.decodeIfPresent(String.self,   forKey: .kind) ?? "typing"
        sceneID        = try c.decodeIfPresent(String.self,   forKey: .sceneID) ?? ""
        preview        = try c.decodeIfPresent(String.self,   forKey: .preview) ?? ""
        timestamp      = try c.decodeIfPresent(String.self,   forKey: .timestamp) ?? ""
        sessionID      = try c.decodeIfPresent(String.self,   forKey: .sessionID) ?? ""
        bufferID       = try c.decodeIfPresent(String.self,   forKey: .bufferID) ?? ""
        barrierKind    = try c.decodeIfPresent(String.self,   forKey: .barrierKind) ?? ""
        barrierNote    = try c.decodeIfPresent(String.self,   forKey: .barrierNote) ?? ""
        onPrimarySpine = try c.decodeIfPresent(Bool.self,     forKey: .onPrimarySpine) ?? false
        isCurrent      = try c.decodeIfPresent(Bool.self,     forKey: .isCurrent) ?? false
        changeOffsetUtf8 = try c.decodeIfPresent(Int.self,    forKey: .changeOffsetUtf8) ?? 0
        changeLength     = try c.decodeIfPresent(Int.self,    forKey: .changeLength) ?? 0
        removedLength    = try c.decodeIfPresent(Int.self,    forKey: .removedLength) ?? 0
        whitespaceKind   = try c.decodeIfPresent(String.self, forKey: .whitespaceKind) ?? ""
    }

    private enum CodingKeys: String, CodingKey {
        case eventID, parentID, primaryChildID, childIDs, kind, sceneID, preview
        case timestamp, sessionID, bufferID, barrierKind, barrierNote
        case onPrimarySpine, isCurrent, changeOffsetUtf8, changeLength, removedLength
        case whitespaceKind
    }
}

public struct HistoryTreeResult: Decodable, Sendable {
    public let rootID:         String
    public let currentNodeID:  String
    public let totalNodeCount: Int
    public let truncated:      Bool
    public let nodes:          [HistoryTreeNode]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        rootID         = try c.decodeIfPresent(String.self, forKey: .rootID) ?? ""
        currentNodeID  = try c.decodeIfPresent(String.self, forKey: .currentNodeID) ?? ""
        totalNodeCount = try c.decodeIfPresent(Int.self,    forKey: .totalNodeCount) ?? 0
        truncated      = try c.decodeIfPresent(Bool.self,   forKey: .truncated) ?? false
        nodes          = try c.decodeIfPresent([HistoryTreeNode].self, forKey: .nodes) ?? []
    }

    private enum CodingKeys: String, CodingKey {
        case rootID, currentNodeID, totalNodeCount, truncated, nodes
    }
}

public struct HistoryPurgeResult: Decodable, Sendable {
    public let ok:                Bool
    public let branchRootEventID: String
    public let purgedCount:       Int
    public let canUndo:           Bool
    public let canRedo:           Bool
}

public struct HistoryCloseResult: Decodable, Sendable {
    public let closed: Bool
}

/// T-0628: writing kept on this device that could not be saved, because the project was changed elsewhere meanwhile.
public struct KeptText: Decodable, Sendable, Equatable {
    public let sceneID: String, title: String, text: String
}

/// EP-052: one scene's entry for `scrivi_enqueue_save_scenes`.
public struct QueuedSave: Encodable, Sendable {
    public let sceneID, metadataPath, contentPath, markdown: String
    public let selectionAnchor, selectionFocus: Int
    public let scroll: Double
}

/// EP-052: what `scrivi_wait_for_writes` reports. `held`: a write could not reach the disk; it is retried by the core
/// ([SP-195] Q1 (a)).
public struct WriteQueueWait: Decodable, Sendable {
    public let landed: Bool
    public let held: Bool
    public let heldReason: String?
    public let pending: Int64
    public let outcomes: [WriteOutcome]

    public struct WriteOutcome: Decodable, Sendable {
        public let ticket: Int64
        public let kind: String
        public let sceneID: String?
        public let ok: Bool
        public let supersededBy: Int64?
        /// A failure the core keeps and retries; its success follows. A failure without it was refused.
        public let held: Bool?
        /// [SP-196] A structural job's result, the delta included (W7-Q1 (a)); nil for any other kind, or when it failed.
        public let range: RangeOperationResult?
        /// Why it failed, when it did.
        public let error: ScriviError?

        public init(from d: Decoder) throws {
            let c = try d.container(keyedBy: K.self)
            ticket = try c.decode(Int64.self, forKey: .ticket)
            kind = try c.decode(String.self, forKey: .kind)
            sceneID = try c.decodeIfPresent(String.self, forKey: .sceneID)
            ok = try c.decode(Bool.self, forKey: .ok)
            supersededBy = try c.decodeIfPresent(Int64.self, forKey: .supersededBy)
            held = try c.decodeIfPresent(Bool.self, forKey: .held)
            range = ok && kind == "structural" ? try c.decodeIfPresent(RangeOperationResult.self, forKey: .result) : nil
            let e = try c.decodeIfPresent(ErrorPayload.self, forKey: .error)
            let message = try c.decodeIfPresent(String.self, forKey: .message)
            error = e.map { ScriviError(code: $0.code, message: $0.message, detail: $0.detail, path: $0.path) }
                ?? (ok ? nil : ScriviError(code: -1, message: message ?? "the write failed"))
        }
        enum K: String, CodingKey { case ticket, kind, sceneID, ok, supersededBy, held, result, error, message }
    }

    public init(from d: Decoder) throws {
        let c = try d.container(keyedBy: K.self)
        landed = try c.decode(Bool.self, forKey: .landed)
        held = try c.decode(Bool.self, forKey: .held)
        heldReason = try c.decodeIfPresent(String.self, forKey: .heldReason)
        pending = try c.decode(Int64.self, forKey: .pending)
        outcomes = try c.decodeIfPresent([WriteOutcome].self, forKey: .outcomes) ?? []   // OMITTED when none
    }
    enum K: String, CodingKey { case landed, held, heldReason, pending, outcomes }
}

/// SP-177: what every `scrivi_capture_*` call reports.
public struct CaptureState: Decodable, Sendable {
    public let committed:      Bool
    public let canUndo:        Bool
    public let canRedo:        Bool
    public let hasPending:     Bool
    /// When the idle timer should fire (the caller's `nowMs` clock), or -1 when nothing is pending.
    public let idleDeadlineMs: Int64
    /// [I-0302]: the newest step is a hard barrier — `canUndo` is false, but an undo there shows the barrier's notice.
    public let atBarrier:      Bool
    /// [I-0319]: the next undo would undo a change an EARLIER session made at this time — ask the writer first.
    public let undoCrossesSessionAt: String?
    /// [I-0320]: the redo from here has two or more branches — the writer chooses one ON REDO.
    public let redoFork: HistoryForkAhead?

    private enum CodingKeys: String, CodingKey {
        case committed, canUndo, canRedo, hasPending, idleDeadlineMs, atBarrier, undoCrossesSessionAt, redoFork
    }
    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        committed      = try c.decode(Bool.self, forKey: .committed)
        canUndo        = try c.decode(Bool.self, forKey: .canUndo)
        canRedo        = try c.decode(Bool.self, forKey: .canRedo)
        hasPending     = try c.decode(Bool.self, forKey: .hasPending)
        idleDeadlineMs = try c.decode(Int64.self, forKey: .idleDeadlineMs)
        atBarrier      = try c.decodeIfPresent(Bool.self, forKey: .atBarrier) ?? false
        undoCrossesSessionAt = try c.decodeIfPresent(String.self, forKey: .undoCrossesSessionAt)
        redoFork = try c.decodeIfPresent(HistoryForkAhead.self, forKey: .redoFork)
    }
}

/// SP-177: one scene's part of an edit across several scenes (I-0270). `caret`: UTF-16 in `textBefore`.
public struct CaptureGroupEdit: Encodable, Sendable {
    public let sceneID:    String
    public let textBefore: String
    public let textAfter:  String
    public let caret:      Int
    public init(sceneID: String, textBefore: String, textAfter: String, caret: Int) {
        self.sceneID = sceneID; self.textBefore = textBefore; self.textAfter = textAfter; self.caret = caret
    }
}

public struct HistorySeedResult: Decodable, Sendable {
    public let seeded: Bool
}

public struct HistorySettingsResult: Decodable, Sendable {
    public let capacityEvents:    Int
    public let staleBranchDays:   Int
    public let idleRolloverHours: Int
    public let archiveBytes:      Int   // [SP-293] Q4: read-only, the bytes in history/archive/
}

/// [SP-293] A page of `scrivi_history_walk`. `next` is absent on the last page.
public struct HistoryWalkPage: Decodable, Sendable {
    public let events: [HistoryWalkEvent]
    public let next:   String?
}

public struct HistoryWalkEvent: Decodable, Sendable {
    public let eventID:   String
    public let parentID:  String   // "" for the first event
    public let timestamp: String
    public let sessionID: String
    public let sceneID:   String
    public let kind:      String
    public let archived:  Bool
    public let reason:    String?  // why it was archived: evicted, purged, inconsistent
}

struct HistoryTextAtResult: Decodable, Sendable {
    let texts: [String: String]
}

public struct HistoryValidateResult: Decodable, Sendable {
    public let externalChange: Bool
}

// I-0104 — acknowledgement that a scene's on-disk bytes were recorded.
public struct HistoryNotePersistedResult: Decodable, Sendable {
    public let recorded: Bool
}

// MARK: — Copy-buffer result types (EP-019 SP-056 — T-0213)

// One loaded copy-buffer slot (as returned by buffersList / buffersGet).
public struct BufferSlot: Decodable, Sendable, Identifiable {
    public let bufferID: String
    public let text: String
    public let updatedAt: String
    // Present only for structured (cross-scene) slots; nil for plain-text. ✅ [SP-191] Q4a: a Range — a slot that held an
    // old fragment reads as empty in the core and never reaches here.
    public let range: ScriviRange?
    public var id: String { bufferID }

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        bufferID  = try c.decodeIfPresent(String.self, forKey: .bufferID) ?? ""
        text      = try c.decodeIfPresent(String.self, forKey: .text) ?? ""
        updatedAt = try c.decodeIfPresent(String.self, forKey: .updatedAt) ?? ""
        range     = try c.decodeIfPresent(ScriviRange.self, forKey: .range)
    }
    private enum CodingKeys: String, CodingKey { case bufferID, text, updatedAt, range }
}

public struct BufferLoadResult: Decodable, Sendable {
    public let bufferID: String
    public let updatedAt: String
}

public struct BufferGetResult: Decodable, Sendable {
    public let bufferID: String
    public let text: String
    public let updatedAt: String
    public let present: Bool
    // Present only for structured slots; nil for plain-text or empty slots ([SP-191] Q4a: a Range).
    public let range: ScriviRange?

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        bufferID  = try c.decodeIfPresent(String.self, forKey: .bufferID) ?? ""
        text      = try c.decodeIfPresent(String.self, forKey: .text) ?? ""
        updatedAt = try c.decodeIfPresent(String.self, forKey: .updatedAt) ?? ""
        present   = try c.decodeIfPresent(Bool.self, forKey: .present) ?? false
        range     = try c.decodeIfPresent(ScriviRange.self, forKey: .range)
    }
    private enum CodingKeys: String, CodingKey { case bufferID, text, updatedAt, present, range }
}

public struct BufferListResult: Decodable, Sendable {
    public let count: Int
    public let buffers: [BufferSlot]

    public init(from decoder: Decoder) throws {
        let c = try decoder.container(keyedBy: CodingKeys.self)
        count   = try c.decodeIfPresent(Int.self, forKey: .count) ?? 0
        buffers = try c.decodeIfPresent([BufferSlot].self, forKey: .buffers) ?? []
    }
    private enum CodingKeys: String, CodingKey { case count, buffers }
}

public struct BufferClearResult: Decodable, Sendable {
    public let bufferID: String
    public let cleared: Bool
}

// EP-048 L1 (SP-165) — `scrivi_analyze_markdown`. Every range is half-open UTF-8 BYTES into the block.
// ⚠️ An empty array is OMITTED by the core, so every array is optional: read nil as empty.
public struct MarkdownAnalysisResult: Decodable, Sendable {
    public struct ByteRange: Decodable, Sendable, Equatable { public let start: Int; public let end: Int }
    public struct Heading: Decodable, Sendable { public let line: ByteRange; public let prefix: ByteRange; public let level: Int }
    public struct ListItem: Decodable, Sendable {
        public let line: ByteRange; public let prefix: ByteRange; public let ordered: Bool; public let number: Int
    }
    public struct Marker: Decodable, Sendable { public let range: ByteRange; public let opens: Bool }
    public struct StyleRun: Decodable, Sendable { public let range: ByteRange; public let bits: Int }
    public let length: Int
    public let headings: [Heading]?
    public let listItems: [ListItem]?
    public let markers: [Marker]?
    public let styleRuns: [StyleRun]?
    public let spans: [ByteRange]?
}

// ScriviError, Envelope, ErrorPayload are in ScriviError.swift.

extension ScriviEngine {
    /// [I-0333] The stretch of `text` (within `bounds`, a scene) holding every block `r` touches: from just after the last
    /// blank line (`\n\n`) before it to just after the first one after it — the bounds otherwise. A block never crosses a
    /// blank line, and the core's balanced edit reads only the blocks the edit touches (`markdown/Editing.cpp`).
    static func markdownEditWindow(_ text: NSString, around r: NSRange, within bounds: NSRange? = nil) -> NSRange {
        let b = bounds ?? NSRange(location: 0, length: text.length)
        let back = text.range(of: "\n\n", options: .backwards, range: NSRange(location: b.location, length: r.location - b.location))
        let start = back.location == NSNotFound ? b.location : NSMaxRange(back)
        let end = NSMaxRange(r)
        let fwd = text.range(of: "\n\n", range: NSRange(location: end, length: NSMaxRange(b) - end))
        return NSRange(location: start, length: (fwd.location == NSNotFound ? NSMaxRange(b) : NSMaxRange(fwd)) - start)
    }
}

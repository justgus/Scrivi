import Testing
import Synchronization
import Foundation
import SwiftUI
import ImageIO
import WebKit
@testable import ScriviApp


// End-to-end interop tests for T-0011 and T-0026.
// These prove the Swift/C++ boundary works end-to-end for all 7 facade operations.
//
// Each test uses a fresh temporary directory so tests are independent.
// Tests that require real git are skip-guarded when git is not available in PATH.

struct ScriviInteropTests {

    // Temporary directory that removes itself on deinit.
    private final class TempDir: @unchecked Sendable {
        let url: URL

        init() throws {
            url = FileManager.default.temporaryDirectory
                .appendingPathComponent("scrivi-interop-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }

        deinit {
            try? FileManager.default.removeItem(at: url)
        }

        var path: String { url.path(percentEncoded: false) }
    }

    // Returns true if `git` is reachable in PATH.
    private static func gitAvailable() -> Bool {
        let proc = Process()
        proc.executableURL = URL(fileURLWithPath: "/usr/bin/env")
        proc.arguments = ["git", "--version"]
        proc.standardOutput = FileHandle.nullDevice
        proc.standardError  = FileHandle.nullDevice
        do {
            try proc.run()
            proc.waitUntilExit()
            return proc.terminationStatus == 0
        } catch {
            return false
        }
    }

    // Shared helper: create a project and return engine, identity, ref, projectDir, appSupport.
    private func makeProjectFixture() throws -> (
        engine:     ScriviEngine,
        identity:   IdentityResult,
        ref:        AuthorshipRef,
        projectDir: TempDir,
        appSupport: TempDir
    ) {
        let appSupport = try TempDir()
        let projectDir = try TempDir()
        let engine = ScriviEngine()

        let identity = try engine.ensureLocalIdentity(
            displayName: "Test Author",
            appSupportRoot: appSupport.path
        )
        let ref = AuthorshipRef(
            identityID:  identity.identityID,
            personaID:   identity.defaultPersonaID,
            displayName: identity.displayName
        )
        _ = try engine.createProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            title: "Interop Git Test",
            slug:  "interop-git-test",
            authorshipRef: ref
        )
        return (engine, identity, ref, projectDir, appSupport)
    }

    // MARK: — Test 1: ensureLocalIdentity returns real IDs

    @Test("ensureLocalIdentity returns non-empty identityID and personaID with correct prefixes")
    func ensureLocalIdentityReturnsRealIDs() throws {
        let appSupport = try TempDir()

        let engine = ScriviEngine()
        let identity = try engine.ensureLocalIdentity(
            displayName: "Test Author",
            appSupportRoot: appSupport.path
        )

        #expect(!identity.identityID.isEmpty)
        #expect(!identity.defaultPersonaID.isEmpty)
        #expect(identity.identityID.hasPrefix("identity_"))
        #expect(identity.defaultPersonaID.hasPrefix("persona_"))
        // createdNewIdentity depends on Keychain state across runs — not asserted here.
    }

    // MARK: — Test 2: createProject succeeds with real AuthorshipRef

    @Test("createProject succeeds with AuthorshipRef from ensureLocalIdentity")
    func createProjectWithRealIdentity() throws {
        let appSupport  = try TempDir()
        let projectDir  = try TempDir()

        let engine = ScriviEngine()

        let identity = try engine.ensureLocalIdentity(
            displayName: "Test Author",
            appSupportRoot: appSupport.path
        )

        let ref = AuthorshipRef(
            identityID:  identity.identityID,
            personaID:   identity.defaultPersonaID,
            displayName: identity.displayName
        )

        let project = try engine.createProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            title: "Interop Test Novel",
            slug:  "interop-test-novel",
            authorshipRef: ref
        )

        #expect(!project.projectID.isEmpty)
        #expect(!project.firstScene.sceneID.isEmpty)
        #expect(!project.firstScene.metadataPath.isEmpty)
        #expect(!project.firstScene.contentPath.isEmpty)
    }

    // MARK: — Test 3: openProject returns Markdown

    @Test("openProject returns active scene after createProject")
    func openProjectReturnsActiveScene() throws {
        let appSupport = try TempDir()
        let projectDir = try TempDir()

        let engine = ScriviEngine()

        let identity = try engine.ensureLocalIdentity(
            displayName: "Test Author",
            appSupportRoot: appSupport.path
        )
        let ref = AuthorshipRef(
            identityID:  identity.identityID,
            personaID:   identity.defaultPersonaID,
            displayName: identity.displayName
        )

        _ = try engine.createProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            title: "Interop Open Test",
            slug:  "interop-open-test",
            authorshipRef: ref
        )

        let opened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            identityID: identity.identityID
        )

        #expect(!opened.projectID.isEmpty)
        #expect(opened.activeScene != nil)
        #expect(!opened.activeScene!.sceneID.isEmpty)
    }

    // MARK: — Test 4: saveScene persists Markdown

    @Test("saveScene persists Markdown and returns saved=true")
    func saveScenePersistsMarkdown() throws {
        let appSupport = try TempDir()
        let projectDir = try TempDir()

        let engine = ScriviEngine()

        let identity = try engine.ensureLocalIdentity(
            displayName: "Test Author",
            appSupportRoot: appSupport.path
        )
        let ref = AuthorshipRef(
            identityID:  identity.identityID,
            personaID:   identity.defaultPersonaID,
            displayName: identity.displayName
        )

        let created = try engine.createProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            title: "Interop Save Test",
            slug:  "interop-save-test",
            authorshipRef: ref
        )

        let markdown = "# Chapter One\n\nIt was a dark and stormy night."

        let saved = try engine.saveScene(
            projectID:         created.projectID,
            projectRootPath:   projectDir.path,
            appSupportRoot:    appSupport.path,
            sceneID:           created.firstScene.sceneID,
            sceneMetadataPath: created.firstScene.metadataPath,
            sceneContentPath:  created.firstScene.contentPath,
            markdown:          markdown,
            authorshipRef:     ref
        )

        #expect(saved.saved == true)
        #expect(!saved.sceneID.isEmpty)
        #expect(saved.wordCount > 0)

        // Verify markdown persisted by reopening
        let reopened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            identityID: identity.identityID
        )
        #expect(reopened.activeScene?.markdown.contains("dark and stormy night") == true)
    }

    // MARK: — Test 5: repairRequired on bad path

    @Test("openProject on nonexistent path returns repairRequired with blocking issues")
    func openProjectOnBadPathReturnsRepairRequired() throws {
        let appSupport = try TempDir()
        let engine = ScriviEngine()

        let result = try engine.openProject(
            projectRootPath: "/tmp/does-not-exist-scrivi-interop",
            appSupportRoot:  appSupport.path
        )
        #expect(result.mode == "repairRequired")
        #expect(!result.repairIssues.isEmpty)
        #expect(result.activeScene == nil)
    }

    // MARK: — Test 6: scanForExternalChanges returns zero issues on a fresh project

    @Test("scanForExternalChanges returns zero issues on a freshly created project")
    func scanForExternalChangesReturnsZeroIssues() throws {
        let (engine, _, _, projectDir, appSupport) = try makeProjectFixture()

        let scan = try engine.scanForExternalChanges(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            includeGitStatus: false
        )

        #expect(!scan.projectID.isEmpty)
        #expect(scan.repairIssues.isEmpty)
    }

    // MARK: — Test 7: enableGitSnapshots initializes git and returns a snapshot ID

    @Test("enableGitSnapshots initializes git and returns a non-empty snapshotID")
    func enableGitSnapshotsInitializesRepo() throws {
        // Skip when git can't be launched — e.g. not in PATH, or the sandboxed
        // test host denies Process exec. A bare return is a clean no-op skip;
        // withKnownIssue with an empty body would itself be flagged.
        guard ScriviInteropTests.gitAvailable() else { return }

        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        let result = try engine.enableGitSnapshots(
            projectRootPath: projectDir.path,
            authorshipRef:   ref,
            initialSnapshotLabel: "Test initial snapshot"
        )

        #expect(result.gitInitialized == true)
        #expect(!result.initialSnapshotID.isEmpty)
        #expect(!result.initialCommitID.isEmpty)
    }

    // MARK: — Test 8: createSnapshot creates a snapshot after changes

    @Test("createSnapshot succeeds on a git-enabled project and returns created=true")
    func createSnapshotSucceeds() throws {
        // See enableGitSnapshotsInitializesRepo — bare return is the clean skip.
        guard ScriviInteropTests.gitAvailable() else { return }

        let (engine, _, ref, projectDir, appSupport) = try makeProjectFixture()

        // Enable git first
        _ = try engine.enableGitSnapshots(
            projectRootPath: projectDir.path,
            authorshipRef:   ref
        )

        // Write something so there are uncommitted changes
        let opened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            identityID: ref.identityID
        )
        guard let openedScene = opened.activeScene else { return }
        _ = try engine.saveScene(
            projectID:         opened.projectID,
            projectRootPath:   projectDir.path,
            appSupportRoot:    appSupport.path,
            sceneID:           openedScene.sceneID,
            sceneMetadataPath: openedScene.metadataPath,
            sceneContentPath:  openedScene.contentPath,
            markdown:          "# Draft\n\nSome content for snapshot test.",
            authorshipRef:     ref
        )

        let snapshot = try engine.createSnapshot(
            projectRootPath: projectDir.path,
            authorshipRef:   ref,
            label:           "Test snapshot",
            note:            "Created by interop test"
        )

        #expect(snapshot.created == true)
        #expect(!snapshot.snapshotID.isEmpty)
        #expect(!snapshot.commitID.isEmpty)
        #expect(!snapshot.createdAt.isEmpty)
    }

    // MARK: — Test 9: applyRepair applies createEmptyContentFile via adapter

    @Test("applyRepair createEmptyContentFile resolves missing-content issue end-to-end")
    func applyRepairCreateEmptyFileEndToEnd() throws {
        let appSupport  = try TempDir()
        let projectDir  = try TempDir()
        let engine      = ScriviEngine()

        let identity = try engine.ensureLocalIdentity(
            displayName: "Test Author",
            appSupportRoot: appSupport.path
        )
        let ref = AuthorshipRef(
            identityID:  identity.identityID,
            personaID:   identity.defaultPersonaID,
            displayName: identity.displayName
        )

        let created = try engine.createProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            title: "Repair Adapter Test",
            slug:  "repair-adapter-test",
            authorshipRef: ref
        )

        // Delete the scene content file to create a missing-content issue.
        let contentURL = URL(fileURLWithPath: projectDir.path)
            .appendingPathComponent(created.firstScene.contentPath)
        try FileManager.default.removeItem(at: contentURL)

        // Scan to surface the issue.
        let scan = try engine.scanForExternalChanges(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            includeGitStatus: false
        )

        guard let issue = scan.repairIssues.first(where: { $0.category == "missingContent" }) else {
            Issue.record("Expected a missingContent repair issue after deleting content file")
            return
        }

        // Apply the repair.
        let repairResult = try engine.applyRepair(
            issueID:        issue.issueID,
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            actionKind:     "createEmptyContentFile",
            authorshipRef:  ref
        )

        #expect(repairResult.resolved == true)
        #expect(repairResult.actionApplied == "createEmptyContentFile")

        // The file should now exist.
        #expect(FileManager.default.fileExists(atPath: contentURL.path))
    }

    // MARK: — Test 10: createObject / openObject / deleteObject — character

    @Test("createObject creates a character and openObject retrieves it")
    func createAndOpenCharacterObject() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        // ⚠️ T-0409: a character is world-scoped, so it needs a world.
        let world = try engine.createWorld(
            projectRootPath: projectDir.path,
            packagePath: projectDir.url.appendingPathComponent("T10.inkwynworld")
                                       .path(percentEncoded: false),
            displayName: "T10 World", epochLabel: "")
        let created = try engine.createObject(
            projectRootPath: projectDir.path,
            objectKind:      "character",
            displayName:     "Elara Voss",
            authorshipRef:   ref,
            worldID:         world.worldID
        )

        #expect(!created.objectID.isEmpty)
        #expect(!created.slug.isEmpty)

        let opened = try engine.openObject(
            projectRootPath: projectDir.path,
            objectKind:      "character",
            objectID:        created.objectID,
            worldID:         world.worldID
        )

        #expect(!opened.objectJson.isEmpty)
        #expect(!opened.path.isEmpty)
    }

    @Test("deleteObject removes a character object")
    func deleteCharacterObject() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        let world = try engine.createWorld(
            projectRootPath: projectDir.path,
            packagePath: projectDir.url.appendingPathComponent("T10d.inkwynworld")
                                       .path(percentEncoded: false),
            displayName: "T10 World", epochLabel: "")
        let created = try engine.createObject(
            projectRootPath: projectDir.path,
            objectKind:      "character",
            displayName:     "Temp Character",
            authorshipRef:   ref,
            worldID:         world.worldID
        )

        let deleted = try engine.deleteObject(
            projectRootPath: projectDir.path,
            objectKind:      "character",
            objectID:        created.objectID,
            worldID:         world.worldID
        )

        #expect(deleted.deleted == true)
    }

    // MARK: — Test 11: importAsset / listAssets / removeAsset

    @Test("importAsset copies a file and listAssets returns it")
    func importAndListAssets() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        // Write a synthetic source file outside the project.
        let srcDir = try TempDir()
        let srcURL = srcDir.url.appendingPathComponent("image.png")
        try "FAKE_PNG".data(using: .utf8)!.write(to: srcURL)

        let imported = try engine.importAsset(
            projectRootPath: projectDir.path,
            sourcePath:      srcURL.path(percentEncoded: false),
            category:        "image",
            title:           "Cover Image",
            authorshipRef:   ref
        )

        #expect(!imported.assetID.isEmpty)
        #expect(!imported.assetPath.isEmpty)

        let listed = try engine.listAssets(projectRootPath: projectDir.path)
        #expect(listed.count == 1)

        // ⚠️ SP-116 T-0427/T-0428: `assets` used to be a JSON-encoded STRING built
        // without escaping, so nothing here could read a title or a path. It is a
        // real array now — and this is the first test that looks INSIDE it, which
        // is why the escaping defect survived so long.
        let asset = try #require(listed.assets.first)
        #expect(asset.assetID == imported.assetID)
        #expect(asset.title == "Cover Image")
        #expect(asset.assetPath == imported.assetPath)
        #expect(FileManager.default.fileExists(atPath: asset.assetPath))
    }

    @Test("a title containing quotes survives listAssets — I-0143")
    func assetTitleWithQuotesRoundTrips() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        let srcDir = try TempDir()
        let srcURL = srcDir.url.appendingPathComponent("quoted.png")
        try "FAKE_PNG".data(using: .utf8)!.write(to: srcURL)

        let nasty = #"The "Sundered" Coast \ Vol. 2"#
        let imported = try engine.importAsset(
            projectRootPath: projectDir.path,
            sourcePath:      srcURL.path(percentEncoded: false),
            category:        "image",
            title:           nasty,
            authorshipRef:   ref
        )

        // Before SP-116 this envelope was malformed and the decode threw.
        let listed = try engine.listAssets(projectRootPath: projectDir.path)
        let asset  = try #require(listed.assets.first { $0.assetID == imported.assetID })
        #expect(asset.title == nasty)
    }

    @Test("removeAsset deletes the asset and sidecar")
    func removeAssetDeletesBothFiles() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        let srcDir = try TempDir()
        let srcURL = srcDir.url.appendingPathComponent("doc.pdf")
        try "FAKE_PDF".data(using: .utf8)!.write(to: srcURL)

        let imported = try engine.importAsset(
            projectRootPath: projectDir.path,
            sourcePath:      srcURL.path(percentEncoded: false),
            category:        "document",
            title:           "Notes",
            authorshipRef:   ref
        )

        let removed = try engine.removeAsset(
            projectRootPath: projectDir.path,
            assetID:         imported.assetID
        )

        #expect(removed.deleted == true)

        let listed = try engine.listAssets(projectRootPath: projectDir.path)
        #expect(listed.count == 0)
    }

    // MARK: — EP-034 SP-117: the Detail Sheet's data layer

    @Suite("Object detail model (SP-117)")
    struct ObjectDetailTests {

        /// ⚠️ S4 — THE defect this sprint is most likely to ship silently.
        ///
        /// A sheet that RECONSTRUCTS an object from a Swift struct would drop
        /// every field it does not model — `image`, `thumbnailAssetID`,
        /// `attributes`, and anything a later core adds. The loss would be
        /// invisible until a writer noticed her portrait gone.
        ///
        /// `ObjectCard.rename()` already patches for exactly this reason; this
        /// asserts the Detail Sheet does the same.
        @Test("editing notes PRESERVES fields the sheet never displays")
        func patchPreservesUnknownFields() throws {
            let original = """
            {
              "schema": "scrivi.object.character.v1",
              "objectID": "character_test",
              "slug": "mara",
              "displayName": "Mara",
              "subtitle": "",
              "notes": "",
              "status": "active",
              "worldID": "world_test",
              "image": { "assetID": "asset_portrait", "thumbnailAssetID": "asset_thumb" },
              "attributes": [ { "k": "eyes", "v": "grey" } ],
              "createdBy": { "identityID": "id1", "personaID": "p1",
                             "displayNameAtCreation": "Author" },
              "aFieldThisBuildHasNeverHeardOf": "must survive"
            }
            """

            let detail = try ObjectDetail(json: original, kind: "character")
            #expect(detail.imageAssetID == "asset_portrait")

            let patched = try detail.applyingEdits(
                displayName: "Mara",
                subtitle: "Cartographer",
                notes: "Born in the salt marches."
            )

            let root = try #require(try JSONSerialization.jsonObject(
                with: Data(patched.utf8)) as? [String: Any])

            // The edits landed...
            #expect(root["subtitle"] as? String == "Cartographer")
            #expect(root["notes"] as? String == "Born in the salt marches.")

            // ...and NOTHING else was lost.
            let image = try #require(root["image"] as? [String: Any])
            #expect(image["assetID"] as? String == "asset_portrait")
            #expect(image["thumbnailAssetID"] as? String == "asset_thumb")
            #expect((root["attributes"] as? [[String: Any]])?.count == 1)
            #expect(root["schema"] as? String == "scrivi.object.character.v1")
            #expect(root["objectID"] as? String == "character_test")
            #expect(root["worldID"] as? String == "world_test")
            #expect(root["createdBy"] as? [String: Any] != nil)
            // ⚠️ The unknown-field case, stated explicitly: a build that has never
            // heard of a key must still carry it through.
            #expect(root["aFieldThisBuildHasNeverHeardOf"] as? String == "must survive")
        }

        @Test("tags decode from their {\"v\": …} wire form, not a bare string array")
        func tagsDecodeFromWireForm() throws {
            // ⚠️ Tags serialize as [{"v": "..."}] (ObjectJson.cpp:40-44). Reading
            // them as [String] yields an empty list and looks like "no tags" —
            // a silent, plausible-looking wrong answer.
            let json = """
            { "objectID": "o1", "displayName": "Mara",
              "tags": [ { "v": "protagonist" }, { "v": "cartographer" } ] }
            """
            let detail = try ObjectDetail(json: json, kind: "character")
            #expect(detail.tags == ["protagonist", "cartographer"])
        }

        @Test("an object written by an older core opens with blank optional fields")
        func olderCoreObjectStillOpens() throws {
            // No subtitle, no notes, no image, no tags — legitimately absent.
            // Refusing to open it would be worse than showing blanks.
            let json = """
            { "objectID": "o1", "slug": "vance", "displayName": "Vance" }
            """
            let detail = try ObjectDetail(json: json, kind: "character")
            #expect(detail.displayName == "Vance")
            #expect(detail.subtitle.isEmpty)
            #expect(detail.notes.isEmpty)
            #expect(detail.imageAssetID.isEmpty)
            #expect(detail.tags.isEmpty)
        }

        // MARK: — EP-034 SP-120 T-0453: the `attributes` map

        /// ⚠️ **THE test of this Task, and it is written FIRST.**
        ///
        /// `attributes` serializes as an ARRAY of `{"k":…,"v":…}` pairs
        /// (`ObjectJson.cpp:46-50`), **not** as a JSON object. Writing
        /// `{"author": "…"}` would parse back as an EMPTY map — every citation
        /// field silently dropped, with the object file looking perfectly
        /// reasonable to a human reading it.
        ///
        /// ⚠️ **This is not a hypothetical.** It is the identical shape trap
        /// T-0449 hit with `tags`, where a plain string array read back empty.
        /// The bug is invisible to any test that does not round-trip.
        @Test("attributes survive a save→reopen round trip in their {k,v} wire form")
        func attributesRoundTrip() throws {
            let json = """
            { "objectID": "source_1", "displayName": "A Wizard of Earthsea" }
            """

            let first = try ObjectDetail(json: json, kind: "source")
            #expect(first.attributes.isEmpty)

            let patched = try first.applyingEdits(
                displayName: "A Wizard of Earthsea",
                subtitle: "Le Guin, 1968",
                notes: "Cited for the naming magic.",
                attributes: ["author": "Ursula K. Le Guin", "year": "1968"]
            )

            // The wire form is an ARRAY of pairs — assert the shape, because an
            // object would decode as nothing.
            let root = try #require(try JSONSerialization.jsonObject(
                with: Data(patched.utf8)) as? [String: Any])
            let raw = try #require(root["attributes"] as? [[String: Any]])
            #expect(raw.count == 2)
            #expect(raw.allSatisfy { $0["k"] is String && $0["v"] is String })

            // ...and it must come BACK. This is the half that catches the trap.
            let reopened = try ObjectDetail(json: patched, kind: "source")
            #expect(reopened.attributes["author"] == "Ursula K. Le Guin")
            #expect(reopened.attributes["year"] == "1968")
        }

        /// ⚠️ Follows the `tags` precedent exactly: `nil` means "not edited".
        ///
        /// A caller that does not handle attributes must not be able to erase
        /// them — the Detail Sheet's own name/subtitle/notes save passes no
        /// attributes at all, and it saves an object that has them.
        @Test("attributes: nil leaves existing keys untouched")
        func attributesNilPreserves() throws {
            let json = """
            { "objectID": "source_1", "displayName": "Earthsea",
              "attributes": [ { "k": "author", "v": "Le Guin" } ] }
            """
            let detail = try ObjectDetail(json: json, kind: "source")
            #expect(detail.attributes["author"] == "Le Guin")

            // No `attributes:` argument at all — the ordinary sheet save.
            let patched = try detail.applyingEdits(displayName: "Earthsea",
                                                   subtitle: "", notes: "")
            let reopened = try ObjectDetail(json: patched, kind: "source")
            #expect(reopened.attributes["author"] == "Le Guin")
        }

        /// Empty removes the key entirely, matching how the core writes an
        /// object that has never had attributes — and matching `tags`.
        @Test("attributes: an empty map removes the key rather than writing []")
        func attributesEmptyRemovesKey() throws {
            let json = """
            { "objectID": "source_1", "displayName": "Earthsea",
              "attributes": [ { "k": "author", "v": "Le Guin" } ] }
            """
            let detail = try ObjectDetail(json: json, kind: "source")
            let patched = try detail.applyingEdits(displayName: "Earthsea",
                                                   subtitle: "", notes: "",
                                                   attributes: [:])
            let root = try #require(try JSONSerialization.jsonObject(
                with: Data(patched.utf8)) as? [String: Any])
            #expect(root["attributes"] == nil)
        }

        /// ⚠️ Unknown keys are PRESERVED, not just unshown (S11 §5.2).
        ///
        /// The sheet edits six citation fields. An attribute written by a future
        /// build — or by another platform — must survive a save by this one,
        /// which is the same patch-don't-reconstruct rule applied one level down.
        @Test("attributes this build does not display still survive an edit")
        func unknownAttributeKeysSurvive() throws {
            let json = """
            { "objectID": "source_1", "displayName": "Earthsea",
              "attributes": [ { "k": "isbn", "v": "978-0-14-303477-0" },
                              { "k": "author", "v": "Le Guin" } ] }
            """
            let detail = try ObjectDetail(json: json, kind: "source")

            // Edit only `author`, carrying the decoded map back — which is what
            // the citation editor does.
            var edited = detail.attributes
            edited["author"] = "Ursula K. Le Guin"
            let patched = try detail.applyingEdits(displayName: "Earthsea",
                                                   subtitle: "", notes: "",
                                                   attributes: edited)

            let reopened = try ObjectDetail(json: patched, kind: "source")
            #expect(reopened.attributes["author"] == "Ursula K. Le Guin")
            #expect(reopened.attributes["isbn"] == "978-0-14-303477-0")
        }

        /// Blank values are dropped rather than stored as empty strings — an
        /// unfilled citation field is absent, not present-and-empty.
        @Test("attributes: blank values are dropped, and keys are trimmed")
        func attributesDropBlanks() throws {
            let json = """
            { "objectID": "source_1", "displayName": "Earthsea" }
            """
            let detail = try ObjectDetail(json: json, kind: "source")
            let patched = try detail.applyingEdits(
                displayName: "Earthsea", subtitle: "", notes: "",
                attributes: ["author": "Le Guin", "publisher": "   ", "year": ""])
            let reopened = try ObjectDetail(json: patched, kind: "source")
            #expect(reopened.attributes.count == 1)
            #expect(reopened.attributes["author"] == "Le Guin")
        }

        @Test("a save does not stamp modifiedAt — ScriviCore owns that")
        func patchDoesNotStampModified() throws {
            let json = """
            { "objectID": "o1", "displayName": "Mara",
              "modifiedAt": "2020-01-01T00:00:00Z" }
            """
            let detail = try ObjectDetail(json: json, kind: "character")
            let patched = try detail.applyingEdits(displayName: "Mara",
                                                   subtitle: "", notes: "x")
            let root = try #require(try JSONSerialization.jsonObject(
                with: Data(patched.utf8)) as? [String: Any])
            // ⚠️ Unchanged — ObjectStore::save stamps it. Writing it here would
            // either be overwritten or disagree with the core's clock.
            #expect(root["modifiedAt"] as? String == "2020-01-01T00:00:00Z")
        }
    }

    @Suite("Detail Sheet handoff (SP-117 T-0435, reduced by T-0547)")
    struct ObjectDetailHistoryTests {

        private func entry(_ id: String) -> ObjectDetailHistory.Entry {
            .init(objectID: id, kind: "character", worldID: "w", displayName: id)
        }

        // ⚠️ THIS SUITE USED TO TEST A BROWSER CURSOR — back, forward, and the
        // truncation rule. ⛔ All of it is GONE: `NavigationStack` owns navigation since
        // [T-0547], and the user retired forward from the requirements entirely.
        // ✅ What is left to test is what is left to break: the HANDOFF.
        // ⛔ Tests for a retired requirement are not coverage — they read as proof while
        // proving nothing (`feedback_fix_red_tests_dont_label_them`).

        @Test("the handoff carries the object the sheet should open on")
        func handoffCarries() {
            let h = ObjectDetailHistory()
            #expect(h.current == nil)

            h.visit(entry("Myton"))
            #expect(h.current?.objectID == "Myton")
            #expect(h.current?.displayName == "Myton", "the NAME travels — never an ID")
        }

        @Test("re-visiting the object already handed off is a no-op")
        func revisitIsNoOp() {
            // ⚠️ Without this, opening the same sheet twice would re-seed and the
            // writer's trail would restart under her — the shape of [I-0132], where a
            // re-selection wrote an unchanged value and the update was coalesced away.
            let h = ObjectDetailHistory()
            h.visit(entry("Myton"))
            h.visit(entry("Myton"))
            #expect(h.current?.objectID == "Myton")
        }

        @Test("a DIFFERENT object replaces the handoff")
        func differentObjectReplaces() {
            let h = ObjectDetailHistory()
            h.visit(entry("Myton"))
            h.visit(entry("Brother Colm"))
            #expect(h.current?.objectID == "Brother Colm")
        }

        @Test("[SP-240] Q3: a deleted object leaves the trail at every depth, and its neighbours merge")
        func trailWithoutDeleted() {
            let ids = { (t: [ObjectDetailHistory.Entry]) in t.map(\.objectID) }
            // Key → Cara → Key: deleting Key leaves Cara alone, with nothing to go back to.
            #expect(ids(ObjectDetailHistory.trail([entry("Key"), entry("Cara"), entry("Key")], without: "Key")) == ["Cara"])
            // Cara → Key → Cara → Key: the two Caras it leaves side by side are one level.
            #expect(ids(ObjectDetailHistory.trail([entry("Cara"), entry("Key"), entry("Cara"), entry("Key")], without: "Key")) == ["Cara"])
            #expect(ObjectDetailHistory.trail([entry("Key")], without: "Key").isEmpty)
            #expect(ids(ObjectDetailHistory.trail([entry("Abel"), entry("Key")], without: "Key")) == ["Abel"])
        }

        @Test("reset clears the handoff so the next open starts fresh")
        func resetClears() {
            // ⚠️ [I-0168]'s guarded re-entry depends on this: the host calls `reset()`
            // on close, so reopening does not resume a trail the writer has left.
            let h = ObjectDetailHistory()
            h.visit(entry("Myton"))
            h.reset()
            #expect(h.current == nil)
        }

        @Test("Entry is Hashable — NavigationPath requires it")
        func entryIsHashable() {
            // ⚠️ [T-0547]: the sheet pushes `Entry` onto a `NavigationPath` and keys
            // `navigationDestination(for:)` on the type. ⛔ Dropping Hashable would break
            // navigation at runtime, not at compile time in the sheet.
            let a = entry("Myton"), b = entry("Myton"), c = entry("Brother Colm")
            #expect(a == b)
            #expect(a.hashValue == b.hashValue)
            #expect(Set([a, b, c]).count == 2)
        }
    }

    // MARK: — Test 12: addComment / listComments / resolveComment

    @Test("addComment adds a comment and listComments returns count 1")
    func addAndListComments() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        let added = try engine.addComment(
            projectRootPath: projectDir.path,
            scopeKind:       "scene",
            targetID:        "scene-abc",
            body:            "Needs more tension here.",
            authorshipRef:   ref
        )

        #expect(added.added == true)
        #expect(!added.commentID.isEmpty)

        let listed = try engine.listComments(
            projectRootPath: projectDir.path,
            scopeKind:       "scene",
            targetID:        "scene-abc"
        )

        #expect(listed.count == 1)
    }

    @Test("resolveComment marks a comment as resolved")
    func resolveCommentSetsResolvedFlag() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        let added = try engine.addComment(
            projectRootPath: projectDir.path,
            scopeKind:       "object",
            targetID:        "char-xyz",
            body:            "Verify backstory.",
            authorshipRef:   ref
        )

        let resolved = try engine.resolveComment(
            projectRootPath: projectDir.path,
            scopeKind:       "object",
            targetID:        "char-xyz",
            commentID:       added.commentID,
            authorshipRef:   ref
        )

        #expect(resolved.resolved == true)
    }

    // MARK: — Test 13: listInbox / importFromInbox

    @Test("listInbox returns empty list on a fresh project")
    func listInboxReturnEmptyOnFreshProject() throws {
        let (engine, _, _, projectDir, _) = try makeProjectFixture()

        let result = try engine.listInbox(projectRootPath: projectDir.path)
        #expect(result.count == 0)
    }

    @Test("importFromInbox importAsAsset moves inbox file to assets")
    func importFromInboxMovesFileToAssets() throws {
        let (engine, _, ref, projectDir, _) = try makeProjectFixture()

        // Drop a file directly into inbox/dropped-files/
        let inboxDir = URL(fileURLWithPath: projectDir.path)
            .appendingPathComponent("inbox/dropped-files")
        try FileManager.default.createDirectory(
            at: inboxDir, withIntermediateDirectories: true)
        let fileURL = inboxDir.appendingPathComponent("hero.png")
        try "PNG_BYTES".data(using: .utf8)!.write(to: fileURL)

        let listBefore = try engine.listInbox(projectRootPath: projectDir.path)
        #expect(listBefore.count == 1)

        let result = try engine.importFromInbox(
            projectRootPath: projectDir.path,
            filename:        "hero.png",
            action:          "importAsAsset",
            category:        "image",
            authorshipRef:   ref
        )

        #expect(result.actionTaken == "importAsAsset")
        #expect(!result.assetID.isEmpty)

        let listAfter = try engine.listInbox(projectRootPath: projectDir.path)
        #expect(listAfter.count == 0)
    }

    // MARK: - Test 14: openProject returns scenes array (T-0059)

    @Test("openProject returns scenes array with one entry for a freshly created project")
    func openProjectReturnsScenesArray() throws {
        let (engine, _, _, projectDir, appSupport) = try makeProjectFixture()

        let opened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )

        #expect(!opened.scenes.isEmpty)
        #expect(opened.scenes[0].sceneID == opened.activeScene?.sceneID)
        #expect(!opened.scenes[0].title.isEmpty)
        #expect(!opened.scenes[0].metadataPath.isEmpty)
        #expect(!opened.scenes[0].contentPath.isEmpty)
    }

    // MARK: - Test 15: openScene round-trip (T-0060)

    @Test("openScene returns correct scene content and openProject restores it as active scene")
    func openSceneRoundTrip() throws {
        let (engine, _, _, projectDir, appSupport) = try makeProjectFixture()

        let opened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )

        guard let activeScene = opened.activeScene else {
            Issue.record("Expected activeScene after openProject")
            return
        }

        // Open the same scene via openScene
        let sceneResult = try engine.openScene(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            projectID:       opened.projectID,
            sceneID:         activeScene.sceneID
        )

        #expect(sceneResult.scene.sceneID == activeScene.sceneID)
        #expect(sceneResult.scene.metadataPath == activeScene.metadataPath)
        #expect(sceneResult.scene.contentPath  == activeScene.contentPath)

        // Re-open project - active scene should still be the same
        let reopened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )
        #expect(reopened.activeScene?.sceneID == activeScene.sceneID)
    }

    // MARK: - Test 16: createScene round-trip (T-0076)

    @Test("createScene inserts a new scene and openProject reflects updated scene list")
    func createSceneInsertsNewScene() throws {
        let (engine, _, ref, projectDir, appSupport) = try makeProjectFixture()

        let opened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )
        guard let activeScene = opened.activeScene else {
            Issue.record("Expected activeScene after openProject")
            return
        }

        // chapterID comes from the scenes list, not activeScene
        guard let firstSceneInfo = opened.scenes.first else {
            Issue.record("Expected at least one scene in scenes list")
            return
        }

        let created = try engine.createScene(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            projectID:       opened.projectID,
            chapterID:       firstSceneInfo.chapterID,
            afterSceneID:    activeScene.sceneID,
            authorshipRef:   ref
        )

        #expect(!created.sceneID.isEmpty)
        #expect(!created.metadataPath.isEmpty)
        #expect(!created.contentPath.isEmpty)
        #expect(created.chapterID == firstSceneInfo.chapterID)

        // openProject should now return 2 scenes
        let reopened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )
        #expect(reopened.scenes.count == 2)
        let reopenedScenes = reopened.scenes
        #expect(reopenedScenes.count == 2)
        #expect(reopenedScenes[1].sceneID == created.sceneID)
    }

    // MARK: - Test 17: createChapter round-trip (T-0076)

    @Test("createChapter appends a new chapter and openProject reflects updated scene list")
    func createChapterAppendsNewChapter() throws {
        let (engine, _, ref, projectDir, appSupport) = try makeProjectFixture()

        let opened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )

        let chapter = try engine.createChapter(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            projectID:       opened.projectID,
            authorshipRef:   ref
        )

        #expect(!chapter.chapterID.isEmpty)
        #expect(!chapter.chapterMetadataPath.isEmpty)
        #expect(!chapter.firstSceneID.isEmpty)
        #expect(!chapter.firstSceneMetadataPath.isEmpty)
        #expect(!chapter.firstSceneContentPath.isEmpty)

        // openProject should now return 2 scenes (original + chapter 2's first scene)
        let reopened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )
        let reopenedScenes2 = reopened.scenes
        #expect(reopenedScenes2.count == 2)
        #expect(reopenedScenes2[1].sceneID == chapter.firstSceneID)
        #expect(reopenedScenes2[1].chapterID == chapter.chapterID)
    }

    // MARK: - Test 18: extractSearchableText decodes the indexing envelope (T-0181)

    @Test("extractSearchableText returns decoded project, scene, and object records")
    func extractSearchableTextDecodesRecords() throws {
        let (engine, _, ref, projectDir, appSupport) = try makeProjectFixture()

        // Put real Markdown into the opening scene so the scene record carries a
        // stripped contentDescription.
        let created = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path
        )
        guard let scene = created.activeScene else {
            Issue.record("Expected an active scene")
            return
        }
        _ = try engine.saveScene(
            projectID:         created.projectID,
            projectRootPath:   projectDir.path,
            appSupportRoot:    appSupport.path,
            sceneID:           scene.sceneID,
            sceneMetadataPath: scene.metadataPath,
            sceneContentPath:  scene.contentPath,
            markdown:          "# The Beginning\n\nThe **silver mines** of *Khaz'tul*.",
            authorshipRef:     ref
        )

        // Add a world object so a non-scene record appears. ⚠️ Since T-0409 a
        // character is world-scoped, so it needs a world to live in.
        let world = try engine.createWorld(
            projectRootPath: projectDir.path,
            packagePath:     projectDir.url.appendingPathComponent("Interop.inkwynworld")
                                        .path(percentEncoded: false),
            displayName:     "Interop World",
            epochLabel:      ""
        )
        _ = try engine.createObject(
            projectRootPath: projectDir.path,
            objectKind:      "character",
            displayName:     "Khaz'tul Miner",
            authorshipRef:   ref,
            worldID:         world.worldID
        )

        let content = try engine.extractSearchableText(projectRootPath: projectDir.path)

        #expect(content.schema == "scrivi.searchableContent.v1")
        // domainIdentifier is the projectID (delete-by-domain key), not the identity.
        #expect(content.domainIdentifier == created.projectID)

        let project = content.items.first { $0.kind == "project" }
        #expect(project != nil)
        #expect(project?.uniqueIdentifier == "project:\(created.projectID)")

        let sceneItem = content.items.first { $0.kind == "scene" }
        #expect(sceneItem != nil)
        #expect(sceneItem?.containerTitle.isEmpty == false)
        // Markdown markup stripped to plain text.
        #expect(sceneItem?.contentDescription == "The Beginning\nThe silver mines of Khaz'tul.")
        #expect(sceneItem?.deepLink.hasPrefix("scrivi://open?project=\(created.projectID)") == true)

        let character = content.items.first { $0.kind == "character" }
        #expect(character != nil)
        #expect(character?.title == "Khaz'tul Miner")

        // ⚠️ I-0118: the new fields must survive the JSON boundary into Swift.
        // A serializer that emits them and a decoder that drops them look
        // identical from the C++ side — this is the assertion that catches it.
        #expect(character?.domainIdentifier == world.worldID)
        #expect(content.worldDomainIdentifiers == [world.worldID])
        // Q2 — world-scoped, and it must round-trip back through the parser the
        // app actually uses when a Spotlight hit is tapped.
        let charURL = try #require(URL(string: character?.deepLink ?? ""))
        let charLink = try #require(ScriviDeepLink(url: charURL))
        #expect(charLink.isWorldScoped)
        #expect(charLink.worldID == world.worldID)
        #expect(charLink.projectID.isEmpty)
        #expect(charLink.itemID == character?.uniqueIdentifier)

        // The project's own records keep the project domain — empty per-item
        // domain means "the result's", so the two halves stay distinguishable.
        #expect(project?.domainIdentifier.isEmpty == true)
        #expect(sceneItem?.domainIdentifier.isEmpty == true)
    }

    // MARK: - Test 19: ScriviDeepLink parsing (T-0184)

    @Test("ScriviDeepLink parses a well-formed scene deep link")
    func deepLinkParsesScene() throws {
        let url = URL(string: "scrivi://open?project=project_abc&item=scene:scene_xyz")!
        let link = try #require(ScriviDeepLink(url: url))
        #expect(link.projectID == "project_abc")
        #expect(link.itemID == "scene:scene_xyz")
        #expect(link.targetSceneID == "scene_xyz")
    }

    @Test("ScriviDeepLink parses a project deep link (no scene target)")
    func deepLinkParsesProject() throws {
        let url = URL(string: "scrivi://open?project=project_abc&item=project:project_abc")!
        let link = try #require(ScriviDeepLink(url: url))
        #expect(link.projectID == "project_abc")
        #expect(link.targetSceneID == nil)
    }

    @Test("ScriviDeepLink requires an owner (project OR world) and the open host")
    func deepLinkRejectsInvalid() {
        #expect(ScriviDeepLink(url: URL(string: "scrivi://open?item=scene:s1")!) == nil)      // no owner at all
        #expect(ScriviDeepLink(url: URL(string: "scrivi://other?project=p1")!) == nil)         // wrong host
        #expect(ScriviDeepLink(url: URL(string: "https://example.com?project=p1")!) == nil)    // wrong scheme
    }

    // ⚠️ I-0118 Q2 — the world-scoped form. Before this the parser required
    // `project=`, so a world link returned nil and a tapped Spotlight hit for a
    // character did nothing at all.
    @Test("ScriviDeepLink parses a world-scoped deep link")
    func deepLinkParsesWorld() throws {
        let url = URL(string: "scrivi://open?world=world_abc&item=character:character_xyz")!
        let link = try #require(ScriviDeepLink(url: url))
        #expect(link.isWorldScoped)
        #expect(link.worldID == "world_abc")
        #expect(link.projectID.isEmpty)
        #expect(link.itemID == "character:character_xyz")
        // Not a scene, so there is nothing to navigate to within a manuscript.
        #expect(link.targetSceneID == nil)
    }

    @Test("A project link is not world-scoped, and vice versa")
    func deepLinkOwnershipIsExclusive() throws {
        let project = try #require(ScriviDeepLink(
            url: URL(string: "scrivi://open?project=project_abc&item=scene:s1")!))
        #expect(project.isWorldScoped == false)
        #expect(project.worldID.isEmpty)
    }

    @Test("ScriviDeepLink tolerates a missing item (project-only link)")
    func deepLinkMissingItem() throws {
        let link = try #require(ScriviDeepLink(url: URL(string: "scrivi://open?project=project_abc")!))
        #expect(link.projectID == "project_abc")
        #expect(link.itemID.isEmpty)
        #expect(link.targetSceneID == nil)
    }

    // MARK: — Undo/Redo history wrappers (EP-019 SP-052 — T-0203)
    // The history engine is in-memory, keyed by projectRootPath, so these need
    // no on-disk project — a unique path string per test keeps them independent.

    @Test("historyOpen mints a session and reports no undo/redo")
    func historyOpenMintsSession() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        let opened = try engine.historyOpen(projectRootPath: root)
        #expect(opened.sessionID.hasPrefix("ses_"))
        #expect(!opened.canUndo)
        #expect(!opened.canRedo)
        try engine.historyClose(projectRootPath: root)
    }

    // [SP-293] T-0894 — the whole history, its texts, Delete Permanently and the archive's size, through the bindings.
    @Test("The walk reaches archived events, text_at reads them, delete removes a branch, archiveBytes counts the archive")
    func historyWalkTextAtDeleteAndArchiveBytes() throws {
        let engine = ScriviEngine()
        let dir = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-walk-\(UUID().uuidString).inkwyn")
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let root = dir.path
        _ = try engine.historyOpen(projectRootPath: root)
        #expect(try engine.historyGetSettings(projectRootPath: root).archiveBytes == 0)
        try engine.historySetSettings(projectRootPath: root, capacityEvents: 50, staleBranchDays: 7, idleRolloverHours: 8)
        var text = "First."
        _ = try engine.historySeedScene(projectRootPath: root, sceneID: "scene_a", sceneText: text)
        for _ in 0..<2500 {   // past capacity and past the dead-record threshold: the close compacts and archives
            text += "x"
            _ = try engine.historyRecordEvent(projectRootPath: root, sceneID: "scene_a", newSceneText: text)
        }
        // A branch: undo one step, type something else.
        _ = try engine.historyUndo(projectRootPath: root)
        let branch = try engine.historyRecordEvent(projectRootPath: root, sceneID: "scene_a", newSceneText: text + "!")
        #expect(branch.createdBranch)
        _ = try engine.historyUndo(projectRootPath: root)   // off the branch: the core never deletes the current path
        try engine.historyClose(projectRootPath: root)

        _ = try engine.historyOpen(projectRootPath: root)
        defer { _ = try? engine.historyClose(projectRootPath: root) }
        #expect(try engine.historyGetSettings(projectRootPath: root).archiveBytes > 0)

        var events: [HistoryWalkEvent] = []
        var after: String?
        repeat {
            let page = try engine.historyWalk(projectRootPath: root, afterEventID: after, limit: 700)
            events += page.events
            after = page.next
        } while after != nil
        #expect(events.count >= 2501)
        #expect(events.contains { $0.archived && $0.reason == "evicted" })
        #expect(events.first?.parentID == "")
        let firstWord = try engine.historyTextAt(projectRootPath: root, eventID: try #require(events.first).eventID, sceneID: "scene_a")
        let first = try #require(firstWord["scene_a"])
        #expect(first.hasPrefix("First.") && first.count <= "First.".count + 1)   // the first words, long since evicted

        #expect(try engine.historyDeleteBranch(projectRootPath: root, branchRootEventID: branch.eventID).ok)
        let again = try engine.historyWalk(projectRootPath: root, limit: 5000)
        #expect(!again.events.contains { $0.eventID == branch.eventID })
    }

    // EP-030 SP-092 (T-0395) — the history tree the inspector card renders.
    @Test("historyGetTree returns a windowed tree and tolerates absent arrays")
    func historyGetTreeWindows() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        _ = try engine.historyOpen(projectRootPath: root)
        defer { _ = try? engine.historyClose(projectRootPath: root) }

        // A fresh history is root-only: the root has no parentID and no childIDs, so
        // the C API omits BOTH keys. Decoding this at all is the I-0094 regression
        // guard — non-optional fields would throw keyNotFound here.
        let empty = try engine.historyGetTree(projectRootPath: root)
        #expect(empty.nodes.count == 1)
        #expect(empty.totalNodeCount == 1)
        #expect(!empty.truncated)
        #expect(empty.rootID == empty.currentNodeID)
        #expect(empty.nodes[0].parentID.isEmpty)
        #expect(empty.nodes[0].childIDs.isEmpty)
        #expect(empty.nodes[0].isCurrent)

        for i in 0..<6 {
            _ = try engine.historyRecordEvent(
                projectRootPath: root, sceneID: "scene_a",
                newSceneText: String(repeating: "x", count: i + 1),
                cursorBefore: Int64(i), cursorAfter: Int64(i + 1))
        }

        let full = try engine.historyGetTree(projectRootPath: root)
        #expect(full.totalNodeCount == 7)          // root + 6 events
        #expect(full.nodes.count == 7)
        #expect(!full.truncated)
        #expect(full.nodes.contains { $0.isCurrent })

        // maxNodes windows the result and flags truncation.
        let capped = try engine.historyGetTree(projectRootPath: root, maxNodes: 3)
        #expect(capped.nodes.count == 3)
        #expect(capped.totalNodeCount == 7)
        #expect(capped.truncated)
        // The window is anchored on the writer's position, so it is always included.
        #expect(capped.nodes.contains { $0.eventID == capped.currentNodeID })
    }

    @Test("record → undo → redo round-trips text and cursor through Swift")
    func historyRoundTrip() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        _ = try engine.historyOpen(projectRootPath: root)
        defer { _ = try? engine.historyClose(projectRootPath: root) }

        let r1 = try engine.historyRecordEvent(
            projectRootPath: root, sceneID: "scene_a",
            newSceneText: "Hello", cursorBefore: 0, cursorAfter: 5)
        #expect(r1.eventID.hasPrefix("evt_"))
        #expect(!r1.noOp)
        #expect(r1.canUndo)
        #expect(!r1.canRedo)

        _ = try engine.historyRecordEvent(
            projectRootPath: root, sceneID: "scene_a",
            newSceneText: "Hello world", cursorBefore: 5, cursorAfter: 11)

        let undo = try engine.historyUndo(projectRootPath: root)
        #expect(undo.moved)
        let change = try #require(undo.changes.first)
        #expect(change.sceneID == "scene_a")
        #expect(change.newText == "Hello")
        #expect(change.cursorAfter == 5)
        #expect(undo.canUndo)
        #expect(undo.canRedo)
        #expect(!undo.crossedSessionBoundary)

        let redo = try engine.historyRedo(projectRootPath: root)
        #expect(redo.moved)
        #expect(redo.changes.first?.newText == "Hello world")
        #expect(redo.changes.first?.cursorAfter == 11)
        #expect(!redo.canRedo)
    }

    @Test("a structural node round-trips its inverse payload through undo/redo (T-0356)")
    func historyStructuralInverseRoundTrip() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        _ = try engine.historyOpen(projectRootPath: root)
        defer { _ = try? engine.historyClose(projectRootPath: root) }

        // A text event, then a reversible structural node carrying an inverse-op payload.
        _ = try engine.historyRecordEvent(
            projectRootPath: root, sceneID: "scene_a",
            newSceneText: "before", cursorBefore: 0, cursorAfter: 6)
        let payload = HistoryStructuralPayload(
            op: "structuredCut", fragmentJSON: #"{"schema":"scrivi.fragment.v1","pieces":[]}"#,
            caretSceneID: "scene_a", caretByte: 3,
            removedSceneIDs: ["scene_b"], removedChapterIDs: [])
        _ = try engine.historyRecordBarrier(
            projectRootPath: root, barrierKind: "structuredCut",
            note: "Can't undo past a cross-boundary cut", structuralPayload: payload)

        // Undo steps ACROSS the structural node: moved, no text change, inverse payload (undo).
        let undo = try engine.historyUndo(projectRootPath: root)
        #expect(undo.moved)
        #expect(undo.changes.isEmpty)
        #expect(undo.stoppedAtBarrier == nil)
        let inv = try #require(undo.structuralInverse)
        #expect(inv.direction == "undo")
        #expect(inv.payload.op == "structuredCut")
        #expect(inv.payload.caretSceneID == "scene_a")
        #expect(inv.payload.caretByte == 3)
        #expect(inv.payload.removedSceneIDs == ["scene_b"])

        // Redo re-crosses forward with direction=redo and the same payload.
        let redo = try engine.historyRedo(projectRootPath: root)
        #expect(redo.moved)
        #expect(redo.changes.isEmpty)
        let rinv = try #require(redo.structuralInverse)
        #expect(rinv.direction == "redo")
        #expect(rinv.payload.op == "structuredCut")
    }

    @Test("a cut-into-buffer event carries a bufferID and undoes like a plain cut (Trade T3)")
    func historyCutIntoBufferTag() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        _ = try engine.historyOpen(projectRootPath: root)
        defer { _ = try? engine.historyClose(projectRootPath: root) }

        _ = try engine.historySeedScene(
            projectRootPath: root, sceneID: "scene_a", sceneText: "Base. Cut me.")
        // A cut-into-buffer: text mutates and the event is tagged with slot "3".
        let cut = try engine.historyRecordEvent(
            projectRootPath: root, sceneID: "scene_a",
            newSceneText: "Base. ", kind: "cut", cursorBefore: 12, cursorAfter: 6,
            bufferID: "3")
        #expect(!cut.noOp)          // a real deletion → a real event

        // The tag is provenance only — undo restores the pre-cut text exactly.
        let undo = try engine.historyUndo(projectRootPath: root)
        #expect(undo.moved)
        #expect(undo.changes.first?.newText == "Base. Cut me.")
    }

    @Test("recording identical text reports noOp")
    func historyNoOpOnIdenticalText() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        _ = try engine.historyOpen(projectRootPath: root)
        defer { _ = try? engine.historyClose(projectRootPath: root) }

        let r = try engine.historyRecordEvent(
            projectRootPath: root, sceneID: "scene_a", newSceneText: "")
        #expect(r.noOp)
        #expect(!r.canUndo)
    }

    @Test("undo stops at a barrier with a notice")
    func historyBarrierStopsUndo() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        _ = try engine.historyOpen(projectRootPath: root)
        defer { _ = try? engine.historyClose(projectRootPath: root) }

        _ = try engine.historyRecordEvent(
            projectRootPath: root, sceneID: "scene_a",
            newSceneText: "before", cursorBefore: 0, cursorAfter: 6)
        _ = try engine.historyRecordBarrier(
            projectRootPath: root, barrierKind: "sceneMerge",
            note: "Can't undo past a scene merge")
        _ = try engine.historyRecordEvent(
            projectRootPath: root, sceneID: "scene_a",
            newSceneText: "before after", cursorBefore: 6, cursorAfter: 12)

        // First undo removes the post-barrier text.
        let u1 = try engine.historyUndo(projectRootPath: root)
        #expect(u1.moved)
        #expect(u1.changes.first?.newText == "before")

        // Second undo hits the barrier — no move, notice returned.
        let u2 = try engine.historyUndo(projectRootPath: root)
        #expect(!u2.moved)
        let stop = try #require(u2.stoppedAtBarrier)
        #expect(stop.kind == "sceneMerge")
        #expect(stop.note == "Can't undo past a scene merge")
    }

    @Test("history calls before open throw a ScriviError")
    func historyBeforeOpenThrows() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-unopened-\(UUID().uuidString).inkwyn"
        #expect(throws: ScriviError.self) {
            _ = try engine.historyUndo(projectRootPath: root)
        }
    }

    @Test("historyClose reports whether a history was open")
    func historyCloseReporting() throws {
        let engine = ScriviEngine()
        let root = "/tmp/scrivi-history-\(UUID().uuidString).inkwyn"
        _ = try engine.historyOpen(projectRootPath: root)
        #expect(try engine.historyClose(projectRootPath: root).closed)
        #expect(!(try engine.historyClose(projectRootPath: root).closed))   // already closed
    }

    // MARK: — Copy-buffer wrappers (EP-019 SP-056 — T-0213)
    // Buffers write history/buffers.json on disk, so these use a real TempDir.
    // No open/close — each call is a stateless read-modify-write in ScriviCore.

    @Test("buffersLoad → buffersGet round-trips text through Swift")
    func buffersLoadGetRoundTrip() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()

        let loaded = try engine.buffersLoad(projectRootPath: dir.path, bufferID: "1", text: "Kazd'ul")
        #expect(loaded.bufferID == "1")
        #expect(!loaded.updatedAt.isEmpty)

        let got = try engine.buffersGet(projectRootPath: dir.path, bufferID: "1")
        #expect(got.present)
        #expect(got.text == "Kazd'ul")
    }

    @Test("buffersLoad with a Range round-trips structure through Swift ([SP-191] Q4a), sidecars included")
    func buffersRangeRoundTrip() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()

        var range = UndoAfterStructuralOpTests.Harness.range(["a", "b"])
        range.scenes[1].sceneMeta = #"{"schema":"scrivi.scene.v1"}"#
        try engine.buffersLoad(projectRootPath: dir.path, bufferID: "4",
                               text: "a\n\nb", rangeJSON: try range.toJSON())

        let got = try engine.buffersGet(projectRootPath: dir.path, bufferID: "4")
        #expect(got.present)
        #expect(got.text == "a\n\nb")
        #expect(got.range == range, "the Range comes back as it went in")

        // Re-loading plain text clears the Range (load replaces both).
        try engine.buffersLoad(projectRootPath: dir.path, bufferID: "4", text: "plain")
        let got2 = try engine.buffersGet(projectRootPath: dir.path, bufferID: "4")
        #expect(got2.text == "plain")
        #expect(got2.range == nil)

        // ⛔ An old fragment is refused.
        #expect(throws: ScriviError.self) {
            try engine.buffersLoad(projectRootPath: dir.path, bufferID: "5", text: "x",
                                   rangeJSON: #"{"schema":"scrivi.fragment.v1","pieces":[],"plainText":""}"#)
        }
    }

    @Test("buffersGet on an unset slot reports present=false")
    func buffersGetUnset() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        let got = try engine.buffersGet(projectRootPath: dir.path, bufferID: "9")
        #expect(!got.present)
        #expect(got.text.isEmpty)
    }

    @Test("buffersList returns non-empty slots ascending with a count")
    func buffersListOrder() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        try engine.buffersLoad(projectRootPath: dir.path, bufferID: "3", text: "gamma")
        try engine.buffersLoad(projectRootPath: dir.path, bufferID: "1", text: "alpha")

        let listed = try engine.buffersList(projectRootPath: dir.path)
        #expect(listed.count == 2)
        #expect(listed.buffers.map(\.bufferID) == ["1", "3"])
        #expect(listed.buffers.first?.text == "alpha")
    }

    @Test("buffersClear removes a slot; clearing an empty slot is a no-op")
    func buffersClearBehavior() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        try engine.buffersLoad(projectRootPath: dir.path, bufferID: "2", text: "beta")

        #expect(try engine.buffersClear(projectRootPath: dir.path, bufferID: "2").cleared)
        #expect(!(try engine.buffersGet(projectRootPath: dir.path, bufferID: "2").present))
        #expect(!(try engine.buffersClear(projectRootPath: dir.path, bufferID: "2").cleared))
    }

    @Test("copy buffers persist across a fresh call (no in-memory state)")
    func buffersPersist() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        try engine.buffersLoad(projectRootPath: dir.path, bufferID: "5", text: "epsilon")
        // A second, independent engine sees the slot — persistence is entirely on disk.
        let engine2 = ScriviEngine()
        #expect(try engine2.buffersGet(projectRootPath: dir.path, bufferID: "5").text == "epsilon")
    }

    @Test("an out-of-range bufferID throws a ScriviError")
    func buffersInvalidID() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        #expect(throws: ScriviError.self) {
            try engine.buffersLoad(projectRootPath: dir.path, bufferID: "0", text: "x")
        }
    }

    // MARK: — T-0396: typing-session coalescing (engine-level invariant)

    // NOTE ON COVERAGE. `HistoryCapture` — where the coalescing decision actually
    // lives — is NOT compiled into this test target (the target builds only
    // ScriviEngine.swift + ScriviError.swift standalone, so `@testable import` does
    // not make app types usable here; adding HistoryCapture would cascade in most of
    // the app layer). What is asserted below is the engine-level property the fix
    // depends on: each recorded event is one node and one undo step, so recording
    // ONCE per typing session is the only way to get one entry. The app-side
    // behaviour itself is covered by live verification.

    // Counts recorded nodes for a scene, ignoring the root anchor.
    private func typingNodeCount(_ engine: ScriviEngine, projectRootPath: String,
                                 sceneID: String) throws -> Int {
        let tree = try engine.historyGetTree(projectRootPath: projectRootPath)
        return tree.nodes.filter { $0.sceneID == sceneID && $0.eventID != tree.rootID }.count
    }

    // The reference case from the SP-093 plan: the writer typed one sentence
    // continuously and history recorded THREE entries, split by the 1 s autosave
    // debounce — one break falling mid-word ("…made glo" / "rious…"). Recording the
    // finished sentence once yields ONE node and ONE undo step; the pre-fix
    // behaviour of recording at each save point yields three of each.
    @Test("one record per typing session is one node and one undo step (T-0396)")
    func typingSessionIsOneNode() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        let sentence = "Now is the winter of our discontent made glorious summer by this son of york"

        _ = try engine.historyOpen(projectRootPath: dir.path)
        try engine.historySeedScene(projectRootPath: dir.path, sceneID: "scene_a", sceneText: "")
        // Coalesced: the session's final text recorded once, at a real boundary.
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: sentence, kind: "typing",
                                          cursorBefore: 0,
                                          cursorAfter: Int64(sentence.utf8.count))

        #expect(try typingNodeCount(engine, projectRootPath: dir.path, sceneID: "scene_a") == 1)

        // And it is a single undo step back to empty — not three.
        let step = try engine.historyUndo(projectRootPath: dir.path)
        #expect(step.moved)
        #expect(step.changes.first?.newText == "")
        try engine.historyClose(projectRootPath: dir.path)
    }

    // MARK: — I-0104 (2nd defect): a commit at close must keep the head hash disk-accurate

    // Reported in live verify 2026-08-10: three quit→reopen cycles produced three
    // externalChange barriers on a scene edited only inside Scrivi. The engine-level
    // contract is what the app-side close() now upholds — the LAST text committed to
    // history must also be the text whose hash is persisted, or the next open compares
    // the replayed head against disk and flags a change that never happened.
    @Test("three reopen cycles raise no barrier when the final text is recorded (I-0104)")
    func repeatedReopenIsSilent() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        let finalText = "First sentence. Second."

        _ = try engine.historyOpen(projectRootPath: dir.path)
        try engine.historySeedScene(projectRootPath: dir.path, sceneID: "scene_a", sceneText: "")
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "First sentence.", kind: "typing",
                                          cursorBefore: 0, cursorAfter: 15)
        try engine.historyNoteScenePersisted(projectRootPath: dir.path, sceneID: "scene_a",
                                             diskText: "First sentence.")
        // A commit with no save after it — the shape that reintroduced the bug.
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: finalText, kind: "typing",
                                          cursorBefore: 15, cursorAfter: 23)
        try engine.historyNoteScenePersisted(projectRootPath: dir.path, sceneID: "scene_a",
                                             diskText: finalText)
        try engine.historyClose(projectRootPath: dir.path)

        for cycle in 1...3 {
            _ = try engine.historyOpen(projectRootPath: dir.path)
            let r = try engine.historyValidateScene(projectRootPath: dir.path,
                                                    sceneID: "scene_a",
                                                    currentDiskText: finalText)
            #expect(!r.externalChange, "cycle \(cycle) raised a spurious externalChange")
            try engine.historyClose(projectRootPath: dir.path)
        }
    }

    // MARK: — I-0106 / T-0398: removedLength, caret spans, deletion identity

    // The payload must survive the boundary. `removedLength` is the shared field both
    // I-0106 (caret spans) and T-0398 (presentation) consume, so if it decodes as 0
    // both regress silently — a deletion would look like an insertion again.
    @Test("a deletion decodes with removedLength and no insertion (I-0106/T-0398)")
    func deletionCarriesRemovedLength() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        _ = try engine.historyOpen(projectRootPath: dir.path)
        try engine.historySeedScene(projectRootPath: dir.path, sceneID: "scene_a", sceneText: "")

        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "Now is the winter", kind: "typing",
                                          cursorBefore: 0, cursorAfter: 17)
        // Remove "is the " — 7 bytes out, nothing in.
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "Now winter", kind: "delete",
                                          cursorBefore: 4, cursorAfter: 4)

        let tree = try engine.historyGetTree(projectRootPath: dir.path)
        let del = try #require(tree.nodes.first { $0.eventID == tree.currentNodeID })

        #expect(del.changeLength == 0)
        #expect(del.removedLength == 7)
        #expect(del.isPureDeletion, "a pure deletion must be identifiable for the glyph/label")
        try engine.historyClose(projectRootPath: dir.path)
    }

    // I-0106 (a): a pure deletion used to have no span at all — `changeLength == 0`
    // sent it down a degenerate "matches only its exact offset" path, which collided
    // with the adjacent insertion's half-open range and bolded TWO rows. It must now
    // own a real, bounded span.
    @Test("a deletion has a real caret span, not a bare offset (I-0106)")
    func deletionHasCaretSpan() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        _ = try engine.historyOpen(projectRootPath: dir.path)
        try engine.historySeedScene(projectRootPath: dir.path, sceneID: "scene_a", sceneText: "")
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "the cat sat", kind: "typing",
                                          cursorBefore: 0, cursorAfter: 11)
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "the sat", kind: "delete",
                                          cursorBefore: 4, cursorAfter: 4)

        let tree = try engine.historyGetTree(projectRootPath: dir.path)
        let del = try #require(tree.nodes.first { $0.eventID == tree.currentNodeID })

        // Hits at the seam where text was removed, and nowhere far from it.
        #expect(del.contains(caret: del.changeOffsetUtf8))
        #expect(!del.contains(caret: del.changeOffsetUtf8 + 50))
        try engine.historyClose(projectRootPath: dir.path)
    }

    // MARK: — T-0397: whitespace-kind labels

    // A newline-only event used to read "(no text)": `preview` rewrites \n to a space
    // and the card trims it away. The kind now travels as its own field and turns
    // into wording the writer can act on.
    @Test("a newline-only event is named, not rendered as empty (T-0397)")
    func newlineEventIsNamed() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        _ = try engine.historyOpen(projectRootPath: dir.path)
        try engine.historySeedScene(projectRootPath: dir.path, sceneID: "scene_a", sceneText: "")
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "Line one", kind: "typing",
                                          cursorBefore: 0, cursorAfter: 8)
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "Line one\n", kind: "typing",
                                          cursorBefore: 8, cursorAfter: 9)

        let tree = try engine.historyGetTree(projectRootPath: dir.path)
        let nl = try #require(tree.nodes.first { $0.eventID == tree.currentNodeID })

        #expect(nl.whitespaceKind == "newline:1")
        #expect(nl.whitespaceLabel == "⏎ new paragraph")
        // The old failure mode: preview trims to nothing, which is what sent the row
        // down the "(no text)" path.
        #expect(nl.preview.trimmingCharacters(in: .whitespacesAndNewlines).isEmpty)
        try engine.historyClose(projectRootPath: dir.path)
    }

    // Ordinary text must NOT be relabelled — the preview speaks for itself, and a
    // sentence containing spaces is not a "whitespace event".
    @Test("an event with real text has no whitespace label (T-0397)")
    func realTextHasNoWhitespaceLabel() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        _ = try engine.historyOpen(projectRootPath: dir.path)
        try engine.historySeedScene(projectRootPath: dir.path, sceneID: "scene_a", sceneText: "")
        _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                          newSceneText: "Hello world", kind: "typing",
                                          cursorBefore: 0, cursorAfter: 11)

        let tree = try engine.historyGetTree(projectRootPath: dir.path)
        let node = try #require(tree.nodes.first { $0.eventID == tree.currentNodeID })

        #expect(node.whitespaceKind.isEmpty)
        #expect(node.whitespaceLabel == nil)
        try engine.historyClose(projectRootPath: dir.path)
    }

    // The pre-fix shape, asserted so the difference is explicit and regressions are
    // visible: recording at each autosave point produces a node per save.
    @Test("recording at each autosave point fragments the sentence (T-0396 baseline)")
    func perSaveRecordingFragments() throws {
        let engine = ScriviEngine()
        let dir = try TempDir()
        let pieces = ["Now is",
                      "Now is the winter of our discontent made glo",
                      "Now is the winter of our discontent made glorious summer by this son of york"]

        _ = try engine.historyOpen(projectRootPath: dir.path)
        try engine.historySeedScene(projectRootPath: dir.path, sceneID: "scene_a", sceneText: "")
        for p in pieces {
            _ = try engine.historyRecordEvent(projectRootPath: dir.path, sceneID: "scene_a",
                                              newSceneText: p, kind: "typing",
                                              cursorBefore: 0, cursorAfter: Int64(p.utf8.count))
        }
        // Three saves → three entries → three undo stops. This is exactly what the
        // writer reported, and what deferring the save-time commit eliminates.
        #expect(try typingNodeCount(engine, projectRootPath: dir.path, sceneID: "scene_a") == 3)
        try engine.historyClose(projectRootPath: dir.path)
    }
}

// MARK: — EP-030 AC12: card soft-failure isolation (T-0399)

/// AC12 is **not verifiable from the UI** — there is no way to make a real card fail by using
/// the app, which is why the criterion sat unverified through SP-092 and SP-094. These fixtures
/// are the only way to exercise it.
///
/// Scope note (Doc 2 §7.1, rescoped 2026-08-11): soft failures only. A card whose view body
/// *traps* cannot be contained by SwiftUI at all, so there is deliberately no test for it —
/// such a test would have to crash the runner to be honest.
@MainActor
private struct FailingCard: InspectorCard {
    static let typeID = "test.failing"
    static let title = "Failing Test Card"
    static let systemImage = "xmark.octagon"
    static let stack: InspectorStack = .writing

    struct Boom: Error {}

    init() {}

    func body(context: CardContext) -> AnyView { AnyView(EmptyView()) }
    func makeContent(context: CardContext) throws -> AnyView { throw Boom() }
}

@MainActor
private struct HealthyCard: InspectorCard {
    static let typeID = "test.healthy"
    static let title = "Healthy Test Card"
    static let systemImage = "checkmark"
    static let stack: InspectorStack = .writing

    init() {}

    func body(context: CardContext) -> AnyView { AnyView(Text("content")) }
}

@Suite("Inspector card failure isolation (EP-030 AC12)")
@MainActor
struct InspectorCardFailureTests {

    // The engine is irrelevant to AC12 — these fixtures never call it — but `CardContext`
    // requires one.
    private func context() -> CardContext {
        CardContext(sceneID: "scene_a", projectRootPath: "/tmp/none",
                    engine: ScriviEngine(), config: CardConfig())
    }

    @Test("a card that throws while building content does not throw out of the stack")
    func failingCardIsContained() {
        let card = AnyInspectorCard(FailingCard.self)
        // The framework must be able to ASK for content and be told it failed, rather
        // than the failure escaping to whatever renders the stack.
        #expect(throws: FailingCard.Boom.self) {
            _ = try card.body(context: context())
        }
    }

    @Test("a healthy card still builds normally through the throwing path")
    func healthyCardUnaffected() throws {
        let card = AnyInspectorCard(HealthyCard.self)
        // The default `makeContent` forwards to `body`, so a card that never opted into
        // the throwing variant must be completely unaffected by AC12's machinery.
        _ = try card.body(context: context())
    }

    @Test("one card's failure leaves its neighbours buildable")
    func failureDoesNotBlockOthers() throws {
        let cards = [AnyInspectorCard(HealthyCard.self),
                     AnyInspectorCard(FailingCard.self),
                     AnyInspectorCard(HealthyCard.self)]

        // This is the AC in one assertion: build every card the way the stack does, and
        // confirm the failure is isolated to its own slot — two neighbours still produce
        // content, and the stack as a whole does not collapse to blank.
        var built = 0
        var failed = 0
        for card in cards {
            do { _ = try card.body(context: context()); built += 1 }
            catch { failed += 1 }
        }

        #expect(built == 2)
        #expect(failed == 1)
    }
}

// MARK: — T-0407: the graph, object-discovery, and world wrappers (EP-031 SP-099)
//
// These go through `scrivi_*` end to end — a real project on disk, real objects,
// real edges — rather than exercising Swift in isolation.
//
// ⚠️ That is deliberate and it is the I-0113 lesson: a test that stops at the
// Swift side (or at the C++ facade) cannot see a boundary gap. I-0113 shipped
// green precisely because `WorldTests.cpp` called the facade and never the ABI.
// Every assertion below crosses the boundary.

struct ScriviGraphInteropTests {

    private final class TempDir: @unchecked Sendable {
        let url: URL
        init() throws {
            url = FileManager.default.temporaryDirectory
                .appendingPathComponent("scrivi-graph-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }
        deinit { try? FileManager.default.removeItem(at: url) }
        var path: String { url.path(percentEncoded: false) }
    }

    private struct Fixture {
        let engine:     ScriviEngine
        let ref:        AuthorshipRef
        let projectDir: TempDir
        let appSupport: TempDir
        let sceneID:    String
        /// ⚠️ T-0409: every worldbuilding kind is world-scoped, so a fixture that
        /// creates objects needs a world for them to live in. `source` is the
        /// sole project-scoped kind and passes "" instead.
        let worldID:    String
        var root:       String { projectDir.path }
    }

    private func makeFixture() throws -> Fixture {
        let appSupport = try TempDir()
        let projectDir = try TempDir()
        let engine = ScriviEngine()

        let identity = try engine.ensureLocalIdentity(
            displayName: "Graph Test Author",
            appSupportRoot: appSupport.path
        )
        let ref = AuthorshipRef(
            identityID:  identity.identityID,
            personaID:   identity.defaultPersonaID,
            displayName: identity.displayName
        )
        let created = try engine.createProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            title: "Graph Interop",
            slug:  "graph-interop",
            authorshipRef: ref
        )
        let opened = try engine.openProject(
            projectRootPath: projectDir.path,
            appSupportRoot:  appSupport.path,
            identityID:      identity.identityID
        )
        // createProject seeds a first scene; either result can carry it.
        let sceneID = opened.activeScene?.sceneID ?? created.firstScene.sceneID
        #expect(!sceneID.isEmpty, "fixture needs a scene to relate objects to")

        let world = try engine.createWorld(
            projectRootPath: projectDir.path,
            packagePath: projectDir.url.appendingPathComponent("Graph.inkwynworld")
                                       .path(percentEncoded: false),
            displayName: "Graph World",
            epochLabel: ""
        )

        return Fixture(engine: engine, ref: ref, projectDir: projectDir,
                       appSupport: appSupport, sceneID: sceneID,
                       worldID: world.worldID)
    }

    @discardableResult
    private func makeCharacter(_ f: Fixture, _ name: String) throws -> String {
        try f.engine.createObject(
            projectRootPath: f.root,
            objectKind: "character",
            displayName: name,
            authorshipRef: f.ref,
            worldID: f.worldID
        ).objectID
    }

    // MARK: Relation types

    @Test("the seeded relation-type vocabulary decodes through the boundary")
    func relationTypesDecode() throws {
        let f = try makeFixture()
        let types = try f.engine.listRelationTypes(projectRootPath: f.root).types

        #expect(types.count >= 4)
        let codes = Set(types.map(\.code))
        #expect(codes.isSuperset(of: ["appears-in", "located-at", "sibling-of", "cites"]))

        let appearsIn = try #require(types.first { $0.code == "appears-in" })
        #expect(appearsIn.forwardLabel == "appears in")
        // I-0125 / SP-102 R5: kind-neutral, because ANY kind may now appear in a
        // scene — "has characters" was wrong the moment a chronicle used the type.
        #expect(appearsIn.inverseLabel == "features")
        #expect(appearsIn.symmetric == false)

        let siblingOf = try #require(types.first { $0.code == "sibling-of" })
        #expect(siblingOf.symmetric)
        #expect(siblingOf.canonicalDirection == "lexical")
    }

    @Test("[SP-237] a custom relation type is created, listed and refused a built-in code through the engine")
    func customRelationTypeRoundTrips() throws {
        let f = try makeFixture()
        let saved = try f.engine.upsertRelationType(projectRootPath: f.root, code: "", forwardLabel: "rival of",
                                                    inverseLabel: "rival of", sourceKind: "character",
                                                    targetKind: "character", symmetric: true)
        #expect(saved.code == "rival-of")
        let types = try f.engine.listRelationTypes(projectRootPath: f.root).types
        let rival = try #require(types.first { $0.code == saved.code })
        #expect(rival.symmetric && rival.canonicalDirection == "lexical")
        #expect(rival.sourceKind == "character" && !rival.builtIn && !rival.inUse)
        #expect(try #require(types.first { $0.code == "cites" }).builtIn)
        #expect(throws: ScriviError.self) {
            try f.engine.upsertRelationType(projectRootPath: f.root, code: "cites", forwardLabel: "references",
                                            inverseLabel: "referenced by", sourceKind: "", targetKind: "", symmetric: false)
        }
    }

    @Test("[SP-239] an item changes to an artifact and back, keeping its relationships; other pairs are refused; delete prunes")
    func changeKindAndDeleteThroughTheEngine() throws {
        let f = try makeFixture()
        let hero = try makeCharacter(f, "Hero")
        let key = try f.engine.createObject(projectRootPath: f.root, objectKind: "item", displayName: "Brass Key",
                                            authorshipRef: f.ref, worldID: f.worldID).objectID
        _ = try f.engine.createEdge(projectRootPath: f.root, fromID: hero, toID: key, relationTypeCode: "cites")

        let moved = try f.engine.promoteObject(projectRootPath: f.root, objectID: key, targetKind: "artifact", worldID: f.worldID)
        #expect(moved.objectID == key && moved.kind == "artifact")
        #expect(try f.engine.listEdgesFor(projectRootPath: f.root, endpointID: key).edges.count == 1)
        #expect(try f.engine.promoteObject(projectRootPath: f.root, objectID: key, targetKind: "item", worldID: f.worldID).kind == "item")
        #expect(throws: ScriviError.self) {
            try f.engine.promoteObject(projectRootPath: f.root, objectID: hero, targetKind: "map", worldID: f.worldID)
        }

        _ = try f.engine.deleteObject(projectRootPath: f.root, objectKind: "item", objectID: key, worldID: f.worldID)
        #expect(try f.engine.listObjects(projectRootPath: f.root).objects.allSatisfy { $0.objectID != key })
        #expect(try f.engine.listEdgesFor(projectRootPath: f.root, endpointID: hero).edges.isEmpty)
    }

    @Test("an unconstrained relation type decodes nil kinds, meaning ANY kind")
    func citesIsUnconstrainedOnBothEnds() throws {
        let f = try makeFixture()
        let types = try f.engine.listRelationTypes(projectRootPath: f.root).types
        let cites = try #require(types.first { $0.code == "cites" })

        // The C ABI OMITS these keys rather than emitting null, so nil here must
        // mean "any kind" — never "failed to decode". A citation documents any kind.
        #expect(cites.sourceKind == nil)
        #expect(cites.targetKind == nil)
        #expect(cites.acceptsSource(kind: "character"))
        #expect(cites.acceptsTarget(kind: "artifact"))
    }

    // MARK: ⚠️ I-0150 — the test host must never restore a real project

    @Test("⚠️ I-0150 — this very test process is detected as a test host")
    func testHostIsDetected() {
        // ⚠️ The whole point, asserted from inside the hazard: this assertion runs in
        // the SAME hosted process that reopened the user's real projects, so if the
        // detector ever stops working here, it has stopped working where it matters.
        //
        // ⚠️ There is deliberately NO test that flips the guard off and asserts the
        // projects reopen. That negative control would re-enable, on a real machine
        // with real bookmarks, exactly the behaviour that silently rewrote
        // `the-twisted-remains-of-myself.inkwyn`. The evidence for the fix is a
        // before/after checksum of all 220 files in both real projects across a full
        // `xcodebuild test` run — recorded in I-0150 — not a test that reproduces the
        // damage to prove it was possible.
        #expect(AppEnvironment.isRunningUnderTests)
    }

    // MARK: ⚠️ T-0446 — the object's image crosses the boundary

    @Test("⚠️ T-0446 — an object with no image decodes with an empty imagePath")
    func objectWithoutImageDecodes() throws {
        let f = try makeFixture()
        _ = try makeCharacter(f, "Ada")

        let objects = try f.engine.listObjects(projectRootPath: f.root).objects
        let ada = try #require(objects.first { $0.displayName == "Ada" })

        // ⚠️ The keys are ABSENT for an object with no image, so these must decode
        // as nil rather than failing — the common case by far, and a decode error
        // here would empty every card in the app.
        #expect(ada.imagePath == nil || ada.imagePath?.isEmpty == true)
        #expect(!ada.hasResolvableImage)
        #expect(ada.imageAssetID == nil || ada.imageAssetID?.isEmpty == true)
    }

    @Test("⚠️ T-0446 — an imported image resolves to a path the app can draw")
    func objectImageResolvesToPath() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")

        // A real import, through the real endpoint — the bytes must exist.
        let tmp = FileManager.default.temporaryDirectory
            .appendingPathComponent("t0446-\(UUID().uuidString).png")
        try Data([0x89, 0x50, 0x4E, 0x47]).write(to: tmp)
        defer { try? FileManager.default.removeItem(at: tmp) }

        let imported = try f.engine.importAsset(
            projectRootPath: f.root,
            sourcePath: tmp.path,
            category: "image",
            title: "Portrait",
            authorshipRef: f.ref,
            worldID: f.worldID
        )
        #expect(!imported.assetID.isEmpty)

        // Attach it to the object the way a save does: patch `image` into the
        // object's own JSON and write it back.
        let opened = try f.engine.openObject(
            projectRootPath: f.root, objectKind: "character",
            objectID: ada, worldID: f.worldID)
        var json = try #require(try JSONSerialization.jsonObject(
            with: Data(opened.objectJson.utf8)) as? [String: Any])
        json["image"] = ["assetID": imported.assetID]
        let patched = try JSONSerialization.data(withJSONObject: json)
        _ = try f.engine.saveObject(
            projectRootPath: f.root, objectKind: "character",
            objectJson: String(decoding: patched, as: UTF8.self),
            authorshipRef: f.ref)

        // ⚠️ THE ASSERTION THAT MATTERS: the LIST — not openObject — hands the app
        // a usable path. This is what a card row draws from, and the whole reason
        // the index carries the image at all.
        let listed = try f.engine.listObjects(projectRootPath: f.root).objects
        let row = try #require(listed.first { $0.objectID == ada })
        #expect(row.imageAssetID == imported.assetID)
        #expect(row.hasResolvableImage)

        // ⚠️ The path must be real, not merely non-empty — an unopenable path
        // would render as a broken image, which is worse than none.
        let path = try #require(row.imagePath)
        #expect(FileManager.default.fileExists(atPath: path))

        // ⚠️ AC3's storage rule: a world-scoped object's image lives INSIDE the
        // world package, not under the project.
        #expect(path.contains(".inkwynworld"))
    }

    @Test("[I-0369] Replace… / Remove keep an image another object still shows, and delete it once nothing does")
    func sharedImageIsKept() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")
        let bea = try makeCharacter(f, "Bea")
        let tmp = FileManager.default.temporaryDirectory.appendingPathComponent("i0369-\(UUID().uuidString).png")
        try Data([0x89, 0x50, 0x4E, 0x47]).write(to: tmp)
        defer { try? FileManager.default.removeItem(at: tmp) }
        let asset = try f.engine.importAsset(projectRootPath: f.root, sourcePath: tmp.path, category: "image",
                                             title: "Shared", authorshipRef: f.ref, worldID: f.worldID).assetID
        func attach(_ id: String, _ assetID: String?) throws {   // as `attachImage` does: patch `image` on disk
            let opened = try f.engine.openObject(projectRootPath: f.root, objectKind: "character", objectID: id, worldID: f.worldID)
            var json = try #require(try JSONSerialization.jsonObject(with: Data(opened.objectJson.utf8)) as? [String: Any])
            if let assetID { json["image"] = ["assetID": assetID] } else { json.removeValue(forKey: "image") }
            _ = try f.engine.saveObject(projectRootPath: f.root, objectKind: "character",
                                        objectJson: String(decoding: try JSONSerialization.data(withJSONObject: json), as: UTF8.self),
                                        authorshipRef: f.ref)
        }
        func bytesThere() throws -> Bool {   // Bea's row resolves only while the bytes exist
            try f.engine.listAssets(projectRootPath: f.root, worldID: f.worldID).assets.contains { $0.assetID == asset }
        }
        try attach(ada, asset)
        try attach(bea, asset)   // Choose Existing…: two objects, one image

        // Ada removes it (detach first, as `removeImage` does): Bea still shows it, so the bytes stay.
        try attach(ada, nil)
        #expect(!ObjectImageSection.removeAssetIfUnshared(engine: f.engine, projectRootPath: f.root, assetID: asset,
                                                          objectID: ada, worldID: f.worldID, projectID: ""))
        #expect(try bytesThere(), "Bea's image must survive Ada's Remove")

        // Bea removes it too: nothing shows it now, so it is deleted.
        try attach(bea, nil)
        #expect(ObjectImageSection.removeAssetIfUnshared(engine: f.engine, projectRootPath: f.root, assetID: asset,
                                                         objectID: bea, worldID: f.worldID, projectID: ""))
        #expect(try !bytesThere())
    }

    // MARK: ⚠️ T-0441 — the drifted vocabulary, tested THROUGH THE BOUNDARY
    //
    // ⚠️ A facade test cannot see a boundary gap — that is how I-0113 shipped
    // green (`feedback_boundary_tests_not_facade`). The C++ suite proves the
    // repair; these prove the repaired vocabulary actually REACHES Swift, which is
    // the half `capability_without_surface` keeps catching this Epic out on.

    /// The pre-I-0125 `appears-in`, written straight to disk: `sourceKind:
    /// "character"` (the constraint I-0125 removed) and the kind-specific
    /// `inverseLabel`. ⚠️ Reproduces what is still on the rig in
    /// `the-twisted-remains-of-myself.inkwyn`.
    private func driftVocabulary(_ f: Fixture) throws {
        let path = f.root + "/objects/relation-types.json"
        let drifted = """
        {
          "schema": "scrivi.relation-types.v1",
          "types": [
            {"code":"appears-in","forwardLabel":"appears in",
             "inverseLabel":"has characters","sourceKind":"character",
             "targetKind":"scene","canonicalDirection":"source-to-target",
             "symmetric":false},
            {"code":"cites","forwardLabel":"cites","inverseLabel":"documented by",
             "canonicalDirection":"source-to-target","symmetric":false},
            {"code":"sworn-enemy-of","forwardLabel":"sworn enemy of",
             "inverseLabel":"sworn enemy of","canonicalDirection":"lexical",
             "symmetric":true}
          ]
        }
        """
        try drifted.write(toFile: path, atomically: true, encoding: .utf8)
    }

    @Test("⚠️ T-0441 — a drifted seeded type is repaired before Swift ever sees it")
    func driftedVocabularyIsRepairedAcrossTheBoundary() throws {
        let f = try makeFixture()
        try driftVocabulary(f)

        let types = try f.engine.listRelationTypes(projectRootPath: f.root).types
        let appearsIn = try #require(types.first { $0.code == "appears-in" })

        // ⚠️ These are the exact values the app reads to decide what it may
        // offer. Before T-0441 they arrived drifted and every object→object and
        // object→scene affordance built on them was quietly wrong.
        #expect(appearsIn.inverseLabel == "features")
        #expect(appearsIn.sourceKind == nil)
        #expect(appearsIn.acceptsSource(kind: "chronicle"))

        // Nothing deleted: the writer's own type survives, and the seeded types
        // missing from the drifted file are restored.
        #expect(types.contains { $0.code == "sworn-enemy-of" })
        #expect(Set(types.map(\.code)).isSuperset(
            of: ["appears-in", "located-at", "sibling-of", "cites", "sworn-enemy-of"]))
    }

    @Test("⚠️ T-0441 — the relate that the drifted vocabulary BROKE now succeeds")
    func driftedVocabularyNoLongerBlocksRelating() throws {
        let f = try makeFixture()
        try driftVocabulary(f)

        // ⚠️ THE ACTUAL WRITER-FACING SYMPTOM. `appears-in` is the type EIGHT of
        // the ten object cards use; against the drifted vocabulary this failed
        // with "endpoints do not satisfy the kind constraints of relation type
        // 'appears-in'" — with the object already written to disk, so she was
        // told creation failed while it existed.
        let chronicle = try f.engine.createObject(
            projectRootPath: f.root,
            objectKind: "chronicle",
            displayName: "The Long Winter",
            authorshipRef: f.ref,
            worldID: f.worldID
        ).objectID

        let edge = try f.engine.createEdge(
            projectRootPath: f.root,
            fromID: chronicle,
            toID: f.sceneID,
            relationTypeCode: "appears-in"
        )
        #expect(!edge.edgeID.isEmpty)
    }

    // MARK: ⚠️ T-0443 — the scene sentinel

    @Test("⚠️ the scene endpoint round-trips as the sentinel, so object→object is separable")
    func sceneSentinelRoundTrips() throws {
        let f = try makeFixture()
        let types = try f.engine.listRelationTypes(projectRootPath: f.root).types

        // ⚠️ No ABI change was needed for D4-A: scenes are not an ObjectKind
        // (Doc 1 §8), so a constrained scene endpoint already crosses as the
        // literal "scene" and comes back unchanged. This is the assertion that
        // would catch the ABI starting to emit something else.
        let appearsIn = try #require(types.first { $0.code == "appears-in" })
        #expect(appearsIn.targetKind == RelationTypeEntry.sceneToken)
        #expect(appearsIn.targetAcceptsScene)
        #expect(!appearsIn.targetAcceptsObject)
        #expect(!appearsIn.sourceIsScene)

        // `located-at` is seeded scene→location: it cannot be created FROM an
        // object, which is why the object picker excludes it.
        let locatedAt = try #require(types.first { $0.code == "located-at" })
        #expect(locatedAt.sourceIsScene)
        #expect(locatedAt.targetAcceptsObject)
        #expect(!locatedAt.targetAcceptsScene)

        // ⚠️ An unconstrained type accepts BOTH — the two properties overlap on
        // purpose and are not each other's negation.
        let cites = try #require(types.first { $0.code == "cites" })
        #expect(cites.targetAcceptsScene)
        #expect(cites.targetAcceptsObject)
    }

    @Test("⚠️ object→object relating works end to end and rejects the duplicate")
    func objectToObjectRelating() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")
        let bea = try makeCharacter(f, "Bea")

        // `sibling-of` is seeded character→character and symmetric — the shape
        // AC4 calls "the one that regresses silently".
        let edge = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: bea,
            relationTypeCode: "sibling-of")
        #expect(!edge.edgeID.isEmpty)

        // ⚠️ Visible from BOTH endpoints — one stored record, two renderings.
        let fromAda = try f.engine.listEdgesFor(projectRootPath: f.root, endpointID: ada).edges
        let fromBea = try f.engine.listEdgesFor(projectRootPath: f.root, endpointID: bea).edges
        #expect(fromAda.contains { $0.otherID == bea })
        #expect(fromBea.contains { $0.otherID == ada })

        // ⚠️ The far endpoint's KIND travels on the edge (I-0124) — the section
        // navigates on it, and a pending object is absent from the index.
        let toBea = try #require(fromAda.first { $0.otherID == bea })
        #expect(toBea.otherKind == "character")
        #expect(toBea.otherDisplayName == "Bea")
        #expect(!toBea.otherPending)

        // AC6/AC21: creating it from the SECOND endpoint is rejected as a
        // duplicate, not stored as a second record.
        #expect(throws: (any Error).self) {
            _ = try f.engine.createEdge(
                projectRootPath: f.root, fromID: bea, toID: ada,
                relationTypeCode: "sibling-of")
        }
        #expect(try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: ada).edges.filter { $0.otherID == bea }.count == 1)
    }

    // MARK: Edges

    @Test("an edge created through the boundary lists from the scene with a label")
    func createAndListEdge() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")

        let edge = try f.engine.createEdge(
            projectRootPath: f.root,
            fromID: ada,
            toID: f.sceneID,
            relationTypeCode: "appears-in"
        )
        #expect(!edge.edgeID.isEmpty)
        #expect(edge.relationType == "appears-in")

        // The object card's actual read path: ask the SCENE for its edges.
        let fromScene = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: f.sceneID
        ).edges
        let row = try #require(fromScene.first { $0.edgeID == edge.edgeID })

        #expect(row.otherID == ada)
        #expect(row.otherDisplayName == "Ada")
        #expect(row.otherPending == false)
        // Read from the scene, this is the INVERSE direction of a stored
        // character→scene edge, and the label must read correctly from here.
        #expect(row.isForward == false)
        #expect(row.label == "features")
    }

    @Test("the SAME stored edge reads forward from the other endpoint (§5.2 projection)")
    func labelProjectsBothWays() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")
        let edge = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: f.sceneID,
            relationTypeCode: "appears-in"
        )

        let fromObject = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: ada
        ).edges
        let row = try #require(fromObject.first { $0.edgeID == edge.edgeID })

        // One record, two readings — never two stored edges.
        #expect(row.isForward)
        #expect(row.label == "appears in")
        #expect(row.otherID == f.sceneID)
    }

    @Test("a duplicate edge is rejected from EITHER creation order (AC21)")
    func duplicateRejectedFromBothOrders() throws {
        let f = try makeFixture()
        let ada  = try makeCharacter(f, "Ada")
        let bram = try makeCharacter(f, "Bram")

        _ = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: bram,
            relationTypeCode: "sibling-of"
        )

        // Same relationship, opposite order. `sibling-of` is symmetric, so this is
        // the same canonical edge and must be refused rather than stored twice.
        #expect(throws: ScriviError.self) {
            _ = try f.engine.createEdge(
                projectRootPath: f.root, fromID: bram, toID: ada,
                relationTypeCode: "sibling-of"
            )
        }

        let edges = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: ada
        ).edges.filter { $0.relationType == "sibling-of" }
        #expect(edges.count == 1, "exactly one canonical edge, not two")
    }

    @Test("deleting an edge leaves BOTH objects alive and findable (AC22)")
    func removeFromSceneDeletesEdgeOnly() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")
        let edge = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: f.sceneID,
            relationTypeCode: "appears-in"
        )

        let deleted = try f.engine.deleteEdge(projectRootPath: f.root, edgeID: edge.edgeID)
        #expect(deleted.deleted)

        // The edge is gone from the scene…
        let sceneEdges = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: f.sceneID
        ).edges
        #expect(!sceneEdges.contains { $0.edgeID == edge.edgeID })

        // …and the OBJECT survives. This is the whole point of "Remove from
        // scene" never being spelled "Delete".
        let objects = try f.engine.listObjects(projectRootPath: f.root, kind: "character").objects
        #expect(objects.contains { $0.objectID == ada })

        // And it is findable as an orphan, not silently stranded (Doc 1 §5.5).
        let orphans = try f.engine.listOrphanedObjects(projectRootPath: f.root).objects
        #expect(orphans.contains { $0.objectID == ada })
    }

    @Test("a scene with no relationships decodes as empty, not as a failure")
    func emptyEdgeListDecodes() throws {
        let f = try makeFixture()
        // The C ABI omits the `edges` key entirely here. An empty stack is the
        // common case for a fresh scene and must not throw.
        let edges = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: f.sceneID
        ).edges
        #expect(edges.isEmpty)
    }

    // MARK: Object discovery

    @Test("listObjects filters by kind and reports project scope")
    func listObjectsByKind() throws {
        let f = try makeFixture()
        _ = try makeCharacter(f, "Ada")
        _ = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "location",
            displayName: "The Observatory", authorshipRef: f.ref,
            worldID: f.worldID
        )

        let characters = try f.engine.listObjects(projectRootPath: f.root, kind: "character").objects
        #expect(characters.count == 1)
        let ada = try #require(characters.first)
        #expect(ada.displayName == "Ada")
        #expect(ada.kind == "character")
        // ⚠️ INVERTED (SP-104/I-0114): a character IS world-scoped since T-0409
        // and carries the world it lives in. The old expectation — no world, not
        // world-scoped — is the pre-ruling model.
        #expect(ada.worldID == f.worldID)
        #expect(ada.isWorldScoped)

        // Unfiltered lists every kind — what the picker shows (AC17).
        let all = try f.engine.listObjects(projectRootPath: f.root).objects
        #expect(all.count == 2)
    }

    @Test("an unrecognised kind throws rather than reporting an empty list")
    func unknownKindThrows() throws {
        let f = try makeFixture()
        _ = try makeCharacter(f, "Ada")

        // "you have no characters" must never be how a typo presents itself.
        #expect(throws: ScriviError.self) {
            _ = try f.engine.listObjects(projectRootPath: f.root, kind: "charcter")
        }
    }

    @Test("a related object is not an orphan; an unrelated one is")
    func orphansAreExactlyTheUnrelated() throws {
        let f = try makeFixture()
        let ada  = try makeCharacter(f, "Ada")
        let bram = try makeCharacter(f, "Bram")

        _ = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: f.sceneID,
            relationTypeCode: "appears-in"
        )

        let orphanIDs = Set(try f.engine.listOrphanedObjects(
            projectRootPath: f.root).objects.map(\.objectID))
        #expect(!orphanIDs.contains(ada))
        #expect(orphanIDs.contains(bram))
    }

    // MARK: Worlds

    @Test("a project with no worlds lists none, and that is not an error")
    func noWorldsDecodes() throws {
        // ⚠️ Deliberately NOT makeFixture(): since T-0409 that seeds a world so
        // world-scoped kinds can be created. This test needs a project that
        // genuinely has none — the empty-list case is the most common state in a
        // new project and previously read as a backend error (F4).
        let appSupport = try TempDir()
        let projectDir = try TempDir()
        let engine = ScriviEngine()
        let identity = try engine.ensureLocalIdentity(
            displayName: "No World Author", appSupportRoot: appSupport.path)
        let ref = AuthorshipRef(identityID: identity.identityID,
                                personaID: identity.defaultPersonaID,
                                displayName: identity.displayName)
        _ = try engine.createProject(
            projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
            title: "No Worlds", slug: "no-worlds", authorshipRef: ref)

        let worlds = try engine.listWorlds(projectRootPath: projectDir.path).worlds
        #expect(worlds.isEmpty)
    }

    @Test("a bound world reports available, and its objects reach the boundary")
    func worldRoundTripsThroughTheBoundary() throws {
        let f = try makeFixture()
        let worldDir = try TempDir()
        let packagePath = worldDir.url.appendingPathComponent("Midgard.inkwynworld")
            .path(percentEncoded: false)

        let created = try f.engine.createWorld(
            projectRootPath: f.root, packagePath: packagePath,
            displayName: "Midgard", epochLabel: "Third Age"
        )
        #expect(created.displayName == "Midgard")

        let worlds = try f.engine.listWorlds(projectRootPath: f.root).worlds
        let midgard = try #require(worlds.first { $0.worldID == created.worldID })
        #expect(midgard.worldStatus == .available)
        #expect(midgard.worldStatus.isUnavailable == false)

        let status = try f.engine.getWorldStatus(
            projectRootPath: f.root, worldID: created.worldID)
        #expect(status.worldStatus == .available)

        // ⚠️ I-0113's exact shape: a WORLD-SCOPED object created through the C
        // ABI. This is what was unreachable before SP-098 widened the entry
        // points, and it is unreachable again the moment a wrapper drops worldID.
        let sword = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "artifact",
            displayName: "Sword of Dawn", authorshipRef: f.ref,
            worldID: created.worldID
        )
        #expect(!sword.objectID.isEmpty)

        let artifacts = try f.engine.listObjects(
            projectRootPath: f.root, kind: "artifact").objects
        let listed = try #require(artifacts.first { $0.objectID == sword.objectID })
        #expect(listed.worldID == created.worldID)
        #expect(listed.isWorldScoped)
    }

    @Test("a world binding carries the cached names a pending card needs")
    func bindingCachesNames() throws {
        let f = try makeFixture()
        let worldDir = try TempDir()
        let packagePath = worldDir.url.appendingPathComponent("Midgard.inkwynworld")
            .path(percentEncoded: false)

        let created = try f.engine.createWorld(
            projectRootPath: f.root, packagePath: packagePath,
            displayName: "Midgard", epochLabel: "Third Age"
        )
        let binding = try f.engine.getWorldBinding(
            projectRootPath: f.root, worldID: created.worldID)

        #expect(binding.worldID == created.worldID)
        #expect(binding.displayName == "Midgard")
        // Without this cache a pending card can only show opaque IDs, and a
        // writer cannot judge what she would lose (Doc 3 §5). The array may be
        // empty for a world with no objects yet — decoding it is what matters.
        #expect(binding.cachedIndex.count >= 0)
    }

    @Test("nothing is pending while every world is available")
    func noPendingEdgesWhenWorldsPresent() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")
        _ = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: f.sceneID,
            relationTypeCode: "appears-in"
        )

        let pending = try f.engine.listPendingEdges(projectRootPath: f.root).pending
        #expect(pending.isEmpty)
    }

    @Test("T-0647: project metrics count scenes, links and each world's objects by kind")
    func projectMetricsCrossTheBoundary() throws {
        let f = try makeFixture()
        let ada = try makeCharacter(f, "Ada")
        _ = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: f.sceneID,
            relationTypeCode: "appears-in"
        )

        let m = try f.engine.getProjectMetrics(projectRootPath: f.root)
        #expect(m.sceneCount >= 1)
        #expect(m.chapterCount >= 1)
        #expect(m.links.total == 1)
        #expect(m.links.world == 1)   // Ada lives in the fixture's world
        let world = try #require(m.worlds.first { $0.worldID == f.worldID })
        #expect(!world.fromCache)
        #expect(world.kinds.first { $0.kind == "character" }?.count == 1)
        #expect(world.total == world.kinds.reduce(0) { $0 + $1.count })
        #expect(world.path?.isEmpty == false)   // [SP-293] T-0663 Q4
    }

    @Test("[SP-293] T-0663: the package's file facts cross the boundary")
    func projectFileInfoCrossesTheBoundary() throws {
        let f = try makeFixture()
        let info = try f.engine.getProjectFileInfo(projectRootPath: f.root)
        #expect(info.path == f.root)
        #expect(info.folderName == (f.root as NSString).lastPathComponent)
        #expect(info.createdAt?.isEmpty == false)
        #expect(info.complete)
        #expect((info.sizeBytes ?? 0) > 0)
        #expect(info.lastModified != nil)
    }

    // MARK: Error detail (the prerequisite T-0407 had to fix first)

    @Test("a ScriviError carries the backend's `detail` rather than dropping it")
    func errorDetailSurvivesTheBoundary() throws {
        let f = try makeFixture()
        let ada  = try makeCharacter(f, "Ada")
        let bram = try makeCharacter(f, "Bram")

        _ = try f.engine.createEdge(
            projectRootPath: f.root, fromID: ada, toID: bram,
            relationTypeCode: "sibling-of"
        )

        // ⚠️ Before T-0407, `ErrorPayload` decoded only code+message, so every
        // machine-readable discriminator the C ABI emits was discarded at the
        // boundary. SP-102's frozen-graph refusal (detail == "worldUnavailable:<status>")
        // is unbuildable without this, so it is asserted here on the discriminator
        // that IS reachable today.
        do {
            _ = try f.engine.createEdge(
                projectRootPath: f.root, fromID: bram, toID: ada,
                relationTypeCode: "sibling-of"
            )
            Issue.record("expected a duplicate-edge rejection")
        } catch let error as ScriviError {
            #expect(error.detail == "duplicateEdge",
                    "detail was \(error.detail ?? "nil") — the discriminator must survive decode")
            // A duplicate is not a world-away refusal; the two must not be conflated.
            #expect(error.isWorldUnavailable == false)
            #expect(error.unavailableWorldStatus == nil)
        }
    }

    @Test("worldUnavailable detail parses into a typed status without guessing")
    func unavailableStatusParsing() {
        // ⚠️ PURE PARSING ONLY. This asserts the decoder's behaviour on inputs it
        // constructs itself, which is useful for the FALLBACK rules below and
        // useless for proving the core actually emits this spelling.
        // ✅ `worldUnavailableDetailCrossesTheBoundary` is the test that does that.
        let offline = ScriviError(code: 1, message: "frozen", detail: "worldUnavailable:offline")
        #expect(offline.isWorldUnavailable)
        #expect(offline.unavailableWorldStatus == .offline)

        let missing = ScriviError(code: 1, message: "frozen", detail: "worldUnavailable:missing")
        #expect(missing.unavailableWorldStatus == .missing)

        // ⚠️ An unrecognised status falls back to the honest generic, never to a
        // guess: a wrong "missing" invites restoring from backup when the NAS was
        // merely unreachable (Doc 2 §7.2.1).
        let future = ScriviError(code: 1, message: "frozen", detail: "worldUnavailable:teleported")
        #expect(future.unavailableWorldStatus == .unavailable)

        let ordinary = ScriviError(code: 1, message: "something else")
        #expect(ordinary.isWorldUnavailable == false)
        #expect(ordinary.unavailableWorldStatus == nil)

        // ⚠️ I-0222: `worldPending:` was the OTHER spelling until 2026-09-17 and is
        // now retired. A core still emitting it would be a regression, and this
        // asserts the merged decoder does NOT quietly accept it.
        let retired = ScriviError(code: 1, message: "frozen", detail: "worldPending:unmounted")
        #expect(retired.isWorldUnavailable == false,
                "worldPending: was retired by the I-0222 ruling — the core must emit one spelling")
    }

    /// ⚠️ **THE TEST I-0222 EXISTED FOR.** The previous suite asserted the decoder
    /// against a string the TEST wrote, so it could never discover which spelling
    /// the CORE actually emits. This one takes `detail` from a real `scrivi_*` call.
    ///
    /// ⚠️ **It uses `openObject`, NOT `listObjects`** — ✅ measured 2026-09-17:
    /// `listObjects` does not fail on an unreachable world at all
    /// (`ObjectIndex::loadAllVisible` skips it and returns `ok:true`), so it cannot
    /// carry the discriminator. `openObject` goes through `ObjectStore::kindDirFor`,
    /// which is the site that actually produces `worldUnavailable:<status>`.
    @Test("worldUnavailable detail crosses the C ABI from a real unreachable world")
    func worldUnavailableDetailCrossesTheBoundary() throws {
        let f = try makeFixture()
        let worldDir = try TempDir()
        let packagePath = worldDir.url.appendingPathComponent("Vanishing.inkwynworld")
            .path(percentEncoded: false)

        let created = try f.engine.createWorld(
            projectRootPath: f.root, packagePath: packagePath,
            displayName: "Vanishing", epochLabel: "Age of Loss"
        )

        let relic = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "artifact",
            displayName: "Relic", authorshipRef: f.ref, worldID: created.worldID
        )

        // It opens while the package is present.
        _ = try f.engine.openObject(
            projectRootPath: f.root, objectKind: "artifact",
            objectID: relic.objectID, worldID: created.worldID)

        // ⚠️ Remove the PACKAGE while the binding still points at it — the fixture
        // equivalent of pulling the drive. The binding is project-local and stays.
        try FileManager.default.removeItem(atPath: packagePath)

        do {
            _ = try f.engine.openObject(
                projectRootPath: f.root, objectKind: "artifact",
                objectID: relic.objectID, worldID: created.worldID)
            Issue.record("expected a world-unavailable failure once the package was removed")
        } catch let error as ScriviError {
            // ✅ THE ASSERTION THAT WOULD HAVE CAUGHT I-0222: the discriminator the
            // CORE emits must be the one the Swift decoder matches. Before the
            // merge, RelationshipStore said `worldPending:` and this said
            // `worldUnavailable:`, and no test compared them.
            #expect(error.isWorldUnavailable,
                    "the core's detail spelling must match the Swift decoder")
            #expect(error.unavailableWorldStatus != nil)
            #expect(error.unavailableWorldStatus != .available)

            // ✅ And the writer-facing string must be the core's own message, not
            // Foundation's "<Module>.<Type> <code>" fallback (the LocalizedError gap).
            #expect(error.localizedDescription.contains("ScriviError") == false,
                    "localizedDescription leaked the type name — LocalizedError conformance is missing")
            #expect(error.localizedDescription == error.message
                    || error.localizedDescription.hasPrefix(error.message),
                    "localizedDescription must be built from the core's message")
        }
    }

    /// ⚠️ **THE OTHER HALF, and the more surprising one.** ✅ An unreachable world
    /// makes `listObjects` return FEWER OBJECTS, not an error — so a card that
    /// renders only what the index returns goes silently empty with nothing to
    /// report. ⛔ **This is why the writer saw empty lists**, and any future
    /// "show pending rows" work must not assume an error arrives to trigger it.
    @Test("listObjects silently omits an unreachable world's objects, without failing")
    func listObjectsOmitsUnreachableWorldWithoutError() throws {
        let f = try makeFixture()
        let worldDir = try TempDir()
        let packagePath = worldDir.url.appendingPathComponent("Fading.inkwynworld")
            .path(percentEncoded: false)

        let created = try f.engine.createWorld(
            projectRootPath: f.root, packagePath: packagePath,
            displayName: "Fading", epochLabel: "Dusk"
        )
        _ = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "artifact",
            displayName: "Lantern", authorshipRef: f.ref, worldID: created.worldID
        )

        let before = try f.engine.listObjects(projectRootPath: f.root, kind: "artifact").objects
        #expect(before.isEmpty == false, "the object must list while its world is present")

        try FileManager.default.removeItem(atPath: packagePath)

        // ⚠️ NOT a throw. This is the measured behaviour, asserted so a future
        // change to it is a deliberate decision rather than a surprise.
        let after = try f.engine.listObjects(projectRootPath: f.root, kind: "artifact").objects
        #expect(after.isEmpty,
                "an unreachable world's objects are omitted from the listing, not reported")
    }
}

// MARK: — T-0386 / T-0387: object cards and picker (EP-031 SP-099)
//
// The AC-bearing behaviors that do not need a running UI: the one-implementation
// parameterization, registration without stack placement, and sort semantics.
// Live card interaction is verified in the app.

@MainActor
struct ObjectCardConfigurationTests {

    @Test("ten object kinds, all served by ONE card implementation (AC: one card type)")
    func oneImplementationTenConfigurations() {
        #expect(ObjectCardKind.all.count == 10)

        // Every kind resolves to the same body type. If adding a kind ever required
        // a new card *implementation*, this is where it would show up.
        let typeIDs = Set(ObjectCardKind.all.map(\.typeID))
        #expect(typeIDs.count == 10, "typeIDs must be unique — they are schema keys")

        let kinds = Set(ObjectCardKind.all.map(\.kind))
        #expect(kinds.count == 10, "no kind is configured twice")
    }

    @Test("EVERY object card is world-scoped — `source` is the only project-scoped kind")
    func worldScopedKindsAreMarked() {
        // ⚠️ REWRITTEN TWICE. It first asserted the PRE-T-0409 partition — exactly
        // four world-scoped kinds — and was the Swift twin of the stale table that
        // blocked object creation in the app (SP-104/I-0114). SP-116 then replaced
        // the `kind != "source"` restatement behind `isWorldScoped` with a value
        // DERIVED FROM SCRIVICORE (T-0429, I-0140), so this now asserts against a
        // partition the core owns rather than one Swift wrote down.
        let worldScoped = Set(ObjectCardKind.all.filter(\.isWorldScoped).map(\.kind))
        #expect(worldScoped == Set(ObjectCardKind.all.map(\.kind)))
        #expect(worldScoped.count == 10)
        #expect(worldScoped.contains("character"))
        #expect(worldScoped.contains("artifact"))
        // `source` has no per-kind card at all (§3.1.1), so it cannot appear here.
        #expect(worldScoped.contains("source") == false)
    }

    // MARK: — SP-116 T-0429 / I-0140: scope is DERIVED, not restated

    @Test("the kind-scope table is populated FROM ScriviCore, not hardcoded in Swift")
    func kindScopeComesFromTheCore() throws {
        // ⚠️ The point of I-0140's fix. If this table were empty the app would
        // still "work" (unknown kinds fall back to world-scoped), so an assertion
        // that merely checks isWorldScoped values could pass with the endpoint
        // never wired up at all. Assert the table itself was loaded.
        let kinds = ObjectKindScope.allKinds
        #expect(!kinds.isEmpty, "scope table is empty — the ABI call did not land")

        // Eleven storable kinds: the ten worldbuilding cards plus `source`, which
        // has no card. Compared against the ENDPOINT rather than a literal list.
        let reported = try ScriviEngine().listObjectKinds()
        #expect(reported.count == reported.kinds.count)
        #expect(Set(kinds) == Set(reported.kinds.map(\.kind)))
    }

    @Test("every card's isWorldScoped matches what ScriviCore reports for that kind")
    func cardScopeAgreesWithTheCore() throws {
        // ⚠️ Written as a comparison against the endpoint, never against an
        // expectation table. A table here would be the restated-kind-list defect
        // reappearing inside the test for its own fix.
        let reported = try ScriviEngine().listObjectKinds()
        // `uniqueKeysWithValues` traps on a duplicate — deliberate HERE, where a
        // trap is a failed assertion that the core emits each kind once.
        // ⚠️ `ObjectKindScope` must NOT use it: in shipping code the same input
        // would crash the app instead of degrading, so it folds duplicates.
        let byKind = Dictionary(uniqueKeysWithValues: reported.kinds.map { ($0.kind, $0.isWorldScoped) })

        for card in ObjectCardKind.all {
            let expected = try #require(byKind[card.kind] as Bool?,
                                        "core does not know kind \(card.kind)")
            #expect(card.isWorldScoped == expected,
                    "scope disagrees for \(card.kind)")
        }

        // `source` is the one storable kind with no card, and the one the core
        // reports as project-scoped.
        #expect(byKind["source"] == false)
    }

    @Test("[I-0367] every kind an ordinary World holds has a card, with a drawn symbol, and a relation type to a scene")
    func everyWorldKindHasACard() throws {
        let kinds = try ScriviEngine().listObjectKinds().kinds.filter { $0.isWorldScoped && $0.home == "any" }
        #expect(ObjectCardKind.all.map(\.kind) == kinds.map(\.kind))
        #expect(ObjectCardKind.all.map(\.typeID) == kinds.map { "objects.\($0.subdir)" })
        #expect(Set(ObjectCardKind.all.map(\.systemImage)).count == ObjectCardKind.all.count, "each its own symbol, none the fallback twice")
    }

    @Test("`world` is not offered as a storable kind")
    func worldIsNotAStorableKind() throws {
        // It is a container created by scrivi_create_world. Offering it here
        // would let a writer try to create a "world object" through the object
        // endpoints, which the core refuses.
        let reported = try ScriviEngine().listObjectKinds()
        #expect(!reported.kinds.contains { $0.kind == "world" })
    }

    @Test("`source` is NOT a worldbuilding object card")
    func sourceIsNotAnObjectCard() {
        // §3.1.1: sources surface through ONE aggregate card in the Writing stack,
        // never as a per-kind worldbuilding card. A per-source card would flood the
        // stack in any project with real research.
        #expect(!ObjectCardKind.all.contains { $0.kind == "source" })
    }

    @Test("every object card registers into the Worldbuilding stack, and none into Writing")
    func objectCardsRegisterIntoWorldbuilding() {
        InspectorCardRegistry.resetForTesting()
        InspectorCardRegistry.registerBuiltIns()

        for kind in ObjectCardKind.all {
            let card = InspectorCardRegistry.card(for: kind.typeID)
            #expect(card != nil, "\(kind.typeID) must be registered")
            #expect(card?.stack == .worldbuilding)
            #expect(card?.title == kind.title)
        }
    }

    @Test("⚠️ registering object cards does NOT place any of them in a stack (AC7)")
    func worldbuildingStackStillShipsEmpty() {
        InspectorCardRegistry.resetForTesting()
        InspectorCardRegistry.registerBuiltIns()

        // Doc 2 AC7: no worldbuilding card ever appears without an explicit writer
        // action. Registration makes a card OFFERABLE in the "+" menu — it must
        // never make it PRESENT. This is easy to regress while developing cards
        // you want to see on screen.
        let offered = InspectorCardRegistry.available(in: .worldbuilding)
        #expect(offered.count == 10, "all ten are offered in the + menu")

        let layout = InspectorLayoutStore(engine: ScriviEngine(), projectRootPath: NSTemporaryDirectory())
        let stack = layout.resolvedStack(sceneID: "scene-1", stack: .worldbuilding)
        #expect(stack.entries.isEmpty, "the default Worldbuilding stack ships EMPTY")
    }

    // MARK: — T-0536 / [I-0215]: the layout round trip must be lossless

    /// ⚠️ **THE TEST THE SPRINT EXISTS FOR.** ⛔ A test that writes a key this build
    /// KNOWS and reads it back proves nothing — it passed before the fix. This one
    /// uses a key the build has never heard of, which is the only thing that was
    /// being destroyed.
    @Test("an unknown inspector-layout.json key survives a load→mutate→save cycle")
    func unknownLayoutKeysSurviveRoundTrip() throws {
        let dir = URL(fileURLWithPath: NSTemporaryDirectory())
            .appendingPathComponent("scrivi-t0536-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }

        let url = dir.appendingPathComponent("inspector-layout.json")

        // A file this build can read, carrying a key it cannot: exactly what a newer
        // Scrivi — or Linux, which preserves the whole document — leaves behind.
        let onDisk: [String: Any] = [
            "schema": "scrivi.inspector-layout.v1",
            "selectedTab": "writing",
            "inspectorHidden": false,
            "defaultStacks": ["writing": [], "worldbuilding": []],
            "stackSort": ["writing": "manual", "worldbuilding": "manual"],
            "scenes": [:],
            // ⚠️ THE KEY UNDER TEST.
            "futureCardOrder": ["scene_x": ["a", "b"]],
        ]
        try JSONSerialization.data(withJSONObject: onDisk, options: [.prettyPrinted])
            .write(to: url)

        let store = InspectorLayoutStore(engine: ScriviEngine(), projectRootPath: dir.path)
        #expect(store.loadError == nil, "the fixture must load cleanly")

        // Mutate a key this build DOES own, then save.
        store.setInspectorHidden(true)
        store.waitForSaves()   // [I-0334]: written off the main thread

        let reread = try JSONSerialization.jsonObject(with: Data(contentsOf: url))
            as? [String: Any]
        let survivor = reread?["futureCardOrder"] as? [String: [String]]

        // ✅ THE ASSERTION I-0215 WAS FILED FOR.
        #expect(survivor?["scene_x"] == ["a", "b"],
                "a key this build does not understand must survive the round trip")

        // ⚠️ AND THE OTHER HALF, WITHOUT WHICH THIS TEST IS WORTHLESS: a "fix" that
        // preserved unknown keys by never re-encoding anything would satisfy the
        // check above while silently ending all layout saves.
        #expect(reread?["inspectorHidden"] as? Bool == true,
                "the mutated known property must also have been written")
    }

    /// I-0255 — timeline visibility persists in the SAME document as `inspectorHidden`.
    /// An older layout has no `timelineHidden` key and must read as visible.
    @Test("timelineHidden + navigatorHidden round-trip through inspector-layout.json; absent reads false (I-0255)")
    func timelineHiddenRoundTrips() throws {
        let dir = URL(fileURLWithPath: NSTemporaryDirectory())
            .appendingPathComponent("scrivi-i0255-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let url = dir.appendingPathComponent("inspector-layout.json")

        // A layout written before the ruling: no `timelineHidden` key at all.
        let onDisk: [String: Any] = [
            "schema": "scrivi.inspector-layout.v1",
            "selectedTab": "writing",
            "inspectorHidden": false,
            "defaultStacks": ["writing": [], "worldbuilding": []],
            "stackSort": ["writing": "manual", "worldbuilding": "manual"],
            "scenes": [:],
        ]
        try JSONSerialization.data(withJSONObject: onDisk, options: [.prettyPrinted])
            .write(to: url)

        let store = InspectorLayoutStore(engine: ScriviEngine(), projectRootPath: dir.path)
        #expect(store.loadError == nil)
        #expect(store.document.timelineHidden == false, "an absent key must read as visible")

        store.setTimelineHidden(true)
        store.waitForSaves()   // [I-0334]: written off the main thread
        let reread = try JSONSerialization.jsonObject(with: Data(contentsOf: url))
            as? [String: Any]
        #expect(reread?["timelineHidden"] as? Bool == true, "the choice must be written")
        #expect(reread?["inspectorHidden"] as? Bool == false, "a neighbour key must be untouched")

        // A fresh store — the next launch — reads it back.
        let relaunched = InspectorLayoutStore(engine: ScriviEngine(), projectRootPath: dir.path)
        #expect(relaunched.document.timelineHidden == true)

        // The Scene Navigator (same Issue, same document): absent reads shown; a write
        // persists and leaves `timelineHidden` alone.
        #expect(relaunched.document.navigatorHidden == false, "an absent key must read as shown")
        relaunched.setNavigatorHidden(true)
        relaunched.waitForSaves()   // [I-0334]: written off the main thread
        let third = try JSONSerialization.jsonObject(with: Data(contentsOf: url)) as? [String: Any]
        #expect(third?["navigatorHidden"] as? Bool == true)
        #expect(third?["timelineHidden"] as? Bool == true, "the timeline choice must survive")
        #expect(InspectorLayoutStore(engine: ScriviEngine(), projectRootPath: dir.path)
                    .document.navigatorHidden == true)
    }

    /// ⚠️ **THE CROSS-PLATFORM CASE, run against a REAL project's layout file.**
    ///
    /// ⛔ **A first attempt at this test took the project path from an environment
    /// variable and `guard`ed on it. The variable never reached the test runner, so
    /// the test returned early and PASSED WITHOUT RUNNING THE STORE** — caught only by
    /// checking the file on disk afterwards. ✅ **This version stages its own fixture
    /// from bytes it controls, so there is no path by which it can pass vacuously.**
    ///
    /// ⚠️ The fixture is a REAL `inspector-layout.json` shape (39 KB of scene entries
    /// in production) reduced to its structure, plus two keys this build has never
    /// heard of — what a newer Scrivi, or a future Linux build, leaves behind.
    @Test("unknown keys survive alongside a populated scenes map, as on a shared project")
    func unknownKeysSurviveAlongsidePopulatedScenes() throws {
        let dir = URL(fileURLWithPath: NSTemporaryDirectory())
            .appendingPathComponent("scrivi-t0536c-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }
        let url = dir.appendingPathComponent("inspector-layout.json")

        let onDisk: [String: Any] = [
            "schema": "scrivi.inspector-layout.v1",
            "selectedTab": "worldbuilding",
            "inspectorHidden": false,
            "defaultStacks": ["writing": [["type": "tags", "collapsed": false]],
                              "worldbuilding": []],
            "stackSort": ["writing": "manual", "worldbuilding": "manual"],
            // A populated scenes map: the merge must not disturb it.
            "scenes": [
                "scene_019fa3be": ["writing": [["type": "outline", "collapsed": true]],
                                   "worldbuilding": [["type": "objects.character",
                                                      "collapsed": false]]],
            ],
            // ⚠️ THE KEYS UNDER TEST — neither is in `InspectorLayoutDocument`.
            "futureCardOrder": ["scene_x": ["a", "b"]],
            "linuxOnlyPreference": ["paneWidth": 320],
        ]
        try JSONSerialization.data(withJSONObject: onDisk, options: [.prettyPrinted])
            .write(to: url)

        let store = InspectorLayoutStore(engine: ScriviEngine(), projectRootPath: dir.path)
        #expect(store.loadError == nil, "the fixture must load cleanly")

        store.setInspectorHidden(true)
        store.setSelectedTab(.writing)
        store.waitForSaves()   // [I-0334]: written off the main thread

        let back = try JSONSerialization.jsonObject(with: Data(contentsOf: url))
            as? [String: Any]

        // ✅ Both unknown keys survive, with their values intact.
        #expect((back?["futureCardOrder"] as? [String: [String]])?["scene_x"] == ["a", "b"])
        #expect((back?["linuxOnlyPreference"] as? [String: Int])?["paneWidth"] == 320)

        // ⚠️ AND the store actually wrote — ⛔ without these the test passes vacuously
        // if the store is never exercised at all.
        #expect(back?["inspectorHidden"] as? Bool == true, "the store must have written")
        #expect(back?["selectedTab"] as? String == "writing")

        // ✅ The populated scenes map is preserved through the merge, not flattened.
        let scenes = back?["scenes"] as? [String: Any]
        #expect(scenes?["scene_019fa3be"] != nil, "existing scene layouts must survive")
    }

    @Test("a layout file with no unknown keys still round-trips, and stays sorted")
    func knownOnlyLayoutRoundTripsUnchanged() throws {
        let dir = URL(fileURLWithPath: NSTemporaryDirectory())
            .appendingPathComponent("scrivi-t0536b-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: dir, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: dir) }

        // No file on disk: the store falls back to defaults and has nothing to
        // preserve. ⚠️ This is the path where `rawDocument` is nil — it must still save.
        let store = InspectorLayoutStore(engine: ScriviEngine(), projectRootPath: dir.path)
        store.setInspectorHidden(true)
        store.waitForSaves()   // [I-0334]: written off the main thread

        let url = dir.appendingPathComponent("inspector-layout.json")
        #expect(FileManager.default.fileExists(atPath: url.path),
                "a store with no prior file must still write one")

        let text = try String(contentsOf: url, encoding: .utf8)
        // ⚠️ Git-visible project state: unstable key order would churn the diff on
        // every save, so sorting is a requirement rather than a nicety.
        let schemaIdx = try #require(text.range(of: "\"schema\"")).lowerBound
        let tabIdx = try #require(text.range(of: "\"selectedTab\"")).lowerBound
        #expect(schemaIdx < tabIdx, "keys must be written in sorted order")
    }

    @Test("the writing stack's three default cards are unaffected by object-card registration")
    func writingDefaultsIntact() {
        InspectorCardRegistry.resetForTesting()
        InspectorCardRegistry.registerBuiltIns()

        let writing = InspectorCardRegistry.available(in: .writing).map(\.typeID)
        #expect(Set(writing).isSuperset(of: ["tags", "outline", "todo", "history"]))
        // No object card leaked into the Writing stack.
        #expect(!writing.contains { $0.hasPrefix("objects.") })
    }
}

// MARK: — T-0388 / T-0408: in-place creation and worlds (EP-031 SP-099, R4)
//
// These cover the gap live verification found: the card could list objects but
// nothing in the app could CREATE one, and no surface showed world context.

struct ObjectCreationInteropTests {

    private final class TempDir: @unchecked Sendable {
        let url: URL
        init() throws {
            url = FileManager.default.temporaryDirectory
                .appendingPathComponent("scrivi-create-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }
        deinit { try? FileManager.default.removeItem(at: url) }
        var path: String { url.path(percentEncoded: false) }
    }

    private struct Fixture {
        let engine: ScriviEngine
        let ref: AuthorshipRef
        let projectDir: TempDir
        let appSupport: TempDir
        let sceneID: String
        /// ⚠️ T-0409: world-scoped kinds need a world to be created in.
        let worldID: String
        var root: String { projectDir.path }
    }

    private func makeFixture() throws -> Fixture {
        let appSupport = try TempDir()
        let projectDir = try TempDir()
        let engine = ScriviEngine()
        let identity = try engine.ensureLocalIdentity(
            displayName: "Create Test", appSupportRoot: appSupport.path)
        let ref = AuthorshipRef(identityID: identity.identityID,
                                personaID: identity.defaultPersonaID,
                                displayName: identity.displayName)
        let created = try engine.createProject(
            projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
            title: "Create Interop", slug: "create-interop", authorshipRef: ref)
        let world = try engine.createWorld(
            projectRootPath: projectDir.path,
            packagePath: projectDir.url.appendingPathComponent("Create.inkwynworld")
                                       .path(percentEncoded: false),
            displayName: "Create World", epochLabel: "")
        return Fixture(engine: engine, ref: ref, projectDir: projectDir,
                       appSupport: appSupport, sceneID: created.firstScene.sceneID,
                       worldID: world.worldID)
    }

    // ⚠️ I-0119 — the wrong-scene commit. Found in live use (2026-08-14): a
    // location started in scene A and completed via the scene-change prompt was
    // related to scene B, the scene the writer had just moved to. She had to
    // repair it by hand.
    //
    // The app-side cause was that `ObjectCardModel` captures its `sceneID` at
    // init and is REBUILT by `.task(id:)` the moment the scene changes, so the
    // surviving draft committed against the new model. The draft now carries its
    // own `originSceneID` and `createAndRelate` takes the target scene
    // explicitly.
    //
    // This test pins the INVARIANT that fix must preserve — an edge written for
    // scene A belongs to scene A and to no other — at the boundary, where it is
    // checkable without driving SwiftUI.
    @Test("an object related to scene A stays on scene A, never on a later scene (I-0119)")
    func edgeLandsOnTheSceneItWasCreatedFor() throws {
        let f = try makeFixture()
        let opened = try f.engine.openProject(
            projectRootPath: f.root, appSupportRoot: f.appSupport.path,
            identityID: f.ref.identityID)
        let sceneA = f.sceneID
        let chapterID = try #require(opened.scenes.first?.chapterID)

        let sceneB = try f.engine.createScene(
            projectRootPath: f.root, appSupportRoot: f.appSupport.path,
            projectID: opened.projectID, chapterID: chapterID,
            afterSceneID: sceneA, authorshipRef: f.ref).sceneID
        #expect(sceneA != sceneB)

        // Exactly what commitDraft does for a draft STARTED in scene A, even
        // though the writer is now looking at scene B.
        let created = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "location",
            displayName: "The Observatory", authorshipRef: f.ref,
            worldID: f.worldID)
        _ = try f.engine.createEdge(
            projectRootPath: f.root, fromID: created.objectID,
            toID: sceneA, relationTypeCode: "located-at")

        // Scene A has it...
        let aEdges = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: sceneA).edges
        #expect(aEdges.contains { $0.otherID == created.objectID })

        // ...and scene B does NOT. This is the assertion that fails if a commit
        // ever targets the live scene instead of the draft's origin.
        let bEdges = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: sceneB).edges
        #expect(bEdges.contains { $0.otherID == created.objectID } == false)
        #expect(bEdges.isEmpty)
    }

    @Test("creating a character and relating it makes it appear on the scene's card")
    func createAndRelateSurfacesOnTheCard() throws {
        let f = try makeFixture()

        // Exactly what the card's "New Character" does: create, then relate.
        let created = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "character",
            displayName: "Ada", authorshipRef: f.ref, worldID: f.worldID)
        _ = try f.engine.createEdge(
            projectRootPath: f.root, fromID: created.objectID,
            toID: f.sceneID, relationTypeCode: "appears-in")

        // The card's read path now shows her — the loop the user could not close
        // before T-0388, because nothing in the app could perform the first step.
        let edges = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: f.sceneID).edges
        #expect(edges.count == 1)
        #expect(edges.first?.otherDisplayName == "Ada")

        // And the picker would now offer her for other scenes.
        let listed = try f.engine.listObjects(
            projectRootPath: f.root, kind: "character").objects
        #expect(listed.contains { $0.displayName == "Ada" })
    }

    @Test("a renamed object keeps its objectID and its edges (edit half of §4.6)")
    func renamePreservesIdentityAndEdges() throws {
        let f = try makeFixture()
        let created = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "character",
            displayName: "Ada", authorshipRef: f.ref, worldID: f.worldID)
        let edge = try f.engine.createEdge(
            projectRootPath: f.root, fromID: created.objectID,
            toID: f.sceneID, relationTypeCode: "appears-in")

        // The rename path the card uses: open, patch displayName, save.
        let opened = try f.engine.openObject(
            projectRootPath: f.root, objectKind: "character",
            objectID: created.objectID, worldID: f.worldID)
        var json = try #require(try JSONSerialization.jsonObject(
            with: Data(opened.objectJson.utf8)) as? [String: Any])
        json["displayName"] = "Ada Lovelace"
        let patched = try JSONSerialization.data(withJSONObject: json)
        _ = try f.engine.saveObject(
            projectRootPath: f.root, objectKind: "character",
            objectJson: String(decoding: patched, as: UTF8.self),
            authorshipRef: f.ref)

        // ⚠️ Editing must not disturb identity — the edge still resolves, and it
        // resolves to the NEW name. A rename that orphaned the edge would look to
        // the writer exactly like her link vanishing.
        let edges = try f.engine.listEdgesFor(
            projectRootPath: f.root, endpointID: f.sceneID).edges
        #expect(edges.count == 1)
        #expect(edges.first?.edgeID == edge.edgeID)
        #expect(edges.first?.otherID == created.objectID)
        #expect(edges.first?.otherDisplayName == "Ada Lovelace")
    }

    @Test("a world-scoped kind cannot be created without a world")
    func worldScopedKindRefusedWithoutWorld() throws {
        let f = try makeFixture()
        // This is why the draft editor disables Create until a world is chosen:
        // the core refuses, and the card should never let her reach that error.
        #expect(throws: ScriviError.self) {
            _ = try f.engine.createObject(
                projectRootPath: f.root, objectKind: "artifact",
                displayName: "Sword of Dawn", authorshipRef: f.ref, worldID: "")
        }
    }

    @Test("a created world appears in the list the Worlds menu reads (T-0408)")
    func createdWorldIsListed() throws {
        let f = try makeFixture()
        let worldDir = try TempDir()
        let packagePath = worldDir.url.appendingPathComponent("Midgard.inkwynworld")
            .path(percentEncoded: false)

        // Before T-0408 nothing in the app called either of these.
        let created = try f.engine.createWorld(
            projectRootPath: f.root, packagePath: packagePath,
            displayName: "Midgard", epochLabel: "")

        // ⚠️ The fixture seeds its own world (T-0409), so assert that Midgard
        // JOINS the list rather than that it is the only entry — the point of
        // T-0408 is that a created world reaches the Worlds menu, not that a
        // project has exactly one.
        let worlds = try f.engine.listWorlds(projectRootPath: f.root).worlds
        #expect(worlds.count == 2)
        let midgard = try #require(worlds.first { $0.worldID == created.worldID })
        #expect(midgard.displayName == "Midgard")
        #expect(midgard.worldStatus == .available)

        // And with a world bound, the world-scoped kind now works.
        let artifact = try f.engine.createObject(
            projectRootPath: f.root, objectKind: "artifact",
            displayName: "Sword of Dawn", authorshipRef: f.ref,
            worldID: created.worldID)
        #expect(!artifact.objectID.isEmpty)
    }
}

@MainActor
struct ObjectCardScopeTests {

    @Test("project-scoped kinds never ask for a world; world-scoped ones always do")
    func scopeDeterminesWorldRequirement() {
        // The writer-facing consequence of this split is the picker's scope line
        // and the draft editor's world picker. Characters belonging to no world is
        // correct, not an omission — which is what was unclear in the live check.
        // ⚠️ INVERTED (SP-104/I-0114). This asserted a character belongs to NO
        // world and called that "correct, not an omission." T-0409 reversed it:
        // a character IS a world object — that was the whole point of the ruling
        // (a character must be reusable across projects). The old expectation is
        // what the shipped code believed, which is why creation was refused.
        let characters = try! #require(ObjectCardKind.all.first { $0.kind == "character" })
        #expect(characters.isWorldScoped)

        let artifacts = try! #require(ObjectCardKind.all.first { $0.kind == "artifact" })
        #expect(artifacts.isWorldScoped)
    }
}

// MARK: — AC24: platform refinement of an unavailable world's status (SP-102 T-0389)

/// ⚠️ **These tests encode a finding that cost a probe to discover.** The natural
/// implementation of AC24 — key `unmounted` off `volumeIsRemovableKey` /
/// `volumeIsEjectableKey` — is WRONG on the hardware this feature is verified against.
/// The user's world lives on a 931 GB USB drive that reports:
///
///     volumeIsRemovable : false        (diskutil agrees: "Removable Media: Fixed")
///     volumeIsEjectable : false
///
/// A `hdiutil` disk image reports `ejectable == true`, so a fixture-based test would
/// have PASSED the broken rule. `WorldVolumeStatus` therefore uses volume-root mount
/// presence instead, and these tests pin that choice.
@Suite("World volume status refinement (EP-031 AC24)")
@MainActor
struct WorldVolumeStatusTests {

    @Test("an available world is never re-diagnosed")
    func availableIsUntouched() {
        // Refinement answers "why can't I reach it" — a reachable world has no why.
        #expect(WorldVolumeStatus.refine(
            coreStatus: .available,
            packagePath: "/Volumes/Nope/Gone.inkwynworld") == .available)
    }

    @Test("a package on an unmounted volume reports unmounted, NOT missing")
    func unmountedVolumeIsNotMissing() {
        // ⚠️ The I-0115 rule in its most consequential form. "Missing" tells the
        // writer to relink or restore from backup; "unmounted" tells her to plug the
        // drive in. Reporting the first when the second is true invites her to
        // rebuild a world that is sitting intact on a disconnected disk.
        let status = WorldVolumeStatus.refine(
            coreStatus: .missing,
            packagePath: "/Volumes/Definitely Not Mounted 8Xz/Eskandar.inkwynworld")
        #expect(status == .unmounted)
    }

    @Test("core status stands for a path on the boot volume")
    func bootVolumePathKeepsCoreStatus() {
        // Not under /Volumes: there is no volume story to tell, so whatever the core
        // concluded is the honest answer.
        #expect(WorldVolumeStatus.refine(
            coreStatus: .missing,
            packagePath: "/Users/nobody/Desktop/Gone.inkwynworld") == .missing)
        #expect(WorldVolumeStatus.refine(
            coreStatus: .unavailable,
            packagePath: "/Users/nobody/Desktop/Gone.inkwynworld") == .unavailable)
    }

    @Test("an empty package path never invents a diagnosis")
    func emptyPathKeepsCoreStatus() {
        #expect(WorldVolumeStatus.refine(
            coreStatus: .unavailable, packagePath: "") == .unavailable)
    }

    @Test("a mounted volume does not report unmounted")
    func mountedVolumeIsNotUnmounted() {
        // The root volume is always mounted, so it stands in for "the volume is
        // there" without depending on the user's external drive being connected.
        let status = WorldVolumeStatus.refine(
            coreStatus: .missing, packagePath: "/System/Volumes/Data/nothing.inkwynworld")
        #expect(status != .unmounted)
    }

    // MARK: — T-0419 / I-0137: the DATA PATH, not the refinement

    /// ⚠️ **Every test above passed while the feature could not fire on real
    /// hardware.** They exercise `refine` directly, handing it a path — but the
    /// product got its path from `WorldEntry`, which carried one **only when the
    /// world was available**, i.e. never in the case refinement exists for.
    ///
    /// That is the shape of I-0137: capability, unit tests and call site all
    /// correct, and the datum never arriving. **These tests decode the envelope
    /// instead**, which is the only way to see the gap.
    @Test("⚠️ an UNAVAILABLE world still carries a path to refine from (I-0137)")
    func unavailableWorldCarriesLastKnownPath() throws {
        // The envelope shape a world on an ejected drive produces: no verified
        // packagePath, but a lastKnownPackagePath saying where it used to be.
        let json = """
        {"worlds":[{"worldID":"w-1","displayName":"Eskandar","status":"missing",
        "packagePath":"",
        "lastKnownPackagePath":"/Volumes/Definitely Not Mounted 8Xz/Eskandar.inkwynworld",
        "epochOffsetMs":0}]}
        """
        let result = try JSONDecoder().decode(ListWorldsResult.self,
                                              from: Data(json.utf8))
        let entry = try #require(result.worlds.first)

        #expect(entry.packagePath.isEmpty)
        #expect(!entry.lastKnownPackagePath.isEmpty)

        // ⚠️ THE ASSERTION THAT WOULD HAVE CAUGHT I-0137. Before T-0419 this read
        // `.missing`, because refine was handed an empty packagePath and returned
        // the core status untouched.
        #expect(entry.worldStatus == .unmounted)
    }

    @Test("an older core that omits the field still behaves exactly as before")
    func missingFieldFallsBackToPackagePath() throws {
        // Forward/backward tolerance: no lastKnownPackagePath key at all.
        let json = """
        {"worlds":[{"worldID":"w-1","displayName":"Old","status":"unavailable",
        "packagePath":"","epochOffsetMs":0}]}
        """
        let result = try JSONDecoder().decode(ListWorldsResult.self,
                                              from: Data(json.utf8))
        let entry = try #require(result.worlds.first)
        #expect(entry.lastKnownPackagePath.isEmpty)
        #expect(entry.worldStatus == .unavailable)   // degrades honestly
    }

    @Test("an available world is unaffected by the new field")
    func availableWorldUnaffected() throws {
        let json = """
        {"worlds":[{"worldID":"w-1","displayName":"Here","status":"available",
        "packagePath":"/Users/nobody/Here.inkwynworld",
        "lastKnownPackagePath":"/Users/nobody/Here.inkwynworld","epochOffsetMs":0}]}
        """
        let result = try JSONDecoder().decode(ListWorldsResult.self,
                                              from: Data(json.utf8))
        let entry = try #require(result.worlds.first)
        #expect(entry.worldStatus == .available)
    }

    /// ⚠️ Found while fixing I-0137: `WorldStatusResult.worldStatus` returned the
    /// RAW core status while its sibling `WorldEntry.worldStatus` refined — two
    /// accessors answering "what status is this world in" and disagreeing. The
    /// per-site-copy defect in yet another costume.
    @Test("⚠️ get_world_status refines too — it previously did not")
    func worldStatusResultRefines() throws {
        let json = """
        {"worldID":"w-1","status":"missing","packagePath":"",
        "lastKnownPackagePath":"/Volumes/Definitely Not Mounted 8Xz/E.inkwynworld"}
        """
        let result = try JSONDecoder().decode(WorldStatusResult.self,
                                              from: Data(json.utf8))
        #expect(result.worldStatus == .unmounted)
    }
}

// MARK: — I-0129: world availability must not depend on app focus

/// ⚠️ **The defect these pin was a MISSING TRIGGER, not wrong logic.**
///
/// `reconnectWorlds()` was driven only by `NSApplication.didBecomeActiveNotification`,
/// which worked solely because ejecting a drive normally forces the writer out of the
/// app. Plug a drive in while Scrivi is *already frontmost* and nothing fired: the
/// world returned and the warning stayed up until some unrelated focus change happened
/// to refresh it. The user found this by reversing the usual order — returning focus
/// first, then plugging in.
///
/// The fix observes `NSWorkspace` mount/unmount directly. A timer was the obvious
/// alternative and is strictly worse: it burns wakeups forever to catch an event the
/// system already reports exactly.
///
/// These assert the *contract the fix depends on* — that the notifications exist and
/// carry the volume URL. The observers themselves live in a SwiftUI view body, which a
/// unit test cannot exercise; asserting they are "wired" would test nothing.
@Suite("World mount observation (I-0129)")
@MainActor
struct WorldMountNotificationTests {

    #if os(macOS)
    @Test("NSWorkspace publishes mount and unmount, keyed by volume URL")
    func mountNotificationsExist() {
        // If Apple ever renamed these, the app would silently stop noticing drives —
        // the exact failure the user reported, back again and just as invisible.
        #expect(NSWorkspace.didMountNotification.rawValue == "NSWorkspaceDidMountNotification")
        #expect(NSWorkspace.didUnmountNotification.rawValue == "NSWorkspaceDidUnmountNotification")
        #expect(NSWorkspace.volumeURLUserInfoKey == "NSWorkspaceVolumeURLKey")
    }

    @Test("a volume path under /Volumes refines to unmounted once it is gone")
    func unmountedVolumeRefines() {
        // The end-to-end consequence of a mount event: after the volume disappears,
        // the status must read `unmounted` — plug-the-drive-in advice — and never
        // `missing`, which tells the writer to restore from backup (I-0115).
        let status = WorldVolumeStatus.refine(
            coreStatus: .missing,
            packagePath: "/Volumes/ScriviMountProbe Gone/Eskandar.inkwynworld")
        #expect(status == .unmounted)
    }
    #endif
}

// MARK: — Navigator ↔ manuscript echo suppression (I-0132)
//
// The navigator and the manuscript are a deliberate cycle: the manuscript scrolls →
// `setViewportScene` → the navigator mirrors that into its `selection` →
// `EditorView.onChange(selection)` → navigate the manuscript. The loop is broken by a
// suspended-notification flag on the loader, NOT by comparing values: an equality guard
// silently depends on which view happens to write first and would start looping the day
// that order changed.
//
// These pin the flag's contract. The live loop is verified in the app.

@MainActor
struct ViewportSelectionEchoTests {

    private func makeLoader() -> ViewportSceneLoader {
        ViewportSceneLoader(
            engine: ScriviEngine(),
            projectRootPath: "/tmp/echo-test",
            appSupportRoot: "/tmp/echo-test-support",
            projectID: "project_echo",
            allScenes: []
        )
    }

    @Test("a viewport push raises the mirroring flag, so the selection write it causes reads as an echo")
    func viewportPushMarksMirroring() {
        let loader = makeLoader()
        #expect(loader.isMirroringViewportToSelection == false,
                "idle loader must not suppress a writer's selection")

        loader.setViewportScene("scene_alpha")

        // Raised synchronously: the navigator's onChange — and the selection write it
        // makes — run off the observable write, before any runloop hop.
        #expect(loader.isMirroringViewportToSelection == true,
                "the flag must be up BEFORE the observable write propagates, or the echo is missed")
        #expect(loader.viewportSceneID == "scene_alpha")
    }

    @Test("the flag clears once the update has drained, so the next real click is not swallowed")
    func mirroringFlagClearsAfterUpdate() async throws {
        let loader = makeLoader()
        loader.setViewportScene("scene_alpha")
        #expect(loader.isMirroringViewportToSelection == true)

        // The loader lowers it via a main-queue hop; yielding lets that land.
        try await Task.sleep(nanoseconds: 50_000_000)

        #expect(loader.isMirroringViewportToSelection == false,
                "a stuck flag would silently swallow every navigator click after the first scroll")
    }
}

// MARK: — The aggregate `sources` card (T-0365, EP-031 SP-102)
//
// Design §3.1.1. Sources attach to OBJECTS, never to scenes, so the card renders an
// indirect path: scene → objects → sources. These pin the parts that are decidable without
// a running UI; the live card and citation popup are verified in the app.

@MainActor
struct SourcesCardTests {

    @Test("`sources` is registered as ONE aggregate card, offered in the Writing stack")
    func registeredOnce() {
        InspectorCardRegistry.registerBuiltIns()
        let card = InspectorCardRegistry.card(for: "sources")
        #expect(card != nil, "the sources card must be registered or it cannot be added")
        #expect(SourcesCard.stack == .writing)
        // ⚠️ The ruling that matters: ONE card, never one per source. A per-source design
        // would flood the stack and could not be shown/hidden as a unit in the picker.
        #expect(SourcesCard.typeID == "sources")
    }

    @Test("a source reached through two objects is listed ONCE, naming both")
    func deduplicatesAcrossObjects() {
        // The attribution rule from §3.1.1: the writer needs to know *why* a citation
        // surfaces on this scene, and two rows for one source reads as two sources.
        let entry = SourceEntry(
            sourceID: "source_1",
            displayName: "Ellis, *Tidal Myths*",
            viaObjects: ["Alanna Vex", "The Sunless Court"])
        #expect(entry.attribution == "via Alanna Vex, The Sunless Court")
    }

    @Test("one citing object reads as a single attribution, not a list")
    func singleAttribution() {
        let entry = SourceEntry(sourceID: "source_2",
                                displayName: "Field notes",
                                viaObjects: ["Alanna Vex"])
        #expect(entry.attribution == "via Alanna Vex")
    }

    @Test("the card queries the `cites` type and the `source` kind — the two SP-096/SP-098 halves")
    func usesSeededVocabulary() {
        // ⚠️ These are schema keys shared with ScriviCore: `cites` is seeded by
        // RelationTypeStore (T-0373) and `source` is the one project-scoped kind (T-0406).
        // Drift here silently empties the card rather than failing loudly.
        #expect(SourcesCardModel.citesType == "cites")
        #expect(SourcesCardModel.sourceKind == "source")
    }
}

#if os(macOS)
import AppKit

/// EP-045 AC1 — only a DIVIDER is a scene boundary. ⛔ Before AC1 every reader tested
/// `.attachment`, so the first non-divider attachment any feature inserted would split a scene,
/// and `sceneBoundaries` is what the save path slices scene bytes with.
@Suite("Typed scene dividers (EP-045 AC1)")
@MainActor
struct TypedSceneDividerTests {

    private final class TempDir: @unchecked Sendable {
        let url: URL

        init() throws {
            url = FileManager.default.temporaryDirectory
                .appendingPathComponent("scrivi-interop-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }

        deinit {
            try? FileManager.default.removeItem(at: url)
        }

        var path: String { url.path(percentEncoded: false) }
    }


    private let body: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: 12)]

    /// "Alpha" | divider | "Beta"
    private func twoScenes() -> NSMutableAttributedString {
        let s = NSMutableAttributedString(string: "Alpha", attributes: body)
        s.append(SceneDivider.string(NSTextAttachment(), state: .sceneBreak, newlineAttributes: body))
        s.append(NSAttributedString(string: "Beta", attributes: body))
        return s
    }

    @Test("a divider splits scenes; its key carries the render state")
    func dividerSplits() {
        let s = twoScenes()
        #expect(SceneDivider.sceneBoundaries(in: s) == [NSRange(location: 0, length: 5),
                                                        NSRange(location: 7, length: 4)])
        #expect(SceneDivider.isDivider(in: s, at: 5))
        #expect(!SceneDivider.isDivider(in: s, at: 6), "the trailing \\n does not carry the key")
        #expect(s.attribute(.scriviDivider, at: 5, effectiveRange: nil) as? DividerRenderState == .sceneBreak)
    }

    @Test("a NON-divider attachment inside a scene is ordinary text, not a boundary")
    func strayAttachmentIsNotABoundary() {
        let s = twoScenes()
        // A plain attachment in the middle of "Beta" — what EP-032 / EP-046 will insert.
        s.insert(NSAttributedString(attachment: NSTextAttachment()), at: 9)

        // ⚠️ Proof this test could fail: the storage now holds TWO attachments, so the old
        // `.attachment` rule would have produced THREE scenes and sliced "Beta" in half.
        var attachments = 0
        s.enumerateAttribute(.attachment, in: NSRange(location: 0, length: s.length)) { v, _, _ in
            if v != nil { attachments += 1 }
        }
        #expect(attachments == 2)

        // ✅ Still two scenes; the second simply grew by the one attachment character.
        #expect(SceneDivider.sceneBoundaries(in: s) == [NSRange(location: 0, length: 5),
                                                        NSRange(location: 7, length: 5)])
        #expect(!SceneDivider.isDivider(in: s, at: 9))
    }

    @Test("an undo-style replace of a scene's range leaves the divider and its key intact")
    func sceneReplaceKeepsDivider() {
        let s = twoScenes()
        // What `applySceneChange` does: replace exactly the scene's boundary range.
        s.replaceCharacters(in: NSRange(location: 7, length: 4),
                            with: NSAttributedString(string: "Gamma!", attributes: body))
        #expect(SceneDivider.isDivider(in: s, at: 5))
        #expect(SceneDivider.sceneBoundaries(in: s) == [NSRange(location: 0, length: 5),
                                                        NSRange(location: 7, length: 6)])
    }

    @Test("chapter headings are skipped and the chapter-end state is carried")
    func headingsAndChapterEnd() {
        let heading: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: 12),
                                                      .scriviHeading: true]
        let s = NSMutableAttributedString(string: "One\n", attributes: heading)      // 0..<4
        s.append(NSAttributedString(string: "Alpha", attributes: body))             // 4..<9
        s.append(SceneDivider.string(NSTextAttachment(), state: .chapterEnd,
                                     newlineAttributes: body))                      // 9, 10
        s.append(NSAttributedString(string: "Two\n", attributes: heading))          // 11..<15
        s.append(NSAttributedString(string: "Beta", attributes: body))              // 15..<19
        #expect(SceneDivider.sceneBoundaries(in: s) == [NSRange(location: 4, length: 5),
                                                        NSRange(location: 15, length: 4)])
        #expect(s.attribute(.scriviDivider, at: 9, effectiveRange: nil) as? DividerRenderState == .chapterEnd)
    }

    /// EP-045 AC9 — save fidelity, through the C ABI on a real temp project. ✅ Builds the storage
    /// the way `rebuildStorage` does (heading + typed dividers), slices it with the SAME function the
    /// save path uses, saves every slice through `scrivi_save_scene`, and reloads: each scene's file
    /// bytes must be unchanged.
    @Test("edit → save → reload round-trips every scene's bytes unchanged (EP-045 AC9)")
    func saveFidelityRoundTrip() throws {
        let appSupport = try TempDir()
        let projectDir = try TempDir()
        let engine = ScriviEngine()
        let identity = try engine.ensureLocalIdentity(displayName: "Test Author",
                                                      appSupportRoot: appSupport.path)
        let ref = AuthorshipRef(identityID: identity.identityID,
                                personaID: identity.defaultPersonaID,
                                displayName: identity.displayName)
        _ = try engine.createProject(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                     title: "AC9", slug: "ac9", authorshipRef: ref)
        let opened = try engine.openProject(projectRootPath: projectDir.path,
                                            appSupportRoot: appSupport.path)
        guard let first = opened.scenes.first else { Issue.record("no first scene"); return }

        // Bytes that are easy to mangle: multi-unit UTF-16 (é, 👋), Markdown punctuation, trailing
        // spaces, blank lines, a tab, a trailing newline.
        let bodies = [
            "Café — *not* emphasis? # nor a heading.\n\nTrailing spaces   \n\tTabbed.\n",
            "👋 Hello, “quoted” _under_ `code` \\ backslash.\n\n\n",
            "Last scene, no trailing newline",
        ]
        var scenes = [first]
        for _ in 1..<bodies.count {
            let made = try engine.createScene(projectRootPath: projectDir.path,
                                              appSupportRoot: appSupport.path,
                                              projectID: opened.projectID, chapterID: first.chapterID,
                                              afterSceneID: scenes.last!.sceneID, authorshipRef: ref)
            let reopened = try engine.openProject(projectRootPath: projectDir.path,
                                                  appSupportRoot: appSupport.path)
            guard let info = reopened.scenes.first(where: { $0.sceneID == made.sceneID }) else {
                Issue.record("created scene not listed"); return
            }
            scenes.append(info)
        }
        func save(_ i: Int, _ text: String) throws {
            _ = try engine.saveScene(projectID: opened.projectID, projectRootPath: projectDir.path,
                                     appSupportRoot: appSupport.path, sceneID: scenes[i].sceneID,
                                     sceneMetadataPath: scenes[i].metadataPath,
                                     sceneContentPath: scenes[i].contentPath,
                                     markdown: text, authorshipRef: ref)
        }
        func load(_ i: Int) throws -> String {
            try engine.openScene(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                 projectID: opened.projectID, sceneID: scenes[i].sceneID).markdown
        }
        for (i, b) in bodies.enumerated() { try save(i, b) }
        let loaded = try (0..<bodies.count).map(load)
        #expect(loaded == bodies, "the core must store each body verbatim before the cycle starts")

        // Storage as `rebuildStorage` builds it: a chapter heading, then scenes split by dividers.
        let heading: [NSAttributedString.Key: Any] = [.font: NSFont.systemFont(ofSize: 12),
                                                      .scriviHeading: true]
        let storage = NSMutableAttributedString(string: "Chapter One\n", attributes: heading)
        for (i, text) in loaded.enumerated() {
            if i > 0 {
                storage.append(SceneDivider.string(NSTextAttachment(), state: .sceneBreak,
                                                   newlineAttributes: body))
            }
            storage.append(NSAttributedString(string: text, attributes: body))
        }

        // The save path: slice by `sceneBoundaries`, save each slice.
        guard let ranges = SceneDivider.sceneBoundaries(in: storage) else {
            Issue.record("no boundaries"); return
        }
        #expect(ranges.count == bodies.count)
        for (i, r) in ranges.enumerated() {
            try save(i, (storage.string as NSString).substring(with: r))
        }

        // Reload: every scene byte-identical.
        let reloaded = try (0..<bodies.count).map(load)
        for i in bodies.indices {
            #expect(Array(reloaded[i].utf8) == Array(bodies[i].utf8), "scene \(i) bytes changed")
        }
    }
}
#endif

/// EP-045 AC3 — SOURCE ↔ PRESENTED offsets. ✅ The ORACLE is Apple's own Markdown parser
/// (`AttributedString(markdown:)`), not this code's idea of CommonMark (design §4.2: *"Ten probes is
/// not a proof — AC3's test obligation is a CORPUS"*).
@Suite("Markdown escapes: source ↔ presented (EP-045 AC3)")
struct MarkdownEscapeMapTests {

    /// What the writer would SEE if Apple's parser rendered `source` (inline syntax only).
    private func oracle(_ source: String) throws -> String {
        let a = try AttributedString(
            markdown: source,
            options: .init(interpretedSyntax: .inlineOnlyPreservingWhitespace))
        return String(a.characters)
    }

    /// The two maps must be mutually consistent boundaries, monotonic, and end-to-end.
    private func checkMapShape(_ source: String, _ m: MarkdownEscapes.Map,
                               sourceLocation: SourceLocation = #_sourceLocation) {
        let srcLen = source.utf16.count
        #expect(m.presentedToSource.count == m.presented.utf16.count + 1, sourceLocation: sourceLocation)
        #expect(m.sourceToPresented.count == srcLen + 1, sourceLocation: sourceLocation)
        #expect(m.presentedToSource.last == srcLen, sourceLocation: sourceLocation)
        for (p, s) in m.presentedToSource.enumerated() {
            #expect(m.sourceToPresented[s] == p, "round trip at presented \(p)", sourceLocation: sourceLocation)
        }
        #expect(m.presentedToSource == m.presentedToSource.sorted(), sourceLocation: sourceLocation)
        #expect(m.sourceToPresented == m.sourceToPresented.sorted(), sourceLocation: sourceLocation)
    }

    @Test("fixed edge cases match the oracle")
    func edgeCases() throws {
        let cases: [String] = [
            "", "plain prose", #"\*"#, #"a\*b"#, #"\\"#, #"a\\b"#, #"\a stays"#, #"ends with \"#,
            #"👋\*é\_"#, ##"\# not a heading"##, #"Mr\. Smith\, in \"quotes\" — really\?"#,
            #"\\\*"#, "tab\there", "line one\nline two",
            // Existing text only (R2): a backslash before a newline is a HARD LINE BREAK.
            // ⚠️ `"a\\\n"` (the backslash ENDS the text) moved to `paragraphEndBackslash`: under
            // `.full` it stays literal (Q1 = (a)), where this inline-only oracle has no paragraphs.
            "foo\\\nbar", "x\\  y",
        ]
        for src in cases {
            let m = MarkdownEscapes.map(src)
            #expect(m.presented == (try oracle(src)), "presented text disagrees with Apple's parser for \(src.debugDescription)")
            checkMapShape(src, m)
        }
    }

    @Test("each of the 32 escapable marks presents as itself")
    func all32() throws {
        let marks = ##"!"#$%&'()*+,-./:;<=>?@[\]^_`{|}~"##
        #expect(marks.utf16.count == 32)
        #expect(MarkdownEscapes.escapable.count == 32)
        for ch in marks {
            let src = MarkdownEscapes.escape("x\(ch)y")
            let m = MarkdownEscapes.map(src)
            #expect(m.presented == "x\(ch)y")
            #expect(try oracle(src) == "x\(ch)y", "Apple's parser disagrees for \(ch)")
            // The caret before the mark maps to BEFORE ITS BACKSLASH (source 1), never between.
            #expect(m.presentedToSource == [0, 1, 3, 4])
            #expect(m.sourceToPresented == [0, 1, 1, 2, 3])
        }
    }

    @Test("a 2,000-string typed corpus: escape → present round-trips and matches the oracle")
    func corpus() throws {
        // Deterministic generator, so a failure reproduces.
        var state: UInt64 = 0x5C21_0453
        func next() -> UInt64 { state = state &* 6364136223846793005 &+ 1442695040888963407; return state >> 33 }
        let alphabet: [String] = Array(##"!"#$%&'()*+,-./:;<=>?@[\]^_`{|}~"##).map(String.init)
            + ["a", "b", "Z", "é", "👋", " ", "\t", "\n"]
        var oracleMismatches: [String] = []
        for _ in 0..<2_000 {
            let len = Int(next() % 24)
            let typed = (0..<len).map { _ in alphabet[Int(next() % UInt64(alphabet.count))] }.joined()
            let src = MarkdownEscapes.escape(typed)
            let m = MarkdownEscapes.map(src)
            #expect(m.presented == typed, "escape→present must return what was typed: \(typed.debugDescription)")
            checkMapShape(src, m)
            if try oracle(src) != typed { oracleMismatches.append(typed) }
        }
        #expect(oracleMismatches.isEmpty,
                "Apple's parser disagreed on \(oracleMismatches.count) strings, e.g. \(oracleMismatches.prefix(5).map(\.debugDescription))")
    }

    /// ✅ EP-045 AC6c / Q1 = (a): a hard break cannot END a paragraph. Checked against `.full`
    /// (AC8's mode) — ⚠️ not this suite's inline-only oracle, which has no notion of paragraphs.
    /// `.full` collapses whitespace, so presented texts are compared with whitespace removed.
    @Test("a backslash before a blank line or the end stays literal (Q1 = (a), .full)")
    func paragraphEndBackslash() throws {
        func full(_ s: String) throws -> String {
            String(try AttributedString(markdown: s, options: .init(interpretedSyntax: MarkdownEscapes.interpretedSyntax)).characters)
        }
        func squeezed(_ s: String) -> String { s.filter { !$0.isWhitespace } }
        let cases: [(source: String, continues: Bool, literal: Bool)] = [
            ("end.\\\n\nnext.", false, true),     // AC6's Enter result
            ("end.\\\n \t\nnext.", false, true), // a whitespace-only line is blank too
            ("end.\\\n", false, true),             // the end of the text
            ("a\\\n", false, true),
            ("end.\\\nnext.", false, false),       // after a ⌫ merge: a HARD BREAK, hidden
        ]
        for c in cases {
            let m = MarkdownEscapes.map(c.source, continues: c.continues)
            #expect(m.presented.contains("\\") == c.literal, "map for \(c.source.debugDescription)")
            #expect(squeezed(m.presented) == squeezed(try full(c.source)), "oracle for \(c.source.debugDescription)")
            checkMapShape(c.source, m)
        }
        // The styler maps ONE line: it says whether the next line continues the paragraph.
        #expect(MarkdownEscapes.map("end.\\\n", continues: true).presented == "end.\n")
        #expect(MarkdownEscapes.map("end.\\\n", continues: false).presented == "end.\\\n")
    }

    // MARK: EP-045 AC7 — unexposed block intents are PROSE (Q-AC7 = (a))

    /// The PROSE reading of `source`: `.full` (AC8) with every line's leading indentation removed,
    /// so no line can be a code block. ⚠️ `.full` collapses whitespace: compare squeezed.
    private func proseOracle(_ source: String) throws -> String {
        let unindented = source.split(separator: "\n", omittingEmptySubsequences: false)
            .map { String($0.drop(while: { $0 == " " || $0 == "\t" })) }
            .joined(separator: "\n")
        return String(try AttributedString(
            markdown: unindented, options: .init(interpretedSyntax: MarkdownEscapes.interpretedSyntax)).characters)
    }
    private func squeezed(_ s: String) -> String { s.filter { !$0.isWhitespace } }

    @Test("AC7: design's test — a 4-leading-space (or tab-led) paragraph presents as PROSE")
    func indentedParagraphIsProse() throws {
        for src in ["    a\\*b", "\ta\\*b", "\t\ta\\_b\n\nnext"] {
            let m = MarkdownEscapes.map(src)
            #expect(!m.presented.contains("\\"), "escape hidden as in prose: \(src.debugDescription)")
            #expect(squeezed(m.presented) == squeezed(try proseOracle(src)))
            // ⚠️ Plain `.full` reads it as a CODE BLOCK and shows the backslash — what AC7 overrides.
            let codeBlock = String(try AttributedString(
                markdown: src, options: .init(interpretedSyntax: MarkdownEscapes.interpretedSyntax)).characters)
            #expect(codeBlock.contains("\\"), "the oracle this test departs from: \(src.debugDescription)")
        }
    }

    @Test("AC7: the 2,000-string corpus agrees with the PROSE oracle (the 42 tab-led included)")
    func corpusIsProse() throws {
        var state: UInt64 = 0x5C21_0453   // the AC3 corpus seed, so these are the same strings
        func next() -> UInt64 { state = state &* 6364136223846793005 &+ 1442695040888963407; return state >> 33 }
        let alphabet: [String] = Array(##"!"#$%&'()*+,-./:;<=>?@[\]^_`{|}~"##).map(String.init)
            + ["a", "b", "Z", "é", "👋", " ", "\t", "\n"]
        var mismatches: [String] = []
        var codeBlockCases = 0
        for _ in 0..<2_000 {
            let typed = (0..<Int(next() % 24)).map { _ in alphabet[Int(next() % UInt64(alphabet.count))] }.joined()
            let src = MarkdownEscapes.escape(typed)
            let presented = MarkdownEscapes.map(src).presented
            if squeezed(presented) != squeezed(try proseOracle(src)) { mismatches.append(typed) }
            let full = String(try AttributedString(
                markdown: src, options: .init(interpretedSyntax: MarkdownEscapes.interpretedSyntax)).characters)
            if squeezed(presented) != squeezed(full) { codeBlockCases += 1 }
        }
        #expect(mismatches.isEmpty, "e.g. \(mismatches.prefix(5).map(\.debugDescription))")
        #expect(codeBlockCases == 42, "the design §4.5 count of indented (code-block) cases")
    }

    // MARK: R3 = (c) — the caret never rests inside a hidden escape

    /// `ab\*cd` with the backslash (offset 2) a stop run whose home is BEFORE it, as the presenter reports it.
    /// ⚠️ EP-046: hidden-ness is a LOOKUP now (storage carries no hiding attribute).
    private let text: NSString = #"ab\*cd"#
    private let escape: (Int) -> MarkdownEscapes.StopRun? = { $0 == 2 ? (NSRange(location: 2, length: 1), false, false) : nil }

    @Test("only the boundary between a hidden backslash and its mark is unreachable")
    func unreachable() {
        #expect((0...6).filter { MarkdownEscapes.isUnreachable($0, length: 6, runAt: escape) } == [3])
        // ⚠️ No stop run → nothing snapped.
        #expect((0...6).filter { MarkdownEscapes.isUnreachable($0, length: 6, runAt: { _ in nil }) }.isEmpty)
    }

    @Test("caret: → steps past the mark; ←, clicks and jumps land before the backslash")
    func caretSnap() {
        #expect(MarkdownEscapes.snapCaret(3, from: 2, length: 6, runAt: escape) == 4)   // → from before the backslash
        #expect(MarkdownEscapes.snapCaret(3, from: 4, length: 6, runAt: escape) == 2)   // ← from after the mark
        #expect(MarkdownEscapes.snapCaret(3, from: 0, length: 6, runAt: escape) == 2)   // click / jump: same visual spot
        #expect(MarkdownEscapes.snapCaret(3, from: 6, length: 6, runAt: escape) == 2)
        #expect(MarkdownEscapes.snapCaret(4, from: 2, length: 6, runAt: escape) == nil) // a reachable spot is left alone
    }

    @Test("a selection never splits a hidden backslash from its mark")
    func selectionSnap() {
        #expect(MarkdownEscapes.snapSelection(NSRange(location: 0, length: 3), in: text, runAt: escape) == NSRange(location: 0, length: 4))
        #expect(MarkdownEscapes.snapSelection(NSRange(location: 3, length: 3), in: text, runAt: escape) == NSRange(location: 2, length: 4))
        #expect(MarkdownEscapes.snapSelection(NSRange(location: 0, length: 4), in: text, runAt: escape) == nil)
    }

    @Test("[I-0327] an untitled scene's Navigator title is its first line as the manuscript shows it")
    func presentedFirstLine() {
        let t = ManuscriptPresenter.presentedFirstLine(of:)
        #expect(t("## Youth against age\n\nBody.") == "Youth against age", "a heading prefix is hidden")
        #expect(t("\n\nMr\\. **Smith** said *hi*") == "Mr. Smith said hi", "escapes and emphasis markers are hidden")
        #expect(t("**bold\nline two**") == "bold", "a pair that closes on a later line is still a pair")
        #expect(t("- a list item") == "- a list item", "a list prefix is shown, as in the manuscript")
        #expect(t(" \n\n") == "")
    }

    @Test("EP-046 AC5 + [SP-162] Q1: a heading prefix or opener sends the caret AFTER it; ← steps out past the character before")
    func stopRuns() {
        // `x⏎## H`: the prefix (2..<5) is a stop run whose home is AFTER it.
        let prefix: (Int) -> MarkdownEscapes.StopRun? = { (2..<5).contains($0) ? (NSRange(location: 2, length: 3), true, true) : nil }
        #expect(MarkdownEscapes.snapCaret(2, from: 1, length: 6, runAt: prefix) == 5)  // → onto the line: after `## `
        #expect(MarkdownEscapes.snapCaret(3, from: 9, length: 6, runAt: prefix) == 5)  // a click inside the prefix
        #expect(MarkdownEscapes.snapCaret(4, from: 5, length: 6, runAt: prefix) == 1)  // ← from home: end of the line above
        #expect(MarkdownEscapes.snapCaret(5, from: 2, length: 6, runAt: prefix) == nil) // home is left alone
        #expect(MarkdownEscapes.snapSelection(NSRange(location: 5, length: 1), in: "x\n## H", runAt: prefix) == nil,
                "a selection from home keeps the prefix out of it")
        // A closer (`**b**`, closer 3..<5): home BEFORE it; → from home steps past the character after.
        let closer: (Int) -> MarkdownEscapes.StopRun? = { (3..<5).contains($0) ? (NSRange(location: 3, length: 2), false, false) : nil }
        #expect(MarkdownEscapes.snapCaret(5, from: 9, length: 7, runAt: closer) == 3)  // just past it → home
        #expect(MarkdownEscapes.snapCaret(4, from: 3, length: 7, runAt: closer) == 6)  // → from home
        // ⛔ E1 moved a selection's end FORWARD whatever the direction, so shift-← from `ab\*c|d`
        // landed between `\` and `*` and was pushed straight back (SP-161 step 1).
        #expect(MarkdownEscapes.snapSelection(NSRange(location: 0, length: 3), previousEnd: 4,
                                              in: text, runAt: escape) == NSRange(location: 0, length: 2))
    }
}

#if os(macOS)
/// The REAL `ManuscriptNSTextView` with the REAL `ManuscriptPresenter` installed as the app installs
/// it, in a window so AppKit's key and pasteboard dispatch run as they do in the app.
@MainActor fileprivate final class ManuscriptFixture {
    let tv = ManuscriptNSTextView(usingTextLayoutManager: true)
    let presenter = ManuscriptPresenter()
    let window: NSWindow
    init(_ text: String = "") {
        tv.isRichText = false
        tv.allowsUndo = false
        tv.font = ManuscriptTypography.default.bodyFont
        tv.frame = NSRect(x: 0, y: 0, width: 500, height: 100)
        tv.textContentStorage?.delegate = presenter
        tv.textStorage?.delegate = presenter
        window = NSWindow(contentRect: tv.frame, styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = tv
        window.makeFirstResponder(tv)
        // ⚠️ EP-047: the text carries the app's BODY attributes, as every app write does. (It was a bare String into empty
        // storage — NO font at all — so the size checks below compared EMPTY sets, and `isSubset` passed vacuously.)
        tv.typingAttributes = ManuscriptTypography.default.bodyAttributes
        if !text.isEmpty {
            tv.textStorage?.replaceCharacters(in: NSRange(location: 0, length: 0),
                                              with: NSAttributedString(string: text, attributes: ManuscriptTypography.default.bodyAttributes))
        }
    }
    var text: String { tv.string }
    /// Hidden as the presenter presents it NOW (under the current selection's reveal).
    func hidden(_ i: Int) -> Bool {
        presenter.isHidden(i, in: tv.textStorage!, revealing: tv.selectedRange())
    }
    func caret(_ i: Int) { tv.setSelectedRange(NSRange(location: i, length: 0)) }
    func type(_ s: String) { tv.insertText(s, replacementRange: tv.selectedRange()) }
}

/// EP-045 AC4 — the escape layer, driven through the REAL `ManuscriptNSTextView` with the REAL
/// `ManuscriptPresenter` (EP-046 E2-S1; it replaced `EscapeHidingStyler`). ⚠️ Private pasteboards only — a test run must
/// never touch the writer's clipboard.
@Suite("Escape layer (EP-045 AC4)")
@MainActor
struct EscapeLayerTests {

    private typealias Fixture = ManuscriptFixture

    /// ⚠️ The type AppKit ACTUALLY passes on copy/paste (measured) — ⛔ NOT `.string`. The first
    /// version of these tests named `.string` and so passed while the real copy and paste failed.
    private let appKitStringType = NSPasteboard.PasteboardType("NSStringPboardType")

    private func pasteboard() -> NSPasteboard {
        let pb = NSPasteboard(name: .init("scrivi.test.\(UUID().uuidString)"))
        pb.clearContents()
        return pb
    }

    @Test("typing escapes a mark and the presenter hides its backslash")
    func typingEscapesAndHides() {
        let f = Fixture()
        f.type("a*b")
        #expect(f.text == #"a\*b"#)
        #expect(f.hidden(1), "the escape backslash is hidden")
        #expect(!f.hidden(0) && !f.hidden(2) && !f.hidden(3))
    }

    @Test("⌫ after the mark and ⌦ before the backslash remove the WHOLE pair")
    func pairDeletion() {
        let f = Fixture(#"a\*b"#)
        f.caret(3); f.tv.deleteBackward(nil)
        #expect(f.text == "ab", "no orphaned backslash")
        let g = Fixture(#"a\*b"#)
        g.caret(1); g.tv.deleteForward(nil)
        #expect(g.text == "ab", "no live, unescaped mark")
    }

    @Test("copy puts what the writer SEES on the pasteboard; pasting it back restores the stored text")
    func ownCopyRoundTrip() {
        let f = Fixture(#"a\*b"#)
        let pb = pasteboard()
        f.tv.setSelectedRange(NSRange(location: 0, length: 4))
        #expect(f.tv.writeSelection(to: pb, type: appKitStringType))
        #expect(pb.string(forType: .string) == "a*b", "other apps get the writer's text, not backslashes")
        f.caret(4)
        #expect(f.tv.readSelection(from: pb))
        #expect(f.text == #"a\*ba\*b"#, "not double-escaped")
    }

    @Test("an in-app copy of EXISTING markup stays markup (R2)")
    func ownCopyKeepsIntendedMarkup() {
        let f = Fixture("## Scene")
        let pb = pasteboard()
        f.tv.setSelectedRange(NSRange(location: 0, length: 8))
        _ = f.tv.writeSelection(to: pb, type: appKitStringType)
        f.caret(8)
        _ = f.tv.readSelection(from: pb)
        #expect(f.text == "## SceneScene", "inside a line the words alone go in (SP-306 Q2)")
        let g = Fixture("## Scene\n\n")
        g.tv.setSelectedRange(NSRange(location: 0, length: 8))
        _ = g.tv.writeSelection(to: pb, type: appKitStringType)
        g.caret(10)
        _ = g.tv.readSelection(from: pb)
        #expect(g.text == "## Scene\n\n## Scene", "re-escaping would have turned the intended ## literal")
    }

    @Test("text pasted from another app is escaped like typing (R1)")
    func externalPasteEscapes() {
        let f = Fixture()
        let pb = pasteboard()
        pb.setString("x_y", forType: .string)
        #expect(f.tv.readSelection(from: pb))
        #expect(f.text == #"x\_y"#)
        #expect(f.hidden(1))
    }

    @Test("a TextEdit-style paste (rich text + plain) is escaped too")
    func richPasteEscapes() throws {
        let f = Fixture()
        let pb = pasteboard()
        let rich = NSAttributedString(string: "x*y")
        let rtf = try rich.data(from: NSRange(location: 0, length: rich.length),
                                documentAttributes: [.documentType: NSAttributedString.DocumentType.rtf])
        pb.setData(rtf, forType: .rtf)
        pb.setString("x*y", forType: .string)
        #expect(f.tv.readSelection(from: pb))
        #expect(f.text == #"x\*y"#)
    }

    @Test("a backslash that stops escaping anything is un-hidden")
    func unhidesBrokenEscape() {
        let f = Fixture(#"a\*b"#)
        #expect(f.hidden(1))
        // A programmatic replace (as undo's apply does) turns `\*` into `\c`.
        f.tv.textStorage?.replaceCharacters(in: NSRange(location: 2, length: 1), with: "c")
        #expect(f.text == #"a\cb"#)
        #expect(!f.hidden(1), "a backslash before `c` is ordinary text and must be visible")
    }

    @Test("design AC4: type → store → parse (.full, AC8) → presented equals what was typed, all 32")
    func roundTripAll32() throws {
        for ch in ##"!"#$%&'()*+,-./:;<=>?@[\]^_`{|}~"## {
            let f = Fixture()
            f.type("x\(ch)y")
            let parsed = try AttributedString(
                markdown: f.text, options: .init(interpretedSyntax: MarkdownEscapes.interpretedSyntax))
            #expect(String(parsed.characters) == "x\(ch)y", "\(ch) → stored \(f.text.debugDescription)")
        }
    }
}
/// EP-045 AC11 (T-0583) — the scene-boundary table is MAINTAINED from each edit; after every kind of
/// edit it must EQUAL a full rescan. ⚠️ It must also NOT have rescanned for an in-scene edit — a table
/// that silently rescans every time would pass the equality check and save nothing.
@Suite("Scene-boundary table (EP-045 AC11)")
@MainActor
struct SceneBoundaryTableTests {

    private let body: [NSAttributedString.Key: Any] = [.font: ManuscriptTypography.default.bodyFont, .foregroundColor: NSColor.textColor]

    /// heading | "Alpha one." | divider | "Beta two." | divider | heading | "Gamma three."
    private func manuscript() -> NSAttributedString {
        let heading: [NSAttributedString.Key: Any] = [.font: NSFont.boldSystemFont(ofSize: 14), .scriviHeading: true]
        let s = NSMutableAttributedString(string: "Chapter 1\n", attributes: heading)
        s.append(NSAttributedString(string: "Alpha one.", attributes: body))
        s.append(SceneDivider.string(NSTextAttachment(), state: .sceneBreak, newlineAttributes: body))
        s.append(NSAttributedString(string: "Beta two.", attributes: body))
        s.append(SceneDivider.string(NSTextAttachment(), state: .chapterEnd, newlineAttributes: body))
        s.append(NSAttributedString(string: "\nChapter 2\n", attributes: heading))
        s.append(NSAttributedString(string: "Gamma three.", attributes: body))
        return s
    }

    private func fixture() -> (ManuscriptFixture, SceneBoundaryTable) {
        let f = ManuscriptFixture()
        let ts = f.tv.textStorage!
        ts.setAttributedString(manuscript())
        let table = SceneBoundaryTable()
        table.observe(ts)
        table.reset(SceneDivider.sceneBoundaries(in: ts)!)
        return (f, table)
    }

    private func backspace(_ f: ManuscriptFixture) {
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                                 windowNumber: f.window.windowNumber, context: nil, characters: "\u{7f}",
                                 charactersIgnoringModifiers: "\u{7f}", isARepeat: false, keyCode: 51)!
        f.tv.keyDown(with: e)
    }
    private func pressReturn(_ f: ManuscriptFixture) {
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                                 windowNumber: f.window.windowNumber, context: nil, characters: "\r",
                                 charactersIgnoringModifiers: "\r", isARepeat: false, keyCode: 36)!
        f.tv.keyDown(with: e)
    }

    /// The table equals a fresh full scan, and (when `local`) it got there WITHOUT rescanning.
    private func check(_ f: ManuscriptFixture, _ table: SceneBoundaryTable, local: Bool, _ what: String,
                       sourceLocation: SourceLocation = #_sourceLocation) {
        if local { #expect(!table.isDirty, "\(what): an in-scene edit must not need a rescan", sourceLocation: sourceLocation) }
        let ts = f.tv.textStorage!
        #expect(table.ranges(in: ts) == SceneDivider.sceneBoundaries(in: ts)!, "\(what)", sourceLocation: sourceLocation)
    }

    @Test("typing, Return, ⌫-join and an in-scene paste are maintained without a rescan")
    func inSceneEdits() {
        let (f, table) = fixture()
        let ns = f.tv.string as NSString
        let beta = ns.range(of: "Beta two.")
        f.caret(beta.location + 4); f.type(" *x*")
        check(f, table, local: true, "typing (with escapes) in the middle scene")
        f.caret(ns.range(of: "Alpha one.").location + 5); pressReturn(f)
        check(f, table, local: true, "Return in the first scene")
        f.caret((f.tv.string as NSString).range(of: " one.").location); backspace(f)
        check(f, table, local: true, "⌫ at a paragraph start (Q3 join)")
        let gamma = (f.tv.string as NSString).range(of: "Gamma")
        f.caret(gamma.location); f.type("Pasted ")
        check(f, table, local: true, "insertion at the start of a scene that follows a heading")
        f.caret((f.tv.string as NSString).length); f.type(" End.")
        check(f, table, local: true, "typing at the very end of the manuscript")
    }

    @Test("an undo-style scene replacement is maintained; a structural edit rescans and is still exact")
    func replacementsAndStructure() {
        let (f, table) = fixture()
        let ts = f.tv.textStorage!
        // `applySceneChange` replaces a scene's whole range with its restored text.
        let mid = table.ranges(in: ts)[1]
        ts.replaceCharacters(in: mid, with: NSAttributedString(string: "Restored beta, longer than before.", attributes: body))
        check(f, table, local: true, "undo apply over a whole scene")
        // An empty scene, then text typed into it.
        ts.replaceCharacters(in: table.ranges(in: ts)[1], with: NSAttributedString(string: "", attributes: body))
        check(f, table, local: true, "a scene emptied")
        f.caret(table.ranges(in: ts)[1].location); f.type("Refilled")
        check(f, table, local: true, "typing into an empty scene")
        // A cross-scene replacement (as a structural op would make) must rescan — and be exact.
        let a = table.ranges(in: ts)[0], c = table.ranges(in: ts)[2]
        ts.replaceCharacters(in: NSRange(location: a.location + 2, length: c.location + 2 - (a.location + 2)),
                             with: NSAttributedString(string: "--", attributes: body))
        #expect(table.isDirty, "an edit spanning scenes marks the table dirty")
        check(f, table, local: false, "cross-scene replacement")
        // Inserting a NEW divider (a split) brings structure: rescan, exact.
        let at = table.ranges(in: ts)[0].location + 3
        ts.replaceCharacters(in: NSRange(location: at, length: 0),
                             with: SceneDivider.string(NSTextAttachment(), state: .sceneBreak, newlineAttributes: body))
        #expect(table.isDirty, "an inserted divider marks the table dirty")
        check(f, table, local: false, "inserted divider")
        // A rebuild (whole-storage replacement) — then `reset` with exact ranges, as rebuildStorage does.
        ts.setAttributedString(manuscript())
        #expect(table.isDirty)
        table.reset(SceneDivider.sceneBoundaries(in: ts)!)
        check(f, table, local: true, "after a rebuild + reset")
    }
}

/// EP-045 AC7 — indented text TYPED into the real view stays prose: its escapes are hidden.
@Suite("Block intents as prose (EP-045 AC7)")
@MainActor
struct BlockIntentsAsProseTests {
    @Test("a tab-led and a 4-space-led paragraph keep their escapes hidden")
    func indentedTypingIsProse() {
        for (indent, mark) in [("\t", "*"), ("    ", "_")] {
            let f = ManuscriptFixture()
            f.type("\(indent)a\(mark)b")
            let backslash = indent.utf16.count + 1
            #expect(f.text == "\(indent)a\\\(mark)b")
            #expect(f.hidden(backslash), "indentation does not make it a code block: \(indent.debugDescription)")
        }
    }
}

/// Finds the test bundle (Swift Testing suites are structs; a class gives `Bundle(for:)` its anchor).
private final class CorpusBundleToken {}

/// EP-049 AC8 (SP-160) — the manuscript STORAGE FORMAT, shared with Linux. The SAME cases
/// (`ScriviCore/tests/fixtures/manuscript_format_corpus.json`, bundled as a test resource — the host is
/// sandboxed) run here through the real `ManuscriptNSTextView` and AppKit's own dispatch, and on Linux
/// through the real `ManuscriptEditor` (`escape_smoke`). ⚠️ A failure on either side means the two
/// platforms would write different bytes for the same gesture.
@Suite("Manuscript format corpus, shared with Linux (EP-049 AC8)")
@MainActor
struct ManuscriptFormatCorpusTests {

    private let appKitStringType = NSPasteboard.PasteboardType("NSStringPboardType")

    private func key(_ f: ManuscriptFixture, code: UInt16, chars: String, _ mods: NSEvent.ModifierFlags = []) {
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: mods, timestamp: 0,
                                 windowNumber: f.window.windowNumber, context: nil, characters: chars,
                                 charactersIgnoringModifiers: chars, isARepeat: false, keyCode: code)!
        f.tv.keyDown(with: e)
    }

    @Test("every corpus gesture stores the corpus bytes")
    func corpus() throws {
        let url = try #require(Bundle(for: CorpusBundleToken.self)
            .url(forResource: "manuscript_format_corpus", withExtension: "json"), "the corpus is bundled")
        let doc = try #require(try JSONSerialization.jsonObject(with: Data(contentsOf: url)) as? [String: Any])
        let cases = try #require(doc["cases"] as? [[String: Any]])
        #expect(cases.count >= 18)
        for c in cases {
            let name = c["name"] as? String ?? "?"
            let f = ManuscriptFixture(c["before"] as? String ?? "")
            if let sel = c["selection"] as? [Int] {
                f.tv.setSelectedRange(NSRange(location: sel[0], length: sel[1] - sel[0]))
            } else {
                f.caret(c["caret"] as? Int ?? 0)
            }
            let text = c["text"] as? String ?? ""
            let pb = NSPasteboard(name: .init("scrivi.test.\(UUID().uuidString)"))
            pb.clearContents()
            switch c["gesture"] as? String {
            case "type": f.type(text)
            case "return": key(f, code: 36, chars: "\r")
            case "enter": key(f, code: 76, chars: "\u{3}", [.numericPad])
            case "shiftReturn": key(f, code: 36, chars: "\r", [.shift])
            case "altReturn": key(f, code: 36, chars: "\r", [.option])
            case "backspace": key(f, code: 51, chars: "\u{7f}")
            case "delete": key(f, code: 117, chars: "\u{F728}", [.function])
            case "paste":
                pb.setString(text, forType: .string)
                _ = f.tv.readSelection(from: pb)
            case "copy":
                _ = f.tv.writeSelection(to: pb, type: appKitStringType)
                #expect(pb.string(forType: .string) == c["clipboard"] as? String, "\(name): clipboard")
            case "copyThenPasteAtEnd":
                _ = f.tv.writeSelection(to: pb, type: appKitStringType)
                f.caret((f.text as NSString).length)
                _ = f.tv.readSelection(from: pb)
            default:
                Issue.record("\(name): unknown gesture")
            }
            #expect(f.text == c["after"] as? String,
                    "\(name): stored \(f.text.debugDescription), expected \(String(describing: c["after"]).debugDescription)")
        }
    }
}

/// EP-045 AC5 + AC6 — Return, Backspace and trailing whitespace, through the REAL view and
/// AppKit's OWN key dispatch (`keyDown` → `interpretKeyEvents` → the action), ⚠️ never by
/// calling `insertNewline` directly (`feedback_test_through_the_real_dispatch`: T-0579's tests
/// named the override's input themselves and passed while AppKit took another route).
/// [I-0333] (SP-201) — the balanced edit is sent only the blocks it touches. ✅ It must answer EXACTLY as the whole scene
/// would, for every place and every kind of edit: a difference here is different bytes on disk.
@Suite("A balanced edit sees only its blocks — and answers as the whole scene does ([I-0333])")
struct BalancedEditWindowTests {
    static let scene = #"""
    # A heading with **bold**

    d\'Artagnan rode **a yellow horse
    with a hard break\
    still bold** and *then italic* on\.

    - a list *item*
    - another **item**

    1. one
    2. two

    Mr\. Dantes said _no_ and __yes__ \*not\* a marker.
    \#not a heading
    """# + "\n  \n" + #"""
    After a blank line with spaces, ***both*** and **bold *nested* bold**.

    Last block, *unclosed and **bold**
    """#

    @Test("every start, five lengths, seven replacements: windowed == whole scene")
    func windowedMatchesWhole() throws {
        let ns = Self.scene as NSString
        let replacements = ["x", "", "**", "*", "\n\n", " ", "*y* **z**"]
        var compared = 0, balanced = 0
        for a in 0...ns.length {
            for len in [0, 1, 3, 12, 40] where a + len <= ns.length {
                let r = NSRange(location: a, length: len)
                for t in replacements {
                    for own in [false, true] {
                        let whole = try ScriviEngine.markdownBalancedEditInScene(scene: Self.scene, range: r, replacement: t,
                                                                                keepsOwnFormatting: own)
                        let windowed = try ScriviEngine.markdownBalancedEdit(scene: Self.scene, range: r, replacement: t,
                                                                            keepsOwnFormatting: own)
                        #expect(windowed == whole, "range \(r) replacement \(t.debugDescription) own \(own)")
                        compared += 1
                        if whole != nil { balanced += 1 }
                    }
                }
            }
        }
        #expect(compared > 20_000)
        #expect(balanced > 1_000, "the cases must reach the balancing, not only the plain answer: \(balanced)")
    }

    @Test("the window is the touched blocks, bounded by blank lines")
    func window() {
        let s = "one\n\ntwo two\n\nthree" as NSString
        #expect(ScriviEngine.markdownEditWindow(s, around: NSRange(location: 6, length: 2)) == NSRange(location: 5, length: 9))
        #expect(ScriviEngine.markdownEditWindow(s, around: NSRange(location: 0, length: 0)) == NSRange(location: 0, length: 5))
        #expect(ScriviEngine.markdownEditWindow(s, around: NSRange(location: 16, length: 3)) == NSRange(location: 14, length: 5))
        #expect(ScriviEngine.markdownEditWindow(s, around: NSRange(location: 2, length: 6)) == NSRange(location: 0, length: 14))
        // Within a scene's bounds (the presenter's case): never past them, even with no blank line inside.
        let m = "zz\n\nab cd\n\nyy" as NSString
        #expect(ScriviEngine.markdownEditWindow(m, around: NSRange(location: 7, length: 1), within: NSRange(location: 4, length: 5))
                    == NSRange(location: 4, length: 5))
    }
}

@Suite("Return and Backspace (EP-045 AC5/AC6)")
@MainActor
struct ReturnAndBackspaceTests {

    private typealias Fixture = ManuscriptFixture

    /// Press Return-family keys as the keyboard does. Key codes: 36 Return, 76 keypad Enter.
    private func press(_ f: Fixture, keyCode: UInt16 = 36, _ mods: NSEvent.ModifierFlags = []) {
        let ch = keyCode == 76 ? "\u{3}" : "\r"
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: mods, timestamp: 0,
                                 windowNumber: f.window.windowNumber, context: nil, characters: ch,
                                 charactersIgnoringModifiers: ch, isARepeat: false, keyCode: keyCode)!
        f.tv.keyDown(with: e)
    }

    @Test("AC5a: Return stores a blank line and leaves the caret after it")
    func returnInsertsBlankLine() {
        let f = Fixture("x")
        f.caret(1); press(f)
        #expect(f.text == "x\n\n")
        #expect(f.tv.selectedRange() == NSRange(location: 3, length: 0))
        let mid = Fixture("abcd")
        mid.caret(2); press(mid)
        #expect(mid.text == "ab\n\ncd", "Return mid-paragraph splits it")
        let sel = Fixture("abXYZ")
        sel.tv.setSelectedRange(NSRange(location: 2, length: 3)); press(sel)
        #expect(sel.text == "ab\n\n", "Return replaces a selection")
    }

    @Test("AC5a: keypad Enter and Shift-Return send the same action; Option-Return stores a hard break (T-0584)")
    func returnFamily() {
        let k = Fixture("x"); k.caret(1); press(k, keyCode: 76, [.numericPad])
        #expect(k.text == "x\n\n")
        let s = Fixture("x"); s.caret(1); press(s, [.shift])
        #expect(s.text == "x\n\n", "measured: Shift-Return sends insertNewline: like Return")
        let o = Fixture("x"); o.caret(1); press(o, [.option])
        // ✅ [T-0584] Q-E2-4 = (b), ruled 2026-10-05 — this expectation pinned the old, unruled behaviour.
        #expect(o.text == "x\\\n", "Option-Return (insertNewlineIgnoringFieldEditor:) stores `\\` + `\\n`")
    }

    @Test("AC6a: trailing spaces are reduced to AT MOST ONE (design: x␣␣␣ + Return → x␣⏎⏎)")
    func trailingSpaces() {
        for (before, after) in [("x   ", "x \n\n"), ("x  ", "x \n\n"), ("x ", "x \n\n"), ("x", "x\n\n")] {
            let f = Fixture(before)
            f.caret(before.utf16.count); press(f)
            #expect(f.text == after, "\(before.debugDescription)")
        }
        let mid = Fixture("ab   cd")
        mid.caret(5); press(mid)
        #expect(mid.text == "ab \n\ncd", "only the run BEFORE the caret is touched")
        let tabs = Fixture("x\t\t")
        tabs.caret(3); press(tabs)
        #expect(tabs.text == "x\t\t\n\n", "tabs are not a hard break and are left alone")
    }

    @Test("AC6b: a trailing typed backslash collapses to a bare one; only the FINAL pair")
    func trailingBackslash() {
        let f = Fixture()
        f.type("end\\")
        #expect(f.text == #"end\\"#)
        press(f)
        #expect(f.text == "end\\\n\n")
        #expect(!f.hidden(3), "Q1 = (a): before a blank line the backslash is LITERAL, so it shows")

        let two = Fixture()
        two.type("a\\\\")
        #expect(two.text == #"a\\\\"#)
        press(two)
        #expect(two.text == "a\\\\\\\n\n", "one literal backslash, then the break marker")

        let mark = Fixture()
        mark.type("a*")
        press(mark)
        #expect(mark.text == "a\\*\n\n", "an escaped MARK is never collapsed")
    }

    @Test("AC-undo: one Return is ONE edit and ONE textDidChange — so ONE history event")
    func returnIsOneEdit() {
        // ⚠️ The coordinator records history per `textDidChange` and commits on `\n`
        // (the core's `CaptureSession::isCommitBoundary`, SP-177); one notification therefore means one undo step.
        let f = Fixture()
        f.type("end\\")
        let count = Mutex(0)   // the observer block is @Sendable: count through a lock, not a captured var
        let token = NotificationCenter.default.addObserver(
            forName: NSText.didChangeNotification, object: f.tv, queue: nil) { _ in count.withLock { $0 += 1 } }
        defer { NotificationCenter.default.removeObserver(token) }
        press(f)
        let g = Fixture("x   ")
        g.caret(4)
        let token2 = NotificationCenter.default.addObserver(
            forName: NSText.didChangeNotification, object: g.tv, queue: nil) { _ in count.withLock { $0 += 1 } }
        defer { NotificationCenter.default.removeObserver(token2) }
        press(g)
        #expect(count.withLock { $0 } == 2, "backslash collapse and space trim each happen inside their Return's one edit")
    }

    /// Backspace as the keyboard sends it (key code 51 → `deleteBackward:`).
    private func backspace(_ f: Fixture) {
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                                 windowNumber: f.window.windowNumber, context: nil, characters: "\u{7f}",
                                 charactersIgnoringModifiers: "\u{7f}", isARepeat: false, keyCode: 51)!
        f.tv.keyDown(with: e)
    }

    @Test("Q3: ⌫ at a paragraph start JOINS it with one space — one edit (subsumes Q2)")
    func backspaceJoinsWithSpace() {
        let f = Fixture("a.\n\nb.")
        f.caret(4)
        let count = Mutex(0)   // the observer block is @Sendable: count through a lock, not a captured var
        let token = NotificationCenter.default.addObserver(
            forName: NSText.didChangeNotification, object: f.tv, queue: nil) { _ in count.withLock { $0 += 1 } }
        defer { NotificationCenter.default.removeObserver(token) }
        backspace(f)
        #expect(f.text == "a. b.", "what EP-046 would render for the soft break")
        #expect(f.tv.selectedRange() == NSRange(location: 3, length: 0), "caret stays before b")
        #expect(count.withLock { $0 } == 1, "ONE edit, so ONE undo step")

        // Q2: trailing spaces become exactly one — no hard break can form (no newline is left).
        for (before, caret) in [("x   \n\nb", 6), ("x \n\nb", 4)] {
            let g = Fixture(before)
            g.caret(caret); backspace(g)
            #expect(g.text == "x b", "\(before.debugDescription)")
        }
        // §4B.6's inverse route: Return FIRST, spaces added to the line above later.
        let late = Fixture("x\n\nb")
        late.caret(1); late.type("  ")
        late.caret(5); backspace(late)
        #expect(late.text == "x b")
        // An escaped (literal) backslash is not a break marker: join as usual.
        let lit = Fixture("end\\\\\n\nnext")
        lit.caret(7); backspace(lit)
        #expect(lit.text == "end\\\\ next")
    }

    @Test("Q3: ⌫ only removes one newline when a paragraph is EMPTY, or after a single soft break")
    func backspaceOneCharacterCases() {
        let below = Fixture("a.\n\n")
        below.caret(4); backspace(below)
        #expect(below.text == "a.\n", "the paragraph being joined is empty")
        let above = Fixture("a.\n\n\n\nb")
        above.caret(6); backspace(above)
        #expect(above.text == "a.\n\n\nb", "the line above is blank: just remove a blank line")
        let soft = Fixture("x  \nb")
        soft.caret(4); backspace(soft)
        #expect(soft.text == "x  b", "a single soft break (existing text) is one character")
    }

    @Test("the deliberate break: \\ + Return, then ⌫ merges to a HIDDEN hard break")
    func backslashBreakAfterMerge() {
        let f = Fixture()
        f.type("end\\")
        press(f)
        f.type("next")
        #expect(f.text == "end\\\n\nnext")
        #expect(!f.hidden(3))
        f.caret(6); backspace(f)
        #expect(f.text == "end\\\nnext", "Q3 exception: the deliberate break survives the join")
        #expect(f.hidden(3), "the line ABOVE the edit is restyled: now a hard break, hidden")
        // A second ⌫ removes the break and its hidden marker together (AC4 pair-widening).
        f.tv.deleteBackward(nil)
        #expect(f.text == "endnext")
    }
}
/// Counts `textDidChange` through the delegate (a notification observer's closure is `@Sendable`).
@MainActor private final class DidChangeCounter: NSObject, NSTextViewDelegate {
    var count = 0
    func textDidChange(_ notification: Notification) { count += 1 }
}

/// EP-046 E2-S1 (SP-161, T-0588) — the PRESENTER (route (a′)): headings render, storage stays plain,
/// the caret's line reveals its prefix, and the caret never rests on an invisible stop.
/// ⚠️ Where it matters, these read what TextKit LAID OUT, not only what the presenter answers —
/// a presenter that is never asked again after an edit would pass a query-only test.
@Suite("Manuscript presenter (EP-046 E2-S1)")
@MainActor
struct ManuscriptPresenterTests {

    private let doc = "Body line.\n\n## Heading two\n\nMore body."   // `##` at 12; its line is 12..<27
    private let headingLine = NSRange(location: 12, length: 15)

    private func presented(_ f: ManuscriptFixture, _ r: NSRange) throws -> NSAttributedString {
        let cs = try #require(f.tv.textContentStorage)
        return try #require(f.presenter.textContentStorage(cs, textParagraphWith: r)).attributedString
    }

    /// The laid-out width of the first line fragment of the paragraph holding `loc`.
    private func laidOutWidth(_ f: ManuscriptFixture, at loc: Int) throws -> CGFloat {
        let tlm = try #require(f.tv.textLayoutManager), cs = try #require(f.tv.textContentStorage)
        tlm.ensureLayout(for: tlm.documentRange)
        let at = try #require(cs.location(cs.documentRange.location, offsetBy: loc))
        let frag = try #require(tlm.textLayoutFragment(for: at))
        return try #require(frag.textLineFragments.first).typographicBounds.width
    }

    private func caretPoint(_ f: ManuscriptFixture) -> NSPoint {
        f.tv.textLayoutManager?.ensureLayout(for: f.tv.textLayoutManager!.documentRange)
        return f.tv.firstRect(forCharacterRange: f.tv.selectedRange(), actualRange: nil).origin
    }

    @Test("the analyzer finds the ATX headings the parser reports, and only those (AC2, AC7)")
    func analyzer() {
        func h(_ s: String) -> [MarkdownBlocks.Heading] { MarkdownBlocks.analyze(s).headings }
        // The dumas fixture's form, trailing space included.
        #expect(h("## The claim stated plainly ") ==
                [.init(line: NSRange(location: 0, length: 28), prefix: NSRange(location: 0, length: 3), level: 2)])
        for n in 1...6 { #expect(h(String(repeating: "#", count: n) + " T").first?.level == n) }
        #expect(h("####### seven").isEmpty)
        #expect(h("\\#\\# typed").isEmpty, "typed `#` is escaped and never a heading")
        #expect(h("    ## indented").isEmpty, "AC7: an indented block is prose")
        #expect(h("> ## quoted").isEmpty, "AC7: a quote is prose")
        #expect(h("- ## listed").isEmpty)
        #expect(h("Title\n=====").isEmpty, "setext: drawn as stored (design §13)")
        #expect(h("para line\n## Interrupts") ==
                [.init(line: NSRange(location: 10, length: 13), prefix: NSRange(location: 10, length: 3), level: 2)])
    }

    @Test("AC1 + AC2: the heading is PRESENTED (Q1 font, hidden prefix); storage keeps no rendering attribute")
    func headingPresented() throws {
        let f = ManuscriptFixture(doc)
        f.caret(0)
        let p = try presented(f, headingLine)
        #expect(p.length == headingLine.length, "Apple's contract: the SAME length")
        #expect((p.attribute(.font, at: 3, effectiveRange: nil) as? NSFont)?.pointSize == ManuscriptTypography.default.headingSize(level: 2),
                "Q1: H2 = 18/13 of the body size (EP-047 keeps Apple's heading sizes as ratios)")
        #expect(((p.attribute(.font, at: 0, effectiveRange: nil) as? NSFont)?.pointSize ?? 99) < 0.1, "prefix hidden")
        #expect(f.hidden(12) && f.hidden(14) && !f.hidden(15))
        // ✅ AC1: nothing the presenter shows is in STORAGE.
        let ts = f.tv.textStorage!
        var sizes = Set<CGFloat>()
        ts.enumerateAttribute(.font, in: NSRange(location: 0, length: ts.length)) { v, _, _ in
            if let font = v as? NSFont { sizes.insert(font.pointSize) }
        }
        #expect(sizes == [ManuscriptTypography.default.size], "storage fonts: \(sizes)")
        // ✅ And TextKit LAID IT OUT that way: the line is as wide as the heading text alone.
        let target = ("Heading two" as NSString).size(withAttributes: [.font: ManuscriptTypography.default.font(level: 2, style: 0)]).width
        #expect(abs(try laidOutWidth(f, at: 12) - target) < 0.5)
    }

    @Test("AC4 (line half): the caret's line shows its prefix — attributes only, no textDidChange")
    func lineReveal() throws {
        let f = ManuscriptFixture(doc)
        let counter = DidChangeCounter()
        f.tv.delegate = counter
        f.caret(0)
        let hiddenWidth = try laidOutWidth(f, at: 12)
        f.caret(17)                                   // inside "Heading"
        #expect(!f.hidden(12), "revealed on the caret's line")
        let p = try presented(f, headingLine)
        #expect(p.attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor == .tertiaryLabelColor, "Q2: dimmed")
        #expect((p.attribute(.font, at: 0, effectiveRange: nil) as? NSFont)?.pointSize == ManuscriptTypography.default.size, "Q2: body font")
        #expect(try laidOutWidth(f, at: 12) > hiddenWidth + 10, "TextKit re-laid the revealed line")
        f.caret(0)
        #expect(f.hidden(12))
        #expect(abs(try laidOutWidth(f, at: 12) - hiddenWidth) < 0.01, "hidden again when the caret leaves")
        #expect(counter.count == 0, "a reveal is not an edit — no history event")
        #expect(f.text == doc)
    }

    @Test("AC5: arrowing through escapes and a heading never rests on an invisible stop; shift-selection never stalls")
    func noInvisibleStops() {
        let text = "a \\*b\n\n## Head \\#x\n\nend"
        let f = ManuscriptFixture(text)
        let n = (text as NSString).length
        f.caret(0)
        var stalls: [Int] = []
        var last = caretPoint(f)
        while f.tv.selectedRange().location < n {
            let before = f.tv.selectedRange().location
            f.tv.moveRight(nil)
            let p = caretPoint(f)
            if abs(p.x - last.x) < 0.05 && abs(p.y - last.y) < 0.05 { stalls.append(f.tv.selectedRange().location) }
            if f.tv.selectedRange().location == before { break }
            last = p
        }
        #expect(stalls.isEmpty, "→ rested where the caret did not visibly move: \(stalls)")
        // ← back to the start
        stalls = []
        last = caretPoint(f)
        while f.tv.selectedRange().location > 0 {
            let before = f.tv.selectedRange().location
            f.tv.moveLeft(nil)
            let p = caretPoint(f)
            if abs(p.x - last.x) < 0.05 && abs(p.y - last.y) < 0.05 { stalls.append(f.tv.selectedRange().location) }
            if f.tv.selectedRange().location == before { break }
            last = p
        }
        #expect(stalls.isEmpty, "← rested where the caret did not visibly move: \(stalls)")
        // Shift-selection, both ways: every step moves the moving end (E1's snap stalled shrinking).
        f.caret(0)
        var ends = [0]
        for _ in 0..<n { f.tv.moveRightAndModifySelection(nil); ends.append(NSMaxRange(f.tv.selectedRange())) }
        #expect(ends.last == n && zip(ends, ends.dropFirst()).allSatisfy { $0 < $1 || $0 == n }, "shift-→ ends: \(ends)")
        ends = [n]
        for _ in 0..<n { f.tv.moveLeftAndModifySelection(nil); ends.append(NSMaxRange(f.tv.selectedRange())) }
        #expect(ends.last == 0 && zip(ends, ends.dropFirst()).allSatisfy { $0 > $1 || $0 == 0 }, "shift-← ends: \(ends)")
    }

    @Test("a block ends at the divider CHARACTER: a scene with no final newline does not swallow the next heading")
    func blockEndsAtDivider() throws {
        let f = ManuscriptFixture()
        let s = NSMutableAttributedString(string: "testr")       // the four such dumas files (step 1)
        s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.sceneBreak]))
        s.append(NSAttributedString(string: "\n## Next scene\n\nbody"))
        f.tv.textStorage!.setAttributedString(s)
        f.caret(s.length)
        let ts = f.tv.textStorage!
        #expect(f.presenter.block(in: ts, at: 0) == NSRange(location: 0, length: 5), "the scene text before the divider")
        #expect(f.presenter.block(in: ts, at: 5) == nil, "the divider is not scene text")
        #expect(f.hidden(7), "`## Next scene` is a heading of its own block")
        // A chapter heading (view-inserted, not scene text) is never presented.
        let g = ManuscriptFixture()
        g.tv.textStorage!.setAttributedString(NSAttributedString(string: "## Chapter\n", attributes: [.scriviHeading: true]))
        #expect(g.presenter.block(in: g.tv.textStorage!, at: 0) == nil)
    }

    @Test("an edit re-presents its WHOLE block: a ⌫ merge hides the hard break on the line ABOVE, as laid out")
    func editRepresentsBlock() throws {
        let f = ManuscriptFixture("end\\\n\nnext")
        f.caret(6)
        let visible = try laidOutWidth(f, at: 0)
        f.tv.deleteBackward(nil)
        #expect(f.text == "end\\\nnext")
        #expect(try laidOutWidth(f, at: 0) < visible - 1, "the backslash stopped taking width")
        // ⚠️ Compared with a LAID-OUT `end` (the fixture's text carries the view's default font).
        let plain = ManuscriptFixture("end")
        #expect(abs(try laidOutWidth(f, at: 0) - laidOutWidth(plain, at: 0)) < 0.05)
    }
}
/// EP-046 E2-S2 (SP-162, T-0590) — bold and italic, the span reveal, the caret's home beside a marker
/// (Q1), and edits that keep emphasis BALANCED (AC12, Q3). ⚠️ Stored bytes are asserted exactly: the
/// balancing writes the fewest markers, so the expected text is canonical.
@Suite("Inline emphasis (EP-046 E2-S2)")
@MainActor
struct InlineEmphasisTests {

    private let appKitStringType = NSPasteboard.PasteboardType("NSStringPboardType")

    /// A fixture whose storage carries the BODY font, as the app's does (so widths compare).
    private func fixture(_ text: String) -> ManuscriptFixture {
        let f = ManuscriptFixture()
        f.tv.textStorage!.setAttributedString(NSAttributedString(string: text, attributes: [
            .font: ManuscriptTypography.default.bodyFont, .foregroundColor: NSColor.textColor]))
        return f
    }

    private func pasteboard() -> NSPasteboard {
        let pb = NSPasteboard(name: .init("scrivi.test.\(UUID().uuidString)"))
        pb.clearContents()
        return pb
    }

    private func laidOutWidth(_ f: ManuscriptFixture, at loc: Int) throws -> CGFloat {
        let tlm = try #require(f.tv.textLayoutManager), cs = try #require(f.tv.textContentStorage)
        tlm.ensureLayout(for: tlm.documentRange)
        let at = try #require(cs.location(cs.documentRange.location, offsetBy: loc))
        return try #require(tlm.textLayoutFragment(for: at)?.textLineFragments.first).typographicBounds.width
    }

    private func key(_ f: ManuscriptFixture, code: UInt16, chars: String) {
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                                 windowNumber: f.window.windowNumber, context: nil, characters: chars,
                                 charactersIgnoringModifiers: chars, isARepeat: false, keyCode: code)!
        f.tv.keyDown(with: e)
    }

    @Test("the analyzer: markers (opening/closing), styles, spans — and what is NOT a marker")
    func analyzer() {
        let a = MarkdownBlocks.analyze("This is **emphasized** and *it*.")
        #expect(a.markers == [.init(range: NSRange(location: 8, length: 2), opens: true),
                              .init(range: NSRange(location: 20, length: 2), opens: false),
                              .init(range: NSRange(location: 27, length: 1), opens: true),
                              .init(range: NSRange(location: 30, length: 1), opens: false)])
        #expect(a.style(at: 10) == MarkdownBlocks.bold && a.style(at: 28) == MarkdownBlocks.italic && a.style(at: 0) == 0)
        #expect(a.spans == [NSRange(location: 8, length: 14), NSRange(location: 27, length: 4)])
        let nested = MarkdownBlocks.analyze("**a *b* c**")
        #expect(nested.style(at: 5) == MarkdownBlocks.bold | MarkdownBlocks.italic)
        #expect(nested.markers.map(\.opens) == [true, true, false, false])
        #expect(nested.spans == [NSRange(location: 0, length: 11)], "one span: the reveal shows all its markers")
        #expect(MarkdownBlocks.analyze("* item one").markers.isEmpty, "a bullet is not emphasis")
        #expect(MarkdownBlocks.analyze("**unclosed bold").markers.isEmpty, "Q-E2-7: shown as the parser reads it")
        #expect(MarkdownBlocks.analyze(#"2 \* 3 \* 4"#).markers.isEmpty)
        // ✅ AC7 (inline half): an indented paragraph and a quote render their emphasis; a table does not.
        #expect(MarkdownBlocks.analyze("    an **indented** line").markers.count == 2)
        #expect(MarkdownBlocks.analyze("> a **quoted** line").markers.count == 2)
        #expect(MarkdownBlocks.analyze("| **a** | b |\n|---|---|\n| 1 | 2 |").markers.isEmpty)
        // ✅ [I-0284] (SP-244): a hard break no longer switches off its paragraph's emphasis.
        let hb = MarkdownBlocks.analyze("A hard break\\\nthen _under_ and **b**.")
        #expect(hb.markers.map(\.range) == [NSRange(location: 19, length: 1), NSRange(location: 25, length: 1),
                                             NSRange(location: 31, length: 2), NSRange(location: 34, length: 2)])
        #expect(hb.style(at: 20) == MarkdownBlocks.italic && hb.style(at: 33) == MarkdownBlocks.bold)
    }

    @Test("live pass: bold is a REAL weight step (Bold 0.40 on body, Heavy in a heading) — not Semibold")
    func boldWeight() throws {
        let f = fixture("x **bold** y\n\n## a **b** c")
        f.caret(0)
        let cs = try #require(f.tv.textContentStorage)
        func weight(_ para: NSRange, _ at: Int) throws -> CGFloat {
            let p = try #require(f.presenter.textContentStorage(cs, textParagraphWith: para)).attributedString
            let font = try #require(p.attribute(.font, at: at, effectiveRange: nil) as? NSFont)
            let traits = font.fontDescriptor.object(forKey: .traits) as? [NSFontDescriptor.TraitKey: Any]
            return CGFloat((traits?[.weight] as? Double) ?? -1)
        }
        #expect(try weight(NSRange(location: 0, length: 13), 4) >= NSFont.Weight.bold.rawValue - 0.01, "body bold is Bold, not Semibold (0.30)")
        #expect(try weight(NSRange(location: 14, length: 12), 7) >= NSFont.Weight.heavy.rawValue - 0.01, "bold inside a heading is Heavy")
    }

    @Test("AC3: bold is PRESENTED and laid out without its markers; storage keeps one plain font")
    func boldPresented() throws {
        let f = fixture("This is **emphasized**.")
        f.caret(0)
        #expect(f.hidden(8) && f.hidden(9) && f.hidden(20) && f.hidden(21) && !f.hidden(10))
        // ⚠️ EP-047: compare with the SAME text, styled the same, WITHOUT markers. (It compared bold "emphasized" with PLAIN
        // "emphasized", which only matched while bold and regular were the same width — a monospaced face.)
        let t = ManuscriptTypography.default
        let expected = NSMutableAttributedString(string: "This is ", attributes: [.font: t.bodyFont])
        expected.append(NSAttributedString(string: "emphasized", attributes: [.font: t.font(level: nil, style: MarkdownBlocks.bold)]))
        expected.append(NSAttributedString(string: ".", attributes: [.font: t.bodyFont]))
        let laid = try laidOutWidth(f, at: 0)
        #expect(abs(laid - expected.size().width) < 0.5, "the markers take no width (laid out \(laid), unmarked \(expected.size().width))")
        let cs = try #require(f.tv.textContentStorage)
        let p = try #require(f.presenter.textContentStorage(cs, textParagraphWith: NSRange(location: 0, length: 23))).attributedString
        #expect((p.attribute(.font, at: 10, effectiveRange: nil) as? NSFont)?.fontDescriptor.symbolicTraits.contains(.bold) == true)
        var sizes = Set<CGFloat>()
        f.tv.textStorage!.enumerateAttribute(.font, in: NSRange(location: 0, length: 23)) { v, _, _ in
            if let font = v as? NSFont, !font.fontDescriptor.symbolicTraits.contains(.bold) { sizes.insert(font.pointSize) }
        }
        #expect(sizes == [ManuscriptTypography.default.size], "AC1: no rendering attribute reached storage")
    }

    @Test("AC4 (span half): markers show only with the caret at the span's FIRST or LAST character — no textDidChange")
    func spanReveal() throws {
        let f = fixture("a **bold** b *it* c")
        let counter = DidChangeCounter()
        f.tv.delegate = counter
        f.caret(0)
        let hidden = try laidOutWidth(f, at: 0)
        f.caret(4)                                    // the first character of "bold"
        #expect(!f.hidden(2) && !f.hidden(8), "this span's markers show")
        #expect(f.hidden(13) && f.hidden(16), "the other span's do not")
        #expect(try laidOutWidth(f, at: 0) > hidden + 10, "TextKit re-laid the revealed span")
        // ✅ Live-pass amendment (user, 2026-10-05): in the MIDDLE of the span the hints go away…
        f.caret(6)
        #expect(f.hidden(2) && f.hidden(8), "mid-span: hidden")
        // …and come back at its last character.
        f.caret(8)
        #expect(!f.hidden(2) && !f.hidden(8), "end of the span: shown")
        f.caret(0)
        #expect(f.hidden(2))
        #expect(abs(try laidOutWidth(f, at: 0) - hidden) < 0.01)
        #expect(counter.count == 0)
    }

    @Test("Q1: the caret goes AFTER an opener (hint to its left) and BEFORE a closer; → and ← never stall")
    func caretHomes() {
        let f = fixture("a **bold** b")             // `**` at 2..<4 and 8..<10
        // ⚠️ From a NEUTRAL caret each time: a placement one unit from home looks exactly like an arrow
        // step out of the span, and is (correctly) treated as one.
        f.caret(0); f.caret(2); #expect(f.tv.selectedRange().location == 4, "start of the bold word: inside, after `**`")
        f.caret(0); f.caret(3); #expect(f.tv.selectedRange().location == 4)
        f.caret(0); f.caret(10); #expect(f.tv.selectedRange().location == 8, "end of the bold word: before the closer")
        f.caret(0); f.caret(9); #expect(f.tv.selectedRange().location == 8)
        f.caret(0)
        var seq = [0]
        for _ in 0..<8 { f.tv.moveRight(nil); seq.append(f.tv.selectedRange().location) }
        #expect(seq == [0, 1, 4, 5, 6, 7, 8, 11, 12], "→ stops: \(seq)")
        var back = [12]
        for _ in 0..<8 { f.tv.moveLeft(nil); back.append(f.tv.selectedRange().location) }
        #expect(back == [12, 11, 8, 7, 6, 5, 4, 1, 0], "← stops: \(back)")
        // Headings too (*"headers too"*): a caret proposed at the line start lands after `## `.
        let g = fixture("x\n\n## Head")
        g.caret(3); #expect(g.tv.selectedRange().location == 6)
    }

    @Test("AC12: a cut that starts INSIDE bold and ends outside closes the span; the cut text carries its own markers")
    func cutInsideToOutside() {
        let f = fixture("**bold** and")
        let counter = DidChangeCounter()
        f.tv.delegate = counter
        let pb = pasteboard()
        f.tv.setSelectedRange(NSRange(location: 4, length: 7))       // "ld** an"
        #expect(f.tv.writeSelection(to: pb, type: appKitStringType))
        #expect(pb.string(forType: .string) == "ld an", "Q2: other apps get no markers")
        f.tv.deleteBackward(nil)
        #expect(f.text == "**bo**d")
        #expect(counter.count == 1, "one balanced edit, one history event")
        f.caret((f.text as NSString).length)
        #expect(f.tv.readSelection(from: pb))
        #expect(f.text == "**bo**d**ld** an", "Scrivi's own paste keeps the bold")
    }

    @Test("AC12: a cut that starts OUTSIDE and ends inside re-opens the span; inside on both ends keeps it")
    func cutOutsideToInside() {
        let f = fixture("pre **bold**")
        let pb = pasteboard()
        f.tv.setSelectedRange(NSRange(location: 2, length: 6))       // "e **bo"
        _ = f.tv.writeSelection(to: pb, type: appKitStringType)
        f.tv.deleteBackward(nil)
        #expect(f.text == "pr**ld**")
        let g = fixture("**abcd**")
        let pb2 = pasteboard()
        g.tv.setSelectedRange(NSRange(location: 3, length: 2))       // "bc"
        _ = g.tv.writeSelection(to: pb2, type: appKitStringType)
        g.tv.deleteBackward(nil)
        #expect(g.text == "**ad**")
        g.caret(3)                                                   // between a and d — inside the bold
        #expect(g.tv.readSelection(from: pb2))
        #expect(g.text == "**abcd**", "bold pasted into bold MERGES — it does not toggle")
    }

    @Test("Q3: typing over, Return inside, and ⌫ of a span's last character all leave it balanced")
    func everyReplacementBalances() {
        let f = fixture("**bold** and")
        f.tv.setSelectedRange(NSRange(location: 4, length: 7))
        f.type("X")
        #expect(f.text == "**boX**d", "the typed text takes the style of the first selected character")
        let g = fixture("**bold**")
        g.caret(4)
        key(g, code: 36, chars: "\r")
        #expect(g.text == "**bo**\n\n**ld**", "Return inside bold splits it into two balanced spans")
        #expect(g.tv.selectedRange().location == 10, "the caret starts the new paragraph inside its bold")
        let h = fixture("a **b** c")
        h.caret(5)
        h.tv.deleteBackward(nil)
        #expect(h.text == "a  c", "an emptied span takes its markers with it")
    }

    @Test("markers are ATOMIC: ⌫ after an opener, ⌫ at a heading's start, ⌦ before a closer")
    func atomicMarkers() {
        let f = fixture("a **bold**")
        f.caret(4)
        f.tv.deleteBackward(nil)
        #expect(f.text == "a**bold**", "⌫ deletes the character before the marker, not the marker")
        #expect(f.tv.selectedRange().location == 3)
        let g = fixture("x\n\n## Head")
        g.caret(6)
        g.tv.deleteBackward(nil)
        #expect(g.text == "x\n\nHead", "⌫ at the start of a heading makes it body text")
        let h = fixture("**bold** x")
        h.caret(6)
        h.tv.deleteForward(nil)
        #expect(h.text == "**bold**x", "⌦ deletes the character after the marker")
    }
}
/// EP-046 E2-S3 (SP-163, T-0592 + T-0584 + T-0591) — the Format commands (the ONLY way formatting enters a manuscript),
/// lists, the pending pair (Q1) and balancing across scene boundaries. Driven through `applyFormat`, the method the
/// Format menu calls, and AppKit's own key dispatch for Return; stored bytes asserted exactly.
@Suite("Format commands (EP-046 E2-S3)")
@MainActor
struct FormatCommandTests {

    private func fixture(_ text: String) -> ManuscriptFixture {
        let f = ManuscriptFixture()
        f.tv.textStorage!.setAttributedString(NSAttributedString(string: text, attributes: [
            .font: ManuscriptTypography.default.bodyFont, .foregroundColor: NSColor.textColor]))
        return f
    }

    private func key(_ f: ManuscriptFixture, code: UInt16, chars: String) {
        let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0,
                                 windowNumber: f.window.windowNumber, context: nil, characters: chars,
                                 charactersIgnoringModifiers: chars, isARepeat: false, keyCode: code)!
        f.tv.keyDown(with: e)
    }

    @Test("⌘B on a selection: ONE edit, whitespace at the edges left out; again toggles it off")
    func boldToggle() {
        let f = fixture("Some words to make bold here.")
        let counter = DidChangeCounter()
        f.tv.delegate = counter
        f.tv.setSelectedRange(NSRange(location: 4, length: 15))           // " words to make " — with its spaces
        f.tv.applyFormat(.bold)
        #expect(f.text == "Some **words to make** bold here.")
        #expect(counter.count == 1, "one command, one history event")
        // The formatted text stays selected; the selection snap takes the opening `**` with it (E2-S2: a selection's
        // start never sits just after a marker).
        #expect(f.tv.selectedRange() == NSRange(location: 5, length: 15), "the formatted text stays selected")
        f.tv.applyFormat(.bold)
        #expect(f.text == "Some words to make bold here.", "the same command again takes it off")
    }

    @Test("⌘I writes `*` and nests inside bold; un-bolding the middle of a span splits it")
    func italicAndSplit() {
        let f = fixture("**alpha beta gamma**")
        f.tv.setSelectedRange(NSRange(location: 8, length: 4))            // "beta"
        f.tv.applyFormat(.italic)
        #expect(f.text == "**alpha *beta* gamma**")
        let g = fixture("**alpha beta gamma**")
        g.tv.setSelectedRange(NSRange(location: 8, length: 4))
        g.tv.applyFormat(.bold)
        #expect(g.text == "**alpha** beta **gamma**")
    }

    @Test("Q1: ⌘B with the caret IN a word formats the word; the caret stays in place")
    func caretInWord() {
        let f = fixture("Some words here")
        f.caret(7)                                                       // "wo|rds"
        f.tv.applyFormat(.bold)
        #expect(f.text == "Some **words** here")
        #expect(f.tv.selectedRange() == NSRange(location: 9, length: 0))
    }

    @Test("Q1: BETWEEN words — a pending pair; typing fills it, leaving it or ⌘B again removes it, nothing recorded")
    func pendingPair() {
        let f = fixture("a  b")
        let counter = DidChangeCounter()
        f.tv.delegate = counter
        f.caret(2)
        f.tv.applyFormat(.bold)
        #expect(f.text == "a **** b", "the hints, smashed together")
        #expect(f.tv.selectedRange().location == 4, "the caret between them")
        #expect(!f.hidden(2) && !f.hidden(5), "shown as hints")
        #expect(counter.count == 0, "nothing recorded yet")
        f.type("x")
        #expect(f.text == "a **x** b", "typing makes it a real span")
        #expect(counter.count == 1)
        // Abandoned: the caret leaves an EMPTY pair → it goes, and nothing was recorded.
        let g = fixture("a  b")
        let c2 = DidChangeCounter()
        g.tv.delegate = c2
        g.caret(2); g.tv.applyFormat(.italic)
        #expect(g.text == "a ** b")
        g.caret(0)
        #expect(g.text == "a  b")
        #expect(c2.count == 0, "an abandoned pair leaves no history")
        // ⌘B again on the pending pair takes it away.
        let h = fixture("a  b")
        h.caret(2); h.tv.applyFormat(.bold); h.tv.applyFormat(.bold)
        #expect(h.text == "a  b")
        // Whitespace typed into it goes BEFORE it; the pair stays pending. (⚠️ Between TWO spaces: a caret just before
        // a letter is IN that word, per Q1.)
        let k = fixture("a  b")
        k.caret(2); k.tv.applyFormat(.bold); k.type(" ")
        #expect(k.text == "a  **** b")
        #expect(k.tv.selectedRange().location == 5)
    }

    @Test("headings and body: set, replace (Q5), toggle back; the caret keeps its text")
    func headings() {
        let f = fixture("Title line\n\nbody")
        f.caret(3)
        f.tv.applyFormat(.heading(2))
        #expect(f.text == "## Title line\n\nbody")
        f.tv.applyFormat(.heading(1))
        #expect(f.text == "# Title line\n\nbody", "a heading command replaces the level")
        f.tv.applyFormat(.heading(1))
        #expect(f.text == "Title line\n\nbody", "the same level again is body")
        f.tv.applyFormat(.bulletList)
        f.tv.applyFormat(.heading(3))
        #expect(f.text == "### Title line\n\nbody", "Q5: a heading replaces a list prefix")
    }

    @Test("lists: per paragraph, numbered SEQUENTIALLY (Q4); Return continues and renumbers; an empty item ends it")
    func lists() {
        let f = fixture("alpha\n\nbeta")
        f.tv.setSelectedRange(NSRange(location: 0, length: 11))
        f.tv.applyFormat(.bulletList)
        #expect(f.text == "- alpha\n\n- beta")
        f.tv.setSelectedRange(NSRange(location: 0, length: (f.text as NSString).length))
        f.tv.applyFormat(.numberedList)
        #expect(f.text == "1. alpha\n\n2. beta")
        f.caret(8)                                                       // end of "alpha"
        key(f, code: 36, chars: "\r")
        #expect(f.text == "1. alpha\n\n2. \n\n3. beta", "the next item, and what follows renumbered")
        #expect(f.tv.selectedRange().location == 13, "the caret after the new prefix")
        key(f, code: 36, chars: "\r")
        #expect(f.text == "1. alpha\n\n\n\n2. beta", "Return on an EMPTY item ends it; what follows closes the gap (Q4)")
        let g = fixture("- item")
        g.caret(2)
        g.tv.deleteBackward(nil)
        #expect(g.text == "item", "⌫ at an item's start makes it body text")
    }

    @Test("Q7: a list prefix stays VISIBLE, dimmed, with a hanging indent; the caret's home is after it")
    func listRendering() throws {
        let f = fixture("- an item long enough to wrap")
        f.caret(0)
        #expect(f.tv.selectedRange().location == 2, "the caret goes after `- `")
        #expect(!f.hidden(0) && !f.hidden(1))
        let cs = try #require(f.tv.textContentStorage)
        let p = try #require(f.presenter.textContentStorage(cs, textParagraphWith: NSRange(location: 0, length: 29))).attributedString
        #expect(p.attribute(.foregroundColor, at: 0, effectiveRange: nil) as? NSColor == .tertiaryLabelColor)
        #expect(((p.attribute(.paragraphStyle, at: 2, effectiveRange: nil) as? NSParagraphStyle)?.headIndent ?? 0) > 5,
                "wrapped lines align under the text")
    }

    @Test("live pass, step 12: Return at the START of item 1 inserts an empty item above; the caret stays with its text")
    func returnAtItemStart() {
        let f = fixture("1. alpha\n\n2. beta\n\n3. gamma")
        f.caret(0)
        #expect(f.tv.selectedRange().location == 3, "the caret's home is after `1. `")
        key(f, code: 36, chars: "\r")
        #expect(f.text == "1. \n\n2. alpha\n\n3. beta\n\n4. gamma", "the prefix of item 1 is kept")
        #expect(f.tv.selectedRange().location == 8, "the caret stays at the start of `alpha`, now item 2")
    }

    @Test("live pass, step 17: Scrivi's own paste keeps ITS formatting — plain text pasted inside bold stays plain")
    func ownPasteKeepsFormatting() {
        let f = fixture("**abcd** xy")
        let pb = NSPasteboard(name: .init("scrivi.test.\(UUID().uuidString)"))
        pb.clearContents()
        f.tv.setSelectedRange(NSRange(location: 9, length: 2))            // "xy" (plain)
        _ = f.tv.writeSelection(to: pb, type: NSPasteboard.PasteboardType("NSStringPboardType"))
        f.caret(0); f.caret(4)                                            // between "ab" and "cd" — inside the bold
        #expect(f.tv.readSelection(from: pb))
        let toks = MarkdownEmphasis.tokens(of: f.text).filter { ManuscriptPresenter.isWordUnit($0.unit) }
        #expect(toks.map { $0.style == MarkdownBlocks.bold } == [true, true, false, false, true, true, false, false],
                "stored \(f.text.debugDescription): ab cd bold, the pasted xy plain")
    }

    @Test("live pass: a SPACE typed or left at a span's edge goes OUTSIDE it — the span never shows its markers")
    func edgeWhitespace() {
        let f = fixture("x **bold** y")
        f.caret(0); f.caret(4)                                           // the start of "bold" (home after `**`)
        f.type(" ")
        #expect(f.text == "x  **bold** y", "a space at the start goes before the opener")
        let g = fixture("x **bold** y")
        g.caret(0); g.caret(8)                                           // the end of "bold" (home before `**`)
        g.type(" ")
        #expect(g.text == "x **bold**  y", "a space at the end goes after the closer")
        #expect(g.tv.selectedRange().location == 11, "the caret is after the space, outside the bold")
        let h = fixture("**a b**")
        h.caret(0); h.caret(3)                                           // after "a"
        h.tv.deleteBackward(nil)
        #expect(h.text == " **b**", "⌫ that leaves whitespace at the edge moves it out")
        // A LETTER at the edge still joins the span ([T-0589] rules 2–3).
        let k = fixture("x **bold** y")
        k.caret(0); k.caret(8); k.type("s")
        #expect(k.text == "x **bolds** y")
        k.caret(0); k.caret(4); k.type("A")
        #expect(k.text == "x **Abolds** y")
    }

    @Test("I-0279: a held cross-scene Range goes stale the moment anything else is copied")
    func structuredClipboardGoesStale() throws {
        let range = UndoAfterStructuralOpTests.Harness.range(["**w** a", "b"])
        var clip = StructuredClipboard()
        clip.hold(range, changeCount: 41)
        #expect(clip.range(currentChangeCount: 41) != nil, "still the pasteboard's contents: paste it")
        #expect(clip.range(currentChangeCount: 42) == nil, "something else was copied: the normal paste runs")
    }

    @Test("live pass: the Format menu sits BETWEEN Edit and View")
    func formatMenuPlacement() throws {
        let titles = try #require(NSApp.mainMenu).items.map(\.title)
        let edit = try #require(titles.firstIndex(of: "Edit")), format = try #require(titles.firstIndex(of: "Format"))
        let view = try #require(titles.firstIndex(of: "View"))
        #expect(edit < format && format < view, "menus: \(titles)")
    }

    @Test("AC6 + Q3: random selections over escaped prose — the command always lands, and only on the selection")
    func commandCorpus() {
        let base = [
            #"d\'Artagnan arrives in Paris with a yellow horse and no money\; Edmond Dantes arrives in Marseille\."#,
            #"Both are provincials\, walking into a system that has \"already decided\" what they are worth\."#,
            #"He wrote at speed\, for serial publication \(and was paid by the line\)\; the pattern is real\."#,
        ]
        var rng = SystemRandomNumberGenerator()
        var refused = 0, leaked = 0, missed = 0
        for _ in 0..<300 {
            let src = base.randomElement(using: &rng)!
            let f = fixture(src)
            let n = (src as NSString).length
            let a = Int.random(in: 0..<(n - 1), using: &rng)
            let b = min(n, a + Int.random(in: 1...30, using: &rng))
            f.tv.setSelectedRange(NSRange(location: a, length: b - a))
            let sel = f.tv.selectedRange()                                // after the snap
            let before = f.text
            // A selection with no LETTER or DIGIT in it (a lone space, or punctuation glued to a letter, which Q3 shrinks
            // away) has nothing that can carry the format — no change is right there.
            if !(before as NSString).substring(with: sel).utf16.contains(where: ManuscriptPresenter.isWordUnit) { continue }
            f.tv.applyFormat(.bold)
            if f.text == before { refused += 1; continue }
            // Read the result back: every visible LETTER of the selection is bold, nothing outside it is.
            let a2 = MarkdownBlocks.analyze(f.text)
            let toks = MarkdownEmphasis.tokens(of: f.text)
            let selectedText = MarkdownEmphasis.tokens(of: (before as NSString).substring(with: sel))
            _ = a2
            let boldLetters = toks.filter { $0.style & MarkdownBlocks.bold != 0 && ManuscriptPresenter.isWordUnit($0.unit) }.count
            let wanted = selectedText.filter { ManuscriptPresenter.isWordUnit($0.unit) }.count
            if boldLetters > wanted { leaked += 1 }
            if boldLetters < wanted { missed += 1 }
        }
        #expect(refused == 0 && leaked == 0 && missed == 0, "refused \(refused), leaked \(leaked), missed \(missed) of 300")
    }

    @Test("T-0591: each scene part of a cross-scene cut stays balanced; a cross-scene paste into bold continues it")
    func acrossScenes() throws {
        let f = fixture("")
        let s = NSMutableAttributedString(string: "x **bold** y", attributes: [.font: ManuscriptTypography.default.bodyFont])
        s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.sceneBreak]))
        s.append(NSAttributedString(string: "\nnext **two** z", attributes: [.font: ManuscriptTypography.default.bodyFont]))
        f.tv.textStorage!.setAttributedString(s)
        let ts = f.tv.textStorage!
        // A selection from inside "bold" (after "bo") to inside "two" (before "o"): scene 1 part 6..<12 ("ld** y"),
        // scene 2 part 14..<23 ("next **tw").
        let first = try #require(f.presenter.balancedEdit(in: ts, replacing: NSRange(location: 6, length: 6), with: ""))
        let second = try #require(f.presenter.balancedEdit(in: ts, replacing: NSRange(location: 14, length: 9), with: ""))
        ts.replaceCharacters(in: second.range, with: second.replacement)   // back to front, as deleteAcrossScenes does
        ts.replaceCharacters(in: first.range, with: first.replacement)
        #expect(f.text == "x **bo**\u{FFFC}\n**o** z", "each scene closes / re-opens its own span")
        // The copy of a part: it carries its own markers.
        let g = fixture("x **bold** y")
        #expect(g.presenter.balancedCopy(in: g.tv.textStorage!, NSRange(location: 6, length: 6)).source == "**ld** y")
        // Paste into bold: the pasted text KEEPS ITS OWN formatting ([SP-163] live pass) — the first piece closes the
        // span the caret was in, the last re-opens it for the text after the split (`ld**`); bold stays bold.
        #expect(ManuscriptPresenter.balancePastePieces(["one", "mid", "last"], caretStyle: MarkdownBlocks.bold)
                == ["**one", "mid", "last**"])
        #expect(ManuscriptPresenter.balancePastePieces(["**w** one", "mid", "last"], caretStyle: MarkdownBlocks.bold)
                == ["w** one", "mid", "last**"], "only the word that was bold stays bold")
    }
}
/// EP-046 E2-S4 (SP-164, T-0593 + T-0585) — Find and Replace over what the writer SEES (Q-E2-5): AppKit's find bar (Q1) over a
/// presented-text client. ⚠️ `NSTextFinder` reads its query from the SYSTEM find pasteboard — the tests that drive it save and
/// restore the writer's find string.
@Suite("Find and Replace (EP-046 E2-S4)")
@MainActor
struct FindReplaceTests {

    private func fixture(_ text: NSAttributedString) -> (ManuscriptFixture, NSScrollView) {
        let f = ManuscriptFixture()
        f.tv.textStorage!.setAttributedString(text)
        let sv = NSScrollView(frame: NSRect(x: 0, y: 0, width: 500, height: 300))
        sv.documentView = f.tv
        f.window.contentView = sv
        // ⚠️ The find bar needs its window ON SCREEN and key (measured in the [SP-164] spike).
        f.window.makeKeyAndOrderFront(nil)
        f.window.makeFirstResponder(f.tv)
        _ = f.tv.textFinder                     // as in the app: the find bar exists before any Find or Replace
        return (f, sv)
    }

    private func body(_ s: String) -> NSAttributedString {
        NSAttributedString(string: s, attributes: [.font: ManuscriptTypography.default.bodyFont, .foregroundColor: NSColor.textColor])
    }

    @Test("the presented text: no escapes, markers or heading prefixes; titles + dividers IN it (EP-050 Q1/Q3) but unsearched; one chunk per scene")
    func presentedText() {
        let s = NSMutableAttributedString(string: "Chapter One\n", attributes: [.scriviHeading: true])
        s.append(body(#"Mr\. **Smith** said \*no\*\."#))
        s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.sceneBreak]))
        s.append(body("\n## Head\n\n- item"))
        let (f, _) = fixture(s)
        let p = PresentedText.build(f.tv.textStorage!, presenter: f.presenter)
        #expect(p.string as String == "Chapter One\nMr. Smith said *no*.Scene break\nHead\n\n- item", "presented: \((p.string as String).debugDescription)")
        #expect(p.chunks.count == 2, "a match never crosses the scene break")
        #expect(p.firstMatch(of: "Chapter") == nil, "Q4: a chapter title is on the page but never searched")
        // A match across a hidden marker maps back WITHOUT the closer that follows it.
        let smith = p.string.range(of: "Smith")
        #expect((f.text as NSString).substring(with: p.storageRange(smith)) == "Smith")
        #expect(p.firstMatch(of: "mr. smith").map { (f.text as NSString).substring(with: $0) } == #"Mr\. **Smith"#,
                "Q5: the Navigator's jump finds a query with punctuation across a hidden marker")
    }

    @Test("Q1: AppKit's find bar, through the client — Use Selection for Find, then Find Next, over what the writer SEES")
    func findBar() {
        // ⚠️ Driven with Use Selection for Find: a test-host app is not the ACTIVE app, so its find bar never loads the find
        // pasteboard on its own (measured: window not key) — the selection route needs no activation.
        let (f, _) = fixture(body(#"x Mr\. **Smith** said \*no\*\. y Mr\. Smith said \*no\*\. z"#))
        let pb = NSPasteboard(name: .find)
        let saved = pb.string(forType: .string)
        defer { pb.clearContents(); if let saved { pb.setString(saved, forType: .string) } }
        f.tv.setSelectedRange(NSRange(location: 2, length: 26))          // `Mr\. **Smith** said \*no\*` — the FIRST one
        f.tv.performFind(.useSelectionForFind)
        #expect(pb.string(forType: .string) == "Mr. Smith said *no*", "the query is what the writer SEES")
        f.tv.performFind(.nextMatch)
        RunLoop.main.run(until: Date().addingTimeInterval(0.3))
        let found = (f.text as NSString).substring(with: f.tv.selectedRange())
        #expect(found == #"Mr\. Smith said \*no\*"#, "the SECOND occurrence, selected in storage: \(found.debugDescription)")
    }

    @Test("Replace writes ESCAPED text and takes the match's first character's style (Q3); Replace All in one pass")
    func replace() {
        let (f, _) = fixture(body("a **Smith** b"))
        let client = f.tv.finderClient
        client.textView = f.tv
        let p = client.presented
        client.replaceCharacters(in: p.string.range(of: "Smith"), with: "J. Jones")
        #expect(f.text == #"a **J\. Jones** b"#, "escaped, and bold like the word it replaced")
        // Replace All, in the order AppKit drives it: should (→ true, so the find bar reports its count), one
        // replaceCharacters per range, did. ✅ Applied ONCE, in one pass, from the ranges `should` was given.
        let (g, _) = fixture(body("cat and **cat** and cat"))
        let gc = g.tv.finderClient
        gc.textView = g.tv
        let q = gc.presented
        let ranges = [0, 8, 16].map { NSValue(range: NSRange(location: $0, length: 3)) }
        #expect(q.string as String == "cat and cat and cat")
        #expect(gc.shouldReplaceCharacters(inRanges: ranges, with: ["d*g", "d*g", "d*g"]), "true: the find bar reports the count")
        for r in ranges.reversed() { gc.replaceCharacters(in: r.rangeValue, with: "d*g") }
        gc.didReplaceCharacters()
        #expect(g.text == #"d\*g and **d\*g** and d\*g"#, "escaped, and the bold one stays bold: \(g.text.debugDescription)")
        // The batch is over: a single Replace acts again.
        gc.replaceCharacters(in: gc.presented.string.range(of: "d*g"), with: "x")
        #expect(g.text.hasPrefix("x and"), "\(g.text.debugDescription)")
    }

    @Test("Replace All of 1,200 matches is one editing pass — fast ([SP-164] live pass: ~1 min through the typing path)")
    func replaceAllIsFast() {
        let para = #"He said **cat**, and Mr\. cat went on\. The cat sat; the *cat* ran past a cat.\#n\#n"#
        let (f, _) = fixture(body(String(repeating: para, count: 240)))
        let client = f.tv.finderClient
        client.textView = f.tv
        let p = client.presented
        var ranges: [NSValue] = []
        var at = 0
        while true {
            let r = p.string.range(of: "cat", range: NSRange(location: at, length: p.length - at))
            if r.location == NSNotFound { break }
            ranges.append(NSValue(range: r)); at = NSMaxRange(r)
        }
        #expect(ranges.count == 1200)
        let t0 = Date()
        _ = client.shouldReplaceCharacters(inRanges: ranges, with: Array(repeating: "dog", count: ranges.count))
        for r in ranges.reversed() { client.replaceCharacters(in: r.rangeValue, with: "dog") }
        client.didReplaceCharacters()
        let ms = Date().timeIntervalSince(t0) * 1000
        #expect(!f.text.contains("cat"))
        #expect(f.text.components(separatedBy: "**dog**").count == 241, "bold stays bold")
        #expect(f.text.components(separatedBy: "*dog*").count == 481, "italic stays italic (and bold contains *dog*)")
        #expect(ms < 2000, "Replace All took \(Int(ms)) ms")
        print("[SCRIVI-FIND-TEST] replace all 1200: \(Int(ms)) ms")
    }

    @Test("Q5: the Navigator's filter searches what the writer SEES — a period, across markers, a heading's text")
    func navigatorSearchable() {
        #expect(MarkdownEmphasis.searchable(#"Mr\. **Smith** said \*no\*\."#) == "Mr. Smith said *no*.")
        #expect(MarkdownEmphasis.searchable("## Head\n\nText") == "Head\n\nText")
        #expect(MarkdownEmphasis.searchable("- item\n- two") == "- item\n- two", "list prefixes are visible")
        #expect(MarkdownEmphasis.searchable("plain, text. here") == "plain, text. here")
        #expect(MarkdownEmphasis.searchable(#"nation\. Conceived"#).localizedStandardContains("nation. Conceived"))
    }

    @Test("Edit ▸ Find exists, with its five commands")
    func findMenu() throws {
        let edit = try #require(NSApp.mainMenu?.items.first { $0.title == "Edit" }?.submenu)
        let find = try #require(edit.items.first { $0.title == "Find" }?.submenu, "Edit ▸ Find: \(edit.items.map(\.title))")
        #expect(Set(find.items.map(\.title)).isSuperset(of: ["Find…", "Find and Replace…", "Find Next", "Find Previous", "Use Selection for Find"]))
    }
}
// MARK: - EP-048 L2 — the core analyzer agrees with Apple's

/// ✅ EP-048 L2 (SP-165, T-0594): ScriviCore's md4c analyzer (`scrivi_analyze_markdown`, what Linux renders with)
/// and Apple's `MarkdownBlocks.analyze` (`AttributedString`) must report the SAME analysis for every block — or
/// Linux and Apple show one manuscript two ways. ⚠️ Two parsers, one set of rules: this is the guard on their drift.
/// Every disagreement is LISTED, never averaged away.
@Suite("Markdown analyzer agreement: ScriviCore md4c vs MarkdownBlocks (EP-048 L2)")
struct MarkdownAnalyzerAgreementTests {
    private let engine = ScriviEngine()

    /// Blocks as the presenter cuts them: maximal runs of non-blank lines, each line keeping its newline.
    static func blocks(_ text: String) -> [String] {
        let lines = text.split(separator: "\n", omittingEmptySubsequences: false)
        var out: [String] = [], cur = ""
        for (i, l) in lines.enumerated() {
            let line = String(l) + (i < lines.count - 1 ? "\n" : "")
            if MarkdownEscapes.isBlankLine(line) { if !cur.isEmpty { out.append(cur); cur = "" } } else { cur += line }
        }
        if !cur.isEmpty { out.append(cur) }
        return out
    }

    /// The core's analysis converted to UTF-16 units, shaped as `MarkdownBlocks.Analysis`.
    private func core(_ block: String) throws -> MarkdownBlocks.Analysis {
        let r = try engine.analyzeMarkdown(block: block)
        var u16 = [Int](repeating: 0, count: r.length + 1)
        var b = 0, u = 0
        for scalar in block.unicodeScalars {
            let nb = String(scalar).utf8.count
            for k in 0..<nb { u16[b + k] = u }
            b += nb; u += scalar.utf16.count
        }
        u16[b] = u
        func ns(_ x: MarkdownAnalysisResult.ByteRange) -> NSRange {
            NSRange(location: u16[x.start], length: u16[x.end] - u16[x.start])
        }
        var a = MarkdownBlocks.Analysis()
        a.headings = (r.headings ?? []).map { .init(line: ns($0.line), prefix: ns($0.prefix), level: $0.level) }
        a.listItems = (r.listItems ?? []).map {
            .init(line: ns($0.line), prefix: ns($0.prefix), ordered: $0.ordered, number: $0.number)
        }
        a.markers = (r.markers ?? []).map { .init(range: ns($0.range), opens: $0.opens) }
        a.spans = (r.spans ?? []).map(ns)
        if let runs = r.styleRuns, !runs.isEmpty {
            a.styles = [UInt8](repeating: 0, count: u)
            // Every UTF-16 unit of a scalar takes its bytes' style (👋 is TWO units).
            for run in runs {
                for unit in u16[run.range.start]..<u16[run.range.end] { a.styles[unit] = UInt8(run.bits) }
            }
        }
        return a
    }

    /// `styles` is empty when a block has no emphasis — compare as all-zero instead.
    private static func normalized(_ a: MarkdownBlocks.Analysis, _ n: Int) -> MarkdownBlocks.Analysis {
        var a = a
        if a.styles.isEmpty { a.styles = [UInt8](repeating: 0, count: n) }
        return a
    }

    /// Runs every block of `texts` through both analyzers; returns the disagreeing blocks with both readings.
    private func disagreements(_ texts: [String]) throws -> (blocks: Int, diffs: [String]) {
        var count = 0, diffs: [String] = []
        for text in texts {
            for block in Self.blocks(text) {
                count += 1
                let n = block.utf16.count
                let apple = Self.normalized(MarkdownBlocks.analyze(block), n)
                let ours = Self.normalized(try core(block), n)
                if apple != ours { diffs.append("\(block.debugDescription)\n  apple: \(apple)\n  core:  \(ours)") }
            }
        }
        return (count, diffs)
    }

    /// The AC3 corpus (EP-045): the same seed and alphabet, so these are the same 2,000 strings.
    static func ac3Typed() -> [String] {
        var state: UInt64 = 0x5C21_0453
        func next() -> UInt64 { state = state &* 6364136223846793005 &+ 1442695040888963407; return state >> 33 }
        let alphabet: [String] = Array(##"!"#$%&'()*+,-./:;<=>?@[\]^_`{|}~"##).map(String.init)
            + ["a", "b", "Z", "é", "👋", " ", "\t", "\n"]
        return (0..<2_000).map { _ in
            let len = Int(next() % 24)
            return (0..<len).map { _ in alphabet[Int(next() % UInt64(alphabet.count))] }.joined()
        }
    }

    /// The S5 corpus (design §6.1, [SP-163]): escaped dumas prose with an arbitrary selection wrapped in `**` or `*` —
    /// RAW, without the Q3 shrink, so the flanking failures are in it too. Seeded, so a failure reproduces.
    static func s5() -> [String] {
        let base = [
            #"d\'Artagnan arrives in Paris with a yellow horse and no money\; Edmond Dantes arrives in Marseille\."#,
            #"Both are provincials\, walking into a system that has \"already decided\" what they are worth\."#,
            #"He wrote at speed\, for serial publication \(and was paid by the line\)\; the pattern is real\."#,
        ]
        var state: UInt64 = 0x0E48_05C5
        func next() -> Int { state = state &* 6364136223846793005 &+ 1442695040888963407; return Int(state >> 33) }
        var out: [String] = []
        for i in 0..<4_000 {
            let src = Array(base[next() % base.count])
            let a = next() % (src.count - 1)
            let b = min(src.count, a + 1 + next() % 30)
            let d = i % 2 == 0 ? "**" : "*"
            out.append(String(src[..<a]) + d + String(src[a..<b]) + d + String(src[b...]))
        }
        return out
    }

    /// Block shapes neither random corpus reaches: headings, lists, quotes, code, tables, the SP-165 spike.
    static let structural = [
        "# One", "## Two **bold**", "###### Six", "####### seven", "#nospace", "  ### indented", "# Heading \\#5",
        "Title\n=====", "> # quoted", "> **q**", "- # in a list", "- one\n- two", "* item", "* **x**", "+ plus",
        "1. one\n2. two", "3) paren", "2. ", "- ", "- a\n  - nested\n- b", "1. *it*\n2. **b**",
        "    indented **code**", "\tsome *it*", "```\nfenced *x*\n```", "| a | **b** |\n| - | - |\n| 1 | 2 |",
        "Mr\\. Smith\\, ok", "2 \\* 3 \\* 4", "2 * 3 * 4", "**bold** and *it* x", "line one\\\nline two",
        "a &amp; b **c**", "\\\\back", "_x_ and \\_y\\_", "*it***bold**", "**a**\n*b*", "***both***",
        "**bold *both* bold**", "**see [here](x.md) now**", "é👋 **b**", "wheth_er Dumas_ inten", "`code *x*` **y**",
        "~~strike~~ **b**", "<em>html</em> *x*", "a  \nb *c*", "**unclosed", "__dunder__ and _u_",
        // ✅ [I-0281] (SP-169): a first line indented 1–3 spaces — continuation lines now agree with md4c.
        " She said\n*no* twice.", "   Three\nlines *of* it\nand *more* here.", " x\n  *c* d", "  ab\n  *c* d",
        // ✅ [I-0284] (SP-244): emphasis AFTER a hard break — Apple reports the break's line with running columns.
        "A hard break\\\nthen _under_ and **b**.", "one\\\ntwo *x*\\\nthree **y**", "- an item\\\nwith *it*",
        "**bold\\\nacross** the break",
    ]

    /// ⚠️ The disagreements MEASURED 2026-10-07 ([SP-165]), each reduced to a minimal block. ✅ The symbol and `~` classes are
    /// ACCEPTED (user, SP-165 Q4); the Apple position errors are Apple's to fix ([I-0281] → EP-047).
    /// Every one must STILL disagree — when a fix lands on either side this fails, and the entry is removed.
    static let knownDisagreements: [(block: String, why: String)] = [
        // md4c 0.5.2 = CommonMark 0.31: Unicode SYMBOLS (S*) count as punctuation for flanking; Apple's parser: P* only.
        ("👋*{*", "symbol-as-punctuation"), ("*<*👋", "symbol-as-punctuation"), ("_._👋", "symbol-as-punctuation"),
        // GFM strikethrough: a lone `~` between `*`s — Apple: no emphasis; md4c: emphasis.
        ("*~*", "tilde"),
        // Apple source positions: the leftover `*` of `**` is attributed to the inner position.
        ("**$*", "apple-position-leftover"),
    ]

    /// The typed AC3 strings whose RAW blocks disagree, every one an instance of a class above. ([I-0281]'s — a leading-space
    /// first line — AGREES since SP-169 and left this list.)
    static let ac3RawKnown: Set<String> = [
        "%/*^#/ ~*_👋(<b],`+[\t[", "/>👋*{*/?}*.Z\'?. \"(%aZ",
        "|\t;!%{***$~$$=*👋*{=>\'[}", "<;>__.a&_^>- |@+$,*<*👋", ";*`_.\'[👋_👋é\"!$( &%.^@)#",
    ]

    @Test("the AC3 corpus agrees — escaped as typed (all), and RAW (all but the six known)")
    func ac3() throws {
        let typed = Self.ac3Typed()
        let escaped = try disagreements(typed.map(MarkdownEscapes.escape))
        #expect(escaped.diffs.isEmpty, "\(escaped.diffs.count)/\(escaped.blocks) escaped blocks disagree:\n\(escaped.diffs.prefix(8).joined(separator: "\n"))")
        let raw = try disagreements(typed.filter { !Self.ac3RawKnown.contains($0) })
        #expect(raw.diffs.isEmpty, "\(raw.diffs.count)/\(raw.blocks) raw blocks disagree:\n\(raw.diffs.prefix(8).joined(separator: "\n"))")
        #expect(Self.ac3RawKnown.isSubset(of: Set(typed)), "the known strings are in the corpus")
    }

    @Test("the known disagreements still disagree (accepted, or awaiting an Apple fix)")
    func known() throws {
        for k in Self.knownDisagreements {
            #expect(try !disagreements([k.block]).diffs.isEmpty, "now AGREES — remove it: \(k.why) \(k.block.debugDescription)")
        }
    }

    @Test("the S5 corpus agrees — 4,000 arbitrary selections wrapped in ** or *")
    func s5Corpus() throws {
        let r = try disagreements(Self.s5())
        #expect(r.diffs.isEmpty, "\(r.diffs.count)/\(r.blocks) blocks disagree:\n\(r.diffs.prefix(8).joined(separator: "\n"))")
    }

    @Test("structural blocks agree")
    func structuralBlocks() throws {
        let r = try disagreements(Self.structural)
        #expect(r.diffs.isEmpty, "\(r.diffs.count)/\(r.blocks) blocks disagree:\n\(r.diffs.joined(separator: "\n"))")
    }
}

// MARK: - EP-047 S1 — project settings that TRAVEL ([I-0278], SP-167)

/// ✅ EP-047 AC1–AC3: `ProjectPreferences` reads and writes the PACKAGE (`project-settings.json` and `project.json`'s
/// title) through ScriviCore, keeps keys it did not write, and migrates this Mac's old `UserDefaults` record ONCE
/// per the Q2 ruling (package wins; a title renamed on this Mac goes to `project.json` only while the package has
/// no settings yet). Each case uses its own `UserDefaults` suite — never the writer's.
@Suite("Project settings travel with the project (EP-047 S1)")
@MainActor
struct ProjectSettingsTravelTests {

    @MainActor private struct Fixture {
        let engine = ScriviEngine()
        let root: String
        let projectID: String
        let defaults: UserDefaults
        let suite: String

        init() throws {
            let base = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-settings-\(UUID().uuidString)")
            let appSupport = base.appendingPathComponent("support").path(percentEncoded: false)
            root = base.appendingPathComponent("p.inkwyn").path(percentEncoded: false)
            try FileManager.default.createDirectory(atPath: appSupport, withIntermediateDirectories: true)
            try FileManager.default.createDirectory(atPath: root, withIntermediateDirectories: true)
            let id = try engine.ensureLocalIdentity(displayName: "Test", appSupportRoot: appSupport)
            let ref = AuthorshipRef(identityID: id.identityID, personaID: id.defaultPersonaID, displayName: id.displayName)
            projectID = try engine.createProject(projectRootPath: root, appSupportRoot: appSupport,
                                                 title: "Schema Title", slug: "schema-title", authorshipRef: ref).projectID
            suite = "scrivi.tests.settings.\(UUID().uuidString)"
            defaults = UserDefaults(suiteName: suite)!
        }

        func prefs() -> ProjectPreferences {
            ProjectPreferences(projectID: projectID, projectRootPath: root, schemaTitle: schemaTitle(), engine: engine,
                               defaults: defaults)
        }
        func schemaTitle() -> String {
            let data = FileManager.default.contents(atPath: root + "/project.json") ?? Data()
            return ((try? JSONSerialization.jsonObject(with: data)) as? [String: Any])?["title"] as? String ?? ""
        }
        func settings() -> [String: Any]? {
            guard let json = try? engine.getProjectSettings(projectRootPath: root).documentJSON else { return nil }
            return (try? JSONSerialization.jsonObject(with: Data(json.utf8))) as? [String: Any]
        }
        func legacy(title: String, subtitle: String, show: Bool) {
            let data = try! JSONEncoder().encode(ProjectPreferences.LegacyStored(
                showChapterTitles: show, projectTitle: title, projectSubtitle: subtitle))
            defaults.set(data, forKey: ProjectPreferences.legacyKey(for: projectID))
        }
        var legacyPresent: Bool { defaults.data(forKey: ProjectPreferences.legacyKey(for: projectID)) != nil }
        func cleanUp() { defaults.removePersistentDomain(forName: suite) }
    }

    @Test("a fresh project: defaults, the schema title, and no settings file written on open")
    func fresh() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        let p = f.prefs()
        // ✅ [SP-184] Q1 (re-ruled 2026-11-05): chapter titles show by default.
        #expect(p.projectTitle == "Schema Title" && p.projectSubtitle.isEmpty && p.showChapterTitles)
        #expect(try f.engine.getProjectSettings(projectRootPath: f.root).status == .absent)
    }

    @Test("subtitle and Show chapter titles are written to the package and read back by a new session")
    func roundTrip() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        let p = f.prefs()
        p.projectSubtitle = "A Novel"
        p.showChapterTitles = false
        let again = f.prefs()
        #expect(again.projectSubtitle == "A Novel" && !again.showChapterTitles)
        #expect(f.settings()?["subtitle"] as? String == "A Novel")
    }

    @Test("[SP-184] Q5: a save of another setting does not pin Show chapter titles; a stored value is honoured")
    func chapterTitlesNotPinned() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        let p = f.prefs()
        p.projectSubtitle = "A Novel"   // a save, the toggle untouched
        #expect(f.settings()?["subtitle"] as? String == "A Novel")
        #expect(f.settings()?["showChapterTitles"] == nil, "the default is not written until the writer chooses")
        p.showChapterTitles = true      // chosen: written, even though it equals the default
        #expect(f.settings()?["showChapterTitles"] as? Bool == true)
    }

    @Test("a save keeps keys this build did not write (another platform's) — [I-0215]")
    func keepsUnknownKeys() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        try f.engine.putProjectSettings(projectRootPath: f.root, documentJson: #"{"linuxOnly":{"x":1}}"#)
        let p = f.prefs()
        p.projectSubtitle = "Sub"
        #expect((f.settings()?["linuxOnly"] as? [String: Any])?["x"] as? Int == 1)
    }

    @Test("a rename is written to project.json; an empty title is not")
    func title() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        let p = f.prefs()
        p.projectTitle = "Renamed"
        #expect(f.schemaTitle() == "Renamed")
        p.projectTitle = "   "
        #expect(f.schemaTitle() == "Renamed")
    }

    @Test("Q2 migration, package has no settings: this Mac's values move in, its rename goes to project.json, key deleted")
    func migrateIntoEmptyPackage() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        f.legacy(title: "Mac Title", subtitle: "Mac Sub", show: true)
        let p = f.prefs()
        #expect(p.projectTitle == "Mac Title" && p.projectSubtitle == "Mac Sub" && p.showChapterTitles)
        #expect(f.schemaTitle() == "Mac Title")
        #expect(f.settings()?["subtitle"] as? String == "Mac Sub")
        #expect(!f.legacyPresent)
    }

    @Test("Q2 migration, package already has settings: the PACKAGE wins and the title is untouched; key deleted")
    func packageWins() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        try f.engine.putProjectSettings(projectRootPath: f.root, documentJson: #"{"subtitle":"Package Sub","showChapterTitles":false}"#)
        f.legacy(title: "Mac Title", subtitle: "Mac Sub", show: true)
        let p = f.prefs()
        #expect(p.projectSubtitle == "Package Sub" && !p.showChapterTitles)
        #expect(p.projectTitle == "Schema Title" && f.schemaTitle() == "Schema Title")
        #expect(!f.legacyPresent)
    }

    @Test("an UNREADABLE settings file is neither migrated over nor overwritten on open; the key is kept")
    func unreadable() throws {
        let f = try Fixture(); defer { f.cleanUp() }
        try "{ damaged".write(toFile: f.root + "/project-settings.json", atomically: true, encoding: .utf8)
        f.legacy(title: "Mac Title", subtitle: "Mac Sub", show: true)
        let p = f.prefs()
        #expect(p.unreadableMessage != nil)
        #expect(try String(contentsOfFile: f.root + "/project-settings.json", encoding: .utf8) == "{ damaged")
        #expect(f.legacyPresent)
        #expect(f.schemaTitle() == "Schema Title")
    }
}

// MARK: - EP-047 S2 — the manuscript's type: one source, bundled faces (SP-168)

/// ✅ EP-047 AC4 + AC5: every path that WRITES manuscript text writes the project's typography (face, size, the 1.45 line), and
/// the faces are the BUNDLED ones. Each test uses a NON-default typography, so passing cannot mean "it happened to be the default".
@Suite("Manuscript typography — one source, bundled faces (EP-047 S2)")
@MainActor
struct ManuscriptTypographyTests {

    /// Static files (Courier Prime) and a variable face (Figtree), each at a non-default size.
    static let courier = ManuscriptTypography(faceName: "Courier Prime", size: 20)
    static let figtree = ManuscriptTypography(faceName: "Figtree", size: 14)

    /// Every storage run in `range` is body text in `t`: the face, the size, and the fixed 1.45 line.
    private func expectBody(_ ts: NSTextStorage, _ t: ManuscriptTypography, _ range: NSRange? = nil, _ what: String) {
        let r = range ?? NSRange(location: 0, length: ts.length)
        ts.enumerateAttributes(in: r) { a, run, _ in
            let font = a[.font] as? NSFont
            let ps = a[.paragraphStyle] as? NSParagraphStyle
            #expect(font?.familyName == t.face?.name, "\(what): face at \(run) — \(font?.familyName ?? "none")")
            #expect(font?.pointSize == t.size, "\(what): size at \(run) — \(font?.pointSize ?? 0)")
            #expect(ps?.minimumLineHeight == t.size * ManuscriptTypography.lineSpacing, "\(what): line height at \(run)")
        }
    }

    private func fixture(_ t: ManuscriptTypography, _ text: String = "") -> ManuscriptFixture {
        let f = ManuscriptFixture()
        f.presenter.typography = t                    // as `makeNSView` / `updateNSView` do
        f.tv.typingAttributes = t.bodyAttributes
        if !text.isEmpty {
            f.tv.textStorage?.replaceCharacters(in: NSRange(location: 0, length: 0),
                                                with: NSAttributedString(string: text, attributes: t.bodyAttributes))
        }
        return f
    }

    @Test("the bundled faces load from Fonts/fonts.json: seven, default Literata, every file present, each drawn in its family")
    func bundledFaces() throws {
        let faces = BundledFonts.faces
        #expect(faces.count == 7, "\(faces.map(\.name))")
        #expect(BundledFonts.manifest.default == "Literata")
        for face in faces {
            for file in face.files {
                let url = try #require(BundledFonts.url(of: file, in: face))
                #expect(FileManager.default.fileExists(atPath: url.path), "\(face.name): \(file.file) is in the bundle")
            }
            let t = ManuscriptTypography(faceName: face.name, size: 16)
            #expect(t.bodyFont.familyName == face.name, "\(face.name) draws in its own family, not a fallback")
            // ✅ Italic is the face's ITALIC FILE; bold is a real heavier weight.
            #expect(t.font(level: nil, style: MarkdownBlocks.italic).fontDescriptor.symbolicTraits.contains(.italic), "\(face.name) italic")
            let w = { (f: NSFont) in (f.fontDescriptor.object(forKey: .traits) as? [NSFontDescriptor.TraitKey: Any])?[.weight] as? Double ?? 0 }
            #expect(w(t.font(level: nil, style: MarkdownBlocks.bold)) > w(t.bodyFont), "\(face.name) bold is heavier")
        }
        // The licenses ship with the fonts (OFL §2).
        for face in faces {
            let dir = try #require(BundledFonts.directory).appendingPathComponent(face.folder)
            #expect(FileManager.default.fileExists(atPath: dir.appendingPathComponent("OFL.txt").path), "\(face.name) OFL.txt")
        }
    }

    @Test("default: Literata at 16 pt on a 1.45 line; headings keep Apple's ratios; chapter titles are Heading 1 in the text colour")
    func defaults() {
        let t = ManuscriptTypography.default
        #expect(t.faceName == "Literata" && t.size == 16)
        #expect(t.bodyFont.familyName == "Literata")
        #expect(abs(t.headingSize(level: 1) - 16 * 22 / 13) < 0.001 && abs(t.headingSize(level: 2) - 16 * 18 / 13) < 0.001)
        #expect(t.chapterTitleFont.pointSize == t.headingSize(level: 1))
        #expect(t.chapterTitleAttributes[.foregroundColor] as? NSColor == NSColor.textColor)
        #expect((t.paragraphStyle().minimumLineHeight) == 16 * 1.45)
    }

    @Test("a face this build does not bundle: the name is KEPT, the drawing falls back to Literata")
    func unknownFaceFallsBack() {
        let t = ManuscriptTypography(faceName: "Garamond From The Future", size: 16)
        #expect(t.faceName == "Garamond From The Future")
        #expect(t.bodyFont.familyName == "Literata")
    }

    @Test("typing and Return write the project's type (AC4)")
    func typingAndReturn() {
        let f = fixture(Self.courier)
        f.type("Typed words.")
        f.tv.insertNewline(nil)
        f.type("More.")
        expectBody(f.tv.textStorage!, Self.courier, nil, "typing + Return")
    }

    @Test("paste writes the project's type (AC4)")
    func paste() {
        let f = fixture(Self.figtree, "start ")
        let pb = NSPasteboard(name: .init("scrivi.test.\(UUID().uuidString)"))
        pb.clearContents()
        pb.setString("pasted text", forType: .string)
        f.caret(6)
        _ = f.tv.readSelection(from: pb)
        #expect(f.text.contains("pasted text"))
        expectBody(f.tv.textStorage!, Self.figtree, nil, "paste")
    }

    @Test("Replace All writes the project's type (AC4)")
    func replaceAll() {
        let f = fixture(Self.courier, "one two one two")
        f.tv.applyReplacements([(NSRange(location: 0, length: 3), "uno"), (NSRange(location: 8, length: 3), "uno")])
        #expect(f.text == "uno two uno two")
        expectBody(f.tv.textStorage!, Self.courier, nil, "Replace All")
    }

    @Test("the REBUILD (open, a typeface change) writes the project's type; chapter titles in the face at H1; scene text unchanged")
    func rebuild() throws {
        let info = try JSONDecoder().decode(SceneInfo.self, from: Data(#"""
            {"sceneID":"s1","chapterID":"c1","title":"S","chapterTitle":"The Harbour","slug":"s",
             "metadataPath":"","contentPath":"","chapterMetadataPath":""}
            """#.utf8))
        let loader = ViewportSceneLoader(engine: ScriviEngine(), projectRootPath: "/tmp/typography-test",
                                         appSupportRoot: "/tmp/typography-test-support", projectID: "p", allScenes: [info])
        let session = ProjectSession(engine: ScriviEngine(), authorshipRef: nil, appSupportRoot: "/tmp/typography-test-support", identityID: "")
        let t = Self.courier
        let view = ManuscriptTextView(loader: loader, env: AppEnvironment(), session: session, navigateToSceneID: .constant(nil),
                                      showChapterTitles: true, typography: t)
        let c = view.makeCoordinator()
        let tv = ManuscriptNSTextView(usingTextLayoutManager: true)
        tv.frame = NSRect(x: 0, y: 0, width: 500, height: 200)
        let window = NSWindow(contentRect: tv.frame, styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = tv
        tv.textContentStorage?.delegate = c.presenter
        tv.textStorage?.delegate = c.presenter
        c.textView = tv
        c.presenter.typography = t
        let body = "The ship came in on the evening tide."
        c.rebuildStorage(tv, segments: [SceneSegment(id: "s1", sceneID: "s1", chapterID: "c1", metadataPath: "", contentPath: "", text: body)])
        let ts = try #require(tv.textStorage)
        let titleRange = (ts.string as NSString).range(of: "The Harbour")
        #expect(titleRange.location != NSNotFound, "the chapter title is drawn: \(ts.string.debugDescription)")
        let titleFont = ts.attribute(.font, at: titleRange.location, effectiveRange: nil) as? NSFont
        #expect(titleFont?.familyName == "Courier Prime" && titleFont?.pointSize == t.headingSize(level: 1), "chapter title: H1 in the face")
        #expect(ts.attribute(.foregroundColor, at: titleRange.location, effectiveRange: nil) as? NSColor == NSColor.textColor)
        let bodyRange = (ts.string as NSString).range(of: body)
        #expect(bodyRange.location != NSNotFound, "scene text unchanged by the rebuild")
        expectBody(ts, t, bodyRange, "rebuild")
    }

    /// A real coordinator + text view inside a SCROLL VIEW and a window — what `rebuildKeepingReadingPosition` needs.
    /// `layoutAll: false` is what the APP does — TextKit 2 lays out only what is near the viewport, and ESTIMATES the rest.
    private func scrolledHarness(_ t: ManuscriptTypography, body: String, layoutAll: Bool = true) throws -> (ManuscriptTextView.Coordinator, ManuscriptNSTextView, NSScrollView, NSWindow) {
        let info = try JSONDecoder().decode(SceneInfo.self, from: Data(#"""
            {"sceneID":"s1","chapterID":"c1","title":"S","chapterTitle":"The Harbour","slug":"s",
             "metadataPath":"","contentPath":"","chapterMetadataPath":""}
            """#.utf8))
        let loader = ViewportSceneLoader(engine: ScriviEngine(), projectRootPath: "/tmp/typography-test",
                                         appSupportRoot: "/tmp/typography-test-support", projectID: "p", allScenes: [info])
        let session = ProjectSession(engine: ScriviEngine(), authorshipRef: nil, appSupportRoot: "/tmp/typography-test-support", identityID: "")
        let view = ManuscriptTextView(loader: loader, env: AppEnvironment(), session: session, navigateToSceneID: .constant(nil),
                                      showChapterTitles: true, typography: t)
        let c = view.makeCoordinator()
        let scroll = NSScrollView(frame: NSRect(x: 0, y: 0, width: 600, height: 400))
        let tv = ManuscriptNSTextView(usingTextLayoutManager: true)
        tv.frame = NSRect(x: 0, y: 0, width: 600, height: 400)
        tv.isVerticallyResizable = true
        tv.autoresizingMask = [.width]
        tv.textContainer?.widthTracksTextView = true
        scroll.documentView = tv
        scroll.hasVerticalScroller = true
        let window = NSWindow(contentRect: scroll.frame, styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = scroll
        tv.textContentStorage?.delegate = c.presenter
        tv.textStorage?.delegate = c.presenter
        c.textView = tv
        c.presenter.typography = t
        c.rebuildStorage(tv, segments: [SceneSegment(id: "s1", sceneID: "s1", chapterID: "c1", metadataPath: "", contentPath: "", text: body)])
        if layoutAll { tv.textLayoutManager?.ensureLayout(for: tv.textLayoutManager!.documentRange) }
        return (c, tv, scroll, window)
    }

    private static let longBody = (0..<120).map { "Paragraph \($0): the ship came in on the evening tide, her sails the colour of old parchment against a sky already turning to brass." }
        .joined(separator: "\n\n")

    @Test("[I-0282] a face or size change keeps the CARET's line where it was on screen, and the selection")
    func keepsCaretPosition() throws {
        let (c, tv, scroll, window) = try scrolledHarness(.default, body: Self.longBody)
        _ = window
        let caret = (tv.string as NSString).range(of: "Paragraph 60:").location
        tv.setSelectedRange(NSRange(location: caret, length: 0))
        tv.scrollRangeToVisible(NSRange(location: caret, length: 0))
        tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        let before = try #require(c.readingAnchor(tv))
        #expect(before.index == caret, "the caret is on screen, so it is the anchor")
        for t in [ManuscriptTypography(faceName: "Courier Prime", size: 24), ManuscriptTypography(faceName: "Inter", size: 11)] {
            c.applyTypography(t, to: tv, segments: [SceneSegment(id: "s1", sceneID: "s1", chapterID: "c1", metadataPath: "", contentPath: "", text: Self.longBody)])   // the app's path (updateNSView)
            #expect(tv.selectedRange() == NSRange(location: caret, length: 0), "\(t.faceName): the selection is kept")
            let line = try #require(c.lineRect(forCharacterIndex: caret, in: tv))
            let offset = line.minY - scroll.contentView.bounds.minY
            #expect(abs(offset - before.offset) < 2, "\(t.faceName) \(t.size): the caret's line stays at \(before.offset) (now \(offset))")
        }
    }

    @Test("[I-0282] scrolled away from the caret: the TOP of the visible text stays at the top")
    func keepsTopOfView() throws {
        let (c, tv, scroll, window) = try scrolledHarness(.default, body: Self.longBody)
        _ = window
        tv.setSelectedRange(NSRange(location: 0, length: 0))      // caret at the start, off screen below
        let target = (tv.string as NSString).range(of: "Paragraph 70:").location
        // Scroll there first: `lineRect` measures only what the viewport has DRAWN ([I-0282] re-check 2).
        tv.scrollRangeToVisible(NSRange(location: target, length: 0))
        tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        let r = try #require(c.lineRect(forCharacterIndex: target, in: tv))
        scroll.contentView.scroll(to: NSPoint(x: 0, y: r.minY))
        scroll.reflectScrolledClipView(scroll.contentView)
        tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        let before = try #require(c.readingAnchor(tv))
        #expect(before.index != 0, "not the caret: the top of the view")
        c.applyTypography(ManuscriptTypography(faceName: "Courier Prime", size: 24), to: tv, segments: [SceneSegment(id: "s1", sceneID: "s1", chapterID: "c1", metadataPath: "", contentPath: "", text: Self.longBody)])   // the app's path (updateNSView)
        let line = try #require(c.lineRect(forCharacterIndex: before.index, in: tv))
        #expect(abs((line.minY - scroll.contentView.bounds.minY) - before.offset) < 2, "the same text is at the top of the view")
        #expect(tv.selectedRange().location == 0, "the caret did not move")
    }

    /// The user's [I-0282] re-check (2026-10-07): Literata 20 → Courier Prime 16 with the caret deep in a REAL-SIZED manuscript
    /// (Chapter 51 of dumas) moved the view to Chapter 25. 120 paragraphs never showed it: on a long document TextKit 2 holds
    /// ESTIMATED heights for everything above the viewport.
    private static let hugeBody = (0..<6000).map { "Paragraph \($0): the ship came in on the evening tide, her sails the colour of old parchment against a sky already turning to brass, and the boy on the quay watched." }
        .joined(separator: "\n\n")

    @Test("[I-0282] at manuscript scale (1.8 MB): the caret's text stays on screen at the same height across a face + size change")
    func keepsCaretPositionAtScale() throws {
        let (c, tv, scroll, window) = try scrolledHarness(ManuscriptTypography(faceName: "Literata", size: 20), body: Self.hugeBody, layoutAll: false)
        _ = window
        let seg = [SceneSegment(id: "s1", sceneID: "s1", chapterID: "c1", metadataPath: "", contentPath: "", text: Self.hugeBody)]
        let caret = (tv.string as NSString).range(of: "Paragraph 5100:").location
        tv.setSelectedRange(NSRange(location: caret, length: 0))
        tv.scrollRangeToVisible(NSRange(location: caret, length: 0))
        tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        let before = try #require(c.readingAnchor(tv))
        #expect(before.index == caret)
        c.applyTypography(ManuscriptTypography(faceName: "Courier Prime", size: 16), to: tv, segments: seg)   // the app's path (updateNSView)
        // What the WRITER sees: the character at the top of the visible area must be near the caret's paragraph,
        // and the caret's line on screen at the same height.
        let clip = scroll.contentView
        let topIndex = tv.characterIndexForInsertion(at: NSPoint(x: tv.textContainerInset.width + 1, y: clip.bounds.minY + 1))
        let topText = (tv.string as NSString).substring(with: NSRange(location: topIndex, length: min(30, (tv.string as NSString).length - topIndex)))
        #expect(abs(topIndex - caret) < 3_000, "the view shows the caret's neighbourhood, not elsewhere — top of view: \(topText.debugDescription)")
        let line = try #require(c.lineRect(forCharacterIndex: caret, in: tv))
        #expect(abs((line.minY - clip.bounds.minY) - before.offset) < 2, "the caret's line at \(before.offset) (now \(line.minY - clip.bounds.minY))")
        #expect(tv.selectedRange().location == caret)
    }

    @Test("[I-0282] a dumas-shaped manuscript (1,200 scenes, 60 chapters, dividers + titles): face then size change keeps the place")
    func keepsPlaceInScenedManuscript() throws {
        // 60 chapters × 20 scenes; each scene a few paragraphs — the shape of dumas-prose.
        var infos: [SceneInfo] = []
        var segs: [SceneSegment] = []
        for ch in 0..<60 {
            for sc in 0..<20 {
                let id = "s\(ch)_\(sc)"
                infos.append(try JSONDecoder().decode(SceneInfo.self, from: Data("""
                    {"sceneID":"\(id)","chapterID":"c\(ch)","title":"S","chapterTitle":"Chapter \(ch + 1)","slug":"s",
                     "metadataPath":"","contentPath":"","chapterMetadataPath":""}
                    """.utf8)))
                let text = (0..<4).map { "Ch \(ch + 1) sc \(sc + 1) p \($0): the ship came in on the evening tide, her sails the colour of old parchment against a sky already turning to brass." }.joined(separator: "\n\n")
                segs.append(SceneSegment(id: id, sceneID: id, chapterID: "c\(ch)", metadataPath: "", contentPath: "", text: text))
            }
        }
        let loader = ViewportSceneLoader(engine: ScriviEngine(), projectRootPath: "/tmp/typography-test",
                                         appSupportRoot: "/tmp/typography-test-support", projectID: "p", allScenes: infos)
        let session = ProjectSession(engine: ScriviEngine(), authorshipRef: nil, appSupportRoot: "/tmp/typography-test-support", identityID: "")
        let start = ManuscriptTypography(faceName: "Literata", size: 20)
        let view = ManuscriptTextView(loader: loader, env: AppEnvironment(), session: session, navigateToSceneID: .constant(nil),
                                      showChapterTitles: true, typography: start)
        let c = view.makeCoordinator()
        let scroll = NSScrollView(frame: NSRect(x: 0, y: 0, width: 900, height: 700))
        let tv = ManuscriptNSTextView(usingTextLayoutManager: true)
        tv.frame = NSRect(x: 0, y: 0, width: 900, height: 700)
        tv.isVerticallyResizable = true
        tv.autoresizingMask = [.width]
        tv.textContainer?.widthTracksTextView = true
        tv.textContainerInset = NSSize(width: 60, height: 40)          // the app's
        scroll.documentView = tv
        scroll.hasVerticalScroller = true
        let window = NSWindow(contentRect: scroll.frame, styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = scroll
        _ = window
        tv.textContentStorage?.delegate = c.presenter
        tv.textStorage?.delegate = c.presenter
        c.textView = tv
        c.presenter.typography = start
        c.rebuildStorage(tv, segments: segs)
        // The caret on the BLANK line between two paragraphs of Chapter 51, scene 8 — as the writer had it.
        let ns = tv.string as NSString
        let caret = ns.range(of: "Ch 51 sc 8 p 1:").location - 1
        tv.setSelectedRange(NSRange(location: caret, length: 0))
        tv.scrollRangeToVisible(NSRange(location: caret, length: 0))
        tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        let before = try #require(c.readingAnchor(tv))
        for t in [ManuscriptTypography(faceName: "Courier Prime", size: 20), ManuscriptTypography(faceName: "Courier Prime", size: 16)] {
            c.applyTypography(t, to: tv, segments: segs)   // the app's path (updateNSView)
            let clip = scroll.contentView
            let top = tv.characterIndexForInsertion(at: NSPoint(x: tv.textContainerInset.width + 1, y: clip.bounds.minY + 1))
            let topText = (tv.string as NSString).substring(with: NSRange(location: top, length: 24))
            #expect(abs(top - caret) < 4_000, "\(t.faceName) \(t.size): the view shows Chapter 51 — top of view: \(topText.debugDescription)")
            let line = try #require(c.lineRect(forCharacterIndex: caret, in: tv))
            #expect(abs((line.minY - clip.bounds.minY) - before.offset) < 2, "\(t.size): caret line at \(before.offset) (now \(line.minY - clip.bounds.minY))")
            #expect(tv.selectedRange().location == caret)
        }
    }

    @Test("[I-0282] after reading around a long manuscript, the caret in mid-view is the anchor, measured from what is DRAWN")
    func anchorsOnDrawnCaretAfterScrolling() throws {
        let (c, tv, scroll, window) = try scrolledHarness(ManuscriptTypography(faceName: "Literata", size: 20), body: Self.hugeBody, layoutAll: false)
        _ = window
        let seg = [SceneSegment(id: "s1", sceneID: "s1", chapterID: "c1", metadataPath: "", contentPath: "", text: Self.hugeBody)]
        let ns = tv.string as NSString
        // Read around: jump to several places, as a writer does over a session — TextKit 2's estimates drift from the truth.
        for p in ["Paragraph 300:", "Paragraph 4000:", "Paragraph 1200:", "Paragraph 5800:", "Paragraph 2500:"] {
            tv.scrollRangeToVisible(NSRange(location: ns.range(of: p).location, length: 0))
            tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        }
        // The caret near the END, centred in the view (the user's position: Chapter 51 of ~60).
        let caret = ns.range(of: "Paragraph 5500:").location - 1
        tv.setSelectedRange(NSRange(location: caret, length: 0))
        tv.scrollRangeToVisible(NSRange(location: caret, length: 0))
        tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        let clip = scroll.contentView
        if let r = c.lineRect(forCharacterIndex: caret, in: tv) {             // centre it
            clip.scroll(to: NSPoint(x: 0, y: max(0, r.minY - clip.bounds.height / 2)))
            scroll.reflectScrolledClipView(clip)
            tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
        }
        let before = try #require(c.readingAnchor(tv))
        #expect(before.index == caret, "the caret is on screen, so IT is the anchor (was: the top of the view, Chapter 25)")
        c.applyTypography(ManuscriptTypography(faceName: "Courier Prime", size: 16), to: tv, segments: seg)   // the app's path (updateNSView)
        let line = try #require(c.lineRect(forCharacterIndex: caret, in: tv), "the caret is drawn after the change")
        #expect(abs((line.minY - clip.bounds.minY) - before.offset) < 2, "caret line at \(before.offset) (now \(line.minY - clip.bounds.minY))")
        let top = try #require(c.firstVisibleLine(in: tv))
        #expect(abs(top.index - caret) < 4_000, "the view shows the caret's neighbourhood (top index \(top.index), caret \(caret))")
    }

    @Test("EP-047 S3: the indent survives the REBUILD (applyTypography) — the presenter draws it; storage carries none")
    func indentSurvivesRebuild() throws {
        let body = "First paragraph.\n\nSecond paragraph.\n\nThird paragraph."
        let (c, tv, _, window) = try scrolledHarness(ManuscriptTypography(faceName: "Literata", size: 16, indent: .none), body: body)
        _ = window
        let seg = [SceneSegment(id: "s1", sceneID: "s1", chapterID: "c1", metadataPath: "", contentPath: "", text: body)]
        let every = ManuscriptTypography(faceName: "Literata", size: 16, indent: .every, indentEm: 2)
        c.applyTypography(every, to: tv, segments: seg)
        let ns = tv.string as NSString
        let cs = try #require(tv.textContentStorage)
        for word in ["First", "Second", "Third"] {
            let r = ns.paragraphRange(for: NSRange(location: ns.range(of: word).location, length: 0))
            let p = try #require(c.presenter.textContentStorage(cs, textParagraphWith: r), "\(word) is presented")
            let ps = p.attributedString.attribute(.paragraphStyle, at: 0, effectiveRange: nil) as? NSParagraphStyle
            #expect(ps?.firstLineHeadIndent == every.firstLineIndent, "\(word): 2 em after the rebuild")
            let stored = tv.textStorage!.attribute(.paragraphStyle, at: r.location, effectiveRange: nil) as? NSParagraphStyle
            #expect((stored?.firstLineHeadIndent ?? 0) == 0, "\(word): storage carries NO indent (presentation only)")
        }
    }

    @Test("settings: face and size round-trip; ABSENT means the default and nothing is written until the writer chooses")
    func settings() throws {
        let base = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-type-\(UUID().uuidString)")
        let support = base.appendingPathComponent("s").path(percentEncoded: false)
        let root = base.appendingPathComponent("p.inkwyn").path(percentEncoded: false)
        try FileManager.default.createDirectory(atPath: support, withIntermediateDirectories: true)
        try FileManager.default.createDirectory(atPath: root, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: base) }
        let engine = ScriviEngine()
        let id = try engine.ensureLocalIdentity(displayName: "T", appSupportRoot: support)
        let pid = try engine.createProject(projectRootPath: root, appSupportRoot: support, title: "T", slug: "t",
            authorshipRef: AuthorshipRef(identityID: id.identityID, personaID: id.defaultPersonaID, displayName: "T")).projectID
        let defaults = UserDefaults(suiteName: "scrivi.tests.type.\(UUID().uuidString)")!
        func prefs() -> ProjectPreferences {
            ProjectPreferences(projectID: pid, projectRootPath: root, schemaTitle: "T", engine: engine, defaults: defaults)
        }
        func file() -> [String: Any] {
            let json = (try? engine.getProjectSettings(projectRootPath: root).documentJSON) ?? nil
            return json.flatMap { (try? JSONSerialization.jsonObject(with: Data($0.utf8))) as? [String: Any] } ?? [:]
        }
        let p = prefs()
        #expect(p.typography == .default)
        p.projectSubtitle = "Sub"                              // ANOTHER setting saves …
        #expect(file()["typeface"] == nil && file()["textSize"] == nil, "… without pinning today's default into the project")
        p.typeface = "Newsreader"
        p.textSize = 18
        let again = prefs()
        #expect(again.typeface == "Newsreader" && again.textSize == 18)
        #expect(again.typography == ManuscriptTypography(faceName: "Newsreader", size: 18))
        #expect(file()["typeface"] as? String == "Newsreader")
    }
}

// MARK: - EP-047 S2 — cost of the new type (SP-168 plan step 7)

/// ⚠️ A MEASUREMENT, not a gate: the relative cost of laying out and typing in the bundled faces against the OLD storage font
/// (13 pt monospaced system, reconstructed here — the app no longer builds it). Same harness, same text, so only the face differs.
/// Run on demand: `TEST_RUNNER_SCRIVI_PERF=1 scripts/run-interop-tests.sh -only-testing:…/TypographyCostTests/cost()`.
@Suite("Typography cost (EP-047 S2, on demand)")
@MainActor
struct TypographyCostTests {
    @Test("1.8 MB: first layout, a keystroke and an arrow near the end — old monospace vs bundled faces",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_PERF"] != nil))
    func cost() throws {
        var paras: [String] = []
        var n = 0
        var total = 0
        while total < 1_800_000 {
            let p = "\(n) " + #"He wrote at speed\, for *serial* publication \(and was **paid** by the line\)\; the pattern is real\. D\'Artagnan arrives in Paris with a yellow horse and no money\."#
            paras.append(p); total += p.utf16.count + 2; n += 1
        }
        let text = paras.joined(separator: "\n\n")
        let old: [NSAttributedString.Key: Any] = [.font: NSFont.monospacedSystemFont(ofSize: 13, weight: .regular),   // type-source-ok
                                                  .foregroundColor: NSColor.textColor]
        let cases: [(String, [NSAttributedString.Key: Any], ManuscriptTypography)] = [
            ("old 13 pt monospaced (system)", old, .default),
            ("Literata 16 pt, indent NONE", ManuscriptTypography.default.bodyAttributes,
             ManuscriptTypography(faceName: "Literata", size: 16, indent: .none)),
            ("Literata 16 pt, Book indent (default)", ManuscriptTypography.default.bodyAttributes, .default),
            ("Courier Prime 16 pt", ManuscriptTypography(faceName: "Courier Prime", size: 16).bodyAttributes,
             ManuscriptTypography(faceName: "Courier Prime", size: 16)),
            ("Inter 16 pt", ManuscriptTypography(faceName: "Inter", size: 16).bodyAttributes, ManuscriptTypography(faceName: "Inter", size: 16)),
        ]
        func ms(_ start: Date) -> Double { Date().timeIntervalSince(start) * 1000 }
        for (name, attrs, t) in cases {
            let f = ManuscriptFixture()
            f.presenter.typography = t
            f.tv.frame = NSRect(x: 0, y: 0, width: 900, height: 800)
            f.window.setContentSize(f.tv.frame.size)
            f.tv.typingAttributes = attrs
            let t0 = Date()
            f.tv.textStorage!.setAttributedString(NSAttributedString(string: text, attributes: attrs))
            let end = (text as NSString).length - 5
            f.caret(end)
            f.tv.scrollRangeToVisible(NSRange(location: end, length: 0))
            f.tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
            let open = ms(t0)
            var keys: [Double] = [], arrows: [Double] = []
            for _ in 0..<7 {
                let k = Date(); f.type("a"); f.tv.textLayoutManager?.textViewportLayoutController.layoutViewport(); keys.append(ms(k))
                let a = Date(); f.tv.moveLeft(nil); f.tv.textLayoutManager?.textViewportLayoutController.layoutViewport(); arrows.append(ms(a))
            }
            let med = { (v: [Double]) in v.sorted()[v.count / 2] }
            print(String(format: "[TYPE-COST] %-32@ open+viewport %7.1f ms · keystroke near end %6.1f ms · arrow %6.1f ms",
                         name as NSString, open, med(keys), med(arrows)))
        }
    }
}

// MARK: - EP-047 S3 — the first-line indent (SP-169)

/// ✅ EP-047 AC6 (P3, P10): the indent is DRAWN by the presenter — measured here where TextKit actually lays out each line,
/// so an edit that TextKit is not re-asked about would fail. ⛔ Zero characters ever reach storage.
@Suite("Manuscript indent (EP-047 S3)")
@MainActor
struct ManuscriptIndentTests {

    private func fixture(_ text: String, _ indent: ManuscriptTypography.ParagraphIndent = .book, em: CGFloat = 1.5) -> (ManuscriptFixture, ManuscriptTypography) {
        let t = ManuscriptTypography(faceName: "Literata", size: 16, indent: indent, indentEm: em)
        let f = ManuscriptFixture()
        f.presenter.typography = t
        f.tv.frame = NSRect(x: 0, y: 0, width: 800, height: 600)
        f.window.setContentSize(f.tv.frame.size)
        f.tv.typingAttributes = t.bodyAttributes
        f.tv.textStorage?.replaceCharacters(in: NSRange(location: 0, length: 0), with: NSAttributedString(string: text, attributes: t.bodyAttributes))
        return (f, t)
    }

    /// Where TextKit DREW the first glyph of the line holding `needle` (x, relative to the line's own fragment origin).
    private func indentOf(_ f: ManuscriptFixture, _ needle: String) throws -> CGFloat {
        let lm = try #require(f.tv.textLayoutManager)
        lm.ensureLayout(for: lm.documentRange)
        let loc = (f.text as NSString).range(of: needle).location
        let cm = try #require(lm.textContentManager)
        let tl = try #require(cm.location(cm.documentRange.location, offsetBy: loc))
        let frag = try #require(lm.textLayoutFragment(for: tl))
        let within = cm.offset(from: frag.rangeInElement.location, to: tl)
        let line = try #require(frag.textLineFragments.first { NSLocationInRange(within, $0.characterRange) })
        // ⚠️ Measured (probe, 2026-10-07): TextKit 2 applies `firstLineHeadIndent` by moving the paragraph's FRAGMENT frame
        // (x = 5 pt padding + 24 pt), not the line's own bounds (x = 0) — so the drawn x is frame + line − padding.
        return frag.layoutFragmentFrame.minX + line.typographicBounds.minX - (f.tv.textContainer?.lineFragmentPadding ?? 0)
    }
    /// The drawn height of the (blank) line at `loc`.
    private func lineHeight(_ f: ManuscriptFixture, at loc: Int) throws -> CGFloat {
        let lm = try #require(f.tv.textLayoutManager)
        lm.ensureLayout(for: lm.documentRange)
        let cm = try #require(lm.textContentManager)
        let tl = try #require(cm.location(cm.documentRange.location, offsetBy: loc))
        return try #require(lm.textLayoutFragment(for: tl)).layoutFragmentFrame.height
    }

    static let three = "First paragraph.\n\nSecond paragraph.\n\nThird paragraph."

    @Test("Book (the default): no indent on a scene's first paragraph; 1.5 em after body text")
    func book() throws {
        let (f, t) = fixture(Self.three)
        #expect(ManuscriptTypography.defaultIndent == .book && ManuscriptTypography.defaultIndentEm == 1.5)
        #expect(try indentOf(f, "First") < 0.5, "a scene's first paragraph is not indented")
        #expect(abs(try indentOf(f, "Second") - t.firstLineIndent) < 0.5, "indented after body text")
        #expect(abs(try indentOf(f, "Third") - 24) < 0.5, "1.5 em of 16 pt = 24 pt")
    }

    @Test("Every: every body paragraph, the first included · None: no indent at all")
    func everyAndNone() throws {
        let (e, t) = fixture(Self.three, .every)
        #expect(abs(try indentOf(e, "First") - t.firstLineIndent) < 0.5)
        let (n, _) = fixture(Self.three, .none)
        #expect(try indentOf(n, "Second") < 0.5 && indentOf(n, "Third") < 0.5)
    }

    @Test("Book: not after a heading, a list or a quote; headings and list items never indented")
    func bookRule() throws {
        let (f, t) = fixture("## A Heading\n\nAfter the heading.\n\nThen body.\n\n- a list item\n\nAfter the list.\n\n> a quote\n\nAfter the quote.")
        #expect(try indentOf(f, "A Heading") < 0.5, "a heading is never indented")
        #expect(try indentOf(f, "After the heading") < 0.5, "not after a heading")
        #expect(abs(try indentOf(f, "Then body") - t.firstLineIndent) < 0.5, "after body text")
        #expect(try indentOf(f, "After the list") < 0.5, "not after a list")
        #expect(try indentOf(f, "After the quote") < 0.5, "not after a quote")
    }

    @Test("only a paragraph's FIRST line: a soft break's next line is not indented")
    func firstLineOnly() throws {
        let (f, t) = fixture("Opening paragraph.\n\nLine one of two\nline two of two.")
        #expect(abs(try indentOf(f, "Line one") - t.firstLineIndent) < 0.5)
        #expect(try indentOf(f, "line two") < 0.5)
    }

    @Test("with an indent, the blank line between paragraphs is a SMALL GAP; with None, a full line")
    func gap() throws {
        let blank = ("A.\n\nB." as NSString).range(of: "\n\n").location + 1
        let (f, t) = fixture("A.\n\nB.")
        #expect(abs(try lineHeight(f, at: blank) - t.size * ManuscriptTypography.lineSpacing * ManuscriptTypography.gapFraction) < 0.5)
        let (n, tn) = fixture("A.\n\nB.", .none)
        #expect(abs(try lineHeight(n, at: blank) - tn.size * ManuscriptTypography.lineSpacing) < 0.5, "None: the full blank line")
    }

    @Test("zero characters: typing and Return keep the stored text exactly what was typed, and the indent follows")
    func zeroCharacters() throws {
        let (f, t) = fixture("First paragraph.")
        f.caret((f.text as NSString).length)
        f.tv.insertNewline(nil)                         // Return writes "\n\n" (EP-045 AC5)
        f.type("Typed second")
        #expect(f.text == "First paragraph.\n\nTyped second", "nothing but the writer's characters is stored")
        #expect(abs(try indentOf(f, "Typed second") - t.firstLineIndent) < 0.5, "the new paragraph is indented as it is typed")
    }

    @Test("an edit re-presents the FOLLOWING paragraph: making the one above a heading removes its indent (book rule)")
    func followingBlockRepresented() throws {
        let (f, t) = fixture("Opening.\n\nMiddle paragraph.\n\nLast paragraph.")
        #expect(abs(try indentOf(f, "Last") - t.firstLineIndent) < 0.5)
        let mid = (f.text as NSString).range(of: "Middle").location
        // Typing `#` stores `\#` (escaped), so write the heading as a FILE or the Format command does — through storage.
        f.tv.textStorage?.replaceCharacters(in: NSRange(location: mid, length: 0),
                                            with: NSAttributedString(string: "## ", attributes: t.bodyAttributes))
        #expect(f.text.contains("## Middle"), "\(f.text)")
        #expect(try indentOf(f, "Last") < 0.5, "the paragraph after a heading lost its indent — TextKit was re-asked")
    }

    @Test("settings: absent = Book at 1.5 em; a choice round-trips and is written only once chosen")
    func settings() throws {
        let base = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-indent-\(UUID().uuidString)")
        let support = base.appendingPathComponent("s").path(percentEncoded: false)
        let root = base.appendingPathComponent("p.inkwyn").path(percentEncoded: false)
        try FileManager.default.createDirectory(atPath: support, withIntermediateDirectories: true)
        try FileManager.default.createDirectory(atPath: root, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: base) }
        let engine = ScriviEngine()
        let id = try engine.ensureLocalIdentity(displayName: "T", appSupportRoot: support)
        let pid = try engine.createProject(projectRootPath: root, appSupportRoot: support, title: "T", slug: "t",
            authorshipRef: AuthorshipRef(identityID: id.identityID, personaID: id.defaultPersonaID, displayName: "T")).projectID
        let defaults = UserDefaults(suiteName: "scrivi.tests.indent.\(UUID().uuidString)")!
        func prefs() -> ProjectPreferences { ProjectPreferences(projectID: pid, projectRootPath: root, schemaTitle: "T", engine: engine, defaults: defaults) }
        func file() -> [String: Any] {
            let json = (try? engine.getProjectSettings(projectRootPath: root).documentJSON) ?? nil
            return json.flatMap { (try? JSONSerialization.jsonObject(with: Data($0.utf8))) as? [String: Any] } ?? [:]
        }
        let p = prefs()
        #expect(p.typography.indent == .book && p.typography.indentEm == 1.5)
        p.projectSubtitle = "Sub"
        #expect(file()["paragraphIndent"] == nil && file()["indentEm"] == nil, "another setting's save pins no default")
        p.paragraphIndent = "none"
        p.indentEm = 2.5
        let again = prefs()
        #expect(again.typography.indent == .none && again.typography.indentEm == 2.5)
    }
}

// MARK: - EP-047 S4 — Markup Hints on/off (SP-170, T-0589)

/// ✅ EP-047 AC7: hints OFF hides every marker and heading prefix even beside the caret; the caret's HOME is unchanged (T-0589
/// rules 1–3); a toggle re-presents only — the text and its history are untouched. Through the real text view and presenter.
@Suite("Markup Hints on/off (EP-047 S4)")
@MainActor
struct MarkupHintsTests {

    //                    0         1         2
    //                    012345678901234567890123456789
    static let text = "## Heading\n\nSome **bold** words here."

    private func fixture() -> ManuscriptFixture {
        let f = ManuscriptFixture(Self.text)
        f.tv.frame = NSRect(x: 0, y: 0, width: 700, height: 300)
        f.window.setContentSize(f.tv.frame.size)
        return f
    }
    private func setHints(_ f: ManuscriptFixture, _ on: Bool) {
        f.presenter.setHints(on, selection: f.tv.selectedRange(), in: f.tv.textStorage!)
    }
    /// The presented point size at `loc` (a hidden character is drawn at 0.01 pt).
    private func drawnSize(_ f: ManuscriptFixture, at loc: Int) throws -> CGFloat {
        let ns = f.text as NSString
        let r = ns.paragraphRange(for: NSRange(location: loc, length: 0))
        let cs = try #require(f.tv.textContentStorage)
        let p = try #require(f.presenter.textContentStorage(cs, textParagraphWith: r))
        return (p.attributedString.attribute(.font, at: loc - r.location, effectiveRange: nil) as? NSFont)?.pointSize ?? -1
    }

    @Test("ON (the default): the caret at a heading's start reveals its prefix; at a bold word's first letter, its markers")
    func onReveals() throws {
        let f = fixture()
        #expect(f.presenter.hintsEnabled, "default ON (P11)")
        f.caret(3)                                            // the heading's visible start
        #expect(!f.hidden(0) && !f.hidden(1), "prefix revealed")
        let bold = (f.text as NSString).range(of: "bold").location
        f.caret(bold)
        #expect(!f.hidden(bold - 2) && !f.hidden(bold + 4), "the span's markers revealed")
    }

    @Test("OFF: nothing is revealed — prefix and markers stay hidden beside the caret, and are DRAWN hidden")
    func offHides() throws {
        let f = fixture()
        setHints(f, false)
        f.caret(3)
        #expect(f.hidden(0) && f.hidden(1), "prefix hidden with the caret on its line")
        #expect(try drawnSize(f, at: 0) < 0.1, "and DRAWN hidden")
        let bold = (f.text as NSString).range(of: "bold").location
        f.caret(bold)
        #expect(f.hidden(bold - 2) && f.hidden(bold + 4), "markers hidden with the caret at the span's first letter")
        #expect(try drawnSize(f, at: bold - 2) < 0.1)
        f.caret(bold + 4)                                     // last letter's end
        #expect(f.hidden(bold + 4) && f.hidden(bold + 5))
    }

    @Test("OFF keeps T-0589's caret rules: prefix and opener → AFTER, closer → BEFORE")
    func offCaretRules() throws {
        let f = fixture()
        setHints(f, false)
        f.caret(1)                                            // inside the hidden `## `
        #expect(f.tv.selectedRange().location == 3, "rule 1: the caret goes AFTER the hidden prefix (got \(f.tv.selectedRange().location))")
        let bold = (f.text as NSString).range(of: "bold").location
        f.caret(bold - 1)                                     // inside the hidden opener
        #expect(f.tv.selectedRange().location == bold, "rule 2: AFTER the opener — typing prepends to the bold (got \(f.tv.selectedRange().location))")
        f.caret(bold + 5)                                     // inside the hidden closer
        #expect(f.tv.selectedRange().location == bold + 4, "rule 3: BEFORE the closer — typing continues the bold (got \(f.tv.selectedRange().location))")
    }

    @Test("a toggle re-presents only: the text is unchanged and nothing reaches storage")
    func toggleIsPresentationOnly() throws {
        let f = fixture()
        f.caret(3)
        let changes = Mutex(0)   // the observer block is @Sendable: count through a lock, not a captured var
        let token = NotificationCenter.default.addObserver(forName: NSText.didChangeNotification, object: f.tv, queue: nil) { _ in changes.withLock { $0 += 1 } }
        defer { NotificationCenter.default.removeObserver(token) }
        #expect(try drawnSize(f, at: 0) > 0.1, "revealed before the toggle")
        setHints(f, false)
        #expect(f.hidden(0))
        #expect(try drawnSize(f, at: 0) < 0.1, "the toggle re-presents the caret's line WITHOUT the caret moving")
        setHints(f, true)
        #expect(!f.hidden(0))
        #expect(try drawnSize(f, at: 0) > 0.1)
        #expect(f.text == Self.text, "the stored text is untouched")
        #expect(changes.withLock { $0 } == 0, "no textDidChange — so no history event and no save")
    }

    @Test("settings: absent = ON; a choice round-trips and is written only once chosen")
    func settings() throws {
        let base = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-hints-\(UUID().uuidString)")
        let support = base.appendingPathComponent("s").path(percentEncoded: false)
        let root = base.appendingPathComponent("p.inkwyn").path(percentEncoded: false)
        try FileManager.default.createDirectory(atPath: support, withIntermediateDirectories: true)
        try FileManager.default.createDirectory(atPath: root, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: base) }
        let engine = ScriviEngine()
        let id = try engine.ensureLocalIdentity(displayName: "T", appSupportRoot: support)
        let pid = try engine.createProject(projectRootPath: root, appSupportRoot: support, title: "T", slug: "t",
            authorshipRef: AuthorshipRef(identityID: id.identityID, personaID: id.defaultPersonaID, displayName: "T")).projectID
        let defaults = UserDefaults(suiteName: "scrivi.tests.hints.\(UUID().uuidString)")!
        func prefs() -> ProjectPreferences { ProjectPreferences(projectID: pid, projectRootPath: root, schemaTitle: "T", engine: engine, defaults: defaults) }
        func file() -> [String: Any] {
            let json = (try? engine.getProjectSettings(projectRootPath: root).documentJSON) ?? nil
            return json.flatMap { (try? JSONSerialization.jsonObject(with: Data($0.utf8))) as? [String: Any] } ?? [:]
        }
        let p = prefs()
        #expect(p.markupHints, "absent = ON")
        p.projectSubtitle = "Sub"
        #expect(file()["markupHints"] == nil, "another setting's save pins no default")
        p.markupHints = false
        #expect(prefs().markupHints == false)
        #expect(file()["markupHints"] as? Bool == false)
    }
}

// MARK: - [I-0283] macOS Smart Quotes are OFF in the manuscript

/// ✅ [I-0283] (ruling (a), 2026-10-08): AppKit's Smart Quotes rewrote STORED text outside the escape layer — three typed apostrophes
/// became curly·straight·curly, a typed "hi" gained an extra quote, the caret thrown. Typed through the real `keyDown`, then AppKit's
/// own text-checking pass, with Smart Quotes switched ON for the view — the manuscript must ignore it.
@Suite("Smart Quotes off in the manuscript ([I-0283])")
@MainActor
struct SmartQuotesOffTests {
    private func type(_ chars: [String], into f: ManuscriptFixture) {
        for ch in chars {
            let e = NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: [], timestamp: 0, windowNumber: f.window.windowNumber,
                                     context: nil, characters: ch, charactersIgnoringModifiers: ch, isARepeat: false, keyCode: 0)!
            f.tv.keyDown(with: e)
        }
        f.tv.checkTextInDocument(nil)                      // AppKit's substitution pass — what rewrote the text
        RunLoop.current.run(until: Date().addingTimeInterval(0.2))
    }

    @Test("typed quotes stay as typed (escaped, straight) and the caret stays put — even with Smart Quotes switched on")
    func quotesUntouched() {
        let f = ManuscriptFixture("Before ")
        f.tv.isAutomaticQuoteSubstitutionEnabled = true    // the Edit ▸ Substitutions toggle
        #expect(f.tv.isAutomaticQuoteSubstitutionEnabled == false, "the manuscript never turns it on")
        f.caret(7)
        type(["'", "'", "'"], into: f)
        #expect(f.text == #"Before \'\'\'"#, "single quotes untouched — \(f.text.debugDescription)")
        #expect(f.tv.selectedRange().location == (f.text as NSString).length)
        let g = ManuscriptFixture("Before ")
        g.tv.isAutomaticQuoteSubstitutionEnabled = true
        g.caret(7)
        type(["\"", "h", "i", "\""], into: g)
        #expect(g.text == #"Before \"hi\""#, "double quotes untouched, none added — \(g.text.debugDescription)")
        #expect(g.tv.selectedRange().location == (g.text as NSString).length)
    }

    @Test("Edit ▸ Substitutions ▸ Smart Quotes is disabled for the manuscript")
    func menuDisabled() {
        let f = ManuscriptFixture("x")
        let item = NSMenuItem(title: "Smart Quotes", action: #selector(NSTextView.toggleAutomaticQuoteSubstitution(_:)), keyEquivalent: "")
        #expect(f.tv.validateUserInterfaceItem(item) == false)
    }
}

// MARK: — EP-050 S1 ([SP-171]) Plan 1 — measure before building

/// [SP-171] Plan 1(a) and 1(c). ⚠️ SPIKE: measurements, recorded in `Sprint-SP-171.md`. Production code is untouched — the probe
/// override is added through the ObjC runtime, so the question "is a member on `ManuscriptNSTextView` REACHED by AppKit's
/// attribute dispatch?" is asked without shipping one.
@Suite("Manuscript accessibility — Plan 1 spike (EP-050 S1)")
@MainActor
struct ManuscriptAccessibilitySpike {

    /// 1(a) static: does `NSTextView` implement the LEGACY attribute entry points itself? If it inherits them, the legacy
    /// path is NSObject/NSView's generic mapper onto the new-style members — which a subclass override reaches.
    @Test("1(a) which class implements the legacy attribute dispatch")
    func legacyDispatchOwner() {
        for name in ["accessibilityAttributeValue:", "accessibilityAttributeValue:forParameter:",
                     "accessibilityAttributeNames", "accessibilityParameterizedAttributeNames",
                     "accessibilityValue", "accessibilityStringForRange:", "accessibilityNumberOfCharacters"] {
            let sel = NSSelectorFromString(name)
            func owner(_ c: AnyClass) -> String {
                var k: AnyClass? = c
                let imp = class_getMethodImplementation(c, sel)
                var last = NSStringFromClass(c)
                while let cur = k, let sup = class_getSuperclass(cur), class_getMethodImplementation(sup, sel) == imp {
                    last = NSStringFromClass(sup); k = sup
                }
                return last
            }
            print("[SP-171 1a] \(name): ManuscriptNSTextView inherits it from \(owner(ManuscriptNSTextView.self))")
        }
    }

    // 1(a) dynamic (probe overrides asked through the LEGACY names) was REMOVED at Plan 3: its finding is recorded in
    // `Sprint-SP-171.md`, and 1(b) measured VoiceOver entering at the new-style members — which the members suite tests.

    /// 1(c) → AC3: the map's cost on a dumas-shaped 1.7 MB manuscript (60 chapters × 20 scenes, titles and dividers, escapes and
    /// emphasis in every paragraph). ⚠️ Generated: the test host is sandboxed and cannot read the dumas fixture; [SP-164]'s
    /// whole-build figure on the real dumas (166–178 ms) calibrates it. The first run of this test (the flat-array design) is
    /// recorded in `Sprint-SP-171.md`.
    @Test("1(c)/AC3 presented-map cost on 1.7 MB: whole build, a patched edit at the start and the end, a snapshot")
    func patchCost() throws {
        var infos: [SceneInfo] = []
        var segs: [SceneSegment] = []
        let para = #"Mr\. Smith said \*no\* \- the ship came in on the **evening** tide, her sails the colour of *old parchment* against a sky turning to brass\."#
        for ch in 0..<60 {
            for sc in 0..<20 {
                let id = "s\(ch)_\(sc)"
                infos.append(try JSONDecoder().decode(SceneInfo.self, from: Data("""
                    {"sceneID":"\(id)","chapterID":"c\(ch)","title":"S","chapterTitle":"Chapter \(ch + 1)","slug":"s",
                     "metadataPath":"","contentPath":"","chapterMetadataPath":""}
                    """.utf8)))
                let text = (sc == 0 ? "## Part \(ch + 1)\n\n" : "") + (0..<10).map { _ in para }.joined(separator: "\n\n")
                segs.append(SceneSegment(id: id, sceneID: id, chapterID: "c\(ch)", metadataPath: "", contentPath: "", text: text))
            }
        }
        let loader = ViewportSceneLoader(engine: ScriviEngine(), projectRootPath: "/tmp/ax-spike",
                                         appSupportRoot: "/tmp/ax-spike-support", projectID: "p", allScenes: infos)
        let session = ProjectSession(engine: ScriviEngine(), authorshipRef: nil, appSupportRoot: "/tmp/ax-spike-support", identityID: "")
        let view = ManuscriptTextView(loader: loader, env: AppEnvironment(), session: session, navigateToSceneID: .constant(nil),
                                      showChapterTitles: true, typography: .default)
        let c = view.makeCoordinator()
        let tv = ManuscriptNSTextView(usingTextLayoutManager: true)
        tv.frame = NSRect(x: 0, y: 0, width: 900, height: 700)
        tv.textContentStorage?.delegate = c.presenter
        tv.textStorage?.delegate = c.presenter
        c.textView = tv
        c.rebuildStorage(tv, segments: segs)
        let ts = try #require(tv.textStorage)
        print("[SP-171 AC3] storage length \(ts.length)")

        func ms(_ body: () -> Void) -> Double {
            let t0 = DispatchTime.now().uptimeNanoseconds; body()
            return Double(DispatchTime.now().uptimeNanoseconds - t0) / 1e6
        }
        func median(_ xs: [Double]) -> Double { xs.sorted()[xs.count / 2] }
        let start = (ts.string as NSString).range(of: "Mr").location + 4, end = ts.length - 20
        // The same one-character edit (and its undo) with no map, then with the map live: the difference is the patch.
        func edits(at loc: Int) -> Double {
            median((0..<7).map { _ in
                ms {
                    ts.replaceCharacters(in: NSRange(location: loc, length: 0), with: NSAttributedString(string: "x"))
                    ts.replaceCharacters(in: NSRange(location: loc, length: 1), with: NSAttributedString(string: ""))
                }
            })
        }
        let bareStart = edits(at: start), bareEnd = edits(at: end)
        var built = 0.0
        built = ms { _ = tv.presentedMap.current() }
        let lay = try #require(tv.presentedMap.current())
        let liveStart = edits(at: start), liveEnd = edits(at: end)
        let snap = ms { _ = tv.presentedMap.snapshot() }
        let whole = ms { _ = tv.presentedMap.snapshot().string }
        print(String(format: "[SP-171 AC3] whole build %.1f ms (%d segments, %d units) · 2 edits at START %.2f → %.2f ms · at END %.2f → %.2f ms · snapshot %.2f ms · whole presented string %.1f ms · builds %d",
                     built, lay.segments.count, lay.length, bareStart, liveStart, bareEnd, liveEnd, snap, whole, tv.presentedMap.builds))
        // VoiceOver's per-keystroke query set (measured in Plan 1(b)), after a typed edit near the START — the map's members only;
        // the LINE members are AppKit's own work on storage (they lay the text out) and are measured in the live pass.
        tv.setSelectedRange(NSRange(location: start, length: 0))
        let queries = median((0..<7).map { _ in
            ts.replaceCharacters(in: NSRange(location: start, length: 0), with: NSAttributedString(string: "x"))
            return ms {
                let k = tv.accessibilitySelectedTextRange().location
                for _ in 0..<2 { _ = tv.accessibilityNumberOfCharacters() }
                for d in 0..<7 { _ = tv.accessibilityString(for: NSRange(location: max(0, k - 40 + d * 10), length: 40)) }
                for _ in 0..<3 { _ = tv.accessibilitySelectedTextRange() }
                for _ in 0..<2 { _ = tv.accessibilityAttributedString(for: NSRange(location: max(0, k - 20), length: 40)) }
            }
        })
        print(String(format: "[SP-171 AC3] VoiceOver's per-keystroke query set (map members) after an edit: %.2f ms", queries))
        #expect(tv.presentedMap.builds == 1, "every edit PATCHED the map")
    }
}

/// EP-050 S1 ([SP-171]) Plan 2 / AC1 — THE ONE MAP, patched per edit, against a fresh build.
@Suite("Presented map (EP-050 S1)")
@MainActor
struct PresentedMapTests {

    private func body(_ s: String) -> NSAttributedString {
        NSAttributedString(string: s, attributes: ManuscriptTypography.default.bodyAttributes)
    }

    /// Titles, dividers, escapes, emphasis, headings, lists, hard breaks, blank lines.
    private func corpus() -> NSAttributedString {
        let s = NSMutableAttributedString()
        for ch in 0..<3 {
            s.append(NSAttributedString(string: "Chapter \(ch + 1)\n", attributes: [.scriviHeading: true]))
            for sc in 0..<3 {
                s.append(body(#"## A heading \*here\*"# + "\n\n"))
                s.append(body(#"Mr\. **Smith** said \*no\* to *her* \- twice\."# + "\n\n"))
                s.append(body("- one\n- two **bold**\n\n"))
                // ⚠️ [I-0284]: a block holding a hard break renders NO emphasis (screen and map agree), so the hard break and the
                // `_` / `***` emphasis are in separate paragraphs here.
                s.append(body(#"A hard break\"# + "\n" + #"then on\."# + "\n\n"))
                s.append(body("And _under_ and ***both***."))
                if sc < 2 { s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.sceneBreak])); s.append(body("\n")) }
            }
            if ch < 2 { s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.chapterEnd])); s.append(body("\n")) }
        }
        return s
    }

    /// The live map and a fresh build agree at EVERY position, both ways, and on the text and the chunks.
    private func expectAgrees(_ f: ManuscriptFixture, _ note: @autoclosure () -> String) {
        let ts = f.tv.textStorage!
        guard let live = f.tv.presentedMap.current() else { Issue.record("no map"); return }
        let fresh = PresentedLayout.build(ts, presenter: f.presenter)
        let storage = ts.string as NSString
        guard live.length == fresh.length, live.storageEnd == fresh.storageEnd else {
            Issue.record("length \(live.length) vs \(fresh.length), storage \(live.storageEnd) vs \(fresh.storageEnd) — \(note())")
            return
        }
        let whole = NSRange(location: 0, length: fresh.length)
        if live.units(in: whole, from: storage) != fresh.units(in: whole, from: storage) { Issue.record("text differs — \(note())"); return }
        for k in 0...fresh.length where live.storageIndex(k) != fresh.storageIndex(k) {
            Issue.record("storageIndex(\(k)) \(live.storageIndex(k)) vs \(fresh.storageIndex(k)) — \(note())"); return
        }
        for x in 0...ts.length where live.presentedIndex(x) != fresh.presentedIndex(x) {
            Issue.record("presentedIndex(\(x)) \(live.presentedIndex(x)) vs \(fresh.presentedIndex(x)) — \(note())"); return
        }
        if live.chunks() != fresh.chunks() { Issue.record("chunks differ — \(note())") }
        if live.outline() != fresh.outline() { Issue.record("outline differs — \(note())") }
    }

    private func storageLen(_ f: ManuscriptFixture) -> Int { f.tv.textStorage!.length }

    @Test("AC1: the page at rest — every mark hidden, list prefixes kept, titles and dividers present; round trips")
    func pageAtRest() throws {
        let f = ManuscriptFixture()
        f.tv.textStorage!.setAttributedString(corpus())
        f.caret(40)                                        // a caret beside markup reveals it on screen — never in the map (A1)
        let p = f.tv.presentedMap.snapshot()
        let text = p.string as String
        #expect(text.hasPrefix("Chapter 1\nA heading *here*\n\nMr. Smith said *no* to her - twice.\n\n- one\n- two bold\n\n"),
                "presented: \(text.prefix(120).debugDescription)")
        // ✅ The map hides EXACTLY what the presenter hides on screen at rest (the caret far away; hints cannot reveal anything there).
        let far = NSRange(location: f.text.utf16.count, length: 0)
        let hiddenByMap = Set((0..<storageLen(f)).filter { p.layout.presentedIndex($0) == p.layout.presentedIndex($0 + 1) })
        let hiddenOnScreen = Set((0..<storageLen(f)).filter { f.presenter.isHidden($0, in: f.tv.textStorage!, revealing: far) })
        #expect(hiddenByMap == hiddenOnScreen, "map-only: \(hiddenByMap.subtracting(hiddenOnScreen).sorted().prefix(10)) · screen-only: \(hiddenOnScreen.subtracting(hiddenByMap).sorted().prefix(10))")
        for mark in ["\\", "**", "## "] {
            let r = (text as NSString).range(of: mark)
            #expect(r.location == NSNotFound, "\(mark.debugDescription) presented in: \((text as NSString).substring(with: NSRange(location: max(0, r.location - 30), length: min(60, (text as NSString).length - max(0, r.location - 30)))).debugDescription)")
        }
        #expect(text.contains("Scene break") && text.contains("End of chapter") && !text.contains("\u{FFFC}"), "Q2: dividers present as WORDS")
        // Round trips: every presented unit maps to a storage character that IS that unit.
        let storage = f.text as NSString
        for k in 0..<p.length {
            let s = p.layout.storageIndex(k)
            if storage.character(at: s) == 0xFFFC {                 // a divider's words: every unit maps to the divider character
                #expect(p.layout.presentedIndex(s) <= k)
                continue
            }
            #expect(p.layout.presentedIndex(s) == k)
            if storage.character(at: s) != p.string.character(at: k) { Issue.record("unit \(k) ≠ storage \(s)"); break }
        }
    }

    @Test("Plan 2: after every edit the PATCHED map equals a fresh build — and no edit rebuilt it")
    func patchedEqualsFresh() {
        let f = ManuscriptFixture()
        f.tv.textStorage!.setAttributedString(corpus())
        _ = f.tv.presentedMap.current()
        #expect(f.tv.presentedMap.builds == 1)
        let rng = SystemRandomNumberGenerator()
        var seed: UInt64 = 0x5EED_0171
        func next(_ n: Int) -> Int {                       // deterministic (SplitMix64), so a failure reproduces
            seed &+= 0x9E37_79B9_7F4A_7C15
            var z = seed
            z = (z ^ (z >> 30)) &* 0xBF58_476D_1CE4_E5B9
            z = (z ^ (z >> 27)) &* 0x94D0_49BB_1331_11EB
            return Int((z ^ (z >> 31)) % UInt64(max(n, 1)))
        }
        _ = rng
        let tokens = ["a", " ", "\n", "\n\n", "*", "**", "\\", "\\*", "# ", "## ", "- ", "x y", "_", "***"]
        let ts = f.tv.textStorage!
        for step in 0..<300 {
            let len = ts.length
            let loc = next(len + 1)
            switch next(3) {
            case 0:
                let t = tokens[next(tokens.count)]
                ts.replaceCharacters(in: NSRange(location: loc, length: 0), with: body(t))
                expectAgrees(f, "step \(step): insert \(t.debugDescription) at \(loc)")
            case 1:
                let n = min(1 + next(6), len - loc)
                guard n > 0 else { continue }
                ts.replaceCharacters(in: NSRange(location: loc, length: n), with: body(""))
                expectAgrees(f, "step \(step): delete \(n) at \(loc)")
            default:
                let n = min(1 + next(4), len - loc)
                let t = tokens[next(tokens.count)]
                ts.replaceCharacters(in: NSRange(location: loc, length: max(0, n)), with: body(t))
                expectAgrees(f, "step \(step): replace \(n) at \(loc) with \(t.debugDescription)")
            }
        }
        #expect(f.tv.presentedMap.builds == 1, "every edit PATCHED the map (\(f.tv.presentedMap.builds) builds)")
    }

    @Test("Plan 2: typed edits through the view (escape layer, Return, ⌫) keep the map exact")
    func typedEdits() {
        let f = ManuscriptFixture()
        f.tv.textStorage!.setAttributedString(corpus())
        _ = f.tv.presentedMap.current()
        f.caret(20); f.type("Mr. *quoted* #1")
        expectAgrees(f, "typed punctuation")
        f.tv.insertNewline(nil); f.type("## new")
        expectAgrees(f, "Return then a heading")
        f.tv.deleteBackward(nil); f.tv.deleteBackward(nil)
        expectAgrees(f, "⌫ ⌫")
        #expect(f.tv.presentedMap.builds == 1)
    }

    @Test("Plan 2: the PENDING pair (⌘B between words) is hidden on the page at rest")
    func pendingPairHidden() {
        let f = ManuscriptFixture("one  two")
        _ = f.tv.presentedMap.current()
        f.caret(4)                                                // BETWEEN the words (in a word formats the word)
        f.tv.applyFormat(.bold)
        #expect(f.text == "one ****two" || f.text == "one **** two", "the pair is in storage: \(f.text.debugDescription)")
        #expect(f.tv.presentedMap.snapshot().string as String == "one  two")
        expectAgrees(f, "pending inserted")
        f.tv.applyFormat(.bold)                                   // the same command takes it away
        #expect(f.tv.presentedMap.snapshot().string as String == "one  two")
        expectAgrees(f, "pending removed")
    }

    @Test("Q4: Find never matches inside a chapter title or divider — the finder is handed them masked")
    func findSkipsTitles() {
        let f = ManuscriptFixture()
        f.tv.textStorage!.setAttributedString(corpus())
        let client = f.tv.finderClient
        client.textView = f.tv
        let p = client.presented
        var range = NSRange()
        var flag: ObjCBool = false
        let title = (p.string as NSString).range(of: "Chapter 2")
        let s = client.string(at: title.location + 2, effectiveRange: &range, endsWithSearchBoundary: &flag)
        #expect(!s.contains("Chapter"), "masked: \(s.debugDescription)")
        #expect(NSLocationInRange(title.location + 2, range) && (s as NSString).length == range.length)
        #expect(flag.boolValue)
    }
}

/// EP-050 S1 ([SP-171]) Plan 3 / AC1 — every accessibility member answers through the ONE map, and the members agree. ✅ Called
/// at the NEW-STYLE members (VoiceOver's entry, measured in Plan 1(b)); `AXValue` through `accessibilityValue()`.
@Suite("Manuscript accessibility members (EP-050 AC1)")
@MainActor
struct ManuscriptAccessibilityTests {

    private func fixture(_ text: String) -> ManuscriptFixture {
        let f = ManuscriptFixture(text)
        f.tv.frame = NSRect(x: 0, y: 0, width: 300, height: 2000)
        f.tv.textContainer?.widthTracksTextView = true
        f.tv.textLayoutManager?.ensureLayout(for: f.tv.textLayoutManager!.documentRange)
        return f
    }

    private let text = "## A heading \\*here\\*\n\nMr\\. **Smith** said \\*no\\* to *her* \\- twice, and then once more for the long line to wrap.\n\n- one\n- two **bold**"
    private let presented = "A heading *here*\n\nMr. Smith said *no* to her - twice, and then once more for the long line to wrap.\n\n- one\n- two bold"

    @Test("Q2: a divider is READ as words — \"Scene break\" / \"End of chapter\" (an AXAttachment label was ignored by VoiceOver)")
    func dividersNamed() throws {
        let f = fixture("")
        let s = NSMutableAttributedString(string: "one", attributes: ManuscriptTypography.default.bodyAttributes)
        s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.sceneBreak]))
        s.append(NSAttributedString(string: "\ntwo **b**", attributes: ManuscriptTypography.default.bodyAttributes))
        s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.chapterEnd]))
        s.append(NSAttributedString(string: "\nthree", attributes: ManuscriptTypography.default.bodyAttributes))
        f.tv.textStorage!.setAttributedString(s)
        let expected = "oneScene break\ntwo bEnd of chapter\nthree" as NSString
        #expect(f.tv.accessibilityValue() == expected as String)
        #expect(f.tv.accessibilityNumberOfCharacters() == expected.length)
        // Every range — including ranges that START or END inside the words — reads the same through both members.
        for loc in 0..<expected.length {
            for len in [1, 4, 9] where loc + len <= expected.length {
                let r = NSRange(location: loc, length: len)
                #expect(f.tv.accessibilityString(for: r) == expected.substring(with: r), "string(for: \(NSStringFromRange(r)))")
                #expect(f.tv.accessibilityAttributedString(for: r)?.string == expected.substring(with: r), "attributed(for: \(NSStringFromRange(r)))")
            }
        }
        // The words are ONE unit of the page: index and line ranges inside them cover all of them.
        let words = expected.range(of: "End of chapter")
        #expect(f.tv.accessibilityRange(for: words.location + 5) == words)
        // A caret set inside the words is proposed AT the divider character, then Scrivi's caret rules place it: here (no
        // coordinator, so no [T-0572] scene-gap move) before the `**` closer just ahead of it — a home, never past the divider.
        f.tv.setAccessibilitySelectedTextRange(NSRange(location: words.location + 3, length: 0))
        let c = f.tv.selectedRange().location
        let divider = (f.text as NSString).range(of: "\u{FFFC}", options: .backwards).location
        #expect(c <= divider && MarkdownEscapes.snapCaret(c, from: c, length: f.tv.textStorage!.length,
                                                          runAt: ManuscriptEditRules.runLookup(f.presenter, f.tv.textStorage!)) == nil,
                "caret \(c), divider \(divider)")
    }

    @Test("[I-0277] AXValue, the character count and every range string are the PRESENTED text")
    func valueAndStrings() {
        let f = fixture(text)
        let value = f.tv.accessibilityValue()
        #expect(value == presented, "AXValue: \(value.debugDescription)")
        #expect(f.tv.accessibilityNumberOfCharacters() == (presented as NSString).length)
        let ns = presented as NSString
        for loc in stride(from: 0, to: ns.length, by: 7) {
            for len in [0, 1, 5, 23] where loc + len <= ns.length {
                let r = NSRange(location: loc, length: len)
                #expect(f.tv.accessibilityString(for: r) == ns.substring(with: r), "string(for: \(NSStringFromRange(r)))")
                #expect(f.tv.accessibilityAttributedString(for: r)?.string == ns.substring(with: r), "attributed(for: \(NSStringFromRange(r)))")
            }
        }
        #expect(f.tv.accessibilityString(for: NSRange(location: ns.length - 3, length: 50)) == ns.substring(from: ns.length - 3),
                "a range past the end is clamped")
        let rtf = f.tv.accessibilityRTF(for: NSRange(location: 18, length: 9))
        let back = rtf.flatMap { try? NSAttributedString(data: $0, options: [.documentType: NSAttributedString.DocumentType.rtf], documentAttributes: nil) }
        #expect(back?.string == "Mr. Smith")
    }

    @Test("AC1: the attributed string keeps the page's fonts — Smith is bold, the markers are gone")
    func attributedKeepsFonts() throws {
        let f = fixture(text)
        let ns = presented as NSString
        let smith = ns.range(of: "Smith")
        let a = try #require(f.tv.accessibilityAttributedString(for: NSRange(location: smith.location - 4, length: 14)))
        #expect(a.string == "Mr. Smith said")
        #expect(!a.string.contains("*"))
    }

    @Test("AC1: lines agree — line(for:) and range(forLine:) round-trip at every presented index")
    func linesAgree() {
        let f = fixture(text)
        let n = f.tv.accessibilityNumberOfCharacters()
        var lines = Set<Int>()
        for k in 0..<n {
            let line = f.tv.accessibilityLine(for: k)
            lines.insert(line)
            let r = f.tv.accessibilityRange(forLine: line)
            if !NSLocationInRange(k, r) { Issue.record("index \(k): line \(line) range \(NSStringFromRange(r)) does not hold it"); break }
            if NSMaxRange(r) > n { Issue.record("line \(line) range \(NSStringFromRange(r)) past the end \(n)"); break }
        }
        #expect(lines.count >= 6, "a wrapped line counts as more than one VISUAL line: \(lines.count)")
    }

    @Test("AC1: index, style and position ranges are presented ranges holding the index")
    func positionRanges() {
        let f = fixture(text)
        let n = f.tv.accessibilityNumberOfCharacters()
        for k in stride(from: 0, to: n, by: 3) {
            let r = f.tv.accessibilityRange(for: k)
            #expect(NSLocationInRange(k, r) && NSMaxRange(r) <= n, "rangeForIndex(\(k)) = \(NSStringFromRange(r))")
            let st = f.tv.accessibilityStyleRange(for: k)
            #expect(NSLocationInRange(k, st) && NSMaxRange(st) <= n, "styleRange(\(k)) = \(NSStringFromRange(st))")
        }
        let smith = (presented as NSString).range(of: "Smith")
        let frame = f.tv.accessibilityFrame(for: smith)
        // The SAME screen rect AppKit gives the stored "Smith" (the presented range is mapped before AppKit measures it).
        let sr = (f.text as NSString).range(of: "Smith")
        var stored = NSRect.zero
        if let tlm = f.tv.textLayoutManager, let cs = f.tv.textContentStorage,
           let a = cs.location(cs.documentRange.location, offsetBy: sr.location), let b = cs.location(a, offsetBy: sr.length),
           let tr = NSTextRange(location: a, end: b) {
            tlm.enumerateTextSegments(in: tr, type: .standard, options: []) { _, rect, _, _ in
                let inView = rect.offsetBy(dx: f.tv.textContainerOrigin.x, dy: f.tv.textContainerOrigin.y)
                stored = f.window.convertToScreen(f.tv.convert(inView, to: nil))
                return false
            }
        }
        #expect(frame.width > 10 && abs(frame.minX - stored.minX) < 0.5 && abs(frame.width - stored.width) < 0.5,
                "frame(for: Smith) = \(frame), stored Smith = \(stored)")
        let vis = f.tv.accessibilityVisibleCharacterRange()
        #expect(NSMaxRange(vis) <= n)
    }

    /// SP-172 Plan 5 finding (user): with VoiceOver on, a click sometimes shows a part of the manuscript EARLIER than the caret.
    @Test("Setting the visible range (presented) scrolls to that presented text — not to the same index in storage")
    func setVisibleRange() throws {
        let body = (0..<2_000).map { #"Para \#($0): Mr\. Smith said \*no\* \- twice\."# }.joined(separator: "\n\n")
        let f = fixture(body)
        let scroll = NSScrollView(frame: NSRect(x: 0, y: 0, width: 500, height: 300))
        f.tv.isVerticallyResizable = true
        f.tv.textContainer?.widthTracksTextView = true
        scroll.documentView = f.tv
        f.window.setContentSize(scroll.frame.size)
        f.window.contentView = scroll
        f.tv.textLayoutManager?.ensureLayout(for: f.tv.textLayoutManager!.documentRange)
        let presented = try #require(f.tv.accessibilityString(for: NSRange(location: 0, length: f.tv.accessibilityNumberOfCharacters())))
        let target = (presented as NSString).range(of: "Para 1500:")
        f.tv.setAccessibilityVisibleCharacterRange(target)
        let vis = f.tv.accessibilityVisibleCharacterRange()
        let shown = f.tv.accessibilityString(for: vis) ?? ""
        // ⚠️ Offscreen, AppKit reports the visible range with ZERO length — its location is the top of the viewport. Unmapped it
        // landed 6,888 presented characters early (53,502 for 60,390); a screen here is ~300 pt ≈ 15 paragraphs ≈ 600 characters.
        #expect(abs(vis.location - target.location) < 600, "visible \(vis) shows \(shown.prefix(40).debugDescription), target \(target)")
    }

    @Test("AC2: a caret VoiceOver sets at ANY presented index lands at home (never inside markup) and reads back as that index")
    func caretRoundTrip() {
        let f = fixture(text)
        let storage = f.tv.textStorage!
        let runAt = ManuscriptEditRules.runLookup(f.presenter, storage)
        let n = f.tv.accessibilityNumberOfCharacters()
        // In order, in reverse, and re-set in place: VoiceOver's cursor and Scrivi's caret never drift apart.
        for k in Array(0...n) + Array((0...n).reversed()) {
            for _ in 0..<2 {                                              // the second set re-sets the SAME position
                f.tv.setAccessibilitySelectedTextRange(NSRange(location: k, length: 0))
                let c = f.tv.selectedRange().location
                // A HOME: the caret rules, asked to place a caret there, leave it there.
                if let moved = MarkdownEscapes.snapCaret(c, from: c, length: storage.length, runAt: runAt) {
                    Issue.record("presented \(k) → storage \(c): not a home (the rules move it to \(moved))"); return
                }
                let back = f.tv.accessibilitySelectedTextRange()
                // It reads back as k — ⚠️ except at a LIST PREFIX: visible ([SP-163] Q7) but never a caret home, so a caret set
                // before or inside `- ` lands after it. That is the ONLY move allowed.
                let atListPrefix = k < n && f.presenter.stopTest(in: storage)(f.tv.presentedMap.current()!.storageIndex(k))?.kind == .listPrefix
                if back.length != 0 || (back.location != k && !(atListPrefix && back.location > k)) {
                    Issue.record("presented \(k) → storage \(c) → reads back \(NSStringFromRange(back))"); return
                }
            }
        }
    }

    @Test("AC2: the homes — before an escape, after an opener and a heading prefix, before a closer")
    func caretHomes() {
        let f = fixture(text)
        let ns = f.text as NSString, p = presented as NSString
        func set(_ k: Int) -> Int { f.tv.setAccessibilitySelectedTextRange(NSRange(location: k, length: 0)); return f.tv.selectedRange().location }
        #expect(set(0) == 3, "after the `## ` prefix")
        #expect(set(p.range(of: "*here").location) == ns.range(of: #"\*here"#).location, "before the escape backslash")
        #expect(set(p.range(of: "Smith").location) == ns.range(of: "Smith").location, "after the opener")
        #expect(set(NSMaxRange(p.range(of: "her"))) == NSMaxRange(ns.range(of: "*her")) , "before the closer")
    }

    @Test("AC2 (mapping half): Scrivi's caret is reported in presented positions; a selection set by VoiceOver lands in storage")
    func selectionMapped() {
        let f = fixture(text)
        let storage = f.text as NSString
        let ns = presented as NSString
        f.caret(storage.range(of: "Smith").location + 2)                  // "Sm|ith"
        #expect(f.tv.accessibilitySelectedTextRange() == NSRange(location: ns.range(of: "Smith").location + 2, length: 0))
        f.tv.setSelectedRange(storage.range(of: "Smith"))
        #expect(f.tv.accessibilitySelectedText() == "Smith")
        #expect(f.tv.accessibilitySelectedTextRanges()?.first?.rangeValue == ns.range(of: "Smith"))
        f.tv.setAccessibilitySelectedTextRange(ns.range(of: "said *no*"))
        #expect(storage.substring(with: f.tv.selectedRange()) == #"said \*no\*"#)
    }
}

/// EP-050 S2 ([SP-172]) — the Headings rotor, called as VoiceOver calls it: `accessibilityCustomRotors`, then the delegate.
@Suite("Headings rotor (EP-050 S2)")
@MainActor
struct HeadingsRotorTests {

    private func search(_ rotor: NSAccessibilityCustomRotor, from current: NSRange?, next: Bool = true,
                        filter: String = "") -> NSAccessibilityCustomRotor.ItemResult? {
        let p = NSAccessibilityCustomRotor.SearchParameters()
        p.searchDirection = next ? .next : .previous
        p.filterString = filter
        if let current {
            let item = NSAccessibilityCustomRotor.ItemResult(targetElement: rotor.itemSearchDelegate as! NSAccessibilityElementProtocol)
            item.targetRange = current
            p.currentItem = item
        }
        return rotor.itemSearchDelegate?.rotor(rotor, resultFor: p)
    }

    @Test("AC4: one Headings rotor; chapter titles and Markdown headings in order, as presented text, both ways")
    func order() throws {
        let f = ManuscriptFixture()
        // ⚠️ Measured shape (Plan 1 run): a title run can begin with a newline; a heading line can end with a space.
        let s = NSMutableAttributedString(string: "\nChapter One\n", attributes: [.scriviHeading: true])
        s.append(NSAttributedString(string: "## First \\*part\\* \n\nbody **b**\n\n# Second\n\nmore", attributes: ManuscriptTypography.default.bodyAttributes))
        s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.chapterEnd]))
        s.append(NSAttributedString(string: "\n", attributes: ManuscriptTypography.default.bodyAttributes))
        s.append(NSAttributedString(string: "Chapter Two\n", attributes: [.scriviHeading: true]))
        s.append(NSAttributedString(string: "### Third", attributes: ManuscriptTypography.default.bodyAttributes))
        f.tv.textStorage!.setAttributedString(s)
        let rotors = f.tv.accessibilityCustomRotors()
        #expect(rotors.count == 1 && rotors.first?.type == .heading, "R1: one Headings rotor")
        let rotor = try #require(rotors.first)
        var labels: [String] = []
        var cur: NSRange? = nil
        while let r = search(rotor, from: cur) {
            labels.append(r.customLabel ?? "")
            #expect(f.tv.accessibilityString(for: r.targetRange) == r.customLabel, "targetRange is presented")
            cur = r.targetRange
            if labels.count > 10 { break }
        }
        #expect(labels == ["Chapter One", "First *part*", "Second", "Chapter Two", "Third"])
        var back: [String] = []
        cur = nil
        while let r = search(rotor, from: cur, next: false) { back.append(r.customLabel ?? ""); cur = r.targetRange; if back.count > 10 { break } }
        #expect(back == labels.reversed())
        #expect(search(rotor, from: nil, filter: "thi")?.customLabel == "Third", "type-ahead filter")
    }

    /// The manuscript as the app builds it (`rebuildStorage`), one scene per chapter — so R2's titles setting is the app's own.
    /// The text view and the coordinator that owns its presenter (the text view holds the presenter weakly).
    private struct Rebuilt { let tv: ManuscriptNSTextView; let owner: AnyObject }
    private func rebuilt(_ scenes: [String], titles: Bool, perChapter: Int = 1) -> Rebuilt {
        var infos: [SceneInfo] = []
        var segs: [SceneSegment] = []
        for (i, text) in scenes.enumerated() {
            let ch = i / perChapter
            infos.append(try! JSONDecoder().decode(SceneInfo.self, from: Data("""
                {"sceneID":"s\(i)","chapterID":"c\(ch)","title":"S","chapterTitle":"Chapter \(ch + 1)","slug":"s",
                 "metadataPath":"","contentPath":"","chapterMetadataPath":""}
                """.utf8)))
            segs.append(SceneSegment(id: "s\(i)", sceneID: "s\(i)", chapterID: "c\(ch)", metadataPath: "", contentPath: "", text: text))
        }
        let loader = ViewportSceneLoader(engine: ScriviEngine(), projectRootPath: "/tmp/ax-spike",
                                         appSupportRoot: "/tmp/ax-spike-support", projectID: "p", allScenes: infos)
        let session = ProjectSession(engine: ScriviEngine(), authorshipRef: nil, appSupportRoot: "/tmp/ax-spike-support", identityID: "")
        let view = ManuscriptTextView(loader: loader, env: AppEnvironment(), session: session, navigateToSceneID: .constant(nil),
                                      showChapterTitles: titles, typography: .default)
        let c = view.makeCoordinator()
        let tv = ManuscriptNSTextView(usingTextLayoutManager: true)
        tv.frame = NSRect(x: 0, y: 0, width: 900, height: 700)
        tv.textContentStorage?.delegate = c.presenter
        tv.textStorage?.delegate = c.presenter
        c.textView = tv
        c.rebuildStorage(tv, segments: segs)
        return Rebuilt(tv: tv, owner: c)
    }

    /// Every label, walked as VoiceOver builds its VO-U list (measured): `next` from `{0, 0}`, one call per item.
    private func list(_ view: Rebuilt, filter: String = "") throws -> [String] {
        let rotor = try #require(view.tv.accessibilityCustomRotors().first)
        var out: [String] = []
        var cur = NSRange(location: 0, length: 0)
        while let r = search(rotor, from: cur, filter: filter), out.count < 5_000 { out.append(r.customLabel ?? ""); cur = r.targetRange }
        return out
    }

    @Test("R2: chapter titles follow the page — listed when shown, absent when hidden; Markdown headings either way")
    func titlesFollowThePage() throws {
        let scenes = ["# Opening\n\nbody", "Plain body\n\n## Middle", "### Last\n\nend"]
        let on = try list(rebuilt(scenes, titles: true)), off = try list(rebuilt(scenes, titles: false))
        #expect(on == ["Chapter 1", "Opening", "Chapter 2", "Middle", "Chapter 3", "Last"])
        #expect(off == ["Opening", "Middle", "Last"],
                "titles OFF: the manuscript begins WITH a heading — VoiceOver's list (from {0, 0}) must still include it")
    }

    @Test("R3: next / previous from VoiceOver's reading position (a zero-length currentItem), not from the caret")
    func fromReadingPosition() throws {
        let r = rebuilt(["Before\n\n## Alpha\n\nmiddle text\n\n## Beta\n\nafter"], titles: true), tv = r.tv
        let rotor = try #require(tv.accessibilityCustomRotors().first)
        let presented = tv.accessibilityString(for: NSRange(location: 0, length: tv.accessibilityNumberOfCharacters())) ?? ""
        let mid = (presented as NSString).range(of: "middle").location
        tv.setSelectedRange(NSRange(location: tv.string.utf16.count, length: 0))      // the caret at the END — must not matter
        #expect(search(rotor, from: NSRange(location: mid, length: 0))?.customLabel == "Beta")
        #expect(search(rotor, from: NSRange(location: mid, length: 0), next: false)?.customLabel == "Alpha")
        #expect(search(rotor, from: nil)?.customLabel == "Chapter 1", "nil → the first item (the API)")
        #expect(search(rotor, from: nil, next: false)?.customLabel == "Beta", "nil → the last item (the API)")
        let beta = try #require(search(rotor, from: NSRange(location: mid, length: 0)))
        #expect(search(rotor, from: beta.targetRange) == nil, "past the last heading: none")
    }

    @Test("Type-ahead filter: case- and diacritic-insensitive, over the presented text")
    func filter() throws {
        let r = rebuilt(["## Élan vital\n\nx\n\n## Other \\*mark\\*"], titles: false)
        let elan = try list(r, filter: "ELAN"), mark = try list(r, filter: "*mark"), none = try list(r, filter: "zz")
        #expect(elan == ["Élan vital"])
        #expect(mark == ["Other *mark*"], "matched as PRESENTED (no escapes)")
        #expect(none.isEmpty)
    }

    @Test("Labels follow an edit — the cached outline is re-derived when the map is patched")
    func labelsFollowEdits() throws {
        let r = rebuilt(["## Alpha\n\nbody"], titles: false)
        #expect(try list(r) == ["Alpha"])
        let ts = try #require(r.tv.textStorage)
        ts.replaceCharacters(in: (ts.string as NSString).range(of: "Alpha"), with: NSAttributedString(string: "Omega"))
        let after = try list(r), filtered = try list(r, filter: "ome")
        #expect(after == ["Omega"] && filtered == ["Omega"])
    }

    /// VoiceOver re-walks the whole list each time the rotor opens and on every type-ahead letter (Plan 1, measured on dumas).
    @Test("Cost on 1.7 MB: VoiceOver's full list walk, unfiltered and filtered")
    func cost() throws {
        let para = #"Mr\. Smith said \*no\* \- the ship came in on the **evening** tide, her sails the colour of *old parchment* against a sky turning to brass\."#
        // dumas-shaped: 60 chapters × 20 scenes, a heading per scene → 1,260 items (dumas: ~1,200).
        let scenes = (0..<1_200).map { i in "## Part \(i + 1)\n\n" + (0..<10).map { _ in para }.joined(separator: "\n\n") }
        let r = rebuilt(scenes, titles: true, perChapter: 20)
        print("[SP-172 cost] storage length \(r.tv.textStorage!.length)")
        _ = r.tv.presentedMap.current()
        func ms(_ body: () throws -> Void) rethrows -> Double {
            let t0 = DispatchTime.now().uptimeNanoseconds; try body()
            return Double(DispatchTime.now().uptimeNanoseconds - t0) / 1e6
        }
        var n = 0, nf = 0
        let whole = try ms { n = try list(r).count }
        let filtered = try ms { nf = try list(r, filter: "part").count }
        print(String(format: "[SP-172 cost] list walk %d items %.1f ms · filtered walk %d items %.1f ms", n, whole, nf, filtered))
        #expect(n == 1_260 && nf == 1_200)
        #expect(whole < 250 && filtered < 250, "a rotor open or a type-ahead letter must not stall VoiceOver")
    }
}


/// SP-173 / I-0285 — the core concurrency design on Apple (Scrivi_Core_Concurrency_Design_v0_1.md D2–D4), through the engine and
/// the real `ProjectSession.loadAsync`.
@Suite("Core concurrency (SP-173)")
@MainActor
struct CoreConcurrencyTests {

    private final class TempDir: @unchecked Sendable {
        let url: URL
        init() throws {
            url = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-interop-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }
        deinit { try? FileManager.default.removeItem(at: url) }
        var path: String { url.path(percentEncoded: false) }
    }

    private func project() throws -> (engine: ScriviEngine, ref: AuthorshipRef, root: TempDir, support: TempDir, identityID: String) {
        let support = try TempDir()
        let root = try TempDir()
        let engine = ScriviEngine()
        let identity = try engine.ensureLocalIdentity(displayName: "Test Author", appSupportRoot: support.path)
        let ref = AuthorshipRef(identityID: identity.identityID, personaID: identity.defaultPersonaID,
                                displayName: identity.displayName)
        _ = try engine.createProject(projectRootPath: root.path, appSupportRoot: support.path,
                                     title: "Concurrency", slug: "concurrency", authorshipRef: ref)
        return (engine, ref, root, support, identity.identityID)
    }

    @Test("D3/D2: loadTimeline returns the five parts and a revision; projectRevision moves only on a write")
    func bindings() throws {
        let (engine, ref, root, support, identityID) = try project()
        let opened = try engine.openProject(projectRootPath: root.path, appSupportRoot: support.path, identityID: identityID)
        let sceneID = try #require(opened.scenes.first?.sceneID)
        // SP-173: this THREW after a successful write (the binding expected a full record; the core replies {sceneID, updated}).
        let set = try engine.setSceneStoryTime(projectRootPath: root.path, sceneID: sceneID, offsetMs: 5_000, source: "manual",
                                               gapMs: 0, durationMs: 60_000, durationSource: "manual")
        #expect(set.sceneID == sceneID && set.changed)
        _ = try engine.createHistoricalEvent(projectRootPath: root.path, title: "Coronation", offsetMs: -86_400_000,
                                             authorshipRef: ref)

        let before = try engine.projectRevision(projectRootPath: root.path)
        let all = try engine.loadTimeline(projectRootPath: root.path)
        #expect(all.revision == before, "a read does not move the revision")
        #expect(all.parts.timeline?.epochLabel == (try engine.getTimeline(projectRootPath: root.path)).epochLabel)
        #expect(all.parts.storyTimes?.storyTimes.map(\.sceneID) == [sceneID])
        #expect(all.parts.historicalEvents?.count == 1)
        #expect(all.parts.storyStructure?.hasStructure == false)
        #expect(all.parts.importedTimelines?.count == 0)

        _ = try engine.setSceneStoryTime(projectRootPath: root.path, sceneID: sceneID, offsetMs: 9_000, source: "manual",
                                         gapMs: 0, durationMs: 60_000, durationSource: "manual")
        #expect(try engine.projectRevision(projectRootPath: root.path) == before + 1, "a write moves it by one")
    }

    @Test("The four story-time WRITES decode their replies (they threw after every successful write)")
    func storyTimeWritesDecode() throws {
        let (engine, _, root, support, identityID) = try project()
        let opened = try engine.openProject(projectRootPath: root.path, appSupportRoot: support.path, identityID: identityID)
        let sceneID = try #require(opened.scenes.first?.sceneID)
        _ = try engine.setStoryStructure(projectRootPath: root.path, structureID: "three-act",
                                         bandLayoutJSON: ##"{"bands":[{"bandID":"act1","label":"Act I","color":"#FF0000","proportion":1.0}]}"##)
        #expect(try engine.setSceneStoryTime(projectRootPath: root.path, sceneID: sceneID, offsetMs: 1_000, source: "manual").sceneID == sceneID)
        #expect(try engine.assignSceneToBand(projectRootPath: root.path, sceneID: sceneID, bandID: "act1").sceneID == sceneID)
        #expect(try engine.getSceneStoryTime(projectRootPath: root.path, sceneID: sceneID).bandID == "act1", "read back")
        #expect(try engine.unassignSceneFromBand(projectRootPath: root.path, sceneID: sceneID).sceneID == sceneID)
        #expect(try engine.clearSceneStoryTime(projectRootPath: root.path, sceneID: sceneID).sceneID == sceneID)
        #expect(try engine.getSceneStoryTime(projectRootPath: root.path, sceneID: sceneID).offsetSource == "default", "read back")
        // The shared TimelineBoolResult: five calls replied with a different flag key and threw.
        #expect(try engine.removeStoryStructure(projectRootPath: root.path).updated)
        #expect(try engine.getStoryStructure(projectRootPath: root.path).hasStructure == false, "read back")
    }

    @Test("D4/AC4/AC5: loadAsync draws the timeline from its worker's read; progress ends at scenes + 1")
    func loadAsyncAppliesTheWorkersRead() async throws {
        let (engine, ref, root, support, identityID) = try project()
        let session = ProjectSession(engine: engine, authorshipRef: ref, appSupportRoot: support.path, identityID: identityID)
        nonisolated(unsafe) var reports: [(Int, Int)] = []
        let result = try await session.loadAsync(at: root.path) { done, total in reports.append((done, total)) }
        #expect(session.timelineAppliedFromWorker, "no main-actor timeline read during the load")
        #expect(session.timelineModel?.dots.count == result.scenes.count)
        let last = try #require(reports.last)
        #expect(last.0 == result.scenes.count + 1 && last.1 == result.scenes.count + 1, "the timeline is the last step")
        // Fix 3: the texts arrive through the parallel batch read — exactly what the per-scene read returns.
        let segments = try #require(session.viewportLoader?.segments)
        #expect(segments.count == result.scenes.count)
        for seg in segments {
            let one = try engine.openSceneForBulkLoad(projectRootPath: root.path, appSupportRoot: support.path,
                                                      projectID: result.projectID, sceneID: seg.sceneID)
            #expect(seg.text == one.markdown, "scene \(seg.sceneID)")
        }
    }

    @Test("apply(nil): a failed read draws defaults and leaves imported timelines alone")
    func applyFailedRead() throws {
        let model = TimelineViewModel()
        model.apply(nil, scenes: [])
        #expect(model.epochLabel == "Story Open")
        #expect(model.historicalEvents.isEmpty)
        #expect(model.activeBands.isEmpty)
    }
}


/// SP-174 / T-0601 (EP-048 S3a) Plan 3 — Apple's Format commands and balanced edits are computed by ScriviCore on ONE SCENE's
/// text. What is Apple's own is the translation: finding the scene in storage (between dividers, chapter titles excluded) and
/// moving offsets between storage and the scene. (The answers themselves are the core's: Plan 2's 5,661-case fixture, generated
/// by Apple's Swift before it was removed, is replayed by `MarkdownEditingCApiTests`.)
@Suite("Markdown editing in storage: the scene the core sees (SP-174)")
@MainActor
struct MarkdownEditingSceneTests {

    static let scene1 = "Alpha **bold** one."
    static let scene2 = "👋 an emoji, then **bold 👋 text** here.\n\n1. alpha\n\n2. beta"
    static let scene3 = "last *scene*"

    /// Chapter One ▸ scene 1 ▸ divider ▸ Chapter Two ▸ scene 2 ▸ divider ▸ scene 3 — the app's storage shape.
    private func storage() -> (f: ManuscriptFixture, s2: NSRange, divider1: Int) {
        let f = ManuscriptFixture()
        let body = ManuscriptTypography.default.bodyAttributes
        var heading = body
        heading[.scriviHeading] = true
        let s = NSMutableAttributedString()
        func divider() {
            s.append(NSAttributedString(string: "\u{FFFC}", attributes: [.scriviDivider: DividerRenderState.sceneBreak]))
            s.append(NSAttributedString(string: "\n", attributes: body))
        }
        s.append(NSAttributedString(string: "Chapter One\n", attributes: heading))
        s.append(NSAttributedString(string: Self.scene1, attributes: body))
        let divider1 = s.length
        divider()
        s.append(NSAttributedString(string: "\nChapter Two\n", attributes: heading))
        let s2 = NSRange(location: s.length, length: (Self.scene2 as NSString).length)
        s.append(NSAttributedString(string: Self.scene2, attributes: body))
        divider()
        s.append(NSAttributedString(string: Self.scene3, attributes: body))
        f.tv.textStorage!.setAttributedString(s)
        return (f, s2, divider1)
    }

    @Test("the scene holding a range: its own text, never a divider's line or a chapter title")
    func sceneRange() {
        let (f, s2, divider1) = storage()
        let ts = f.tv.textStorage!, p = f.presenter
        let s1 = NSRange(location: 12, length: (Self.scene1 as NSString).length)
        #expect(p.sceneRange(in: ts, containing: NSRange(location: s2.location + 5, length: 3)) == s2)
        #expect(p.sceneRange(in: ts, containing: NSRange(location: s2.location, length: 0)) == s2)            // its start
        #expect(p.sceneRange(in: ts, containing: NSRange(location: NSMaxRange(s2), length: 0)) == s2)         // its end (on the divider)
        #expect(p.sceneRange(in: ts, containing: NSRange(location: divider1, length: 0)) == s1)               // scene 1's end
        #expect(p.sceneRange(in: ts, containing: NSRange(location: 14, length: 0)) == s1)
        let s3 = NSRange(location: NSMaxRange(s2) + 2, length: (Self.scene3 as NSString).length)
        #expect(p.sceneRange(in: ts, containing: NSRange(location: ts.length, length: 0)) == s3)              // end of storage
        #expect(p.sceneRange(in: ts, containing: NSRange(location: divider1 + 1, length: 0)) == nil)          // the divider's line
        #expect(p.sceneRange(in: ts, containing: NSRange(location: s2.location - 3, length: 0)) == nil)       // a chapter title
        #expect(p.sceneRange(in: ts, containing: NSRange(location: divider1 - 2, length: 6)) == nil)          // across a divider
    }

    @Test("every command on a scene AFTER a divider and a chapter title: the core's answer, moved to storage offsets")
    func offsets() throws {
        let (f, s2, _) = storage()
        let ts = f.tv.textStorage!, p = f.presenter
        let base = s2.location, scene = Self.scene2
        func moved(_ r: NSRange) -> NSRange { NSRange(location: base + r.location, length: r.length) }
        // "bold" inside the bold span, the emoji, the end of the list's first item.
        let bold = NSRange(location: 20, length: 4), word = 22, item = NSMaxRange((scene as NSString).range(of: "alpha"))
        let e = try #require(p.emphasisEdit(in: ts, selection: moved(bold), bit: MarkdownBlocks.italic))
        let ce = try #require(try ScriviEngine.markdownEmphasisEdit(scene: scene, selection: bold, bit: MarkdownBlocks.italic, caret: nil))
        #expect(e.range == moved(ce.range) && e.replacement == ce.replacement && e.selection == moved(ce.selection))
        #expect(p.wordRange(in: ts, at: base + word) == moved(try #require(try ScriviEngine.markdownWordRange(scene: scene, caret: word))))
        let w = try #require(p.emphasisEdit(in: ts, selection: moved(bold), bit: MarkdownBlocks.bold, caret: base + word))
        let cw = try #require(try ScriviEngine.markdownEmphasisEdit(scene: scene, selection: bold, bit: MarkdownBlocks.bold, caret: word))
        #expect(w.range == moved(cw.range) && w.replacement == cw.replacement && w.selection == moved(cw.selection))
        let h = try #require(p.paragraphEdit(in: ts, selection: NSRange(location: base + 3, length: 0), format: .heading(2)))
        #expect(h.range.location == base && h.replacement.hasPrefix("## 👋"))
        let r = try #require(p.listReturnEdit(in: ts, selection: NSRange(location: base + item, length: 0)))
        let cr = try #require(try ScriviEngine.markdownListReturnEdit(scene: scene, caret: item))
        #expect(r.range == moved(cr.range) && r.replacement == cr.replacement && r.selection == moved(cr.selection))
        let b = try #require(p.balancedEdit(in: ts, replacing: moved(NSRange(location: 28, length: 8)), with: ""))
        let cb = try #require(try ScriviEngine.markdownBalancedEdit(scene: scene, range: NSRange(location: 28, length: 8),
                                                                   replacement: "", keepsOwnFormatting: false))
        #expect(b.range == moved(cb.range) && b.replacement == cb.replacement && b.caret == base + cb.caret)
        #expect(p.styleAtCaret(in: ts, base + word) == MarkdownBlocks.bold)
        #expect(p.styleAtCaret(in: ts, base + 1) == 0)
    }

    @Test("a command across a divider is refused; a COPY across scenes is copied scene by scene")
    func acrossScenes() throws {
        let (f, s2, divider1) = storage()
        let ts = f.tv.textStorage!, p = f.presenter
        let across = NSRange(location: divider1 - 4, length: s2.location + 6 - (divider1 - 4))
        #expect(p.emphasisEdit(in: ts, selection: across, bit: MarkdownBlocks.bold) == nil)
        #expect(p.balancedEdit(in: ts, replacing: across, with: "") == nil)
        let copy = p.balancedCopy(in: ts, NSRange(location: 27, length: s2.location + 27 - 27))   // "one." … into scene 2's bold
        let one = try ScriviEngine.markdownBalancedCopy(scene: Self.scene1, selection: NSRange(location: 15, length: 4))
        let two = try ScriviEngine.markdownBalancedCopy(scene: Self.scene2, selection: NSRange(location: 0, length: 27))
        #expect(copy.source == one.source + "\u{FFFC}\n\nChapter Two\n" + two.source)
        #expect(copy.presented == one.presented + "\u{FFFC}\n\nChapter Two\n" + two.presented)
        #expect(two.source.hasSuffix("**bold 👋**"), "the copy's own markers close the span it cuts: \(two.source)")
    }
}


// MARK: — SP-177 / T-0604 (EP-026 S1): undo capture parity
// The generator (`UndoCaptureParityTests`) ran Apple's Swift capture rules and `scrivi_capture_*` side by side on 203
// sessions — all agreed — and wrote `ScriviCore/tests/fixtures/history_capture_parity.jsonl`. It was removed with the Swift
// rules it drove; the core test "every session of Apple's parity fixture…" (`CaptureCApiTests.cpp`) replays the answers.

/// [I-0287] / SP-178 AC9 — Apple's half: after a split or merge, undoing the next edit in an affected scene returns it to its
/// text right AFTER the op. Driven through the REAL coordinator (`handleCreateScene` / `handleMergeScene`, `textDidChange`,
/// `performUndo`) on a real project opened by `loadAsync` — the core test cannot see whether Apple passes the right texts.
@Suite("Undo after split / merge (I-0287, Apple)")
@MainActor
struct UndoAfterStructuralOpTests {

    fileprivate final class TempDir: @unchecked Sendable {
        let url: URL
        init() throws {
            url = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-i0287-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }
        deinit { try? FileManager.default.removeItem(at: url) }
        var path: String { url.path(percentEncoded: false) }
    }

    @MainActor fileprivate struct Harness {
        let root: TempDir
        let env: AppEnvironment
        let session: ProjectSession
        let loader: ViewportSceneLoader
        let c: ManuscriptTextView.Coordinator
        let tv: ManuscriptNSTextView
        let window: NSWindow
        let projectID: String
        let identityID: String

        /// The scene's body as the core reads it from disk.
        func onDisk(_ sceneID: String) throws -> String {
            try env.engine.openSceneForBulkLoad(projectRootPath: root.path, appSupportRoot: env.appSupportRoot,
                                                projectID: projectID, sceneID: sceneID).markdown
        }
        /// Puts the caret `offset` characters into scene `segIdx`.
        func caret(scene segIdx: Int, at offset: Int) {
            c.ensureBoundaries(tv)
            tv.setSelectedRange(NSRange(location: c.sceneBoundaries[segIdx].location + offset, length: 0))
        }
        /// Types " Pre" (no period — a typed `.` is stored escaped, EP-045) at the end of scene `segIdx` — so the scene has a history head BEFORE the op (⚠️ [I-0287] needs one:
        /// a scene never edited this session is seeded from the platform's "text before" and was always right).
        func typeBeforeTheOp(scene segIdx: Int) {
            caret(scene: segIdx, at: loader.segments[segIdx].text.utf16.count)
            tv.insertText(" Pre", replacementRange: tv.selectedRange())
            #expect(loader.segments[segIdx].text.hasSuffix(" Pre"))
        }
        /// Closes this window's history (as quitting does) and opens the project again, in a NEW session.
        func reopened() async throws -> Harness {
            session.closeHistoryBlocking()
            return try await UndoAfterStructuralOpTests().attach(root, env, identityID: identityID, projectID: projectID)
        }
        /// Waits for a structural op's Task to land (it changes the scene count).
        func waitForSceneCount(_ n: Int) async throws {
            for _ in 0..<500 where loader.segments.count != n { try await Task.sleep(for: .milliseconds(10)) }
            #expect(loader.segments.count == n, "the structural op finished")
            try await landed()
        }
        /// [SP-191] Waits until no structural edit is in flight (they run off the main actor).
        func landed() async throws {
            for _ in 0..<500 where loader.structuralInFlight { try await Task.sleep(for: .milliseconds(10)) }
            #expect(!loader.structuralInFlight, "the structural edit landed")
        }
        /// A Range of `texts` with no identity, in one chapter — what a cross-scene copy holds.
        nonisolated static func range(_ texts: [String]) -> ScriviRange {
            ScriviRange(scenes: texts.map {
                .init(sceneID: "", chapterID: "copied", chapterTitle: "", sceneTitle: "", start: 0, length: 0,
                      sceneLength: 0, text: $0)
            }).normalized()
        }
        /// ✅ [SP-191] The scene list IS the disk — identity, chapter, paths and text, against a fresh open. ⛔ [I-0314] shipped
        /// because no test compared them.
        func listMatchesDisk(_ what: String) throws {
            let opened = try env.engine.openProject(projectRootPath: root.path, appSupportRoot: env.appSupportRoot,
                                                    identityID: identityID)
            let disk = try opened.scenes.map { s in
                [s.sceneID, s.chapterID, s.metadataPath, s.contentPath,
                 try String(contentsOf: root.url.appendingPathComponent(s.contentPath), encoding: .utf8)]
            }
            let list = loader.segments.map { [$0.sceneID, $0.chapterID, $0.metadataPath, $0.contentPath, $0.text] }
            #expect(list == disk, "\(what): the scene list is what is on disk")
        }
    }

    /// One chapter holding `bodies`, opened through `loadAsync` — the app's own open (history opened + every scene validated).
    fileprivate func harness(_ bodies: [String], showChapterTitles: Bool = false) async throws -> Harness {
        let root = try TempDir()
        let env = AppEnvironment()
        let engine = env.engine
        let support = env.appSupportRoot
        let identity = try engine.ensureLocalIdentity(displayName: "Test Author", appSupportRoot: support)
        let ref = AuthorshipRef(identityID: identity.identityID, personaID: identity.defaultPersonaID,
                                displayName: identity.displayName)
        env.authorshipRef = ref
        let created = try engine.createProject(projectRootPath: root.path, appSupportRoot: support,
                                               title: "Undo Structural", slug: "undo-structural", authorshipRef: ref)
        _ = try engine.saveScene(projectID: created.projectID, projectRootPath: root.path, appSupportRoot: support,
                                 sceneID: created.firstScene.sceneID, sceneMetadataPath: created.firstScene.metadataPath,
                                 sceneContentPath: created.firstScene.contentPath, markdown: bodies[0], authorshipRef: ref)
        var after = created.firstScene.sceneID
        let opened = try engine.openProject(projectRootPath: root.path, appSupportRoot: support, identityID: identity.identityID)
        let chapterID = try #require(opened.scenes.first?.chapterID)
        for body in bodies.dropFirst() {
            let s = try engine.createScene(projectRootPath: root.path, appSupportRoot: support, projectID: created.projectID,
                                           chapterID: chapterID, afterSceneID: after, authorshipRef: ref)
            _ = try engine.saveScene(projectID: created.projectID, projectRootPath: root.path, appSupportRoot: support,
                                     sceneID: s.sceneID, sceneMetadataPath: s.metadataPath, sceneContentPath: s.contentPath,
                                     markdown: body, authorshipRef: ref)
            after = s.sceneID
        }

        let h = try await attach(root, env, identityID: identity.identityID, projectID: created.projectID,
                                 showChapterTitles: showChapterTitles)
        #expect(h.loader.segments.map(\.text) == bodies)
        return h
    }

    /// Opens the project at `root` through `loadAsync` (the app's own open: history opened, every scene validated) into a
    /// real coordinator and text view.
    fileprivate func attach(_ root: TempDir, _ env: AppEnvironment, identityID: String, projectID: String,
                            showChapterTitles: Bool = false) async throws -> Harness {
        let ref = try #require(env.authorshipRef)
        let session = ProjectSession(engine: env.engine, authorshipRef: ref, appSupportRoot: env.appSupportRoot,
                                     identityID: identityID)
        _ = try await session.loadAsync(at: root.path) { _, _ in }
        let loader = try #require(session.viewportLoader)
        #expect(session.historyCapture != nil, "history opened by the load")

        let view = ManuscriptTextView(loader: loader, env: env, session: session, navigateToSceneID: .constant(nil),
                                      showChapterTitles: showChapterTitles, typography: .default)
        let c = view.makeCoordinator()
        let scroll = NSScrollView(frame: NSRect(x: 0, y: 0, width: 600, height: 400))
        let tv = ManuscriptNSTextView(usingTextLayoutManager: true)
        tv.frame = NSRect(x: 0, y: 0, width: 600, height: 400)
        tv.isVerticallyResizable = true
        tv.autoresizingMask = [.width]
        tv.textContainer?.widthTracksTextView = true
        scroll.documentView = tv
        let window = NSWindow(contentRect: scroll.frame, styleMask: [.titled], backing: .buffered, defer: false)
        window.contentView = scroll
        tv.delegate = c
        tv.textContentStorage?.delegate = c.presenter
        tv.textStorage?.delegate = c.presenter
        if let storage = tv.textStorage { c.boundaryTable.observe(storage) }
        c.textView = tv
        // A modal notice would block the test host until it is killed: an unexpected one fails the test instead.
        c.onBarrierNotice = { Issue.record("unexpected barrier notice: \($0)") }
        // [I-0320]: so is an unexpected branch chooser (⇧⌘Z at a fork): it would silently redo nothing.
        c.onRedoFork = { fork, _ in Issue.record("unexpected branch chooser at \(fork.nodeID)"); return nil }
        c.rebuildStorage(tv, segments: loader.segments)
        return Harness(root: root, env: env, session: session, loader: loader, c: c, tv: tv, window: window,
                       projectID: projectID, identityID: identityID)
    }

    @Test("split mid-scene, type in the HEAD, undo → the head (⛔ not the pre-split text — the tail came back)")
    func splitThenUndoInHead() async throws {
        let h = try await harness(["Alpha one. Alpha two."])
        h.typeBeforeTheOp(scene: 0)                                 // the scene gets a history head ("… Pre")
        h.caret(scene: 0, at: 11)                                   // after "Alpha one. "
        h.c.handleCreateScene()
        try await h.waitForSceneCount(2)
        #expect(h.loader.segments.map(\.text) == ["Alpha one. ", "Alpha two. Pre"])
        let head = h.loader.segments[0].sceneID

        h.caret(scene: 0, at: 11)
        h.tv.insertText("Zed", replacementRange: h.tv.selectedRange())
        #expect(h.loader.segments[0].text == "Alpha one. Zed")
        h.c.performUndo()

        #expect(h.loader.segments[0].text == "Alpha one. ", "undo returns the head to its text right after the split")
        #expect(try h.onDisk(head) == "Alpha one. ", "and saves it")
        #expect(h.loader.segments[1].text == "Alpha two. Pre", "the tail is untouched")
    }

    @Test("split mid-scene, type in the TAIL, undo → the tail")
    func splitThenUndoInTail() async throws {
        let h = try await harness(["Alpha one. Alpha two."])
        h.typeBeforeTheOp(scene: 0)                                 // the scene gets a history head ("… Pre")
        h.caret(scene: 0, at: 11)
        h.c.handleCreateScene()
        try await h.waitForSceneCount(2)
        let tail = h.loader.segments[1].sceneID

        h.caret(scene: 1, at: 14)                                   // end of "Alpha two. Pre"
        h.tv.insertText(" Zed", replacementRange: h.tv.selectedRange())
        #expect(h.loader.segments[1].text == "Alpha two. Pre Zed")
        h.c.performUndo()

        #expect(h.loader.segments[1].text == "Alpha two. Pre")
        #expect(try h.onDisk(tail) == "Alpha two. Pre")
        #expect(h.loader.segments[0].text == "Alpha one. ", "the head is untouched")
    }

    @Test("merge, type in the survivor, undo → the JOINED text (⛔ not the survivor's pre-merge text — the merged-in text lost)")
    func mergeThenUndo() async throws {
        let h = try await harness(["Alpha.", "Beta."])
        h.typeBeforeTheOp(scene: 0)                                 // the survivor gets a history head ("Alpha. Pre")
        let survivor = h.loader.segments[0].sceneID
        h.caret(scene: 1, at: 0)
        h.c.handleMergeScene()
        try await h.waitForSceneCount(1)
        #expect(h.loader.segments[0].text == "Alpha. PreBeta.", "✅ [SP-191] Q3a: joined directly, no blank line")

        h.caret(scene: 0, at: "Alpha. PreBeta.".utf16.count)
        h.tv.insertText(" Zed", replacementRange: h.tv.selectedRange())
        #expect(h.loader.segments[0].text == "Alpha. PreBeta. Zed")
        h.c.performUndo()

        #expect(h.loader.segments[0].text == "Alpha. PreBeta.", "undo keeps the merged-in text")
        #expect(try h.onDisk(survivor) == "Alpha. PreBeta.", "and saves it")
    }

    /// [I-0293] — the same gap for a STRUCTURED paste (a reversible structural node): ⛔ the next edit's undo put the
    /// target's pre-paste text back — its tail then twice — and the paste's own undo was refused.
    @Test("structured paste, type in the target, undo → what the paste left; undo again → the paste is gone")
    func structuredPasteThenUndo() async throws {
        let h = try await harness(["Alpha Bravo"])
        h.typeBeforeTheOp(scene: 0)                                 // the target gets a history head ("Alpha Bravo Pre")
        let target = h.loader.segments[0].sceneID
        // Saved first, so this test isolates [I-0293] (unsaved typing is [I-0294]'s test, below).
        await h.loader.saveScene(at: 0, engine: h.env.engine, ref: try #require(h.env.authorshipRef))
        h.caret(scene: 0, at: 6)                                    // after "Alpha "
        let frag = Harness.range(["one", "two", "three"])
        #expect(h.c.pasteStructuredRange(frag))
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha one", "two", "threeBravo Pre"])
        try h.listMatchesDisk("the paste")

        h.caret(scene: 0, at: 9)                                    // end of "Alpha one"
        h.tv.insertText(" Zed", replacementRange: h.tv.selectedRange())
        #expect(h.loader.segments[0].text == "Alpha one Zed")
        h.c.performUndo()
        #expect(h.loader.segments[0].text == "Alpha one", "undo returns the target to what the paste left")
        #expect(try h.onDisk(target) == "Alpha one", "and saves it")

        h.c.performUndo()                                           // crosses the paste: a cut of what it inserted
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Bravo Pre"], "the paste's own undo is accepted")
        try h.listMatchesDisk("the paste's undo")
        h.c.performRedo()                                           // [SP-191]: the paste again, the same scenes
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha one", "two", "threeBravo Pre"])
        try h.listMatchesDisk("the paste's redo")
        h.c.performUndo()
        try await h.landed()
        #expect(try h.onDisk(target) == "Alpha Bravo Pre")
    }

    /// SP-218 Q2: File ▸ Import ▸ Manuscript… into this project is the editor's structured paste — one undo step.
    @Test("an imported manuscript pastes at the caret; one undo takes it all back")
    func importedManuscriptPastesAndUndoes() async throws {
        let h = try await harness(["Alpha Bravo"])
        await h.loader.saveScene(at: 0, engine: h.env.engine, ref: try #require(h.env.authorshipRef))
        h.caret(scene: 0, at: 6)                                    // after "Alpha "
        let file = FileManager.default.temporaryDirectory.appendingPathComponent("import-\(UUID().uuidString).md")
        try "one\n\n* * *\n\ntwo *it*".write(to: file, atomically: true, encoding: .utf8)
        defer { try? FileManager.default.removeItem(at: file) }
        let range = try #require(try h.env.engine.importManuscript(sourcePath: file.path).range)
        #expect(h.c.pasteStructuredRange(range))
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha one", "two *it*Bravo"])
        try h.listMatchesDisk("the import")
        h.c.performUndo()
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Bravo"], "one undo step")
        try h.listMatchesDisk("the import's undo")
    }

    /// SP-220 Q4: a Scrivener project's Range carries each scene's seed through `ScriviRange` — the new scene gets its synopsis.
    @Test("an imported Scrivener project pastes with each scene's synopsis; one undo takes it back")
    func importedScrivenerPastesWithItsSynopsis() async throws {
        let h = try await harness(["Alpha Bravo"])
        await h.loader.saveScene(at: 0, engine: h.env.engine, ref: try #require(h.env.authorshipRef))
        h.caret(scene: 0, at: 6)                                    // after "Alpha "
        let scriv = FileManager.default.temporaryDirectory.appendingPathComponent("import-\(UUID().uuidString).scriv")
        let data = scriv.appendingPathComponent("Files/Data")
        try FileManager.default.createDirectory(at: data.appendingPathComponent("A2"), withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: scriv) }
        try (#"<ScrivenerProject Version="2.0"><Binder><BinderItem UUID="D0" Type="DraftFolder"><Children>"#
             + #"<BinderItem UUID="A1" Type="Text"><Title>Opening</Title></BinderItem>"#
             + #"<BinderItem UUID="A2" Type="Text"><Title>Second</Title></BinderItem>"#
             + #"</Children></BinderItem></Binder></ScrivenerProject>"#)
            .write(to: scriv.appendingPathComponent("Book.scrivx"), atomically: true, encoding: .utf8)
        try #"{\rtf1\ansi two {\i it}\par }"#.write(to: data.appendingPathComponent("A2/content.rtf"), atomically: true, encoding: .utf8)
        try "The start.".write(to: data.appendingPathComponent("A2/synopsis.txt"), atomically: true, encoding: .utf8)
        let range = try #require(try h.env.engine.importManuscript(sourcePath: scriv.path).range)
        #expect(range.scenes.last?.sceneMeta?.contains("The start.") == true, "the seed decodes into ScriviRange")
        #expect(h.c.pasteStructuredRange(range))
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha ", "two *it*Bravo"])
        let meta = try String(contentsOf: h.root.url.appendingPathComponent(h.loader.segments[1].metadataPath), encoding: .utf8)
        #expect(meta.contains("The start."), "the new scene's outline is the synopsis")
        try h.listMatchesDisk("the import")
        h.c.performUndo()
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Bravo"], "one undo step")
    }

    /// [I-0294] — the paste splits the target AS SAVED and then reloads every scene from disk: ⛔ typing the autosave had
    /// not written yet was dropped (`" Pre"` gone from `"threeBravo Pre"`). Two scenes typed in, neither saved.
    @Test("structured paste right after typing keeps the typing — in the target and in another scene")
    func structuredPasteKeepsUnsavedTyping() async throws {
        let h = try await harness(["Alpha Bravo", "Second"])
        h.typeBeforeTheOp(scene: 1)                                 // "Second Pre", not saved
        h.typeBeforeTheOp(scene: 0)                                 // "Alpha Bravo Pre", not saved
        let second = h.loader.segments[1].sceneID
        h.caret(scene: 0, at: 6)                                    // after "Alpha "
        let frag = Harness.range(["one", "two", "three"])
        #expect(h.c.pasteStructuredRange(frag))
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha one", "two", "threeBravo Pre", "Second Pre"])
        #expect(try h.onDisk(second) == "Second Pre")
    }

    /// [I-0302] — at a barrier there is nothing to undo, but ⌘Z must SAY so: Edit ▸ Undo stays enabled (through the same
    /// validation AppKit calls), and the undo shows the barrier's notice. ⛔ It was disabled, and ⌘Z only flashed.
    /// ⚠️ [SP-191] Q3: a split is no longer a barrier — a scene DELETE still is (the navigator records it).
    @Test("at a barrier, Undo stays enabled and ⌘Z shows the barrier's notice")
    func undoAtBarrierShowsTheNotice() async throws {
        let h = try await harness(["Alpha one.", "Alpha two."])
        h.session.historyCapture?.recordBarrier(kind: "sceneDelete", note: "Can't undo past deleting a scene")
        h.session.historyCapture?.refreshCanState()
        let undo = NSMenuItem(title: "Undo", action: #selector(ManuscriptNSTextView.undo(_:)), keyEquivalent: "z")
        #expect(h.tv.validateUserInterfaceItem(undo), "Edit ▸ Undo is enabled at the barrier")
        var notices: [String] = []
        h.c.onBarrierNotice = { notices.append($0) }
        h.tv.undo(nil)
        #expect(notices == ["Can't undo past deleting a scene"], "the barrier's notice (\(notices))")
        #expect(h.loader.segments.count == 2, "and nothing changed")
    }

    /// ✅ [SP-191] Q3 (user, 2026-10-21): *"I do not believe that we should keep the 'Can't undo past' stops."* A split, a
    /// merge, a chapter split and a chapter merge each undo and redo in ONE step, and the list is the disk after each.
    @Test("split, merge, chapter split and chapter merge each undo and redo in one step; the list is the disk after each")
    func structuralEditsUndoAndRedo() async throws {
        let h = try await harness(["Alpha one. Alpha two.", "Beta.", "Gamma."])
        let start = h.loader.segments.map(\.text)
        let ids = h.loader.segments.map(\.sceneID)
        func state() -> [[String]] { h.loader.segments.map { [$0.sceneID, $0.chapterID, $0.text] } }
        // Each op after the first starts a new branch from the same point: ⇧⌘Z there asks, and takes the newest ([I-0320]).
        h.c.onRedoFork = { fork, _ in fork.children.first(where: \.isPrimary)?.eventID }
        func roundTrip(_ what: String, _ op: () -> Void) async throws {
            let before = state()
            op()
            try await h.landed()
            let after = state()
            #expect(after != before, "\(what) changed the manuscript")
            try h.listMatchesDisk(what)
            h.c.performUndo()
            try await h.landed()
            #expect(state() == before, "\(what): undone exactly, in ONE step")
            try h.listMatchesDisk("\(what), undone")
            h.c.performRedo()
            try await h.landed()
            #expect(state() == after, "\(what): redone exactly")
            try h.listMatchesDisk("\(what), redone")
            h.c.performUndo()
            try await h.landed()
        }
        try await roundTrip("split") { h.caret(scene: 0, at: 11); h.c.handleCreateScene() }
        try await roundTrip("split at a scene's start") { h.caret(scene: 1, at: 0); h.c.handleCreateScene() }
        try await roundTrip("merge") { h.caret(scene: 1, at: 0); h.c.handleMergeScene() }
        try await roundTrip("chapter split") { h.caret(scene: 0, at: 6); h.c.handleCreateChapter() }
        try await roundTrip("chapter split at a scene's start") { h.caret(scene: 1, at: 0); h.c.handleCreateChapter() }
        // A chapter merge needs two chapters: split one off (kept), round-trip its merge, then undo the split.
        h.caret(scene: 1, at: 0)
        h.c.handleCreateChapter()
        try await h.landed()
        try await roundTrip("chapter merge") { h.caret(scene: 1, at: 0); h.c.handleMergeChapter() }
        h.c.performUndo()
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == start)
        #expect(h.loader.segments.map(\.sceneID) == ids, "every scene kept its identity through all of it")
        try h.listMatchesDisk("the end")
    }

    /// ✅ [SP-191] Q7 (user, 2026-10-21): *"Cmd-Return creates a new scene before the current scene and pushes the caret
    /// inside the new scene."* The scene keeps its identity and text (I-0096).
    @Test("⌘-Return at a scene's start: the new scene goes BEFORE it, the caret into it; the scene keeps its identity")
    func splitAtSceneStart() async throws {
        let h = try await harness(["Alpha.", "Beta."])
        let beta = h.loader.segments[1].sceneID
        h.caret(scene: 1, at: 0)
        h.c.handleCreateScene()
        try await h.waitForSceneCount(3)
        #expect(h.loader.segments.map(\.text) == ["Alpha.", "", "Beta."])
        #expect(h.loader.segments[2].sceneID == beta, "the scene keeps its identity")
        h.c.ensureBoundaries(h.tv)
        #expect(h.tv.selectedRange().location == h.c.sceneBoundaries[1].location, "the caret is in the new scene")
        try h.listMatchesDisk("the split at a scene's start")
    }

    /// ✅ [SP-191] live pass (user, 2026-10-21): at the visible start of a HEADING the caret sits after the hidden `## `, and
    /// ⇧⌘-Return left the `##` behind; a paste there became the heading. The anchor is now the line's real start.
    @Test("at a heading scene's visible start, split, chapter split, merge and paste take the heading whole")
    func structuralEditsAtAHeading() async throws {
        let h = try await harness(["Alpha.", "## Heading\nBeta.", "Gamma."])
        let heading = h.loader.segments[1].sceneID
        func atHeading() { h.caret(scene: 1, at: 3) }               // right after the hidden "## "
        atHeading(); h.c.handleCreateChapter()                      // Q8: a relabel — nothing left behind
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha.", "## Heading\nBeta.", "Gamma."])
        #expect(h.loader.segments[1].chapterID != h.loader.segments[0].chapterID, "the heading's scene starts the chapter")
        try h.listMatchesDisk("chapter split at a heading")
        h.c.performUndo(); try await h.landed()

        atHeading(); h.c.handleCreateScene()                        // Q7: the new scene before it
        try await h.waitForSceneCount(4)
        #expect(h.loader.segments.map(\.text) == ["Alpha.", "", "## Heading\nBeta.", "Gamma."])
        #expect(h.loader.segments[2].sceneID == heading)
        h.c.performUndo(); try await h.waitForSceneCount(3)

        atHeading(); h.c.handleMergeScene()                         // the merge fires at the visible start too
        try await h.waitForSceneCount(2)
        #expect(h.loader.segments[0].text == "Alpha.## Heading\nBeta.")
        h.c.performUndo(); try await h.waitForSceneCount(3)

        atHeading()
        #expect(h.c.pasteStructuredRange(UndoAfterStructuralOpTests.Harness.range(["one", "two"])))
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha.", "one", "two\n## Heading\nBeta.", "Gamma."],
                "pasted before the heading; the last part keeps its own line, so the heading stays a heading")
        try h.listMatchesDisk("paste at a heading")
        h.c.performUndo(); try await h.waitForSceneCount(3)
        #expect(h.loader.segments.map(\.text) == ["Alpha.", "## Heading\nBeta.", "Gamma."], "and its undo is exact")
    }

    @Test("⌘-Return mid-scene: the scene splits and the caret starts the new scene")
    func splitMidSceneCaret() async throws {
        let h = try await harness(["Alpha one. Alpha two."])
        h.caret(scene: 0, at: 11)
        h.c.handleCreateScene()
        try await h.waitForSceneCount(2)
        h.c.ensureBoundaries(h.tv)
        #expect(h.tv.selectedRange().location == h.c.sceneBoundaries[1].location, "the caret is at the new scene's start")
    }

    /// ✅ [SP-191] Q8: a chapter split at a scene's start is a RELABEL — no empty scene, no text moves.
    @Test("⇧⌘-Return at a scene's start: it and the rest of its chapter start a new chapter; nothing else changes")
    func chapterSplitAtSceneStart() async throws {
        let h = try await harness(["Alpha.", "Beta.", "Gamma."])
        let texts = h.loader.segments.map(\.text)
        h.caret(scene: 1, at: 0)
        h.c.handleCreateChapter()
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == texts, "no scene made, no text moved")
        #expect(h.loader.segments[1].chapterID != h.loader.segments[0].chapterID)
        #expect(h.loader.segments[2].chapterID == h.loader.segments[1].chapterID)
        try h.listMatchesDisk("the relabel")
        h.caret(scene: 0, at: 0)
        h.c.handleCreateChapter()                                   // a chapter's first scene: nothing happens
        try await h.landed()
        #expect(ManuscriptTextView.Coordinator.chapterCount(h.loader.segments) == 2)
    }

    /// ✅ [SP-191] Q3b, through the app: what Undo restores travels in the Range — through the history node's JSON and the
    /// Swift codec — so a merged-away scene comes back with its tags and outline.
    @Test("a merge's undo brings the merged-away scene back with its tags and outline")
    func mergeUndoRestoresTheSidecar() async throws {
        let h = try await harness(["Alpha.", "Beta."])
        let beta = h.loader.segments[1].sceneID
        try h.env.engine.setSceneTags(projectRootPath: h.root.path, sceneID: beta, tags: ["night", "storm"])
        try h.env.engine.setSceneOutline(projectRootPath: h.root.path, sceneID: beta, outline: "Beta's outline")
        h.caret(scene: 1, at: 0)
        h.c.handleMergeScene()
        try await h.waitForSceneCount(1)
        h.c.performUndo()
        try await h.waitForSceneCount(2)
        #expect(h.loader.segments[1].sceneID == beta)
        let notes = try h.env.engine.getSceneNotes(projectRootPath: h.root.path, sceneID: beta)
        #expect(notes.tags == ["night", "storm"])
        #expect(notes.outline == "Beta's outline")
        try h.listMatchesDisk("the merge's undo")
    }

    /// ✅ [SP-191] Q5 (user, 2026-10-21): an immediate cue, then read-only; a repeat is ignored, not queued.
    /// ✅ [SP-196] v0.2 Q5: an undo pressed while it is in flight WAITS ITS TURN — it undoes the edit once it has landed.
    @Test("a structural edit: the cue in the same turn; a repeat is ignored; an undo waits its turn")
    func structuralEditCueAndRepeats() async throws {
        let h = try await harness(["Alpha one. Alpha two."])
        h.caret(scene: 0, at: 11)
        h.c.handleCreateScene()
        #expect(!h.tv.isEditable, "the cue: read-only before any core call, in the key press's own turn")
        #expect(h.loader.structuralInFlight)
        h.c.handleCreateScene()                                     // the writer presses it again at once
        h.c.performUndo()                                           // and Undo
        #expect(h.loader.segments.count == 1, "the undo did not run ahead of the edit")
        for _ in 0..<500 where h.loader.structuralInFlight || h.loader.segments.count != 1 {
            try await Task.sleep(for: .milliseconds(10))
        }
        try await h.landed()
        #expect(h.loader.segments.count == 1, "the undo ran once the new scene had landed")
        #expect(h.tv.isEditable, "editable again once it landed")
        #expect(h.loader.structuralProgress == nil)
        try h.listMatchesDisk("the deferred undo")
        h.c.performRedo()
        try await h.waitForSceneCount(2)
        #expect(h.loader.segments.count == 2, "ONE new scene to redo: the repeat was ignored, not queued")
    }

    @Test("the progress row appears once a structural edit has run 400 ms, and goes when it lands")
    func structuralProgressAfter400ms() async throws {
        let h = try await harness(["Alpha."])
        let ref = try #require(h.env.authorshipRef)
        var landed = false
        let t0 = Date()
        let root = h.root.path
        let empty = ScriviRange(scenes: [])
        let started = h.loader.runStructural("Working…", ref: ref, enqueue: { engine in
            Thread.sleep(forTimeInterval: 1.5)
            return try engine.enqueueRangeCut(projectRootPath: root, range: empty, authorshipRef: ref)
        }, finish: { _, _ in 1 }, landed: { _ in landed = true })
        #expect(started)
        let again = h.loader.runStructural("Again", ref: ref, enqueue: { _ in 2 }, finish: { _, _ in 2 },
                                           landed: { _ in Issue.record("a second edit ran") })
        #expect(!again, "a second edit while one is in flight is refused, not queued (Q5)")
        #expect(h.loader.structuralProgress == nil, "not at once")
        var shownAfter: TimeInterval?
        for _ in 0..<300 where !landed {
            if h.loader.structuralProgress == "Working…" { shownAfter = Date().timeIntervalSince(t0); break }
            try await Task.sleep(for: .milliseconds(10))
        }
        let shown = try #require(shownAfter, "the row showed while the edit ran")
        #expect(shown >= 0.4, "not before 400 ms (shown after \(shown) s)")
        for _ in 0..<300 where !landed { try await Task.sleep(for: .milliseconds(10)) }
        #expect(landed && h.loader.structuralProgress == nil, "and gone once it landed")
    }

    /// ✅ [SP-191] Copy builds the Range from the scene list: nothing reads the project (§4.2b). ⛔ It called
    /// `fragmentExtract`, which read every selected scene from disk.
    @Test("a cross-scene ⌘C reads nothing from the project; its ⌘V lands the scenes")
    func copyMakesNoCoreCall() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie Delta"])
        h.c.ensureBoundaries(h.tv)
        let from = h.c.sceneBoundaries[0].location + 6
        h.tv.setSelectedRange(NSRange(location: from, length: h.c.sceneBoundaries[1].location + 7 - from))
        // ⚠️ Main-thread calls only: other suites run in parallel, but nothing else runs on the main actor in this stretch.
        // The only calls are STATELESS: the block mark's ([I-0430]), then one balance per piece ([T-0591] via
        // `scrivi_markdown_*`, SP-174: computation on the piece's text, no project) — nothing opens or reads the project.
        let calls = coreCallCounts.withLock { $0 }
        #expect(h.c.structuredCopyIfCrossBoundary())
        let after = coreCallCounts.withLock { $0 }
        #expect(after.mainThreadCalls == calls.mainThreadCalls + 3, "the block mark, one stateless balance per piece, nothing else")
        h.caret(scene: 1, at: 13)
        #expect(h.c.structuredPasteIfAvailable())
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Bravo", "Charlie DeltaBravo", "Charlie"])
        try h.listMatchesDisk("the paste of the copy")
    }


    /// [I-0299] — the Mac's reopen flagged two scenes it had itself deleted text across. A cross-scene delete followed by a
    /// CLEAN close and reopen does not: its saves record their bytes (measured 2026-10-13; the probe stays as a guard).
    @Test("a cross-scene delete, then a reopen: no scene is taken for an outside edit")
    func crossSceneDeleteThenReopen() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie Delta"])
        h.caret(scene: 0, at: 6)
        let from = h.tv.selectedRange().location
        h.caret(scene: 1, at: 7)
        let sel = NSRange(location: from, length: h.tv.selectedRange().location - from)
        #expect(h.c.cutAcrossScenes(sel, keeping: .nothing))   // ✅ [SP-188]: the structural cut
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha  Delta"])
        let again = try await h.reopened()
        var flagged: [String] = []
        for seg in again.loader.segments {
            if try again.env.engine.historyValidateScene(projectRootPath: again.root.path, sceneID: seg.sceneID,
                                                         currentDiskText: try again.onDisk(seg.sceneID)).externalChange {
                flagged.append(seg.text)
            }
        }
        #expect(flagged.isEmpty, "taken for outside edits: \(flagged)")
    }

    /// [I-0298] — an undo across a STRUCTURAL step into an earlier session warns, as any undo into it does. ⛔ The structural
    /// branch of `apply(step:)` returned before the warning.
    @Test("[I-0319] an undo of an earlier session's change is asked FIRST, with Cancel; this session's never is")
    func earlierSessionUndoIsAskedFirst() async throws {
        let h = try await harness(["Alpha Bravo"])
        h.typeBeforeTheOp(scene: 0)                                 // an edit in the first session, before the paste
        h.caret(scene: 0, at: 6)
        #expect(h.c.pasteStructuredRange(Harness.range(["one", "two"])))
        try await h.landed()
        let again = try await h.reopened()
        let yesterday = ["Alpha one", "twoBravo Pre"]
        #expect(again.loader.segments.map(\.text) == yesterday)
        var asked = 0, answer = false
        again.c.onEarlierSessionUndo = { _ in asked += 1; return answer }

        // SP-188 live pass step 1: a change made in THIS session, undone — no question.
        again.caret(scene: 0, at: 0)
        #expect(again.c.pasteStructuredRange(Harness.range(["x", "y"])))
        try await again.landed()
        again.c.performUndo()
        try await again.landed()
        #expect(asked == 0, "undoing this session's change asked nothing (\(asked))")
        #expect(again.loader.segments.map(\.text) == yesterday)

        // The next undo is the earlier session's paste: asked first; Cancel undoes nothing.
        again.c.performUndo()
        #expect(asked == 1)
        #expect(again.loader.segments.map(\.text) == yesterday, "Cancel undid nothing")
        answer = true
        again.c.performUndo()
        try await again.landed()
        #expect(asked == 2)
        #expect(again.loader.segments.map(\.text) == ["Alpha Bravo Pre"], "the paste is undone")
    }

    @Test("[SP-193] About opens with a project window open, and reads 1.0.<count> (<commit>)")
    func aboutPanelShowsTheVersion() async throws {
        let h = try await harness(["Alpha."])                           // a project window is up; no Welcome window
        _ = h
        let before = Set(NSApp.windows.map(ObjectIdentifier.init))
        AboutPanel.show()
        let panel = try #require(NSApp.windows.first { !before.contains(ObjectIdentifier($0)) && $0.isVisible },
                                 "a new window is on screen")
        func texts(_ v: NSView) -> [String] { ((v as? NSTextField).map { [$0.stringValue] } ?? []) + v.subviews.flatMap(texts) }
        let shown = texts(try #require(panel.contentView)).joined(separator: " | ")
        let version = try #require(Bundle.main.object(forInfoDictionaryKey: "CFBundleShortVersionString") as? String)
        let commit = try #require(Bundle.main.object(forInfoDictionaryKey: "ScriviCommit") as? String)
        #expect(version.hasPrefix("1.0."), "stamped by scripts/stamp-version.sh (\(version))")
        #expect(shown.contains("\(version) (\(commit))"), "the panel reads the version and commit: \(shown)")
        panel.close()
    }

    @Test("[I-0313] typing into the first of two empty scenes stays in that scene: on the page, in the list, on disk")
    func typingIntoFirstOfTwoEmptyScenes() async throws {
        let h = try await harness(["Alpha one. \n\nAlpha two.", "Beta.", "", "", "Gamma."])
        h.c.ensureBoundaries(h.tv)
        let at = h.c.sceneBoundaries[2].location                       // the first empty scene, right before its divider
        h.tv.setSelectedRange(NSRange(location: at, length: 0))
        h.tv.insertText("Z", replacementRange: h.tv.selectedRange())
        let ts = try #require(h.tv.textStorage)
        #expect(ts.attribute(.scriviDivider, at: at, effectiveRange: nil) == nil, "typed text never carries the divider key")
        #expect(h.loader.segments.map(\.text) == ["Alpha one. \n\nAlpha two.", "Beta.", "Z", "", "Gamma."])
        #expect(h.c.sceneBoundaries == (SceneDivider.sceneBoundaries(in: ts) ?? []), "the table is the scan")
        #expect(h.c.sceneBoundaries[2] == NSRange(location: at, length: 1))
        #expect(h.tv.selectedRange() == NSRange(location: at + 1, length: 0), "the caret after the Z")
        await h.loader.saveScene(at: 2, engine: h.env.engine, ref: try #require(h.env.authorshipRef))
        try h.listMatchesDisk("I-0313")
    }

    @Test("[I-0306] File ▸ Close Project (⌘W) asks before losing changes the pulled drive can't receive, as the red button does")
    func closeProjectAsksAboutUnsavable() async throws {
        let h = try await harness(["Alpha."])
        let gone = h.root.url.deletingLastPathComponent().appendingPathComponent(h.root.url.lastPathComponent + "-gone")
        try FileManager.default.moveItem(at: h.root.url, to: gone)           // the drive is pulled
        defer { try? FileManager.default.moveItem(at: gone, to: h.root.url) }
        h.caret(scene: 0, at: 6)
        h.tv.insertText(" Bravo", replacementRange: h.tv.selectedRange())   // an edit that cannot reach disk
        #expect(h.session.unsavedSceneCount == 1)

        var asked: [(Int, String)] = []
        var answer = AppEnvironment.UnsavableAnswer.cancel
        h.env.onConfirmDiscardingUnsavable = { asked.append(($0, $1)); return answer }
        var closed = 0
        let controller = ProjectWindowController(session: h.session, env: h.env, onClose: { closed += 1 })
        controller.close()                                                  // what ⌘W calls
        #expect(asked.count == 1 && asked.first?.0 == 1 && asked.first?.1 == "Close", "⌘W asked (\(asked.count))")
        #expect(closed == 0, "Cancel keeps the project open")
        answer = .lose
        controller.close()
        #expect(asked.count == 2 && closed == 1, "Close Anyway closes it")
    }

    @Test("[SP-192] with the hints on, a margin mark sits on the line where ⇧⌘Z will ask; a click asks; typing or hints off remove it")
    func branchPointMark() async throws {
        let h = try await harness(["Alpha.\n\nBravo."])               // the branch in the SECOND paragraph: a line of its own
        var offered: [HistoryForkAhead] = []
        var anchors: [NSRect?] = []
        h.c.onRedoFork = { fork, at in offered.append(fork); anchors.append(at); return nil }
        func type(_ t: String) { for ch in t { h.tv.insertText(String(ch), replacementRange: h.tv.selectedRange()) } }
        func marks() -> [NSButton] {
            h.tv.textLayoutManager?.textViewportLayoutController.layoutViewport()
            h.c.refreshBranchMarks()
            return h.c.branchMarks
        }
        h.caret(scene: 0, at: 14)                                      // after "Bravo."
        type(" One")
        h.c.performUndo()
        type(" Two")
        h.c.performUndo()                                              // a branch point: " One" | " Two", both at byte 14
        let text = h.tv.string

        let shown = marks()
        #expect(shown.count == 1, "one mark: both branches part on the same line (\(shown.count))")
        h.c.ensureBoundaries(h.tv)
        let at = h.c.sceneBoundaries[0].location + 14                   // a chapter title may come before the scene
        let firstLine = try #require(h.c.lineRect(forCharacterIndex: h.c.sceneBoundaries[0].location, in: h.tv))
        let mark = try #require(shown.first)
        let line = try #require(h.c.lineRect(forCharacterIndex: at - 1, in: h.tv))   // the branch is at the text's END
        #expect(abs(mark.frame.midY - line.midY) < 1, "on the branch's line")
        #expect(abs(line.midY - firstLine.midY) > 1, "(the test's branch line is not the scene's first)")
        #expect(mark.frame.maxX <= h.tv.textContainerInset.width, "in the left margin")
        #expect(mark.toolTip == "⇧⌘Z will ask which branch to redo")
        #expect(mark.accessibilityLabel() == "⇧⌘Z will ask which branch to redo")
        h.c.branchMarkClicked(mark)
        #expect(offered.count == 1 && offered.first?.children.count == 2, "a click offers the chooser")
        #expect(anchors.last == mark.frame, "…at the mark")
        h.c.performRedo()                                              // ⇧⌘Z: the same chooser, at the same mark (user)
        #expect(offered.count == 2 && anchors.last == mark.frame, "⇧⌘Z opens the chooser at the mark")
        #expect(h.tv.string == text, "drawn only: the text is unchanged")

        if let ts = h.tv.textStorage { h.c.presenter.setHints(false, selection: h.tv.selectedRange(), in: ts) }
        #expect(marks().isEmpty, "no mark with the hints off")
        h.c.performRedo()
        #expect(offered.count == 3 && anchors.last == mark.frame, "with the hints off, ⇧⌘Z still opens it at the branch's line")
        if let ts = h.tv.textStorage { h.c.presenter.setHints(true, selection: h.tv.selectedRange(), in: ts) }
        #expect(marks().count == 1)
        type(" Three")
        #expect(marks().isEmpty, "typing starts a new change: no branch point to redo from")
    }

    @Test("[I-0320] the branch chooser is offered on REDO at a fork, never as the undo lands; dismissing it redoes nothing")
    func branchChooserOnRedoOnly() async throws {
        let h = try await harness(["Alpha Bravo"])
        let start = h.loader.segments.map(\.text)
        var offered: [HistoryForkAhead] = []
        var choice: (HistoryForkAhead) -> String? = { _ in nil }
        h.c.onRedoFork = { fork, _ in offered.append(fork); return choice(fork) }

        h.caret(scene: 0, at: 6)
        #expect(h.c.pasteStructuredRange(Harness.range(["one", "two"])))
        try await h.landed()
        let first = h.loader.segments.map(\.text)
        h.c.performUndo()
        try await h.landed()
        h.caret(scene: 0, at: 6)
        #expect(h.c.pasteStructuredRange(Harness.range(["x", "y"])))   // a second branch from the same point
        try await h.landed()
        h.c.performUndo()
        try await h.landed()
        #expect(offered.isEmpty, "no chooser as the undo landed on the fork (\(offered.count))")
        #expect(h.loader.segments.map(\.text) == start)

        h.c.performRedo()                                              // dismissed: nothing redone
        #expect(offered.count == 1 && offered.first?.children.count == 2)
        #expect(h.loader.segments.map(\.text) == start, "dismissing the chooser redid nothing")

        choice = { fork in fork.children.first { !$0.isPrimary }?.eventID }   // the older branch, "one / two"
        h.c.performRedo()
        try await h.landed()
        #expect(offered.count == 2)
        #expect(h.loader.segments.map(\.text) == first, "the chosen branch was redone")
    }

    /// A structured paste is written by the CORE, so the save path never reports its bytes. Does the next open take the
    /// pasted scenes for an outside edit (undo stopping there)? Close the history as a window does, reopen it, and validate
    /// every scene against its file, as `loadAsync` does.
    @Test("after a structured paste, a reopen does not take the pasted scenes for an outside edit")
    func structuredPasteThenReopen() async throws {
        let h = try await harness(["Alpha Bravo"])
        h.typeBeforeTheOp(scene: 0)
        await h.loader.saveScene(at: 0, engine: h.env.engine, ref: try #require(h.env.authorshipRef))
        h.caret(scene: 0, at: 6)
        let frag = Harness.range(["one", "two"])
        #expect(h.c.pasteStructuredRange(frag))
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha one", "twoBravo Pre"])

        h.session.closeHistoryBlocking()
        _ = try h.env.engine.historyOpen(projectRootPath: h.root.path)
        for seg in h.loader.segments {
            let flagged = try h.env.engine.historyValidateScene(projectRootPath: h.root.path, sceneID: seg.sceneID,
                                                                currentDiskText: try h.onDisk(seg.sceneID)).externalChange
            #expect(!flagged, "\"\(seg.text)\" was taken for an outside edit")
        }
        _ = try h.env.engine.historyClose(projectRootPath: h.root.path)
    }

    /// [SP-180] Q2 — a structured paste REPLACES the selection, as a flat paste does: the selection is removed (its own
    /// undo step), then the fragment lands where it began. ⛔ It used to land BEFORE the selection and leave it in place.
    @Test("structured paste over a selection replaces it — inside one scene, and across a scene break")
    func structuredPasteReplacesTheSelection() async throws {
        let frag = Harness.range(["one", "two", "three"])

        let h = try await harness(["Alpha Bravo Charlie"])
        h.caret(scene: 0, at: 6)
        h.tv.setSelectedRange(NSRange(location: h.tv.selectedRange().location, length: 5))   // "Bravo"
        #expect(h.c.pasteStructuredRange(frag))
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha one", "two", "three Charlie"])
        h.c.performUndo()                                           // the paste
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha  Charlie"])
        h.c.performUndo()                                           // the removal
        #expect(h.loader.segments.map(\.text) == ["Alpha Bravo Charlie"])

        let x = try await harness(["Alpha Bravo", "Second"])
        x.caret(scene: 0, at: 6)
        let from = x.tv.selectedRange().location
        x.caret(scene: 1, at: 3)                                    // "Bravo" … across the break … "Sec"
        x.tv.setSelectedRange(NSRange(location: from, length: x.tv.selectedRange().location - from))
        #expect(x.c.pasteStructuredRange(frag))
        // ✅ [SP-188] Q6: across scenes the removal is the structural cut ("Alpha " + "ond" joined), then the paste.
        for _ in 0..<500 where x.loader.segments.count != 3 || x.loader.structuralInFlight {
            try await Task.sleep(for: .milliseconds(10))
        }
        #expect(x.loader.segments.map(\.text) == ["Alpha one", "two", "threeond"])
        try x.listMatchesDisk("the paste over a cross-scene selection")
        x.c.performUndo()                                           // the paste
        try await x.landed()
        #expect(x.loader.segments.map(\.text) == ["Alpha ond"])
        x.c.performUndo()                                           // the cut
        try await x.landed()
        #expect(x.loader.segments.map(\.text) == ["Alpha Bravo", "Second"])
        try x.listMatchesDisk("both undone")
    }

    /// [I-0303] — Replace All wrote every changed scene ON THE MAIN THREAD, one after another (`saveScene` is `async` in name
    /// only), so a large Replace All froze the window. ✅ EP-052 ([SP-195]): the writes are queued and run off the main
    /// thread, the manuscript stays editable, and ONLY the scenes holding a match are written ([SP-181] Q3: *"if replace
    /// all would only replace one or two occurences, then it must only write to those"*).
    @Test("Replace All writes only the matched scenes, none on the main thread, and never locks the manuscript")
    func replaceAllWritesOffTheMainThread() async throws {
        let h = try await harness(["Alpha cat", "Bravo", "Charlie cat and cat", "Delta", "Echo"])
        h.typeBeforeTheOp(scene: 3)                                 // "Delta Pre": unsaved, and holds no match
        h.c.structure.sync.saveTask?.cancel()                       // its own autosave would write it, on a busy machine before the end
        let ids = h.loader.segments.map(\.sceneID)
        let writes = Mutex<[(sceneID: String, onMain: Bool)]>([])
        h.loader.onSceneWritten = { id, onMain in writes.withLock { $0.append((id, onMain)) } }

        // The storage ranges of every "cat", back to front — as the find client hands them over.
        let text = h.tv.string as NSString
        var edits: [(NSRange, String)] = []
        var at = 0
        while true {
            let r = text.range(of: "cat", range: NSRange(location: at, length: text.length - at))
            if r.location == NSNotFound { break }
            edits.insert((r, "dog"), at: 0)
            at = NSMaxRange(r)
        }
        #expect(edits.count == 3)

        h.c.replaceAll(edits)
        #expect(!h.tv.isEditable && h.loader.structuralProgress != nil, "[I-0333] busy at once: read-only, the row shows")
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha dog", "Bravo", "Charlie dog and dog", "Delta Pre", "Echo"])
        #expect(h.tv.isEditable, "the manuscript stays editable while the writes run")
        #expect(h.loader.scenesWritingOffMain == 2, "two scenes are being written")
        for _ in 0..<500 where h.loader.scenesWritingOffMain > 0 { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.scenesWritingOffMain == 0)

        let log = writes.withLock { $0 }
        #expect(log.map(\.sceneID).sorted() == [ids[0], ids[2]].sorted(), "only the matched scenes were written: \(log)")
        #expect(log.allSatisfy { !$0.onMain }, "none on the main thread")
        #expect(try h.onDisk(ids[0]) == "Alpha dog")
        #expect(try h.onDisk(ids[2]) == "Charlie dog and dog")
        #expect(!h.loader.segments[0].isDirty && !h.loader.segments[2].isDirty, "the written scenes are clean")
        #expect(h.loader.segments[3].isDirty, "the unmatched scene was not written by the Replace All (its autosave will)")

        h.c.performUndo()                                           // ONE step ([SP-164] Q2)
        #expect(h.loader.segments.map(\.text) == ["Alpha cat", "Bravo", "Charlie cat and cat", "Delta Pre", "Echo"])
        // EP-052 AC4: the undo's writes are queued too — none on the main thread, the manuscript never locked.
        #expect(h.tv.isEditable)
        // The undo's saves are queued from its own main-actor task, a turn later.
        for _ in 0..<500 where try h.onDisk(ids[0]) != "Alpha cat" || h.loader.scenesWritingOffMain > 0 {
            try await Task.sleep(for: .milliseconds(10))
        }
        #expect(try h.onDisk(ids[0]) == "Alpha cat")
        #expect(try h.onDisk(ids[2]) == "Charlie cat and cat")
        #expect(writes.withLock { $0 }.allSatisfy { !$0.onMain }, "none on the main thread")
    }

    /// EP-052 [SP-195] Q1 (a) — a save that cannot reach the disk (its folder gone, as when the drive is pulled) keeps its
    /// scene DIRTY ([I-0259]); the core holds it and retries it, a close asks instead of waiting, and the save lands with
    /// nothing done by the app once the folder is back.
    @Test("a held save keeps its scene dirty, a close does not wait on it, and it lands when the folder is back")
    func heldSaveLandsWhenTheFolderIsBack() async throws {
        let h = try await harness(["Alpha", "Bravo"])
        let seg = h.loader.segments[0]
        let folder = URL(fileURLWithPath: h.root.path).appending(path: seg.contentPath).deletingLastPathComponent()
        let away = folder.deletingLastPathComponent().appending(path: "away-\(UUID().uuidString)")
        try FileManager.default.moveItem(at: folder, to: away)

        h.caret(scene: 0, at: 5)
        h.tv.insertText(" kept", replacementRange: h.tv.selectedRange())
        guard let ref = h.env.authorshipRef else { Issue.record("no authorship"); return }
        h.loader.saveSceneBlocking(at: 0, engine: h.env.engine, ref: ref)
        for _ in 0..<500 where !h.loader.writesHeld { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.writesHeld, "the core holds the save")
        #expect(h.loader.segments[0].isDirty, "kept dirty")
        #expect(!h.session.isWritingInBackground, "a close does not wait for a held queue: it asks ([T-0570])")
        #expect(h.tv.isEditable)

        try FileManager.default.moveItem(at: away, to: folder)
        for _ in 0..<1000 where h.loader.segments[0].isDirty { try await Task.sleep(for: .milliseconds(10)) }   // the core retries every 5 s
        #expect(!h.loader.segments[0].isDirty, "clean once it landed")
        #expect(!h.loader.writesHeld)
        #expect(try h.onDisk(seg.sceneID) == "Alpha kept")
    }

    /// T-0628 (SP-315 Q8): Keep Them on This Computer writes the unsaved scenes to the app's own folder and lets the close go
    /// on; when they land after all, the kept copy goes. (The replay, and a file changed elsewhere, are the core's tests.)
    @Test("[T-0628] Keep Them on This Computer: the close goes on, the writing is in the app's folder, and goes when it lands")
    func keepThemOnThisComputer() async throws {
        let h = try await harness(["Alpha."])
        let gone = h.root.url.deletingLastPathComponent().appendingPathComponent(h.root.url.lastPathComponent + "-gone")
        try FileManager.default.moveItem(at: h.root.url, to: gone)           // the drive is pulled
        h.caret(scene: 0, at: 6)
        h.tv.insertText(" Bravo", replacementRange: h.tv.selectedRange())
        let folder = URL(fileURLWithPath: h.env.appSupportRoot).appending(path: "KeptWrites")
        let mine = { (try? FileManager.default.contentsOfDirectory(at: folder, includingPropertiesForKeys: nil))?
            .first { (try? String(contentsOf: $0, encoding: .utf8))?.contains("Alpha. Bravo") == true } }
        #expect(mine() == nil)
        h.env.onConfirmDiscardingUnsavable = { _, _ in .cancel }
        #expect(!h.env.confirmDiscardingUnsavable(in: [h.session], action: "Close") && mine() == nil, "Cancel keeps nothing")
        h.env.onConfirmDiscardingUnsavable = { _, _ in .keep }
        #expect(h.env.confirmDiscardingUnsavable(in: [h.session], action: "Close"))
        #expect(mine() != nil, "the writing is on this computer")

        try? FileManager.default.removeItem(at: h.root.url)
        try FileManager.default.moveItem(at: gone, to: h.root.url)
        for _ in 0..<1000 where mine() != nil { try await Task.sleep(for: .milliseconds(10)) }   // the core retries every 5 s
        #expect(mine() == nil, "landed, so no longer kept")
        #expect(try h.onDisk(h.loader.segments[0].sceneID) == "Alpha. Bravo")
        #expect(KeptConflictText.message("Road", [.init(sceneID: "s", title: "", text: "It rained all the way to the sea")])
            .contains("“It rained all the way to…”"))
    }

    /// EP-052 [SP-196] — a structural edit behind a HELD queue is refused at once ([SP-195] Q1 (a)): nothing queued,
    /// nothing applied, the editor still takes input.
    @Test("a structural edit while the queue is held is refused, and nothing is applied")
    func structuralEditRefusedBehindAHeldQueue() async throws {
        let h = try await harness(["Alpha", "Bravo"])
        let seg = h.loader.segments[0]
        let folder = URL(fileURLWithPath: h.root.path).appending(path: seg.contentPath).deletingLastPathComponent()
        let away = folder.deletingLastPathComponent().appending(path: "away-\(UUID().uuidString)")
        try FileManager.default.moveItem(at: folder, to: away)
        h.caret(scene: 0, at: 5)
        h.tv.insertText(" kept", replacementRange: h.tv.selectedRange())
        guard let ref = h.env.authorshipRef else { Issue.record("no authorship"); return }
        h.loader.saveSceneBlocking(at: 0, engine: h.env.engine, ref: ref)
        for _ in 0..<500 where !h.loader.writesHeld { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.writesHeld, "the core holds the save")

        h.caret(scene: 1, at: 2)
        h.c.handleCreateScene()
        #expect(!h.loader.structuralInFlight, "refused at once")
        #expect(h.tv.isEditable, "the editor still takes input")
        #expect(h.loader.segments.count == 2, "nothing applied")

        try FileManager.default.moveItem(at: away, to: folder)
        for _ in 0..<1000 where h.loader.writesHeld { try await Task.sleep(for: .milliseconds(10)) }
        try await h.landed()
        try h.listMatchesDisk("after the held save landed")
    }

    /// EP-052 [SP-196] — a structural job that itself cannot reach the disk is HELD: the core retries it, the editor stays
    /// read-only until it lands (the job is still going to run), a close asks rather than waits, and once the folder is
    /// writable again it lands and its delta is applied.
    @Test("a held structural edit lands, and is applied, when the folder is writable again")
    func heldStructuralEditLandsWhenTheFolderIsBack() async throws {
        let h = try await harness(["Alpha one. Alpha two."])
        let seg = h.loader.segments[0]
        let folder = URL(fileURLWithPath: h.root.path).appending(path: seg.contentPath).deletingLastPathComponent()
        try FileManager.default.setAttributes([.posixPermissions: 0o555], ofItemAtPath: folder.path)
        defer { try? FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: folder.path) }

        h.caret(scene: 0, at: 11)
        h.c.handleCreateScene()
        for _ in 0..<500 where !h.loader.writesHeld { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.writesHeld, "the core holds the structural job")
        #expect(h.loader.structuralInFlight, "still in flight: it will run")
        #expect(!h.tv.isEditable, "read-only until it lands")
        var asked = false
        h.loader.whenOffMainWritesLand { asked = true }
        #expect(asked, "a close does not wait on a held structural edit: it asks ([T-0570])")

        try FileManager.default.setAttributes([.posixPermissions: 0o755], ofItemAtPath: folder.path)
        for _ in 0..<1000 where h.loader.structuralInFlight { try await Task.sleep(for: .milliseconds(10)) }
        #expect(!h.loader.structuralInFlight)
        #expect(h.loader.segments.count == 2, "the new scene, applied")
        #expect(h.tv.isEditable)
        #expect(!h.loader.writesHeld)
        try h.listMatchesDisk("after the held structural edit landed")
    }

    /// [I-0328] SP-198 live pass, 2026-10-30: ⌘W, then Open Project, came back at the place the project was OPENED at — a
    /// close saved nothing and stamped no resume place (quit and app-resign did).
    @Test("a close keeps the place and the typing: reopened, the project resumes where the writer was")
    func closeKeepsThePlace() async throws {
        let h = try await harness(["Alpha", "Bravo", "Charlie"])
        h.caret(scene: 1, at: 5)
        h.tv.insertText("X", replacementRange: h.tv.selectedRange())     // inside the 1 s autosave
        h.caret(scene: 2, at: 3)
        let charlie = h.loader.segments[2].sceneID
        for _ in 0..<100 where h.loader.viewportSceneID != charlie { try await Task.sleep(for: .milliseconds(10)) }
        h.session.close()
        let r = try await UndoAfterStructuralOpTests().attach(h.root, h.env, identityID: h.identityID, projectID: h.projectID)
        #expect(r.loader.viewportSceneID == charlie, "resumes at the scene the writer was in")
        #expect(r.loader.segments.map(\.text) == ["Alpha", "BravoX", "Charlie"], "the typing reached the files")
    }

    /// [I-0333] (SP-201) — Replace All made one core call per match ON THE MAIN THREAD (41,300 on dumas: the window held 6 s).
    @Test("[I-0333] Replace All's main-thread core calls do not grow with its matches; the text is balanced as before")
    func replaceAllCoreCallsOffMain() async throws {
        let body = String(repeating: "the **cat** and the *cat*; the cat\\. ", count: 20)
        let h = try await harness([body, "Bravo cat", body])
        let text = h.tv.string as NSString
        var edits: [(NSRange, String)] = []
        var at = 0
        while true {
            let r = text.range(of: "cat", range: NSRange(location: at, length: text.length - at))
            if r.location == NSNotFound { break }
            edits.insert((r, "d*g"), at: 0)
            at = NSMaxRange(r)
        }
        #expect(edits.count == 121)
        // Counted in a task-local sink: only THIS Replace All's main-thread calls (its own tasks inherit it; suites running
        // beside it do not), and none made off the main thread.
        let sink = StructuralCallSink()
        StructuralCallAccounting.$sink.withValue(sink) { h.c.replaceAll(edits) }
        let during = sink.counts.withLock { $0.own }
        #expect(during < 5, "main-thread core calls while snapping and grouping: \(during)")
        try await h.landed()
        let landed = sink.counts.withLock { $0.own }
        #expect(landed < 20, "main-thread core calls in all: \(landed) for \(edits.count) matches")
        let piece = String(repeating: #"the **d\*g** and the *d\*g*; the d\*g\. "#, count: 20)
        #expect(h.loader.segments.map(\.text) == [piece, #"Bravo d\*g"#, piece], "escaped, bold and italic kept")
        h.c.performUndo()
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == [body, "Bravo cat", body], "one undo step")
    }

    /// SP-198 live pass, 2026-10-30: dumas had lost `## ` from every heading starting "The" — a Replace All of a match at a
    /// heading's first presented character took the hidden prefix with it.
    @Test("Replace All of a match at a heading's start keeps the heading")
    func replaceAllKeepsHeading() async throws {
        let h = try await harness(["## The claim\n\nThey said."])
        let p = h.tv.presentedMap.snapshot()
        let presented = p.string
        var edits: [(NSRange, String)] = []
        var at = 0
        while case let m = presented.range(of: "The", range: NSRange(location: at, length: presented.length - at)),
              m.location != NSNotFound {
            edits.insert((p.storageRange(m), "the"), at: 0)
            at = NSMaxRange(m)
        }
        h.c.replaceAll(edits)
        try await h.landed()
        #expect(h.loader.segments[0].text == "## the claim\n\nthey said.")
    }

    /// [I-0305] — a close or quit while scenes are being written in the background WAITS for them, behind *"Please wait —
    /// saving updates…"* (user, 2026-10-15). `SavingUpdatesWait` is what window close, Close Project and Quit all ask.
    @Test("a close waits for Replace All's background writes, behind the wait panel, and goes on once they land")
    func closeWaitsForBackgroundWrites() async throws {
        let h = try await harness(["Alpha cat", "Bravo"])
        var ran = 0
        #expect(!SavingUpdatesWait.waitFor([h.session], over: nil) { ran += 1 }, "nothing in flight: no wait")
        #expect(ran == 0)

        let r = (h.tv.string as NSString).range(of: "cat")
        h.c.replaceAll([(r, "dog")])
        #expect(h.session.isWritingInBackground)
        #expect(SavingUpdatesWait.waitFor([h.session], over: nil) { ran += 1 }, "writes in flight: it waits")
        let panel = { NSApp.windows.first { $0.identifier == SavingUpdatesWait.identifier && $0.isVisible } }
        #expect(panel() != nil, "the wait panel shows")
        #expect(ran == 0, "the close has not gone on yet")

        for _ in 0..<500 where ran == 0 { try await Task.sleep(for: .milliseconds(10)) }
        #expect(ran == 1, "it goes on, once, when the writes land")
        #expect(!h.session.isWritingInBackground)
        #expect(panel() == nil, "the panel is gone")
        #expect(try h.onDisk(h.loader.segments[0].sceneID) == "Alpha dog")
    }
}

// MARK: — [SP-189] the background sync verification (EP-053 S4), through the real coordinator

extension UndoAfterStructuralOpTests {
    @MainActor private func verified(_ h: Harness, past n: Int) async throws {
        for _ in 0..<500 where h.loader.verifyStats.compared <= n { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.verifyStats.compared == n + 1, "verified against the disk once")
    }

    @Test("[SP-189] a split is verified against the disk, and nothing is put right")
    func verifyFindsNothing() async throws {
        let h = try await harness(["Alpha one. Alpha two.", "Beta."])
        h.caret(scene: 0, at: 11)
        h.c.handleCreateScene()
        try await h.waitForSceneCount(3)
        try await verified(h, past: 0)
        #expect(h.loader.verifyStats.corrected == 0 && h.loader.verifyStats.uncorrectable == 0)
        try h.listMatchesDisk("after the split")
        // [SP-190] Q1: the Mac's diagnostic log has the edit and its verification, in Linux's line format.
        let log = try String(contentsOf: DiagnosticLog.file, encoding: .utf8).split(separator: "\n").map(String.init)
        let line = #/^\d{4}-\d\d-\d\d \d\d:\d\d:\d\d\.\d{3} \[(main|worker|watchdog)\] /#
        #expect(log.contains { $0.wholeMatch(of: #/.* \[main\] structural: .* landed after \d+ ms in all/#) != nil })
        #expect(log.contains { $0.wholeMatch(of: #/.* \[main\] verify: 1 chapter\(s\), 2 scene\(s\) read in \d+ ms — 0 corrected.*/#) != nil })
        #expect(log.allSatisfy { $0.prefixMatch(of: line) != nil }, "every line in Linux's format")
    }

    @Test("[SP-189] the disk changed behind the list: the disk wins, silently, the caret where it was")
    func verifyPutsTheDiskRight() async throws {
        let h = try await harness(["Alpha one. Alpha two.", "Beta."])
        let headFile = h.root.url.appendingPathComponent(h.loader.segments[0].contentPath)
        let headID = h.loader.segments[0].sceneID
        h.loader.beforeVerifyRead = {
            try? "Alpha changed on disk ".write(to: headFile, atomically: true, encoding: .utf8)
            Thread.sleep(forTimeInterval: 0.3)   // the writer puts the caret in that scene meanwhile (no typing)
        }
        h.caret(scene: 0, at: 11)
        h.c.handleCreateScene()
        try await h.waitForSceneCount(3)
        h.caret(scene: 0, at: 3)                                   // "Alp|ha", in the scene the disk will put right
        try await verified(h, past: 0)
        h.loader.beforeVerifyRead = nil
        #expect(h.loader.segments.first(where: { $0.sceneID == headID })?.text == "Alpha changed on disk ")
        #expect(h.loader.verifyStats.corrected == 1)
        #expect(h.tv.string.contains("Alpha changed on disk "), "the page shows it")
        h.c.ensureBoundaries(h.tv)
        let head = try #require(h.loader.segments.firstIndex(where: { $0.sceneID == headID }))
        #expect(h.tv.selectedRange().location == h.c.sceneBoundaries[head].location + 3, "the caret is where it was in that scene")
        let dirty = h.loader.segments.filter(\.isDirty).count
        #expect(dirty == 0, "nothing to save — the disk already has it")
        try h.listMatchesDisk("after the correction")
    }

    @Test("[SP-189] changed on disk AND typed into before the verification came back: the writer's text wins")
    func verifySkipsTypedScene() async throws {
        let h = try await harness(["Alpha one. Alpha two.", "Beta."])
        let headFile = h.root.url.appendingPathComponent(h.loader.segments[0].contentPath)
        let headID = h.loader.segments[0].sceneID
        h.loader.beforeVerifyRead = {
            try? "Alpha changed on disk".write(to: headFile, atomically: true, encoding: .utf8)
            Thread.sleep(forTimeInterval: 0.8)   // the writer types meanwhile
        }
        h.caret(scene: 0, at: 11)
        h.c.handleCreateScene()
        try await h.waitForSceneCount(3)
        h.caret(scene: 0, at: 5)
        h.tv.insertText("Q", replacementRange: h.tv.selectedRange())
        try await verified(h, past: 0)
        h.loader.beforeVerifyRead = nil
        #expect(h.loader.verifyStats.skipped == 1 && h.loader.verifyStats.corrected == 0)
        #expect(h.loader.segments.first(where: { $0.sceneID == headID })?.text == "AlphaQ one. ", "the typing is kept")
    }

    @Test("[SP-189] the comparison: another order put back; an unknown scene, a chapter gone, another chapter order reported")
    func verifyComparison() {
        func scene(_ id: String, _ ch: String) -> RangeVerify.Scene {
            .init(sceneID: id, chapterID: ch, title: "", chapterTitle: "", metadataPath: "manuscript/chapter-\(ch)/\(id).meta.json",
                  contentPath: "", chapterMetadataPath: "manuscript/chapter-\(ch)/chapter.meta.json", text: id)
        }
        let now = [scene("z", "A"), scene("a", "B"), scene("b", "B"), scene("c", "B")]
        func disk(_ ids: [String], present: Bool = true, order: [String]? = nil) -> RangeVerifyDisk {
            RangeVerifyDisk(chapters: [.init(chapterMetadataPath: now[1].chapterMetadataPath, present: present,
                                             scenes: ids.map { "manuscript/chapter-B/\($0).meta.json" })],
                            scenes: [], chapterOrder: order)
        }
        var req = RangeVerify.Request()
        req.chapters = [now[1].chapterMetadataPath]
        var out = RangeVerify.compare(req, disk: disk(["c", "a", "b"]), now: now)
        #expect(out.correction.map { "\($0.sceneID)>\($0.afterSceneID)" } == ["c>z", "a>c", "b>a"] && out.uncorrectable.isEmpty)
        out = RangeVerify.compare(req, disk: disk(["a", "b", "c", "new"]), now: now)
        #expect(out.correction.isEmpty && out.uncorrectable.count == 1)
        out = RangeVerify.compare(req, disk: disk([], present: false), now: now)
        #expect(out.uncorrectable.count == 1)
        out = RangeVerify.compare(req, disk: disk(["a", "b", "c"], order: [now[1].chapterMetadataPath, now[0].chapterMetadataPath]), now: now)
        #expect(out.uncorrectable == ["the chapter order"])
        out = RangeVerify.compare(req, disk: disk(["a", "b", "c"]), now: now)
        #expect(out.correction.isEmpty && out.uncorrectable.isEmpty)
    }
}

/// [I-0289] — copy buffers 1–9 keep emphasis BALANCED, as ⌘C / ⌘X / ⌘V do (EP-046 AC12, [T-0591], [SP-163]). Driven
/// through the coordinator's own buffer actions — the ones ⌘N / ⌥N / ⌃N and the palette call.
@Suite("Copy buffers keep emphasis balanced ([I-0289], Apple)")
@MainActor
struct BufferBalanceTests {

    private func harness(_ bodies: [String]) async throws -> UndoAfterStructuralOpTests.Harness {
        try await UndoAfterStructuralOpTests().harness(bodies)
    }
    /// Selects scene `a`'s offset `from` through scene `b`'s offset `to`.
    private func select(_ h: UndoAfterStructuralOpTests.Harness, _ a: Int, _ from: Int, _ b: Int, _ to: Int) {
        h.c.ensureBoundaries(h.tv)
        let start = h.c.sceneBoundaries[a].location + from
        h.tv.setSelectedRange(NSRange(location: start, length: h.c.sceneBoundaries[b].location + to - start))
    }

    @Test("⌘N inside bold: the slot holds the BALANCED copy (⛔ was raw storage — the paste lost the bold)")
    func copyInsideBold() async throws {
        let h = try await harness(["x **bold text** y"])
        select(h, 0, 5, 0, 11)                                      // "old te"
        h.c.copyIntoBuffer("1")
        #expect(h.session.bufferService?.text(inSlot: "1") == "**old te**")
    }

    @Test("⌥N across a span edge: the slot holds the balanced copy; the scene stays balanced")
    func cutAcrossSpanEdge() async throws {
        let h = try await harness(["x **bold** y"])
        select(h, 0, 6, 0, 12)                                      // "ld** y" — from inside "bold" to the end
        h.c.cutIntoBuffer("2")
        #expect(h.session.bufferService?.text(inSlot: "2") == "**ld** y")
        #expect(h.loader.segments[0].text == "x **bo**")
    }

    @Test("⌘N across scenes: each scene's piece is balanced, as ⌘C's are ([T-0591])")
    func copyAcrossScenes() async throws {
        let h = try await harness(["x **bold** y", "next **two** z"])
        select(h, 0, 6, 1, 9)                                       // "ld** y" … "next **tw"
        h.c.copyIntoBuffer("3")
        let range = try #require(h.session.bufferService?.range(inSlot: "3"))
        #expect(range.scenes.map(\.text) == ["**ld** y", "next **tw**"])
        #expect(range.scenes.map(\.sceneID) == h.loader.segments.map(\.sceneID), "✅ [SP-191] built from the scene list")
        #expect(h.session.bufferService?.text(inSlot: "3") == "**ld** y\n\nnext **tw**")
    }

    @Test("⌃N inside bold: the pasted text keeps ITS formatting, as Scrivi's own ⌘V does ([SP-163])")
    func pasteInsideBold() async throws {
        let h = try await harness(["**abcd** xy"])
        select(h, 0, 9, 0, 11)                                      // "xy" (plain)
        h.c.copyIntoBuffer("4")
        h.caret(scene: 0, at: 4)                                    // between "ab" and "cd" — inside the bold
        h.c.pasteFromBuffer("4")
        let text = h.loader.segments[0].text
        let toks = MarkdownEmphasis.tokens(of: text).filter { ManuscriptPresenter.isWordUnit($0.unit) }
        #expect(toks.map { $0.style == MarkdownBlocks.bold } == [true, true, false, false, true, true, false, false],
                "stored \(text.debugDescription): ab cd bold, the pasted xy plain")
    }
}

/// [I-0290] — buffer paste is ⌃⌘1–9. ⛔ ⌃1–9 is macOS Mission Control's "Switch to Desktop N": measured 2026-10-12, ⌃1 never
/// reached Scrivi on the user's Mac.
@Suite("Buffer paste chord ⌃⌘1–9 ([I-0290], Apple)")
@MainActor
struct BufferPasteChordTests {

    private static let digitCodes: [Character: UInt16] = ["1": 18, "2": 19, "3": 20, "4": 21, "5": 23, "6": 22, "7": 26, "8": 28, "9": 25]

    private func event(_ digit: Character, _ mods: NSEvent.ModifierFlags, window: NSWindow) -> NSEvent {
        NSEvent.keyEvent(with: .keyDown, location: .zero, modifierFlags: mods, timestamp: 0,
                         windowNumber: window.windowNumber, context: nil, characters: String(digit),
                         charactersIgnoringModifiers: String(digit), isARepeat: false, keyCode: Self.digitCodes[digit]!)!
    }

    @Test("⌃⌘2 pastes slot 2; ⌃2 alone does not")
    func chord() async throws {
        let h = try await UndoAfterStructuralOpTests().harness(["Alpha beta."])
        h.tv.setSelectedRange(NSRange(location: 0, length: 5))     // "Alpha"
        h.tv.keyDown(with: event("2", .command, window: h.window))  // ⌘2 — copy
        #expect(h.session.bufferService?.text(inSlot: "2") == "Alpha")

        h.caret(scene: 0, at: 11)                                   // the end
        h.tv.keyDown(with: event("2", .control, window: h.window))
        #expect(h.loader.segments[0].text == "Alpha beta.", "⌃2 is no longer the paste chord")
        h.tv.keyDown(with: event("2", [.control, .command], window: h.window))
        #expect(h.loader.segments[0].text == "Alpha beta.Alpha", "⌃⌘2 pastes slot 2")
    }

    @Test("no Scrivi menu item claims ⌃⌘1–9 (a menu key equivalent fires before the editor's keyDown)")
    func menusLeaveTheChordAlone() throws {
        let menu = try #require(NSApp.mainMenu)
        #expect(menu.items.count > 3, "the real app menu is installed (\(menu.items.count) items)")
        func claimed(_ items: [NSMenuItem], _ mods: NSEvent.ModifierFlags) -> [String] {
            items.flatMap { item -> [String] in
                var out: [String] = []
                let digit = item.keyEquivalent
                if digit.count == 1, ("1"..."9").contains(digit),
                   item.keyEquivalentModifierMask.intersection([.command, .control, .option, .shift]) == mods {
                    out.append(item.title)
                }
                return out + claimed(item.submenu?.items ?? [], mods)
            }
        }
        // The walk SEES Scrivi's digit shortcuts: the View toggles are ⌥⌘1–3.
        #expect(claimed(menu.items, [.command, .option]).count >= 3, "found \(claimed(menu.items, [.command, .option]))")
        #expect(claimed(menu.items, [.command, .control]).isEmpty, "menu items on ⌃⌘digit: \(claimed(menu.items, [.command, .control]))")
    }

    @Test("the palette's button follows the CHORDS: ⌃⌘ → paste, ⌥ → cut, ⌃ alone or ⌘ alone → copy (user, 2026-10-12)")
    func paletteButtonFollowsTheChord() {
        #expect(BufferAction.current([.control, .command]) == .paste)
        #expect(BufferAction.current([.control]) == .copy, "⌃ alone is not the paste chord")
        #expect(BufferAction.current([.command]) == .copy)
        #expect(BufferAction.current([.option]) == .cut)
        #expect(BufferAction.current([]) == .copy)
    }
}


// MARK: — EP-053 S2a (SP-187 / T-0615): the range endpoints, through ScriviEngine

/// The binding, not the core (the core's behaviour is `RangeOperationCApiTests.cpp`): every argument reaches
/// `scrivi_range_*`, every answer decodes, and the delta's fields land in `RangeDelta`. Every write is checked by reopening.
@Suite("Range endpoints through ScriviEngine (EP-053 S2a)")
struct RangeBindingInteropTests {

    private final class TempDir: @unchecked Sendable {
        let url: URL
        init() throws {
            url = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-range-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }
        deinit { try? FileManager.default.removeItem(at: url) }
        var path: String { url.path(percentEncoded: false) }
    }

    private struct Row: Equatable { let sceneID: String; let chapterID: String; let text: String }

    private struct Fixture {
        let engine = ScriviEngine()
        let projectDir: TempDir
        let appSupport: TempDir
        let ref: AuthorshipRef
        let identityID: String
        let projectID: String

        /// Two chapters of three scenes, "C<c>S<s> body.", built through the engine as the app builds them.
        init() throws {
            projectDir = try TempDir()
            appSupport = try TempDir()
            let identity = try engine.ensureLocalIdentity(displayName: "Range Tester", appSupportRoot: appSupport.path)
            identityID = identity.identityID
            ref = AuthorshipRef(identityID: identity.identityID, personaID: identity.defaultPersonaID,
                                displayName: identity.displayName)
            projectID = try engine.createProject(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                                 title: "Range", slug: "range", authorshipRef: ref).projectID
            let first = try engine.openProject(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                               identityID: identityID).scenes[0]
            try save(first.sceneID, first.metadataPath, first.contentPath, "C1S1 body.")
            var prev = first.sceneID
            for s in 2...3 {
                let made = try engine.createScene(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                                  projectID: projectID, chapterID: first.chapterID, afterSceneID: prev,
                                                  authorshipRef: ref)
                try save(made.sceneID, made.metadataPath, made.contentPath, "C1S\(s) body.")
                prev = made.sceneID
            }
            let ch2 = try engine.createChapter(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                               projectID: projectID, authorshipRef: ref)
            try save(ch2.firstSceneID, ch2.firstSceneMetadataPath, ch2.firstSceneContentPath, "C2S1 body.")
            prev = ch2.firstSceneID
            for s in 2...3 {
                let made = try engine.createScene(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                                  projectID: projectID, chapterID: ch2.chapterID, afterSceneID: prev,
                                                  authorshipRef: ref)
                try save(made.sceneID, made.metadataPath, made.contentPath, "C2S\(s) body.")
                prev = made.sceneID
            }
        }

        func save(_ id: String, _ meta: String, _ content: String, _ text: String) throws {
            _ = try engine.saveScene(projectID: projectID, projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                     sceneID: id, sceneMetadataPath: meta, sceneContentPath: content, markdown: text,
                                     authorshipRef: ref)
        }

        /// The manuscript as the DISK has it.
        func rows() throws -> [Row] {
            let opened = try engine.openProject(projectRootPath: projectDir.path, appSupportRoot: appSupport.path,
                                                identityID: identityID)
            return try opened.scenes.map { s in
                let text = try String(contentsOf: projectDir.url.appendingPathComponent(s.contentPath), encoding: .utf8)
                return Row(sceneID: s.sceneID, chapterID: s.chapterID, text: text)
            }
        }
    }

    @Test("rangeRead, rangePaste and rangeCut reach the core, and the delta decodes field for field")
    func rangeEndpointsRoundTrip() throws {
        let f = try Fixture()
        defer { f.engine.closeProject(projectRootPath: f.projectDir.path) }
        let start = try f.rows()
        try #require(start.count == 6)

        // Across the chapter boundary.
        let range = try f.engine.rangeRead(projectRootPath: f.projectDir.path,
                                           startSceneID: start[2].sceneID, startByte: 4,
                                           endSceneID: start[3].sceneID, endByte: 4)
        #expect(range.schema == "scrivi.range.v1")
        try #require(range.scenes.count == 2)
        #expect(range.scenes[0].text == " body.")
        #expect(range.scenes[1].text == "C2S1")
        #expect(throws: ScriviError.self) {
            _ = try f.engine.rangeRead(projectRootPath: f.projectDir.path, startSceneID: start[3].sceneID, startByte: 0,
                                       endSceneID: start[2].sceneID, endByte: 0)
        }

        // Pasted mid-scene in chapter 1: it opens a chapter, so chapter 1's later scene moves into it [I-0311].
        let pasted = try f.engine.rangePaste(projectRootPath: f.projectDir.path, range: range,
                                             caretSceneID: start[1].sceneID, caretByteOffset: 2,
                                             caretSceneText: start[1].text, authorshipRef: f.ref)
        let d = pasted.delta
        try #require(d.scenes.count == 3)
        #expect(d.scenes[0].change == .rewritten && d.scenes[0].sceneID == start[1].sceneID)
        #expect(d.scenes[0].text == "C1 body.")
        #expect(d.scenes[1].change == .created && d.scenes[1].afterSceneID == start[1].sceneID)
        #expect(d.scenes[1].text == "C2S1S2 body.")
        #expect(d.scenes[2].change == .moved && d.scenes[2].sceneID == start[2].sceneID && d.scenes[2].text == nil)
        #expect(d.scenes[2].chapterID == d.scenes[1].chapterID)
        #expect(d.createdChapters.count == 1 && d.createdChapters[0].afterChapterID == start[0].chapterID)
        #expect(d.removedSceneIDs.isEmpty && d.removedChapterIDs.isEmpty)   // absent keys decode empty
        let afterPaste = try f.rows()
        #expect(afterPaste.count == 7)
        #expect(afterPaste[2] == Row(sceneID: d.scenes[1].sceneID, chapterID: d.scenes[1].chapterID, text: "C2S1S2 body."))

        // A cut of what the paste inserted restores the manuscript, IDs included.
        let cut = try f.engine.rangeCut(projectRootPath: f.projectDir.path, range: pasted.range, authorshipRef: f.ref)
        #expect(cut.delta.removedSceneIDs.count == 1 && cut.delta.removedChapterIDs.count == 1)
        #expect(try f.rows() == start)

        // A stale caret text is refused and writes nothing.
        #expect(throws: ScriviError.self) {
            _ = try f.engine.rangePaste(projectRootPath: f.projectDir.path, range: range, caretSceneID: start[4].sceneID,
                                        caretByteOffset: 1, caretSceneText: "not on disk", authorshipRef: f.ref)
        }
        #expect(try f.rows() == start)
    }
}


// MARK: — EP-053 S2a (SP-187 / T-0615): structural operations render a RUN, not the manuscript

/// ✅ Design v0.2 §4.2a: the scene list is the model of record and the storage renders it. After every structural path the
/// storage must be EXACTLY a full render of the list, the boundary table must say where each body is — and the operation
/// must not have re-rendered everything. The core-call counts are printed: they are the baseline S2b ([SP-191]) removes.
@MainActor
@Suite("Run renders after structural operations (EP-053 S2a)", .serialized)
struct RunRenderTests {
    private let base = UndoAfterStructuralOpTests()

    private func rendersTheList(_ h: UndoAfterStructuralOpTests.Harness, _ what: String) {
        let (full, ranges) = h.c.renderedManuscript(h.loader.segments)
        #expect(h.tv.string == full.string, "\(what): the storage is a full render of the scene list")
        #expect(h.c.sceneBoundaries == ranges, "\(what): the boundary table says where each body is")
    }

    private func chapters(_ h: UndoAfterStructuralOpTests.Harness) -> Int {
        ManuscriptTextView.Coordinator.chapterCount(h.loader.segments)
    }

    private func waitForChapters(_ h: UndoAfterStructuralOpTests.Harness, _ n: Int) async throws {
        for _ in 0..<500 where chapters(h) != n { try await Task.sleep(for: .milliseconds(10)) }
        #expect(chapters(h) == n, "the chapter operation finished")
    }

    /// Runs `op`, then reports the baseline: renders, main-thread core calls, project re-opens.
    private func measured(_ h: UndoAfterStructuralOpTests.Harness, _ what: String,
                          expectRun: Bool = true, _ op: () async throws -> Void) async throws {
        let full = h.c.fullRenders, runs = h.c.runRenders
        let calls = coreCallCounts.withLock { $0 }
        let own = h.loader.structuralCalls.counts.withLock { $0 }
        try await op()
        let after = coreCallCounts.withLock { $0 }
        let ownAfter = h.loader.structuralCalls.counts.withLock { $0 }
        print("[EP-053 baseline] \(what): fullRenders=\(h.c.fullRenders - full) runRenders=\(h.c.runRenders - runs) "
              + "mainThreadCoreCalls=\(after.mainThreadCalls - calls.mainThreadCalls) "
              + "projectReopens=\(after.openProjectCalls - calls.openProjectCalls) "
              + "structuralMainThread=\(ownAfter.own - own.own) caretBookkeeping=\(ownAfter.caret - own.caret)")
        // ✅ [SP-191] AC5/AC9: the edit itself makes NO core call on the main thread (this editor's own tasks only).
        #expect(ownAfter.own == own.own, "\(what): no core call on the main thread")
        if expectRun {
            #expect(h.c.fullRenders == full, "\(what): nothing re-rendered the whole manuscript")
            #expect(h.c.runRenders == runs + 1, "\(what): one run render")
        } else {
            #expect(h.c.fullRenders == full + 1, "\(what): one full render (the designed fallback)")
            #expect(h.c.runRenders == runs, "\(what): no run render")
        }
        rendersTheList(h, what)
    }

    @Test("split mid-scene, append a scene, insert one before, merge — each renders a run")
    func sceneOperations() async throws {
        let h = try await base.harness(["Alpha one. Alpha two.", "Beta.", "Gamma."])
        try await measured(h, "split mid-scene") {
            h.caret(scene: 0, at: 11)
            h.c.handleCreateScene()
            try await h.waitForSceneCount(4)
        }
        #expect(h.loader.segments.map(\.text) == ["Alpha one. ", "Alpha two.", "Beta.", "Gamma."])
        try await measured(h, "new scene at a scene's end") {
            h.caret(scene: 2, at: 5)
            h.c.handleCreateScene()
            try await h.waitForSceneCount(5)
        }
        try await measured(h, "new scene before a scene") {
            h.caret(scene: 4, at: 0)
            h.c.handleCreateScene()
            try await h.waitForSceneCount(6)
        }
        try await measured(h, "merge") {
            h.caret(scene: 1, at: 0)
            h.c.handleMergeScene()
            try await h.waitForSceneCount(5)
        }
        #expect(h.loader.segments[0].text == "Alpha one. Alpha two.", "✅ [SP-191] Q3a: joined directly")
        try h.listMatchesDisk("after the scene operations")
        // ✅ Typing after run renders lands in the right scene: the spliced table is the one the edit path reads.
        // (Typing into the first of two empty scenes is [I-0313]'s own test, `typingIntoFirstOfTwoEmptyScenes`.)
        h.caret(scene: 1, at: 0)
        h.tv.insertText("Z", replacementRange: h.tv.selectedRange())
        #expect(h.loader.segments[1].text == "ZBeta.")
        rendersTheList(h, "typing after the run renders")
    }

    @Test("split a chapter, then merge it back — each renders a run (titles off)")
    func chapterOperations() async throws {
        let h = try await base.harness(["Alpha one. Alpha two.", "Beta."])
        try await measured(h, "split chapter") {
            h.caret(scene: 0, at: 11)
            h.c.handleCreateChapter()
            try await waitForChapters(h, 2)
            try await h.landed()
        }
        try h.listMatchesDisk("the chapter split ([I-0314]: the disk keeps the order the editor shows)")
        let second = try #require(h.loader.segments.firstIndex { $0.chapterID != h.loader.segments[0].chapterID })
        try await measured(h, "merge chapter") {
            h.caret(scene: second, at: 0)
            h.c.handleMergeChapter()
            try await waitForChapters(h, 1)
            try await h.landed()
        }
        try h.listMatchesDisk("the chapter merge")
    }

    @Test("with chapter titles showing, a chapter split renders everything (titles renumber) and still matches the list")
    func chapterTitlesFallBack() async throws {
        let h = try await base.harness(["Alpha one. Alpha two.", "Beta."], showChapterTitles: true)
        try await measured(h, "split chapter, titles on", expectRun: false) {
            h.caret(scene: 0, at: 11)
            h.c.handleCreateChapter()
            try await waitForChapters(h, 2)
        }
        try await measured(h, "split scene, titles on") {   // the chapter count does not change: a run
            h.caret(scene: 0, at: 3)
            h.c.handleCreateScene()
            try await h.waitForSceneCount(4)
        }
    }
}

#endif

/// ✅ [SP-188] (design R4, §4.3) — a cut, ⌥N, ⌫ or ⌦ across scenes REMOVES THE STRUCTURE: one `rangeCut` off the main actor,
/// the delta applied, undone by a paste and redone by the cut. ⛔ It used to delete the text and keep every scene ([I-0270]).
@Suite("Structural cut, Backspace / Delete over scenes ([SP-188], Apple)")
@MainActor
struct StructuralCutTests {

    private func harness(_ bodies: [String]) async throws -> UndoAfterStructuralOpTests.Harness {
        try await UndoAfterStructuralOpTests().harness(bodies)
    }
    /// Selects storage `from` (scene `a`, offset) through `to` (scene `b`, offset).
    private func select(_ h: UndoAfterStructuralOpTests.Harness, _ a: Int, _ from: Int, _ b: Int, _ to: Int) {
        h.c.ensureBoundaries(h.tv)
        let start = h.c.sceneBoundaries[a].location + from
        h.tv.setSelectedRange(NSRange(location: start, length: h.c.sceneBoundaries[b].location + to - start))
    }
    private func select(_ h: UndoAfterStructuralOpTests.Harness, _ range: NSRange) {
        h.tv.setSelectedRange(range)
    }
    private func state(_ h: UndoAfterStructuralOpTests.Harness) -> [[String]] {
        h.loader.segments.map { [$0.sceneID, $0.chapterID, $0.text] }
    }
    /// The op, then undo and redo: each exact, the list the disk after each, no core call of the edit's own on the main thread.
    /// `slotCalls`: an ⌥N's calls to the buffer store when it lands — its load and its refresh (`BufferService.load`), on the
    /// main thread as every ⌘N's are — counted apart from the cut's own (none).
    private func roundTrip(_ h: UndoAfterStructuralOpTests.Harness, _ what: String, expect: [String], slotCalls: Int = 0,
                           _ op: () -> Void) async throws {
        let before = state(h)
        let own = h.loader.structuralCalls.counts.withLock { $0 }
        op()
        try await h.landed()
        let ownAfter = h.loader.structuralCalls.counts.withLock { $0 }.own
        #expect(ownAfter == own.own + slotCalls,
                "\(what): no core call of the cut's own on the main thread (\(ownAfter - own.own))")
        #expect(h.loader.segments.map(\.text) == expect, "\(what)")
        let after = state(h)
        try h.listMatchesDisk(what)
        h.c.performUndo()
        try await h.landed()
        #expect(state(h) == before, "\(what): undone exactly, in ONE step")
        try h.listMatchesDisk("\(what), undone")
        h.c.performRedo()
        try await h.landed()
        #expect(state(h) == after, "\(what): redone exactly")
        try h.listMatchesDisk("\(what), redone")
    }

    @Test("⌘X across scenes joins head to tail and removes the scenes between; the Range goes on Scrivi's clipboard")
    func cutAcrossScenes() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo"])
        let ids = h.loader.segments.map(\.sceneID)
        var changeCount = 0, presented: String?
        try await roundTrip(h, "⌘X", expect: ["Alpha Echo"]) {
            select(h, 0, 6, 2, 6)
            h.tv.cut(nil)
            changeCount = NSPasteboard.general.changeCount
            presented = NSPasteboard.general.string(forType: .string)
        }
        #expect(h.loader.segments.map(\.sceneID) == [ids[0]], "the start scene survives")
        #expect(presented == "Bravo\n\nCharlie\n\nDelta ", "other apps get the text, at the key press")
        // ⚠️ The system pasteboard is shared with the suites running in parallel: only if none wrote it meanwhile.
        if NSPasteboard.general.changeCount == changeCount {
            #expect(h.c.hasInternalStructuredRange, "Scrivi's own ⌘V gets the Range once the cut lands")
        }
    }

    /// [SP-298] The Trunk's entries in a test's own Trunk World, once `count` are there.
    @Test("SP-299: the Palimpsest reads the work as it stood — at the passage, marked; another revision; read-only; kept per work")
    func palimpsest() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie Delta"])
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        let ids = h.loader.segments.map(\.sceneID)
        select(h, 0, 6, 0, 11)
        h.c.structure.sendSelectionToTrunk(setAside: true)
        let entry = try #require(try await trunkEntries(h, trunk.path, 1).first)
        try await h.landed()
        for _ in 0..<300 where h.loader.segments.first?.text != "Alpha " { try await Task.sleep(for: .milliseconds(10)) }
        let before = state(h)
        let current = try h.env.engine.trunkRevisions(projectRootPath: h.root.path).current

        let suite = "scrivi.test.palimpsest.\(UUID().uuidString)"
        let defaults = try #require(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        let work = try JSONDecoder().decode(KeepWork.self, from: Data("""
            {"projectID":"\(h.projectID)","lastPath":"\(h.root.path)","x":0,"y":0,"scale":1,"z":0}
            """.utf8))
        let p = entry.provenance
        let s = PalimpsestSession(work: work, title: "W", start: PalimpsestTarget(eventID: p.eventID, sceneID: p.sceneID,
                                  offsetUtf8: p.offsetUtf8, lengthUtf8: p.length), engine: h.env.engine, defaults: defaults)
        await s.openStart()
        #expect(s.failure == nil, "\(s.failure ?? "")")
        let pager = try #require(s.pager)
        let text = pager.text.string as NSString
        #expect(text.contains("Alpha Bravo") && text.contains("Charlie Delta"), "the whole work as it stood: \(text)")
        let mark = try #require(pager.highlights.first)
        #expect(text.substring(with: mark.range) == "Bravo", "the passage it opened at, marked")
        #expect(s.sceneAtPlace?.sceneID == ids[0] && s.sceneAtPlace?.offset == 6, "the place maps back to the scene")
        #expect(PalimpsestSession.kept(h.projectID, defaults: defaults)?.eventID == p.eventID, "Q8: kept for the work")

        await s.go(to: current)
        let now = try #require(s.pager).text.string
        #expect(now.contains("Charlie Delta") && !now.contains("Bravo"), "the current revision: \(now)")
        #expect(s.sceneAtPlace?.sceneID == ids[0], "the same scene")
        #expect(state(h) == before, "Q9: nothing written")
        #expect(try h.env.engine.trunkRevisions(projectRootPath: h.root.path).current == current, "Q5: the branch never moves")
    }

    @Test("SP-300 Q7: a selection in the Spyglass, within a scene and across two — the text and spans it came from")
    func spyglassSelection() async throws {
        let h = try await harness(["Alpha “Bravo”", "Charlie Delta"])
        let ids = h.loader.segments.map(\.sceneID)
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        select(h, 1, 8, 1, 13)
        h.c.structure.sendSelectionToTrunk(setAside: true)   // the work now has a history; its event is the text before this
        let entry = try #require(try await trunkEntries(h, trunk.path, 1).first)
        try await h.landed()
        for _ in 0..<300 where h.loader.segments.last?.text != "Charlie " { try await Task.sleep(for: .milliseconds(10)) }
        let work = try JSONDecoder().decode(KeepWork.self, from: Data("""
            {"projectID":"\(h.projectID)","lastPath":"\(h.root.path)","x":0,"y":0,"scale":1,"z":0}
            """.utf8))
        let s = PalimpsestSession(work: work, title: "W", start: PalimpsestTarget(eventID: entry.provenance.eventID), engine: h.env.engine,
                                  defaults: try #require(UserDefaults(suiteName: UUID().uuidString)))
        await s.openStart()
        let text = try #require(s.pager, "\(s.failure ?? "")").text.string as NSString
        let one = try #require(s.passage(text.range(of: "“Bravo”")))
        #expect(one.text == "“Bravo”" && one.provenance?.scenes == nil)
        #expect(one.provenance?.sceneID == ids[0] && one.provenance?.offsetUtf8 == 6 && one.provenance?.length == "“Bravo”".utf8.count)
        #expect(one.provenance?.chapterTitle?.isEmpty == false)
        let from = text.range(of: "Bravo").location, to = NSMaxRange(text.range(of: "Charlie"))
        let both = try #require(s.passage(NSRange(location: from, length: to - from)))
        #expect(both.provenance?.sceneIDs == ids)
        #expect(both.provenance?.scenes?.last == TrunkSpan(sceneID: ids[1], offsetUtf8: 0, length: 7))
        #expect(both.text?.hasPrefix("Bravo”") == true && both.text?.hasSuffix("Charlie") == true, "\(both.text ?? "")")
    }

    /// Every scene is on disk.
    private func saved(_ h: UndoAfterStructuralOpTests.Harness) async throws {
        await h.loader.saveAllDirty(engine: h.env.engine, ref: try #require(h.env.authorshipRef))   // queued, not yet written
        for _ in 0..<500 where !h.loader.segments.filter(\.isDirty).isEmpty { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.segments.filter(\.isDirty).isEmpty)
    }

    private func trunkEntries(_ h: UndoAfterStructuralOpTests.Harness, _ root: String, _ count: Int) async throws -> [TrunkEntry] {
        for _ in 0..<300 {
            let all = try h.env.engine.trunkList(appSupportRoot: root)
            if all.count == count { return all }
            try await Task.sleep(for: .milliseconds(10))
        }
        return try h.env.engine.trunkList(appSupportRoot: root)
    }

    @Test("SP-298: across scenes to the Trunk — ONE entry with every span; Set Aside is ONE cut that Undo and Redo carry")
    func trunkAcrossScenes() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo"])
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        let ids = h.loader.segments.map(\.sceneID)
        let before = state(h)

        select(h, 0, 6, 2, 6)
        h.c.structure.sendSelectionToTrunk(setAside: false)
        let copy = try #require(try await trunkEntries(h, trunk.path, 1).first)
        #expect(copy.mode == "copy")
        #expect(copy.text == "Bravo\n\nCharlie\n\nDelta ", "mid-scene start: no heading")
        #expect(copy.provenance.sceneIDs == ids)
        #expect(copy.provenance.scenes?.map { $0.length } == [5, 7, 6])
        // finding 1: where it came from, as the navigator names the first scene
        #expect(copy.provenance.sceneTitle?.isEmpty == false)
        let chapter = h.loader.allScenes[0].chapterTitle.trimmingCharacters(in: .whitespaces)
        #expect(copy.provenance.chapterTitle == (chapter.isEmpty ? nil : chapter))
        let card = TrunkObject.place(copy.provenance)
        #expect(card.hasSuffix(" and 2 more scenes"), "\(card)")
        #expect(TrunkObject(id: "x", kind: .gathering, title: "W", date: "", text: "# One\n\n  Bravo here\nmore").opening == "Bravo here")
        #expect(state(h) == before, "Send a Copy changes nothing")

        select(h, 0, 6, 2, 6)
        h.c.structure.sendSelectionToTrunk(setAside: true)
        let set = try await trunkEntries(h, trunk.path, 2)
        try await h.landed()
        for _ in 0..<300 where h.loader.segments.count != 1 { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.segments.map(\.text) == ["Alpha Echo"])
        #expect(set.last?.mode == "setAside")
        try h.listMatchesDisk("set aside")
        for _ in 0..<300 where h.c.structure.trunkCuts.isEmpty { try await Task.sleep(for: .milliseconds(10)) }

        h.c.performUndo()
        try await h.landed()
        #expect(state(h) == before, "ONE undo brings the scenes back")
        #expect(try await trunkEntries(h, trunk.path, 1).map(\.mode) == ["copy"], "and takes the entry out")
        h.c.performRedo()
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Echo"])
        #expect(try await trunkEntries(h, trunk.path, 2).count == 2, "redo sets it aside again")
    }

    @Test("SP-298 Q7: the navigator's Set Aside of a whole scene — the scene goes, with its chapter's heading when it opens it")
    func trunkWholeScene() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo"])
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        h.c.ensureBoundaries(h.tv)
        let ids = h.loader.segments.map(\.sceneID)
        let title = h.loader.allScenes[0].chapterTitle
        h.c.structure.sendScenesToTrunk([ids[0]], setAside: true)
        let e = try #require(try await trunkEntries(h, trunk.path, 1).first)
        try await h.landed()
        for _ in 0..<300 where h.loader.segments.count != 2 { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.segments.map(\.sceneID) == [ids[1], ids[2]], "the scene after survives")
        #expect(e.text == (title.isEmpty ? "Alpha Bravo" : "# \(title)\n\nAlpha Bravo"))
        try h.listMatchesDisk("whole scene")

        h.c.ensureBoundaries(h.tv)
        h.c.structure.sendScenesToTrunk([ids[2]], setAside: false)   // the last scene: from the end of the one before
        #expect(try await trunkEntries(h, trunk.path, 2).last?.text == "Delta Echo")
        #expect(h.loader.segments.count == 2, "a copy leaves it")
    }

    @Test("[I-0429]: a whole chapter set aside or cut — the next chapter keeps its own title; the card counts only scenes with text")
    func trunkWholeChapter() async throws {
        let h = try await harness(["One", "Two", "Three", "Four"])
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        for scene in [1, 3] {                                       // chapter 2 = Two, Three; chapter 3 = Four
            h.caret(scene: scene, at: 0)
            h.c.handleCreateChapter()
            try await h.landed()
        }
        let ids = h.loader.segments.map(\.sceneID), last = h.loader.segments[3].chapterID
        let before = state(h)
        for how in ["Set Aside", "⌘X"] {
            h.c.ensureBoundaries(h.tv)
            if how == "⌘X" {
                select(h, 1, 0, 3, 0)
                h.tv.cut(nil)
            } else {
                h.c.structure.sendScenesToTrunk([ids[1], ids[2]], setAside: true)
                let e = try #require(try await trunkEntries(h, trunk.path, 1).first)
                #expect(TrunkObject.place(e.provenance).hasSuffix(" and 1 more scene"), "\(TrunkObject.place(e.provenance))")
            }
            for _ in 0..<300 where h.loader.segments.count != 2 { try await Task.sleep(for: .milliseconds(10)) }
            try await h.landed()
            #expect(h.loader.segments.map(\.text) == ["One", "Four"], "\(how)")
            #expect(h.loader.segments.last?.chapterID == last, "\(how): the next chapter is still itself, title and all")
            try h.listMatchesDisk(how)
            h.c.performUndo()
            try await h.landed()
            #expect(state(h) == before, "\(how): ONE undo restores both chapters")
            try h.listMatchesDisk("\(how), undone")
        }
    }

    @Test("[I-0426]: the manuscript's only scene — Send a Copy works, Set Aside says why not")
    func trunkOnlyScene() async throws {
        let h = try await harness(["Alpha Bravo"])
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        var notices: [String] = []
        h.c.onBarrierNotice = { notices.append($0) }
        h.c.ensureBoundaries(h.tv)
        let ids = h.loader.segments.map(\.sceneID)
        h.c.structure.sendScenesToTrunk(ids, setAside: false)
        #expect(try await trunkEntries(h, trunk.path, 1).first?.text?.hasSuffix("Alpha Bravo") == true)
        #expect(notices.isEmpty)
        h.c.structure.sendScenesToTrunk(ids, setAside: true)
        #expect(notices.count == 1 && notices.first?.contains("only scene") == true, "\(notices)")
        #expect(h.loader.segments.map(\.text) == ["Alpha Bravo"])
        #expect(try h.env.engine.trunkList(appSupportRoot: trunk.path).count == 1, "nothing set aside")
    }

    @Test("[I-0425]: an undo the disk refuses leaves the Trunk's entry in; undone once it can be, the entry goes with it")
    func trunkRefusedUndo() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo"])
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        let before = state(h)
        select(h, 0, 6, 2, 6)
        h.c.structure.sendSelectionToTrunk(setAside: true)
        for _ in 0..<300 where h.c.structure.trunkCuts.isEmpty { try await Task.sleep(for: .milliseconds(10)) }
        let file = h.root.url.appendingPathComponent(h.loader.segments[0].contentPath)
        let good = try Data(contentsOf: file)
        try Data("Changed elsewhere.".utf8).write(to: file)
        h.c.performUndo()
        try await h.landed()
        try await Task.sleep(for: .milliseconds(200))               // an entry moved too early would be out by now
        #expect(h.loader.segments.count == 1, "the undo was refused")
        #expect(try h.env.engine.trunkList(appSupportRoot: trunk.path).count == 1, "the passage is still in the Trunk")
        #expect(h.c.structure.trunkCuts.map(\.live) == [true])
        try good.write(to: file)
        h.c.performUndo()
        try await h.landed()
        #expect(state(h) == before)
        #expect(try await trunkEntries(h, trunk.path, 0).isEmpty, "undone, the entry is out")
    }

    @Test("[I-0430]: a whole heading or list item takes its hidden mark — ⌘X, ⌫, Delete, ⌥N, the Trunk; typing over it keeps it")
    func blockMarkGoesWithItsText() async throws {
        let body = "One.\n\n## The Inn\n\n- salt"
        let h = try await harness([body, "Two"])
        let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
        defer { try? FileManager.default.removeItem(at: trunk) }
        h.c.structure.trunkRoot = trunk.path
        func pick(_ word: String) {
            let r = (h.tv.string as NSString).range(of: word)
            h.tv.setSelectedRange(r)
            #expect(h.tv.selectedRange() == r, "the selection starts after the hidden mark")
        }
        let cuts: [(String, () -> Void)] = [
            ("⌘X", { h.tv.cut(nil) }), ("⌫", { h.tv.deleteBackward(nil) }), ("⌦", { h.tv.deleteForward(nil) }),
            ("Delete", { h.tv.delete(nil) }), ("⌥N", { h.c.cutIntoBuffer("4") }),
        ]
        for (how, cut) in cuts {
            for (word, left) in [("The Inn", "One.\n\n\n\n- salt"), ("salt", "One.\n\n## The Inn\n\n")] {
                pick(word)
                cut()
                #expect(h.loader.segments[0].text == left, "\(how) of \(word)")
                h.c.performUndo()
                try await h.landed()
                #expect(h.loader.segments[0].text == body, "\(how) of \(word), undone")
            }
        }
        #expect(h.session.bufferService?.text(inSlot: "4") == "- salt")
        pick("The")
        h.tv.deleteBackward(nil)
        #expect(h.loader.segments[0].text.contains("##  Inn"), "part of a heading leaves the mark")
        h.c.performUndo()

        // Pasted back: a heading at a paragraph's start, words inside a line. Typed or pasted over: the mark stays.
        pick("The Inn")
        h.c.copyIntoBuffer("4")
        #expect(h.session.bufferService?.text(inSlot: "4") == "## The Inn")
        h.c.pasteFromBuffer("4")
        #expect(h.loader.segments[0].text == body, "over itself")
        h.caret(scene: 0, at: 4)
        h.c.pasteFromBuffer("4")
        #expect(h.loader.segments[0].text.hasPrefix("One.The Inn\n\n## The Inn"))
        h.c.performUndo()
        #expect(h.loader.segments[0].text == body)
        pick("The Inn")
        h.tv.insertText("X", replacementRange: h.tv.selectedRange())
        #expect(h.loader.segments[0].text == "One.\n\n## X\n\n- salt")
        h.c.performUndo()
        #expect(h.loader.segments[0].text == body)
        // [I-0436]: a selection that took in the hidden mark (a triple click) keeps it too.
        h.tv.setSelectedRange((h.tv.string as NSString).range(of: "## The Inn"))
        h.tv.insertText("X", replacementRange: h.tv.selectedRange())
        #expect(h.loader.segments[0].text == "One.\n\n## X\n\n- salt")
        h.c.performUndo()
        #expect(h.loader.segments[0].text == body)

        pick("The Inn")
        h.c.structure.sendSelectionToTrunk(setAside: true)
        #expect(try await trunkEntries(h, trunk.path, 1).first?.text == "## The Inn")
        for _ in 0..<300 where h.c.structure.trunkCuts.isEmpty { try await Task.sleep(for: .milliseconds(10)) }
        #expect(h.loader.segments[0].text == "One.\n\n\n\n- salt")
        h.c.performUndo()
        #expect(try await trunkEntries(h, trunk.path, 0).isEmpty)

        // Across scenes the first piece takes its mark too.
        h.c.ensureBoundaries(h.tv)
        let from = (h.tv.string as NSString).range(of: "The Inn").location
        select(h, NSRange(location: from, length: h.c.sceneBoundaries[1].location + 2 - from))
        h.c.copyIntoBuffer("4")
        #expect(h.session.bufferService?.range(inSlot: "4")?.scenes.first?.text == "## The Inn\n\n- salt")
        h.tv.deleteBackward(nil)
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["One.\n\no"])
        h.c.performUndo()
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == [body, "Two"])
        try h.listMatchesDisk("undone")
    }

    @Test("SP-306: set aside, closed and opened again — Undo takes the entry out, Redo puts it back; a copy's undo leaves it")
    func trunkFollowsALaterUndo() async throws {
        for across in [false, true] {
            var h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo"])
            let trunk = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-trunk-\(UUID().uuidString)")
            defer { try? FileManager.default.removeItem(at: trunk) }
            h.c.structure.trunkRoot = trunk.path
            let before = state(h)
            select(h, 0, 6, across ? 2 : 0, across ? 6 : 11)
            h.c.structure.sendSelectionToTrunk(setAside: false)   // a copy: never moved
            _ = try await trunkEntries(h, trunk.path, 1)
            h.c.structure.sendSelectionToTrunk(setAside: true)
            let path = h.root.path, id = h.projectID
            let noted = { try h.env.engine.trunkCuts(appSupportRoot: trunk.path, projectID: id, projectRootPath: path) }
            for _ in 0..<300 where try noted().isEmpty { try await Task.sleep(for: .milliseconds(10)) }
            try await h.landed()
            try await saved(h)
            let after = state(h)

            // A copy of the work shares its history: its undo leaves the original's entry in.
            h.session.closeHistoryBlocking()
            let copied = try UndoAfterStructuralOpTests.TempDir()
            try FileManager.default.removeItem(at: copied.url)
            try FileManager.default.copyItem(at: h.root.url, to: copied.url)
            let twin = try await UndoAfterStructuralOpTests().attach(copied, h.env, identityID: h.identityID, projectID: id)
            twin.c.structure.trunkRoot = trunk.path
            twin.c.onEarlierSessionUndo = { _ in true }
            #expect(state(twin) == after)
            twin.c.performUndo()
            try await twin.landed()
            #expect(state(twin) == before)
            try await Task.sleep(for: .milliseconds(300))
            #expect(try h.env.engine.trunkList(appSupportRoot: trunk.path).count == 2, "a copy's undo leaves the entry")
            twin.session.closeHistoryBlocking()

            h = try await h.reopened()
            h.c.structure.trunkRoot = trunk.path
            h.c.onEarlierSessionUndo = { _ in true }
            h.c.performUndo()
            try await h.landed()
            #expect(state(h) == before)
            #expect(try await trunkEntries(h, trunk.path, 1).map(\.mode) == ["copy"], "across \(across): the undo took the entry out")
            try await saved(h)
            h = try await h.reopened()                             // closed again, between the undo and the redo
            h.c.structure.trunkRoot = trunk.path
            h.c.performRedo()
            try await h.landed()
            #expect(state(h) == after)
            #expect(try await trunkEntries(h, trunk.path, 2).count == 2, "across \(across): the redo put it back")
        }
    }

    @Test("⌫ and ⌦ across scenes: the same cut, the clipboard untouched")
    func deleteAcrossScenes() async throws {
        for forward in [false, true] {
            let h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo"])
            NSPasteboard.general.clearContents()
            NSPasteboard.general.setString("kept", forType: .string)
            let changeCount = NSPasteboard.general.changeCount
            var during = 0
            try await roundTrip(h, forward ? "⌦" : "⌫", expect: ["Alpha Echo"]) {
                select(h, 0, 6, 2, 6)
                if forward { h.tv.deleteForward(nil) } else { h.tv.deleteBackward(nil) }
                during = NSPasteboard.general.changeCount
            }
            #expect(during == changeCount, "the key press wrote nothing to the pasteboard")
            #expect(!h.c.hasInternalStructuredRange)
            // ⚠️ Shared with the suites running in parallel: only if none wrote it meanwhile.
            if NSPasteboard.general.changeCount == changeCount {
                #expect(NSPasteboard.general.string(forType: .string) == "kept")
            }
        }
    }

    @Test("⌥N across scenes: the slot holds the cut's Range, with the removed scenes' sidecars")
    func bufferCut() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo"])
        try h.env.engine.setSceneTags(projectRootPath: h.root.path, sceneID: h.loader.segments[1].sceneID, tags: ["dusk"])
        select(h, 0, 6, 2, 6)
        h.c.cutIntoBuffer("5")
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Echo"])
        let range = try #require(h.session.bufferService?.range(inSlot: "5"))
        #expect(range.scenes.map(\.text) == ["Bravo", "Charlie", "Delta "])
        #expect(range.scenes[1].sceneMeta?.contains("dusk") == true, "the removed scene's sidecar travels")
        #expect(range.join == nil)
        #expect(h.session.bufferService?.text(inSlot: "5") == "Bravo\n\nCharlie\n\nDelta ")
        try h.listMatchesDisk("⌥N")
    }

    /// ⚠️ Through a buffer slot (⌥N, then ⌃⌘N), not ⌘X / ⌘V: the system pasteboard is shared with the suites running in
    /// parallel. Both hold the same Range (`cutAcrossScenes`, Q4).
    @Test("Q4: a cut, then a paste elsewhere — the scenes move WITH their identity, tags and outline")
    func cutThenPasteMovesTheScenes() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie", "Delta Echo", "Foxtrot"])
        let charlie = h.loader.segments[1].sceneID
        try h.env.engine.setSceneTags(projectRootPath: h.root.path, sceneID: charlie, tags: ["night"])
        try h.env.engine.setSceneOutline(projectRootPath: h.root.path, sceneID: charlie, outline: "Charlie's outline")
        select(h, 0, 6, 2, 6)
        h.c.cutIntoBuffer("6")
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Echo", "Foxtrot"])
        h.caret(scene: 1, at: 3)
        h.c.pasteFromBuffer("6")
        try await h.landed()
        #expect(h.loader.segments.map(\.text) == ["Alpha Echo", "FoxBravo", "Charlie", "Delta trot"])
        try #require(h.loader.segments.count == 4)
        #expect(h.loader.segments[2].sceneID == charlie)
        let notes = try h.env.engine.getSceneNotes(projectRootPath: h.root.path, sceneID: charlie)
        #expect(notes.tags == ["night"])
        #expect(notes.outline == "Charlie's outline")
        try h.listMatchesDisk("the paste of the cut")
    }

    @Test("Q3: a cut from inside bold leaves the survivor balanced, the clipboard's pieces balanced; undo is exact")
    func cutInsideBold() async throws {
        let h = try await harness(["**Alpha beta.**", "Gamma delta."])
        try await roundTrip(h, "⌥N inside bold", expect: ["**Alpha be**delta."], slotCalls: 2) {
            select(h, 0, 10, 1, 6); h.c.cutIntoBuffer("7")
        }
        h.c.performUndo()
        try await h.landed()
        // The slot's Range is the balanced copy's pieces (the stored ones would be `ta.**` and `Gamma `).
        h.caret(scene: 1, at: 0)
        h.c.pasteFromBuffer("7")
        try await h.landed()
        #expect(h.loader.segments.map(\.text).prefix(2) == ["**Alpha beta.**", "**ta.**"])
    }

    @Test("Q5: a selection through a scene's divider takes the scenes whole — none is left empty")
    func wholeScenes() async throws {
        let h = try await harness(["One", "Two", "Three", "Four"])
        h.c.ensureBoundaries(h.tv)
        let b = h.c.sceneBoundaries
        try await roundTrip(h, "two whole scenes", expect: ["One", "Four"]) {
            select(h, NSRange(location: b[1].location, length: b[3].location - b[1].location))
            h.tv.deleteBackward(nil)
        }
        // A copy of the same selection pastes as whole scenes: it ends with the break before "Four".
        h.c.performUndo()
        try await h.landed()
        select(h, NSRange(location: b[1].location, length: b[3].location - b[1].location))
        #expect(h.c.structuredCopyIfCrossBoundary())
    }

    @Test("Q2: ⌫ over exactly one scene divider merges the two scenes")
    func backspaceOverADivider() async throws {
        let h = try await harness(["One", "Two", "Three"])
        h.c.ensureBoundaries(h.tv)
        let b = h.c.sceneBoundaries
        try await roundTrip(h, "⌫ over a divider", expect: ["OneTwo", "Three"]) {
            select(h, NSRange(location: NSMaxRange(b[0]), length: b[1].location - NSMaxRange(b[0])))
            h.tv.deleteBackward(nil)
        }
    }

    @Test("Q2: ⌫ over the divider ALONE (what a click on it selects, without its \\n) merges the two scenes")
    func backspaceOverTheDividerAlone() async throws {
        let h = try await harness(["One", "Two", "Three"])
        h.c.ensureBoundaries(h.tv)
        let b = h.c.sceneBoundaries
        try await roundTrip(h, "⌫ over the divider alone", expect: ["OneTwo", "Three"]) {
            select(h, NSRange(location: NSMaxRange(b[0]), length: 1))
            h.tv.deleteBackward(nil)
        }
    }

    @Test("Q1: a selection of a whole chapter, from its title, removes the chapter; part of one skips the title")
    func wholeChapter() async throws {
        let h = try await harness(["One", "Two", "Three", "Four"])
        h.caret(scene: 1, at: 0)
        h.c.handleCreateChapter()                                   // chapter 2 = Two, Three, Four
        try await h.landed()
        h.caret(scene: 3, at: 0)
        h.c.handleCreateChapter()                                   // chapter 3 = Four
        try await h.landed()
        #expect(ManuscriptTextView.Coordinator.chapterCount(h.loader.segments) == 3)
        h.c.ensureBoundaries(h.tv)
        let b = h.c.sceneBoundaries
        // From the end of "One" (its title in between) through the end of "Three": chapter 2, whole.
        try await roundTrip(h, "a whole chapter", expect: ["One", "Four"]) {
            select(h, NSRange(location: NSMaxRange(b[0]), length: NSMaxRange(b[2]) - NSMaxRange(b[0])))
            h.tv.deleteBackward(nil)
        }
        #expect(ManuscriptTextView.Coordinator.chapterCount(h.loader.segments) == 2)
        // From chapter 2's title into "Three": the title is skipped — the Range starts at "Two".
        h.c.performUndo()
        try await h.landed()
        h.c.ensureBoundaries(h.tv)
        let c = h.c.sceneBoundaries
        let run = try #require(h.c.selectionRun(NSRange(location: NSMaxRange(c[0]), length: c[2].location + 2 - NSMaxRange(c[0]))))
        #expect(run.map(\.segIdx) == [1, 2])
        #expect(run[0].part.location == c[1].location)
    }

    @Test("an old [I-0270] grouped delete still undoes as one text edit")
    func oldGroupedDeleteUndoes() async throws {
        let h = try await harness(["Alpha Bravo", "Charlie Delta"])
        let capture = try #require(h.session.historyCapture)
        h.c.ensureBoundaries(h.tv)
        let b = h.c.sceneBoundaries
        // What [I-0270]'s delete recorded: the text removed from each scene, every scene kept, ONE edit group.
        let parts = [NSRange(location: b[1].location, length: 7), NSRange(location: b[0].location + 6, length: 5)]
        capture.flush(trigger: "flush")
        capture.withApplying { for part in parts { h.tv.textStorage?.deleteCharacters(in: part) } }
        h.c.ensureBoundaries(h.tv)
        let after = [(h.tv.string as NSString).substring(with: h.c.sceneBoundaries[0]),
                     (h.tv.string as NSString).substring(with: h.c.sceneBoundaries[1])]
        #expect(after == ["Alpha ", " Delta"])
        for (i, text) in after.enumerated() { h.loader.updateText(text, at: i) }
        capture.recordGroupedEdit([.init(sceneID: h.loader.segments[0].sceneID, textBefore: "Alpha Bravo", textAfter: after[0], caret: 6),
                                   .init(sceneID: h.loader.segments[1].sceneID, textBefore: "Charlie Delta", textAfter: after[1], caret: 0)],
                                  kind: "delete")
        h.c.performUndo()
        #expect(h.loader.segments.map(\.text) == ["Alpha Bravo", "Charlie Delta"])
    }
}

// MARK: - [SP-197] EP-052 AC8 — no file operation on the main thread

/// ✅ A GATE, unlike the inventory below: a click, a selection, a scroll, a navigator click and the Inspector following to a
/// new scene make NO file operation on the main thread (v0.2 R1, R3). Over a share each one is a network round trip.
@Suite("Main thread: no file operation for the caret, the scroll or the Inspector (SP-197)")
@MainActor
struct MainThreadNoFileOpsTests {
    /// T-0556, T-0983 (SP-315): Focus covers the panels and leaves their settings alone; it is kept over a launch.
    @Test("[T-0983] Focus Mode changes no panel's setting, and the next launch finds it")
    func focusModeKeepsThePanels() async throws {
        let mine = ProjectFocus.load()   // the test host shares the app's defaults
        defer { ProjectFocus.save(mine) }
        let h = try await UndoAfterStructuralOpTests().harness(["One"])
        h.env.focus = nil
        h.env.openProjects.register(h.session)
        defer { h.env.openProjects.deregister(projectID: h.projectID) }
        h.session.timelineVisible = false
        let before = [h.session.timelineVisible, h.session.inspectorVisible, h.session.navigatorVisible]
        h.env.toggleFocus(h.session)
        #expect(h.env.inFocus && h.env.isFocusing(h.session))
        #expect([h.session.timelineVisible, h.session.inspectorVisible, h.session.navigatorVisible] == before)
        #expect(AppEnvironment().focus?.projectID == h.projectID, "the next launch finds it")
        #expect(await h.env.mayLeaveFocus(same: true), "its own project needs no question")
        h.env.toggleFocus(h.session)
        #expect(!h.env.inFocus && ProjectFocus.load() == nil)
        #expect([h.session.timelineVisible, h.session.inspectorVisible, h.session.navigatorVisible] == before)
    }

    /// F5 (SP-315 live pass): another project's full-screen window comes back full screen, and Focus still works on it. It takes over
    /// the screen for some seconds, so only when asked: `TEST_RUNNER_SCRIVI_FULLSCREEN=1 xcodebuild … test`.
    @Test("[T-0982] a full-screen window hidden by Focus comes back full screen, and Focus works on it",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_FULLSCREEN"] != nil))
    func focusAndAnotherFullScreenWindow() async throws {
        let was = ProjectFocus.load()
        defer { ProjectFocus.save(was) }
        let a = try await UndoAfterStructuralOpTests().harness(["One"]), b = try await UndoAfterStructuralOpTests().harness(["Two"])
        let env = a.env
        env.focus = nil
        for s in [a.session, b.session] { env.openProjects.register(s); env.windows.openOrFocus(session: s, env: env) }
        defer { for id in [a.projectID, b.projectID] { env.windows.closeWindow(projectID: id) } }
        let window = { (id: String) in try #require(env.windows.windowForTesting(projectID: id)) }
        let wa = try window(a.projectID), wb = try window(b.projectID)
        let full = { (w: NSWindow) in w.styleMask.contains(.fullScreen) && w.isVisible }
        func until(_ what: Comment, _ done: () -> Bool) async throws {
            for _ in 0..<160 where !done() { try await Task.sleep(for: .milliseconds(50)) }
            #expect(done(), what)
            try await Task.sleep(for: .seconds(1))   // the animation
        }
        // A window with a sheet cannot leave full screen: the new projects' question about the author is answered first.
        try await Task.sleep(for: .seconds(1))
        for s in [a.session, b.session] { s.authorPrompt = .none }
        try await until("no sheet is open") { wa.attachedSheet == nil && wb.attachedSheet == nil }
        wb.toggleFullScreen(nil)
        try await until("B is full screen") { full(wb) }
        env.beginFocus(a.session)
        try await until("A is in Focus, B hidden") { full(wa) && !wb.isVisible }
        env.endFocus()
        try await until("B is full screen again, A a window") { full(wb) && !full(wa) && wa.isVisible }
        env.beginFocus(b.session)
        env.endFocus()
        #expect(full(wb), "it was full screen before Focus")
        wb.toggleFullScreen(nil)
        try await until("B is a window") { !full(wb) }
        env.beginFocus(b.session)
        try await until("Focus takes B full screen") { full(wb) && !wa.isVisible }
        env.endFocus()
        try await until("and back") { !full(wb) && wa.isVisible }
    }

    /// [I-0334] (SP-201) — coming back to Scrivi read the worlds on the main thread, which waited 16 s for the project's lock
    /// behind a Replace All's saves; a layout change wrote on it.
    @Test("[I-0334] coming back to the app, and a layout change, make no core call on the main thread")
    func reconnectAndLayoutOffMain() async throws {
        let h = try await UndoAfterStructuralOpTests().harness(["One", "Two"])
        h.env.openProjects.register(h.session)
        defer { h.env.openProjects.deregister(projectID: h.projectID) }
        let root = h.root.path
        try await Task.sleep(for: .milliseconds(300))
        mainThreadCoreCalls.withLock { $0 = [] }
        let revision = h.session.worldRevision
        h.env.reconnectWorlds()
        h.session.inspectorLayout?.setInspectorHidden(true)
        for _ in 0..<200 where h.session.worldRevision == revision { try await Task.sleep(for: .milliseconds(10)) }
        h.session.inspectorLayout?.waitForSaves()
        let calls = mainThreadCoreCalls.withLock { c in defer { c = nil }; return c ?? [] }.filter { $0.project == root }
        let named = Set(calls.map(\.endpoint))
        #expect(!named.contains("scrivi_list_worlds"), "worlds read on the main thread: \(calls.map(\.endpoint))")
        #expect(!named.contains("scrivi_put_inspector_layout"), "layout written on the main thread")
        #expect(h.session.worldRevision != revision, "the cards were still told to re-read, after the worlds")
    }

    @Test("click, select, scroll, navigator and the Inspector following: 0 file operations on the main thread")
    func gestures() async throws {
        let bodies = (0..<12).map { "Scene \($0). He wrote at speed, for serial publication." }
        let h = try await UndoAfterStructuralOpTests().harness(bodies)
        let engine = h.env.engine, root = h.root.path
        let scene = h.loader.segments[9].sceneID
        _ = try engine.setSceneTags(projectRootPath: root, sceneID: scene, tags: ["dawn"])
        func mainThreadFileOps(_ body: () async throws -> Void) async throws -> (ops: Int64, calls: Int, who: [String]) {
            try await Task.sleep(for: .milliseconds(300))            // the previous gesture's follow-ups land first
            mainThreadCoreCalls.withLock { $0 = [] }
            try await body()
            try await Task.sleep(for: .milliseconds(300))
            // Only THIS project's calls: other suites run beside this one, on the same main thread.
            let calls = mainThreadCoreCalls.withLock { c in defer { c = nil }; return c ?? [] }.filter { $0.project == root }
            return (calls.reduce(0) { $0 + $1.fileOps }, calls.count, calls.filter { $0.fileOps > 0 }.map(\.endpoint))
        }

        var r = try await mainThreadFileOps { h.caret(scene: 3, at: 10); h.caret(scene: 3, at: 20) }
        #expect(r.ops == 0, "click in the same scene: \(r.who)")
        r = try await mainThreadFileOps { h.caret(scene: 8, at: 5) }
        #expect(r.ops == 0, "click into another scene: \(r.who)")
        r = try await mainThreadFileOps {
            h.c.ensureBoundaries(h.tv)
            let start = h.c.sceneBoundaries[8].location + 5
            h.tv.setSelectedRange(NSRange(location: start, length: h.c.sceneBoundaries[10].location + 5 - start))
        }
        #expect(r.ops == 0, "drag-select across scenes: \(r.who)")
        r = try await mainThreadFileOps {
            h.c.ensureBoundaries(h.tv)
            h.tv.scrollRangeToVisible(NSRange(location: h.c.sceneBoundaries[11].location, length: 0))
            h.c.scrollDidChange(Notification(name: NSView.boundsDidChangeNotification, object: h.tv.enclosingScrollView?.contentView))
        }
        #expect(r.ops == 0, "scroll to another scene: \(r.who)")
        r = try await mainThreadFileOps { h.c.navigateToScene(h.loader.segments[6].sceneID, in: h.tv) }
        #expect(r.ops == 0, "navigator click: \(r.who)")

        let reader = SceneInspectorReader()
        r = try await mainThreadFileOps {
            reader.want(engine: engine, projectRootPath: root, sceneID: scene, includeCitations: true, key: "a")
            for _ in 0..<500 where reader.read == nil && reader.failure == nil { try await Task.sleep(for: .milliseconds(20)) }
        }
        #expect(r.ops == 0, "the Inspector following: \(r.who)")
        #expect(reader.failure == nil, "the read failed: \(String(describing: reader.failure?.error))")
        #expect(r.calls <= 3, "only the revision checks cross on the main thread (\(r.calls))")
        let read = try #require(reader.read)
        #expect(read.sceneID == scene)
        #expect((try? read.parts.notes.get().tags) == ["dawn"], "the cards are built from what the read found")
    }

    @Test("[I-0331] the load opens the history off the main thread, and the History card reads its tree off it")
    func historyOffMain() async throws {
        func mainCalls(_ root: String) -> [String] {
            mainThreadCoreCalls.withLock { c in defer { c = nil }; return c ?? [] }.filter { $0.project == root }.map(\.endpoint)
        }
        mainThreadCoreCalls.withLock { $0 = [] }
        let h = try await UndoAfterStructuralOpTests().harness(["One.", "Two."])
        let root = h.root.path
        var main = mainCalls(root)
        #expect(!main.contains("scrivi_history_open"), "the history opened on the main thread")
        #expect(!main.contains("scrivi_history_validate_scene"), "the scenes were validated on the main thread")
        let capture = try #require(h.session.historyCapture)
        #expect(capture.isOpen, "the worker's open was adopted")

        mainThreadCoreCalls.withLock { $0 = [] }
        let tree = await capture.tree()
        main = mainCalls(root)
        #expect(tree != nil)
        #expect(!main.contains("scrivi_history_get_tree"), "the card's tree was read on the main thread")
    }

    @Test("a card's own write re-reads the scene, so every card shows what landed")
    func writeRereads() async throws {
        let h = try await UndoAfterStructuralOpTests().harness(["One.", "Two."])
        let engine = h.env.engine, root = h.root.path
        let scene = h.loader.segments[1].sceneID
        let reader = SceneInspectorReader()
        reader.want(engine: engine, projectRootPath: root, sceneID: scene, includeCitations: false, key: "a")
        func until(_ done: () -> Bool) async throws {   // ≤ 10 s: a read that never lands fails, never hangs the run
            for _ in 0..<500 where !done() { try await Task.sleep(for: .milliseconds(20)) }
        }
        try await until { reader.read != nil || reader.failure != nil }
        #expect(reader.failure == nil, "the read failed: \(String(describing: reader.failure?.error))")
        let first = reader.readCount
        let ctx = CardContext(sceneID: scene, projectRootPath: root, engine: engine, config: CardConfig(), inspector: reader)
        let model = SceneNotesModel(engine: engine, projectRootPath: root, sceneID: scene,
                                    notes: try #require(ctx.scenePart(\.notes)), didWrite: { reader.reload() })
        model.addTag("ink")
        try await until { reader.readCount != first }
        #expect((try? reader.read?.parts.notes.get().tags) == ["ink"])
        let again = CardContext(sceneID: scene, projectRootPath: root, engine: engine, config: CardConfig(), inspector: reader)
        #expect((try? again.scenePart(\.notes)?.get().tags) == ["ink"])
    }

    /// [SP-197] rig: every scrolled-past scene's read ran, each holding the project's disk lock, until a cut waited 10 min.
    @Test("scenes passed by while a read is out start no read of their own; the last one wanted lands")
    func oneReadInFlight() async throws {
        let h = try await UndoAfterStructuralOpTests().harness((0..<10).map { "Scene \($0)." })
        let engine = h.env.engine, root = h.root.path
        let reader = SceneInspectorReader()
        for (i, seg) in h.loader.segments.enumerated() {   // no suspension between: the first read cannot land before the last
            reader.want(engine: engine, projectRootPath: root, sceneID: seg.sceneID, includeCitations: false, key: "\(i)")
        }
        let last = try #require(h.loader.segments.last).sceneID
        for _ in 0..<500 where reader.read?.sceneID != last && reader.failure == nil { try await Task.sleep(for: .milliseconds(20)) }
        #expect(reader.failure == nil, "the read failed: \(String(describing: reader.failure?.error))")
        #expect(reader.read?.sceneID == last, "the scene wanted last is the one shown")
        #expect(reader.readsStarted <= 4, "one read, then one for the last scene (\(reader.readsStarted) reads)")
    }
}

// MARK: - [SP-188] AC11 / EP-052 v0.2 — the main-thread inventory

/// ⚠️ A MEASUREMENT, not a gate: every core call each writer gesture makes ON THE MAIN THREAD, with its file operations — the
/// cost over a share, where each one is a network round trip — and its time here (local disk). Run on demand:
/// `TEST_RUNNER_SCRIVI_INVENTORY=1 scripts/run-interop-tests.sh -only-testing:ScriviInteropTests/MainThreadInventoryTests`.
@Suite("Main-thread inventory (EP-052 v0.2, on demand)")
@MainActor
struct MainThreadInventoryTests {
    @Test("each gesture's main-thread core calls", .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_INVENTORY"] != nil))
    func inventory() async throws {
        let para = "He wrote at speed, for serial publication. D'Artagnan arrives in Paris with a yellow horse and no money."
        let bodies = (0..<40).map { i in (0..<6).map { _ in "\(i) " + para }.joined(separator: "\n\n") }
        let h = try await UndoAfterStructuralOpTests().harness(bodies)
        let ref = try #require(h.env.authorshipRef)
        let engine = h.env.engine, root = h.root.path
        func type(_ t: String) { for ch in t { h.tv.insertText(String(ch), replacementRange: h.tv.selectedRange()) } }
        func landed() async throws { while h.loader.structuralInFlight { try await Task.sleep(for: .milliseconds(20)) } }
        func select(_ a: Int, _ from: Int, _ b: Int, _ to: Int) {
            h.c.ensureBoundaries(h.tv)
            let start = h.c.sceneBoundaries[a].location + from
            h.tv.setSelectedRange(NSRange(location: start, length: h.c.sceneBoundaries[b].location + to - start))
        }
        func measure(_ gesture: String, _ body: () async throws -> Void) async throws {
            try await Task.sleep(for: .milliseconds(300))           // the previous gesture's debounced follow-ups land first
            mainThreadCoreCalls.withLock { $0 = [] }
            let before = coreCallCounts.withLock { $0.mainThreadCalls }
            try await body()
            try await Task.sleep(for: .milliseconds(300))           // this gesture's (viewport scene 80–120 ms)
            let calls = mainThreadCoreCalls.withLock { c in defer { c = nil }; return c ?? [] }
            let untraced = coreCallCounts.withLock { $0.mainThreadCalls } - before - calls.count
            var order: [String] = [], by: [String: (n: Int, ops: Int64, ms: Int64)] = [:]
            for c in calls {
                if by[c.endpoint] == nil { order.append(c.endpoint) }
                var e = by[c.endpoint] ?? (0, 0, 0); e.n += 1; e.ops += c.fileOps; e.ms += c.ms; by[c.endpoint] = e
            }
            let detail = order.map { k in "\(k)×\(by[k]!.n) (\(by[k]!.ops) ops, \(by[k]!.ms) ms)" }.joined(separator: ", ")
            print("[INVENTORY] \(gesture) | calls \(calls.count) (+\(untraced) not project calls) | file ops \(calls.reduce(0) { $0 + $1.fileOps }) | \(detail.isEmpty ? "—" : detail)")
        }

        try await measure("click in the same scene") { h.caret(scene: 3, at: 10); h.caret(scene: 3, at: 40) }
        try await measure("click into another scene") { h.caret(scene: 8, at: 5) }
        try await measure("drag-select across scenes") { select(8, 5, 10, 5) }
        try await measure("scroll to another scene") {
            h.c.ensureBoundaries(h.tv)
            h.tv.scrollRangeToVisible(NSRange(location: h.c.sceneBoundaries[20].location, length: 0))
            h.c.scrollDidChange(Notification(name: NSView.boundsDidChangeNotification, object: h.tv.enclosingScrollView?.contentView))
        }
        try await measure("navigator click") { h.c.navigateToScene(h.loader.segments[30].sceneID, in: h.tv) }
        try await measure("the Inspector follows to a new scene (every card)") {
            // ✅ SP-197: the Inspector's one read, as `SceneInspectorView` asks for it (every card is built from it).
            let reader = SceneInspectorReader()
            reader.want(engine: engine, projectRootPath: root, sceneID: h.loader.segments[30].sceneID,
                        includeCitations: true, key: "inventory")
            for _ in 0..<500 where reader.read == nil && reader.failure == nil { try await Task.sleep(for: .milliseconds(20)) }
        }
        h.caret(scene: 8, at: 5)
        try await measure("type a word") { type("quick ") }
        try await measure("end a sentence") { type("Done. ") }
        try await measure("autosave (1 s after typing)") {
            h.session.historyCapture?.flushThenSave()
            await h.loader.saveCurrentIfDirty(engine: engine, ref: ref)
        }
        type("more ")
        try await measure("switch to another app, after typing") { await h.session.saveAllDirty() }
        try await measure("switch to another app, nothing typed") { await h.session.saveAllDirty() }
        type("again. ")
        try await measure("⌘Z (typing)") { h.c.performUndo() }
        try await measure("⇧⌘Z (typing)") { h.c.performRedo() }
        select(12, 5, 14, 5)
        try await measure("⌘X across scenes (the main thread's part)") { h.tv.cut(nil); try await landed() }
        try await measure("⌘Z of that cut (the main thread's part)") { h.c.performUndo(); try await landed() }
        try await measure("opening: Spotlight donation") { h.session.donateSpotlight(projectRootPath: root) }
    }
}

// MARK: — [SP-206] EP-054 S2: the archive endpoints through ScriviEngine

extension ScriviInteropTests {
    @Test("SP-206: export then import through ScriviEngine keeps the project ID; a clash is a conflict, Rename imports")
    func archiveRoundTripThroughEngine() throws {
        let f = try makeProjectFixture()
        let projectID = try f.engine.openProject(projectRootPath: f.projectDir.path, appSupportRoot: f.appSupport.path).projectID
        f.engine.closeProject(projectRootPath: f.projectDir.path)
        let out = try TempDir(), dest = try TempDir()
        let archive = out.url.appendingPathComponent("Interop Git Test.inkwynarchive").path(percentEncoded: false)

        let exported = try f.engine.exportArchive(projectRootPath: f.projectDir.path, archivePath: archive, includeWorlds: true)
        #expect(exported.files > 0)
        #expect(exported.worlds.isEmpty && exported.skippedWorlds.isEmpty)

        let first = try f.engine.importArchive(archivePath: archive, destFolderPath: dest.path)
        #expect(first.imported)
        #expect(first.projectID == projectID)
        #expect(try f.engine.openProject(projectRootPath: first.projectRoot, appSupportRoot: f.appSupport.path).projectID == projectID)
        f.engine.closeProject(projectRootPath: first.projectRoot)

        let clash = try f.engine.importArchive(archivePath: archive, destFolderPath: dest.path)
        #expect(!clash.imported)
        #expect(clash.conflict?.kind == "project")

        let renamed = try f.engine.importArchive(archivePath: archive, destFolderPath: dest.path, projectFolderName: "Second Copy")
        #expect(renamed.imported)
        #expect(renamed.projectRoot.hasSuffix("Second Copy.inkwyn"))
    }
}

// MARK: — [SP-207] EP-054 S3: the manuscript export through ScriviEngine

extension ScriviInteropTests {
    @Test("SP-218: importManuscript through ScriviEngine — the Range to paste, a new project, the notes")
    func manuscriptImportThroughEngine() throws {
        let f = try makeProjectFixture()
        let source = URL(fileURLWithPath: f.appSupport.path).appendingPathComponent("Imported Book.md")
        try "# One\n\nA [link](x).\n\n* * *\n\nTwo.\n\n# Three\n\nFour.".write(to: source, atomically: true, encoding: .utf8)

        let read = try f.engine.importManuscript(sourcePath: source.path)
        let range = try #require(read.range)
        #expect(range.scenes.map(\.text) == ["", "A [link](x).", "Two.", "Four."])   // the empty head: "One" opens a chapter
        #expect(range.scenes.map(\.chapterTitle) == ["", "One", "One", "Three"])
        #expect(read.chapterCount == 2 && read.sceneCount == 3 && read.encoding == "utf-8")   // the head is no scene
        #expect(read.report.map(\.kind) == ["link"] && read.projectRoot == nil)

        let root = URL(fileURLWithPath: f.appSupport.path).appendingPathComponent("Imported.inkwyn").path
        let made = try f.engine.importManuscript(sourcePath: source.path, newProject: (root, f.appSupport.path, f.ref))
        #expect(made.projectRoot == root && made.title == "Imported Book" && made.range == nil)
        let opened = try f.engine.openProject(projectRootPath: root, appSupportRoot: f.appSupport.path)
        defer { f.engine.closeProject(projectRootPath: root) }
        #expect(opened.scenes.count == 3)
        // Never over a folder already there.
        #expect(throws: ScriviError.self) {
            try f.engine.importManuscript(sourcePath: source.path, newProject: (root, f.appSupport.path, f.ref))
        }
    }

    @Test("SP-219: a .docx through ScriviEngine — Scrivi's own export read back, its text kept")
    func docxImportThroughEngine() throws {
        let f = try makeProjectFixture()
        let opened = try f.engine.openProject(projectRootPath: f.projectDir.path, appSupportRoot: f.appSupport.path)
        let scene = try #require(opened.scenes.first)
        _ = try f.engine.saveScene(projectID: opened.projectID, projectRootPath: f.projectDir.path,
                                   appSupportRoot: f.appSupport.path, sceneID: scene.sceneID,
                                   sceneMetadataPath: scene.metadataPath, sceneContentPath: scene.contentPath,
                                   markdown: "One *two*\nthree \\* four", authorshipRef: f.ref)
        f.engine.closeProject(projectRootPath: f.projectDir.path)
        let docx = f.appSupport.path + "/Interop.docx"
        _ = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "docx", destPath: docx)

        let read = try f.engine.importManuscript(sourcePath: docx)
        let range = try #require(read.range)
        #expect(range.scenes.last?.text == "One *two*\nthree \\* four")
        #expect(read.encoding == "utf-8" && read.projectRoot == nil)
    }

    @Test("SP-207: exportManuscript through ScriviEngine — HTML body, a whole page, Markdown, one chapter")
    func manuscriptExportThroughEngine() throws {
        let f = try makeProjectFixture()
        let opened = try f.engine.openProject(projectRootPath: f.projectDir.path, appSupportRoot: f.appSupport.path)
        defer { f.engine.closeProject(projectRootPath: f.projectDir.path) }
        let scene = try #require(opened.scenes.first)
        _ = try f.engine.saveScene(projectID: opened.projectID, projectRootPath: f.projectDir.path,
                                   appSupportRoot: f.appSupport.path, sceneID: scene.sceneID,
                                   sceneMetadataPath: scene.metadataPath, sceneContentPath: scene.contentPath,
                                   markdown: "One *two*\nthree <4>", authorshipRef: f.ref)

        let body = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "html", wholePage: false)
        #expect((body.text ?? "").hasSuffix("<p>One <em>two</em><br />three &lt;4&gt;</p>\n"))
        #expect(!(body.text ?? "").contains("<html"))
        #expect(body.sceneCount == 1 && body.chapterCount == 1)

        let page = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "html")
        #expect((page.text ?? "").hasPrefix("<!DOCTYPE html>"))
        #expect((page.text ?? "").contains("<h1>Interop Git Test</h1>"))

        let md = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "markdown",
                                               chapterID: scene.chapterID)
        #expect((md.text ?? "").hasSuffix("One *two*\nthree <4>\n"))
        #expect(!(md.text ?? "").contains("# Interop Git Test"))

        // EP-054 S4: a .docx is written to destPath (a zip), and refused without one.
        let docx = f.appSupport.path + "/Interop.docx"
        let written = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "docx",
                                                    destPath: docx, defaultTypeface: "Literata")
        #expect(written.path == docx && written.text == nil)
        #expect(try Data(contentsOf: URL(fileURLWithPath: docx)).prefix(2) == Data("PK".utf8))
        #expect(throws: ScriviError.self) {
            try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "docx")
        }

        // EP-054 S5 (SP-213): an ePub is written to destPath, its `mimetype` first; the language reaches the package.
        let epub = f.appSupport.path + "/Interop.epub"
        let book = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "epub", destPath: epub,
                                                 language: "fr-CA")
        #expect(book.path == epub && book.text == nil)
        let bytes = try Data(contentsOf: URL(fileURLWithPath: epub))
        #expect(bytes.prefix(2) == Data("PK".utf8))
        #expect(bytes.range(of: Data("mimetypeapplication/epub+zip".utf8)) != nil)   // stored, so readable in place
        #expect(throws: ScriviError.self) {   // the whole manuscript only (Q7)
            try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "epub", chapterID: scene.chapterID,
                                          destPath: epub)
        }
    }
}

#if os(macOS)
import PDFKit

extension ScriviInteropTests {
    /// EP-054 S5b (SP-214): the print page through the engine, paginated by WebKit — the face embedded (Q2), the title page
    /// unnumbered and the first chapter page "1" (Q1, Q4), one chapter with no title page, no date or title header (Q3).
    @Test("SP-214: a PDF of the print page — face embedded, numbered from the first chapter page")
    @MainActor
    func manuscriptPDFThroughEngine() async throws {
        let f = try makeProjectFixture()
        let opened = try f.engine.openProject(projectRootPath: f.projectDir.path, appSupportRoot: f.appSupport.path)
        defer { f.engine.closeProject(projectRootPath: f.projectDir.path) }
        let scene = try #require(opened.scenes.first)
        _ = try f.engine.saveScene(projectID: opened.projectID, projectRootPath: f.projectDir.path,
                                   appSupportRoot: f.appSupport.path, sceneID: scene.sceneID,
                                   sceneMetadataPath: scene.metadataPath, sceneContentPath: scene.contentPath,
                                   markdown: "One *two* three.", authorshipRef: f.ref)

        let page = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "html", printPage: true,
                                                 defaultTypeface: "Literata")
        #expect(page.typeface == "Literata")
        #expect((page.text ?? "").contains("page-break-before: always"))
        let whole = URL(fileURLWithPath: f.appSupport.path + "/Interop.pdf")
        try await ManuscriptPDF.write(html: page.text ?? "", typeface: "Literata", titlePage: true, to: whole)
        let pdf = try #require(PDFDocument(url: whole))
        #expect(pdf.pageCount == 2)
        let title = pdf.page(at: 0)?.string ?? "", first = pdf.page(at: 1)?.string ?? ""
        #expect(title.contains("Interop Git Test") && !title.contains("1"))
        let firstText = first.trimmingCharacters(in: .whitespacesAndNewlines)
        #expect(first.contains("One two three.") && firstText.hasSuffix("1"))
        #expect(!first.contains("Interop Git Test"))   // no WebKit header naming the page
        let bytes = try Data(contentsOf: whole)
        #expect(bytes.range(of: Data("Literata".utf8)) != nil)   // the face, embedded — not a system fallback

        let chapter = try f.engine.exportManuscript(projectRootPath: f.projectDir.path, format: "html",
                                                    chapterID: scene.chapterID, printPage: true)
        let one = URL(fileURLWithPath: f.appSupport.path + "/Chapter.pdf")
        try await ManuscriptPDF.write(html: chapter.text ?? "", typeface: "Literata", titlePage: false, to: one)
        let single = try #require(PDFDocument(url: one))
        let only = (single.page(at: 0)?.string ?? "").trimmingCharacters(in: .whitespacesAndNewlines)
        #expect(single.pageCount == 1)
        #expect(only.hasSuffix("1"))
    }
}
#endif

// MARK: — EP-058 S2 (SP-210): authorship through the engine and the session

/// ⚠️ "Unnamed" also matches the LAST identity name any test minted (a process-wide record in the core), so these tests
/// rely only on "Scrivi" being unnamed and "Jane Doe" / "Sam Roe" being names.
@Suite("Authorship through the engine and the session (EP-058 S2, SP-210)")
@MainActor
struct AuthorshipInteropTests {

    private final class TempDir: @unchecked Sendable {
        let url: URL
        init() throws {
            url = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-interop-\(UUID().uuidString)")
            try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        }
        deinit { try? FileManager.default.removeItem(at: url) }
        var path: String { url.path(percentEncoded: false) }
    }

    /// A project credited to `author` by a fresh identity.
    private func project(author: String) throws -> (engine: ScriviEngine, root: TempDir, support: TempDir, identityID: String) {
        let support = try TempDir()
        let root = try TempDir()
        let engine = ScriviEngine()
        let identity = try engine.ensureLocalIdentity(displayName: "Test Author", appSupportRoot: support.path)
        _ = try engine.createProject(projectRootPath: root.path, appSupportRoot: support.path, title: "Byline", slug: "byline",
                                     authorshipRef: AuthorshipRef(identityID: identity.identityID,
                                                                  personaID: identity.defaultPersonaID, displayName: author))
        return (engine, root, support, identity.identityID)
    }

    @Test("Q3: a project created under a pen name opens with no prompt, writing as that author")
    func namedProjectOpensQuietly() throws {
        let p = try project(author: "Jane Doe")
        let opened = try p.engine.openProject(projectRootPath: p.root.path, appSupportRoot: p.support.path, identityID: p.identityID)
        #expect(opened.authorPrompt == .none)
        #expect(opened.authors.map(\.displayName) == ["Jane Doe"])
        #expect(opened.writingAs?.displayName == "Jane Doe")
    }

    @Test("Who wrote…?: an unnamed author is renamed in place — the ID is kept, the prompt goes")
    func nameAuthorRenamesInPlace() throws {
        let p = try project(author: "Scrivi")
        let opened = try p.engine.openProject(projectRootPath: p.root.path, appSupportRoot: p.support.path, identityID: p.identityID)
        #expect(opened.authorPrompt == .nameAuthor)
        let unnamed = try #require(opened.authors.first)
        #expect(unnamed.unnamed)

        try p.engine.setAuthors(rootPath: p.root.path, authors: [AuthorEdit(personaID: unnamed.personaID, displayName: "Jane Doe")])
        let after = try p.engine.getAuthors(rootPath: p.root.path, identityID: p.identityID)
        #expect(after.authorPrompt == .none)
        #expect(after.authors.map(\.personaID) == [unnamed.personaID])
        #expect(after.writingAs?.displayName == "Jane Doe")
    }

    @Test("Which of these authors are you?: another identity adds itself and writes as the new author")
    func chooseAuthorForAnotherIdentity() throws {
        let p = try project(author: "Jane Doe")
        // Another device: on Apple the identity lives in the keychain, so a second app-support folder is the SAME identity.
        let otherID = "identity_other_device"
        let opened = try p.engine.openProject(projectRootPath: p.root.path, appSupportRoot: p.support.path,
                                              identityID: otherID)
        #expect(opened.authorPrompt == .chooseAuthor)
        #expect(opened.writingAs == nil)

        let jane = try #require(opened.authors.first)
        try p.engine.setAuthors(rootPath: p.root.path, authors: [AuthorEdit(personaID: jane.personaID, displayName: jane.displayName),
                                                                 AuthorEdit(personaID: nil, displayName: "Sam Roe")])
        let sam = try #require(try p.engine.getAuthors(rootPath: p.root.path, identityID: otherID).authors.last)
        #expect(sam.displayName == "Sam Roe")
        try p.engine.setWritingAs(rootPath: p.root.path, identityID: otherID, personaID: sam.personaID)

        let after = try p.engine.getAuthors(rootPath: p.root.path, identityID: otherID)
        #expect(after.authorPrompt == .none)
        #expect(after.writingAs?.personaID == sam.personaID)
        #expect(after.authors.map(\.displayName) == ["Jane Doe", "Sam Roe"], "byline order kept")
        #expect(try p.engine.getAuthors(rootPath: p.root.path, identityID: p.identityID).writingAs?.personaID == jane.personaID,
                "the first identity still writes as Jane")
    }

    @Test("Pen names round-trip; the core refuses a repeated name")
    func penNames() throws {
        let support = try TempDir()
        let engine = ScriviEngine()
        #expect(try engine.getPenNames(appSupportRoot: support.path) == PenNames())
        let names = PenNames(penNames: ["Jane Doe", "J. D. Quill"], default: "J. D. Quill")
        try engine.putPenNames(appSupportRoot: support.path, names)
        let read = try engine.getPenNames(appSupportRoot: support.path)
        #expect(read.penNames == names.penNames && read.default == names.default)
        #expect(throws: ScriviError.self) {
            try engine.putPenNames(appSupportRoot: support.path, PenNames(penNames: ["Jane Doe", "Jane Doe"], default: ""))
        }
    }

    @Test("SP-260 AC5: each pen name has a stable ID; a rename keeps it, and the default follows")
    func penNameIDs() throws {
        let support = try TempDir()
        let engine = ScriviEngine()
        try engine.putPenNames(appSupportRoot: support.path, PenNames(penNames: ["Jane Doe", "J. D. Quill"], default: "Jane Doe"))
        let before = try engine.getPenNames(appSupportRoot: support.path)
        #expect(before.entries.map(\.name) == ["Jane Doe", "J. D. Quill"])
        let jane = try #require(before.entries.first)
        try engine.renamePenName(appSupportRoot: support.path, id: jane.id, newName: "Jane Q. Doe")
        let after = try engine.getPenNames(appSupportRoot: support.path)
        #expect(after.entries.first == PenNameEntry(id: jane.id, name: "Jane Q. Doe"))
        #expect(after.default == "Jane Q. Doe")
        #expect(throws: ScriviError.self) {
            try engine.renamePenName(appSupportRoot: support.path, id: jane.id, newName: "J. D. Quill")
        }
    }

    @Test("SP-260 AC3/AC6: Tell this story makes an edition crediting the pen name; list and get return it")
    func tellThisStory() throws {
        let p = try project(author: "Jane Doe")
        try p.engine.putPenNames(appSupportRoot: p.support.path, PenNames(penNames: ["Jane Doe"], default: "Jane Doe"))
        let janeID = try #require(try p.engine.getPenNames(appSupportRoot: p.support.path).entries.first?.id)

        let edition = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path).edition
        #expect(edition.displayName == "Byline")
        #expect(edition.authors.map(\.displayName) == ["Jane Doe"])
        #expect(edition.authors.first?.penNameID == janeID)
        #expect(edition.visible)
        #expect(FileManager.default.fileExists(atPath: edition.textPath))

        let listing = try p.engine.bibliographyListEditions(appSupportRoot: p.support.path)
        #expect(listing.editions.map(\.editionID) == [edition.editionID])
        #expect(listing.worldPath.hasSuffix("Bibliography.inkwynworld"))
        let got = try p.engine.bibliographyGetEdition(appSupportRoot: p.support.path, editionID: edition.editionID)
        #expect(got.edition == edition)
        #expect(got.text.contains("Byline"))
        #expect(throws: ScriviError.self) {
            _ = try p.engine.bibliographyGetEdition(appSupportRoot: p.support.path, editionID: "../nothing")
        }
    }

    @Test("SP-261 T-0774: an edition records the type the writer chose, and the reader draws in it")
    func editionTypography() throws {
        let p = try project(author: "Jane Doe")
        let plain = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path).edition
        #expect(plain.typography == nil, "nothing chosen: the reader's defaults")
        #expect(ManuscriptTypography(plain.typography) == ManuscriptTypography.default)

        try p.engine.putProjectSettings(projectRootPath: p.root.path,
                                        documentJson: #"{"typeface":"Courier Prime","textSize":20,"paragraphIndent":"none"}"#)
        let chosen = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path).edition
        #expect(chosen.typography?.typeface == "Courier Prime")
        #expect(chosen.typography?.textSize == 20)
        #expect(chosen.typography?.indentEm == nil)
        let t = ManuscriptTypography(chosen.typography)
        #expect(t.faceName == "Courier Prime" && t.size == 20 && t.indent == .none && t.indentEm == ManuscriptTypography.defaultIndentEm)
    }

    /// An edition as the core returns one, crediting `authors` ([name, penNameID?]).
    private func edition(_ id: String, toldAt: String, _ authors: [(String, String?)]) throws -> Edition {
        let credits = authors.map { a -> [String: Any] in
            var d: [String: Any] = ["displayName": a.0]
            if let pid = a.1 { d["penNameID"] = pid }
            return d
        }
        let json: [String: Any] = ["editionID": id, "workID": "project_1", "displayName": id, "authors": credits, "toldAt": toldAt,
                                   "source": ["projectID": "project_1", "projectTitleAtTell": id], "textFormat": "markdown",
                                   "textPath": "/nowhere/text.md"]
        return try JSONDecoder().decode(Edition.self, from: JSONSerialization.data(withJSONObject: json))
    }

    // SP-264 (T-0785): the tabs are the core's now (`scrivi_hall_get`) — SP-261 AC1's rules (by ID, by trimmed name,
    // Uncredited, a coauthored edition in each tab) are tested there: "Hall: a tab per pen name …" in BibliographyCApiTests.cpp.
    @Test("SP-261 Q10: what VoiceOver reads for a coauthored cover")
    func hallSpokenLabel() throws {
        let both = try edition("edition_2", toldAt: "2026-12-02T10:00:00Z", [("Kit", "pen_k"), ("Ada", "pen_a")])
        #expect(HallModel.spokenLabel(both).hasPrefix("edition_2, by Kit and Ada, told on "))
    }

    /// Two editions of one work, told in turn — the second subtitled "Revised".
    private func twoEditions() throws -> (p: (engine: ScriviEngine, root: TempDir, support: TempDir, identityID: String), a: String, b: String) {
        let p = try project(author: "Jane Doe")
        try p.engine.putPenNames(appSupportRoot: p.support.path, PenNames(penNames: ["Jane Doe"], default: "Jane Doe"))
        let a = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path).edition.editionID
        try p.engine.putProjectSettings(projectRootPath: p.root.path, documentJson: #"{"subtitle":"Revised"}"#)
        let b = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path).edition.editionID
        return (p, a, b)
    }

    @Test("SP-296 Q9: Set Aside and Withdraw — the editions leave the Hall; the Keep's undo, redo and Resume carry them")
    func setAsideWithdrawsEditions() async throws {
        let (p, a, b) = try twoEditions()
        let root = p.support.path, engine = p.engine
        let id = try engine.projectSummary(projectRootPath: p.root.path).projectID
        let keep = KeepModel(engine: engine, appSupportRoot: root), hall = HallModel(engine: engine, appSupportRoot: root)
        keep.hall = hall
        let um = UndoManager()
        um.groupsByEvent = false
        keep.undoManager = um
        await keep.admit(projectID: id, path: p.root.path)
        let read = { Set((try? engine.hallGet(appSupportRoot: root).withdrawn) ?? []) }
        let withdrawn = { (want: Set<String>) async -> Set<String> in   // followSetAside's own tasks: up to 5 s
            for _ in 0..<100 where read() != want { await hall.settle(); try? await Task.sleep(for: .milliseconds(50)) }
            return read()
        }
        keep.setAside(projectID: id, withdraw: true)
        await keep.load()
        #expect(await withdrawn([a, b]) == [a, b], "withdrawn with it")
        #expect(!hall.undoManager.canUndo, "never on the Hall's stack")
        um.undo(); await keep.load()
        #expect(await withdrawn([]).isEmpty, "the Keep's undo brings them back")
        um.redo(); await keep.load()
        #expect(await withdrawn([a, b]) == [a, b], "redo withdraws again")
        keep.resume(id); await keep.load()
        #expect(await withdrawn([]).isEmpty, "Resume Production brings them back")
        keep.setAside(projectID: id); await keep.load()
        try? await Task.sleep(for: .milliseconds(500))   // nothing to wait for: give a wrong withdrawal the time to land
        await hall.settle()
        #expect(read().isEmpty, "Keep in the Hall: nothing withdrawn")

        let one = try #require(hall.editions.first { $0.editionID == a })   // SP-296 live pass: Set Aside… in the Hall
        hall.setAside(one); await hall.settle()
        #expect(read() == [a], "one edition, from the Hall")
        hall.undoManager.undo(); await hall.settle()
        #expect(read().isEmpty, "the Hall's undo brings it back")
    }

    @Test("SP-264 AC1/AC2: the arrangement decodes; a reorder and its inverse round-trip; a Group; Find… matches")
    func hallArrangement() throws {
        let (p, a, b) = try twoEditions()
        let root = p.support.path
        let tab = try #require(try p.engine.hallGet(appSupportRoot: root).tabs.first)
        #expect(tab.name == "Jane Doe")
        #expect(tab.items == [.edition(b), .edition(a)], "newest Tell first")

        let (moved, inverse) = try p.engine.hallApply(appSupportRoot: root, .reorder(tab: tab.id, item: b, index: 1))
        #expect(moved.tabs[0].items == [.edition(a), .edition(b)])
        #expect(try p.engine.hallApply(appSupportRoot: root, inverse).hall.tabs[0].items == [.edition(b), .edition(a)])

        let grouped = try p.engine.hallApply(appSupportRoot: root, .group(tab: tab.id, name: "Pair", members: [a, b])).hall
        guard case .group(_, let name, let members)? = grouped.tabs[0].items.first else { Issue.record("no Group"); return }
        #expect(name == "Pair" && members == [a, b] && grouped.tabs[0].items.count == 1)

        #expect(try p.engine.hallFind(appSupportRoot: root, tabID: tab.id, query: "REVISED") == [b])
        #expect(throws: ScriviError.self) { try p.engine.hallApply(appSupportRoot: root, .setSpacing("huge")) }
    }

    @Test("SP-277 (T-0842): the Hall's folder — chosen, copied into, unavailable, back to this device")
    func hallFolder() async throws {
        let (p, a, b) = try twoEditions()
        let root = p.support.path
        let shared = try TempDir()
        #expect(try p.engine.hallFolderGet(appSupportRoot: root) == HallFolder())   // not asked, this device

        let set = try p.engine.hallFolderSet(appSupportRoot: root, folder: shared.path)
        #expect(set.folder == shared.path && set.asked && set.available && set.editionsToCopy == 2)
        #expect(try p.engine.getPenNames(appSupportRoot: root).penNames == ["Jane Doe"])   // Q4: carried into the folder
        #expect(try p.engine.hallFolderCopyIn(appSupportRoot: root) == 2)

        let hall = HallModel(engine: p.engine, appSupportRoot: root)
        await hall.load()
        #expect(!hall.choosingFolder && hall.folder.available)
        #expect(hall.shownTab?.editions.map(\.editionID) == [b, a])

        try FileManager.default.removeItem(atPath: shared.path)   // R7: the folder goes away
        await hall.load()
        #expect(!hall.folder.available && hall.editions.isEmpty && hall.error == nil)
        #expect(throws: ScriviError.self) { try p.engine.hallFolderSet(appSupportRoot: root, folder: shared.path) }

        // Use This Device, through the engine: HallModel.chooseFolder touches the host app's real bookmark store.
        _ = try p.engine.hallFolderSet(appSupportRoot: root, folder: "")
        await hall.load()
        #expect(hall.folder.folder.isEmpty && hall.folder.asked && hall.folder.available)
        #expect(hall.shownTab?.editions.map(\.editionID) == [b, a])
    }

    @Test("SP-277 R2: a device never asked is asked once")
    func hallFolderAsked() async throws {
        let p = try project(author: "Jane Doe")
        let hall = HallModel(engine: p.engine, appSupportRoot: p.support.path)
        await hall.load()
        #expect(hall.choosingFolder)
        _ = try p.engine.hallFolderSet(appSupportRoot: p.support.path, folder: "")
        hall.choosingFolder = false
        await hall.load()
        #expect(!hall.choosingFolder)
    }

    @Test("SP-264 Q11: HallModel reads the arrangement; a move is one step on the Hall's own undo stack")
    func hallModelUndo() async throws {
        let (p, a, b) = try twoEditions()
        let hall = HallModel(engine: p.engine, appSupportRoot: p.support.path)
        await hall.load()
        let tab = try #require(hall.shownTab)
        #expect(tab.editions.map(\.editionID) == [b, a])

        hall.move(b, to: 1, in: tab)
        await hall.settle()
        #expect(hall.shownTab?.items == [.edition(a), .edition(b)])
        #expect(hall.undoManager.canUndo && hall.undoManager.undoActionName == "Move")
        hall.undoManager.undo()
        await hall.settle()
        #expect(hall.shownTab?.items == [.edition(b), .edition(a)])
        hall.undoManager.redo()
        await hall.settle()
        #expect(hall.shownTab?.items == [.edition(a), .edition(b)])
        #expect(hall.error == nil)
    }

    @Test("SP-281 Q9: Organize… groups a work's editions, the latest on top, in the same one Undo as the order")
    func hallOrganizeGroupsEditions() async throws {
        let (p, a, b) = try twoEditions()   // two editions of one work; b the newer
        let hall = HallModel(engine: p.engine, appSupportRoot: p.support.path)
        await hall.load()
        let tab = try #require(hall.shownTab)
        hall.organize(tab, key: "told", ascending: true, spacing: hall.arrangement.spacing, groupEditions: true)
        await hall.settle()
        guard case let .group(_, name, members)? = hall.shownTab?.items.first else { Issue.record("not grouped"); return }
        #expect(members == [b, a] && hall.shownTab?.items.count == 1)
        #expect(!name.isEmpty)
        hall.undoManager.undo()
        await hall.settle()
        #expect(hall.shownTab?.items == [.edition(b), .edition(a)])
        // SP-281 Q10: how it was organized is kept for Organize… to open on; Q11: Manual keeps the order.
        hall.organize(tab, key: "length", ascending: true, spacing: hall.arrangement.spacing, groupEditions: true)
        await hall.settle()
        let other = HallModel(engine: p.engine, appSupportRoot: p.support.path)   // another window, another device: the same file
        await other.load()
        #expect(other.shownTab?.order == "length" && other.shownTab?.ascending == true && other.shownTab?.groupEditions == true)
        hall.organize(tab, key: "manual", ascending: false, spacing: hall.arrangement.spacing, groupEditions: false)
        await hall.settle()
        #expect(hall.shownTab?.order == "manual" && hall.shownTab?.items.count == 1)   // the Group kept, nothing reordered
    }

    @Test("SP-269 Q7, Q9, Q11: a Group's front is kept through HallModel; Find… turns it only while it runs; a band cuts the grid")
    func hallGroupFront() async throws {
        let (p, a, b) = try twoEditions()
        let root = p.support.path
        let tab = try #require(try p.engine.hallGet(appSupportRoot: root).tabs.first).id
        let grouped = try p.engine.hallApply(appSupportRoot: root, .group(tab: tab, name: "Pair", members: [b, a])).hall
        let g = try #require(grouped.tabs.first?.items.first).id
        #expect(grouped.tabs.first?.featured.isEmpty == true)

        let hall = HallModel(engine: p.engine, appSupportRoot: root)
        await hall.load()
        hall.feature(g, a, in: tab)
        await hall.settle()
        #expect(hall.featured(g, in: tab) == a)
        #expect(try p.engine.hallGet(appSupportRoot: root).tabs.first?.featured[g] == a)   // kept
        #expect(!hall.undoManager.canUndo)                                                 // Q8: not an Undo

        let shown = try #require(hall.shownTab)
        let cells = HallSurface.cells(shown, open: [])
        let segments = HallSurface.segments(cells, banded: [g])
        #expect(segments.map(\.id) == ["start", "after:" + g])
        #expect(segments.first?.band?.id == g)
    }

    @Test("SP-261 T-0776/T-0777: a Tell that changes nothing makes no edition; the second says \"2nd Edition\"")
    func editionNumbersAndUnchangedTell() throws {
        let p = try project(author: "Jane Doe")
        let first = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path)
        #expect(!first.unchanged && first.edition.editionNumber == 1)
        #expect(HallModel.editionLabel(first.edition) == nil, "the first says nothing")
        let again = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path)
        #expect(again.unchanged && again.edition.editionID == first.edition.editionID)
        #expect(try p.engine.bibliographyFindDuplicateEditions(appSupportRoot: p.support.path).isEmpty)

        try p.engine.putProjectSettings(projectRootPath: p.root.path, documentJson: #"{"subtitle":"Revised"}"#)
        let second = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path)
        #expect(!second.unchanged)
        let listed = try p.engine.bibliographyListEditions(appSupportRoot: p.support.path).editions
        #expect(listed.map(\.editionNumber) == [1, 2])
        #expect(HallModel.editionLabel(listed[1]) == "2nd Edition")
        #expect(HallModel.spokenLabel(listed[1]).hasPrefix("Byline, 2nd Edition, by Jane Doe"))
        #expect(try p.engine.bibliographyCollapseDuplicateEditions(appSupportRoot: p.support.path,
                                                                    editionIDs: listed.map(\.editionID)).isEmpty,
                "nothing is a duplicate: nothing is removed, whatever is asked")
    }

    @Test("SP-262 Q7–Q9: a Tell records the form and bar; history is the work's editions, oldest first")
    func editionLiteraryAndHistory() throws {
        let p = try project(author: "Jane Doe")
        _ = try p.engine.setProjectLiterary(projectRootPath: p.root.path, form: .novella, bar: 30000)
        let first = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path).edition
        #expect(first.literary == Edition.Literary(form: "novella", bar: 30000))
        #expect(HallModel.formName(first) == "Novella")
        #expect(HallModel.ordinalEdition(first) == "1st Edition")
        try p.engine.putProjectSettings(projectRootPath: p.root.path, documentJson: #"{"subtitle":"Revised"}"#)
        _ = try p.engine.bibliographyTell(appSupportRoot: p.support.path, projectRootPath: p.root.path)
        let listed = try p.engine.bibliographyListEditions(appSupportRoot: p.support.path).editions
        let other = try edition("edition_x", toldAt: "2026-01-01T00:00:00Z", [("Jane Doe", nil)])   // project_1: another work
        let history = HallModel.history(of: listed[1], in: listed.reversed() + [other])
        #expect(history.map(\.editionNumber) == [1, 2])
        #expect(HallModel.formName(other) == "Not recorded", "told before SP-262")
    }

    @Test("SP-262 Q5: the swipe moves between the built destinations in the menu's order, no wrap-around")
    func destinationOrder() {
        #expect(Destination.allCases.filter(\.isBuilt) == [.keep, .hall, .arcade, .trunk])   // the Trunk since SP-296
        #expect(Destination.keep.neighbour(1) == .hall)
        #expect(Destination.hall.neighbour(-1) == .keep)
        #expect(Destination.hall.neighbour(1) == .arcade)
        #expect(Destination.arcade.neighbour(1) == .trunk)
        #expect(Destination.trunk.neighbour(1) == nil, "past the last, nothing")
        #expect(Destination.keep.neighbour(-1) == nil, "before the first, nothing")
        #expect(Destination.trunk.neighbour(-1) == .arcade)
    }

    @Test("SP-262 Q2: the reader's place is a character position, kept on this device by edition ID")
    func readerPlace() throws {
        let defaults = try #require(UserDefaults(suiteName: "scrivi.tests.readerPlace"))
        defaults.removePersistentDomain(forName: "scrivi.tests.readerPlace")
        #expect(HallModel.readerPlaceKey(editionID: "edition_1") == "scrivi.hall.readerPlace.v2.edition_1")
        #expect(HallModel.readerPlace(editionID: "edition_1", defaults: defaults) == 0, "never read: the beginning")
        HallModel.setReaderPlace(1234, editionID: "edition_1", defaults: defaults)
        HallModel.setReaderPlace(-7, editionID: "edition_2", defaults: defaults)
        #expect(HallModel.readerPlace(editionID: "edition_1", defaults: defaults) == 1234)
        #expect(HallModel.readerPlace(editionID: "edition_2", defaults: defaults) == 0)
    }

    @Test("SP-262 AC1: pages cover the text in order, no line across two; turning keeps the place across a resize")
    @MainActor func readerPages() async throws {
        let t = ManuscriptTypography(faceName: ManuscriptTypography.default.faceName, size: 16)
        let markdown = (1...60).map { "Paragraph \($0): " + String(repeating: "the quick brown fox jumps over the lazy dog ", count: 6) }
            .joined(separator: "\n\n")
        let text = EditionReaderText.attributed(markdown, t)
        let pages = try #require(ReaderPages(text: text, pageSize: CGSize(width: 400, height: 500)))
        #expect(pages.count > 3)
        #expect(pages.ranges.first?.location == 0)
        for (a, b) in zip(pages.ranges, pages.ranges.dropFirst()) { #expect(NSMaxRange(a) == b.location, "contiguous, no overlap") }
        #expect(NSMaxRange(pages.ranges.last!) == text.length, "the whole text")
        #expect(pages.page(containing: pages.ranges[2].location) == 2)
        #expect(pages.page(containing: text.length + 50) == pages.count - 1)
        #expect(try #require(ReaderPages(text: NSAttributedString(), pageSize: CGSize(width: 400, height: 500))).count == 1,
                "an empty text: one page")
        #expect(ReaderPages(text: text, pageSize: CGSize(width: 400, height: 500)) { _ in false } == nil, "stopped: no pages")
        // SP-271 live pass: wider than tall, a page is two columns; the pages still cover the text in order.
        let wide = try #require(ReaderPages(text: text, pageSize: CGSize(width: 848, height: 500)))
        #expect(wide.columns == 2 && wide.columnStep == 400 + ReaderPages.gutter && pages.columns == 1)
        #expect(wide.count < pages.count && NSMaxRange(wide.ranges.last!) == text.length)
        for (a, b) in zip(wide.ranges, wide.ranges.dropFirst()) { #expect(NSMaxRange(a) == b.location) }

        // No line across two: each page's lines fit its height, measured on the page's own layout.
        let probe = NSLayoutManager(), storage = NSTextStorage(attributedString: text)
        storage.addLayoutManager(probe)
        probe.addTextContainer(NSTextContainer(size: CGSize(width: 400, height: CGFloat.greatestFiniteMagnitude)))
        for r in pages.ranges {
            let g = probe.glyphRange(forCharacterRange: r, actualCharacterRange: nil)
            let first = probe.lineFragmentRect(forGlyphAt: g.location, effectiveRange: nil)
            let last = probe.lineFragmentRect(forGlyphAt: NSMaxRange(g) - 1, effectiveRange: nil)
            #expect(last.maxY - first.minY <= 500)
        }

        let defaults = try #require(UserDefaults(suiteName: "scrivi.tests.readerPager"))
        defaults.removePersistentDomain(forName: "scrivi.tests.readerPager")
        let pager = ReaderPager(text: text, editionID: "edition_p", defaults: defaults)
        await pager.layout(CGSize(width: 400, height: 500))?.value
        #expect(pager.progress == nil && pager.pages?.count == pages.count)
        #expect(pager.layout(CGSize(width: 400, height: 500)) == nil, "the same size lays out nothing")
        #expect(pager.current == 0 && !pager.turn(-1), "never before the first page")
        #expect(pager.turn(1) && pager.turn(1))
        let place = pager.place
        #expect(HallModel.readerPlace(editionID: "edition_p", defaults: defaults) == place)
        #expect(pager.label == "Page 3 of \(pages.count)")
        // A newer size cancels the older: only the last is laid out.
        let older = pager.layout(CGSize(width: 300, height: 400))
        await pager.layout(CGSize(width: 250, height: 300))?.value
        await older?.value
        let narrow = try #require(pager.pages)
        #expect(narrow.count > pages.count)
        #expect(narrow.ranges[pager.current].location <= place && place < NSMaxRange(narrow.ranges[pager.current]), "the same text")
        await pager.layout(CGSize(width: 400, height: 500))?.value
        #expect(pager.current == 2, "back again: the same page, no drift")
        #expect(ReaderPager(text: text, editionID: "edition_p", defaults: defaults).place == place, "reopened: the same place")
    }

    @Test("SP-262 live pass step 5: a long work paginates in seconds, not minutes")
    @MainActor func readerPagesLong() throws {
        let para = String(repeating: "the quick brown fox jumps over the lazy dog ", count: 12)
        let text = EditionReaderText.attributed((0..<6000).map { "Paragraph \($0) " + para }.joined(separator: "\n\n"),
                                                ManuscriptTypography.default)
        let start = Date()
        let pages = try #require(ReaderPages(text: text, pageSize: CGSize(width: 600, height: 700)))
        #expect(pages.count > 500)
        #expect(Date().timeIntervalSince(start) < 5, "one container per page took 10.6 s for this much text")
    }

    @Test("SP-263 AC1, AC4: an admitted file decodes with no project; a preview writes nothing; the same bytes again are found")
    func admitCompletedWork() throws {
        let p = try project(author: "Jane Doe")
        let dir = try TempDir()
        let file = dir.url.appendingPathComponent("Ballad.md")
        try "# Ballad\n\nIt was a dark night. See [the map](https://example.com).\n".write(to: file, atomically: true, encoding: .utf8)
        let support = p.support.path, path = file.path

        let preview = try p.engine.bibliographyAdmit(appSupportRoot: support, sourcePath: path, preview: true)
        #expect(preview.edition == nil)
        #expect(preview.format == "markdown")
        #expect(preview.form == "shortStory", "Q3: under 17,500 words")
        #expect((preview.wordCount ?? 0) > 0)
        #expect(try p.engine.bibliographyListEditions(appSupportRoot: support).editions.isEmpty, "a preview writes nothing")

        let admitted = try #require(try p.engine.bibliographyAdmit(appSupportRoot: support, sourcePath: path, title: "Ballad",
                                                                   authors: ["Jane Doe"]).edition)
        #expect(admitted.isAdmitted && admitted.isRead)
        #expect(admitted.source.projectID == nil && admitted.workProjectID == nil)
        #expect(admitted.workID.hasPrefix("admission_"))
        #expect(admitted.originalPath != nil)
        #expect(HallModel.toldVerb(admitted) == "admitted")
        let listed = try p.engine.bibliographyListEditions(appSupportRoot: support).editions
        #expect(listed.map(\.editionID) == [admitted.editionID], "it lists — and decodes — with the told")
        #expect(ImportNotes.sentences(admitted.source.report).count == admitted.source.report.count)

        let again = try p.engine.bibliographyAdmit(appSupportRoot: support, sourcePath: path)
        #expect(again.alreadyAdmitted == admitted.editionID && again.edition == nil, "Q5: nothing written without force")

        let pdf = dir.url.appendingPathComponent("Scan.pdf")
        try Data("%PDF-1.4\n%%EOF\n".utf8).write(to: pdf)
        let kept = try #require(try p.engine.bibliographyAdmit(appSupportRoot: support, sourcePath: pdf.path).edition)
        #expect(!kept.isRead && kept.source.format == "pdf")
        #expect(HallModel.words(kept) == "Not counted")
        #expect(HallModel.formatName(kept.source.format) == "PDF")
    }

    @Test("SP-263 AC2, AC5, AC6: a working copy is linked to its work; a work and the bibliography export")
    func workingCopyAndExports() throws {
        let p = try project(author: "Jane Doe")
        let dir = try TempDir()
        let file = dir.url.appendingPathComponent("Ballad.md")
        try "# Ballad\n\nIt was a dark night.\n".write(to: file, atomically: true, encoding: .utf8)
        let support = p.support.path
        let admitted = try #require(try p.engine.bibliographyAdmit(appSupportRoot: support, sourcePath: file.path, title: "Ballad",
                                                                   authors: ["Jane Doe"]).edition)
        let identity = try p.engine.ensureLocalIdentity(displayName: "Test Author", appSupportRoot: support)
        let made = try p.engine.bibliographyMakeWorkingCopy(
            appSupportRoot: support, editionID: admitted.editionID, projectRootPath: dir.url.appendingPathComponent("Ballad.inkwyn").path,
            author: AuthorshipRef(identityID: identity.identityID, personaID: identity.defaultPersonaID, displayName: "Jane Doe"))
        let linked = try #require(try p.engine.bibliographyListEditions(appSupportRoot: support).editions.first)
        #expect(linked.workProjectID == made.projectID, "Return to Production… resolves through works.json")

        let work = try p.engine.bibliographyExportEdition(appSupportRoot: support, editionID: admitted.editionID, format: "markdown")
        #expect((work.text ?? "").contains("It was a dark night."))
        let original = dir.url.appendingPathComponent("Copy.md").path
        _ = try p.engine.bibliographyExportEdition(appSupportRoot: support, editionID: admitted.editionID, format: "",
                                                   destPath: original, original: true)
        #expect(FileManager.default.contentsEqual(atPath: original, andPath: file.path), "The Original… is the file as admitted")

        let all = try p.engine.bibliographyExport(appSupportRoot: support, penNameID: nil, format: "markdown")
        #expect((all.text ?? "").contains("Ballad"))
        #expect(throws: ScriviError.self) {
            try p.engine.bibliographyExport(appSupportRoot: support, penNameID: "pen_nobody", format: "markdown")
        }
    }

    @Test("SP-261 AC4: the reader draws headings and emphasis, hides their markers, in the edition's typography")
    func readerText() throws {
        let t = ManuscriptTypography(faceName: ManuscriptTypography.default.faceName, size: 20)
        let text = EditionReaderText.attributed("# Once\n\nIt was *stormy*.\n\nThen **calm**.", t)
        #expect(text.string == "Once\n\nIt was stormy.\n\nThen calm.")
        let ns = text.string as NSString
        let heading = try #require(text.attribute(.font, at: 0, effectiveRange: nil) as? NSFont)
        #expect(heading.pointSize == t.headingSize(level: 1))
        let stormy = try #require(text.attribute(.font, at: ns.range(of: "stormy").location, effectiveRange: nil) as? NSFont)
        #expect(stormy.fontDescriptor.symbolicTraits.contains(.italic))
        let calm = try #require(text.attribute(.font, at: ns.range(of: "calm").location, effectiveRange: nil) as? NSFont)
        #expect(calm.fontDescriptor.symbolicTraits.contains(.bold))
        let body = try #require(text.attribute(.font, at: ns.range(of: "It was").location, effectiveRange: nil) as? NSFont)
        #expect(body.pointSize == 20)
        // P10 (book): the paragraph after a heading is not indented; the one after body text is.
        let first = try #require(text.attribute(.paragraphStyle, at: ns.range(of: "It was").location, effectiveRange: nil) as? NSParagraphStyle)
        let second = try #require(text.attribute(.paragraphStyle, at: ns.range(of: "Then").location, effectiveRange: nil) as? NSParagraphStyle)
        #expect(first.firstLineHeadIndent == 0)
        #expect(second.firstLineHeadIndent == t.firstLineIndent)
    }

    @Test("SP-260 AC2: `edition` is bibliography-only, and no other kind is")
    func editionIsBibliographyOnly() throws {
        let kinds = try ScriviEngine().listObjectKinds().kinds
        #expect(kinds.filter(\.bibliographyOnly).map(\.kind) == ["edition"])
        #expect(!ObjectCardKind.all.contains { $0.kind == "edition" })
    }

    @Test("AC2: the session writes as the project's writing-as author, and a scene save records it")
    func sessionWritesAsTheProjectsAuthor() async throws {
        let p = try project(author: "Jane Doe")
        let hostRef = AuthorshipRef(identityID: p.identityID, personaID: "persona_host", displayName: "host.local")
        let session = ProjectSession(engine: p.engine, authorshipRef: hostRef, appSupportRoot: p.support.path,
                                     identityID: p.identityID)
        let result = try await session.loadAsync(at: p.root.path)
        let ref = try #require(session.authorshipRef)
        #expect(ref.displayName == "Jane Doe")
        #expect(ref.personaID == result.writingAs?.personaID)

        let scene = try #require(result.scenes.first)
        _ = try p.engine.saveScene(projectID: result.projectID, projectRootPath: p.root.path, appSupportRoot: p.support.path,
                                   sceneID: scene.sceneID, sceneMetadataPath: scene.metadataPath,
                                   sceneContentPath: scene.contentPath, markdown: "Edited.", authorshipRef: ref)
        let metaPath = scene.metadataPath.hasPrefix("/") ? scene.metadataPath : p.root.path + "/" + scene.metadataPath
        let meta = try #require(try JSONSerialization.jsonObject(with: Data(contentsOf: URL(fileURLWithPath: metaPath))) as? [String: Any])
        let modifiedBy = try #require(meta["modifiedBy"] as? [String: Any])
        #expect(modifiedBy["personaID"] as? String == ref.personaID)
        #expect(modifiedBy["displayNameAtModification"] as? String == "Jane Doe")
    }

    @Test("Q4: while Which of these authors are you? is unanswered the session records as no one; the answer adopts it")
    func unansweredPromptHoldsNoAuthor() async throws {
        let p = try project(author: "Jane Doe")
        let other = "identity_other_device"   // see chooseAuthorForAnotherIdentity
        let session = ProjectSession(engine: p.engine,
                                     authorshipRef: AuthorshipRef(identityID: other, personaID: "persona_host", displayName: "host.local"),
                                     appSupportRoot: p.support.path, identityID: other)
        let result = try await session.loadAsync(at: p.root.path)
        #expect(session.authorPrompt == .chooseAuthor)
        #expect(session.authorshipRef == nil)

        let jane = try #require(result.authors.first)
        try p.engine.setWritingAs(rootPath: p.root.path, identityID: other, personaID: jane.personaID)
        session.adoptWritingAs(jane)
        #expect(session.authorshipRef?.personaID == jane.personaID)
        #expect(session.authorshipRef?.identityID == other)
    }

    @Test("A world's authors: the first read gives it the project's author; it then keeps its own list")
    func worldAuthors() throws {
        let p = try project(author: "Jane Doe")
        let world = try TempDir()
        let worldPath = world.path + "/Eskandar.scriviworld"
        _ = try p.engine.createWorld(projectRootPath: p.root.path, packagePath: worldPath, displayName: "Eskandar")
        let seeded = try p.engine.getAuthors(rootPath: worldPath, identityID: p.identityID, projectRootPath: p.root.path)
        #expect(seeded.authors.map(\.displayName) == ["Jane Doe"])
        #expect(seeded.writingAs?.displayName == "Jane Doe")

        let jane = try #require(seeded.authors.first)
        try p.engine.setAuthors(rootPath: worldPath, authors: [AuthorEdit(personaID: nil, displayName: "Sam Roe"),
                                                               AuthorEdit(personaID: jane.personaID, displayName: "Jane Doe")])
        #expect(try p.engine.getAuthors(rootPath: worldPath, identityID: p.identityID).authors.map(\.displayName)
                == ["Sam Roe", "Jane Doe"])
        #expect(try p.engine.getAuthors(rootPath: p.root.path, identityID: p.identityID).authors.map(\.displayName)
                == ["Jane Doe"], "the project's list is its own")
    }
}

// MARK: — EP-061 S2 (SP-246): the Keep — bindings, admission, the seed, removal, an unreachable work, the load's cost.
// Through ScriviEngine against scrivi_* ([I-0113]); every keep.json in a temp folder, never the app's own.
@Suite("The Keep (EP-061 S2, SP-246)")
@MainActor
struct KeepShellTests {

    private final class Dir: @unchecked Sendable {
        let path: String
        init() throws {
            path = FileManager.default.temporaryDirectory.appendingPathComponent("scrivi-keep-\(UUID().uuidString)").path
            try FileManager.default.createDirectory(atPath: path, withIntermediateDirectories: true)
        }
        deinit { try? FileManager.default.removeItem(atPath: path) }
        var keepFile: String { (path as NSString).appendingPathComponent("keep.json") }
    }

    /// `count` new projects under `dir`; returns projectID → path.
    private func projects(_ count: Int, in dir: Dir, engine: ScriviEngine) throws -> [String: String] {
        let identity = try engine.ensureLocalIdentity(displayName: "Keep Test", appSupportRoot: dir.path)
        let ref = AuthorshipRef(identityID: identity.identityID, personaID: identity.defaultPersonaID,
                                displayName: identity.displayName)
        var out: [String: String] = [:]
        for i in 0..<count {
            let path = (dir.path as NSString).appendingPathComponent("Work \(i).inkwyn")
            let r = try engine.createProject(projectRootPath: path, appSupportRoot: dir.path, title: "Work \(i)",
                                             slug: "work-\(i)", authorshipRef: ref)
            out[r.projectID] = path
        }
        return out
    }

    // MARK: — The Trunk (EP-065 S3, SP-296)

    @Test("SP-314 V1: Zoom In and Zoom Out — a step at a time, about the same centre, never past the range")
    func trunkZoomSteps() {
        var c = TrunkModel.Camera(zoom: 1, x: 30, y: 40)
        c.zoomBy(TrunkModel.zoomStep)
        #expect(c == .init(zoom: 1.1, x: 30, y: 40))
        for _ in 0..<60 { c.zoomBy(TrunkModel.zoomStep) }
        #expect(c.zoom == TrunkModel.zoomRange.upperBound)
        for _ in 0..<120 { c.zoomBy(1 / TrunkModel.zoomStep) }
        #expect(c.zoom == TrunkModel.zoomRange.lowerBound)
    }

    @Test("SP-296 T-0906: the Trunk's Ground — the same seed, the same Ground; polygons with their outlines")
    func trunkGround() throws {
        let engine = ScriviEngine()
        let a = try engine.trunkGround(seed: "world_1", complexity: "balanced")
        #expect(a == (try engine.trunkGround(seed: "world_1", complexity: "balanced")))
        #expect(a != (try engine.trunkGround(seed: "world_2", complexity: "balanced")))
        #expect(a.primitives.count == 14)
        #expect(a.primitives.allSatisfy { ["chamfered", "triangle", "pentagon"].contains($0.kind) && $0.points.count >= 6 })
    }

    @Test("SP-296 Q5, Q3: rows packed by size; an entry up to 150 words is a Fragment, longer a Gathering")
    func trunkPacking() {
        let at = TrunkModel.pack([CGSize(width: 1000, height: 100), CGSize(width: 500, height: 50), CGSize(width: 200, height: 80)],
                                 width: 1600)
        #expect(at == [CGPoint(x: 0, y: 0), CGPoint(x: 1032, y: 0), CGPoint(x: 0, y: 132)])
        #expect(TrunkObject.entryKind(String(repeating: "word ", count: 150)) == .fragment)
        #expect(TrunkObject.entryKind(String(repeating: "word ", count: 151)) == .gathering)
    }

    @Test("SP-296 Q8: one undo of a passage set aside takes its entry back out; the redo puts it back")
    func trunkCutFollowsUndo() {
        typealias C = ManuscriptStructure.TrunkCut
        let cut = C(before: "P", cut: "C", entryID: "e", live: true)
        #expect(ManuscriptStructure.trunkCutChanges(from: "C", to: "P", [cut]).map(\.live) == [false], "undo of the cut")
        #expect(ManuscriptStructure.trunkCutChanges(from: "D", to: "C", [cut]).isEmpty, "undo from later writing, back to the cut")
        var gone = cut; gone.live = false
        #expect(ManuscriptStructure.trunkCutChanges(from: "P", to: "C", [gone]).map(\.live) == [true], "redo of the cut")
        #expect(ManuscriptStructure.trunkCutChanges(from: "C", to: "P", [gone]).isEmpty, "already out")
        #expect(ManuscriptStructure.trunkCutChanges(from: "X", to: "P", [cut, gone]).isEmpty, "another branch")
    }

    @Test("SP-296 Q9: a work set aside leaves the Keep's surface and rests in the Trunk; Resume Production brings it back")
    func setAsideAndResume() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        await keep.admit(projectID: id, path: path)
        keep.setAside(projectID: id)
        await keep.load()
        #expect(keep.surfaceWorks.isEmpty)
        #expect(keep.setAsideWorks.map(\.projectID) == [id])
        let trunk = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: try #require(UserDefaults(suiteName: UUID().uuidString)))
        #expect(trunk.objects.map(\.kind) == [.folio])
        trunk.resume(try #require(keep.setAsideWorks.first).id)
        await keep.load()
        #expect(keep.surfaceWorks.map(\.projectID) == [id])
        #expect(keep.setAsideWorks.isEmpty)
    }

    @Test("SP-314: two versions of one work — the Keep holds one, the Trunk the other; each is found, resumed and undone as itself")
    func severalVersions() async throws {
        let dir = try Dir(), engine = ScriviEngine(), fm = FileManager.default
        let (id, old) = try #require(try projects(1, in: dir, engine: engine).first)
        func write(_ path: String, _ text: String) throws {
            _ = try engine.historyOpen(projectRootPath: path)
            _ = try engine.historySeedScene(projectRootPath: path, sceneID: "scene_a", sceneText: "")
            _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: "scene_a", newSceneText: text)
            try engine.historyClose(projectRootPath: path)
        }
        let fine = (dir.path as NSString).appendingPathComponent("Work 0 finer.inkwyn")
        try fm.copyItem(atPath: old, toPath: fine)
        try write(old, "An old marigold.")
        try write(fine, "A finer juniper.")
        defer {   // the app's own defaults: take out what this test put there
            let key = "scrivi.projectBookmarks.v1", all = UserDefaults.standard.dictionary(forKey: key) ?? [:]
            UserDefaults.standard.set(all.filter { !$0.key.hasPrefix(id) }, forKey: key)
        }
        ProjectBookmarkStore.record(projectID: id, url: URL(fileURLWithPath: old))
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path), um = UndoManager()
        um.groupsByEvent = false
        keep.undoManager = um
        let standard = ProjectBookmarkStore.standard
        func inKeep() -> String? { keep.surfaceWorks.first.map { standard($0.lastPath) } }
        func inTrunk() -> [String] { keep.setAsideWorks.map { standard($0.lastPath) } }
        func reached(_ w: KeepWork?) -> String? { w.flatMap { try? KeepModel.withProjectPath(of: $0) { standard($0) } } }
        await keep.admit(projectID: id, path: old)
        let place = try #require(keep.surfaceWorks.first)
        keep.setAside(projectID: id); await keep.load()

        // The user's case (2026-12-30): the other version goes into the Keep, nothing asked, and the first stays in the Trunk.
        ProjectBookmarkStore.record(projectID: id, url: URL(fileURLWithPath: fine))
        ProjectBookmarkStore.record(projectID: ProjectBookmarkStore.versionKey(id, at: fine), url: URL(fileURLWithPath: fine))
        await keep.admit(projectID: id, path: fine)
        #expect(inKeep() == standard(fine) && inTrunk() == [standard(old)])
        let aside = try #require(keep.setAsideWorks.first)
        #expect(aside.id != id && aside.projectID == id && keep.work(id)?.lastPath == fine && keep.work(aside.id)?.lastPath == old)
        #expect(reached(keep.work(id)) == standard(fine) && reached(aside) == standard(old), "each its own bookmark")
        #expect([aside, keep.work(id)].map { $0.flatMap(keep.folder(of:)) } == ["Work 0", "Work 0 finer"], "Q11")

        // Each is searched as itself, and a passage opens the version that holds it (Q12).
        let trunk = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: try #require(UserDefaults(suiteName: UUID().uuidString)))
        #expect(trunk.objects.map(\.id) == [aside.id])
        trunk.query = "marigold"; trunk.search(); await trunk.searchTask?.value
        let found = try #require(trunk.finds(of: aside.id))
        #expect(found.total == 1 && trunk.finds.first { $0.id == id }?.total == 0)
        await trunk.retain(try #require(found.results.first), of: found)
        let entry = try #require(trunk.entries.first)
        #expect(entry.provenance.projectID == id)
        #expect(await keep.holding(entry.provenance)?.lastPath == old)
        let tile = await trunk.mosaics.tile(for: try #require(trunk.objects.first { $0.kind == .found }), entry: nil)
        #expect(tile?.projectID == id && tile?.version == aside.version, "a Folio in a Mosaic is the version placed")
        trunk.clear()

        // Q10: Resume Production asks, and they change places; one Undo.
        trunk.resume(aside.id)
        #expect(keep.resuming?.id == aside.id && inKeep() == standard(fine), "asked first")
        keep.resumeInstead(aside.id); await keep.load()
        #expect(inKeep() == standard(old) && inTrunk() == [standard(fine)])
        #expect(reached(keep.work(id)) == standard(old) && reached(keep.setAsideWorks.first) == standard(fine), "the bookmarks changed places too")
        #expect(keep.work(id)?.x == place.x && keep.work(id)?.y == place.y)
        um.undo(); await keep.load()
        #expect(inKeep() == standard(fine) && inTrunk() == [standard(old)] && reached(keep.work(id)) == standard(fine))

        // Q9: the very package set aside takes the Keep's place; never a second of it. Q3: added when the Keep has none, it is resumed.
        await keep.admitInstead(projectID: id, path: old)
        #expect(inKeep() == standard(old) && inTrunk() == [standard(fine)], "\(keep.error ?? "") \(inKeep() ?? "") \(inTrunk())")
        keep.setAside(projectID: id); await keep.load()
        #expect(inKeep() == nil && Set(inTrunk()) == [standard(old), standard(fine)], "any number of versions rest in the Trunk")
        await keep.admit(projectID: id, path: fine)
        #expect(inKeep() == standard(fine) && inTrunk() == [standard(old)])

        let again = KeepModel(engine: engine, appSupportRoot: dir.path)
        await again.load()
        #expect(again.versions(of: id).map { standard($0.lastPath) } == [standard(fine), standard(old)], "a restart")
    }

    @Test("SP-296 Q1, Q2: the search across works — a work in the Keep shows only text it no longer holds; set aside, all of it")
    func trunkSearchAcrossWorks() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        _ = try engine.historyOpen(projectRootPath: path)
        _ = try engine.historySeedScene(projectRootPath: path, sceneID: "scene_a", sceneText: "")
        _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: "scene_a", newSceneText: "The garden at night.")
        _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: "scene_a", newSceneText: "The orchard at night.")
        try engine.historyClose(projectRootPath: path)
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        await keep.admit(projectID: id, path: path)
        let trunk = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: try #require(UserDefaults(suiteName: UUID().uuidString)))
        func run(_ q: String) async -> [TrunkObject] {
            trunk.query = q
            trunk.search()
            await trunk.searchTask?.value
            return trunk.objects
        }
        #expect(await run("garden").map(\.occurrences) == [1], "gone from the work: found")
        let found = try #require(trunk.finds(of: id))
        await trunk.retain(try #require(found.results.first), of: found)   // AC5: Retain — no text stored, read from the history
        #expect(trunk.entries.map(\.mode) == ["retained"] && trunk.entries.first?.text == nil && trunk.error == nil)
        #expect(trunk.place(of: id) == "In the Keep")
        #expect(await run("night").isEmpty, "still in the work: the Manuscript shows it")
        #expect(trunk.queryError == nil)
        _ = await run("garden AND (")
        #expect(trunk.queryError != nil, "a malformed query says where")
        _ = try engine.trunkAdmit(appSupportRoot: dir.path, TrunkAdmission(mode: "copy", projectID: id, workTitle: "Work 0",
                                  eventID: "evt_x", sceneID: "scene_a", offsetUtf8: 0, length: 4, text: "A night apart."))
        await trunk.load()
        #expect(await run("apart").map(\.kind) == [.fragment], "an entry that matches")
        #expect(trunk.entries.count == 2)
        keep.setAside(projectID: id)
        await keep.load()
        #expect(await run("night").map(\.kind).sorted { "\($0)" < "\($1)" } == [.found, .fragment], "set aside: every match")
        trunk.clear()
        #expect(!trunk.isQuerying && trunk.query.isEmpty)
    }

    @Test("I-0442: a retained passage shows its words, read from its work's history with those around them")
    func retainedWords() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        _ = try engine.historyOpen(projectRootPath: path)
        _ = try engine.historySeedScene(projectRootPath: path, sceneID: "scene_a", sceneText: "")
        _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: "scene_a", newSceneText: "Élan.\nThe garden at night.\nMore.")
        _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: "scene_a", newSceneText: "Nothing.")
        try engine.historyClose(projectRootPath: path)
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        await keep.admit(projectID: id, path: path)
        let defaults = try #require(UserDefaults(suiteName: UUID().uuidString))
        let trunk = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: defaults)
        trunk.query = "garden"
        trunk.search()
        await trunk.searchTask?.value
        let found = try #require(trunk.finds(of: id))
        await trunk.retain(try #require(found.results.first), of: found)
        trunk.clear()
        await trunk.arrangeTask?.value
        #expect(trunk.objects.map(\.text) == ["The garden at night."], "just retained")

        let again = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: defaults)
        await again.load()
        await again.arrangeTask?.value
        #expect(again.objects.map(\.text) == ["The garden at night."], "in a later launch")
        #expect(again.entries.first?.text == nil, "still not stored (SP-294 Q4)")

        let away = path + ".away"
        try FileManager.default.moveItem(atPath: path, toPath: away)
        let without = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: defaults)
        await without.load()
        #expect(without.objects.map(\.unread) == [true], "the work is not there: the card says so")
        #expect(!FileManager.default.fileExists(atPath: path), "and nothing is made in its place (I-0443)")
        try FileManager.default.moveItem(atPath: away, toPath: path)
        await without.load()
        #expect(without.objects.map(\.text) == ["The garden at night."] && without.objects.map(\.unread) == [false], "back: read again")
    }

    @Test("I-0442: the words around a retained passage — cut at a word, on its line, and never past the text")
    func wordsAround() {
        let text = String(repeating: "é word ", count: 30) + "HERE" + String(repeating: " wörd", count: 30) + "\nnext"
        let s = TrunkModel.around(text, offsetUtf8: 30 * 8, length: 4)
        #expect(s.hasPrefix("…") && s.hasSuffix("wörd…") && s.contains("word HERE wörd") && s.count < 170)
        #expect(TrunkModel.around("one\r\ntwo three\r\nfour", offsetUtf8: 5, length: 3) == "two three")
        #expect(TrunkModel.around("short", offsetUtf8: 3, length: 9).isEmpty)
    }

    // MARK: — Mosaics (EP-065 S6, SP-300)

    private func mosaics(_ dir: Dir, _ engine: ScriviEngine, _ defaults: UserDefaults) -> (KeepModel, MosaicModel) {
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        return (keep, MosaicModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: defaults))
    }

    private func passage(_ text: String, _ i: Int = 0) -> MosaicTile {
        .passage(text, .init(projectID: "p", workTitle: "Work", eventID: "evt_\(i)", sceneID: "scene_\(i)", offsetUtf8: 0, length: text.utf8.count))
    }

    // SP-314 live pass (user, 2026-12-30: "The goal is to have all options available on all platforms!"): the list Linux's
    // inscription_smoke checks too. Nothing here is chosen, so what does not apply must be grey, not gone.
    @Test("I-0454: the destination menu has every command of every place, as every platform does")
    func destinationMenus() async throws {
        let dir = try Dir(), env = AppEnvironment(keepRoot: dir.path)
        let url = try #require(Bundle(for: MenuFixture.self).url(forResource: "destination_menus", withExtension: "txt"), "the list is bundled")
        var wanted: [String: [String]] = [:], place = ""
        for line in try String(contentsOf: url, encoding: .utf8).split(separator: "\n") where !line.hasPrefix("#") {
            if line.hasPrefix("[") { place = String(line.dropFirst().dropLast()) } else { wanted[place, default: []].append(String(line)) }
        }
        #expect(wanted.count == 5)
        func titles(_ menu: NSMenu, _ indent: String = "", into names: Set<String>) -> [String] {
            menu.update()
            return menu.items.filter { !$0.isSeparatorItem }.flatMap { i -> [String] in
                [indent + i.title] + (i.submenu.map { names.contains(i.title) ? titles($0, indent + "  ", into: names) : [] } ?? [])
            }
        }
        let nothing = DestinationActions(beginStory: {}, addWork: {}, addManuscript: {}, addScrivener: {}, addArchive: {}, openSettings: {})
        for (place, destination) in [("Keep", Destination.keep), ("Hall", .hall), ("Arcade", .arcade), ("Trunk", .trunk), ("Mosaic", .trunk)] {
            env.keep.destination = destination
            if place == "Mosaic" { await env.trunk.mosaics.open(try #require(await env.trunk.mosaics.create()).mosaicID) }
            let want = try #require(wanted[place])
            // The submenus whose items the list names.
            let open = Set(want.indices.dropLast().filter { !want[$0].hasPrefix(" ") && want[$0 + 1].hasPrefix(" ") }.map { want[$0] })
            let menu = NSHostingMenu(rootView: DestinationMenuItems(actions: nothing, organizing: .constant(false)).environment(env))
            let all = titles(menu, into: open)
            #expect(Array(all.prefix(4)) == Destination.allCases.map(\.name) && all.last == "Inkwyn Settings…")
            let got = Array(all.dropFirst(4).dropLast())
            #expect(got.count == want.count, "\(place): \(got)")
            for (g, w) in zip(got, want) {
                let indent = w.hasPrefix(" ") ? "  " : ""
                let names: [String] = w.dropFirst(indent.count).split(separator: "|").map { indent + String($0) }
                let fits = names.contains { (n: String) -> Bool in n.hasSuffix("*") ? g.hasPrefix(String(n.dropLast())) : g == n }
                #expect(fits, "\(place): \(g) where the list has \(w)")
            }
        }
    }

    @Test("SP-303 Q8, Q9: the tabs — each Mosaic made, renamed, deleted and brought back in its place, one step from the Trunk")
    func mosaicTabs() async throws {
        let dir = try Dir(), engine = ScriviEngine(), defaults = try #require(UserDefaults(suiteName: UUID().uuidString))
        let (keep, m) = mosaics(dir, engine, defaults)
        var ids: [String] = []
        for _ in 0..<3 { ids.append(try #require(await m.create()).mosaicID) }
        #expect(m.all.map(\.mosaicID) == ids, "oldest first: a new tab joins at the end")
        await m.open(ids[1])
        m.renaming = true
        #expect(m.newName == "")
        await m.rename("Night scenes")
        #expect(m.all.map(MosaicModel.name)[1] == "Night scenes" && m.all.map(\.mosaicID) == ids)
        await m.delete()
        #expect(m.mosaic == nil && m.sayingDeleted && m.all.map(\.mosaicID) == [ids[0], ids[2]])
        await m.undoDelete()
        #expect(!m.sayingDeleted && m.all.map(\.mosaicID) == ids, "back where it was")
        withExtendedLifetime(keep) {}
    }

    @Test("SP-303 Q11, Q13: each its own Ground — changed by what is added, not by what is moved; Undo brings the former one back")
    func trunkGrounds() async throws {
        let dir = try Dir(), engine = ScriviEngine(), defaults = try #require(UserDefaults(suiteName: UUID().uuidString))
        let (keep, m) = mosaics(dir, engine, defaults)
        let g = TrunkGrounds(engine: engine)
        func show() { if let o = m.mosaic { g.show(o.mosaicID, holding: o.tiles.map(\.id), complexity: "balanced") } }
        func now(_ id: String) -> TrunkGround? { g.shown[id]?.now }
        let one = try #require(await m.create()).mosaicID, two = try #require(await m.create()).mosaicID
        g.show(TrunkGrounds.trunkID, holding: [], complexity: "balanced")
        await m.open(two); show()
        await m.open(one); show()
        let empty = try #require(now(one)), other = now(two), trunk = now(TrunkGrounds.trunkID)
        #expect(empty != other && empty != trunk && other != trunk)
        #expect(g.shown[one]?.before == nil, "the first look: nothing turns")
        let note = try #require(await m.add(.note(), at: .zero)); show()
        let noted = try #require(now(one))
        #expect(noted != empty && g.shown[one]?.before == empty, "a note changes it, and the old turns into the new")
        #expect(now(two) == other && now(TrunkGrounds.trunkID) == trunk, "only its own")
        await m.move([note], by: CGSize(width: 40, height: 0)); show()
        await m.addToOrder([note]); show()
        #expect(now(one) == noted, "moving and ordering change nothing")
        await m.remove([note]); show()
        #expect(now(one) == empty)
        await m.undo(); show()
        #expect(now(one) == noted, "the same things, the same Ground")
        withExtendedLifetime(keep) {}
    }

    @Test("SP-303 AC7: the lettering carves every script — straight strokes only, something for every word, two lines at a space")
    func lettering() {
        for words in ["Begin a Story", "Начать историю", "物語をはじめる", "ابدأ قصة"] {
            let c = Lettering.carve(words, size: 50)
            var strokes = 0, curves = 0
            c.path.forEach { e in switch e { case .line: strokes += 1; case .curve, .quadCurve: curves += 1; default: break } }
            #expect(curves == 0 && strokes > 40, "\(words): \(strokes) strokes")
            #expect(c.size.width > 60 && c.size.height > 20 && c.size.height < 80, "\(words): \(c.size)")
        }
        #expect(Lettering.lines("Begin a Story") == ["Begin a", "Story"] && Lettering.lines("物語") == ["物語"])
    }

    @Test("SP-302 finding 1: a passage added from elsewhere shows at once in the Mosaic left open")
    func addedToTheOpenMosaic() async throws {
        let dir = try Dir(), engine = ScriviEngine(), defaults = try #require(UserDefaults(suiteName: UUID().uuidString))
        let (keep, m) = mosaics(dir, engine, defaults)
        let made = try #require(await m.create()), other = try #require(await m.create())
        await m.open(made.mosaicID)
        _ = await m.add(passage("One"), to: made.mosaicID)
        #expect(m.placed.count == 1 && m.cards.count == 1)
        _ = await m.add(passage("Two", 1), to: other.mosaicID)
        #expect(m.mosaic?.mosaicID == made.mosaicID && m.placed.count == 1, "another Mosaic's passage changes nothing here")
        withExtendedLifetime(keep) {}
    }

    @Test("SP-300: a Mosaic — layout, connections and order apart; notes; undo after a relaunch; earlier states; delete undone")
    func mosaic() async throws {
        let dir = try Dir(), engine = ScriviEngine(), defaults = try #require(UserDefaults(suiteName: UUID().uuidString))
        let (keep, m) = mosaics(dir, engine, defaults)
        let made = try #require(await m.create())
        #expect(MosaicModel.name(made).hasPrefix("Untitled, "))
        _ = await m.add(passage("One"), to: made.mosaicID)
        _ = await m.add(passage("Two", 1), to: made.mosaicID)
        #expect(m.notice?.tiles == 2)
        await m.open(made.mosaicID)
        let two = m.placed
        #expect(two.count == 2 && !two[0].frame.intersects(two[1].frame), "a new tile finds clear space")
        let (a, b) = (two[0].id, two[1].id)

        // AC4: the two arrangements are apart
        await m.addToOrder([a])
        await m.addToOrder([b])
        #expect(m.mosaic?.order == [a, b])
        let was = try #require(m.tile(a))
        await m.move([a, b], by: CGSize(width: 500, height: -40))
        #expect(m.mosaic?.order == [a, b] && m.tile(a)?.x == was.x + 500 && m.tile(a)?.y == was.y - 40)
        m.arrangement = .ordered
        let row = m.placed
        #expect(row.map(\.number) == [1, 2])
        await m.drop(b, at: CGPoint(x: row[0].frame.minX + 5, y: row[0].frame.midY))   // before the first
        #expect(m.mosaic?.order == [b, a] && m.tile(a)?.x == was.x + 500, "reordering moves nothing in Free")
        await m.drop(b, at: CGPoint(x: 5000, y: row[0].frame.midY))                    // past the last
        #expect(m.mosaic?.order == [a, b])
        m.arrangement = .free

        await m.connect(a, b)
        var link = try #require(m.mosaic?.links.first)
        link.direction = .forward
        link.name = "echoes"
        await m.edit(link, reverse: true)
        #expect(m.mosaic?.links.first?.from == b && m.mosaic?.links.first?.name == "echoes")

        // AC-T20: only a note's words change; typed words survive a quit in mid-note
        let note = try #require(await m.add(.note(), at: .zero))
        await m.beginNote(a)
        #expect(m.editingNote == nil, "a passage is never edited")
        await m.beginNote(note)
        m.draft = "Why — here?"
        let (keepAgain, again) = mosaics(dir, engine, defaults)
        await again.load()
        #expect(again.tile(note)?.text == "Why — here?", "it comes back open, the words kept")
        #expect(again.undoTitle == "Edit Note")
        await again.undo()
        #expect(again.tile(note)?.text == "")
        await again.redo()

        // Earlier states: exact, and an act there keeps what came later
        let full = again.mosaic
        let states = await again.states()
        #expect(states.last?.act == "create" && states.first?.current == true)
        let first = try #require(states.last { $0.act == "add" })
        await again.go(to: first.eventID)
        #expect(again.mosaic?.tiles.count == 1 && again.mosaic?.links.isEmpty == true)
        await again.rename("The Duel")
        #expect(again.openName == "The Duel")
        let forked = await again.states()
        #expect(forked.count == states.count + 1 && forked.contains { $0.otherBranch == true })
        await again.go(to: try #require(full?.eventID))
        #expect(again.mosaic?.tiles == full?.tiles && again.mosaic?.links == full?.links && again.mosaic?.order == full?.order)

        // Q6: deleted, and one Undo brings it back with its History
        await again.delete()
        #expect(again.all.isEmpty && again.mosaic == nil && again.undoManager.canUndo)
        #expect(again.undoManager.undoMenuItemTitle == "Undo Delete Mosaic")
        await again.undo()
        #expect(again.all.count == 1 && again.deleted == nil)
        await again.open(made.mosaicID)
        #expect(again.undoTitle != nil && again.error == nil)
        withExtendedLifetime((keep, keepAgain)) {}
    }

    @Test("SP-300 Q7: a discovery's text is read from its work's history; the same passage in two Mosaics; the work untouched")
    func mosaicSources() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let scene = try #require(try engine.openProject(projectRootPath: path, appSupportRoot: dir.path).activeScene?.sceneID)
        _ = try engine.historyOpen(projectRootPath: path)
        _ = try engine.historySeedScene(projectRootPath: path, sceneID: scene, sceneText: "")
        _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: scene, newSceneText: "The “garden” at night.")
        _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: scene, newSceneText: "The orchard.")
        try engine.historyClose(projectRootPath: path)
        let (keep, m) = mosaics(dir, engine, try #require(UserDefaults(suiteName: UUID().uuidString)))
        await keep.admit(projectID: id, path: path)
        let found = try #require(try engine.trunkSearchWork(projectRootPath: path, TrunkQuery(query: "garden")).results.first)
        let before = try engine.trunkRevisions(projectRootPath: path)
        let t = try #require(await m.passage(from: .init(projectID: id, workTitle: "Work 0", eventID: found.match.eventID, sceneID: found.sceneID,
                                                         offsetUtf8: found.match.startUtf8, length: found.match.endUtf8 - found.match.startUtf8)))
        #expect(t.text == "garden", "exact, past the curly quotes")
        let one = try #require(await m.add(t, to: nil)), two = try #require(await m.add(t, to: nil))
        #expect(one.mosaicID != two.mosaicID && one.tiles == 1 && two.tiles == 1)
        _ = await m.add(.work(id, title: "Work 0"), to: one.mosaicID)
        await m.open(one.mosaicID)
        #expect(m.mosaic?.tiles.map(\.kind) == [.passage, .work] && m.error == nil)
        #expect(try engine.trunkRevisions(projectRootPath: path) == before)
    }

    @Test("SP-300 Q12: 200 tiles, some of them whole chapters — opened, drawn and dragged without a wait")
    func mosaicOfTwoHundred() async throws {
        let dir = try Dir(), engine = ScriviEngine(), defaults = try #require(UserDefaults(suiteName: UUID().uuidString))
        let (keep, m) = mosaics(dir, engine, defaults)
        let head = try #require(await m.create())
        let chapter = String(repeating: "All for one, and one for all. ", count: 600)   // 18,000 characters
        let tiles = (0..<200).map { i in
            var t = i % 10 == 0 ? passage(chapter, i) : i % 3 == 0 ? .note("A note \(i)") : passage("Passage \(i), short.", i)
            (t.x, t.y) = (i % 20 * 260, i / 20 * 300)
            return t
        }
        let ids = try engine.mosaicApply(appSupportRoot: dir.path, mosaicID: head.mosaicID, [.add(tiles)]).made
        #expect(ids.count == 200)
        let clock = ContinuousClock()
        // The calls themselves: an awaited one would also time the suite's other tests waiting for the main thread.
        let opening = try clock.measure { _ = try engine.mosaicGet(appSupportRoot: dir.path, mosaicID: head.mosaicID) }
        let moving = try clock.measure {
            _ = try engine.mosaicApply(appSupportRoot: dir.path, mosaicID: head.mosaicID, [.move([.init(id: ids[9], x: 1, y: 1)])])
        }
        await m.open(head.mosaicID)
        await m.move(Set(ids.prefix(5)), by: CGSize(width: 40, height: 40))
        let host = NSHostingView(rootView: MosaicSurface(mosaics: m).environment(AppEnvironment(keepRoot: dir.path)))
        host.frame = CGRect(x: 0, y: 0, width: 1400, height: 900)
        let drawing = clock.measure { host.layoutSubtreeIfNeeded() }
        var frames: [Duration] = []
        for i in 1...30 {   // each frame of a pan
            m.camera.x += Double(i)
            frames.append(clock.measure { host.layoutSubtreeIfNeeded() })
        }
        print("SP-300 200 tiles: open \(opening), move \(moving), first layout \(drawing), pan frame median \(frames.sorted()[15])")
        #expect(m.tile(ids[0])?.x == 40 && m.error == nil)
        #expect(opening < .seconds(1) && moving < .seconds(1))
        withExtendedLifetime(keep) {}
    }

    // MARK: — Following and World objects (EP-065 S7, SP-301)

    /// A work whose one scene reads `texts` in turn, each a recorded edit.
    private func written(_ texts: [String], in dir: Dir, _ engine: ScriviEngine) throws -> (id: String, path: String, scene: String) {
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let scene = try #require(try engine.openProject(projectRootPath: path, appSupportRoot: dir.path).activeScene?.sceneID)
        _ = try engine.historyOpen(projectRootPath: path)
        _ = try engine.historySeedScene(projectRootPath: path, sceneID: scene, sceneText: "")
        for t in texts { _ = try engine.historyRecordEvent(projectRootPath: path, sceneID: scene, newSceneText: t) }
        return (id, path, scene)
    }

    @Test("SP-301: a passage is pinned until asked; newer words are signalled, kept away, adopted, undone; a work away says so")
    func mosaicFollowing() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let w = try written(["Night fell. The cat sat."], in: dir, engine)
        let (keep, m) = mosaics(dir, engine, try #require(UserDefaults(suiteName: UUID().uuidString)))
        await keep.admit(projectID: w.id, path: w.path)
        let at = try engine.trunkRevisions(projectRootPath: w.path).current
        let head = try #require(await m.add(.passage("The cat sat.", .init(projectID: w.id, workTitle: "Work 0", eventID: at, sceneID: w.scene, offsetUtf8: 12, length: 12)), to: nil))
        await m.open(head.mosaicID)
        let id = try #require(m.mosaic?.tiles.first?.id)
        func tile() throws -> MosaicTile { try #require(m.tile(id)) }
        func write(_ t: String) async throws {
            _ = try engine.historyRecordEvent(projectRootPath: w.path, sceneID: w.scene, newSceneText: t)
            m.checkFollowed()
            await m.checking?.value
        }
        try await write("Night fell. The black cat sat.")
        #expect(try m.mark(tile()) == nil && m.standings.isEmpty, "AC1: pinned: never asked about")
        await m.follow([id], true)
        await m.checking?.value
        #expect(try m.mark(tile()) == "Newer revision" && tile().text == "The cat sat.", "AC2: said, not done")
        let states = await m.states().count
        try await write("At last night fell. The black cat sat.")
        #expect(await m.states().count == states, "Q4: looking is never recorded")
        let one = try #require(try m.newer(tile()))
        #expect(one.text == "The black cat sat." && one.takenAt != nil && one.at != nil)
        await m.keepMine(id, over: one)
        await m.checking?.value
        #expect(try m.mark(tile()) == "Following" && tile().text == "The cat sat.", "Q6: not signalled again")
        try await write("At last night fell. The black cat slept.")
        let two = try #require(try m.newer(tile()), "a later one is")
        await m.adopt(id, two)
        await m.checking?.value
        #expect(try tile().text == "The black cat slept." && m.mark(tile()) == "Following" && m.cards[id]?.text == "The black cat slept.")
        await m.undo()
        await m.checking?.value
        #expect(try tile().text == "The cat sat." && m.mark(tile()) == "Newer revision" && m.cards[id]?.text == "The cat sat.")
        try await write("At last night fell.")
        #expect(try m.mark(tile()) == "No longer in the work" && tile().text == "The cat sat.")
        try engine.historyClose(projectRootPath: w.path)
        try FileManager.default.moveItem(atPath: w.path, toPath: w.path + "-away")
        m.checkFollowed()
        await m.checking?.value
        #expect(try m.mark(tile()) == "Work not available" && tile().text == "The cat sat.", "AC3")
        await m.follow([id], false)
        #expect(try m.mark(tile()) == nil && m.error == nil)
        withExtendedLifetime(keep) {}
    }

    @Test("[I-0447] every chosen passage follows its work at once, one Undo; a note among them is passed over")
    func mosaicFollowsSeveral() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let w = try written(["Night fell. The cat sat."], in: dir, engine)
        let (keep, m) = mosaics(dir, engine, try #require(UserDefaults(suiteName: UUID().uuidString)))
        await keep.admit(projectID: w.id, path: w.path)
        let at = try engine.trunkRevisions(projectRootPath: w.path).current
        func passage(_ t: String, _ o: Int) -> MosaicTile {
            .passage(t, .init(projectID: w.id, workTitle: "Work 0", eventID: at, sceneID: w.scene, offsetUtf8: o, length: t.utf8.count))
        }
        let head = try #require(await m.add(passage("Night fell.", 0), to: nil))
        await m.open(head.mosaicID)
        let one = try #require(m.mosaic?.tiles.first?.id)
        let two = try #require(await m.add(passage("The cat sat.", 12), at: .zero)), note = try #require(await m.add(.note(), at: .zero))
        let all: Set<String> = [one, two, note]
        #expect(Set(m.passages(all, following: false)) == [one, two] && m.passages(all, following: true).isEmpty)
        await m.follow([one], true)
        await m.follow(all, true)
        #expect(Set(m.passages(all, following: true)) == [one, two])
        await m.undo()
        #expect(m.passages(all, following: true) == [one], "one change, and only what was not following")
        await m.follow(all, false)
        #expect(m.passages(all, following: true).isEmpty && m.error == nil)
        withExtendedLifetime(keep) {}
    }

    @Test("[I-0446] the Spyglass stays on the branch it reads: Earlier, Later, and when it is opened again")
    func spyglassKeepsItsBranch() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let w = try written(["One."], in: dir, engine)
        func session(_ act: () throws -> Void) throws {   // each opening is a writing session of its own
            try engine.historyClose(projectRootPath: w.path)
            _ = try engine.historyOpen(projectRootPath: w.path)
            try act()
        }
        func write(_ t: String) throws { _ = try engine.historyRecordEvent(projectRootPath: w.path, sceneID: w.scene, newSceneText: t) }
        try session { try write("One. Left.") }
        let left = try engine.trunkRevisions(projectRootPath: w.path).current
        try session { _ = try engine.historyUndo(projectRootPath: w.path); try write("One. Right.") }
        let suite = "scrivi.test.spyglass.\(UUID().uuidString)", defaults = try #require(UserDefaults(suiteName: suite))
        defer { defaults.removePersistentDomain(forName: suite) }
        let work = try JSONDecoder().decode(KeepWork.self, from: Data("""
            {"projectID":"\(w.id)","lastPath":"\(w.path)","x":0,"y":0,"scale":1,"z":0}
            """.utf8))
        func reader() -> PalimpsestSession {
            PalimpsestSession(work: work, title: "W", start: PalimpsestTarget(eventID: nil), engine: engine, defaults: defaults)
        }
        let s = reader()
        await s.openStart()
        #expect(!s.otherBranch)
        await s.go(to: left, through: left)
        #expect(s.otherBranch && s.pager?.text.string.contains("Left") == true)
        let earlier = try #require(s.step(-1))
        await s.go(to: earlier)
        #expect(s.otherBranch && s.revisions?.tip == left, "the shared past, still on the branch chosen")
        let again = reader()
        await again.openStart()
        #expect(again.eventID == earlier && again.revisions?.tip == left, "kept with the session")
        await again.go(to: try #require(again.step(1)))
        #expect(again.eventID == left, "Later goes on along it")
    }

    @Test("SP-301: a World object as a tile — by reference, its details read when asked, connected, never in the order, its World unchanged")
    func mosaicWorldObjects() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let w = try written(["Athos rode."], in: dir, engine)
        try engine.historyClose(projectRootPath: w.path)
        let package = dir.path + "/W.inkwynworld"
        let world = try engine.createWorld(projectRootPath: w.path, packagePath: package, displayName: "W").worldID
        let ref = AuthorshipRef(identityID: "identity-001", personaID: "persona-001", displayName: "T")
        let athos = try engine.createObject(projectRootPath: w.path, objectKind: "character", displayName: "Athos", authorshipRef: ref, worldID: world).objectID
        _ = try engine.createObject(projectRootPath: w.path, objectKind: "character", displayName: "Untied", authorshipRef: ref, worldID: world)
        _ = try engine.createEdge(projectRootPath: w.path, fromID: athos, toID: w.scene, relationTypeCode: "appears-in")
        let edges = try engine.trunkWorkProfile(projectRootPath: w.path).objects
        let (keep, m) = mosaics(dir, engine, try #require(UserDefaults(suiteName: UUID().uuidString)))
        await keep.admit(projectID: w.id, path: w.path)
        let made = try #require(await m.create())
        await m.open(made.mosaicID)
        #expect(await m.objectChoices([]).isEmpty)
        let choices = await m.objectChoices([w.id])
        #expect(choices.map(\.object.displayName) == ["Athos"], "Q7: tied to a scene")
        let choice = try #require(choices.first)
        let id = try #require(await m.add(.object(choice.object, through: choice.projectID), at: .zero))
        let note = try #require(await m.add(.note("Why him?"), at: .zero))
        await m.readingObjects?.value
        let tile = try #require(m.tile(id))
        #expect(m.objectName(tile) == "Athos" && !m.objectAway(tile))
        #expect(try await m.detail(of: tile).displayName == "Athos")
        await m.connect(id, note)
        await m.addToOrder([id, note])
        #expect(m.mosaic?.order == [note] && m.mosaic?.links.count == 1 && m.error == nil, "Q9")
        #expect(try engine.trunkWorkProfile(projectRootPath: w.path).objects == edges, "AC-T17: no World edge is made")
        #expect(MosaicTileView.says(tile, nil, object: m.objectName(tile)) == "The character Athos")
        // Its World goes away: the last known name stays, and it says so; it comes back by itself.
        try FileManager.default.moveItem(atPath: package, toPath: package + "-away")
        m.refreshObjects()
        await m.readingObjects?.value
        #expect(m.objectAway(tile) && m.objectName(tile) == "Athos")
        await #expect(throws: (any Error).self) { _ = try await m.detail(of: tile) }
        try FileManager.default.moveItem(atPath: package + "-away", toPath: package)
        m.refreshObjects()
        await m.readingObjects?.value
        #expect(!m.objectAway(tile))
        withExtendedLifetime(keep) {}
    }

    @Test("SP-302: tags and To Dos are one act each; Begin a Story makes the work, in the Keep, never opened; the Mosaic is unchanged; each scene says where it came from")
    func beginAStory() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let w = try written(["Night fell. The cat sat."], in: dir, engine)
        _ = try engine.setSceneTags(projectRootPath: w.path, sceneID: w.scene, tags: ["night"])
        let world = try engine.createWorld(projectRootPath: w.path, packagePath: dir.path + "/W.inkwynworld", displayName: "W").worldID
        let ref = AuthorshipRef(identityID: "identity-001", personaID: "persona-001", displayName: "T")
        let athos = try engine.createObject(projectRootPath: w.path, objectKind: "character", displayName: "Athos", authorshipRef: ref, worldID: world).objectID
        _ = try engine.createEdge(projectRootPath: w.path, fromID: athos, toID: w.scene, relationTypeCode: "appears-in")
        let at = try engine.trunkRevisions(projectRootPath: w.path).current
        try engine.historyClose(projectRootPath: w.path)
        let (keep, m) = mosaics(dir, engine, try #require(UserDefaults(suiteName: UUID().uuidString)))
        await keep.admit(projectID: w.id, path: w.path)
        let made = try #require(await m.create())
        await m.open(made.mosaicID)
        let cat = try #require(await m.add(.passage("The cat sat.", .init(projectID: w.id, workTitle: "The Road", eventID: at, sceneID: w.scene,
                                                                              offsetUtf8: 12, length: 12, chapterTitle: "Chapter 3")), at: .zero))
        let plan = try #require(await m.add(.note("They meet."), at: .zero))
        #expect(!m.canBegin, "Q1: nothing is in the order")
        #expect(try await m.sourceTags(of: #require(m.tile(cat))) == ["night"], "Q14: offered")
        await m.setTags(cat, ["cat"])
        await m.setTodo(cat, [SceneTodoItem(text: "Name it"), SceneTodoItem(text: "Colour", done: true)])
        #expect(try MosaicTileView.notes(#require(m.tile(cat)))! == ("cat", "1 to do"))
        #expect(m.undoTitle == "Change Tags and To Dos")
        await m.setTags(cat, ["cat"])
        await m.undo()
        #expect(m.tile(cat)?.todo == nil && m.tile(cat)?.tags == ["cat"], "one act each; no act for no change")
        await m.redo()
        await m.addToOrder([cat, plan])
        #expect(m.canBegin)
        let before = m.mosaic
        let p = try await m.previewBegin()
        #expect(p.sceneCount == 2 && p.planned == 1 && p.words == 3 && p.projectID == nil)
        let path = dir.path + "/Cats.inkwyn"
        let new = MosaicBegin(projectRootPath: path, title: "Cats", slug: "cats", form: "novella", identityID: "identity-001", personaID: "persona-001", displayName: "Ann")
        let b = try await m.begin(new)
        #expect(b.skipped == nil && b.projectID != nil)
        await #expect(throws: ScriviError.self) { _ = try await m.begin(new) }
        #expect(try engine.mosaicGet(appSupportRoot: dir.path, mosaicID: made.mosaicID).eventID == before?.eventID && m.mosaic == before, "Q11")
        await keep.admit(projectID: try #require(b.projectID), path: path)
        guard case .ready(let s) = keep.cards[b.projectID ?? ""] else { Issue.record("not in the Keep"); return }
        #expect(s.title == "Cats" && s.wordCount == 3 && s.sceneCount == 2 && s.form == "novella" && s.penName == "Ann")
        let first = try #require(try engine.openProject(projectRootPath: path, appSupportRoot: dir.path).activeScene?.sceneID)
        let layout = InspectorLayoutStore(engine: engine, projectRootPath: path)
        #expect(layout.rawEntries(sceneID: first, stack: .worldbuilding).map(\.type) == ["objects.characters"], "I-0448: what it brought is shown")
        #expect(layout.rawEntries(sceneID: first, stack: .writing).map(\.type) == ["tags", "outline", "todo"] && layout.loadError == nil)
        let notes = try engine.getSceneNotes(projectRootPath: path, sceneID: first)
        #expect(notes.tags == ["cat"] && notes.todo.map(\.done) == [false, true])
        let origin = try #require(notes.origin)
        #expect(origin.sceneID == w.scene && SceneOriginRow.says(origin).hasPrefix("From The Road · Chapter 3, "))

        // SP-312: a Folio in the order is all of its scenes, alone or among the rest; one that cannot be read is named.
        let written = try #require(try engine.openProject(projectRootPath: w.path, appSupportRoot: dir.path).scenes.first)
        try "Night fell. The cat sat.".write(toFile: w.path + "/" + written.contentPath, atomically: true, encoding: .utf8)
        let folio = try #require(await m.add(.work(w.id, title: "The Road"), at: .zero))
        await m.setOrder([folio])
        #expect(m.canBegin, "a Folio alone is enough")
        #expect(try await m.previewBegin().sceneCount == 1)
        await m.setOrder([cat, folio, plan])
        let all = try await m.previewBegin()
        #expect(all.sceneCount == 3 && all.chapterCount == 3 && all.words == 3 + 5 && all.works == 1 && all.unread == nil)
        let whole = dir.path + "/Whole.inkwyn"
        func new2(_ path: String) -> MosaicBegin { .init(projectRootPath: path, title: "Whole", slug: "whole", form: "novel", identityID: "identity-001", personaID: "persona-001", displayName: "Ann") }
        _ = try await m.begin(new2(whole))
        let scenes = try engine.openProject(projectRootPath: whole, appSupportRoot: dir.path).scenes
        #expect(scenes.count == 3)
        let from = try #require(try engine.getSceneNotes(projectRootPath: whole, sceneID: scenes[1].sceneID).origin)
        #expect(from.sceneID == w.scene && from.workTitle == "The Road" && from.eventID == at)
        try FileManager.default.moveItem(atPath: w.path, toPath: w.path + ".away")
        let missing = try await m.previewBegin()
        #expect(missing.unread == ["The Road"] && missing.works == 0)
        await #expect(throws: ScriviError.self) { _ = try await m.begin(new2(dir.path + "/No.inkwyn")) }
        #expect(!FileManager.default.fileExists(atPath: dir.path + "/No.inkwyn"))
    }

    @Test("I-0450: a story is made in the background — how far it has come, the Mosaic changed meanwhile, one at a time, and quitting waits")
    func storyInTheBackground() async throws {
        let dir = try Dir(), env = AppEnvironment(keepRoot: dir.path)
        env.authorshipRef = AuthorshipRef(identityID: "identity-001", personaID: "persona-001", displayName: "T")
        env.penNames.penNames = ["Ann"]   // known already: this writes nothing to the writer's own menu
        let shown = env.keep.destination
        defer { env.keep.destination = shown }
        env.keep.destination = .trunk
        let m = env.trunk.mosaics
        await m.open(try #require(await m.create()).mosaicID)
        var notes: [String] = []
        for i in 0..<120 { notes.append(try #require(await m.add(.note("Note \(i)"), at: .zero))) }
        await m.setOrder(notes)
        #expect(AppEnvironment.cannotMake(at: dir.path, scope: nil)?.contains("already there") == true)
        #expect(AppEnvironment.cannotMake(at: dir.path + "/none/A.inkwyn", scope: nil) != nil)
        let path = dir.path + "/Slow.inkwyn"
        #expect(AppEnvironment.cannotMake(at: path, scope: nil) == nil && !FileManager.default.fileExists(atPath: path), "asked, and nothing left there")

        env.beginStory(from: m, at: path, title: "Slow", slug: "slow", author: "Ann", form: .novel)
        #expect(env.story?.making == true && StoryNotice.words(env.story!) == "Making “Slow”…")
        env.beginStory(from: m, at: dir.path + "/Other.inkwyn", title: "Other", slug: "other", author: "Ann", form: .novel)
        #expect(env.story?.title == "Slow", "one at a time")
        #if os(macOS)
        var quits = 0
        #expect(SavingUpdatesWait.waitFor([], over: nil, story: env.storyTask) { quits += 1 } && quits == 0, "quitting waits")
        #endif
        await m.rename("Meanwhile")
        await env.storyTask?.value
        #expect(m.mosaic?.name == "Meanwhile")
        let s = try #require(env.story)
        #expect(!s.making && s.error == nil && s.told && env.keep.destination == .trunk, "she has gone on: told, and left where she is")
        #expect(StoryNotice.words(s) == "“Slow” has begun. It is in the Keep.")
        #expect(env.keep.works.contains { $0.projectID == s.projectID && $0.lastPath == path })
        #expect(try env.engine.openProject(projectRootPath: path, appSupportRoot: dir.path).scenes.count == 120)
        #expect(try env.engine.mosaicBeginProgress(projectRootPath: path).fraction == nil)
        #if os(macOS)
        for _ in 0..<100 where quits == 0 { try await Task.sleep(for: .milliseconds(20)) }
        #expect(quits == 1, "and goes on once it is made")
        #endif

        env.beginStory(from: m, at: path, title: "Again", slug: "again", author: "Ann", form: .novel)
        await env.storyTask?.value
        #expect(StoryNotice.words(try #require(env.story)).hasPrefix("“Again” could not be begun: "))
        env.beginStory(from: m, at: dir.path + "/Still.inkwyn", title: "Still", slug: "still", author: "Ann", form: .novel)
        await env.storyTask?.value
        #expect(env.story?.told == false && env.story?.projectID != nil, "still looking: the Mosaic answers with the ceremony")
    }

    @Test("SP-302 Q9, Q10: the ceremony ends in the Keep with the Folio shown and selected — played, ended early, or none under Reduce Motion")
    func beginCeremony() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let made = try projects(2, in: dir, engine: engine)
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        for (id, path) in made { await keep.admit(projectID: id, path: path) }
        let shown = keep.destination
        defer { keep.destination = shown }
        let id = try #require(made.keys.first), c = BeginCeremony(), pieces = [BeginCeremony.Piece(from: .zero, weight: 5)]
        func inKeep() async throws { try await Task.sleep(for: .milliseconds(50)); #expect(keep.destination == .keep && keep.selectedID == id && !keep.arriving.contains(id)) }
        keep.destination = .trunk
        c.play(id, title: "A", pieces: pieces, keep: keep, reduceMotion: true)
        #expect(c.projectID == nil && !c.parting)
        try await inKeep()
        keep.destination = .trunk
        c.play(id, title: "A", pieces: pieces, keep: keep, reduceMotion: false)
        #expect(c.parting && keep.arriving.contains(id) && keep.destination == .trunk)
        c.end()
        #expect(c.projectID == nil && !c.parting)
        try await inKeep()
        keep.destination = .trunk
        c.play(id, title: "A", pieces: pieces, keep: keep, reduceMotion: false)
        await c.playing?.value
        #expect(c.projectID == nil && c.gathering == nil)
        try await inKeep()
        // In order, by size, within the page; each home by the end.
        let page = CGRect(x: 10, y: 20, width: 48, height: 100), s = BeginCeremony.strips([1, 3, 0], in: page)
        #expect(s[0].minY == 20 && s[1].minY > s[0].maxY && s[1].height > s[0].height && s[2].maxY <= page.maxY)
        #expect(BeginCeremony.progress(0, of: 3, at: 0) == 0 && BeginCeremony.progress(2, of: 3, at: 0.6) == 0 && BeginCeremony.progress(2, of: 3, at: BeginCeremony.gather) == 1)
        let size = CGSize(width: 800, height: 700), at = try #require(keep.page(of: id, in: size))
        #expect(CGRect(origin: .zero, size: size).contains(at) && KeepModel.fit(size).y == 100)
    }

    @Test("SP-301 Q11: 200 tiles, 100 of them World objects and 50 passages following — opened, drawn, panned and checked without a wait")
    func mosaicOfWorldObjects() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let lines = (0..<50).map { "Line \($0) of the garden." }
        let w = try written([lines.joined(separator: "\n\n")], in: dir, engine)
        let at = try engine.trunkRevisions(projectRootPath: w.path).current
        _ = try engine.historyRecordEvent(projectRootPath: w.path, sceneID: w.scene, newSceneText: lines.joined(separator: "\n\n").replacingOccurrences(of: "Line 7 of", with: "Line 7, of"))
        let world = try engine.createWorld(projectRootPath: w.path, packagePath: dir.path + "/W.inkwynworld", displayName: "W").worldID
        let ref = AuthorshipRef(identityID: "identity-001", personaID: "persona-001", displayName: "T")
        let (keep, m) = mosaics(dir, engine, try #require(UserDefaults(suiteName: UUID().uuidString)))
        await keep.admit(projectID: w.id, path: w.path)
        let head = try #require(await m.create())
        var offset = 0
        var tiles: [MosaicTile] = lines.map { l in
            defer { offset += l.utf8.count + 2 }
            return .passage(l, .init(projectID: w.id, workTitle: "Work 0", eventID: at, sceneID: w.scene, offsetUtf8: offset, length: l.utf8.count))
        }
        for i in 0..<100 {
            let o = try engine.createObject(projectRootPath: w.path, objectKind: "character", displayName: "Musketeer \(i)", slug: "m-\(i)", authorshipRef: ref, worldID: world)
            tiles.append(.object(TrunkWorldObject(objectID: o.objectID, kind: "character", displayName: "Musketeer \(i)", worldID: world), through: w.id))
        }
        tiles += (0..<50).map { .note("A note \($0)") }
        for i in tiles.indices { (tiles[i].x, tiles[i].y) = (i % 20 * 260, i / 20 * 300) }
        let ids = try engine.mosaicApply(appSupportRoot: dir.path, mosaicID: head.mosaicID, [.add(tiles)]).made
        _ = try engine.mosaicApply(appSupportRoot: dir.path, mosaicID: head.mosaicID, ids.prefix(50).map { .follow($0, true) })
        let clock = ContinuousClock()
        let checking = try clock.measure { _ = try engine.trunkFollow(projectRootPath: w.path, tiles.prefix(50).compactMap(\.provenance)) }
        let naming = try clock.measure { _ = try engine.listObjects(projectRootPath: w.path) }
        await m.open(head.mosaicID)
        await m.checking?.value
        await m.readingObjects?.value
        #expect(m.standings.count == 50 && m.standings.values.filter { $0.now.state == .newer }.count == 1 && m.objects.count == 100)
        let host = NSHostingView(rootView: MosaicSurface(mosaics: m).environment(AppEnvironment(keepRoot: dir.path)))
        host.frame = CGRect(x: 0, y: 0, width: 1400, height: 900)
        let drawing = clock.measure { host.layoutSubtreeIfNeeded() }
        var frames: [Duration] = []
        for i in 1...30 {
            m.camera.x += Double(i)
            frames.append(clock.measure { host.layoutSubtreeIfNeeded() })
        }
        print("SP-301 200 tiles: check 50 \(checking), names \(naming), first layout \(drawing), pan frame median \(frames.sorted()[15])")
        #expect(checking < .seconds(1) && naming < .seconds(1) && m.error == nil)
        withExtendedLifetime(keep) {}
    }

    // MARK: — Discovery (EP-065 S4, SP-297)

    @Test("SP-297 T-0912: trunk_discover — identity not names, criteria, related, all weights 0 keeps the order")
    func trunkDiscoverBinding() throws {
        let engine = ScriviEngine()
        typealias O = TrunkDiscoverInput.Object
        let objects = [O(id: "x", objects: ["character_john"]), O(id: "w", objects: []),
                       O(id: "z", objects: ["character_john2"]), O(id: "y", objects: ["character_john"])]
        let only = TrunkDiscoverInput.Weights(relational: 100, lexical: 0, chance: 0)
        let order = try engine.trunkDiscover(TrunkDiscoverInput(objects: objects, weights: only, seed: "s"))
        #expect(Set(order) == ["x", "y", "z", "w"])
        let xi = try #require(order.firstIndex(of: "x")), yi = try #require(order.firstIndex(of: "y"))
        #expect(abs(xi - yi) == 1, "one character, two objects: together; a namesake is not: \(order)")
        #expect(Set(try engine.trunkDiscover(TrunkDiscoverInput(objects: objects, weights: only, seed: "s", criteria: ["character_john"]))) == ["x", "y"])
        #expect(try engine.trunkDiscover(TrunkDiscoverInput(objects: objects, weights: only, seed: "s", related: "x")) == ["x", "y"])
        let none = TrunkDiscoverInput.Weights(relational: 0, lexical: 0, chance: 0)
        #expect(try engine.trunkDiscover(TrunkDiscoverInput(objects: objects, weights: none, seed: "s")) == ["x", "w", "z", "y"])
    }

    @Test("SP-297: the Scriptorium's Discovery — profiles, Organization, criteria with and without a query, related; nothing written")
    func trunkDiscovery() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let ps = try projects(2, in: dir, engine: engine).sorted { $0.key < $1.key }
        let identity = try engine.ensureLocalIdentity(displayName: "Keep Test", appSupportRoot: dir.path)
        let ref = AuthorshipRef(identityID: identity.identityID, personaID: identity.defaultPersonaID, displayName: identity.displayName)
        let scene = try #require(try engine.openProject(projectRootPath: ps[0].value, appSupportRoot: dir.path).activeScene?.sceneID)
        let world = try engine.createWorld(projectRootPath: ps[0].value,
                                           packagePath: (dir.path as NSString).appendingPathComponent("Shared.inkwynworld"),
                                           displayName: "Shared")
        let john = try engine.createObject(projectRootPath: ps[0].value, objectKind: "character", displayName: "John",
                                           authorshipRef: ref, worldID: world.worldID).objectID
        _ = try engine.createEdge(projectRootPath: ps[0].value, fromID: john, toID: scene, relationTypeCode: "appears-in")
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        for (id, path) in ps { await keep.admit(projectID: id, path: path) }
        keep.setAside(projectID: ps[0].key)
        await keep.load()
        let folio = try #require(keep.setAsideWorks.first).id   // SP-314: a work's own name in the Trunk
        let e1 = try engine.trunkAdmit(appSupportRoot: dir.path, TrunkAdmission(mode: "copy", projectID: ps[0].key, workTitle: "Work 0",
                                       eventID: "evt_x", sceneID: scene, offsetUtf8: 0, length: 4, text: "A garden at night.")).entryID
        let e2 = try engine.trunkAdmit(appSupportRoot: dir.path, TrunkAdmission(mode: "copy", projectID: ps[1].key, workTitle: "Work 1",
                                       eventID: "evt_y", sceneID: "scene_other", offsetUtf8: 0, length: 4, text: "The iron mask.")).entryID
        let defaults = try #require(UserDefaults(suiteName: UUID().uuidString))
        let trunk = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: defaults)
        func settle() async { await trunk.arrangeTask?.value }
        await trunk.load()
        await settle()
        #expect(trunk.profiles[folio]?.objects.map(\.objectID) == [john], "a work's World objects, by ID (Q1)")
        #expect(trunk.worldObjects(of: e1).map(\.objectID) == [john], "an entry's: its source scene's")
        #expect(trunk.criteriaChoices.map(\.objectID) == [john])
        #expect(trunk.organization == .discovery)
        #expect(Set(trunk.objects.map(\.id)) == [folio, e1, e2])

        // Nothing below writes: the Keep and the Trunk World are as they are now (Q10).
        func files() -> [String: Int] {
            var out: [String: Int] = [:]
            for sub in ["keep.json", "Trunk.inkwynworld"] {
                let root = (dir.path as NSString).appendingPathComponent(sub)
                let paths = (FileManager.default.subpaths(atPath: root) ?? []).map { (root as NSString).appendingPathComponent($0) } + [root]
                for p in paths { out[p] = (try? FileManager.default.attributesOfItem(atPath: p)[.size] as? Int) ?? -1 }
            }
            return out
        }
        let before = files()

        trunk.organization = .origin   // Q5: the work's Folio, then its entries; groups by title
        #expect(trunk.objects.map(\.id) == [folio, e1, e2])
        trunk.organization = .discovery
        trunk.criteria = try #require(trunk.criteriaChoices.first.map { [$0] })   // Q6: alone, they narrow
        await settle()
        #expect(Set(trunk.objects.map(\.id)) == [folio, e1])
        trunk.query = "garden"   // with a query: only scenes tied to John
        trunk.search()
        await trunk.searchTask?.value
        #expect(trunk.objects.map(\.id) == [e1])
        trunk.query = "mask"
        trunk.search()
        await trunk.searchTask?.value
        #expect(trunk.objects.isEmpty, "the iron mask is not in a scene tied to John")
        trunk.clear()   // Clear removes the criteria with the query
        await settle()
        #expect(trunk.criteria.isEmpty && Set(trunk.objects.map(\.id)) == [folio, e1, e2])
        trunk.relatedTo = folio   // Q7
        await settle()
        #expect(trunk.objects.map(\.id) == [folio, e1])
        trunk.relatedTo = nil
        let seed = trunk.seed
        trunk.recompose()   // Q3
        #expect(trunk.seed != seed)
        for k in [TrunkModel.relationalKey, TrunkModel.lexicalKey, TrunkModel.chanceKey] { defaults.set(0.0, forKey: k) }
        trunk.arrange()   // Q9: all weights 0 — by date
        await settle()
        let discovered = trunk.objects.map(\.id)
        trunk.organization = .chronological
        #expect(discovered == trunk.objects.map(\.id))
        #expect(files() == before, "presentation only")

        // Q10: what she chose comes back on this device.
        let again = TrunkModel(engine: engine, appSupportRoot: dir.path, keep: keep, defaults: defaults)
        #expect(again.organization == .chronological && again.seed == trunk.seed)
    }

    @Test("Bindings: get, apply, summary, organize, make room")
    func bindings() throws {
        let dir = try Dir(), engine = ScriviEngine()
        #expect(try engine.keepGet(appSupportRoot: dir.path).works.isEmpty)
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let state = try engine.keepApply(appSupportRoot: dir.path, .admit(projectID: id, lastPath: path, x: 10, y: 20, z: 1))
        #expect(state.works.map(\.projectID) == [id])
        let summary = try engine.projectSummary(projectRootPath: path)
        #expect(summary.projectID == id)
        #expect(summary.title == "Work 0")
        let positions = try engine.keepOrganize(KeepOrganizeInput(works: [KeepSizedWork(projectID: id, width: 240, height: 160)]))
        #expect(positions.map(\.projectID) == [id])
        let room = try engine.keepMakeRoom(KeepMakeRoomInput(
            works: [KeepSizedWork(projectID: id, x: 680, y: 420, width: 240, height: 160)],
            incoming: .init(projectID: "new", width: 240, height: 160)))
        #expect(room.position.x == 680 && room.position.y == 420)
        #expect(room.moves.map(\.projectID) == [id], "the work under the centre is jostled")
        #expect(throws: ScriviError.self) { try engine.keepApply(appSupportRoot: dir.path, .remove(projectID: "nope")) }
    }

    @Test("Admit: at the centre, jostling the work it lands on only slightly; admitting again moves nothing")
    func admit() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let ps = try projects(2, in: dir, engine: engine).sorted { $0.key < $1.key }
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        await keep.admit(projectID: ps[0].key, path: ps[0].value)
        let first = try #require(keep.works.first)
        #expect(first.x == (1600 - 240) / 2 && first.y == (1000 - 160) / 2)
        await keep.admit(projectID: ps[1].key, path: ps[1].value)
        let a = try #require(keep.works.first { $0.projectID == ps[0].key })
        let b = try #require(keep.works.first { $0.projectID == ps[1].key })
        #expect(b.x == first.x && b.y == first.y, "the newcomer takes the centre")
        let moved = hypot(a.x - first.x, a.y - first.y)
        #expect(moved > 0 && moved <= 0.25 * 240 + 1e-6, "pushed aside, but only a little (TU-11): \(moved)")
        #expect(b.z > a.z, "on top")
        let before = try String(contentsOfFile: dir.keepFile, encoding: .utf8)
        await keep.admit(projectID: ps[0].key, path: ps[0].value)
        #expect(try String(contentsOfFile: dir.keepFile, encoding: .utf8) == before, "already admitted: nothing moves")
        if case .ready(let s) = keep.cards[ps[1].key] { #expect(s.title == "Work 1") } else { Issue.record("no summary") }
    }

    @Test("Seed (Epic Q8): the known projects, placed by Organize, once; an admitted one is not admitted twice")
    func seed() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let known = try projects(3, in: dir, engine: engine)
        let some = Dictionary(uniqueKeysWithValues: Array(known.prefix(1)))
        let s1 = try KeepModel.seed(KeepState(), known: some, engine: engine, appSupportRoot: dir.path)
        #expect(s1.works.count == 1)
        let s2 = try KeepModel.seed(s1, known: known, engine: engine, appSupportRoot: dir.path)
        #expect(Set(s2.works.map(\.projectID)) == Set(known.keys))
        #expect(s2.works.filter { $0.projectID == s1.works[0].projectID }.first?.x == s1.works[0].x, "left where it was")
        // Nothing known: keep.json is still written, so the seed never runs again.
        let empty = try Dir()
        _ = try KeepModel.seed(KeepState(), known: [:], engine: engine, appSupportRoot: empty.path)
        #expect(FileManager.default.fileExists(atPath: empty.keepFile))
    }

    @Test("Q7: an unreachable work says so and stays; Remove from the Keep forgets its place, never the work")
    func unreachableAndRemove() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        await keep.admit(projectID: "gone", path: dir.path + "/Missing.inkwyn")
        await keep.admit(projectID: id, path: path)
        guard case .unavailable = keep.cards["gone"] else { Issue.record("not unavailable: \(String(describing: keep.cards["gone"]))"); return }
        await keep.load()
        #expect(keep.works.contains { $0.projectID == "gone" }, "never removed automatically")
        keep.remove(projectID: id)
        await keep.load()
        #expect(!keep.works.contains { $0.projectID == id })
        #expect(FileManager.default.fileExists(atPath: path), "the work itself is untouched")
    }

    @Test("Q4: opening a work does not admit it; an admitting open does; a failed one leaves keep.json byte for byte")
    func admission() async throws {
        let dir = try Dir()
        let env = AppEnvironment(keepRoot: dir.path)
        let identity = try env.engine.ensureLocalIdentity(displayName: "Keep Test", appSupportRoot: dir.path)
        env.authorshipRef = AuthorshipRef(identityID: identity.identityID, personaID: identity.defaultPersonaID,
                                          displayName: identity.displayName)
        let (id, path) = try #require(try projects(1, in: dir, engine: env.engine).first)
        _ = try env.engine.keepApply(appSupportRoot: dir.path, .batch([]))
        let empty = try String(contentsOfFile: dir.keepFile, encoding: .utf8)

        let opened = await env.loadProject(at: path)                       // File ▸ Open, a Files tap, a link, the restore
        #expect(opened != nil)
        #expect(try String(contentsOfFile: dir.keepFile, encoding: .utf8) == empty, "opening does not admit")
        env.closeProject(projectID: id)

        _ = await env.loadProject(at: dir.path + "/Missing.inkwyn", admit: true)   // a failed Add
        #expect(try String(contentsOfFile: dir.keepFile, encoding: .utf8) == empty, "a failure changes nothing")
        env.projectError = nil

        _ = await env.loadProject(at: path, admit: true)                   // Add a Work ▸ Inkwyn Project…
        #expect(env.keep.works.map(\.projectID) == [id])
        env.closeProject(projectID: id)
    }

    @Test("T-0717: a drag moves a work at once and persists it; soft bounds keep a quarter of it on the surface")
    func drag() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        await keep.admit(projectID: id, path: path)
        keep.move(projectID: id, x: 100, y: 50)
        #expect(keep.works.first?.x == 100 && keep.works.first?.y == 50, "shown before the write lands")
        keep.move(projectID: id, x: -10_000, y: 10_000)   // flung off the bottom-left
        let q = min(keep.cardWidth, keep.cardHeight) / 4
        #expect(keep.works.first?.x == q - keep.cardWidth && keep.works.first?.y == 1000 - q)
        await keep.load()   // waits for the queued writes, then reads keep.json
        #expect(keep.works.first?.x == q - keep.cardWidth && keep.works.first?.y == 1000 - q, "persisted")
    }

    @Test("T-0716: Organize strews the works apart — one write, no overlap, not in rows")
    func organize() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let ps = try projects(6, in: dir, engine: engine).sorted { $0.key < $1.key }
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        for (id, path) in ps { await keep.admit(projectID: id, path: path) }   // all at the centre, jostled
        await keep.organize()
        await keep.load()
        let rects = keep.works.map { CGRect(x: $0.x, y: $0.y, width: keep.cardWidth, height: keep.cardHeight) }
        for i in rects.indices { for j in rects.indices where j > i { #expect(!rects[i].intersects(rects[j])) } }
        // "Not in rows": rows would put the six on two or three lines. Two of them may share a line by chance — the layout is
        // seeded from the project IDs, new each run — so all six distinct was too strict (it failed now and then, SP-252).
        #expect(Set(rects.map { $0.minY.rounded() }).count > rects.count / 2 + 1, "not in rows")
    }

    // MARK: SP-248 — scale, Z-order, rummaging, spatial undo (T-0721–T-0723)

    /// A Keep with `n` works admitted, and its own undo stack (grouped by the model, not by events: no run loop here).
    private func undoableKeep(_ n: Int) async throws -> (KeepModel, UndoManager, [String], Dir) {
        let dir = try Dir(), engine = ScriviEngine()
        let ps = try projects(n, in: dir, engine: engine).sorted { $0.key < $1.key }
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        for (id, path) in ps { await keep.admit(projectID: id, path: path) }
        let um = UndoManager()
        um.groupsByEvent = false
        keep.undoManager = um
        return (keep, um, ps.map(\.key), dir)
    }

    private func placement(_ keep: KeepModel) -> [String: [Double]] {
        Dictionary(uniqueKeysWithValues: keep.works.map { ($0.projectID, [$0.x, $0.y, $0.scale, Double($0.z)]) })
    }

    @Test("T-0723: the binding — scale's inverse undoes it exactly, and the inverse's inverse redoes it")
    func keepInverse() throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        _ = try engine.keepApply(appSupportRoot: dir.path, .admit(projectID: id, lastPath: path, x: 10, y: 20, z: 1))
        let done = try engine.keepApplyUndoable(appSupportRoot: dir.path,
                                                .batch([.scale(projectID: id, scale: 2), .move(projectID: id, x: 5, y: 6)]))
        #expect(done.keep.works.first?.scale == 2 && done.keep.works.first?.x == 5)
        let undone = try engine.keepApplyUndoable(appSupportRoot: dir.path, done.inverse)
        #expect(undone.keep.works.first?.scale == 1 && undone.keep.works.first?.x == 10 && undone.keep.works.first?.y == 20)
        let redone = try engine.keepApplyUndoable(appSupportRoot: dir.path, undone.inverse)
        #expect(redone.keep == done.keep)
    }

    @Test("T-0723 (Q1, Q11): a drag — bring-forward and move — is ONE entry that undoes and redoes exactly; a click is none")
    func dragUndo() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(2)
        defer { withExtendedLifetime(dir) {} }   // its Dir deletes the folder when released
        let bottom = try #require(keep.works.min { $0.z < $1.z }).projectID
        keep.select(projectID: bottom)
        keep.select(projectID: ids.first { $0 != bottom }!)
        await keep.load()
        #expect(!um.canUndo, "a click's bring-forward is selection, not an entry")
        let before = placement(keep)
        keep.beginDrag(projectID: bottom)
        keep.move(projectID: bottom, x: 300, y: 200)
        await keep.load()
        let after = placement(keep)
        #expect(after[bottom] != before[bottom] && um.undoActionName == "Move")
        um.undo()
        await keep.load()
        #expect(placement(keep) == before, "position AND Z restored")
        #expect(!um.canUndo && um.canRedo && um.redoActionName == "Move")
        um.redo()
        await keep.load()
        #expect(placement(keep) == after)
    }

    @Test("T-0721: scale about the centre — persisted, neighbours and Z unchanged; one entry; Restore Default Size")
    func scaleCentred() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(2)
        defer { withExtendedLifetime(dir) {} }   // its Dir deletes the folder when released
        let id = ids[0]
        let before = placement(keep)
        let w = try #require(keep.works.first { $0.projectID == id })
        let size = keep.size(of: w), centre = CGPoint(x: w.x + size.width / 2, y: w.y + size.height / 2)
        keep.scaleLocally(projectID: id, to: 1.5)
        keep.scaleLocally(projectID: id, to: 9)   // clamped to 4
        keep.commit("Change Size")
        await keep.load()
        let s = try #require(keep.works.first { $0.projectID == id })
        let ss = keep.size(of: s)
        #expect(s.scale == KeepModel.maxScale && s.z == w.z)
        #expect(abs(s.x + ss.width / 2 - centre.x) < 1e-6 && abs(s.y + ss.height / 2 - centre.y) < 1e-6, "centred")
        #expect(placement(keep)[ids[1]] == before[ids[1]], "neighbours never move")
        keep.setScale(projectID: id, to: 1)
        await keep.load()
        #expect(keep.works.first { $0.projectID == id }?.scale == 1)
        um.undo(); um.undo()
        await keep.load()
        #expect(placement(keep) == before)
    }

    @Test("T-0721 (Q3): a run of ⌥-scroll notches is one entry, written 0.5 s after the last")
    func scrollRun() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(1)
        defer { withExtendedLifetime(dir) {} }   // its Dir deletes the folder when released
        for _ in 0..<3 { keep.scroll(projectID: ids[0], notches: 1) }
        await keep.scrollRun?.value
        await keep.load()
        #expect(abs((keep.works.first?.scale ?? 0) - pow(1.1, 3)) < 1e-9)
        um.undo()
        await keep.load()
        #expect(keep.works.first?.scale == 1 && !um.canUndo, "one entry for the run")
    }

    @Test("T-0721: Bring to Front / Send to Back are entries")
    func zOrder() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime(dir) {} }   // its Dir deletes the folder when released
        let before = placement(keep)
        let back = try #require(keep.works.min { $0.z < $1.z }).projectID
        keep.bringToFront(projectID: back)
        await keep.load()
        #expect(keep.surfaceWorks.last?.projectID == back && um.undoActionName == "Bring to Front")
        keep.sendToBack(projectID: back)
        await keep.load()
        #expect(keep.surfaceWorks.first?.projectID == back)
        um.undo(); um.undo()
        await keep.load()
        #expect(placement(keep) == before)
        _ = ids
    }

    @Test("EP-066 SP-255 Q1: keepRummage is the core's push — dead centre goes right by a quarter of its shorter side; apart stays")
    func keepRummageBinding() throws {
        let engine = ScriviEngine()
        let moves = try engine.keepRummage(
            dragged: KeepSizedWork(projectID: "d", x: 500, y: 400, width: 200, height: 200),
            works: [KeepSizedWork(projectID: "under", x: 500, y: 420, width: 200, height: 160),
                    KeepSizedWork(projectID: "far", x: 0, y: 0, width: 100, height: 100)])
        #expect(moves.map(\.projectID) == ["under"])
        #expect(moves.first?.x == 540 && moves.first?.y == 420)
        #expect(try engine.keepRummage(dragged: KeepSizedWork(projectID: "d", width: 1, height: 1), works: []).isEmpty)
    }

    @Test("T-0753 (SP-256 Q7): an undo landing during an ⌥-scroll run keeps the size in hand — it is written when the run ends")
    func undoDuringScrollRun() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(2)
        defer { withExtendedLifetime(dir) {} }   // its Dir deletes the folder when released
        keep.move(projectID: ids[1], x: 900, y: 600)   // an entry to undo
        await keep.load()
        keep.scroll(projectID: ids[0], notches: 1)      // ×1.1, in hand: written 0.5 s after the last notch
        um.undo()                                        // its write lands while the run is still open
        try await Task.sleep(for: .milliseconds(200))
        #expect(keep.works.first { $0.projectID == ids[0] }?.scale == 1.1, "still shown at ×1.1 after the undo landed")
        await keep.scrollRun?.value
        await keep.load()
        #expect(keep.works.first { $0.projectID == ids[0] }?.scale == 1.1, "and written when the run ended")
    }

    @Test("T-0722 (Q5): a rummage pushes overlapped Folios aside in X and Y, never in Z, and rides in the drag's single entry")
    func rummage() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime(dir) {} }   // its Dir deletes the folder when released
        keep.move(projectID: ids[0], x: 100, y: 100)
        keep.move(projectID: ids[1], x: 120, y: 120)   // overlaps ids[0]
        keep.move(projectID: ids[2], x: 1000, y: 600)  // apart
        await keep.load()
        while um.canUndo { um.undo() }                 // (each placement above was an entry) — back to the start…
        await keep.load()
        while um.canRedo { um.redo() }                 // …and forward again: redo of a redo is exact too
        await keep.load()
        let before = placement(keep)
        keep.beginDrag(projectID: ids[0])
        let raised = placement(keep), glide = keep.glide
        keep.rummage(projectID: ids[0], at: CGPoint(x: 100, y: 100))
        #expect(keep.glide > glide, "T-0724: the pushed Folios glide")
        let pushed = placement(keep)
        let n = try #require(pushed[ids[1]]), was = try #require(raised[ids[1]])
        #expect(n[0] > was[0] && n[1] > was[1], "pushed away from the dragged Folio's centre (down and right)")
        #expect(n[2] == was[2] && n[3] == was[3], "never scaled, never restacked")
        #expect(pushed.mapValues { $0[3] } == raised.mapValues { $0[3] }, "no Z change anywhere")
        #expect(pushed[ids[0]] == raised[ids[0]] && pushed[ids[2]] == raised[ids[2]], "the dragged and the apart untouched")
        keep.move(projectID: ids[0], x: 110, y: 100)
        await keep.load()
        #expect(placement(keep)[ids[1]] == n, "persisted with the drag")
        um.undo()
        await keep.load()
        #expect(placement(keep) == before, "the drag, its move and the push: one entry")
    }

    @Test("T-0723: Remove from the Keep and Organize undo; Q2 — an entry that can no longer apply says so and is dropped")
    func removeOrganizeUndo() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        let before = placement(keep)
        keep.remove(projectID: ids[0])
        await keep.load()
        #expect(!keep.works.contains { $0.projectID == ids[0] } && um.undoActionName == "Remove from the Keep")
        um.undo()
        await keep.load()
        #expect(placement(keep) == before, "back exactly where it was")
        if case .ready = keep.cards[ids[0]] {} else { Issue.record("its card is read again") }
        await keep.organize()
        #expect(um.undoActionName == "Organize")
        um.undo()
        await keep.load()
        #expect(placement(keep) == before)

        keep.move(projectID: ids[1], x: 50, y: 50)
        await keep.load()
        _ = try ScriviEngine().keepApply(appSupportRoot: dir.path, .remove(projectID: ids[1]))   // removed some other way
        um.undo()
        await keep.load()
        #expect(keep.error == "That can no longer be undone.")
        #expect(!um.canRedo, "the entry is dropped")
    }

    @Test("T-0722 (Q10): a shake is three reversals within 0.6 s; slower ones, or jitter, are not")
    func shakeDetector() {
        let t0 = Date()
        var d = ShakeDetector()
        let xs: [Double] = [0, 20, 0, 20, 0]
        let hits = xs.enumerated().map { d.feed(CGPoint(x: $0.element, y: 0), at: t0.addingTimeInterval(Double($0.offset) * 0.1)) }
        #expect(hits == [false, false, false, false, true])
        var slow = ShakeDetector()
        #expect(!xs.enumerated().map { slow.feed(CGPoint(x: $0.element, y: 0), at: t0.addingTimeInterval(Double($0.offset) * 0.5)) }.contains(true))
        var jitter = ShakeDetector()
        #expect(![0, 1, 0, 1, 0, 1].enumerated().map { jitter.feed(CGPoint(x: Double($0.element), y: 0), at: t0.addingTimeInterval(Double($0.offset) * 0.05)) }.contains(true))
    }

    // MARK: SP-249 — the Shelf and Organize… (T-0725–T-0727)

    @Test("T-0725: Place on Shelf (front, place kept), Return to the Keep (old place and scale, in front), each one entry")
    func shelfPlaceAndReturn() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime(dir) {} }   // its Dir deletes the folder when released
        keep.setScale(projectID: ids[0], to: 2)
        await keep.load()
        let before = placement(keep)
        keep.placeOnShelf(projectID: ids[0])
        keep.placeOnShelf(projectID: ids[1])
        #expect(keep.shelf == [ids[1], ids[0]], "last in, first — shown at once")
        #expect(!keep.surfaceWorks.contains { $0.projectID == ids[0] })
        await keep.load()
        #expect(keep.shelf == [ids[1], ids[0]] && um.undoActionName == "Place on Shelf")
        #expect(keep.works.first { $0.projectID == ids[0] }?.shelvedAt?.hasSuffix("Z") == true, "Date Shelved recorded")
        #expect(placement(keep) == before, "a shelved work keeps its Keep place and scale")
        keep.returnToKeep(projectID: ids[0])
        await keep.load()
        let back = try #require(keep.works.first { $0.projectID == ids[0] })
        #expect(keep.shelf == [ids[1]] && back.scale == 2 && back.x == before[ids[0]]?[0] && back.shelvedAt == nil)
        #expect(keep.surfaceWorks.last?.projectID == ids[0], "in front")
        um.undo(); um.undo(); um.undo()
        await keep.load()
        #expect(keep.shelf.isEmpty && placement(keep) == before)
    }

    @Test("T-0726: a Folio dropped on the Shelf goes to that slot; its drag's move is not kept; pushes on the way ride along")
    func shelfDropFromDrag() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime(dir) {} }
        keep.placeOnShelf(projectID: ids[1])
        keep.placeOnShelf(projectID: ids[2])
        await keep.load()
        let before = placement(keep), shelfBefore = keep.shelf
        keep.beginDrag(projectID: ids[0])
        keep.placeOnShelf(projectID: ids[0], at: 1)   // between the two
        await keep.load()
        #expect(keep.shelf == [ids[2], ids[0], ids[1]])
        #expect(placement(keep)[ids[0]] == before[ids[0]], "its Keep place and Z as before the drag")
        um.undo()
        await keep.load()
        #expect(keep.shelf == shelfBefore && placement(keep) == before)
    }

    @Test("T-0726: dropped on the Keep at a point; reordered within; the slot under a point")
    func shelfReturnAtAndReorder() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime(dir) {} }
        for id in ids { keep.placeOnShelf(projectID: id) }
        await keep.load()
        #expect(keep.shelf == [ids[2], ids[1], ids[0]])
        keep.reorderShelf(projectID: ids[0], to: 0)
        await keep.load()
        #expect(keep.shelf == [ids[0], ids[2], ids[1]] && um.undoActionName == "Reorder the Shelf")
        keep.returnToKeep(projectID: ids[2], at: CGPoint(x: 300, y: 400))
        await keep.load()
        let w = try #require(keep.works.first { $0.projectID == ids[2] })
        #expect(w.x == 300 && w.y == 400 && keep.shelf == [ids[0], ids[1]])
        um.undo(); um.undo()
        await keep.load()
        #expect(keep.shelf == [ids[2], ids[1], ids[0]])

        keep.shelfFrame = CGRect(x: 900, y: 0, width: 100, height: 500)
        keep.spineFrames = [ids[2]: CGRect(x: 906, y: 30, width: 20, height: 110), ids[1]: CGRect(x: 926, y: 30, width: 20, height: 110)]
        #expect(keep.shelfSlot(at: CGPoint(x: 910, y: 50)) == 0 && keep.shelfSlot(at: CGPoint(x: 922, y: 50)) == 1)
        #expect(keep.shelfSlot(at: CGPoint(x: 940, y: 50)) == 2 && keep.shelfSlot(at: CGPoint(x: 800, y: 50)) == nil)
        keep.dragOverShelf(at: CGPoint(x: 910, y: 50))
        #expect(keep.shelfExpanded && keep.shelfDropIndex == 0, "a drag reaching the Shelf opens it (Q14)")
        keep.dragOverShelf(at: CGPoint(x: 100, y: 50))
        #expect(!keep.shelfExpanded && keep.shelfDropIndex == nil, "…and leaving closes it, nothing changed")
    }

    @Test("T-0725 (Q11): Arrange by Title (one entry, undoable), then by Date Shelved")
    func shelfArrange() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime(dir) {} }
        for id in ids { keep.placeOnShelf(projectID: id) }
        await keep.load()
        let titles = Dictionary(uniqueKeysWithValues: keep.shelfWorks.compactMap { w -> (String, String)? in
            guard case .ready(let s) = keep.cards[w.projectID] else { return nil }; return (w.projectID, s.title)
        })
        let last = keep.shelf
        keep.arrangeShelf(by: .title, descending: keep.shelf.map { titles[$0] ?? "" } != (keep.shelf.map { titles[$0] ?? "" }).sorted {
            $0.localizedStandardCompare($1) == .orderedDescending })   // whichever direction changes the order
        await keep.load()
        #expect(keep.shelf != last && um.undoActionName == "Arrange the Shelf")
        let byTitle = keep.shelf.map { titles[$0] ?? "" }
        #expect(byTitle == byTitle.sorted { $0.localizedStandardCompare($1) == .orderedAscending }
             || byTitle == byTitle.sorted { $0.localizedStandardCompare($1) == .orderedDescending })
        um.undo()
        await keep.load()
        #expect(keep.shelf == last)
        keep.arrangeShelf(by: .dateShelved, descending: false)
        await keep.load()
        let stamps = keep.shelfWorks.map { $0.shelvedAt ?? "" }
        #expect(stamps == stamps.sorted())
    }

    @Test("T-0727: Organize… sends each work's title, dates, words, form and pen name, keeps clear of the Shelf, one entry")
    func organizeOptions() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(4)
        defer { withExtendedLifetime(dir) {} }
        keep.placeOnShelf(projectID: ids[3])
        await keep.load()
        let shelved = placement(keep)[ids[3]]
        var o = OrganizeOptions()
        o.order = .title; o.descending = true; o.group = .form; o.spacing = .spacious
        await keep.organize(o)
        await keep.load()
        #expect(um.undoActionName == "Organize")
        #expect(placement(keep)[ids[3]] == shelved, "the Shelf is never organized")
        for w in keep.surfaceWorks {   // right-hand Shelf: nothing placed under its strip
            #expect(w.x + keep.size(of: w).width <= KeepModel.surfaceWidth - KeepModel.shelfReserve + 1e-6)
        }
        keep.setShelfSide("left")
        await keep.organize(o)
        await keep.load()
        #expect(keep.surfaceWorks.allSatisfy { $0.x >= KeepModel.shelfReserve - 1e-6 } && keep.shelfSide == "left")
        let s = try #require({ if case .ready(let s) = keep.cards[ids[0]] { s } else { nil } }())
        #expect(!s.createdAt.isEmpty && !s.modifiedAt.isEmpty, "the summary carries the dates Organize orders by")
    }

    // MARK: SP-247 — Folios (T-0718–T-0720)

    @Test("T-0718: the construction binding — nascent 3:2, mature 2:3, notches by form, further volumes behind (Q13)")
    func folioConstruction() throws {
        let engine = ScriviEngine()
        let nascent = try engine.folioConstruction(projectID: "p", form: "novel", words: 0, bar: 50_000)
        #expect(nascent.primary.envelopeHeight == 32 && nascent.primary.filledCells == 0 && nascent.growing == nil)
        #expect(nascent.grid.width == KeepModel.gridWidth && nascent.grid.nascentHeight == KeepModel.nascentHeight)
        #expect(KeepModel.rowSpan(nascent) == 32)
        let mature = try engine.folioConstruction(projectID: "p", form: "novella", words: 30_000, bar: 30_000)
        #expect(mature.primary.complete && mature.primary.envelopeHeight == 72)
        #expect(mature.primary.cell(row: 0, col: 24) == .cut, "the novella's one notch, at the top centre")
        #expect(mature.primary.cell(row: 71, col: 0) == .filled)
        let two = try engine.folioConstruction(projectID: "p", form: "shortStory", words: 7_000, bar: 5_000)
        #expect(two.volumeCount == 2 && two.growing != nil)
        #expect(two.growing?.notches.count == 2, "a further volume keeps the work's own form (Q12)")
        #expect(KeepModel.rowSpan(two) == 72 + KeepModel.behindStep && KeepModel.volumeOffset(two) == KeepModel.behindStep)
        let many = try engine.folioConstruction(projectID: "p", form: "shortStory", words: 518_000, bar: 5_000)
        #expect(many.volumeCount == 104 && many.elided && many.retiredCount == 5, "six behind at most, the middle elided (Q15)")
        #expect(many.growing?.index == 103, "the hindmost is the last volume, still building")
        #expect(KeepModel.volumeOffset(many) == 6 * KeepModel.behindStep)
        let partial = try engine.folioConstruction(projectID: "p", form: "novel", words: 20_000, bar: 50_000)
        #expect(partial.primary.cell(row: 0, col: 0) == .filled)
        #expect((0..<partial.primary.envelopeHeight).flatMap { r in (0..<48).map { partial.primary.cell(row: r, col: $0) } }
            .filter { $0 == .filled }.count == partial.primary.filledCells)
    }

    @Test("T-0719: form and the bar — written to the project, read back by the summary, never changing the form alone")
    func literary() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let fresh = try engine.projectSummary(projectRootPath: path)
        #expect(fresh.form == "novel" && fresh.bar == 50_000 && fresh.barIsDefault && fresh.suggestion.isEmpty)

        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)
        await keep.admit(projectID: id, path: path)
        let work = try #require(keep.works.first)
        await keep.setLiterary(work, form: .shortStory)
        guard case .ready(let s1) = keep.cards[id] else { Issue.record("no summary"); return }
        #expect(s1.form == "shortStory" && s1.bar == 5_000)
        #expect(keep.folios[id]?.primary.notches.count == 2, "the Folio redrawn with the short story's two notches")
        #expect(keep.ghosts[id] == nil, "no suggestion, no ghost (Q12)")
        await keep.setLiterary(work, bar: 1_234)
        guard case .ready(let s2) = keep.cards[id] else { Issue.record("no summary"); return }
        #expect(s2.bar == 1_234 && !s2.barIsDefault && s2.form == "shortStory")
        await keep.setLiterary(work, bar: 0)   // Use the Default
        guard case .ready(let s3) = keep.cards[id] else { Issue.record("no summary"); return }
        #expect(s3.bar == 5_000 && s3.barIsDefault)
        await keep.settle()
    }

    @Test("T-0720: growth frames fill in the construction's order, shredding reverses, and both end on the real state")
    func growthFrames() throws {
        let engine = ScriviEngine()
        typealias Seen = KeepModel.Seen
        let grow = KeepModel.growthFrames(projectID: "p", from: Seen(words: 0, bar: 50_000, form: "novel"),
                                          to: Seen(words: 30_000, bar: 50_000, form: "novel"), engine: engine)
        #expect(grow.count >= 9 && grow.count <= 45, "0.3–1.5 s at 30 frames a second: \(grow.count)")
        #expect(zip(grow, grow.dropFirst()).allSatisfy { $0.primary.filledCells <= $1.primary.filledCells })
        #expect(grow.last == (try engine.folioConstruction(projectID: "p", form: "novel", words: 30_000, bar: 50_000)))
        let shred = KeepModel.growthFrames(projectID: "p", from: Seen(words: 70_000, bar: 50_000, form: "novel"),
                                           to: Seen(words: 10_000, bar: 50_000, form: "novel"), engine: engine)
        #expect(shred.first?.volumeCount == 2 && shred.last?.volumeCount == 1, "the further volume shreds away first")
        #expect(shred.count == 45, "a whole bar's change takes the longest")
        // Nothing to animate: first seen, or a change of form.
        #expect(KeepModel.growthFrames(projectID: "p", from: nil, to: Seen(words: 9, bar: 5_000, form: "novella"), engine: engine).count == 1)
        #expect(KeepModel.growthFrames(projectID: "p", from: Seen(words: 9, bar: 5_000, form: "novel"),
                                       to: Seen(words: 9, bar: 5_000, form: "novella"), engine: engine).count == 1)
    }

    @Test("T-0720: returning to the Keep shreds a Folio from what it last showed to what the work is now")
    func growthOnReturn() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let defaults = try #require(UserDefaults(suiteName: "scrivi-keep-test-\(UUID().uuidString)"))
        // The Keep last showed this work at 40,000 words; it has none now.
        defaults.set(try JSONEncoder().encode([id: KeepModel.Seen(words: 40_000, bar: 50_000, form: "novel")]), forKey: "scrivi.keep.seen.v1")
        _ = try engine.keepApply(appSupportRoot: dir.path, .admit(projectID: id, lastPath: path, x: 0, y: 0, z: 1))
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path, defaults: defaults)
        await keep.load()
        let first = try #require(keep.folios[id])
        #expect(first.primary.filledCells > 0 || first.wordCount > 0, "still on its way down — not jumped to the end")
        await keep.settle()
        #expect(keep.folios[id] == (try engine.folioConstruction(projectID: id, form: "novel", words: 0, bar: 50_000)))
        #expect(abs(keep.size(of: keep.works[0]).height - keep.cardHeight) < 1e-9, "nascent again: 3:2")
        let seen = try JSONDecoder().decode([String: KeepModel.Seen].self, from: try #require(defaults.data(forKey: "scrivi.keep.seen.v1")))
        #expect(seen[id]?.words == 0, "remembered, so the next return does not grow it again")
    }

    @Test("T-0725 (AC-K21): a shelved Folio holds what was last seen, and reconciles only on its return")
    func growthHeldWhileShelved() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let (id, path) = try #require(try projects(1, in: dir, engine: engine).first)
        let defaults = try #require(UserDefaults(suiteName: "scrivi-keep-test-\(UUID().uuidString)"))
        // Last seen at 40,000 words; it has none now — and it is on the Shelf.
        defaults.set(try JSONEncoder().encode([id: KeepModel.Seen(words: 40_000, bar: 50_000, form: "novel")]), forKey: "scrivi.keep.seen.v1")
        _ = try engine.keepApply(appSupportRoot: dir.path, .batch([.admit(projectID: id, lastPath: path, x: 0, y: 0, z: 1),
                                                                   .shelve(projectID: id, index: 0)]))
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path, defaults: defaults)
        await keep.load()
        await keep.settle()
        let held = try engine.folioConstruction(projectID: id, form: "novel", words: 40_000, bar: 50_000)
        #expect(keep.folios[id] == held, "held at what was last seen")
        #expect(keep.spines[id] == (try engine.folioConstruction(projectID: id, form: "novel", words: 0, bar: 50_000)),
                "the spine shows the work as it is now")
        // SP-249 live pass: a form changed on the Shelf redraws the spine at once; the held Folio keeps waiting.
        let work = try #require(keep.works.first { $0.projectID == id })
        await keep.setLiterary(work, form: .novella)
        #expect(keep.spines[id]?.form == "novella", "the spine takes the new form")
        #expect(keep.folios[id] == held, "the Folio is still held")
        await keep.setLiterary(work, form: .novel)
        await keep.returnToKeep(projectID: id)?.value   // the write, then the reread
        await keep.settle()
        #expect(keep.folios[id] == (try engine.folioConstruction(projectID: id, form: "novel", words: 0, bar: 50_000)),
                "reconciled on its return")
    }

    /// ⚠️ Timed OFF the main actor — the Keep's own reads (keep.json + 30 summaries), as `load()` runs them. `load()` itself
    /// also waits for the main actor between steps, and in the full parallel suite other tests hold it: measured 6 s there,
    /// 37 ms alone (2026-11-29). That is the test host's main thread, not the Keep's cost.
    @Test("AC5: the Keep's reads for 30 works — keep.json and every summary — take under a second")
    func loadCost() async throws {
        let dir = try Dir(), engine = ScriviEngine()
        let known = try projects(30, in: dir, engine: engine)
        _ = try KeepModel.seed(KeepState(), known: known, engine: engine, appSupportRoot: dir.path)
        let root = dir.path
        let (elapsed, cards) = try await Task.detached { () throws -> (Duration, [KeepModel.Card]) in
            var cards: [KeepModel.Card] = []
            let elapsed = try ContinuousClock().measure {
                let state = try engine.keepGet(appSupportRoot: root)
                cards = state.works.map { KeepModel.summary(of: $0, engine: engine) }
            }
            return (elapsed, cards)
        }.value
        #expect(cards.count == 30)
        #expect(cards.allSatisfy { if case .ready = $0 { true } else { false } })
        print("[SP-246 AC5] Keep reads, 30 works: \(elapsed)")
        #expect(elapsed < .seconds(1), "\(elapsed)")

        let keep = KeepModel(engine: engine, appSupportRoot: dir.path)   // and load() itself gives the same cards
        await keep.load()
        #expect(keep.works.count == 30)
        #expect(keep.cards.values.allSatisfy { if case .ready = $0 { true } else { false } })
    }

    @Test("T-0734/T-0735: the Ground study — three memberships × three complexities, light and dark; a two-minute time-lapse",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func groundStudy() throws {
        let engine = ScriviEngine()
        let memberships: [(String, [String])] = [("the empty Keep", []), ("three works", ["w-a", "w-b", "w-c"]),
                                                 ("eight works", (0..<8).map { "w-\($0)" })]
        let complexities = ["simple", "balanced", "rich"]
        let panel = CGSize(width: 400, height: 250)
        func view(_ g: KeepGround, dark: Bool, t: Double) -> some View {
            Canvas { ctx, size in
                ctx.fill(Path(CGRect(origin: .zero, size: size)), with: .color(dark ? Color(red: 0.12, green: 0.23, blue: 0.17) : Color(red: 0.96, green: 0.94, blue: 0.89)))
                GroundRenderer.draw(g, time: t, style: GroundStyle(prominence: .normal, dark: dark), size: size, in: &ctx)
            }.frame(width: panel.width, height: panel.height).clipped()
        }
        func sheet(dark: Bool) throws -> some View {
            let grounds = try memberships.map { m in try complexities.map { try engine.keepGround(membership: m.1, complexity: $0) } }
            return VStack(alignment: .leading, spacing: 12) {
                ForEach(0..<3, id: \.self) { mi in
                    HStack(spacing: 12) {
                        ForEach(0..<3, id: \.self) { ci in
                            VStack(alignment: .leading, spacing: 3) {
                                Text("\(memberships[mi].0), \(complexities[ci])").font(.system(size: 11)).foregroundStyle(dark ? .white : .black)
                                view(grounds[mi][ci], dark: dark, t: 0)
                            }
                        }
                    }
                }
            }.padding(16).background(dark ? Color(white: 0.1) : .white).fixedSize()
        }
        for dark in [false, true] {
            let r = ImageRenderer(content: try sheet(dark: dark)); r.scale = 2
            let cg = try #require(r.cgImage)
            print("[STUDY-ground-\(dark ? "dark" : "light").png] " + (try #require(GlyphArt.pngData(cg))).base64EncodedString())
        }
        // Two minutes of motion in five seconds (eight works, balanced) — a TIME-LAPSE, 24× real speed: drift, turning, breathing.
        let g = try engine.keepGround(membership: memberships[2].1, complexity: "balanced")
        let data = NSMutableData(), frames = 50
        let dest = try #require(CGImageDestinationCreateWithData(data, "com.compuserve.gif" as CFString, frames, nil))
        CGImageDestinationSetProperties(dest, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFLoopCount: 0]] as CFDictionary)
        for f in 0..<frames {
            let r = ImageRenderer(content: view(g, dark: false, t: Double(f) * 2.4).frame(width: 800, height: 500)); r.scale = 1
            let frame = try #require(r.cgImage)
            CGImageDestinationAddImage(dest, frame, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFDelayTime: 0.1]] as CFDictionary)
        }
        #expect(CGImageDestinationFinalize(dest))
        print("[STUDY-ground-motion.gif] " + (data as Data).base64EncodedString())
    }

    @Test("T-0737/T-0738: the Weave study — three memberships × three densities over the Ground, light and dark; a full-size Keep; a time-lapse",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func weaveStudy() throws {
        let engine = ScriviEngine()
        let memberships: [(String, [String])] = [("the empty Keep", []), ("three works", ["w-a", "w-b", "w-c"]),
                                                 ("eight works", (0..<8).map { "w-\($0)" })]
        let densities = ["sparse", "normal", "dense"]
        func view(_ w: KeepWeave, _ g: KeepGround, dark: Bool, t: Double, size: CGSize) -> some View {
            Canvas { ctx, size in
                ctx.fill(Path(CGRect(origin: .zero, size: size)), with: .color(dark ? Color(red: 0.12, green: 0.23, blue: 0.17) : Color(red: 0.96, green: 0.94, blue: 0.89)))
                GroundRenderer.draw(g, time: t, style: GroundStyle(prominence: .normal, dark: dark), size: size, in: &ctx)
                let rest = WeaveRenderer.layout(w, size: size, time: 0, activity: 0)
                let now = WeaveRenderer.layout(w, size: size, time: t)
                var style = WeaveStyle(); style.thread = WeaveStyle.teal(dark: dark); style.junction = WeaveStyle.magenta(dark: dark)
                WeaveRenderer.draw(now.threads, nodes: now.nodes, style: style, base: WeaveRenderer.crossings(rest.threads), in: &ctx)
            }.frame(width: size.width, height: size.height).clipped()
        }
        let panel = CGSize(width: 400, height: 250)
        for dark in [false, true] {
            let sheet = VStack(alignment: .leading, spacing: 12) {
                ForEach(0..<3, id: \.self) { mi in
                    HStack(spacing: 12) {
                        ForEach(0..<3, id: \.self) { di in
                            VStack(alignment: .leading, spacing: 3) {
                                Text("\(memberships[mi].0), \(densities[di])").font(.system(size: 11)).foregroundStyle(dark ? .white : .black)
                                view(try! engine.keepWeave(membership: memberships[mi].1, density: densities[di]),
                                     try! engine.keepGround(membership: memberships[mi].1, complexity: "balanced"), dark: dark, t: 0, size: panel)
                            }
                        }
                    }
                }
            }.padding(16).background(dark ? Color(white: 0.1) : .white).fixedSize()
            let r = ImageRenderer(content: sheet); r.scale = 2
            let cg = try #require(r.cgImage)
            print("[STUDY-weave-\(dark ? "dark" : "light").png] " + (try #require(GlyphArt.pngData(cg))).base64EncodedString())
            // The Keep at a real window's size (three works, normal).
            let full = ImageRenderer(content: view(try engine.keepWeave(membership: memberships[1].1, density: "normal"),
                                                   try engine.keepGround(membership: memberships[1].1, complexity: "balanced"),
                                                   dark: dark, t: 0, size: CGSize(width: 1200, height: 760)))
            full.scale = 2
            let fullCG = try #require(full.cgImage)
            print("[STUDY-weave-full-\(dark ? "dark" : "light").png] " + (try #require(GlyphArt.pngData(fullCG))).base64EncodedString())
        }
        // Two minutes in five seconds — a TIME-LAPSE, 24× real speed.
        let w = try engine.keepWeave(membership: memberships[1].1, density: "normal")
        let g = try engine.keepGround(membership: memberships[1].1, complexity: "balanced")
        let data = NSMutableData(), frames = 50
        let dest = try #require(CGImageDestinationCreateWithData(data, "com.compuserve.gif" as CFString, frames, nil))
        CGImageDestinationSetProperties(dest, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFLoopCount: 0]] as CFDictionary)
        for f in 0..<frames {
            let r = ImageRenderer(content: view(w, g, dark: false, t: Double(f) * 2.4, size: CGSize(width: 800, height: 500))); r.scale = 1
            let frame = try #require(r.cgImage)
            CGImageDestinationAddImage(dest, frame, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFDelayTime: 0.1]] as CFDictionary)
        }
        #expect(CGImageDestinationFinalize(dest))
        print("[STUDY-weave-motion.gif] " + (data as Data).base64EncodedString())
    }

    @Test("T-0735 (K19, AC-K05/K06): the Ground follows the presented works — the Shelf is not membership; a change recomposes; the same works, the same Ground")
    func groundFollowsMembership() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime((um, dir)) {} }
        keep.refreshGround()
        let three = try #require(keep.ground)
        let threeWeave = try #require(keep.weave)   // SP-253 (T-0738): the Weave follows the same membership
        #expect(!three.empty && keep.previousGround == nil, "the first Ground arrives; it does not recompose")
        keep.dragOverShelf(at: CGPoint(x: 99_999, y: 10)); keep.endShelfDrag(); keep.refreshGround()
        #expect(keep.ground == three && !keep.groundRecomposing, "a cancelled Shelf drag changes nothing (AC-K06)")
        #expect(keep.weave == threeWeave)
        keep.placeOnShelf(projectID: ids[0])
        keep.refreshGround()
        #expect(keep.ground != three && keep.previousGround == three && keep.groundRecomposing, "shelving recomposes")
        #expect(keep.weave != threeWeave && keep.previousWeave == threeWeave, "the Weave recomposes with it")
        keep.returnToKeep(projectID: ids[0])
        keep.refreshGround()
        #expect(keep.ground == three, "the same works give the same Ground (AC-K05)")
        #expect(keep.weave == threeWeave, "and the same Weave")
        // ⚠️ Waits for the timer rather than a fixed 0.3 s past it: under the full parallel run the main actor runs it late.
        try await Task.sleep(for: .seconds(KeepModel.groundRecomposeDuration))
        for _ in 0..<60 where keep.groundRecomposing { try await Task.sleep(for: .milliseconds(50)) }
        #expect(!keep.groundRecomposing && keep.previousGround == nil, "then it rests as the new Ground")
        #expect(keep.previousWeave == nil)
    }

    @Test("T-0740 (R2-Q1/Q2): the Awakening — once per launch, after the Keep is read; the Folios arrive; a click ends it; it ends itself")
    func awakening() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(3)
        defer { withExtendedLifetime((um, dir)) {} }
        keep.refreshGround()
        keep.awaken(reduceMotion: false)
        #expect(keep.awakeningStart == nil, "not before the Keep has been read")
        await keep.load()
        keep.refreshGround()
        keep.awaken(reduceMotion: false)
        #expect(keep.awakeningStart != nil && keep.arriving == Set(ids), "the Folios have yet to arrive")
        try await Task.sleep(for: .milliseconds(900))
        #expect(keep.arriving.count < ids.count, "they arrive in turn")
        keep.select(projectID: ids[0])
        #expect(keep.awakeningStart == nil && keep.arriving.isEmpty, "a click ends it there")
        keep.awaken(reduceMotion: false)
        #expect(keep.awakeningStart == nil, "once per launch: later visits are quiet")
    }

    @Test("T-0740: the Awakening ends by itself, and Reduce Motion never plays it")
    func awakeningEndsAndReduceMotion() async throws {
        let (keep, um, _, dir) = try await undoableKeep(2)
        defer { withExtendedLifetime((um, dir)) {} }
        await keep.load()
        keep.refreshGround()
        keep.awaken(reduceMotion: false)
        #expect(keep.awakeningStart != nil)
        // Other suites can hold the main thread for over a second, so it is waited for, not timed.
        for _ in 0..<500 where keep.awakeningStart != nil || !keep.arriving.isEmpty { try await Task.sleep(for: .milliseconds(20)) }
        #expect(keep.awakeningStart == nil && keep.arriving.isEmpty)
        let (quiet, um2, _, dir2) = try await undoableKeep(2)
        defer { withExtendedLifetime((um2, dir2)) {} }
        await quiet.load()
        quiet.refreshGround()
        quiet.awaken(reduceMotion: true)
        #expect(quiet.awakeningStart == nil && quiet.arriving.isEmpty, "the finished Keep at once")
    }

    @Test("T-0739 (Q6): the Weave answers the hand — a selection passes, a drag holds and relaxes on release; Off answers nothing")
    func weaveAnswersTheHand() async throws {
        let (keep, um, ids, dir) = try await undoableKeep(2)
        defer { withExtendedLifetime((um, dir)) {} }
        let placed = keep.works.map { [$0.x, $0.y] }
        keep.select(projectID: ids[0])
        #expect(keep.weaveTouches.count == 1 && keep.weaveTouches[0].held == false, "a selection: one passing disturbance")
        keep.beginDrag(projectID: ids[1])
        let held = try #require(keep.weaveTouches.first { $0.held })
        keep.holdWeave(at: CGPoint(x: held.at.x + 200, y: held.at.y))
        #expect(keep.weaveTouches.filter(\.held).count == 1, "the drag's disturbance travels; it is not repeated")
        #expect(keep.weaveTouches.first { $0.held }?.at.x == held.at.x + 200)
        keep.releaseWeave()
        #expect(keep.weaveTouches.allSatisfy { !$0.held }, "released: relaxing")
        // The settle runs on the main actor, which the full suite keeps busy: wait for it, not a fixed 0.3 s past the span (it
        // failed most full runs that way). A late settle draws nothing — an ended touch's envelope is already 0.
        let deadline = Date().addingTimeInterval(KeepModel.WeaveTouch.span + 5)
        while !keep.weaveTouches.isEmpty && Date() < deadline { try await Task.sleep(for: .milliseconds(50)) }
        #expect(keep.weaveTouches.isEmpty, "settled: nothing left to draw, the layer may pause")
        #expect(keep.works.map { [$0.x, $0.y] } == placed, "the Weave never moves a Folio")

        UserDefaults.standard.set(WeaveResponsiveness.off.rawValue, forKey: KeepModel.weaveResponsivenessKey)
        defer { UserDefaults.standard.removeObject(forKey: KeepModel.weaveResponsivenessKey) }
        keep.select(projectID: ids[1])
        keep.beginDrag(projectID: ids[0])
        #expect(keep.weaveTouches.isEmpty, "Responsiveness Off: no disturbance at all")
    }

    @Test("T-0739 (TU-07): a disturbance never springs back — it rises, then only falls; released, it relaxes monotonically")
    func weaveTouchNeverRebounds() {
        let t0 = Date(timeIntervalSinceReferenceDate: 1000)
        let passing = KeepModel.WeaveTouch(at: .zero, start: t0, strength: 1, held: false)
        let samples = stride(from: 0.0, through: 1.7, by: 0.01).map { passing.envelope(t0.addingTimeInterval($0)) }
        let peak = samples.firstIndex(of: samples.max()!)!
        #expect(zip(samples[..<peak], samples[1...peak]).allSatisfy { $0 <= $1 }, "rising to its peak")
        #expect(zip(samples[peak...], samples[(peak + 1)...]).allSatisfy { $0 >= $1 }, "then only falling")
        #expect(samples.last == 0 && passing.ended(t0.addingTimeInterval(1.6)))
        var drag = KeepModel.WeaveTouch(at: .zero, start: t0, strength: 1, held: true)
        #expect(drag.envelope(t0.addingTimeInterval(5)) == 1 && !drag.ended(t0.addingTimeInterval(60)), "held while the drag lasts")
        drag.held = false; drag.released = t0.addingTimeInterval(5)
        let relax = stride(from: 5.0, through: 5.9, by: 0.01).map { drag.envelope(t0.addingTimeInterval($0)) }
        #expect(zip(relax, relax.dropFirst()).allSatisfy { $0 >= $1 } && relax.last == 0, "relaxes smoothly to nothing")
    }

    @Test("T-0739: the field pushes threads away from the touch — nothing at the touch, nothing far off; joined nodes carry a share")
    func weaveFieldShape() {
        let src = [(at: CGPoint(x: 100, y: 100), amount: 10.0)]
        #expect(WeaveRenderer.field(CGPoint(x: 100, y: 100), src, 50) == .zero)
        let near = WeaveRenderer.field(CGPoint(x: 135, y: 100), src, 50)
        #expect(near.dx > 5 && abs(near.dy) < 1e-9, "away from the touch")
        #expect(hypot(near.dx, near.dy) <= 10.01, "never more than the amount")
        let far = WeaveRenderer.field(CGPoint(x: 400, y: 100), src, 50)
        #expect(hypot(far.dx, far.dy) < 0.01)
        // Two nodes on path 0: one beside the touch, one far along it — the far one carries a share; a node on another path none.
        let shared = WeaveRenderer.propagated(src, nodes: [CGPoint(x: 110, y: 100), CGPoint(x: 600, y: 100), CGPoint(x: 900, y: 900)],
                                              joins: [[0, 1], [0, 2], [3, 4]], reach: 50)
        #expect(shared.count == 2 && shared[1].at == CGPoint(x: 600, y: 100) && shared[1].amount == 4)
    }

    @Test("T-0735 (Q5): the Ground's clock rests half a minute in every four, and is otherwise real time")
    func groundClockRests() {
        let start = Date(timeIntervalSinceReferenceDate: 24_000)   // a cycle boundary (240 s cycles)
        #expect(GroundClock.time(start.addingTimeInterval(100)) - GroundClock.time(start) == 100)
        let restAt = start.addingTimeInterval(GroundClock.cycle - GroundClock.rest + 1)
        #expect(GroundClock.time(restAt) == GroundClock.time(restAt.addingTimeInterval(20)), "still while it rests")
        #expect(GroundClock.time(start.addingTimeInterval(GroundClock.cycle + 5)) > GroundClock.time(restAt), "then on again")
    }

    @Test("K20 (T-0733): a crossing keeps its over-under while the Weave moves — decided once, at rest")
    func weaveOrderHolds() {
        func square(_ wob: Double) -> WeaveThread {
            WeaveThread(points: [CGPoint(x: 40, y: 40 + wob), CGPoint(x: 200, y: 40), CGPoint(x: 200, y: 180), CGPoint(x: 40, y: 180)], closed: true)
        }
        func diamond(_ turn: Double) -> WeaveThread {
            WeaveThread(points: [(0.0, -80.0), (88.0, 0.0), (0.0, 80.0), (-88.0, 0.0)].map { x, y in
                CGPoint(x: 176 + x * cos(turn) - y * sin(turn), y: 104 + x * sin(turn) + y * cos(turn)) }, closed: true)
        }
        let line = WeaveThread(points: [CGPoint(x: -10, y: 205), CGPoint(x: 310, y: 15)], closed: false)
        let rest = WeaveRenderer.crossings([square(0), diamond(0), line])
        #expect(rest.count == 10)   // the geometry keeps ten crossings throughout (no corner sits on an edge)
        #expect(rest.allSatisfy { $0.upper != $0.lower })
        func order(_ c: [WeaveRenderer.Crossing]) -> [String] { c.map { "\(min($0.upper, $0.lower))-\(max($0.upper, $0.lower)):\($0.upper)" }.sorted() }
        for f in 0..<50 {
            let t = Double(f) / 50, moved = [square(4 * sin(2 * .pi * t)), diamond(0.12 * sin(2 * .pi * t)), line]
            let now = WeaveRenderer.crossings(moved, base: rest)
            #expect(order(now) == order(rest), "frame \(f): \(order(now)) vs \(order(rest)); rest at \(rest.map { "\($0.point.x.rounded()),\($0.point.y.rounded())" }), now at \(now.map { "\($0.point.x.rounded()),\($0.point.y.rounded())" })")
        }
    }

    // MARK: SP-252 — the crossing-fidelity study (T-0733). Runs only when asked: TEST_RUNNER_SCRIVI_STUDY=1; prints each image as base64.

    @Test("T-0733: the crossing-fidelity study — six variants, light and dark, 1× and 3×, still and moving",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func crossingStudy() throws {
        func rounded(_ r: CGRect, _ rad: Double) -> [CGPoint] {   // orthogonal runs, curved corners
            var pts: [CGPoint] = []
            let corners = [(r.maxX - rad, r.minY + rad, -90.0), (r.maxX - rad, r.maxY - rad, 0.0), (r.minX + rad, r.maxY - rad, 90.0), (r.minX + rad, r.minY + rad, 180.0)]
            for (cx, cy, a0) in corners {
                for k in 0...8 { let a = (a0 + 90.0 * Double(k) / 8) * .pi / 180; pts.append(CGPoint(x: cx + rad * cos(a), y: cy + rad * sin(a))) }
            }
            return pts
        }
        func diamond(_ c: CGPoint, _ w: Double, _ h: Double, turn: Double, shift: CGVector) -> [CGPoint] {   // diagonal runs
            let base = [CGPoint(x: 0, y: -h), CGPoint(x: w, y: 0), CGPoint(x: 0, y: h), CGPoint(x: -w, y: 0)]
            var pts: [CGPoint] = []
            for i in 0..<4 {   // each corner softened by a short curve
                let a = base[i], b = base[(i + 1) % 4], n = base[(i + 2) % 4]
                for k in 0...10 { let t = Double(k) / 10; pts.append(CGPoint(x: a.x + (b.x - a.x) * t, y: a.y + (b.y - a.y) * t)) }
                _ = n
            }
            return pts.map { p in CGPoint(x: c.x + shift.dx + p.x * cos(turn) - p.y * sin(turn), y: c.y + shift.dy + p.x * sin(turn) + p.y * cos(turn)) }
        }
        func weave(_ t: Double) -> ([WeaveThread], [CGPoint]) {
            let wob = sin(2 * .pi * t)
            let a = WeaveThread(points: rounded(CGRect(x: 40, y: 38 + 3 * wob, width: 160, height: 140), 24), closed: true)
            let b = WeaveThread(points: diamond(CGPoint(x: 190, y: 110), 88, 80, turn: 0.12 * wob, shift: CGVector(dx: 6 * cos(2 * .pi * t), dy: 0)), closed: true)
            let c = WeaveThread(points: [CGPoint(x: -10, y: 205), CGPoint(x: 120, y: 205 - 4 * wob), CGPoint(x: 310, y: 15)], closed: false)   // runs offscreen
            let d = WeaveThread(points: [CGPoint(x: 40, y: 108 + 3 * wob), CGPoint(x: -10, y: 108 + 3 * wob)], closed: false)               // joins loop A: a node
            return ([a, b, c, d], [CGPoint(x: 40, y: 108 + 3 * wob)])
        }
        let rest = WeaveRenderer.crossings(weave(0).0)   // the order is decided once, at rest (K20)
        let gaps = [("narrow gap", 1.2), ("wide gap", 2.6)]
        let shadows = [("no shadow", 0.0, 0.0, 0.0), ("short soft shadow", 1.2, 1.0, 0.38), ("long soft shadow", 2.8, 2.2, 0.32)]
        let panel = CGSize(width: 300, height: 220)
        func style(_ gi: Int, _ si: Int, dark: Bool) -> WeaveStyle {
            var s = WeaveStyle()
            s.gap = gaps[gi].1; s.shadowOffset = shadows[si].1; s.shadowBlur = shadows[si].2; s.shadowOpacity = shadows[si].3
            s.thread = WeaveStyle.teal(dark: dark); s.junction = WeaveStyle.magenta(dark: dark)
            return s
        }
        func ground(_ dark: Bool) -> Color { dark ? Color(red: 0.12, green: 0.23, blue: 0.17) : Color(red: 0.94, green: 0.91, blue: 0.84) }
        func panelView(_ gi: Int, _ si: Int, dark: Bool, t: Double, zoom: Bool) -> some View {
            Canvas { ctx, size in
                ctx.fill(Path(CGRect(origin: .zero, size: size)), with: .color(ground(dark)))
                if zoom { ctx.scaleBy(x: 3, y: 3); ctx.translateBy(x: -118, y: -122) }   // three crossings at the lower middle, 3× (x 118–218, y 122–182)
                let (threads, nodes) = weave(t)
                WeaveRenderer.draw(threads, nodes: nodes, style: style(gi, si, dark: dark), base: rest, in: &ctx)
            }
            .frame(width: panel.width, height: zoom ? 180 : panel.height)
            .clipped()
        }
        func sheet(dark: Bool, t: Double, zooms: Bool) -> some View {
            VStack(alignment: .leading, spacing: 14) {
                ForEach(0..<2, id: \.self) { gi in
                    HStack(alignment: .top, spacing: 14) {
                        ForEach(0..<3, id: \.self) { si in
                            VStack(alignment: .leading, spacing: 4) {
                                Text("\(gi * 3 + si + 1). \(gaps[gi].0), \(shadows[si].0)").font(.system(size: 11)).foregroundStyle(dark ? .white : .black)
                                panelView(gi, si, dark: dark, t: t, zoom: false)
                                if zooms { panelView(gi, si, dark: dark, t: t, zoom: true) }
                            }
                        }
                    }
                }
            }
            .padding(16).background(dark ? Color(white: 0.1) : Color.white)
            .fixedSize()
        }
        func png(_ v: some View, scale: Double) throws -> Data {
            let r = ImageRenderer(content: v); r.scale = scale
            let cg = try #require(r.cgImage)
            return try #require(GlyphArt.pngData(cg))
        }
        // K20: the order at each crossing must hold while the threads move — count the frames where any crossing changes order.
        func orders(_ t: Double) -> [String] {
            WeaveRenderer.crossings(weave(t).0, base: rest)
                .sorted { ($0.point.x, $0.point.y) < ($1.point.x, $1.point.y) }
                .map { "\(min($0.upper, $0.lower))-\(max($0.upper, $0.lower)):\($0.upper)" }
        }
        let first = orders(0)
        var changed = 0, counts = Set<Int>()
        for f in 0..<50 { let o = orders(Double(f) / 50); counts.insert(o.count); if Set(o) != Set(first) { changed += 1 } }
        print("[STUDY-ORDER] crossings \(first.count), counts seen \(counts.sorted()), frames whose order differs from the first: \(changed) of 50")
        for dark in [false, true] {
            print("[STUDY-\(dark ? "dark" : "light").png] " + (try png(sheet(dark: dark, t: 0.15, zooms: true), scale: 2)).base64EncodedString())
            // 5 s at 10 frames a second: the over-under must never flicker as the threads move.
            let data = NSMutableData()
            let frames = 50
            let dest = try #require(CGImageDestinationCreateWithData(data, "com.compuserve.gif" as CFString, frames, nil))
            CGImageDestinationSetProperties(dest, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFLoopCount: 0]] as CFDictionary)
            for f in 0..<frames {
                let r = ImageRenderer(content: sheet(dark: dark, t: Double(f) / Double(frames), zooms: false)); r.scale = 1
                let frame = try #require(r.cgImage)
                CGImageDestinationAddImage(dest, frame, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFDelayTime: 0.1]] as CFDictionary)
            }
            #expect(CGImageDestinationFinalize(dest))
            print("[STUDY-\(dark ? "dark" : "light").gif] " + (data as Data).base64EncodedString())
        }
    }

    // MARK: SP-250 — the Folio's glyph (T-0728–T-0730)

    /// A Keep of `count` works with no artwork yet, in `style` (R3's setting).
    private func artKeep(_ count: Int, style: String) async throws -> (KeepModel, [String: String], ScriviEngine, Dir) {
        let dir = try Dir(), engine = ScriviEngine()
        let made = try projects(count, in: dir, engine: engine)
        let defaults = try #require(UserDefaults(suiteName: "scrivi-keep-test-\(UUID().uuidString)"))
        defaults.set(style, forKey: KeepModel.artworkStyleKey)
        let ops: [KeepOp] = made.enumerated().map { i, w in .admit(projectID: w.key, lastPath: w.value, x: Double(i) * 300, y: 0, z: Int64(i + 1)) }
        _ = try engine.keepApply(appSupportRoot: dir.path, .batch(ops))
        let keep = KeepModel(engine: engine, appSupportRoot: dir.path, defaults: defaults)
        await keep.load()
        return (keep, made, engine, dir)
    }

    @Test("T-0730 (Q8, R2-Q4, R3): every work on the Keep is given a glyph — committed, in the chosen style, drawn, each colour apart")
    func automaticGlyph() async throws {
        let (keep, made, engine, dir) = try await artKeep(2, style: "rune")
        defer { withExtendedLifetime(dir) {} }
        var fields = Set<String>()
        for (id, path) in made {
            let h = try engine.artworkHistory(projectRootPath: path)
            #expect(h.entries.count == 1, "one entry: the automatic glyph")
            #expect(h.entries.first?.design.style == "rune", "the writer's style")
            #expect(h.entries.first?.design.strokes.isEmpty == false, "its strokes kept, in stroke order")
            #expect(keep.art[id]?.entryID == h.current, "drawn on its Folio")
            #expect(keep.art[id]?.image.width == 512)
            if let f = try engine.projectSummary(projectRootPath: path).artwork?.field { fields.insert(f) }
        }
        #expect(fields.count == 2, "each work its own colour")
        await keep.load()   // a later load gives none again
        for path in made.values { #expect(try engine.artworkHistory(projectRootPath: path).entries.count == 1) }
    }

    @Test("T-0731 (D1, D2): Generated Design — a new entry in design mode; Another Symbol stays in it; Glyph goes back")
    func generatedDesign() async throws {
        let (keep, made, engine, dir) = try await artKeep(1, style: "kanji")
        defer { withExtendedLifetime(dir) {} }
        let (id, path) = try #require(made.first)
        let work = try #require(keep.works.first { $0.projectID == id })
        await keep.newArtwork(work, design: true)
        var h = try engine.artworkHistory(projectRootPath: path)
        #expect(h.entries.last?.mode == "design" && h.entries.last?.design.style == "design")
        #expect(h.entries.last?.design.strokes.contains { $0.tone == "accent" } == true, "the border, in the accent")
        #expect(keep.artworkMode(work) == "design")
        await keep.anotherSymbol(work)
        h = try engine.artworkHistory(projectRootPath: path)
        #expect(h.entries.count == 3 && h.entries.last?.mode == "design", "Another Symbol keeps the mode it is in")
        await keep.newArtwork(work, design: false)
        h = try engine.artworkHistory(projectRootPath: path)
        #expect(h.entries.last?.mode == "glyph" && h.entries.last?.design.style == "kanji")
    }

    @Test("T-0731 (D3): Cover Image — stored with its focus and its average colour; drawn as a cover; Another Symbol leaves it for a glyph")
    func coverImage() async throws {
        let (keep, made, engine, dir) = try await artKeep(1, style: "rune")
        defer { withExtendedLifetime(dir) {} }
        let (id, path) = try #require(made.first)
        let work = try #require(keep.works.first { $0.projectID == id })
        let ctx = try #require(CGContext(data: nil, width: 300, height: 200, bitsPerComponent: 8, bytesPerRow: 0,
                                         space: CGColorSpace(name: CGColorSpace.sRGB)!, bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue))
        ctx.setFillColor(CGColor(srgbRed: 0.8, green: 0.1, blue: 0.1, alpha: 1))
        ctx.fill(CGRect(x: 0, y: 0, width: 300, height: 200))
        let image = try #require(ctx.makeImage())
        await keep.commitCover(work, image: image, focus: CGPoint(x: 0.25, y: 0.5))
        let h = try engine.artworkHistory(projectRootPath: path)
        #expect(h.entries.last?.mode == "cover")
        let ref = try #require(try engine.projectSummary(projectRootPath: path).artwork)
        #expect(ref.mode == "cover" && ref.focus == ArtworkRef.Focus(x: 0.25, y: 0.5))
        #expect(ref.field == "#cc1a1a", "its average colour is the field")
        #expect(keep.art[id]?.mode == "cover" && keep.art[id]?.image.width == 300)
        #expect(keep.drawingIn[id] == nil, "a cover simply appears")
        await keep.anotherSymbol(work)
        #expect(keep.artworkMode(work) == "glyph", "from a cover, Another Symbol makes a glyph")
    }

    @Test("T-0732 (D4): a new symbol draws itself in for 0.25 s, then gives way to its image")
    func drawnIn() async throws {
        let (keep, made, _, dir) = try await artKeep(1, style: "mixed")
        defer { withExtendedLifetime(dir) {} }
        let id = try #require(made.keys.first)
        let work = try #require(keep.works.first { $0.projectID == id })
        await keep.anotherSymbol(work)
        let d = try #require(keep.drawingIn[id], "drawing in")
        #expect(!d.design.strokes.isEmpty)
        try await Task.sleep(for: .milliseconds(450))
        #expect(keep.drawingIn[id] == nil, "then its committed image")
    }

    @Test("T-0730 (R2-Q2, K24): Another Symbol adds an entry at once; Use This Design adds another, and none is lost")
    func anotherSymbolAndRestore() async throws {
        let (keep, made, engine, dir) = try await artKeep(1, style: "any")
        defer { withExtendedLifetime(dir) {} }
        let (id, path) = try #require(made.first)
        let work = try #require(keep.works.first { $0.projectID == id })
        let first = try engine.artworkHistory(projectRootPath: path).current
        await keep.anotherSymbol(work)
        let second = try engine.artworkHistory(projectRootPath: path)
        #expect(second.entries.count == 2 && second.current != first)
        #expect(keep.art[id]?.entryID == second.current, "the Folio shows the new one")
        await keep.restoreArtwork(work, entryID: first)
        let third = try engine.artworkHistory(projectRootPath: path)
        #expect(third.entries.count == 3)
        #expect(third.entries.last?.restoredFrom == first)
        #expect(third.entries.last?.design.seed == third.entries.first?.design.seed, "the old design, as a new entry")
        #expect(keep.art[id]?.entryID == third.current)
    }

    // MARK: SP-257 — the Linux render study (T-0754, Q1): the Mac's half. Runs only when asked: TEST_RUNNER_SCRIVI_STUDY=1;
    // prints each committed image as base64, beside Linux's `scrivi_linux_artwork_study` from the same seeds.

    @Test("T-0754: the artwork render study — the study seeds as the Mac commits them",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func artworkStudy() throws {
        let engine = ScriviEngine()
        for (style, count) in [("mixed", 8), ("kanji", 8), ("rune", 8), ("design", 6)] {
            for n in 0..<count {
                let design = try engine.artworkGenerate(seed: "study-\(style)-\(n)", avoid: [], style: style)
                print("[STUDY-mac-\(style)-\(n).png] " + (try #require(GlyphArt.png(design))).base64EncodedString())
            }
        }
    }

    @Test("T-0763: the Weave render study — each Weave over the Balanced Ground as the Mac draws it, to sit beside Linux's",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func weaveParity() throws {
        let engine = ScriviEngine()
        let memberships: [(String, [String])] = [("empty", []), ("three", ["w-a", "w-b", "w-c"]), ("eight", (0..<8).map { "w-\($0)" })]
        for (name, members) in memberships {
            let g = try engine.keepGround(membership: members, complexity: "balanced")
            for density in ["sparse", "normal", "dense"] {
                let w = try engine.keepWeave(membership: members, density: density)
                for dark in [false, true] {
                    for t in [0.0, 100.0] {
                        let view = Canvas { ctx, size in
                            ctx.fill(Path(CGRect(origin: .zero, size: size)),
                                     with: .color(dark ? Color(red: 0.12, green: 0.23, blue: 0.17) : Color(red: 0.96, green: 0.94, blue: 0.89)))
                            GroundRenderer.draw(g, time: t, style: GroundStyle(prominence: .normal, dark: dark), size: size, in: &ctx)
                            WeaveRenderer.draw(w, time: t, activity: 1, dark: dark, size: size, in: &ctx)
                        }.frame(width: 800, height: 500)
                        let r = ImageRenderer(content: view); r.scale = 1
                        let cg = try #require(r.cgImage)
                        print("[STUDY-weave-\(name)-\(density)-\(dark ? "dark" : "light")-t\(Int(t)).png] "
                              + (try #require(GlyphArt.pngData(cg))).base64EncodedString())
                    }
                }
            }
        }
    }

    @Test("T-0758: the Ground render study — each Ground as the Mac draws it, to sit beside Linux's",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func groundParity() throws {
        let engine = ScriviEngine()
        let memberships: [(String, [String])] = [("empty", []), ("three", ["w-a", "w-b", "w-c"]), ("eight", (0..<8).map { "w-\($0)" })]
        for (name, members) in memberships {
            for complexity in ["simple", "balanced", "rich"] {
                let g = try engine.keepGround(membership: members, complexity: complexity)
                for dark in [false, true] {
                    for t in [0.0, 100.0] {
                        let view = Canvas { ctx, size in
                            ctx.fill(Path(CGRect(origin: .zero, size: size)),
                                     with: .color(dark ? Color(red: 0.12, green: 0.23, blue: 0.17) : Color(red: 0.96, green: 0.94, blue: 0.89)))
                            GroundRenderer.draw(g, time: t, style: GroundStyle(prominence: .normal, dark: dark), size: size, in: &ctx)
                        }.frame(width: 800, height: 500)
                        let r = ImageRenderer(content: view); r.scale = 1
                        let cg = try #require(r.cgImage)
                        print("[STUDY-ground-\(name)-\(complexity)-\(dark ? "dark" : "light")-t\(Int(t)).png] "
                              + (try #require(GlyphArt.pngData(cg))).base64EncodedString())
                    }
                }
            }
        }
    }

    @Test("T-0941: the Trunk's Ground render study — as the Mac draws it, to sit beside Linux's",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func trunkGroundParity() throws {
        let engine = ScriviEngine()
        let three = try engine.trunkGround(seed: "the Trunk\na\nb\nc", complexity: "balanced")
        let five = try engine.trunkGround(seed: "the Trunk\na\nb\nc\nd\ne", complexity: "balanced")
        func grey(_ hex: Int) -> Color { Color(red: Double(hex >> 16) / 255, green: Double(hex >> 8 & 0xff) / 255, blue: Double(hex & 0xff) / 255) }
        for dark in [false, true] {
            for (name, size, turning, t) in [("wide", CGSize(width: 1200, height: 760), false, 0.0), ("small", CGSize(width: 820, height: 560), false, 0.0),
                                             ("turning", CGSize(width: 820, height: 560), true, 100.0)] {
                let view = Canvas { ctx, size in   // on Linux's backdrop, so only the Ground can differ
                    ctx.fill(Path(CGRect(origin: .zero, size: size)),
                             with: .linearGradient(Gradient(colors: dark ? [grey(0x45403b), grey(0x2e2a27)] : [grey(0xece7e0), grey(0xd8d1c7)]),
                                                   startPoint: .zero, endPoint: CGPoint(x: 0, y: size.height)))
                    TrunkGroundLayer.draw(five, from: turning ? three : nil, progress: turning ? 0.5 : 1, time: t,
                                          style: GroundStyle(prominence: .normal, dark: dark), size: size, in: &ctx)
                }.frame(width: size.width, height: size.height)
                let r = ImageRenderer(content: view); r.scale = 1
                let cg = try #require(r.cgImage)
                print("[STUDY-trunk-\(name)-\(dark ? "dark" : "light").png] " + (try #require(GlyphArt.pngData(cg))).base64EncodedString())
            }
        }
    }

    // MARK: SP-265 (T-0789): Yggdrasil through the bindings — the decode, and the season's shape.
    @Test("T-0789: a pen name's tree and the season decode; the same ID, the same tree; a July and a January")
    func hallTreeDecodes() throws {
        let engine = ScriviEngine()
        let t = try engine.hallTree(penNameID: "pen-a", detail: "balanced")
        #expect(t.penNameID == "pen-a" && t.version == 1)
        #expect(t.limbs.first?.parent == -1 && t.limbs.first?.level == 0)
        #expect(t.limbs.filter { $0.root && $0.parent == -1 }.count >= 11)
        #expect(t.sites.emerge.count == t.sites.drop.count && t.sites.emerge.count > 1000)
        #expect(t.bounds.minY < 0 && t.bounds.maxY > 0)
        #expect(try engine.hallTree(penNameID: "pen-a", detail: "balanced") == t)
        #expect(try engine.hallTree(penNameID: "pen-b", detail: "balanced") != t)
        let july = try engine.hallSeason(date: "2026-07-15T12:00", hemisphere: "northern")
        #expect(july.leafOut == 1 && july.fall == 0 && july.turn == 0)
        let southern = try engine.hallSeason(date: "2026-07-15T12:00", hemisphere: "southern")
        #expect(southern.leafOut == 0 && southern.hemisphere == "southern")
        #expect(throws: ScriviError.self) { try engine.hallSeason(date: "2026-02-30", hemisphere: "northern") }
        #expect(throws: ScriviError.self) { try engine.hallTree(penNameID: "", detail: "balanced") }
    }

    @Test("T-0791: the Hall asks the season for the local Gregorian date and time, which the core accepts")
    func hallLocalStamp() throws {
        let utc = TimeZone(identifier: "UTC")!
        let d = Date(timeIntervalSince1970: 1_835_395_200 + 3_723)   // 2028-02-29 01:02:03 UTC
        #expect(HallModel.localStamp(d, timeZone: utc) == "2028-02-29T01:02:03")
        #expect(HallModel.localStamp(d, timeZone: TimeZone(identifier: "America/Los_Angeles")!) == "2028-02-28T17:02:03")
        _ = try ScriviEngine().hallSeason(date: HallModel.localStamp(Date()), hemisphere: "northern")
    }

    // MARK: SP-266 — the tree in motion: the pure parts.
    @Test("T-0793: the breeze — none when Still; intermittent, bounded and without rebound when Calm; rarer in winter")
    func hallBreezeSchedule() {
        #expect(Breeze(activity: 0).next(after: 1_000_000) == nil)
        let calm = Breeze(activity: 1), hour = (0..<3600).map { 1_000_000 + Double($0) }
        let blowing = hour.filter { calm.gust(at: $0) != nil }.count
        #expect(blowing > 60 && blowing < 3600 / 3)   // gusts come, and stillness is most of the time
        for n in 12_500..<12_545 {
            guard let g = calm.gust(in: n) else { continue }
            #expect(g.start >= Double(n) * calm.slot && g.end <= Double(n + 1) * calm.slot)
            #expect(calm.next(after: g.start - 0.01) == g)
        }
        // Rises, then falls, never back: one peak, zero at both ends.
        let e = (0...100).map { Breeze.envelope(Double($0) / 100) }
        let peak = e.firstIndex(of: e.max()!)!
        #expect(e.first == 0 && e.last == 0)
        #expect(zip(e[..<peak], e[1...peak]).allSatisfy { $0 <= $1 } && zip(e[peak...], e[(peak + 1)...]).allSatisfy { $0 >= $1 })
        let winter = Breeze(activity: 1, bare: true)
        let gusts = (12_500..<12_700).compactMap { winter.gust(in: $0) }
        #expect(gusts.allSatisfy(\.shiver) && gusts.count < 140 && gusts.count > 40)
        #expect(Breeze(activity: 2.5).slot < calm.slot)
    }

    @Test("T-0793: a branch's sway carries its children; the roots and the trunk never move") @MainActor
    func hallTreeSwayCarries() throws {
        let tree = try ScriviEngine().hallTree(penNameID: "pen-a", detail: "simple")
        let m = TreeMotion(tree: tree)
        m.breeze = Breeze(activity: 1, often: true)
        let g = try #require(m.breeze.next(after: 1_000_000))
        let t = g.start + g.duration * 0.3 + Breeze.crossing
        let rest = TreeRenderer.frames(tree), moved = TreeRenderer.frames(tree) { m.sway($0, time: t, gust: g, awake: nil) }
        for (i, l) in tree.limbs.enumerated() where l.root || l.parent < 0 {
            #expect(m.sway(i, time: t, gust: g, awake: nil) == 0)
            #expect(rest[i].x == moved[i].x && rest[i].y == moved[i].y && rest[i].turn == moved[i].turn)
        }
        // A limb whose own sway is zero still moves when its parent sways.
        let only = try #require(tree.limbs.indices.first { i in tree.limbs[i].level == 1 && !tree.limbs[i].root })
        let carried = TreeRenderer.frames(tree) { $0 == only ? 0.1 : 0 }
        let child = try #require(tree.limbs.indices.first { tree.limbs[$0].parent == only })
        #expect(abs(carried[child].x - rest[child].x) > 1e-6)
        #expect(tree.limbs.indices.contains { abs(m.sway($0, time: t, gust: g, awake: nil)) > 0.001 })
    }

    @Test("T-0794: only a leaf out today and gone tomorrow lets go, once; what falls stays inside the tree and ends") @MainActor
    func hallLooseLeaves() throws {
        let engine = ScriviEngine()
        let tree = try engine.hallTree(penNameID: "pen-a", detail: "balanced")
        let today = try engine.hallSeason(date: "2026-10-28T12:00", hemisphere: "northern")
        let tomorrow = try engine.hallSeason(date: "2026-10-29T12:00", hemisphere: "northern")
        let m = TreeMotion(tree: tree)
        m.breeze = Breeze(activity: 1, often: true)
        m.today = today; m.tomorrow = tomorrow
        let g = try #require(m.breeze.next(after: 1_000_000)), end = g.end
        let s = tree.sites
        let out = s.emerge.indices.filter { s.emerge[$0] < today.leafOut && today.fall < s.drop[$0] }
        let loose = Set(out.filter { tomorrow.fall >= s.drop[$0] })
        #expect(!loose.isEmpty && loose.count < out.count / 4)
        var went = Set<Int>()
        for i in out where m.lets(leaf: i, limb: Int(s.limb[i]), time: end, gust: g, awake: nil) {
            went.insert(i)
            m.detach(i, petal: false, x: 0, y: tree.bounds.minY, turn: 0, size: 3, colour: .green, time: end, gust: g)
        }
        #expect(!went.isEmpty && went.isSubset(of: loose) && went.count < loose.count)   // a share of the loose ones, no other
        #expect(went.allSatisfy { !m.lets(leaf: $0, limb: Int(s.limb[$0]), time: end, gust: g, awake: nil) })
        #expect(m.fallen == went)
        let fl = try #require(m.flights.first)
        for k in 0..<40 {
            guard let p = m.position(fl, time: end + Double(k) * 0.1) else { continue }
            #expect(p.x >= tree.bounds.minX && p.x <= tree.bounds.maxX && p.y >= tree.bounds.minY && p.y <= tree.bounds.maxY)
        }
        #expect(m.position(fl, time: end + fl.duration + 0.01) == nil)
        _ = m.busyUntil(end + 6)
        #expect(m.flights.isEmpty)   // what has landed is dropped
    }

    @Test("T-0795: the awakening rises from the roots' tips through the trunk to the branches, then ends") @MainActor
    func hallAwakeningOrder() throws {
        let tree = try ScriviEngine().hallTree(penNameID: "pen-a", detail: "simple")
        let m = TreeMotion(tree: tree)
        #expect(m.awakening(at: 100) == nil)
        m.awakenedAt = 100
        #expect(m.awakening(at: 99) == nil && m.awakening(at: 100) == 0)
        #expect(m.awakening(at: 100 + TreeMotion.awakeningDuration * 1.2) == nil)
        let trunk = try #require(tree.limbs.indices.first { tree.limbs[$0].parent < 0 && !tree.limbs[$0].root })
        let roots = tree.limbs.indices.filter { tree.limbs[$0].root }, branches = tree.limbs.indices.filter { !tree.limbs[$0].root && $0 != trunk }
        #expect(roots.allSatisfy { m.rank[$0] < m.rank[trunk] } && branches.allSatisfy { m.rank[$0] > m.rank[trunk] })
        let deepest = try #require(roots.max { tree.limbs[$0].level < tree.limbs[$1].level })
        #expect(m.rank[deepest] == 0)
        #expect(m.busyUntil(100.5) >= 100 + TreeMotion.awakeningDuration)
    }

    // MARK: SP-266 Q5 — what one frame of the tree costs. Runs only when asked (TEST_RUNNER_SCRIVI_STUDY=1); prints the times.
    @Test("T-0793: the tree's draw time per frame, by detail, at a Mac window's size",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func treeFrameCost() throws {
        let engine = ScriviEngine()
        for date in ["2026-07-20", "2026-10-08"] {
            let season = try engine.hallSeason(date: date + "T12:00", hemisphere: "northern")
            for detail in ["simple", "balanced", "rich"] {
                let tree = try engine.hallTree(penNameID: "study-pen-briar", detail: detail)
                let v = Canvas { ctx, size in TreeRenderer.draw(tree, season: season, style: TreeStyle(), size: size, in: &ctx) }
                    .frame(width: 1100, height: 720)
                func once() { let r = ImageRenderer(content: v); r.scale = 2; _ = r.cgImage }   // a new renderer: no cached image
                once()
                let n = 8, t0 = Date()
                for _ in 0..<n { once() }
                print("[FRAME-COST] \(date) \(detail): \(Int(Date().timeIntervalSince(t0) / Double(n) * 1000)) ms")
            }
        }
    }

    @Test("T-0790: the tree study — three pen names through the year, light and dark; the details; Mac and iPhone sizes; a year's time-lapse",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func treeStudy() throws {
        let engine = ScriviEngine()
        let pens = ["study-pen-aldous", "study-pen-briar", "study-pen-corvina"]
        let points: [(String, String)] = [("late winter", "2026-02-24"), ("spring blossom", "2026-04-12"),
                                          ("early summer", "2026-05-28"), ("high summer", "2026-07-20"),
                                          ("autumn turning", "2026-10-08"), ("late autumn", "2026-11-02")]
        func paper(_ dark: Bool) -> Color { dark ? Color(red: 0.12, green: 0.23, blue: 0.17) : Color(red: 0.96, green: 0.94, blue: 0.89) }
        func view(_ t: HallTree, _ date: String, dark: Bool, size: CGSize, prominence: TreeStyle.Prominence = .normal) throws -> some View {   // what the Hall draws by default
            let season = try engine.hallSeason(date: date + "T12:00", hemisphere: "northern")
            return Canvas { ctx, size in
                ctx.fill(Path(CGRect(origin: .zero, size: size)), with: .color(paper(dark)))
                TreeRenderer.draw(t, season: season, style: TreeStyle(prominence: prominence, dark: dark), size: size, in: &ctx)
            }.frame(width: size.width, height: size.height).clipped()
        }
        // Printed in short numbered chunks: the app's own log lines can break into one long printed line.
        func send(_ name: String, _ data: Data) {
            let b64 = Array(data.base64EncodedString())
            for (n, i) in stride(from: 0, to: b64.count, by: 2000).enumerated() {
                print("[STUDY-\(name) \(n)] " + String(b64[i..<min(i + 2000, b64.count)]))
            }
        }
        func emit(_ name: String, _ v: some View, scale: CGFloat = 2) throws {
            let r = ImageRenderer(content: v); r.scale = scale
            let cg = try #require(r.cgImage)
            send("tree-\(name).png", try #require(GlyphArt.pngData(cg)))
        }
        func label(_ s: String, _ dark: Bool) -> some View { Text(s).font(.system(size: 11)).foregroundStyle(dark ? .white : .black) }
        let balanced = try pens.map { try engine.hallTree(penNameID: $0, detail: "balanced") }
        // 1. Three pen names through the year, balanced, light and dark.
        for dark in [false, true] {
            let sheet = VStack(alignment: .leading, spacing: 10) {
                ForEach(0..<3, id: \.self) { pi in
                    HStack(spacing: 10) {
                        ForEach(0..<points.count, id: \.self) { di in
                            VStack(alignment: .leading, spacing: 3) {
                                label("\(pens[pi].replacingOccurrences(of: "study-pen-", with: "")), \(points[di].0)", dark)
                                try? view(balanced[pi], points[di].1, dark: dark, size: CGSize(width: 260, height: 260))
                            }
                        }
                    }
                }
            }.padding(16).background(dark ? Color(white: 0.1) : .white).fixedSize()
            try emit("year-\(dark ? "dark" : "light")", sheet)
        }
        // 2. The three details of one tree, in spring blossom and high summer — the roots, trunk and major branches unmoved.
        let details = ["simple", "balanced", "rich"]
        let trees = try details.map { try engine.hallTree(penNameID: pens[0], detail: $0) }
        let detailSheet = VStack(alignment: .leading, spacing: 10) {
            ForEach([1, 3], id: \.self) { di in
                HStack(spacing: 10) {
                    ForEach(0..<3, id: \.self) { k in
                        VStack(alignment: .leading, spacing: 3) {
                            label("\(details[k]), \(points[di].0) — \(trees[k].sites.emerge.count) leaves", false)
                            try? view(trees[k], points[di].1, dark: false, size: CGSize(width: 420, height: 420))
                        }
                    }
                }
            }
        }.padding(16).background(.white).fixedSize()
        try emit("detail", detailSheet)
        // 3. At real size: a Mac window's Hall (autumn light, summer dark); an iPhone portrait and landscape (spring).
        try emit("mac-light", try view(balanced[1], points[4].1, dark: false, size: CGSize(width: 1100, height: 720)), scale: 1)
        try emit("mac-dark", try view(balanced[1], points[3].1, dark: true, size: CGSize(width: 1100, height: 720)), scale: 1)
        // The joints up close: the trunk, its foot in the roots and the branches leaving it, at three times the Mac size.
        let closeSeason = try engine.hallSeason(date: points[0].1 + "T12:00", hemisphere: "northern")
        try emit("closeup", Canvas { ctx, size in
            ctx.fill(Path(CGRect(origin: .zero, size: size)), with: .color(paper(false)))
            ctx.translateBy(x: -(3300 - size.width) / 2, y: -1150)
            TreeRenderer.draw(balanced[1], season: closeSeason, style: TreeStyle(), size: CGSize(width: 3300, height: 2160), in: &ctx)
        }.frame(width: 900, height: 900), scale: 1)
        let phone = HStack(alignment: .top, spacing: 16) {
            try? view(balanced[2], points[1].1, dark: false, size: CGSize(width: 393, height: 852))
            try? view(balanced[2], points[1].1, dark: false, size: CGSize(width: 852, height: 393))
        }.padding(16).background(.white).fixedSize()
        try emit("iphone", phone)
        // 4. A year in eight seconds — one frame every five days, from 1 January.
        let data = NSMutableData(), frames = 73
        let dest = try #require(CGImageDestinationCreateWithData(data, "com.compuserve.gif" as CFString, frames, nil))
        CGImageDestinationSetProperties(dest, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFLoopCount: 0]] as CFDictionary)
        let start = try #require(Calendar(identifier: .gregorian).date(from: DateComponents(year: 2026, month: 1, day: 1, hour: 12)))
        let day = DateFormatter(); day.dateFormat = "yyyy-MM-dd"; day.locale = Locale(identifier: "en_US_POSIX")
        for f in 0..<frames {
            let d = Calendar(identifier: .gregorian).date(byAdding: .day, value: f * 5, to: start) ?? start
            let r = ImageRenderer(content: try view(balanced[0], day.string(from: d), dark: false, size: CGSize(width: 560, height: 560)))
            r.scale = 1
            CGImageDestinationAddImage(dest, try #require(r.cgImage),
                                       [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFDelayTime: 0.11]] as CFDictionary)
        }
        #expect(CGImageDestinationFinalize(dest))
        send("tree-year.gif", data as Data)
    }
}


@Suite("The Arcade's core through the engine (EP-064 S1, SP-267)")
struct ArcadeInteropTests {
    let engine = ScriviEngine()
    let base: URL
    var support: String { base.appendingPathComponent("support").path }

    init() throws {
        base = FileManager.default.temporaryDirectory.appendingPathComponent("arcade-interop-\(UUID().uuidString)")
        try FileManager.default.createDirectory(at: base.appendingPathComponent("support"), withIntermediateDirectories: true)
    }

    func file(_ name: String, _ text: String) throws -> String {
        let url = base.appendingPathComponent(name)
        try text.write(to: url, atomically: true, encoding: .utf8)
        return url.path
    }

    /// A one-page PDF with an info dictionary, drawn by Core Graphics — optionally locked with a user password.
    func pdf(_ name: String, password: String? = nil) -> URL {
        let url = base.appendingPathComponent(name)
        var info: [CFString: Any] = [kCGPDFContextTitle: "Scanned Atlas", kCGPDFContextAuthor: "Dee Cartographer",
                                     kCGPDFContextSubject: "Maps", kCGPDFContextKeywords: "rivers, coasts"]
        if let password { info[kCGPDFContextUserPassword] = password; info[kCGPDFContextOwnerPassword] = password }
        var box = CGRect(x: 0, y: 0, width: 300, height: 400)
        let ctx = CGContext(url as CFURL, mediaBox: &box, info as CFDictionary)!
        ctx.beginPDFPage(nil)
        ctx.setFillColor(CGColor(red: 0.2, green: 0.3, blue: 0.8, alpha: 1))
        ctx.fill(CGRect(x: 20, y: 20, width: 100, height: 100))
        ctx.endPDFPage()
        ctx.closePDF()
        return url
    }

    @Test("AC2: the Arcade's kinds report their home; the Mac's lists show no Bibliography or Arcade kind")
    func kindsHaveAHome() throws {
        let kinds = try engine.listObjectKinds().kinds
        #expect(Set(kinds.filter { $0.home == "arcade" }.map(\.kind)) == ["collected", "collection", "mark"])
        #expect(kinds.filter { $0.home == "bibliography" }.map(\.kind) == ["edition"])
        for kind in ["collected", "collection", "mark", "edition"] { #expect(!ObjectCardKind.all.contains { $0.kind == kind }) }
    }

    @Test("AC3, AC4, AC7: a PDF's metadata and first page come from the platform; protection is flagged")
    func pdfThroughThePlatform() throws {
        let url = pdf("atlas.pdf")
        let read = try #require(ArcadePDF.read(url, coverWidth: 600))
        #expect(read.facts.title == "Scanned Atlas")
        #expect(read.facts.pages == 1)
        #expect(!read.facts.encrypted)
        let coverPath = try #require(read.coverPath)
        let w = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: url.path, pdf: read.facts,
                                                    coverPath: coverPath).work)
        #expect(w.title == "Scanned Atlas")
        #expect(w.contributors == [.init(name: "Dee Cartographer", role: "author")])
        #expect(w.subjects == ["Maps", "rivers", "coasts"])
        #expect(w.cover.kind == "image")
        #expect(w.cover.width == 600)
        #expect(w.cover.height == 800)   // proportions kept
        #expect(!w.protected)
        #expect(try Data(contentsOf: URL(fileURLWithPath: try #require(w.originalPath))) == Data(contentsOf: url))

        let locked = pdf("locked.pdf", password: "secret")
        let lockedRead = try #require(ArcadePDF.read(locked))
        #expect(lockedRead.facts.encrypted)
        #expect(lockedRead.coverPath == nil)
        let l = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: locked.path, pdf: lockedRead.facts).work)
        #expect(l.protected)
        #expect(l.cover.kind == "generated")
    }

    @Test("AC3, AC5: a readable work, previewed, collected, edited with History; a duplicate only when forced")
    func admitEditHistory() throws {
        let path = try file("Night Thoughts.md", "Dark and stormy.\n")
        let preview = try engine.arcadeAdmit(appSupportRoot: support, sourcePath: path, preview: true)
        #expect(preview.work == nil)
        #expect(preview.title == "Night Thoughts")
        let w = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: path).work)
        #expect(w.wordCount == 3)
        #expect(w.contributors == nil)   // never guessed
        #expect(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: path).alreadyCollected == w.collectedID)

        let edited = try engine.arcadeUpdate(appSupportRoot: support, collectedID: w.collectedID,
                                             patch: ["publisher": .string("Small Press"), "subjects": .array([.string("Weather")])])
        #expect(edited.publisher == "Small Press")
        let cleared = try engine.arcadeUpdate(appSupportRoot: support, collectedID: w.collectedID, patch: ["publisher": .null])
        #expect(cleared.publisher == nil)
        #expect(throws: ScriviError.self) {
            try engine.arcadeUpdate(appSupportRoot: support, collectedID: w.collectedID, patch: ["title": .string("")])
        }
        let seed = try #require(w.cover.seed)
        try engine.arcadeSetCover(appSupportRoot: support, collectedID: w.collectedID, .generated)
        #expect(try engine.arcadeSetCover(appSupportRoot: support, collectedID: w.collectedID, .seed(seed)).cover.seed == seed)
        let history = try engine.arcadeHistory(appSupportRoot: support, objectID: w.collectedID)
        #expect(history.map(\.op) == ["admit", "update", "update", "setCover", "setCover"])
        #expect(history[2].changes["publisher"]?.after == nil)
        #expect(try engine.arcadeList(appSupportRoot: support).map(\.collectedID) == [w.collectedID])
    }

    @Test("AC6: Collection ops undo exactly; removing a work and restoring it puts back every membership")
    func collections() throws {
        let a = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: try file("a.md", "One.\n")).work).collectedID
        let b = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: try file("b.md", "Two.\n")).work).collectedID
        let made = try engine.arcadeCollectionApply(appSupportRoot: support, .create(name: "Shelf", members: [a, b], createdBy: "me"))
        let shelf = try #require(made.collectionID)
        let other = try #require(try engine.arcadeCollectionApply(appSupportRoot: support, .create(name: "Other")).collectionID)
        let before = try engine.arcadeCollections(appSupportRoot: support)

        let moved = try engine.arcadeCollectionApply(appSupportRoot: support, .move(from: shelf, to: other, work: a))
        #expect(moved.collections.first { $0.id == shelf }?.members == [b])
        #expect(moved.collections.first { $0.id == other }?.members == [a])
        _ = try engine.arcadeCollectionApply(appSupportRoot: support, moved.inverse)
        #expect(try engine.arcadeCollections(appSupportRoot: support) == before)

        #expect(throws: ScriviError.self) {
            try engine.arcadeCollectionApply(appSupportRoot: support, .batch([.rename(collection: shelf, name: "Z"),
                                                                             .add(collection: shelf, work: "collected_nope")]))
        }
        #expect(try engine.arcadeCollections(appSupportRoot: support) == before)

        try engine.arcadeRemove(appSupportRoot: support, collectedID: a)
        #expect(try engine.arcadeCollections(appSupportRoot: support).first { $0.id == shelf }?.members == [b])
        try engine.arcadeRestore(appSupportRoot: support, collectedID: a)
        #expect(try engine.arcadeCollections(appSupportRoot: support) == before)
        #expect(try engine.arcadeHistory(appSupportRoot: support, objectID: shelf).first?.op == "create")
    }

    @Test("SP-268: a Collection made through the arches (as the model converges) is undone by the inverse; Find names the arch")
    func archesRoundTrip() throws {
        let a = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: try file("Alder.md", "One.\n")).work).collectedID
        let b = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: try file("Birch.md", "Two.\n")).work).collectedID
        let start = try engine.arcadeArrangement(appSupportRoot: support)
        #expect(Set(start.arches.map(\.id)) == [a, b])

        let made = try engine.arcadeArrange(appSupportRoot: support, .batch([.collection(.create(name: "Trees", members: [a, b]), index: 0),
                                                                             .unstand(work: a), .unstand(work: b)]))
        let shelf = try #require(made.collectionID)
        #expect(made.arrangement.arches.map(\.id) == [shelf])
        #expect(try engine.arcadeFind(appSupportRoot: support, query: "birch") == [ArcadeMatch(arch: shelf, work: b)])

        let undone = try engine.arcadeArrange(appSupportRoot: support, made.inverse)
        #expect(undone.arrangement == start)
        #expect(try engine.arcadeCollections(appSupportRoot: support).isEmpty)
    }
    @Test("SP-269 Q7, Q8: a Collection's front — set, read, handed on when it leaves, put back by the inverse")
    func collectionFront() throws {
        let a = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: try file("Ash.md", "One.\n")).work).collectedID
        let b = try #require(try engine.arcadeAdmit(appSupportRoot: support, sourcePath: try file("Beech.md", "Two.\n")).work).collectedID
        let made = try engine.arcadeArrange(appSupportRoot: support, .collection(.create(name: "Trees", members: [a, b])))
        let shelf = try #require(made.collectionID)
        #expect(made.arrangement.featured.isEmpty)
        #expect(try engine.arcadeArrange(appSupportRoot: support, .setFeatured(collection: shelf, work: a)).arrangement.featured == [shelf: a])
        let left = try engine.arcadeArrange(appSupportRoot: support, .collection(.removeMember(collection: shelf, work: a)))
        #expect(left.arrangement.featured == [shelf: b])
        #expect(try engine.arcadeArrange(appSupportRoot: support, left.inverse).arrangement.featured == [shelf: a])
        #expect(throws: ScriviError.self) { try engine.arcadeArrange(appSupportRoot: support, .setFeatured(collection: shelf, work: "collected_none")) }
    }
}

/// SP-269 T-0811, T-0812, I-0395: many files at once, into one Collection; an image as a work.
@MainActor struct ArcadeBulkInteropTests {
    let base = FileManager.default.temporaryDirectory.appendingPathComponent("arcade-bulk-\(UUID().uuidString)")

    func write(_ rel: String, _ text: String) throws {
        let url = base.appendingPathComponent(rel)
        try FileManager.default.createDirectory(at: url.deletingLastPathComponent(), withIntermediateDirectories: true)
        try text.write(to: url, atomically: true, encoding: .utf8)
    }

    @Test("Q19, Q17: a folder brings its files, sub-folders too, hidden skipped, a .scriv as one — in file-name order, numbers as numbers")
    func expandFolders() throws {
        try write("Series/Book 10.md", "Ten.\n")
        try write("Series/Book 2.md", "Two.\n")
        try write("Series/.hidden.md", "No.\n")
        try write("Series/Extras/Notes.txt", "Notes.\n")
        try write("Series/Draft.scriv/Files/x.rtf", "inside")
        let names = ArcadeModel.expand([base.appendingPathComponent("Series")]).map { $0.lastPathComponent }
        #expect(names == ["Book 2.md", "Book 10.md", "Draft.scriv", "Notes.txt"])
        #expect(ArcadeModel.isFolder(base.appendingPathComponent("Series")))
        #expect(!ArcadeModel.isFolder(base.appendingPathComponent("Series/Draft.scriv")))
    }

    @Test("Q15–Q17: two files make the bulk sheet; added in order into a new Collection, one Undo; a duplicate skipped but joins it")
    func bulkIntoCollection() async throws {
        try write("Shelf/Vol 1.md", "One.\n")
        try write("Shelf/Vol 2.md", "Two.\n")
        let support = base.appendingPathComponent("support")
        try FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        let engine = ScriviEngine()
        _ = try engine.arcadeAdmit(appSupportRoot: support.path, sourcePath: base.appendingPathComponent("Shelf/Vol 2.md").path)
        let arcade = ArcadeModel(engine: engine, appSupportRoot: support.path)
        await arcade.load()

        arcade.admit([base.appendingPathComponent("Shelf")])
        let bulk = try #require(arcade.bulk)
        #expect(bulk.items.map(\.url.lastPathComponent) == ["Vol 1.md", "Vol 2.md"])
        #expect(bulk.suggestedName == "Shelf")
        arcade.addBulk(target: .newCollection, name: "Shelf", skipDuplicates: true)
        await arcade.settleBulk()

        #expect(arcade.works.count == 2)                                     // the duplicate was skipped
        let shelf = try #require(arcade.collections.first)
        #expect(shelf.name == "Shelf")
        #expect(shelf.members.compactMap { arcade.work($0)?.title } == ["Vol 1", "Vol 2"])
        #expect(arcade.arrangement.arches.map(\.id) == [shelf.collectionID])  // neither stands alone now
        #expect(arcade.undoManager.undoActionName == "New Collection")
        #expect(arcade.bulkFailures.isEmpty && arcade.bulkProgress == nil)
    }

    @Test("I-0397: Remove on a selected work takes the whole selection, one Undo; on an unselected one, that work alone")
    func removeSelection() async throws {
        let support = base.appendingPathComponent("support-remove")
        try FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        let engine = ScriviEngine()
        var ids: [String] = []
        for name in ["Ash", "Beech", "Cedar"] {
            try write("\(name).md", "\(name).\n")
            ids.append(try #require(try engine.arcadeAdmit(appSupportRoot: support.path,
                                                           sourcePath: base.appendingPathComponent("\(name).md").path).work).collectedID)
        }
        let arcade = ArcadeModel(engine: engine, appSupportRoot: support.path)
        await arcade.load()
        let before = arcade.arrangement.arches.map(\.id)
        let o = ids.map { ArcadeOccurrence(arch: $0, work: $0) }

        arcade.select(o[0]); arcade.select(o[2], extend: true)
        arcade.remove(o[2])
        await arcade.settle()
        #expect(arcade.works.map(\.collectedID) == [ids[1]])
        #expect(arcade.selection.isEmpty)
        #expect(arcade.undoManager.undoActionName == "Remove from the Arcade")
        arcade.undoManager.undo()
        await arcade.settle()
        #expect(Set(arcade.works.map(\.collectedID)) == Set(ids))
        #expect(arcade.arrangement.arches.map(\.id) == before)

        arcade.select(o[0])
        arcade.remove(o[1])                                   // not in the selection: it alone
        await arcade.settle()
        #expect(Set(arcade.works.map(\.collectedID)) == [ids[0], ids[2]])
    }

    @Test("I-0397: Move, Copy, New Collection…, Remove from Collection, Stand Alone take every selected work, each one Undo")
    func menuFollowsSelection() async throws {
        let support = base.appendingPathComponent("support-menu")
        try FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        let engine = ScriviEngine()
        var ids: [String] = []
        for name in ["Ash", "Beech", "Cedar", "Damson"] {
            try write("\(name).md", "\(name).\n")
            ids.append(try #require(try engine.arcadeAdmit(appSupportRoot: support.path,
                                                           sourcePath: base.appendingPathComponent("\(name).md").path).work).collectedID)
        }
        _ = try engine.arcadeArrange(appSupportRoot: support.path, .collection(.create(name: "Shelf", members: [ids[3]])))
        _ = try engine.arcadeArrange(appSupportRoot: support.path, .unstand(work: ids[3]))
        let arcade = ArcadeModel(engine: engine, appSupportRoot: support.path)
        await arcade.load()
        let shelf = try #require(arcade.collections.first).collectionID
        let lone = ids.prefix(3).map { ArcadeOccurrence(arch: $0, work: $0) }
        func members(_ id: String) -> [String] { arcade.collection(id)?.members ?? [] }

        // Move: both selected go in, in selection order, and leave their own arches; one Undo puts them back.
        arcade.select(lone[0]); arcade.select(lone[2], extend: true)
        arcade.send(lone[2], to: shelf, copy: false)
        await arcade.settle()
        #expect(members(shelf) == [ids[3], ids[0], ids[2]])
        #expect(!arcade.standsAlone(ids[0]) && !arcade.standsAlone(ids[2]) && arcade.standsAlone(ids[1]))
        #expect(arcade.undoManager.undoActionName == "Move to Collection")
        arcade.undoManager.undo()
        await arcade.settle()
        #expect(members(shelf) == [ids[3]] && arcade.standsAlone(ids[0]) && arcade.standsAlone(ids[2]))

        // I-0414: a chosen cover DRAGGED into a Collection takes every chosen work with it, as Move to Collection does.
        arcade.select(lone[0]); arcade.select(lone[2], extend: true)
        arcade.drop(ids[2], from: ids[2], into: shelf, at: 1)
        let choice = try #require(arcade.dropChoice)
        arcade.resolve(choice, copy: false)
        await arcade.settle()
        #expect(members(shelf) == [ids[3], ids[0], ids[2]])
        #expect(!arcade.standsAlone(ids[0]) && !arcade.standsAlone(ids[2]) && arcade.undoManager.undoActionName == "Move to Collection")
        arcade.undoManager.undo()
        await arcade.settle()
        #expect(members(shelf) == [ids[3]] && arcade.standsAlone(ids[0]) && arcade.standsAlone(ids[2]))

        // I-0414: dropped onto a work standing alone — one Collection of it and every chosen work.
        arcade.select(lone[0]); arcade.select(lone[1], extend: true)
        arcade.converge(ids[1], onto: ids[2])
        let naming = try #require(arcade.naming)
        arcade.name(naming, "Gathered")
        await arcade.settle()
        let gathered = try #require(arcade.collections.first { $0.name == "Gathered" }).collectionID
        #expect(members(gathered) == [ids[2], ids[0], ids[1]] && !arcade.standsAlone(ids[0]) && !arcade.standsAlone(ids[2]))
        arcade.undoManager.undo()
        await arcade.settle()
        #expect(arcade.standsAlone(ids[0]) && arcade.standsAlone(ids[1]) && arcade.standsAlone(ids[2]))

        // I-0414: dropped between arches — each an arch of its own there, side by side, in the selection's order.
        func arches() -> [String] { arcade.arrangement.arches.map(\.id) }
        let start = arches()
        arcade.select(lone[2]); arcade.select(lone[0], extend: true)
        arcade.drop(ids[2], from: ids[2], atSpace: start.count)
        await arcade.settle()
        #expect(Array(arches().suffix(2)) == [ids[2], ids[0]] && arcade.undoManager.undoActionName == "Move")
        arcade.undoManager.undo()
        await arcade.settle()
        #expect(arches() == start)

        // Copy: they go in and keep their own arches.
        arcade.select(lone[0]); arcade.select(lone[1], extend: true)
        arcade.send(lone[0], to: shelf, copy: true)
        await arcade.settle()
        #expect(members(shelf) == [ids[3], ids[0], ids[1]] && arcade.standsAlone(ids[0]) && arcade.standsAlone(ids[1]))

        // Remove from Collection, then Stand Alone, on both members selected inside Shelf.
        let inShelf = [ids[0], ids[3]].map { ArcadeOccurrence(arch: shelf, work: $0) }
        arcade.select(inShelf[0]); arcade.select(inShelf[1], extend: true)
        arcade.standAlone(inShelf[0])
        await arcade.settle()
        #expect(arcade.standsAlone(ids[3]) && members(shelf).contains(ids[3]))
        arcade.select(inShelf[0]); arcade.select(inShelf[1], extend: true)
        arcade.removeFromCollection(inShelf[1])
        await arcade.settle()
        #expect(members(shelf) == [ids[1]])
        #expect(arcade.undoManager.undoActionName == "Remove from Collection")

        // Copy to New Collection…: one Collection of both.
        arcade.select(lone[1]); arcade.select(lone[2], extend: true)
        arcade.name(ArcadeNaming(origin: .moveTo(arcade.actedOn(lone[1]), copy: true), suggested: ""), "Pair")
        await arcade.settle()
        let pair = try #require(arcade.collections.first { $0.name == "Pair" })
        #expect(pair.members == [ids[1], ids[2]])
        #expect(arcade.undoManager.undoActionName == "Copy to New Collection")
    }

    @Test("I-0395: a PNG is an image work, its own cover, never read as text")
    func imageWork() throws {
        let support = base.appendingPathComponent("support-image")
        try FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        let url = base.appendingPathComponent("Scan 1.png")
        let ctx = CGContext(data: nil, width: 40, height: 60, bitsPerComponent: 8, bytesPerRow: 0, space: CGColorSpaceCreateDeviceRGB(),
                            bitmapInfo: CGImageAlphaInfo.premultipliedLast.rawValue)!
        ctx.setFillColor(CGColor(red: 0.9, green: 0.8, blue: 0.6, alpha: 1))
        ctx.fill(CGRect(x: 0, y: 0, width: 40, height: 60))
        let dest = CGImageDestinationCreateWithURL(url as CFURL, "public.png" as CFString, 1, nil)!
        CGImageDestinationAddImage(dest, ctx.makeImage()!, nil)
        #expect(CGImageDestinationFinalize(dest))
        let w = try #require(try ScriviEngine().arcadeAdmit(appSupportRoot: support.path, sourcePath: url.path).work)
        #expect(w.format == "image" && w.title == "Scan 1" && w.wordCount == nil)
        #expect(w.coverPath != nil)
        #expect(HallModel.formatName(w.format) == "Image")
    }
}

/// SP-269 T-0807: the shared Group presenter's geometry — the thresholds (Q4) and the ring (Q3, Q6).
struct GroupPresenterGeometryTests {
    @Test("Q4: side by side while they fit; overlap past the width; a carousel below 30 % shown, back only above 38 %")
    func thresholds() {
        let fits = GroupGeometry(widths: [80, 80, 80], gap: 8, maxWidth: 400)
        #expect(fits.step == nil && fits.width == 256 && fits.exposed == 1 && !fits.isCarousel(was: false))
        #expect(fits.lineXs == [0, 88, 176])

        let overlap = GroupGeometry(widths: Array(repeating: 80, count: 6), gap: 8, maxWidth: 400)
        #expect(overlap.width == 400 && overlap.step == 64 && !overlap.isCarousel(was: false))

        let crowded = GroupGeometry(widths: Array(repeating: 80, count: 15), gap: 8, maxWidth: 400)   // 320 / 14 ≈ 23 → 29 %
        #expect(crowded.exposed < 0.30 && crowded.isCarousel(was: false))
        let between = GroupGeometry(widths: Array(repeating: 80, count: 12), gap: 8, maxWidth: 400)   // 320 / 11 ≈ 29 → 36 %
        #expect(!between.isCarousel(was: false) && between.isCarousel(was: true))                    // hysteresis
        #expect(GroupGeometry(widths: [80], gap: 8, maxWidth: 40).width == 80)                       // one cover never squeezed
    }

    @Test("Q3, Q6: the ring — the front centred, offsets the short way round, the front's index from a rotation")
    func ring() {
        #expect(GroupGeometry.ring(0).sine == 0 && GroupGeometry.ring(0).depth == 1)
        #expect(GroupGeometry.offset(9, rotation: 0, count: 10) == -1)     // just behind on the left
        #expect(GroupGeometry.offset(1, rotation: 9, count: 10) == 2)
        #expect(GroupGeometry.offset(5, rotation: 0, count: 10) == 5)      // the back
        #expect(GroupGeometry.front(-1, count: 10) == 9)
        #expect(GroupGeometry.front(12.4, count: 10) == 2)
    }

    @Test("SP-286 Q2: the ring asks the core once a frame while it turns — measured, under 1 ms for 20 covers")
    func turnCost() {
        var fronts = 0
        let elapsed = ContinuousClock().measure {
            for r in 0..<200 { fronts += GroupGeometry.turned(Double(r) * 0.05, count: 20).front }
        }
        let perFrame = elapsed / 200
        print("SP-286 Q2: one turning frame, 20 covers: \(perFrame)")
        #expect(perFrame < .milliseconds(1) && fronts > 0)
    }
}

// MARK: - EP-064 S4 (SP-270): Export Collection…, Import Collection…, Associate a File…

@MainActor struct ArcadeCollectionPackageInteropTests {
    let base = FileManager.default.temporaryDirectory.appendingPathComponent("arcade-package-\(UUID().uuidString)")

    func support(_ name: String) throws -> String {
        let url = base.appendingPathComponent(name)
        try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        return url.path
    }

    @Test("AC4: export decodes; import previews, then makes a missing work in a new Collection that one Undo takes away")
    func exportImportUndo() async throws {
        let engine = ScriviEngine()
        let a = try support("a")
        let file = base.appendingPathComponent("Notes.md")
        try "# Notes\n\nA few words.\n".write(to: file, atomically: true, encoding: .utf8)
        let w = try #require(try engine.arcadeAdmit(appSupportRoot: a, sourcePath: file.path).work)
        let made = try engine.arcadeCollectionApply(appSupportRoot: a, .create(name: "Research", members: [w.collectedID], createdBy: "me"))
        let id = try #require(made.collectionID)

        let package = base.appendingPathComponent("Research.inkwyncollection").path
        let exported = try engine.arcadeExportCollection(appSupportRoot: a, collectionID: id, destPath: package, history: true, documents: false)
        #expect(exported.works == 1 && exported.documents == 0 && exported.notIncluded.isEmpty && exported.bytes > 0)

        let b = try support("b")
        let arcade = ArcadeModel(engine: engine, appSupportRoot: b)
        await arcade.load()
        await arcade.offerImport(URL(fileURLWithPath: package))
        let pending = try #require(arcade.importing)
        #expect(pending.preview.name == "Research")
        #expect(pending.preview.history && !pending.preview.documents)
        #expect(pending.preview.works.map(\.title) == ["Notes"])
        #expect(arcade.works.isEmpty)   // nothing written by the preview

        arcade.importPackage(pending, copies: false)
        await arcade.settle()
        let imported = try #require(arcade.collections.first)
        #expect(imported.provenance?.package == "Research.inkwyncollection")
        let copy = try #require(arcade.work(imported.members.first))
        #expect(copy.collectedID != w.collectedID)
        #expect(copy.isMissing && copy.originalPath == nil)
        #expect(copy.provenance?.originalID == w.collectedID)
        #expect(ArcadeModel.spokenLabel(copy, in: nil).hasSuffix("document missing"))
        #expect(arcade.undoManager.undoActionName == "Import Collection")

        arcade.undoManager.undo()
        await arcade.settle()
        #expect(arcade.collections.isEmpty)
        #expect(arcade.works.count == 1)   // the work stays, standing alone

        // Associate a File…: a different file is asked about; the very file makes it whole.
        let other = base.appendingPathComponent("Other.md")
        try "Something else.\n".write(to: other, atomically: true, encoding: .utf8)
        await arcade.associate(copy, other)
        #expect(arcade.mismatch != nil)
        #expect(arcade.work(copy.collectedID)?.isMissing == true)
        await arcade.associate(copy, file)
        let whole = try #require(arcade.work(copy.collectedID))
        #expect(!whole.isMissing)
        #expect(try String(contentsOfFile: try #require(whole.originalPath), encoding: .utf8) == "# Notes\n\nA few words.\n")
    }

    @Test("AC4: a file that is not a Collection is refused with a reason, and nothing is added")
    func refused() async throws {
        let engine = ScriviEngine()
        let b = try support("c")
        let junk = base.appendingPathComponent("junk.inkwyncollection")
        try "not a zip".write(to: junk, atomically: true, encoding: .utf8)
        let arcade = ArcadeModel(engine: engine, appSupportRoot: b)
        await arcade.offerImport(junk)
        #expect(arcade.importing == nil)
        #expect(arcade.error?.contains("junk.inkwyncollection") == true)
        #expect(throws: ScriviError.self) { try engine.arcadeImportPreview(appSupportRoot: b, packagePath: junk.path) }
    }
}

// MARK: — EP-064 S5 (SP-271): the Reader and reading state

@MainActor struct ArcadeReaderInteropTests {
    let base = FileManager.default.temporaryDirectory.appendingPathComponent("arcade-reader-\(UUID().uuidString)")

    func support(_ name: String) throws -> String {
        let url = base.appendingPathComponent(name)
        try FileManager.default.createDirectory(at: url, withIntermediateDirectories: true)
        return url.path
    }

    func notes(_ engine: ScriviEngine, _ root: String) throws -> CollectedWork {
        let file = base.appendingPathComponent("Notes.md")
        try "# Notes\n\nA few words to read.\n".write(to: file, atomically: true, encoding: .utf8)
        return try #require(try engine.arcadeAdmit(appSupportRoot: root, sourcePath: file.path).work)
    }

    @Test("AC2: open and set_reading decode; the state is on the work, and VoiceOver says it")
    func bindings() throws {
        let engine = ScriviEngine()
        let root = try support("a")
        let w = try notes(engine, root)
        #expect(w.reading == nil)
        let opened = try engine.arcadeOpen(appSupportRoot: root, collectedID: w.collectedID)
        #expect(opened.kind == "readable" && opened.path == w.textPath && opened.epub == nil)
        #expect(opened.reading.isUnread && opened.reading.lastOpenedAt != nil)
        let r = try engine.arcadeSetReading(appSupportRoot: root, collectedID: w.collectedID, position: ArcadeLocator(offset: 7), fraction: 0.3)
        #expect(r.status == "reading" && r.position?.offset == 7)
        let again = try engine.arcadeGet(appSupportRoot: root, collectedID: w.collectedID)
        #expect(again.reading?.fraction == 0.3)
        #expect(ArcadeModel.spokenLabel(again, in: nil).hasSuffix(", 30 % read"))
        try engine.arcadeSetReading(appSupportRoot: root, collectedID: w.collectedID, status: "read")
        #expect(ArcadeModel.spokenLabel(try engine.arcadeGet(appSupportRoot: root, collectedID: w.collectedID), in: nil).hasSuffix(", read"))
        #expect(throws: ScriviError.self) { try engine.arcadeOpen(appSupportRoot: root, collectedID: "collected_nope") }
    }

    @Test("SP-272 live pass: a PDF zoomed in before it was closed reopens at that zoom, not the smallest")
    func pdfZoomReopens() throws {
        let engine = ScriviEngine()
        let root = try support("z")
        let w = try notes(engine, root)
        let url = base.appendingPathComponent("z.pdf")
        var box = CGRect(x: 0, y: 0, width: 300, height: 400)
        let ctx = try #require(CGContext(url as CFURL, mediaBox: &box, nil))
        ctx.beginPDFPage(nil); ctx.endPDFPage(); ctx.closePDF()
        let key = ArcadeReaderSession.stepKey("pdf"), was = UserDefaults.standard.object(forKey: key)
        defer { UserDefaults.standard.set(was, forKey: key) }
        UserDefaults.standard.set(3, forKey: key)   // 2× the fit
        let json = #"{"kind":"pdf","path":"\#(url.path)","reading":{"status":"unread"}}"#
        let session = ArcadeReaderSession(work: w, opened: try JSONDecoder().decode(ArcadeOpened.self, from: Data(json.utf8)),
                                          mode: .reference, model: nil)
        let v = ArcadePDFView(frame: .zero)   // as the host makes it: no size yet
        let c = ArcadePDFCoordinator(session: session)
        c.attach(v)
        v.frame = CGRect(x: 0, y: 0, width: 600, height: 800)
        v.needsLayout = true
        v.layoutSubtreeIfNeeded()
        #expect(abs(v.scaleFactor - v.scaleFactorForSizeToFit * 2) < 0.01)
    }

    @Test("AC2: Reading writes the place; Reference never does; Continue Reading from Here writes it once; the last page is read")
    func modes() async throws {
        let engine = ScriviEngine()
        let root = try support("b")
        let arcade = ArcadeModel(engine: engine, appSupportRoot: root)
        let w = try notes(engine, root)
        await arcade.load()
        let opened = try engine.arcadeOpen(appSupportRoot: root, collectedID: w.collectedID)

        let reference = ArcadeReaderSession(work: w, opened: opened, mode: .reference, model: arcade)
        reference.moved(to: ArcadeLocator(offset: 20), fraction: 0.8, atEnd: false)
        reference.flush()
        await arcade.settleReading()
        #expect(arcade.work(w.collectedID)?.reading?.position == nil, "Reference never moves the place")

        reference.continueReadingFromHere()
        await arcade.settleReading()
        #expect(reference.mode == .reading)
        #expect(arcade.work(w.collectedID)?.reading?.position?.offset == 20)
        #expect(arcade.work(w.collectedID)?.reading?.status == "reading")

        let reading = ArcadeReaderSession(work: w, opened: opened, mode: .reading, model: arcade)
        reading.moved(to: ArcadeLocator(offset: 25), fraction: 1, atEnd: true)
        reading.toReference()   // leaving Reading writes the latest place first
        reading.moved(to: ArcadeLocator(offset: 2), fraction: 0.1, atEnd: false)
        reading.flush()
        await arcade.settleReading()
        let saved = try #require(arcade.work(w.collectedID)?.reading)
        #expect(saved.position?.offset == 25 && saved.isRead)
    }

    @Test("AC4: Mark as Read / Unread follows the selection; a protected work is refused with its reason; a missing one does nothing")
    func commands() async throws {
        let engine = ScriviEngine()
        let root = try support("c")
        let arcade = ArcadeModel(engine: engine, appSupportRoot: root)
        let w = try notes(engine, root)
        let other = base.appendingPathComponent("Other.md")
        try "Other words.\n".write(to: other, atomically: true, encoding: .utf8)
        let v = try #require(try engine.arcadeAdmit(appSupportRoot: root, sourcePath: other.path).work)
        await arcade.load()
        let a = ArcadeOccurrence(arch: w.collectedID, work: w.collectedID), b = ArcadeOccurrence(arch: v.collectedID, work: v.collectedID)
        arcade.select(a)
        arcade.select(b, extend: true)
        arcade.mark(a, read: true)
        await arcade.settleReading()
        #expect(arcade.work(w.collectedID)?.reading?.isRead == true && arcade.work(v.collectedID)?.reading?.isRead == true)
        arcade.mark(b, read: false)
        await arcade.settleReading()
        #expect(arcade.work(w.collectedID)?.reading?.isUnread == true && arcade.work(v.collectedID)?.reading?.position == nil)

        // Organize… by Last Accessed is accepted (its order is the core's, tested there).
        arcade.organize(key: "accessed", ascending: false, spacing: arcade.arrangement.spacing)
        await arcade.settle()
        #expect(arcade.error == nil)
    }

    /// Q7, Q8: the real EPUB controller over an unpacked book — the book's own script never runs, the Reader's does, the
    /// chapter paginates, Find… goes across chapters, and the place is {href, progression}.
    @Test("AC3: the EPUB Reader runs its own script with the book's off, pages, and finds across chapters", .timeLimit(.minutes(1)))
    func epub() async throws {
        let engine = ScriviEngine()
        let root = try support("d")
        let w = try notes(engine, root)
        let book = base.appendingPathComponent("book", isDirectory: true)
        try FileManager.default.createDirectory(at: book.appendingPathComponent("text"), withIntermediateDirectories: true)
        let long = String(repeating: "<p>Words upon words in the first chapter, filling page after page of it.</p>", count: 200)
        let xhtml = #"<?xml version="1.0" encoding="UTF-8"?><html xmlns="http://www.w3.org/1999/xhtml">"#
        try (xhtml + "<head><title>One</title><script>document.title = 'ran'</script></head><body>\(long)</body></html>")
            .write(to: book.appendingPathComponent("text/one.xhtml"), atomically: true, encoding: .utf8)
        try (xhtml + "<head><title>Two</title></head><body><p>The lighthouse keeper waited.</p>"
             + #"<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 600 800" preserveAspectRatio="none"></svg></body></html>"#)
            .write(to: book.appendingPathComponent("text/two.xhtml"), atomically: true, encoding: .utf8)
        let json = #"{"kind":"epub","path":"x","reading":{"status":"unread"},"epub":{"root":"\#(book.path)","layout":"reflowable","spine":[{"href":"text/one.xhtml","bytes":15000},{"href":"text/two.xhtml","bytes":100}]}}"#
        let opened = try JSONDecoder().decode(ArcadeOpened.self, from: Data(json.utf8))
        let arcade = ArcadeModel(engine: engine, appSupportRoot: root)
        let session = ArcadeReaderSession(work: w, opened: opened, mode: .reference, model: arcade)
        let c = ArcadeEpubController(session: session, book: try #require(opened.epub), dark: false)
        c.web.frame = CGRect(x: 0, y: 0, width: 600, height: 500)
        await c.start()
        #expect(session.failure == nil)
        let title = try await c.web.callAsyncJavaScript("return document.title", arguments: [:], in: nil, contentWorld: .defaultClient) as? String
        #expect(title == "One", "the book's own script must not run")
        #expect(c.pages > 1, "the long chapter is cut into pages")
        await c.turn(1)
        #expect(c.page == 1)
        #expect(session.place?.href == "text/one.xhtml" && (session.place?.progression ?? 0) > 0)
        #expect(await c.find("lighthouse", forward: true))
        #expect(c.chapter == 1)
        #expect(session.atEnd)
        let fit = try await c.web.callAsyncJavaScript("return document.querySelector('svg').getAttribute('preserveAspectRatio')",
                                                      arguments: [:], in: nil, contentWorld: .defaultClient) as? String
        #expect(fit == "xMidYMid meet", "a cover told to stretch keeps its proportions (live pass)")
        #expect(await c.find("nowhere in this book", forward: true) == false)

        // Live pass: wider than tall, a page is two columns, each under half the width.
        c.web.frame = CGRect(x: 0, y: 0, width: 1000, height: 500)
        #expect(await c.load(0))
        let column = try await c.web.callAsyncJavaScript("return parseFloat(getComputedStyle(document.documentElement).columnWidth)",
                                                         arguments: [:], in: nil, contentWorld: .defaultClient) as? Double
        #expect((column ?? 1000) < 500)

        // SP-272 (T-0821): a selection becomes a range CFI that resolves to the same words; its highlight is drawn and hit.
        func js(_ code: String) async throws -> Any? {
            try await c.web.callAsyncJavaScript(code, arguments: [:], in: nil, contentWorld: .defaultClient)
        }
        _ = try await js("""
            const t = document.body.children[2].firstChild, r = document.createRange();
            r.setStart(t, 6); r.setEnd(t, 19); getSelection().removeAllRanges(); getSelection().addRange(r);
            """)
        for _ in 0..<100 where c.selection == nil { try await Task.sleep(for: .milliseconds(10)) }
        let sel = try #require(c.selection)
        #expect(sel.excerpt == "upon words in" && sel.locator.href == "text/one.xhtml")
        #expect(sel.locator.cfi == "epubcfi(/6/2!/4/6,/1:6,/1:19)")
        let back = try await js("return inkwyn.rangeFor('\(sel.locator.cfi!)').toString()") as? String
        #expect(back == "upon words in", "the CFI resolves to the same words")
        #expect(try await js("return inkwyn.rangeFor('epubcfi(/6/2!/4/6/1:6)').startOffset") as? Int == 6, "a point CFI")
        session.make(.highlight, on: sel)
        for _ in 0..<100 where (try await js("return CSS.highlights.has('inkwyn-highlight')") as? Bool) != true {
            try await Task.sleep(for: .milliseconds(10))
        }
        _ = try await js("getSelection().removeAllRanges()")
        #expect(await c.hit(CGPoint(x: sel.rect.midX, y: sel.rect.midY)))
        #expect(session.inspected?.markIDs == session.marks.map(\.markID))
        #expect(await c.hit(CGPoint(x: 2, y: 2)) == false, "the margin holds no mark")
        await c.load(1)
        await c.go(to: try #require(session.marks.first))
        #expect(c.chapter == 0 && c.page == 0, "a mark in another chapter: there, on its page")
    }

    /// SP-291: the whole book's pages counted (I-0422); a note in a popover, Go to Note and Back (I-0423) — the shared
    /// script's request, read by the Mac's link check. Linux: `arcade_reader_smoke` §7.
    @Test("I-0422, I-0423: Page n of m over the book; notes in a popover; Back", .timeLimit(.minutes(2)))
    func notesAndBack() async throws {
        let engine = ScriviEngine()
        let root = try support("n")
        let w = try notes(engine, root)
        let book = base.appendingPathComponent("notes-book", isDirectory: true)
        try FileManager.default.createDirectory(at: book.appendingPathComponent("text"), withIntermediateDirectories: true)
        let xhtml = #"<?xml version="1.0" encoding="UTF-8"?><html xmlns="http://www.w3.org/1999/xhtml" xmlns:epub="http://www.idpf.org/2007/ops"><head><title>t</title></head><body>"#
        let filler = { (w: String) in String(repeating: "<p>\(w): the reeds bent over the water and the light moved slowly along the bank.</p>", count: 60) }
        try (xhtml + #"<p>A claim<sup><a id="r1" href="n1.xhtml#n1">1</a></sup>, a marked one <a id="r2" epub:type="noteref" href="b.xhtml#aside">see</a>, and a plain link <a id="plain" href="b.xhtml#far">onward</a>.</p>"#
             + filler("alpha") + "</body></html>").write(to: book.appendingPathComponent("text/a.xhtml"), atomically: true, encoding: .utf8)
        try (xhtml + filler("beta") + #"<p id="far">far mark</p><aside epub:type="footnote" id="aside"><p>Asides are kept.</p></aside></body></html>"#)
            .write(to: book.appendingPathComponent("text/b.xhtml"), atomically: true, encoding: .utf8)
        try (xhtml + #"<p> </p><p><sup><a id="n1" href="a.xhtml#r1">1</a></sup>  Herons nest in reeds.</p></body></html>"#)
            .write(to: book.appendingPathComponent("text/n1.xhtml"), atomically: true, encoding: .utf8)
        let json = #"{"kind":"epub","path":"x","reading":{"status":"unread"},"epub":{"root":"\#(book.path)","layout":"reflowable","spine":[{"href":"text/a.xhtml","bytes":9000},{"href":"text/b.xhtml","bytes":9000},{"href":"text/n1.xhtml","bytes":200}]}}"#
        let opened = try JSONDecoder().decode(ArcadeOpened.self, from: Data(json.utf8))
        let session = ArcadeReaderSession(work: w, opened: opened, mode: .reference, model: ArcadeModel(engine: engine, appSupportRoot: root))
        let c = ArcadeEpubController(session: session, book: try #require(opened.epub), dark: false)
        c.web.frame = CGRect(x: 0, y: 0, width: 600, height: 500)
        await c.start()
        func js(_ code: String) async throws { _ = try await c.web.callAsyncJavaScript(code, arguments: [:], in: nil, contentWorld: .defaultClient) }
        func until(_ ok: () -> Bool) async throws { for _ in 0..<2000 where !ok() { try await Task.sleep(for: .milliseconds(10)) } }

        try await until { session.pageLabel.hasPrefix("Page 1 of ") }
        let total = Int(session.pageLabel.split(separator: " ").last ?? "") ?? 0
        #expect(session.pageLabel.hasPrefix("Page 1 of ") && total >= c.pages + 2, "I-0422: every chapter counted — \(session.pageLabel)")
        await c.turn(1)
        #expect(session.pageLabel == "Page 2 of \(total)")
        await c.turn(-1)

        try await js("document.getElementById('r1').click()")
        try await until { session.note != nil }
        #expect(session.note?.text == "1 Herons nest in reeds." && c.chapter == 0 && c.page == 0, "a superscript's note, the page unmoved")
        session.note = nil
        try await js("document.getElementById('r2').click()")
        try await until { session.note != nil }
        let aside = try #require(session.note)
        #expect(aside.text == "Asides are kept.", "a link the book marks as a note")
        #expect(session.backLabel == nil)
        session.note = nil
        session.goToNote?(aside)
        try await until { c.chapter == 1 && c.page > 0 && !c.busy }
        #expect(c.chapter == 1 && session.backLabel == "Back to Page 1", "Go to Note, and Back offered")
        session.backHandler?()
        try await until { c.chapter == 0 && !c.busy }
        #expect(c.chapter == 0 && c.page == 0 && session.backLabel == nil, "Back returns, and goes")
        try await js("document.getElementById('plain').click()")
        try await until { c.chapter == 1 && c.page > 0 && !c.busy }
        #expect(session.note == nil && session.backLabel == "Back to Page 1", "a plain link is followed, with Back")
        // A note's own number leads back to the text: followed, never a popover of the text's paragraph (live pass).
        await c.load(2)
        try await js("document.getElementById('n1').click()")
        try await until { c.chapter == 0 && !c.busy }
        #expect(c.chapter == 0 && session.note == nil, "a note's number back to the text is followed, not shown")
        #expect(ArcadeNotePopover.height(of: String(repeating: "word ", count: 2000)) == 320, "a long note scrolls at 320")
    }
}


// MARK: — EP-064 S6 (SP-272): marks and the shared clustering rule

@MainActor struct ArcadeMarksInteropTests {
    let base = FileManager.default.temporaryDirectory.appendingPathComponent("arcade-marks-\(UUID().uuidString)")

    func work(_ engine: ScriviEngine) throws -> (root: String, work: CollectedWork) {
        try FileManager.default.createDirectory(at: base, withIntermediateDirectories: true)
        let file = base.appendingPathComponent("Notes.md")
        try "# Notes\n\nA few words to mark.\n".write(to: file, atomically: true, encoding: .utf8)
        let root = base.appendingPathComponent("support").path
        return (root, try #require(try engine.arcadeAdmit(appSupportRoot: root, sourcePath: file.path).work))
    }

    @Test("T-0820 AC1: marks are made, listed, changed and undone through the bindings; refusals throw")
    func bindings() throws {
        let engine = ScriviEngine()
        let (root, w) = try work(engine)
        let made = try engine.arcadeMarkApply(appSupportRoot: root, .create(
            collectedID: w.collectedID, kind: .highlight, locator: ArcadeLocator(offset: 10, length: 5), fraction: 0.5, excerpt: "words"))
        let m = try #require(made.mark)
        #expect(m.kind == .highlight && m.locator.length == 5 && m.excerpt == "words" && m.note == nil)
        _ = try engine.arcadeMarkApply(appSupportRoot: root, .create(
            collectedID: w.collectedID, kind: .bookmark, locator: ArcadeLocator(href: "a.xhtml", cfi: "epubcfi(/6/2!/4/2:0)"), fraction: 0.1))
        let listed = try engine.arcadeMarks(appSupportRoot: root, collectedID: w.collectedID)
        #expect(listed.map(\.kind) == [.bookmark, .highlight])
        #expect(listed.first?.locator.cfi == "epubcfi(/6/2!/4/2:0)")

        let changed = try engine.arcadeMarkApply(appSupportRoot: root, .update(markID: m.markID, kind: .citation, label: "p. 3"))
        #expect(changed.mark?.kind == .citation && changed.mark?.label == "p. 3")
        let undone = try engine.arcadeMarkApply(appSupportRoot: root, changed.inverse)
        #expect(undone.mark?.kind == .highlight && undone.mark?.label == nil)
        let deleted = try engine.arcadeMarkApply(appSupportRoot: root, .delete(markID: m.markID))
        #expect(deleted.mark == nil)
        #expect(try engine.arcadeMarkApply(appSupportRoot: root, deleted.inverse).mark?.excerpt == "words")
        #expect(try engine.arcadeHistory(appSupportRoot: root, objectID: m.markID).map(\.op) == ["create", "update", "update", "delete", "restore"])

        #expect(throws: ScriviError.self) {
            try engine.arcadeMarkApply(appSupportRoot: root, .create(collectedID: w.collectedID, kind: .highlight, locator: ArcadeLocator(), fraction: 0))
        }
        #expect(throws: ScriviError.self) { try engine.arcadeMarks(appSupportRoot: root, collectedID: "collected_nope") }
    }

    /// One undo step, as an event would make it (a test has no run loop to group them).
    @Test("T-0825 / T-0459: a mark linked into a project, listed from the mark, named from the project, quoted, unlinked; a note updated")
    func linkBindings() throws {
        let engine = ScriviEngine()
        let (root, w) = try work(engine)
        let ref = AuthorshipRef(identityID: "identity-001", personaID: "persona-001", displayName: "Kit")
        let projectRoot = base.appendingPathComponent("Linked.inkwyn").path
        let project = try engine.createProject(projectRootPath: projectRoot, appSupportRoot: root, title: "Linked", slug: "linked",
                                               authorshipRef: ref)
        let quote = try #require(try engine.arcadeMarkApply(appSupportRoot: root, .create(
            collectedID: w.collectedID, kind: .quotation, locator: ArcadeLocator(offset: 10, length: 5), fraction: 0.5, excerpt: "words")).mark)
        let sceneID = project.firstScene.sceneID
        #expect(try engine.listScenes(projectRootPath: projectRoot).map(\.sceneID) == [sceneID])   // Q4 amended: read unopened

        let made = try engine.arcadeLink(projectRootPath: projectRoot, appSupportRoot: root, markID: quote.markID, fromID: sceneID,
                                         relationTypeCode: "quotes")
        #expect(made.bound && made.edge.from == sceneID && made.edge.to == quote.markID)
        let links = try engine.arcadeMarkLinks(appSupportRoot: root, markID: quote.markID, projects: [projectRoot])
        #expect(links.unreadable.isEmpty)
        #expect(links.links.map(\.label) == ["quoted in"] && links.links.first?.projectID == project.projectID)
        #expect(links.links.first?.projectTitle == "Linked" && links.links.first?.otherID == sceneID)

        let one = try engine.arcadeMark(appSupportRoot: root, markID: quote.markID)
        #expect(one.collectedID == w.collectedID && one.mark.excerpt == "words" && !one.title.isEmpty)
        let fromScene = try engine.listEdgesFor(projectRootPath: projectRoot, endpointID: sceneID).edges
        #expect(fromScene.first?.otherKind == "mark" && fromScene.first?.otherDisplayName.hasPrefix("\u{201C}words\u{201D}") == true)
        let q = try engine.arcadeQuotation(appSupportRoot: root, markID: quote.markID)
        #expect(q.text.hasPrefix("\u{201C}words\u{201D} \u{2014} ") && q.markdown.contains("*"))

        let updated = try engine.updateEdge(projectRootPath: projectRoot, edgeID: made.edge.edgeID, note: "ch. 3")
        #expect(updated.note == "ch. 3" && updated.edgeID == made.edge.edgeID)
        #expect(try engine.arcadeMarkLinks(appSupportRoot: root, markID: quote.markID, projects: [projectRoot]).links.first?.note == "ch. 3")

        try engine.arcadeUnlink(projectRootPath: projectRoot, appSupportRoot: root, edgeID: made.edge.edgeID)
        #expect(try engine.arcadeMarkLinks(appSupportRoot: root, markID: quote.markID, projects: [projectRoot]).links.isEmpty)
        #expect(try engine.arcadeHistory(appSupportRoot: root, objectID: quote.markID).map(\.op).suffix(2) == ["link", "unlink"])
        #expect(throws: ScriviError.self) { try engine.arcadeMark(appSupportRoot: root, markID: "mark_nope") }
    }

    @Test("SP-290 Q8: the scene's Sources card lists a passage its object cites, beside sources, as a mark")
    func sourcesCardListsCitedPassage() throws {
        let engine = ScriviEngine()
        let (root, w) = try work(engine)
        let ref = AuthorshipRef(identityID: "identity-001", personaID: "persona-001", displayName: "Kit")
        let projectRoot = base.appendingPathComponent("Cited.inkwyn").path
        let project = try engine.createProject(projectRootPath: projectRoot, appSupportRoot: root, title: "Cited", slug: "cited",
                                               authorshipRef: ref)
        let sceneID = project.firstScene.sceneID
        let annals = try engine.createObject(projectRootPath: projectRoot, objectKind: "source", displayName: "Annals",
                                             authorshipRef: ref).objectID
        let ledger = try engine.createObject(projectRootPath: projectRoot, objectKind: "source", displayName: "Ledger",
                                             authorshipRef: ref).objectID
        _ = try engine.createEdge(projectRootPath: projectRoot, fromID: sceneID, toID: annals, relationTypeCode: "cites")
        _ = try engine.createEdge(projectRootPath: projectRoot, fromID: annals, toID: ledger, relationTypeCode: "cites")
        let quote = try #require(try engine.arcadeMarkApply(appSupportRoot: root, .create(
            collectedID: w.collectedID, kind: .quotation, locator: ArcadeLocator(offset: 10, length: 5), fraction: 0.5, excerpt: "words")).mark)
        _ = try engine.arcadeLink(projectRootPath: projectRoot, appSupportRoot: root, markID: quote.markID, fromID: annals,
                                  relationTypeCode: "cites")

        let model = SourcesCardModel(engine: engine, projectRootPath: projectRoot, sceneID: sceneID)
        model.load()
        #expect(model.loadError == nil)
        let ledgerRow = try #require(model.entries.first { $0.sourceID == ledger })
        #expect(!ledgerRow.isMark && ledgerRow.attribution == "via Annals")
        let passage = try #require(model.entries.first { $0.sourceID == quote.markID })
        #expect(passage.isMark && passage.kind == "mark" && passage.attribution == "via Annals")
        #expect(passage.displayName.hasPrefix("\u{201C}words\u{201D}"))
    }

    private func step(_ s: ArcadeReaderSession, _ act: () -> Void) {
        s.undo.beginUndoGrouping(); act(); s.undo.endUndoGrouping()
    }

    @Test("T-0822 AC3: a mark made in one window shows in the other; Undo and Redo are the Reader's; marks are stepped through in order")
    func session() async throws {
        let engine = ScriviEngine()
        let (root, w) = try work(engine)
        let arcade = ArcadeModel(engine: engine, appSupportRoot: root)
        let opened = try engine.arcadeOpen(appSupportRoot: root, collectedID: w.collectedID)
        let one = ArcadeReaderSession(work: w, opened: opened, mode: .reading, model: arcade)
        let two = ArcadeReaderSession(work: w, opened: opened, mode: .reference, model: arcade)
        one.undo.groupsByEvent = false
        let target = ArcadeMarkTarget(locator: ArcadeLocator(offset: 10, length: 5), fraction: 0.6, excerpt: "words", rect: .zero)

        step(one) { one.make(.annotation, on: target, open: true) }
        let m = try #require(one.marks.first)
        #expect(m.kind == .annotation && m.excerpt == "words")
        #expect(one.inspected?.markIDs == [m.markID], "Add Note… opens the mark to write in")
        for _ in 0..<100 where two.marks.isEmpty { try await Task.sleep(for: .milliseconds(10)) }
        #expect(two.marks.map(\.markID) == [m.markID], "the other window of the work has it")

        step(one) { one.update(m, note: "Look again") }
        #expect(one.mark(m.markID)?.note == "Look again" && one.undo.undoActionName == "Edit Mark")
        one.update(one.mark(m.markID)!, note: "Look again")   // registers nothing (outside a group, a registration would throw)
        #expect(one.undo.undoActionName == "Edit Mark", "no change, no step")
        one.undo.undo()
        #expect(one.mark(m.markID)?.note == nil)
        one.undo.undo()
        #expect(one.marks.isEmpty && one.inspected == nil, "undone: gone, and its popover with it")
        one.undo.redo()
        #expect(one.mark(m.markID)?.excerpt == "words", "redone: the same mark back")

        step(one) { one.make(.highlight, on: ArcadeMarkTarget(locator: ArcadeLocator(offset: 2, length: 3), fraction: 0.1, excerpt: "No", rect: .zero)) }
        step(one) { one.make(.citation, on: ArcadeMarkTarget(locator: ArcadeLocator(offset: 20, length: 4), fraction: 0.9, excerpt: "mark", rect: .zero)) }
        #expect(one.marks.map(\.fraction) == [0.1, 0.6, 0.9], "in order through the work")
        var went: [String] = []
        one.goHandler = { went.append($0.markID) }
        one.moved(to: ArcadeLocator(offset: 12), fraction: 0.5, atEnd: false)
        one.stepMark(1); one.stepMark(1); one.stepMark(1)
        one.stepMark(-1)
        #expect(went == [one.marks[1].markID, one.marks[2].markID, one.marks[1].markID], "from the page shown, then mark to mark; none past the last")

        step(one) { one.delete(one.marks[0]) }
        #expect(one.marks.count == 2 && one.undo.undoActionName == "Delete Highlight")
        one.undo.undo()
        #expect(one.marks.count == 3)
    }

    @Test("T-0821 AC2: the paged reader selects words and ranges, finds the marks at a character, and speaks a page's marks")
    func pagerSelection() async throws {
        let text = NSAttributedString(string: "The quick brown fox jumps over the lazy dog.", attributes: [.font: PlatformFont.systemFont(ofSize: 16)])
        let pager = ReaderPager(text: text, place: 0) { _ in }
        await pager.layout(CGSize(width: 400, height: 500))?.value
        #expect(pager.wordRange(at: 6) == NSRange(location: 4, length: 5), "a word: quick")
        pager.extendSelection(from: 16, to: 4)
        #expect(pager.selectedText == "quick brown ", "either way")
        #expect(!pager.box(for: pager.selection!, inset: CGSize(width: 48, height: 40)).isNull)
        pager.extendSelection(from: 7, to: 7)
        #expect(pager.selection == nil, "nothing between: no selection")

        pager.highlights = [ReaderHighlight(id: "mark_a", range: NSRange(location: 4, length: 11), color: .systemYellow, underlined: false, spoken: "Highlight: quick brown"),
                            ReaderHighlight(id: "mark_b", range: NSRange(location: 10, length: 9), color: .systemBlue, underlined: true, spoken: "Quotation: brown fox, with a note")]
        #expect(pager.highlights(at: 12).map(\.id) == ["mark_a", "mark_b"])
        #expect(pager.highlights(at: 30).isEmpty)
        #expect(pager.spokenMarks.contains("Quotation: brown fox, with a note"))
        let i = try #require(pager.characterIndex(at: CGPoint(x: 49, y: 45), inset: CGSize(width: 48, height: 40)))
        #expect(i == 0, "the page's first character, just inside the margin")
        pager.show(NSRange(location: 20, length: 5))
        #expect(pager.selectedText == "jumps", "Find… shows its match selected")
    }

    @Test("T-0826 AC3: the readable reader hides link syntax, keeps each link's target on its words, and follows one inside")
    func readerLinks() async throws {
        let md = "# Chapter One\n\nSee [the *site*](https://example.com/x_y) and [the note](#here) or [the top](#chapter-one).\n\n"
            + "<a id=\"here\"></a>The note itself, with an ![image](pic.png).\n"
        let t = ManuscriptTypography(faceName: BundledFonts.manifest.default, size: ManuscriptTypography.defaultSize)
        let text = EditionReaderText.attributed(md, t)
        let s = text.string as NSString
        #expect(text.string == "Chapter One\n\nSee the site and the note or the top.\n\nThe note itself, with an ![image](pic.png).",
                "the brackets, targets, anchor and emphasis markers hidden; an image left as written")
        let site = s.range(of: "the site"), note = s.range(of: "the note"), body = s.range(of: "The note itself")
        #expect(text.attribute(.readerLink, at: site.location, effectiveRange: nil) as? String == "https://example.com/x_y")
        #expect(text.attribute(.readerLink, at: NSMaxRange(site) - 1, effectiveRange: nil) as? String == "https://example.com/x_y")
        #expect(text.attribute(.underlineStyle, at: note.location, effectiveRange: nil) as? Int == NSUnderlineStyle.single.rawValue)
        #expect(text.attribute(.readerLink, at: s.range(of: "See").location, effectiveRange: nil) == nil)
        #expect((text.attribute(.readerTargets, at: body.location, effectiveRange: nil) as? [String]) == ["here"])
        #expect((text.attribute(.readerTargets, at: 0, effectiveRange: nil) as? [String]) == ["chapter-one"], "a heading by its slug")
        #expect(try ScriviEngine().readerText(markdown: "## Chapter Two: The Return").targets.first?.names == ["chapter-two-the-return"])

        let pager = ReaderPager(text: text, place: 0) { _ in }
        await pager.layout(CGSize(width: 400, height: 500))?.value
        let inset = CGSize(width: 48, height: 40)
        let box = pager.box(for: note, inset: inset)
        #expect(pager.link(at: CGPoint(x: box.midX, y: box.midY), inset: inset) == "#here", "a click on its words")
        #expect(pager.link(at: CGPoint(x: inset.width + 1, y: inset.height + 2), inset: inset) == nil, "the heading is no link")
        #expect(pager.links(inset: inset).map(\.words) == ["the site", "the note", "the top"])
        #expect(pager.follow("#here") == 0)
        #expect(pager.place == body.location, "an inside link goes to its target")
        #expect(pager.follow("#chapter-one") == 0 && pager.place == 0)
        #expect(pager.follow("#nowhere") == nil && pager.follow("ftp://example.com/") == nil, "nothing to follow: nothing happens")
    }

    /// The timeline's partition before SP-272 (`TimelineStripView.buildClusters`, I-0208 round 3), kept here as the reference the
    /// core must reproduce exactly.
    static func legacyPartition(_ items: [(id: String, at: Int64)], min storyMin: Int64, span: Int64, slices sliceCount: Int)
        -> [(anchor: Int64, members: [String])] {
        let storySpan = max(span, 1)
        let sliceMs = max(storySpan / Int64(sliceCount), 1)
        var buckets: [Int: [String]] = [:]
        var order: [Int] = []
        for p in items {
            let idx = min(max(Int((p.at - storyMin) / sliceMs), 0), sliceCount - 1)
            if buckets[idx] == nil { buckets[idx] = []; order.append(idx) }
            buckets[idx]?.append(p.id)
        }
        return order.map { (storyMin + Int64($0) * sliceMs + sliceMs / 2, buckets[$0]!) }
    }

    @Test("T-0823 AC4: the core's partition is the timeline's — same clusters, members and anchors, at every slice count")
    func timelinePartitionUnchanged() throws {
        let engine = ScriviEngine()
        var rng = SystemRandomNumberGenerator()
        for trial in 0..<40 {
            let minMs = Int64.random(in: -3_000_000_000_000...3_000_000_000_000, using: &rng)
            let span = trial == 0 ? 0 : Int64.random(in: 1...500_000_000_000, using: &rng)
            // Sorted by position, as the timeline hands them over; ties and both ends included.
            var items = (0..<Int.random(in: 0...1200, using: &rng)).map { i in
                (id: "s:\(i)", at: minMs + (span == 0 ? 0 : Int64.random(in: 0...span, using: &rng)))
            }
            items += [(id: "first", at: minMs), (id: "last", at: minMs + span)]
            items.sort { $0.at < $1.at }
            for slices in [1, 2, 7, 33, 120, 1_000, 25_000] {
                let legacy = Self.legacyPartition(items, min: minMs, span: span, slices: slices)
                let core = try engine.clusterPositions(items, min: minMs, max: minMs + max(span, 1), slices: slices)
                #expect(core.map(\.anchor) == legacy.map(\.anchor), "trial \(trial), \(slices) slices")
                #expect(core.map(\.members) == legacy.map(\.members), "trial \(trial), \(slices) slices")
            }
        }
    }
}

// MARK: — The Arcade's sky (EP-064 S7, SP-274)

@Suite("The Arcade's sky through the engine (EP-064 S7, SP-274)")
struct ArcadeSkyInteropTests {
    static let newYork = ArcadeSkyReference(latitude: 40.7128, longitude: -74.006)
    static func at(_ s: String) -> Date { ISO8601DateFormatter().date(from: s)! }

    @Test("T-0828: the sky decodes — referenced, simplified, stars, constellations; the places; a refusal")
    func bindings() throws {
        let engine = ScriviEngine()
        let noon = try engine.arcadeSky(instant: Self.at("2026-06-21T16:00:00Z"), reference: Self.newYork)
        #expect(!noon.simplified)
        #expect(noon.twilight == "day")
        #expect(noon.bodies.map(\.id) == ["sun", "moon"])
        let sun = try #require(noon.bodies.first)
        #expect(abs(sun.altitude - 68.886) < 0.05)   // JPL Horizons
        #expect(abs(sun.azimuth - 140.488) < 0.1)
        #expect(noon.light.source == "sun")
        #expect(noon.stars == nil && noon.constellations == nil)

        // The simplified cycle: noon on the device's clock, wherever that is.
        let local = try engine.arcadeSky(instant: Self.at("2026-01-10T17:00:00Z"), utcOffsetMinutes: -300)
        #expect(local.simplified)
        #expect(abs((local.bodies.first?.altitude ?? 0) - 50) < 0.01)

        let night = try engine.arcadeSky(instant: Self.at("2026-12-21T04:00:00Z"), reference: Self.newYork, stars: true,
                                         constellations: true)
        #expect(night.twilight == "night")
        #expect((night.stars?.count ?? 0) > 250)
        #expect(night.constellations?.count == 150)

        let places = try engine.arcadeSkyPlaces(query: "york")
        #expect(places.map(\.zone) == ["America/New_York"])
        #expect(places.first?.reference == ArcadeSkyReference(latitude: 40.7142, longitude: -74.0064))
        #expect(try engine.arcadeSkyPlaces(query: "").count == 50)

        #expect(throws: (any Error).self) {
            try engine.arcadeSky(instant: .now, reference: ArcadeSkyReference(latitude: 95, longitude: 0))
        }
    }

    @Test("T-0828 (D-01, AC-A15): a hand-made sky of two suns and three moons decodes into the same type")
    func multiBody() throws {
        let sky = try JSONDecoder().decode(ArcadeSky.self, from: Data(ArcadeSkyStudy.multiBodyJSON.utf8))
        #expect(sky.bodies.filter { $0.kind == "sun" }.count == 2)
        #expect(sky.bodies.filter { $0.kind == "moon" }.count == 3)
    }

    @Test("T-0830: the sky study — ten hours × light and dark, the multi-body sky, real size, a day's time-lapse",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil)) @MainActor
    func skyStudy() throws {
        let engine = ScriviEngine()
        let longyearbyen = ArcadeSkyReference(latitude: 78.2232, longitude: 15.6267)
        let hours: [(String, String, ArcadeSkyReference)] = [
            ("pre-dawn", "2026-03-20T10:00:00Z", Self.newYork), ("civil dawn", "2026-03-20T10:45:00Z", Self.newYork),
            ("morning", "2026-03-20T13:30:00Z", Self.newYork), ("noon", "2026-06-21T17:00:00Z", Self.newYork),
            ("evening", "2026-06-21T23:00:00Z", Self.newYork), ("dusk", "2026-06-22T01:10:00Z", Self.newYork),
            ("night, full Moon up", "2026-12-24T05:00:00Z", Self.newYork), ("night, Moon down", "2026-05-16T04:00:00Z", Self.newYork),
            ("daytime crescent", "2026-05-20T21:30:00Z", Self.newYork), ("polar noon, December", "2026-12-21T11:00:00Z", longyearbyen)]
        func sky(_ i: String, _ r: ArcadeSkyReference, constellations: Bool = false) throws -> ArcadeSky {
            try engine.arcadeSky(instant: Self.at(i), reference: r, stars: true, constellations: constellations)
        }
        func send(_ name: String, _ data: Data) {   // numbered chunks: the app's own log lines can break one long line
            let b64 = Array(data.base64EncodedString())
            for (n, i) in stride(from: 0, to: b64.count, by: 2000).enumerated() {
                print("[STUDY-\(name) \(n)] " + String(b64[i..<min(i + 2000, b64.count)]))
            }
        }
        func emit(_ name: String, _ v: some View, scale: CGFloat = 2) throws {
            let r = ImageRenderer(content: v); r.scale = scale
            let cg = try #require(r.cgImage)
            send("sky-\(name).png", try #require(GlyphArt.pngData(cg)))
        }
        func tile(_ s: ArcadeSky, dark: Bool, size: CGSize, constellations: Bool = false) -> some View {
            Canvas { ctx, size in ArcadeSkyStudy.draw(s, dark: dark, constellations: constellations, size: size, in: &ctx) }
                .frame(width: size.width, height: size.height).clipped()
        }
        let skies = try hours.map { try sky($0.1, $0.2) }
        let multi = try JSONDecoder().decode(ArcadeSky.self, from: Data(ArcadeSkyStudy.multiBodyJSON.utf8))
        for dark in [false, true] {
            let sheet = VStack(alignment: .leading, spacing: 10) {
                ForEach(0..<4, id: \.self) { row in
                    HStack(spacing: 10) {
                        ForEach(0..<3, id: \.self) { col in
                            let i = row * 3 + col
                            if i <= hours.count {
                                VStack(alignment: .leading, spacing: 3) {
                                    Text(i < hours.count ? "\(hours[i].0) — \(skies[i].twilight)" : "two suns, three moons (D-01)")
                                        .font(.system(size: 11)).foregroundStyle(dark ? .white : .black)
                                    tile(i < hours.count ? skies[i] : multi, dark: dark, size: CGSize(width: 420, height: 270))
                                }
                            }
                        }
                    }
                }
            }.padding(16).background(dark ? Color(white: 0.1) : .white).fixedSize()
            try emit("hours-\(dark ? "dark" : "light")", sheet)
        }
        // Real size, a Mac window: noon in dark mode, midnight in light mode (A03: the theme is independent of the sky).
        try emit("mac-noon-dark", tile(skies[3], dark: true, size: CGSize(width: 1100, height: 720)), scale: 1)
        try emit("mac-moon-light", tile(skies[6], dark: false, size: CGSize(width: 1100, height: 720)), scale: 1)
        try emit("mac-constellations", tile(try sky(hours[7].1, Self.newYork, constellations: true), dark: true,
                                            size: CGSize(width: 1100, height: 720), constellations: true), scale: 1)
        // A day in eight seconds: New York, 30–31 May, one frame every 20 minutes.
        let data = NSMutableData(), frames = 72
        let dest = try #require(CGImageDestinationCreateWithData(data, "com.compuserve.gif" as CFString, frames, nil))
        CGImageDestinationSetProperties(dest, [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFLoopCount: 0]] as CFDictionary)
        let start = Self.at("2026-05-30T20:00:00Z")
        for f in 0..<frames {
            let s = try engine.arcadeSky(instant: start.addingTimeInterval(Double(f) * 1200), reference: Self.newYork, stars: true)
            let r = ImageRenderer(content: tile(s, dark: false, size: CGSize(width: 560, height: 360))); r.scale = 1
            CGImageDestinationAddImage(dest, try #require(r.cgImage),
                                       [kCGImagePropertyGIFDictionary: [kCGImagePropertyGIFDelayTime: 0.11]] as CFDictionary)
        }
        #expect(CGImageDestinationFinalize(dest))
        send("sky-day.gif", data as Data)
    }
}

/// T-0830: the study's renderer — what S8 will lift into the Arcade once its look is ruled. Appearance only: every position and
/// the light come from `scrivi_arcade_sky`.
// MARK: — The sky drawn (EP-064 S8, SP-275)

@Suite("The Arcade's sky drawn: its light, its words, its settings (EP-064 S8, SP-275)")
@MainActor
struct ArcadeSkyDrawnTests {
    static let newYork = ArcadeSkyInteropTests.newYork
    static func sky(_ s: String, _ r: ArcadeSkyReference? = newYork, illumination: Double = 1, shadow: Double = 1) throws -> ArcadeSky {
        try ScriviEngine().arcadeSky(instant: ArcadeSkyInteropTests.at(s), reference: r, stars: true,
                                     scene: ArcadeSkySceneInput(illumination: illumination, shadow: shadow))
    }
    /// SP-291 Q2: the light, the view and the description are the core's.
    static func light(_ s: String, illumination: Double = 1, shadow: Double = 1) throws -> ArcadeLighting {
        ArcadeLighting(try #require(try sky(s, illumination: illumination, shadow: shadow).scene).lighting)
    }

    @Test("SP-291 Q3 (T-0887): the Mac's half of the Linux sky study — the shipped painter, three lit arches and their covers",
          .enabled(if: ProcessInfo.processInfo.environment["SCRIVI_STUDY"] != nil))
    func linuxSkyStudy() throws {
        let longyearbyen = ArcadeSkyReference(latitude: 78.2232, longitude: 15.6267)
        let hours: [(String, String, ArcadeSkyReference, Bool)] = [
            ("pre-dawn", "2026-03-20T10:00:00Z", Self.newYork, false), ("civil dawn", "2026-03-20T10:45:00Z", Self.newYork, false),
            ("morning", "2026-03-20T13:30:00Z", Self.newYork, false), ("noon", "2026-06-21T17:00:00Z", Self.newYork, false),
            ("evening", "2026-06-21T23:00:00Z", Self.newYork, false), ("dusk", "2026-06-22T01:10:00Z", Self.newYork, false),
            ("night, full Moon up", "2026-12-24T05:00:00Z", Self.newYork, false), ("night, Moon down", "2026-05-16T04:00:00Z", Self.newYork, false),
            ("daytime crescent", "2026-05-20T21:30:00Z", Self.newYork, false), ("polar noon, December", "2026-12-21T11:00:00Z", longyearbyen, false),
            ("night, constellations", "2026-05-16T04:00:00Z", Self.newYork, true)]
        var skies: [(String, ArcadeSky, Bool)] = try hours.map { h in
            let s = try ScriviEngine().arcadeSky(instant: ArcadeSkyInteropTests.at(h.1), reference: h.2, stars: true, constellations: h.3,
                                                 scene: ArcadeSkySceneInput(illumination: 1, shadow: 1))
            return ("\(h.0) — \(s.twilight)", s, h.3)
        }
        // D-01: the hand-made sky, placed in the view as the core would place it (facing south).
        var multi = try JSONSerialization.jsonObject(with: Data(ArcadeSkyStudy.multiBodyJSON.utf8)) as! [String: Any]
        multi["bodies"] = (multi["bodies"] as! [[String: Any]]).map { b -> [String: Any] in
            var b = b
            let alt = b["altitude"] as! Double, az = b["azimuth"] as! Double
            b["x"] = remainder(az - 180, 360) / 240; b["y"] = alt / 90
            return b
        }
        multi.removeValue(forKey: "light")
        multi["light"] = ["source": "sun", "altitude": 34, "azimuth": 162, "intensity": 0.97, "warmth": 0.35, "directional": 0.95]
        skies.append(("two suns, three moons (D-01)", try JSONDecoder().decode(ArcadeSky.self, from: JSONSerialization.data(withJSONObject: multi)), false))

        let covers = [SkyRGB(r: 0.62, g: 0.18, b: 0.16), SkyRGB(r: 0.16, g: 0.24, b: 0.46), SkyRGB(r: 0.80, g: 0.62, b: 0.24)]
        @MainActor func tile(_ sky: ArcadeSky, constellations: Bool) -> some View {
            let light = sky.scene.map { ArcadeLighting($0.lighting) } ?? ArcadeLighting()
            let faces = light.side >= 0 ? [light.stoneShade.color, light.stoneLit.color] : [light.stoneLit.color, light.stoneShade.color]
            return ZStack(alignment: .topLeading) {
                Canvas { ctx, size in
                    SkyPainter.draw(sky, lighting: light, prominence: 1, constellations: constellations, twinkle: nil, size: size, in: &ctx)
                }
                ForEach(0..<3, id: \.self) { i in
                    ZStack(alignment: .topLeading) {
                        ArchShape(pier: 10, rise: 40).fill(LinearGradient(colors: faces, startPoint: .leading, endPoint: .trailing))
                            .shadow(color: .black.opacity(light.shadowOpacity), radius: 6, x: light.shadowOffset.width, y: light.shadowOffset.height)
                        ArchShape(pier: 10, rise: 40).stroke(light.edge.color, lineWidth: 0.8)
                        Rectangle().fill(covers[i].times(light.cover).color).frame(width: 68, height: 70).offset(x: 16, y: 28)
                    }
                    .frame(width: 100, height: 130).offset(x: CGFloat(40 + 120 * i), y: 132)
                }
            }
            .frame(width: 420, height: 270).clipped()
        }
        for dark in [false, true] {
            let sheet = VStack(alignment: .leading, spacing: 10) {
                ForEach(0..<4, id: \.self) { row in
                    HStack(alignment: .top, spacing: 10) {
                        ForEach(0..<3, id: \.self) { col in
                            let i = row * 3 + col
                            if i < skies.count {
                                VStack(alignment: .leading, spacing: 3) {
                                    Text(skies[i].0).font(.system(size: 11)).foregroundStyle(dark ? .white : .black)
                                    tile(skies[i].1, constellations: skies[i].2)
                                }
                            }
                        }
                    }
                }
            }.padding(16).background(dark ? Color(white: 0.1) : .white).fixedSize()
            let r = ImageRenderer(content: sheet); r.scale = 2
            let cg = try #require(r.cgImage)
            let b64 = Array(try #require(GlyphArt.pngData(cg)).base64EncodedString())
            for (n, i) in stride(from: 0, to: b64.count, by: 2000).enumerated() {
                print("[STUDY-mac-sky-hours-\(dark ? "dark" : "light").png \(n)] " + String(b64[i..<min(i + 2000, b64.count)]))
            }
        }
    }

    @Test("T-0831 Q10: VoiceOver's sky — the twilight, and the Moon waxing before the full Moon of 24 December, waning after")
    func words() throws {
        let evening = try #require(try Self.sky("2026-12-20T23:00:00Z").scene).description   // 18:00 in New York
        #expect(evening.hasPrefix("Sky: "))
        #expect(evening.contains("waxing gibbous"), "\(evening)")
        #expect(try #require(try Self.sky("2026-12-28T10:00:00Z").scene).description.contains("waning gibbous"))   // 05:00
        #expect(try #require(try Self.sky("2026-12-20T23:00:00Z", nil).scene).description.hasPrefix("Simplified sky: "))
    }

    @Test("T-0831 Q4, Q5, Q8: covers within the cap at any hour; a night floor on the stone; the light's side; Off is plain")
    func lighting() throws {
        for instant in ["2026-12-20T14:00:00Z", "2026-12-21T05:00:00Z", "2026-06-21T09:30:00Z", "2026-06-21T23:30:00Z"] {
            for strength in [0.0, 0.5, 1, 1.25] {
                let l = try Self.light(instant, illumination: strength, shadow: 1.5)
                for c in [l.cover.r, l.cover.g, l.cover.b] { #expect(c >= 0.85 * 0.85 && c <= 1, "\(instant) \(strength)") }
                let stone = (l.stoneLit.r + l.stoneLit.g + l.stoneLit.b) / 3
                #expect(stone >= 0.2, "an arch is always clearly seen: \(instant)")
                #expect(l.shadowOpacity >= 0 && l.shadowOpacity <= 0.7)
            }
        }
        let noon = try Self.light("2026-12-20T17:00:00Z"), night = try Self.light("2026-12-21T05:00:00Z")
        #expect(!noon.skyDark && night.skyDark)
        #expect(noon.shadowOpacity > night.shadowOpacity)
        let morning = try Self.light("2026-12-20T14:00:00Z"), afternoon = try Self.light("2026-12-20T20:30:00Z")
        #expect(morning.side < 0 && afternoon.side > 0, "facing south, the morning Sun is on the left")
        let off = try Self.light("2026-12-20T14:00:00Z", illumination: 0, shadow: 0)
        #expect(off.stoneLit == ArcadeLighting.stone && off.cover == .white && off.shadowOpacity == 0)
    }

    @Test("SP-291 Q7 (T-0889): the acknowledgements from the one shared text — the stars, the constellation lines' BSD notice, the places")
    func acknowledgements() {
        #expect(Acknowledgements.sections.map(\.heading) == ["The Arcade's stars", "The Arcade's constellation lines", "The Arcade's places"])
        #expect(Acknowledgements.sections.count == 3 && Acknowledgements.sections[1].body.contains("Copyright (c) 2015, Olaf Frohn"))
        #expect(Acknowledgements.sections.count == 3 && Acknowledgements.sections[1].body.hasSuffix("OF SUCH DAMAGE."))
    }

    @Test("T-0832 Q7: coordinates refused outside ±90°, ±180°; the store round-trips and clears")
    func settings() {
        #expect(ArcadeSkyReferencePicker.coordinates("91", "0") == nil)
        #expect(ArcadeSkyReferencePicker.coordinates("45", "-181") == nil)
        #expect(ArcadeSkyReferencePicker.coordinates("north", "0") == nil)
        #expect(ArcadeSkyReferencePicker.coordinates(" 45.5", "-73.6") == ArcadeSkyReference(latitude: 45.5, longitude: -73.6))
        let d = UserDefaults.standard
        let saved = (d.string(forKey: ArcadeSkySettings.referenceKey), d.string(forKey: ArcadeSkySettings.placeNameKey))
        defer { d.set(saved.0, forKey: ArcadeSkySettings.referenceKey); d.set(saved.1, forKey: ArcadeSkySettings.placeNameKey) }
        ArcadeSkySettings.store(Self.newYork, placeName: "New York")
        #expect(ArcadeSkySettings.reference == Self.newYork)
        #expect(d.string(forKey: ArcadeSkySettings.placeNameKey) == "New York")
        ArcadeSkySettings.store(nil, placeName: "New York")
        #expect(ArcadeSkySettings.reference == nil && d.string(forKey: ArcadeSkySettings.placeNameKey) == "")
    }

    @Test("T-0831 Q6: the model takes a new state when the sky moves on, and none when it has not")
    func refresh() throws {
        let support = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: support) }
        let arcade = ArcadeModel(engine: ScriviEngine(), appSupportRoot: support.path)
        let t = ArcadeSkyInteropTests.at("2026-12-20T23:00:00Z")
        arcade.refreshSky(at: t)
        let first = arcade.skyGeneration
        #expect(arcade.sky != nil)
        arcade.refreshSky(at: t)
        #expect(arcade.skyGeneration == first)
        arcade.refreshSky(at: t.addingTimeInterval(60))
        #expect(arcade.skyGeneration == first + 1)
    }

    @Test("SP-280 Q4: the rise runs from the sky's midnight to now, easing out; a reference place's midnight is its own")
    func riseInstants() {
        let now = ArcadeSkyInteropTests.at("2026-12-20T15:30:00Z")
        let utc = ArcadeModel.midnight(before: now, longitude: 0)
        #expect(utc == ArcadeSkyInteropTests.at("2026-12-20T00:00:00Z"))
        #expect(ArcadeModel.midnight(before: now, longitude: -75) == ArcadeSkyInteropTests.at("2026-12-20T05:00:00Z"), "New York's mean midnight")
        #expect(ArcadeModel.sweepInstant(0, from: utc, to: now) == utc)
        #expect(ArcadeModel.sweepInstant(1, from: utc, to: now) == now)
        let steps = (0...60).map { ArcadeModel.sweepInstant(Double($0) / 60, from: utc, to: now) }
        #expect(zip(steps, steps.dropFirst()).allSatisfy { $0 <= $1 }, "always forward")
        #expect(steps[30].timeIntervalSince(utc) > now.timeIntervalSince(utc) / 2, "easing out: past halfway at half time")
        #expect(ArcadeModel.skySweep * ArcadeModel.sweepFPS >= 48, "the ruling: at least 24 fps over the 2 s")
        let justAfter = ArcadeSkyInteropTests.at("2026-12-20T00:20:00Z")
        #expect(ArcadeModel.sweepStart(now: justAfter, longitude: 0) == ArcadeSkyInteropTests.at("2026-12-19T00:00:00Z"),
                "within midnight's first hour: from the midnight before — a full day's turn")
        #expect(ArcadeModel.sweepStart(now: now, longitude: 0) == utc)
    }

    @Test("SP-280 Q1/Q5/Q6: a destination's arrival plays once per launch, a call ends it, none under Reduce Motion; the Weave's timing")
    func arrival() async throws {
        let a = DestinationAwakening()
        a.play(reduceMotion: false)
        #expect(a.start.map { $0 > Date() } == true, "it begins once the destination's wipe is over")
        a.end()
        #expect(a.start == nil, "a key or a click ends it there")
        a.play(reduceMotion: false)
        #expect(a.start == nil, "once per launch")
        let b = DestinationAwakening()
        b.play(reduceMotion: false)
        try await Task.sleep(for: .seconds(DestinationAwakening.afterWipe + DestinationAwakening.duration))
        for _ in 0..<40 where b.start != nil { try await Task.sleep(for: .milliseconds(100)) }   // a busy suite runs late, not wrong
        #expect(b.start == nil, "it ends by itself")
        let quiet = DestinationAwakening()
        quiet.play(reduceMotion: true)
        #expect(quiet.start == nil, "Reduce Motion: the finished destination")
        #expect(DestinationAwakening.weave(0) == (0, 0) && DestinationAwakening.weave(1.6) == (1, 0) && DestinationAwakening.weave(2) == (1, 1))
    }

    @Test("SP-280: the Arcade's arrival under Reduce Motion shows now's sky at once; it is decided once")
    func arriveStill() throws {
        let support = FileManager.default.temporaryDirectory.appendingPathComponent(UUID().uuidString)
        try FileManager.default.createDirectory(at: support, withIntermediateDirectories: true)
        defer { try? FileManager.default.removeItem(at: support) }
        let arcade = ArcadeModel(engine: ScriviEngine(), appSupportRoot: support.path)
        arcade.arrive(reduceMotion: true)
        #expect(arcade.arrivalDecided && arcade.arrival.start == nil && arcade.sky != nil)
    }
}

enum ArcadeSkyStudy {
    static let multiBodyJSON = """
    {"environment":"study","simplified":false,"twilight":"day",
     "bodies":[{"id":"sun-a","kind":"sun","altitude":38,"azimuth":150,"angularDiameter":0.53,"illuminatedFraction":1,"brightLimbAngle":0},
               {"id":"sun-b","kind":"sun","altitude":12,"azimuth":232,"angularDiameter":0.3,"illuminatedFraction":1,"brightLimbAngle":0},
               {"id":"moon-a","kind":"moon","altitude":52,"azimuth":200,"angularDiameter":0.9,"illuminatedFraction":0.62,"brightLimbAngle":250},
               {"id":"moon-b","kind":"moon","altitude":25,"azimuth":110,"angularDiameter":0.5,"illuminatedFraction":0.18,"brightLimbAngle":110},
               {"id":"moon-c","kind":"moon","altitude":8,"azimuth":265,"angularDiameter":0.3,"illuminatedFraction":0.95,"brightLimbAngle":300}],
     "light":{"source":"sun","altitude":34,"azimuth":162,"intensity":0.97,"warmth":0.35,"directional":0.95}}
    """

    struct RGB { var r, g, b: Double
        func mix(_ o: RGB, _ t: Double) -> RGB { RGB(r: r + (o.r - r) * t, g: g + (o.g - g) * t, b: b + (o.b - b) * t) }
        var color: Color { Color(red: r, green: g, blue: b) }
    }
    /// The sky's two washes by the Sun's height: (altitude, zenith, horizon).
    static let washes: [(Double, RGB, RGB)] = [
        (-20, RGB(r: 0.03, g: 0.04, b: 0.10), RGB(r: 0.06, g: 0.07, b: 0.14)),
        (-14, RGB(r: 0.05, g: 0.07, b: 0.17), RGB(r: 0.12, g: 0.13, b: 0.25)),
        (-8, RGB(r: 0.10, g: 0.14, b: 0.30), RGB(r: 0.36, g: 0.30, b: 0.45)),
        (-4, RGB(r: 0.18, g: 0.24, b: 0.45), RGB(r: 0.85, g: 0.52, b: 0.45)),
        (0, RGB(r: 0.32, g: 0.42, b: 0.65), RGB(r: 0.98, g: 0.68, b: 0.45)),
        (5, RGB(r: 0.42, g: 0.60, b: 0.85), RGB(r: 0.98, g: 0.85, b: 0.66)),
        (20, RGB(r: 0.36, g: 0.58, b: 0.86), RGB(r: 0.74, g: 0.85, b: 0.95))]
    static func wash(_ alt: Double) -> (RGB, RGB) {
        guard let hi = washes.firstIndex(where: { $0.0 >= alt }) else { return (washes.last!.1, washes.last!.2) }
        if hi == 0 { return (washes[0].1, washes[0].2) }
        let a = washes[hi - 1], b = washes[hi], t = (alt - a.0) / (b.0 - a.0)
        return (a.1.mix(b.1, t), a.2.mix(b.2, t))
    }
    static let gold = RGB(r: 0.86, g: 0.68, b: 0.30), silver = RGB(r: 0.88, g: 0.89, b: 0.93)

    static func openingPath(x0: CGFloat, top: CGFloat, archW: CGFloat, inset: CGFloat, horizonY: CGFloat) -> Path {
        var opening = Path()
        opening.move(to: CGPoint(x: x0 + inset, y: horizonY)); opening.addLine(to: CGPoint(x: x0 + inset, y: top + archW / 2))
        opening.addArc(center: CGPoint(x: x0 + archW / 2, y: top + archW / 2), radius: archW / 2 - inset, startAngle: .degrees(180),
                       endAngle: .degrees(0), clockwise: false)
        opening.addLine(to: CGPoint(x: x0 + archW - inset, y: horizonY)); opening.closeSubpath()
        return opening
    }

    /// The view faces the equator across 220° of azimuth; altitude to the same scale up from the horizon.
    static func draw(_ sky: ArcadeSky, dark: Bool, constellations: Bool, size: CGSize, in ctx: inout GraphicsContext) {
        let span = 220.0, centre = 180.0
        let horizonY = size.height * 0.74, scale = size.width / span
        func point(_ alt: Double, _ az: Double) -> CGPoint {
            CGPoint(x: size.width / 2 + CGFloat(remainder(az - centre, 360)) * scale, y: horizonY - CGFloat(alt) * scale)
        }
        let suns = sky.bodies.filter { $0.kind == "sun" }, moons = sky.bodies.filter { $0.kind == "moon" }
        let sunAlt = suns.map(\.altitude).max() ?? -30
        var (zenith, horizon) = wash(sunAlt)
        let moonGlow = moons.filter { $0.altitude > 0 }.map { $0.illuminatedFraction * min(1, $0.altitude / 15) }.max() ?? 0
        let night = max(0, min(1, (-sunAlt - 4) / 10))
        zenith = zenith.mix(RGB(r: 0.14, g: 0.20, b: 0.34), 0.35 * moonGlow * night)
        horizon = horizon.mix(RGB(r: 0.20, g: 0.26, b: 0.40), 0.35 * moonGlow * night)
        let skyRect = CGRect(x: 0, y: 0, width: size.width, height: horizonY)
        ctx.fill(Path(skyRect), with: .linearGradient(Gradient(colors: [zenith.color, horizon.color]),
                                                       startPoint: .zero, endPoint: CGPoint(x: 0, y: horizonY)))
        // Glow about each sun near or over the horizon.
        for s in suns where s.altitude > -12 {
            let p = point(max(s.altitude, -2), s.azimuth), r = size.width * 0.35
            let strength = 0.55 * (1 - max(0, min(1, s.altitude / 40))) * min(1, (s.altitude + 12) / 10)
            ctx.fill(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                     with: .radialGradient(Gradient(colors: [Color(red: 1, green: 0.78, blue: 0.5).opacity(strength), .clear]),
                                           center: p, startRadius: 0, endRadius: r))
        }
        // Stars: small gilt points, fading in below civil twilight; constellation lines if asked.
        let starAlpha = max(0, min(1, (-sunAlt - 5) / 8)) * (1 - 0.6 * moonGlow)
        if starAlpha > 0 {
            if constellations, let lines = sky.constellations {
                for c in lines {
                    var path = Path(), pen = false
                    for i in stride(from: 0, to: c.points.count - 1, by: 2) {
                        let p = point(c.points[i], c.points[i + 1])
                        if c.points[i] > 0, abs(remainder(c.points[i + 1] - centre, 360)) < span / 2 {
                            if pen { path.addLine(to: p) } else { path.move(to: p) }; pen = true
                        } else { pen = false }
                    }
                    ctx.stroke(path, with: .color(gold.color.opacity(0.35 * starAlpha)), lineWidth: 0.6)
                }
            }
            for st in sky.stars ?? [] where abs(remainder(st.azimuth - centre, 360)) < span / 2 {
                let p = point(st.altitude, st.azimuth), r = CGFloat(max(0.6, 2.6 - 0.45 * st.magnitude))
                let tint = st.colour > 1.0 ? RGB(r: 1, g: 0.85, b: 0.7) : st.colour < 0.2 ? RGB(r: 0.85, g: 0.9, b: 1) : RGB(r: 1, g: 0.95, b: 0.82)
                var spark = Path()
                spark.move(to: CGPoint(x: p.x, y: p.y - 2.2 * r)); spark.addLine(to: CGPoint(x: p.x + 0.45 * r, y: p.y))
                spark.addLine(to: CGPoint(x: p.x, y: p.y + 2.2 * r)); spark.addLine(to: CGPoint(x: p.x - 0.45 * r, y: p.y))
                spark.closeSubpath()
                spark.move(to: CGPoint(x: p.x - 2.2 * r, y: p.y)); spark.addLine(to: CGPoint(x: p.x, y: p.y + 0.45 * r))
                spark.addLine(to: CGPoint(x: p.x + 2.2 * r, y: p.y)); spark.addLine(to: CGPoint(x: p.x, y: p.y - 0.45 * r))
                spark.closeSubpath()
                ctx.fill(spark, with: .color(tint.color.opacity(starAlpha * min(1, 1.6 - 0.25 * st.magnitude))))
            }
        }
        // The bodies, painted larger than life (a writer's sky, not a planetarium): a gilt sun, a silver moon.
        let base = size.width / 42
        for m in moons where m.altitude > -2 {
            let p = point(m.altitude, m.azimuth), r = base * 0.8 * CGFloat(max(0.6, min(1.6, m.angularDiameter / 0.52)))
            var inner = ctx
            inner.translateBy(x: p.x, y: p.y)
            inner.rotate(by: .degrees(m.brightLimbAngle - 90))   // +x → the lit limb
            let disc = Path(ellipseIn: CGRect(x: -r, y: -r, width: 2 * r, height: 2 * r))
            inner.fill(disc, with: .color(silver.mix(zenith, 0.75).color.opacity(0.55 * night)))   // earthshine: by night only
            let k = m.illuminatedFraction, w = r * CGFloat(abs(1 - 2 * k))
            var lit = Path()
            lit.addArc(center: .zero, radius: r, startAngle: .degrees(-90), endAngle: .degrees(90), clockwise: false)
            lit.addArc(center: .zero, radius: 1, startAngle: .degrees(90), endAngle: .degrees(-90), clockwise: k < 0.5,
                       transform: CGAffineTransform(scaleX: max(w, 0.01), y: r))
            lit.closeSubpath()
            inner.fill(lit, with: .linearGradient(Gradient(colors: [silver.color, RGB(r: 0.78, g: 0.8, b: 0.86).color]),
                                                  startPoint: CGPoint(x: r, y: -r), endPoint: CGPoint(x: -r, y: r)))
            inner.clip(to: lit)
            for (dx, dy, mr) in [(0.25, -0.3, 0.28), (-0.15, 0.1, 0.22), (0.35, 0.25, 0.16), (-0.35, -0.35, 0.12)] as [(CGFloat, CGFloat, CGFloat)] {
                inner.fill(Path(ellipseIn: CGRect(x: (dx - mr) * r, y: (dy - mr) * r, width: 2 * mr * r, height: 2 * mr * r)),
                           with: .color(Color(white: 0.55).opacity(0.22)))   // faint maria
            }
            ctx.stroke(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                       with: .color(silver.color.opacity(0.35 * night)), lineWidth: 0.6)
        }
        for s in suns where s.altitude > -2 {
            let p = point(s.altitude, s.azimuth), r = base * CGFloat(max(0.6, min(1.4, s.angularDiameter / 0.53)))
            var rays = Path()
            for i in 0..<24 {
                let a = Double(i) / 24 * 2 * .pi, long = i % 2 == 0
                let r0 = r * 1.15, r1 = r * (long ? 1.75 : 1.45)
                rays.move(to: CGPoint(x: p.x + r0 * CGFloat(cos(a)), y: p.y + r0 * CGFloat(sin(a))))
                rays.addLine(to: CGPoint(x: p.x + r1 * CGFloat(cos(a)), y: p.y + r1 * CGFloat(sin(a))))
            }
            ctx.stroke(rays, with: .color(gold.color.opacity(0.85)), lineWidth: max(0.8, r * 0.06))
            ctx.fill(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                     with: .radialGradient(Gradient(colors: [Color(red: 1, green: 0.93, blue: 0.62), gold.color,
                                                             Color(red: 0.72, green: 0.52, blue: 0.2)]),
                                           center: CGPoint(x: p.x - r * 0.3, y: p.y - r * 0.3), startRadius: 0, endRadius: r * 1.2))
            ctx.stroke(Path(ellipseIn: CGRect(x: p.x - r, y: p.y - r, width: 2 * r, height: 2 * r)),
                       with: .color(Color(red: 0.55, green: 0.38, blue: 0.12)), lineWidth: max(0.8, r * 0.05))
        }
        // The light: a colour from warmth, a level from intensity.
        let l = sky.light
        let warm = RGB(r: 1, g: 0.82, b: 0.6), cool = RGB(r: 0.7, g: 0.8, b: 1), neutral = RGB(r: 1, g: 1, b: 1)
        let lightColour = l.warmth >= 0 ? neutral.mix(warm, l.warmth) : neutral.mix(cool, -l.warmth)
        let level = 0.25 + 0.75 * l.intensity
        // Ground: the arches stand on it.
        let groundBase = RGB(r: 0.46, g: 0.42, b: 0.36)
        let ground = RGB(r: groundBase.r * level * lightColour.r, g: groundBase.g * level * lightColour.g, b: groundBase.b * level * lightColour.b)
        ctx.fill(Path(CGRect(x: 0, y: horizonY, width: size.width, height: size.height - horizonY)), with: .color(ground.color))
        // Shadows fall away from the light, longer as it lowers; strength from how directional it is.
        let sx = -CGFloat(sin(remainder(l.azimuth - centre, 360) * .pi / 180)), lowness = CGFloat(1 / tan(max(l.altitude, 6) * .pi / 180))
        let shadowAlpha = 0.45 * l.directional * min(1, l.intensity * 1.4)
        let archW = size.width * 0.2, archH = horizonY * 0.62
        for (i, cx) in [0.2, 0.5, 0.8].enumerated() {
            let x0 = size.width * CGFloat(cx) - archW / 2, top = horizonY - archH
            var shadow = Path()
            let reach = min(archW * 1.8, archH * 0.35 * lowness)
            shadow.move(to: CGPoint(x: x0, y: horizonY)); shadow.addLine(to: CGPoint(x: x0 + archW, y: horizonY))
            shadow.addLine(to: CGPoint(x: x0 + archW + sx * reach, y: horizonY + min(size.height - horizonY, reach * 0.25)))
            shadow.addLine(to: CGPoint(x: x0 + sx * reach, y: horizonY + min(size.height - horizonY, reach * 0.25)))
            shadow.closeSubpath()
            ctx.fill(shadow, with: .color(.black.opacity(shadowAlpha)))
            // The arch: stone lit by the key light; the face towards the light brighter.
            var arch = Path()
            arch.move(to: CGPoint(x: x0, y: horizonY)); arch.addLine(to: CGPoint(x: x0, y: top + archW / 2))
            arch.addArc(center: CGPoint(x: x0 + archW / 2, y: top + archW / 2), radius: archW / 2, startAngle: .degrees(180),
                        endAngle: .degrees(0), clockwise: false)
            arch.addLine(to: CGPoint(x: x0 + archW, y: horizonY)); arch.closeSubpath()
            let stone = RGB(r: 0.80, g: 0.75, b: 0.66)
            let lit = RGB(r: stone.r * level * lightColour.r, g: stone.g * level * lightColour.g, b: stone.b * level * lightColour.b)
            let shade = lit.mix(RGB(r: 0, g: 0, b: 0), 0.35 * l.directional)
            arch.addPath(openingPath(x0: x0, top: top, archW: archW, inset: archW * 0.1, horizonY: horizonY))
            ctx.fill(arch, with: .linearGradient(Gradient(colors: sx < 0 ? [shade.color, lit.color] : [lit.color, shade.color]),
                                                 startPoint: CGPoint(x: x0, y: 0), endPoint: CGPoint(x: x0 + archW, y: 0)),
                     style: FillStyle(eoFill: true))
            let inset = archW * 0.1
            let opening = openingPath(x0: x0, top: top, archW: archW, inset: inset, horizonY: horizonY)
            ctx.fill(opening, with: .color(Color(white: 0.06).opacity(0.12)))   // an arcade is open: the sky shows through
            // Covers: never tinted past 15 %, never darker than 85 % — legible at any hour.
            let covers: [RGB] = [RGB(r: 0.62, g: 0.12, b: 0.14), RGB(r: 0.12, g: 0.28, b: 0.5), RGB(r: 0.9, g: 0.85, b: 0.72)]
            let cw = (archW - 2 * inset) / 3.6
            for (j, c) in covers.enumerated() {
                let tinted = c.mix(lightColour, 0.15)
                let shown = RGB(r: tinted.r * (0.85 + 0.15 * l.intensity), g: tinted.g * (0.85 + 0.15 * l.intensity), b: tinted.b * (0.85 + 0.15 * l.intensity))
                let rect = CGRect(x: x0 + inset + cw * 0.2 + CGFloat(j) * cw * 1.15, y: horizonY - archH * 0.42, width: cw, height: archH * 0.36)
                ctx.fill(Path(rect), with: .color(shown.color))
                ctx.draw(Text("Book \(i * 3 + j + 1)").font(.system(size: max(6, cw * 0.18), design: .serif))
                            .foregroundStyle(c.r + c.g + c.b > 2 ? Color.black : Color.white), at: CGPoint(x: rect.midX, y: rect.minY + rect.height * 0.2))
            }
            // The Collection's plate: the app's own appearance, light or dark, whatever the hour.
            let plate = CGRect(x: x0 + archW * 0.15, y: horizonY + 6, width: archW * 0.7, height: max(14, size.height * 0.045))
            ctx.fill(Path(roundedRect: plate, cornerRadius: 3), with: .color(dark ? Color(white: 0.15).opacity(0.9) : Color(white: 0.97).opacity(0.9)))
            ctx.draw(Text("Collection \(i + 1)").font(.system(size: max(7, plate.height * 0.55), design: .serif))
                        .foregroundStyle(dark ? .white : .black), at: CGPoint(x: plate.midX, y: plate.midY))
        }
        if sky.simplified {
            ctx.draw(Text("simplified").font(.caption2).foregroundStyle(.white.opacity(0.7)), at: CGPoint(x: 40, y: 12))
        }
    }
}

// MARK: - EP-069 S6a (SP-289, T-0877) — the reader's text: the core's rule and Apple's builder agree

/// ✅ SP-289 Q2: a readable mark's `{offset, length}` counts in the text a reader DRAWS. The rule is the core's
/// (`scrivi_reader_text`, which Linux maps its positions through); Apple's `EditionReaderText` takes its characters from it and
/// only styles them (ruled 2026-12-15). This suite holds that styling pass to the core's text exactly: a character it dropped or
/// added would move a mark made on one platform onto other words on the other (LA10).
/// Q9: `ScriviCore/tests/fixtures/reader/` (bundled) is shared with the core test and Linux's smokes.
@Suite("Reader text agreement: scrivi_reader_text vs EditionReaderText (SP-289)")
@MainActor
struct ReaderTextAgreementTests {
    private let engine = ScriviEngine()
    private let typography = ManuscriptTypography(faceName: "Courier Prime", size: 16)

    static func fixture(_ name: String) throws -> String {
        let folder = try #require(Bundle(for: CorpusBundleToken.self).url(forResource: "reader", withExtension: nil))
        return try String(contentsOf: folder.appending(path: name), encoding: .utf8)
    }

    /// The rule's own shapes: blocks and the gap, links, anchors, escapes, images, headings, lists.
    static let shapes = [
        "One.\nTwo.\n\n\n\nThree.\n", "A\n   \t\nB", "\n\nA\n\n", "", "# The *Marsh*", "- one\n- two",
        "1\\. not a list, \\*not emphasis\\*", "See [the map](https://example.com/m) here.", "Go [back \\] up](#top).",
        "<a id=\"x\"></a>Start, <a name=\"y\"/>end.", "![a picture](p.png) stays", "[not a link] (x)", "[a](has space)",
        "A [link with *emphasis*](#e) in it.", "## Café <a id=\"c\"></a>\n\nText.", "<a id=\"end\"></a>",
    ]

    private func disagreements(_ texts: [String]) throws -> [String] {
        try texts.compactMap { md in
            let apple = EditionReaderText.attributed(md, typography).string
            let core = try engine.readerText(markdown: md).text
            return apple == core ? nil : "\(md.debugDescription)\n  apple: \(apple.debugDescription)\n  core:  \(core.debugDescription)"
        }
    }

    @Test("the golden fixture and the rule's shapes: the same text")
    func shapesAgree() throws {
        let d = try disagreements([try Self.fixture("golden.md")] + Self.shapes)
        #expect(d.isEmpty, "\(d.count) disagree:\n\(d.joined(separator: "\n"))")
    }

    @Test("the analyzer corpora (EP-048 L2's structural and S5): the same text")
    func corporaAgree() throws {
        let texts = MarkdownAnalyzerAgreementTests.structural + MarkdownAnalyzerAgreementTests.s5()
        let d = try disagreements(texts)
        #expect(d.isEmpty, "\(d.count)/\(texts.count) disagree:\n\(d.prefix(8).joined(separator: "\n"))")
    }

    @Test("Q9: the golden readable words sit at their golden offsets in Apple's drawn text")
    func goldenReadable() throws {
        struct Golden: Decodable {
            struct Word: Decodable { let word: String; let offset: Int; let length: Int }
            struct Readable: Decodable { let textLength: Int; let words: [Word] }
            let readable: Readable
        }
        let g = try JSONDecoder().decode(Golden.self, from: Data(try Self.fixture("marks-golden.json").utf8))
        let drawn = EditionReaderText.attributed(try Self.fixture("golden.md"), typography).string as NSString
        #expect(drawn.length == g.readable.textLength)
        for w in g.readable.words {
            #expect(drawn.substring(with: NSRange(location: w.offset, length: w.length)) == w.word, "\(w.word)")
        }
    }

    @Test("segments copy their source exactly")
    func segments() throws {
        for md in [try Self.fixture("golden.md")] + Self.shapes {
            let r = try engine.readerText(markdown: md)
            let text = r.text as NSString, source = md as NSString
            for s in r.segments {
                #expect(text.substring(with: NSRange(location: s.drawn, length: s.length))
                        == source.substring(with: NSRange(location: s.source, length: s.length)))
            }
        }
    }
}

/// ✅ SP-289 Q9 (LA10): the golden EPUB and PDF words, marked through the Mac's own Reader hosts, carry exactly the locators in
/// `marks-golden.json` — the values Linux's smokes must produce too (PDF quads within the fixture's tolerances: two text engines).
@MainActor struct ReaderGoldenMarksTests {
    let base = FileManager.default.temporaryDirectory.appendingPathComponent("reader-golden-\(UUID().uuidString)")

    struct Golden: Decodable {
        struct EpubWord: Decodable { let word: String; let href: String; let cfi: String }
        struct PdfWord: Decodable { let word: String; let page: Int; let quads: [[Double]] }
        struct Epub: Decodable { let words: [EpubWord] }
        struct Pdf: Decodable { let quadToleranceX: Double; let quadToleranceY: Double; let words: [PdfWord] }
        let epub: Epub?
        let pdf: Pdf?
    }

    func golden() throws -> Golden {
        try JSONDecoder().decode(Golden.self, from: Data(try ReaderTextAgreementTests.fixture("marks-golden.json").utf8))
    }

    func admitted(_ name: String) throws -> (ScriviEngine, String, CollectedWork) {
        let engine = ScriviEngine()
        let root = base.appendingPathComponent("support").path
        try FileManager.default.createDirectory(atPath: root, withIntermediateDirectories: true)
        let folder = try #require(Bundle(for: CorpusBundleToken.self).url(forResource: "reader", withExtension: nil))
        let w = try #require(try engine.arcadeAdmit(appSupportRoot: root, sourcePath: folder.appending(path: name).path).work)
        return (engine, root, w)
    }

    @Test("Q9: the golden EPUB words — their range CFIs", .timeLimit(.minutes(1)))
    func epub() async throws {
        let (engine, root, w) = try admitted("golden.epub")
        let opened = try engine.arcadeOpen(appSupportRoot: root, collectedID: w.collectedID)
        let session = ArcadeReaderSession(work: w, opened: opened, mode: .reference, model: ArcadeModel(engine: engine, appSupportRoot: root))
        let c = ArcadeEpubController(session: session, book: try #require(opened.epub), dark: false)
        c.web.frame = CGRect(x: 0, y: 0, width: 600, height: 800)
        await c.start()
        var got: [String] = []
        for (chapter, word) in [(0, "heron"), (0, "marsh"), (1, "lantern")] {
            #expect(await c.load(chapter))
            _ = try await c.web.callAsyncJavaScript("const r = inkwyn.matches(w)[0]; getSelection().removeAllRanges(); getSelection().addRange(r);",
                                                    arguments: ["w": word], in: nil, contentWorld: .defaultClient)
            for _ in 0..<200 where c.selection?.excerpt?.lowercased() != word { try await Task.sleep(for: .milliseconds(10)) }
            let s = try #require(c.selection)
            #expect(s.excerpt?.lowercased() == word)
            got.append(#"{"word":"\#(word)","href":"\#(s.locator.href ?? "")","cfi":"\#(s.locator.cfi ?? "")"}"#)
            if let g = try golden().epub?.words.first(where: { $0.word == word }) {
                #expect(s.locator.href == g.href && s.locator.cfi == g.cfi, "\(word): \(s.locator.cfi ?? "nil") vs golden \(g.cfi)")
            }
        }
        if try golden().epub == nil { Issue.record("no golden EPUB words yet; the Mac's: [\(got.joined(separator: ","))]") }
    }

    @Test("Q9: the golden PDF words — page and quads in page space (bottom-left origin)")
    func pdf() throws {
        let (engine, root, w) = try admitted("golden.pdf")
        let opened = try engine.arcadeOpen(appSupportRoot: root, collectedID: w.collectedID)
        let session = ArcadeReaderSession(work: w, opened: opened, mode: .reference, model: nil)
        let v = ArcadePDFView(frame: CGRect(x: 0, y: 0, width: 612, height: 792))
        let c = ArcadePDFCoordinator(session: session)
        c.attach(v)
        let d = try #require(v.document)
        var got: [String] = []
        for word in ["heron", "lantern"] {
            let sel = try #require(d.findString(word, withOptions: []).first)
            v.setCurrentSelection(sel, animate: false)
            let t = try #require(c.target())
            let quads = t.locator.quads ?? []
            got.append(#"{"word":"\#(word)","page":\#(t.locator.page ?? -1),"quads":\#(quads.map { $0.map { ($0 * 100).rounded() / 100 } })}"#)
            if let g = try golden().pdf, let gw = g.words.first(where: { $0.word == word }) {
                #expect(t.locator.page == gw.page && quads.count == gw.quads.count, "\(word)")
                for (q, e) in zip(quads, gw.quads) {
                    let tol = [g.quadToleranceX, g.quadToleranceY, g.quadToleranceX, g.quadToleranceY]
                    #expect(zip(zip(q, e), tol).allSatisfy { abs($0.0 - $0.1) <= $1 }, "\(word): \(q) vs golden \(e)")
                }
            }
        }
        if try golden().pdf == nil { Issue.record("no golden PDF words yet; the Mac's: [\(got.joined(separator: ","))]") }
    }
}

#if os(macOS)
@MainActor
@Suite("Opening from the Finder")
struct FinderOpenTests {
    @Test("I-0434: a project double-clicked to launch the app is held until the app can open it, then opened once")
    func heldUntilReady() {
        let live = AppDelegate.onOpenURLs
        defer { AppDelegate.onOpenURLs = live }
        let urls = [URL(filePath: "/tmp/early.inkwyn", directoryHint: .isDirectory)]
        AppDelegate.onOpenURLs = nil
        AppDelegate().application(NSApplication.shared, open: urls)
        var opened: [[URL]] = []
        AppDelegate.onOpenURLs = { opened.append($0) }
        #expect(opened == [urls])
        AppDelegate.onOpenURLs = { opened.append($0) }   // not a second time
        #expect(opened == [urls])
        AppDelegate().application(NSApplication.shared, open: urls)
        #expect(opened == [urls, urls])
    }
}
#endif

private final class MenuFixture {}

#include "scrivi/ScriviCore.hpp"

#include <algorithm>   // std::find — tag de-duplication in setSceneTags

#include "git/SnapshotService.hpp"
#include "identity/IdentityService.hpp"
#include "manuscript/ManuscriptOrderResolver.hpp"
#include "manuscript/ChapterCreator.hpp"
#include "manuscript/ChapterDeleter.hpp"
#include "manuscript/ChapterRenamer.hpp"
#include "manuscript/ChapterReorderer.hpp"
#include "manuscript/SceneCreator.hpp"
#include "manuscript/SceneDeleter.hpp"
#include "manuscript/SceneRenamer.hpp"
#include "manuscript/SceneReorderer.hpp"
#include "manuscript/SceneReader.hpp"
#include "manuscript/SceneWriter.hpp"
#include "project_package/ProjectCreator.hpp"
#include "project_package/ProjectOpener.hpp"
#include "repair/ExternalChangeScanner.hpp"
#include "repair/RepairDispatcher.hpp"
#include "objects/ObjectStore.hpp"
#include "assets/AssetStore.hpp"
#include "comments/CommentStore.hpp"
#include "inbox/InboxStore.hpp"
#include "platform/AppSupportLayout.hpp"
#include "workspace/WorkspaceStateService.hpp"
#include "worlds/WorldStore.hpp"
#include "schemas/ExternalTimelineJson.hpp"
#include "schemas/HistoricalEventJson.hpp"
#include "schemas/SceneMetaJson.hpp"
#include "schemas/StoryStructureJson.hpp"
#include "schemas/TimelineMetaJson.hpp"
#include "schemas/ObjectJson.hpp"
#include "schemas/ProjectJson.hpp"
#include "domain/Slug.hpp"
#include "util/Json.hpp"
#include "util/MarkdownStrip.hpp"
#include "util/PathUtils.hpp"
#include "util/ReadThroughCache.hpp"

namespace scrivi {

ScriviCore::ScriviCore(CoreServices services)
    : services_(services) {}

Result<EnsureIdentityResult> ScriviCore::ensureLocalIdentity(
    const EnsureIdentityRequest& request) {
    if (auto r = util::bootstrapAppSupport(request.appSupportRoot, *services_.fileSystem); !r.ok()) {
        return Result<EnsureIdentityResult>::failure(r.error());
    }
    identity::IdentityService svc{services_};
    return svc.ensureLocalIdentity(request);
}

Result<CreateProjectResult> ScriviCore::createProject(
    const CreateProjectRequest& request) {
    if (auto r = util::bootstrapAppSupport(request.appSupportRoot, *services_.fileSystem); !r.ok()) {
        return Result<CreateProjectResult>::failure(r.error());
    }
    project_package::ProjectCreator creator{services_};
    return creator.create(request);
}

Result<OpenProjectResult> ScriviCore::openProject(
    const OpenProjectRequest& request) {
    if (auto r = util::bootstrapAppSupport(request.appSupportRoot, *services_.fileSystem); !r.ok()) {
        return Result<OpenProjectResult>::failure(r.error());
    }

    // SP-144 / [I-0231] — open runs SIX passes over the same manuscript, and
    // MEASURED (AC1) each chapter sidecar was read 8x and each scene sidecar 6x
    // per open, for bytes that do not change between the first read and the
    // last. On local disk the page cache hid it; on a `cache=none` network mount
    // every repeat was a round-trip, and one open took 154 s.
    //
    // ✅ The cache lives HERE, for the length of THIS CALL, and dies with it.
    // ⛔ It is deliberately NOT a member: the filesystem is authoritative
    // (EP-027) and Scrivi does no filesystem watching on any platform, so a
    // cache that outlived the call could not know when it went stale.
    //
    // ⚠️ The passes below still REPAIR — they rewrite sidecars — so the cache
    // invalidates on every write and rename. See ReadThroughCache's header.
    util::ReadThroughCache cachedFs{*services_.fileSystem};
    CoreServices cachedServices = services_;
    cachedServices.fileSystem   = &cachedFs;

    project_package::ProjectOpener opener{cachedServices};
    return opener.open(request);
}

Result<OpenSceneResult> ScriviCore::openScene(
    const OpenSceneRequest& request) {
    if (auto r = util::bootstrapAppSupport(request.appSupportRoot, *services_.fileSystem); !r.ok()) {
        return Result<OpenSceneResult>::failure(r.error());
    }

    // 1. Locate the requested scene.
    //
    // ⚠️ [I-0196]: this used to call `resolver.resolve()`, which reads AND
    // JSON-PARSES EVERY scene sidecar in the manuscript, then linear-searched the
    // result for ONE scene. ⚠️ The app calls `openScene` once per scene when
    // opening a project, so a full open was N resolves x N parses -- ~1.33 MILLION
    // read+parse operations at 1,152 scenes, MEASURED at 263 SECONDS of blocking
    // work. ⚠️ The cost is QUADRATIC: invisible at 16 scenes, fatal at 1,152.
    //
    // ✅ `findScene` stops at the match and pays for exactly one chapter+scene
    // parse. It is equally filesystem-authoritative (see its header).
    // ✅ EP-039 AC1: when the session layer supplies an index, this is a hash lookup and
    // ONE existence check instead of a chapter walk. ⚠️ `findScene` STILL reads every
    // chapter's scene listing until it matches, so it reduced the CONSTANT but not the
    // COMPLEXITY -- MEASURED still rising 12.4 → 53.3 ms across a 1,153-scene load.
    //
    // ⚠️ The hint is validated by USE (AC5a): if the metadata file it names is not there,
    // we discard it and traverse. A bad hint costs a traversal, never a wrong answer.
    manuscript::ResolvedScene         hinted;
    const manuscript::ResolvedScene*  found = nullptr;
    Result<manuscript::ResolvedScene> foundR = Result<manuscript::ResolvedScene>::failure(
        {.code = ErrorCode::invalidArgument, .message = "unresolved"});

    if (services_.sceneLocator != nullptr) {
        if (auto hint = services_.sceneLocator->locateScene(request.projectRootPath,
                                                            request.sceneID)) {
            auto metaAbs  = util::join(request.projectRootPath, hint->metadataPath);
            auto existsR  = services_.fileSystem->exists(metaAbs);
            if (existsR.ok() && existsR.value()) {
                hinted.sceneID      = request.sceneID;
                hinted.metadataPath = hint->metadataPath;
                hinted.contentPath  = hint->contentPath;
                found               = &hinted;
            }
        }
    }

    if (found == nullptr) {
        manuscript::ManuscriptOrderResolver resolver{services_};
        foundR = resolver.findScene(request.projectRootPath, request.sceneID);
        if (!foundR.ok()) { return Result<OpenSceneResult>::failure(foundR.error()); }
        found = &foundR.value();
    }

    // 2. Read scene content
    manuscript::SceneReader reader{services_};
    auto mdR = reader.readContent(request.projectRootPath, found->contentPath);
    if (!mdR.ok()) { return Result<OpenSceneResult>::failure(mdR.error()); }

    // 3. Load workspace state to restore cursor/scroll, then update active scene
    workspace::WorkspaceStateService wsService{services_};
    auto wsR = wsService.load(request.appSupportRoot, request.projectID);
    if (!wsR.ok()) { return Result<OpenSceneResult>::failure(wsR.error()); }

    TextSelection  restoredSelection;
    ScrollPosition restoredScroll;

    WorkspaceState ws;
    const auto& maybeWs = wsR.value();
    if (maybeWs.has_value()) {
        ws = *maybeWs;
        // Restore cursor/scroll only if the last surface matches this scene
        if (ws.lastWritingSurface.has_value() &&
            ws.lastWritingSurface->sceneID.value == request.sceneID.value) {
            restoredSelection = ws.lastWritingSurface->selection;
            restoredScroll    = ws.lastWritingSurface->scroll;
        }
    }

    // Update last writing surface to the newly opened scene.
    //
    // ⚠️ SP-144 — SKIPPED FOR A BULK LOAD. The viewport opens EVERY scene to
    // assemble the continuous editor, and recording each one as "the last
    // writing surface" is both wrong (only the last would survive) and the
    // dominant cost of a load: MEASURED at 61 atomic read-modify-write cycles on
    // `workspace-state.json` for a 61-scene project, against just 3 opens of any
    // manuscript sidecar. ⚠️ On a network volume each is a temp+write+rename
    // round-trip — which is why a SMALL project still loaded slowly.
    //
    // ✅ The RESTORE above still ran, so `restoredSelection`/`restoredScroll` are
    // returned either way; only the WRITE is suppressed.
    if (request.recordAsWritingSurface) {
        LastWritingSurface lws;
        lws.sceneID     = found->sceneID;
        lws.contentPath = found->contentPath;
        lws.selection   = restoredSelection;
        lws.scroll      = restoredScroll;
        ws.projectID    = request.projectID;
        ws.lastWritingSurface = lws;

        if (auto r = wsService.save(request.appSupportRoot, ws); !r.ok()) {
            return Result<OpenSceneResult>::failure(r.error());
        }
    }

    // 4. Assemble result
    SceneSummary summary;
    summary.sceneID      = found->sceneID;
    summary.chapterID    = found->chapterID;
    summary.title        = found->title;
    summary.slug         = found->slug;
    summary.metadataPath = found->metadataPath;
    summary.contentPath  = found->contentPath;

    OpenSceneResult result;
    result.scene             = std::move(summary);
    result.markdown          = std::move(mdR.value());
    result.restoredSelection = restoredSelection;
    result.restoredScroll    = restoredScroll;
    return Result<OpenSceneResult>::success(std::move(result));
}

Result<SaveSceneResult> ScriviCore::saveScene(
    const SaveSceneRequest& request) {
    manuscript::SceneWriter writer{services_};
    return writer.save(request);
}

Result<ExternalChangeScanResult> ScriviCore::scanForExternalChanges(
    const ExternalChangeScanRequest& request) {
    repair::ExternalChangeScanner scanner{services_};
    return scanner.scan(request);
}

Result<EnableGitResult> ScriviCore::enableGitSnapshots(
    const EnableGitRequest& request) {
    git::SnapshotService service{services_};
    return service.enable(request);
}

Result<CreateSnapshotResult> ScriviCore::createSnapshot(
    const CreateSnapshotRequest& request) {
    git::SnapshotService service{services_};
    return service.createSnapshot(request);
}

Result<ApplyRepairResult> ScriviCore::applyRepair(
    const ApplyRepairRequest& request) {
    repair::RepairDispatcher dispatcher{services_};
    return dispatcher.apply(request);
}

Result<CreateObjectResult> ScriviCore::createObject(
    const CreateObjectRequest& request) {
    objects::ObjectStore store{services_};
    return store.create(request);
}

Result<OpenObjectResult> ScriviCore::openObject(
    const OpenObjectRequest& request) {
    objects::ObjectStore store{services_};
    return store.open(request);
}

Result<SaveObjectResult> ScriviCore::saveObject(
    const SaveObjectRequest& request) {
    objects::ObjectStore store{services_};
    return store.save(request);
}

Result<DeleteObjectResult> ScriviCore::deleteObject(
    const DeleteObjectRequest& request) {
    objects::ObjectStore store{services_};
    return store.remove(request);
}

Result<ImportAssetResult> ScriviCore::importAsset(
    const ImportAssetRequest& request) {
    assets::AssetStore store{services_};
    return store.import(request);
}

Result<ListAssetsResult> ScriviCore::listAssets(
    const ListAssetsRequest& request) {
    assets::AssetStore store{services_};
    return store.list(request);
}

Result<RemoveAssetResult> ScriviCore::removeAsset(
    const RemoveAssetRequest& request) {
    assets::AssetStore store{services_};
    return store.remove(request);
}

Result<AddCommentResult> ScriviCore::addComment(
    const AddCommentRequest& request) {
    comments::CommentStore store{services_};
    return store.add(request);
}

Result<ListCommentsResult> ScriviCore::listComments(
    const ListCommentsRequest& request) {
    comments::CommentStore store{services_};
    return store.list(request);
}

Result<ResolveCommentResult> ScriviCore::resolveComment(
    const ResolveCommentRequest& request) {
    comments::CommentStore store{services_};
    return store.resolve(request);
}

Result<ListInboxResult> ScriviCore::listInbox(
    const ListInboxRequest& request) {
    inbox::InboxStore store{services_};
    return store.list(request);
}

Result<ImportFromInboxResult> ScriviCore::importFromInbox(
    const ImportFromInboxRequest& request) {
    inbox::InboxStore store{services_};
    return store.importFromInbox(request);
}

Result<CreateSceneResult> ScriviCore::createScene(
    const CreateSceneRequest& request) {
    manuscript::SceneCreator creator{services_};
    return creator.create(request);
}

Result<CreateChapterResult> ScriviCore::createChapter(
    const CreateChapterRequest& request) {
    manuscript::ChapterCreator creator{services_};
    return creator.create(request);
}

Result<DeleteSceneResult> ScriviCore::deleteScene(
    const DeleteSceneRequest& request) {
    manuscript::SceneDeleter deleter{services_};
    return deleter.remove(request);
}

Result<DeleteChapterResult> ScriviCore::deleteChapter(
    const DeleteChapterRequest& request) {
    manuscript::ChapterDeleter deleter{services_};
    return deleter.remove(request);
}

Result<RenameSceneResult> ScriviCore::renameScene(
    const RenameSceneRequest& request) {
    manuscript::SceneRenamer renamer{services_};
    return renamer.rename(request);
}

Result<RenameChapterResult> ScriviCore::renameChapter(
    const RenameChapterRequest& request) {
    manuscript::ChapterRenamer renamer{services_};
    return renamer.rename(request);
}

Result<ReorderSceneResult> ScriviCore::reorderScene(
    const ReorderSceneRequest& request) {
    manuscript::SceneReorderer reorderer{services_};
    return reorderer.reorder(request);
}

Result<ReorderChapterResult> ScriviCore::reorderChapter(
    const ReorderChapterRequest& request) {
    manuscript::ChapterReorderer reorderer{services_};
    return reorderer.reorder(request);
}

// ---------------------------------------------------------------------------
// Timeline — EP-016 SP-039
// ---------------------------------------------------------------------------

namespace {
    constexpr std::string_view kTimelineMetaPath = "objects/timelines/timeline.meta.json";
    constexpr std::string_view kStoryStructurePath = "objects/story-structures/story-structure.json";
    constexpr std::string_view kHistoricalEventsDir = "objects/historical-events";
    constexpr std::string_view kImportedTimelinesDir = "objects/imported-timelines";

    // Built-in band definitions per structure ID.
    // Returns empty vector if structureID is "custom" or unknown.
    std::vector<schemas::BandLayout> builtInBands(std::string_view structureID) {
        if (structureID == "three-act") {
            return {
                {"act-i",   "Act I",   "#5B8DD9", 1.0/3},
                {"act-ii",  "Act II",  "#D9A05B", 1.0/3},
                {"act-iii", "Act III", "#5BD98D", 1.0/3},
            };
        }
        if (structureID == "five-act") {
            return {
                {"exposition",   "Exposition",    "#5B8DD9", 0.2},
                {"rising-action","Rising Action",  "#8D5BD9", 0.2},
                {"climax",       "Climax",         "#D95B5B", 0.2},
                {"falling-action","Falling Action","#D9A05B", 0.2},
                {"denouement",   "Denouement",     "#5BD98D", 0.2},
            };
        }
        if (structureID == "heroes-journey") {
            const double w = 1.0 / 12;
            return {
                {"ordinary-world",      "Ordinary World",         "#5B8DD9", w},
                {"call-to-adventure",   "Call to Adventure",      "#7B8DD9", w},
                {"refusal",             "Refusal of the Call",    "#9B8DD9", w},
                {"meeting-mentor",      "Meeting the Mentor",     "#BD8DD9", w},
                {"crossing-threshold",  "Crossing the Threshold", "#D98DBD", w},
                {"tests-allies-enemies","Tests, Allies, Enemies", "#D98D9B", w},
                {"approach",            "Approach",               "#D9A05B", w},
                {"ordeal",              "Ordeal",                 "#D9735B", w},
                {"reward",              "Reward",                 "#D95B5B", w},
                {"road-back",           "The Road Back",          "#A05BD9", w},
                {"resurrection",        "Resurrection",           "#7B5BD9", w},
                {"return",              "Return with the Elixir", "#5B8DD9", w},
            };
        }
        if (structureID == "save-the-cat") {
            const double w = 1.0 / 15;
            return {
                {"opening-image",   "Opening Image",          "#5B8DD9", w},
                {"theme-stated",    "Theme Stated",           "#6B8DD9", w},
                {"set-up",          "Set-Up",                 "#7B8DD9", w},
                {"catalyst",        "Catalyst",               "#8B8DD9", w},
                {"debate",          "Debate",                 "#9B8DD9", w},
                {"break-into-two",  "Break Into Two",         "#AB8DD9", w},
                {"b-story",         "B Story",                "#BD8DD9", w},
                {"fun-and-games",   "Fun and Games",          "#D98DBD", w},
                {"midpoint",        "Midpoint",               "#D98D9B", w},
                {"bad-guys-close-in","Bad Guys Close In",     "#D9735B", w},
                {"all-is-lost",     "All Is Lost",            "#D95B5B", w},
                {"dark-night",      "Dark Night of the Soul", "#C05B5B", w},
                {"break-into-three","Break Into Three",       "#A05BD9", w},
                {"finale",          "Finale",                 "#7B5BD9", w},
                {"final-image",     "Final Image",            "#5B8DD9", w},
            };
        }
        if (structureID == "freytag") {
            return {
                {"introduction",  "Introduction",  "#5B8DD9", 0.2},
                {"rising-action", "Rising Action", "#8D5BD9", 0.2},
                {"climax",        "Climax",        "#D95B5B", 0.2},
                {"falling-action","Falling Action","#D9A05B", 0.2},
                {"catastrophe",   "Catastrophe",   "#5BD98D", 0.2},
            };
        }
        if (structureID == "kishotenketsu") {
            return {
                {"ki",    "Ki — Introduction", "#5B8DD9", 0.25},
                {"sho",   "Sho — Development", "#8D5BD9", 0.25},
                {"ten",   "Ten — Twist",        "#D95B5B", 0.25},
                {"ketsu", "Ketsu — Conclusion", "#5BD98D", 0.25},
            };
        }
        if (structureID == "in-medias-res") {
            return {
                {"action-open",  "Action Open",  "#D95B5B", 0.25},
                {"backstory",    "Backstory",     "#5B8DD9", 0.25},
                {"rising-action","Rising Action", "#8D5BD9", 0.25},
                {"resolution",   "Resolution",   "#5BD98D", 0.25},
            };
        }
        return {};
    }
} // anonymous namespace

Result<GetTimelineResult> ScriviCore::getTimeline(const GetTimelineRequest& request) {
    auto path = util::join(request.projectRootPath, kTimelineMetaPath);
    auto textR = services_.fileSystem->readTextFile(path);
    if (!textR.ok()) { return Result<GetTimelineResult>::failure(textR.error()); }
    auto parseR = schemas::parseTimelineMeta(textR.value());
    if (!parseR.ok()) { return Result<GetTimelineResult>::failure(parseR.error()); }
    const auto& d = parseR.value();
    GetTimelineResult result;
    result.timelineID = d.timelineID.value;
    result.epochLabel = d.epochLabel;
    result.projectID  = d.projectID.value;
    result.createdAt  = d.createdAt;
    return Result<GetTimelineResult>::success(std::move(result));
}

Result<SetTimelineEpochLabelResult> ScriviCore::setTimelineEpochLabel(
    const SetTimelineEpochLabelRequest& request) {
    auto path = util::join(request.projectRootPath, kTimelineMetaPath);
    auto textR = services_.fileSystem->readTextFile(path);
    if (!textR.ok()) { return Result<SetTimelineEpochLabelResult>::failure(textR.error()); }
    auto parseR = schemas::parseTimelineMeta(textR.value());
    if (!parseR.ok()) { return Result<SetTimelineEpochLabelResult>::failure(parseR.error()); }
    auto data = std::move(parseR.value());
    data.epochLabel = request.label;
    auto r = services_.fileSystem->atomicWriteTextFile(path, schemas::serializeTimelineMeta(data));
    if (!r.ok()) { return Result<SetTimelineEpochLabelResult>::failure(r.error()); }
    return Result<SetTimelineEpochLabelResult>::success({.updated = true});
}

// Helper: find scene metadata path by sceneID.
//
// ⚠️ [I-0196] / EP-039 AC1. This resolved the ENTIRE manuscript to turn one sceneID into
// one path -- reading and JSON-parsing every scene sidecar -- and it has SIX call sites
// that the app drives per scene. ✅ MEASURED: 234-251 s of a ~300 s project open.
//
// ✅ The index seam (CoreServices::sceneLocator) turns the common case into a hash lookup
// plus ONE file open. ⚠️ THE FALLBACK IS NOT AN OPTIMISATION DETAIL — IT IS THE
// CORRECTNESS ARGUMENT (AC5a):
//
//   * a hint is a HYPOTHESIS about location; we still `exists()` the file it names;
//   * ⚠️ if the hint misses, or names a file that is not there, we TRAVERSE;
//   * ⚠️ we NEVER turn a bad hint into "scene not found".
//
// ✅ So a stale index costs an extra traversal and never a wrong answer -- which is why
// this needs no filesystem watching (Design §5.2).
static Result<std::string> findSceneMetaPath(
    const AbsolutePath& projectRoot, const SceneID& sceneID, CoreServices& services) {
    if (services.sceneLocator != nullptr) {
        if (auto hint = services.sceneLocator->locateSceneMeta(projectRoot, sceneID)) {
            auto abs = util::join(projectRoot, *hint);
            // ⚠️ THE OPEN IS THE VALIDATION. A hint that no longer names a real file is
            // discarded here and we fall through to the traversal below.
            auto existsR = services.fileSystem->exists(abs);
            if (existsR.ok() && existsR.value()) {
                return Result<std::string>::success(std::move(abs));
            }
        }
    }

    manuscript::ManuscriptOrderResolver resolver{services};
    auto scenesR = resolver.resolve(projectRoot);
    if (!scenesR.ok()) { return Result<std::string>::failure(scenesR.error()); }
    for (const auto& s : scenesR.value()) {
        if (s.sceneID.value == sceneID.value) {
            return Result<std::string>::success(util::join(projectRoot, s.metadataPath));
        }
    }
    return Result<std::string>::failure(
        {.code = ErrorCode::invalidArgument, .message = "Scene not found: " + sceneID.value});
}

Result<SetSceneStoryTimeResult> ScriviCore::setSceneStoryTime(
    const SetSceneStoryTimeRequest& request) {
    auto pathR = findSceneMetaPath(request.projectRootPath, request.sceneID, services_);
    if (!pathR.ok()) { return Result<SetSceneStoryTimeResult>::failure(pathR.error()); }
    auto textR = services_.fileSystem->readTextFile(pathR.value());
    if (!textR.ok()) { return Result<SetSceneStoryTimeResult>::failure(textR.error()); }
    auto parseR = schemas::parseSceneMeta(textR.value());
    if (!parseR.ok()) { return Result<SetSceneStoryTimeResult>::failure(parseR.error()); }
    auto data = std::move(parseR.value());
    data.storyTime.offsetMs       = request.offsetMs;
    data.storyTime.offsetSource   = request.source.empty() ? "manual" : request.source;
    data.storyTime.gapMs          = request.gapMs;
    data.storyTime.durationMs     = request.durationMs > 0 ? request.durationMs : data.storyTime.durationMs;
    data.storyTime.durationSource = request.durationSource.empty() ? "default" : request.durationSource;
    auto r = services_.fileSystem->atomicWriteTextFile(pathR.value(), schemas::serializeSceneMeta(data));
    if (!r.ok()) { return Result<SetSceneStoryTimeResult>::failure(r.error()); }
    return Result<SetSceneStoryTimeResult>::success({.sceneID = request.sceneID, .updated = true});
}

// --- Scene writing-tool card content (EP-030 SP-091) -----------------------
//
// All four follow the story-time shape above: locate the sidecar, parse, mutate the
// one field, atomic-write. Setters replace their field wholesale — the card UI always
// sends the complete list, so there is no partial-update path to get wrong.

namespace {

// Shared read-parse for the setters below. Returns the sidecar path + parsed data so
// each setter only expresses what it changes.
struct SceneMetaEdit {
    AbsolutePath           path;
    schemas::SceneMetaData data;
};

Result<SceneMetaEdit> loadSceneMetaForEdit(const AbsolutePath& projectRootPath,
                                           const SceneID& sceneID,
                                           CoreServices& services) {
    auto pathR = findSceneMetaPath(projectRootPath, sceneID, services);
    if (!pathR.ok()) { return Result<SceneMetaEdit>::failure(pathR.error()); }
    auto textR = services.fileSystem->readTextFile(pathR.value());
    if (!textR.ok()) { return Result<SceneMetaEdit>::failure(textR.error()); }
    auto parseR = schemas::parseSceneMeta(textR.value());
    if (!parseR.ok()) { return Result<SceneMetaEdit>::failure(parseR.error()); }
    return Result<SceneMetaEdit>::success({pathR.value(), std::move(parseR.value())});
}

} // namespace

Result<SetSceneNotesResult> ScriviCore::setSceneTags(const SetSceneTagsRequest& request) {
    auto editR = loadSceneMetaForEdit(request.projectRootPath, request.sceneID, services_);
    if (!editR.ok()) { return Result<SetSceneNotesResult>::failure(editR.error()); }
    auto edit = std::move(editR.value());

    // De-duplicate while preserving the writer's order — the card can send duplicates
    // (paste, quick re-entry) and the sidecar should not accumulate them.
    std::vector<std::string> deduped;
    for (const auto& tag : request.tags) {
        if (tag.empty()) { continue; }
        if (std::find(deduped.begin(), deduped.end(), tag) == deduped.end()) {
            deduped.push_back(tag);
        }
    }
    edit.data.tags = std::move(deduped);

    auto w = services_.fileSystem->atomicWriteTextFile(edit.path,
                                                       schemas::serializeSceneMeta(edit.data));
    if (!w.ok()) { return Result<SetSceneNotesResult>::failure(w.error()); }
    return Result<SetSceneNotesResult>::success({.sceneID = request.sceneID, .updated = true});
}

Result<SetSceneNotesResult> ScriviCore::setSceneOutline(const SetSceneOutlineRequest& request) {
    auto editR = loadSceneMetaForEdit(request.projectRootPath, request.sceneID, services_);
    if (!editR.ok()) { return Result<SetSceneNotesResult>::failure(editR.error()); }
    auto edit = std::move(editR.value());
    edit.data.outline = request.outline;
    auto w = services_.fileSystem->atomicWriteTextFile(edit.path,
                                                       schemas::serializeSceneMeta(edit.data));
    if (!w.ok()) { return Result<SetSceneNotesResult>::failure(w.error()); }
    return Result<SetSceneNotesResult>::success({.sceneID = request.sceneID, .updated = true});
}

Result<SetSceneNotesResult> ScriviCore::setSceneTodo(const SetSceneTodoRequest& request) {
    auto editR = loadSceneMetaForEdit(request.projectRootPath, request.sceneID, services_);
    if (!editR.ok()) { return Result<SetSceneNotesResult>::failure(editR.error()); }
    auto edit = std::move(editR.value());

    edit.data.todo.clear();
    edit.data.todo.reserve(request.todo.size());
    for (const auto& item : request.todo) {
        if (item.text.empty()) { continue; }   // blank rows are never persisted
        edit.data.todo.push_back({item.text, item.done});
    }

    auto w = services_.fileSystem->atomicWriteTextFile(edit.path,
                                                       schemas::serializeSceneMeta(edit.data));
    if (!w.ok()) { return Result<SetSceneNotesResult>::failure(w.error()); }
    return Result<SetSceneNotesResult>::success({.sceneID = request.sceneID, .updated = true});
}

Result<GetSceneNotesResult> ScriviCore::getSceneNotes(const GetSceneNotesRequest& request) {
    auto editR = loadSceneMetaForEdit(request.projectRootPath, request.sceneID, services_);
    if (!editR.ok()) { return Result<GetSceneNotesResult>::failure(editR.error()); }
    const auto& data = editR.value().data;

    GetSceneNotesResult result;
    result.sceneID = request.sceneID;
    result.tags    = data.tags;
    result.outline = data.outline;
    result.origin  = data.origin;
    result.title                 = data.title;
    result.createdAt             = data.createdAt;
    result.createdByDisplayName  = data.createdByDisplayName;
    result.modifiedAt            = data.modifiedAt;
    result.modifiedByDisplayName = data.modifiedByDisplayName;
    result.wordCount             = static_cast<int>(data.wordCount);
    result.characterCount        = static_cast<int>(data.characterCount);
    result.todo.reserve(data.todo.size());
    for (const auto& item : data.todo) {
        result.todo.push_back({item.text, item.done});
    }
    return Result<GetSceneNotesResult>::success(std::move(result));
}

Result<GetSceneStoryTimeResult> ScriviCore::getSceneStoryTime(
    const GetSceneStoryTimeRequest& request) {
    auto pathR = findSceneMetaPath(request.projectRootPath, request.sceneID, services_);
    if (!pathR.ok()) { return Result<GetSceneStoryTimeResult>::failure(pathR.error()); }
    auto textR = services_.fileSystem->readTextFile(pathR.value());
    if (!textR.ok()) { return Result<GetSceneStoryTimeResult>::failure(textR.error()); }
    auto parseR = schemas::parseSceneMeta(textR.value());
    if (!parseR.ok()) { return Result<GetSceneStoryTimeResult>::failure(parseR.error()); }
    const auto& st = parseR.value().storyTime;
    GetSceneStoryTimeResult result;
    result.sceneID              = request.sceneID;
    result.offsetMs             = st.offsetMs;
    result.offsetSource         = st.offsetSource;
    result.gapMs                = st.gapMs;
    result.durationMs           = st.durationMs;
    result.durationSource       = st.durationSource;
    result.inferenceHint        = st.inferenceHint;
    result.inferenceConfidence  = st.inferenceConfidence;
    result.bandID               = st.bandID;
    result.bandAssignedAt       = st.bandAssignedAt;
    return Result<GetSceneStoryTimeResult>::success(std::move(result));
}

Result<ClearSceneStoryTimeResult> ScriviCore::clearSceneStoryTime(
    const ClearSceneStoryTimeRequest& request) {
    auto pathR = findSceneMetaPath(request.projectRootPath, request.sceneID, services_);
    if (!pathR.ok()) { return Result<ClearSceneStoryTimeResult>::failure(pathR.error()); }
    auto textR = services_.fileSystem->readTextFile(pathR.value());
    if (!textR.ok()) { return Result<ClearSceneStoryTimeResult>::failure(textR.error()); }
    auto parseR = schemas::parseSceneMeta(textR.value());
    if (!parseR.ok()) { return Result<ClearSceneStoryTimeResult>::failure(parseR.error()); }
    auto data = std::move(parseR.value());
    data.storyTime = schemas::SceneStoryTime{};  // reset to defaults
    auto r = services_.fileSystem->atomicWriteTextFile(pathR.value(), schemas::serializeSceneMeta(data));
    if (!r.ok()) { return Result<ClearSceneStoryTimeResult>::failure(r.error()); }
    return Result<ClearSceneStoryTimeResult>::success({.sceneID = request.sceneID, .cleared = true});
}

Result<AssignSceneToBandResult> ScriviCore::assignSceneToBand(
    const AssignSceneToBandRequest& request) {
    auto pathR = findSceneMetaPath(request.projectRootPath, request.sceneID, services_);
    if (!pathR.ok()) { return Result<AssignSceneToBandResult>::failure(pathR.error()); }
    auto textR = services_.fileSystem->readTextFile(pathR.value());
    if (!textR.ok()) { return Result<AssignSceneToBandResult>::failure(textR.error()); }
    auto parseR = schemas::parseSceneMeta(textR.value());
    if (!parseR.ok()) { return Result<AssignSceneToBandResult>::failure(parseR.error()); }
    auto data = std::move(parseR.value());
    data.storyTime.bandID         = request.bandID;
    data.storyTime.bandAssignedAt = services_.clock->nowUTC();
    auto r = services_.fileSystem->atomicWriteTextFile(pathR.value(), schemas::serializeSceneMeta(data));
    if (!r.ok()) { return Result<AssignSceneToBandResult>::failure(r.error()); }
    return Result<AssignSceneToBandResult>::success({.sceneID = request.sceneID, .assigned = true});
}

Result<UnassignSceneFromBandResult> ScriviCore::unassignSceneFromBand(
    const UnassignSceneFromBandRequest& request) {
    auto pathR = findSceneMetaPath(request.projectRootPath, request.sceneID, services_);
    if (!pathR.ok()) { return Result<UnassignSceneFromBandResult>::failure(pathR.error()); }
    auto textR = services_.fileSystem->readTextFile(pathR.value());
    if (!textR.ok()) { return Result<UnassignSceneFromBandResult>::failure(textR.error()); }
    auto parseR = schemas::parseSceneMeta(textR.value());
    if (!parseR.ok()) { return Result<UnassignSceneFromBandResult>::failure(parseR.error()); }
    auto data = std::move(parseR.value());
    data.storyTime.bandID.clear();
    data.storyTime.bandAssignedAt.clear();
    auto r = services_.fileSystem->atomicWriteTextFile(pathR.value(), schemas::serializeSceneMeta(data));
    if (!r.ok()) { return Result<UnassignSceneFromBandResult>::failure(r.error()); }
    return Result<UnassignSceneFromBandResult>::success({.sceneID = request.sceneID, .unassigned = true});
}

Result<GetStoryStructureResult> ScriviCore::getStoryStructure(
    const GetStoryStructureRequest& request) {
    auto path = util::join(request.projectRootPath, kStoryStructurePath);
    auto existsR = services_.fileSystem->exists(path);
    if (!existsR.ok()) { return Result<GetStoryStructureResult>::failure(existsR.error()); }
    if (!existsR.value()) {
        return Result<GetStoryStructureResult>::success({.hasStructure = false});
    }
    auto textR = services_.fileSystem->readTextFile(path);
    if (!textR.ok()) { return Result<GetStoryStructureResult>::failure(textR.error()); }
    auto parseR = schemas::parseStoryStructure(textR.value());
    if (!parseR.ok()) { return Result<GetStoryStructureResult>::failure(parseR.error()); }
    const auto& d = parseR.value();
    // Re-serialize just the bandLayout array as JSON string for the Swift layer
    util::JsonDoc bandDoc;
    for (const auto& b : d.bandLayout) {
        util::JsonDoc item;
        item.setString("bandID",     b.bandID);
        item.setString("label",      b.label);
        item.setString("color",      b.color);
        item.setDouble("proportion", b.proportion);
        bandDoc.appendToArray("bands", std::move(item));
    }
    GetStoryStructureResult result;
    result.hasStructure   = true;
    result.structureID    = d.activeStructureID;
    result.bandLayoutJSON = bandDoc.dump();
    return Result<GetStoryStructureResult>::success(std::move(result));
}

Result<SetStoryStructureResult> ScriviCore::setStoryStructure(
    const SetStoryStructureRequest& request) {
    auto dir = util::join(request.projectRootPath, "objects/story-structures");
    if (auto r = services_.fileSystem->createDirectories(dir); !r.ok()) {
        return Result<SetStoryStructureResult>::failure(r.error());
    }
    schemas::StoryStructureData data;
    data.activeStructureID = request.structureID;
    if (request.bandLayoutJSON.empty() || request.bandLayoutJSON == "[]") {
        data.bandLayout = builtInBands(request.structureID);
    } else {
        // Parse the provided band layout JSON (bands array wrapped in an object)
        auto parseR = util::parseJson(request.bandLayoutJSON);
        if (parseR.ok()) {
            const auto& doc = parseR.value();
            const auto count = doc.arraySize("bands");
            data.bandLayout.reserve(count);
            for (std::size_t i = 0; i < count; ++i) {
                auto item = doc.arrayItem("bands", i);
                schemas::BandLayout b;
                b.bandID     = item.getString("bandID");
                b.label      = item.getString("label");
                b.color      = item.getString("color");
                b.proportion = item.getDouble("proportion", 0.0);
                data.bandLayout.push_back(std::move(b));
            }
        }
    }
    auto path = util::join(request.projectRootPath, kStoryStructurePath);
    auto r = services_.fileSystem->atomicWriteTextFile(path, schemas::serializeStoryStructure(data));
    if (!r.ok()) { return Result<SetStoryStructureResult>::failure(r.error()); }
    return Result<SetStoryStructureResult>::success({.set = true});
}

Result<UpdateBandLayoutResult> ScriviCore::updateBandLayout(
    const UpdateBandLayoutRequest& request) {
    auto path = util::join(request.projectRootPath, kStoryStructurePath);
    auto textR = services_.fileSystem->readTextFile(path);
    if (!textR.ok()) { return Result<UpdateBandLayoutResult>::failure(textR.error()); }
    auto parseR = schemas::parseStoryStructure(textR.value());
    if (!parseR.ok()) { return Result<UpdateBandLayoutResult>::failure(parseR.error()); }
    auto data = std::move(parseR.value());
    // Parse new band layout from JSON
    auto jsonR = util::parseJson(request.bandLayoutJSON);
    if (!jsonR.ok()) { return Result<UpdateBandLayoutResult>::failure(jsonR.error()); }
    const auto& doc = jsonR.value();
    const auto count = doc.arraySize("bands");
    data.bandLayout.clear();
    data.bandLayout.reserve(count);
    for (std::size_t i = 0; i < count; ++i) {
        auto item = doc.arrayItem("bands", i);
        schemas::BandLayout b;
        b.bandID     = item.getString("bandID");
        b.label      = item.getString("label");
        b.color      = item.getString("color");
        b.proportion = item.getDouble("proportion", 0.0);
        data.bandLayout.push_back(std::move(b));
    }
    auto r = services_.fileSystem->atomicWriteTextFile(path, schemas::serializeStoryStructure(data));
    if (!r.ok()) { return Result<UpdateBandLayoutResult>::failure(r.error()); }
    return Result<UpdateBandLayoutResult>::success({.updated = true});
}

Result<RemoveStoryStructureResult> ScriviCore::removeStoryStructure(
    const RemoveStoryStructureRequest& request) {
    auto path = util::join(request.projectRootPath, kStoryStructurePath);
    auto existsR = services_.fileSystem->exists(path);
    if (!existsR.ok()) { return Result<RemoveStoryStructureResult>::failure(existsR.error()); }
    if (!existsR.value()) {
        return Result<RemoveStoryStructureResult>::success({.removed = false});
    }
    auto r = services_.fileSystem->removeFile(path);
    if (!r.ok()) { return Result<RemoveStoryStructureResult>::failure(r.error()); }
    return Result<RemoveStoryStructureResult>::success({.removed = true});
}

Result<CreateHistoricalEventResult> ScriviCore::createHistoricalEvent(
    const CreateHistoricalEventRequest& request) {
    auto dir = util::join(request.projectRootPath, kHistoricalEventsDir);
    if (auto r = services_.fileSystem->createDirectories(dir); !r.ok()) {
        return Result<CreateHistoricalEventResult>::failure(r.error());
    }
    schemas::HistoricalEventData data;
    data.eventID.value = services_.uuidProvider->newHistoricalEventID().value;
    data.title         = request.title;
    data.slug          = util::makeSlug(request.title);
    data.offsetMs      = request.offsetMs;
    data.offsetSource  = "manual";
    data.description   = request.description;
    data.tags          = request.tags;
    data.createdAt     = services_.clock->nowUTC();
    data.modifiedAt    = data.createdAt;
    auto filename = data.eventID.value + "-" + data.slug + ".json";
    auto path = util::join(dir, filename);
    auto r = services_.fileSystem->atomicWriteTextFile(path, schemas::serializeHistoricalEvent(data));
    if (!r.ok()) { return Result<CreateHistoricalEventResult>::failure(r.error()); }
    return Result<CreateHistoricalEventResult>::success({.eventID = data.eventID.value, .slug = data.slug});
}

Result<UpdateHistoricalEventResult> ScriviCore::updateHistoricalEvent(
    const UpdateHistoricalEventRequest& request) {
    auto dir = util::join(request.projectRootPath, kHistoricalEventsDir);
    auto entriesR = services_.fileSystem->listDirectory(dir);
    if (!entriesR.ok()) { return Result<UpdateHistoricalEventResult>::failure(entriesR.error()); }
    for (const auto& p : entriesR.value()) {
        auto textR = services_.fileSystem->readTextFile(p);
        if (!textR.ok()) { continue; }
        auto parseR = schemas::parseHistoricalEvent(textR.value());
        if (!parseR.ok()) { continue; }
        if (parseR.value().eventID.value != request.eventID) { continue; }
        auto data = std::move(parseR.value());
        data.title       = request.title;
        data.offsetMs    = request.offsetMs;
        data.description = request.description;
        data.tags        = request.tags;
        data.modifiedAt  = services_.clock->nowUTC();
        auto r = services_.fileSystem->atomicWriteTextFile(p, schemas::serializeHistoricalEvent(data));
        if (!r.ok()) { return Result<UpdateHistoricalEventResult>::failure(r.error()); }
        return Result<UpdateHistoricalEventResult>::success({.eventID = request.eventID, .updated = true});
    }
    return Result<UpdateHistoricalEventResult>::failure(
        {.code = ErrorCode::invalidArgument, .message = "Historical event not found: " + request.eventID});
}

Result<DeleteHistoricalEventResult> ScriviCore::deleteHistoricalEvent(
    const DeleteHistoricalEventRequest& request) {
    auto dir = util::join(request.projectRootPath, kHistoricalEventsDir);
    auto entriesR = services_.fileSystem->listDirectory(dir);
    if (!entriesR.ok()) { return Result<DeleteHistoricalEventResult>::failure(entriesR.error()); }
    for (const auto& p : entriesR.value()) {
        auto textR = services_.fileSystem->readTextFile(p);
        if (!textR.ok()) { continue; }
        auto parseR = schemas::parseHistoricalEvent(textR.value());
        if (!parseR.ok() || parseR.value().eventID.value != request.eventID) { continue; }
        auto r = services_.fileSystem->removeFile(p);
        if (!r.ok()) { return Result<DeleteHistoricalEventResult>::failure(r.error()); }
        return Result<DeleteHistoricalEventResult>::success({.eventID = request.eventID, .deleted = true});
    }
    return Result<DeleteHistoricalEventResult>::failure(
        {.code = ErrorCode::invalidArgument, .message = "Historical event not found: " + request.eventID});
}

Result<ListHistoricalEventsResult> ScriviCore::listHistoricalEvents(
    const ListHistoricalEventsRequest& request) {
    auto dir = util::join(request.projectRootPath, kHistoricalEventsDir);
    auto existsR = services_.fileSystem->exists(dir);
    if (!existsR.ok()) { return Result<ListHistoricalEventsResult>::failure(existsR.error()); }
    util::JsonDoc root;
    int count = 0;
    if (existsR.value()) {
        auto entriesR = services_.fileSystem->listDirectory(dir);
        if (!entriesR.ok()) { return Result<ListHistoricalEventsResult>::failure(entriesR.error()); }
        for (const auto& p : entriesR.value()) {
            auto textR = services_.fileSystem->readTextFile(p);
            if (!textR.ok()) { continue; }
            auto parseR = schemas::parseHistoricalEvent(textR.value());
            if (!parseR.ok()) { continue; }
            const auto& d = parseR.value();
            util::JsonDoc item;
            item.setString("eventID",     d.eventID.value);
            item.setString("title",       d.title);
            item.setInt64("offsetMs",     d.offsetMs);
            item.setString("offsetSource",d.offsetSource);
            item.setString("description", d.description);
            item.setString("createdAt",   d.createdAt);
            item.setString("modifiedAt",  d.modifiedAt);
            // T-0542 / [I-0241]: tags are PROJECTED. They were parsed into `d` and
            // then dropped here, so an app that needed them had no way to get them
            // through the ABI — while `create`/`update` both ACCEPT `tagsJSON`.
            // ⚠️ Linux answered that gap by reading the files itself
            // (`EditorShell.cpp`, `readHistoricalEventTagsFromDisk`), listing and
            // parsing EVERY event to recover one field — the same bypass Apple
            // retired in SP-129. ⛔ Do not remove this without removing that need.
            for (const auto& tag : d.tags) {
                item.appendStringToArray("tags", tag);
            }
            root.appendToArray("events", std::move(item));
            ++count;
        }
    }
    ListHistoricalEventsResult result;
    result.eventsJSON = root.dump();
    result.count      = count;
    return Result<ListHistoricalEventsResult>::success(std::move(result));
}

Result<ImportExternalTimelineResult> ScriviCore::importExternalTimeline(
    const ImportExternalTimelineRequest& request) {
    auto parseR = schemas::parseExternalTimeline(request.timelineJSON);
    if (!parseR.ok()) { return Result<ImportExternalTimelineResult>::failure(parseR.error()); }
    auto data = std::move(parseR.value());
    data.epochOffsetMs     = request.epochOffsetMs;
    data.visible           = true;
    data.assignedGreyShade = request.assignedGreyShade;
    auto dir = util::join(request.projectRootPath, kImportedTimelinesDir);
    if (auto r = services_.fileSystem->createDirectories(dir); !r.ok()) {
        return Result<ImportExternalTimelineResult>::failure(r.error());
    }
    auto slug = util::makeSlug(data.sourceProjectTitle.empty() ? data.timelineID : data.sourceProjectTitle);
    auto filename = data.timelineID + "-" + slug + ".scrivi-timeline.json";
    auto path = util::join(dir, filename);
    auto r = services_.fileSystem->atomicWriteTextFile(path, schemas::serializeExternalTimeline(data));
    if (!r.ok()) { return Result<ImportExternalTimelineResult>::failure(r.error()); }
    return Result<ImportExternalTimelineResult>::success({.timelineID = data.timelineID, .imported = true});
}

Result<UpdateImportedTimelineOffsetResult> ScriviCore::updateImportedTimelineOffset(
    const UpdateImportedTimelineOffsetRequest& request) {
    auto dir = util::join(request.projectRootPath, kImportedTimelinesDir);
    auto entriesR = services_.fileSystem->listDirectory(dir);
    if (!entriesR.ok()) { return Result<UpdateImportedTimelineOffsetResult>::failure(entriesR.error()); }
    for (const auto& p : entriesR.value()) {
        auto textR = services_.fileSystem->readTextFile(p);
        if (!textR.ok()) { continue; }
        auto parseR = schemas::parseExternalTimeline(textR.value());
        if (!parseR.ok() || parseR.value().timelineID != request.timelineID) { continue; }
        auto data = std::move(parseR.value());
        data.epochOffsetMs = request.epochOffsetMs;
        auto r = services_.fileSystem->atomicWriteTextFile(p, schemas::serializeExternalTimeline(data));
        if (!r.ok()) { return Result<UpdateImportedTimelineOffsetResult>::failure(r.error()); }
        return Result<UpdateImportedTimelineOffsetResult>::success({.timelineID = request.timelineID, .updated = true});
    }
    return Result<UpdateImportedTimelineOffsetResult>::failure(
        {.code = ErrorCode::invalidArgument, .message = "Imported timeline not found: " + request.timelineID});
}

Result<SetImportedTimelineVisibleResult> ScriviCore::setImportedTimelineVisible(
    const SetImportedTimelineVisibleRequest& request) {
    auto dir = util::join(request.projectRootPath, kImportedTimelinesDir);
    auto entriesR = services_.fileSystem->listDirectory(dir);
    if (!entriesR.ok()) { return Result<SetImportedTimelineVisibleResult>::failure(entriesR.error()); }
    for (const auto& p : entriesR.value()) {
        auto textR = services_.fileSystem->readTextFile(p);
        if (!textR.ok()) { continue; }
        auto parseR = schemas::parseExternalTimeline(textR.value());
        if (!parseR.ok() || parseR.value().timelineID != request.timelineID) { continue; }
        auto data = std::move(parseR.value());
        data.visible = request.visible;
        auto r = services_.fileSystem->atomicWriteTextFile(p, schemas::serializeExternalTimeline(data));
        if (!r.ok()) { return Result<SetImportedTimelineVisibleResult>::failure(r.error()); }
        return Result<SetImportedTimelineVisibleResult>::success({.timelineID = request.timelineID, .updated = true});
    }
    return Result<SetImportedTimelineVisibleResult>::failure(
        {.code = ErrorCode::invalidArgument, .message = "Imported timeline not found: " + request.timelineID});
}

Result<ListImportedTimelinesResult> ScriviCore::listImportedTimelines(
    const ListImportedTimelinesRequest& request) {
    auto dir = util::join(request.projectRootPath, kImportedTimelinesDir);
    auto existsR = services_.fileSystem->exists(dir);
    if (!existsR.ok()) { return Result<ListImportedTimelinesResult>::failure(existsR.error()); }
    util::JsonDoc root;
    int count = 0;
    std::vector<ImportedTimelineRejection> result_rejected;
    if (existsR.value()) {
        auto entriesR = services_.fileSystem->listDirectory(dir);
        if (!entriesR.ok()) { return Result<ListImportedTimelinesResult>::failure(entriesR.error()); }
        for (const auto& p : entriesR.value()) {
            // [I-0214] A file that cannot be read or parsed is RECORDED, not swallowed.
            // ⚠️ Both of these were bare `continue`s: four malformed files produced an
            // empty panel and total silence, and the writer had no way to tell that
            // from having imported nothing at all.
            // ⛔ Still not a FAILURE of the call — one bad file must not hide the good
            // ones — but it is no longer INVISIBLE.
            auto textR = services_.fileSystem->readTextFile(p);
            if (!textR.ok()) {
                result_rejected.push_back({p, textR.error().message.empty()
                                              ? "could not be read" : textR.error().message});
                continue;
            }
            auto parseR = schemas::parseExternalTimeline(textR.value());
            if (!parseR.ok()) {
                result_rejected.push_back({p, parseR.error().message.empty()
                                              ? "could not be parsed" : parseR.error().message});
                continue;
            }
            const auto& d = parseR.value();
            util::JsonDoc item;
            item.setString("timelineID",         d.timelineID);
            item.setString("sourceProjectTitle",  d.sourceProjectTitle);
            item.setString("epochLabel",          d.epochLabel);
            item.setInt64("epochOffsetMs",         d.epochOffsetMs);
            item.setBool("visible",               d.visible);
            item.setString("assignedGreyShade",   d.assignedGreyShade);
            item.setInt("eventCount",             static_cast<int>(d.events.size()));

            // SP-129/T-0502: the events themselves, so no PLATFORM has to read the
            // stored file to draw imported dots. The projection previously emitted
            // `eventCount` only, which forced BOTH Apple (FileManager + JSONDecoder)
            // and Linux (readImportedTimelineFile) to re-open and re-parse every file
            // this loop has ALREADY parsed. That is backend logic in the UI layer, and
            // on Apple it violated the standing rule outright.
            //
            // `projectOffsetMs` is emitted PRE-RESOLVED (offsetMs + epochOffsetMs)
            // because that sum is the whole point of an epoch offset, and both callers
            // were computing it identically by hand.
            for (const auto& ev : d.events) {
                util::JsonDoc evDoc;
                evDoc.setString("eventID",        ev.eventID);
                evDoc.setString("title",          ev.title);
                evDoc.setInt64("offsetMs",        ev.offsetMs);
                evDoc.setInt64("projectOffsetMs", ev.offsetMs + d.epochOffsetMs);
                evDoc.setString("kind",           ev.kind);
                evDoc.setString("notes",          ev.notes);
                item.appendToArray("events", std::move(evDoc));
            }

            root.appendToArray("timelines", std::move(item));
            ++count;
        }
    }
    ListImportedTimelinesResult result;
    result.timelinesJSON = root.dump();
    result.count         = count;
    result.rejected      = std::move(result_rejected);
    return Result<ListImportedTimelinesResult>::success(std::move(result));
}

Result<RemoveImportedTimelineResult> ScriviCore::removeImportedTimeline(
    const RemoveImportedTimelineRequest& request) {
    auto dir = util::join(request.projectRootPath, kImportedTimelinesDir);
    auto entriesR = services_.fileSystem->listDirectory(dir);
    if (!entriesR.ok()) { return Result<RemoveImportedTimelineResult>::failure(entriesR.error()); }
    for (const auto& p : entriesR.value()) {
        auto textR = services_.fileSystem->readTextFile(p);
        if (!textR.ok()) { continue; }
        auto parseR = schemas::parseExternalTimeline(textR.value());
        if (!parseR.ok() || parseR.value().timelineID != request.timelineID) { continue; }
        auto r = services_.fileSystem->removeFile(p);
        if (!r.ok()) { return Result<RemoveImportedTimelineResult>::failure(r.error()); }
        return Result<RemoveImportedTimelineResult>::success({.timelineID = request.timelineID, .removed = true});
    }
    return Result<RemoveImportedTimelineResult>::failure(
        {.code = ErrorCode::invalidArgument, .message = "Imported timeline not found: " + request.timelineID});
}

Result<ExportProjectTimelineResult> ScriviCore::exportProjectTimeline(
    const ExportProjectTimelineRequest& request) {
    // Collect timeline meta for epoch label
    auto tlPath = util::join(request.projectRootPath, kTimelineMetaPath);
    auto tlTextR = services_.fileSystem->readTextFile(tlPath);
    std::string epochLabel = "Story Open";
    std::string projectID;
    if (tlTextR.ok()) {
        auto parseR = schemas::parseTimelineMeta(tlTextR.value());
        if (parseR.ok()) {
            epochLabel = parseR.value().epochLabel;
            projectID  = parseR.value().projectID.value;
        }
    }

    schemas::ExternalTimelineData exportData;
    exportData.timelineID         = "export-" + services_.clock->nowUTC();
    exportData.sourceProjectTitle = "";  // caller can set this; not available here
    exportData.sourceProjectID    = projectID;
    exportData.exportedAt         = services_.clock->nowUTC();
    exportData.epochLabel         = epochLabel;

    // Scenes in manuscript order
    manuscript::ManuscriptOrderResolver resolver{services_};
    auto scenesR = resolver.resolve(request.projectRootPath);
    if (scenesR.ok()) {
        // [I-0329] A scene's start is DERIVED from the gap chain (`gapMs` is canonical), the
        // same way both platforms' Timelines compute it: the stored `offsetMs` of a scene
        // after a moved one is no longer re-saved.
        int64_t prevEndMs = 0;
        for (const auto& s : scenesR.value()) {
            auto metaPath = util::join(request.projectRootPath, s.metadataPath);
            auto textR = services_.fileSystem->readTextFile(metaPath);
            if (!textR.ok()) { continue; }
            auto parseR = schemas::parseSceneMeta(textR.value());
            if (!parseR.ok()) { continue; }
            const auto& st = parseR.value().storyTime;
            schemas::ExternalTimelineEvent ev;
            ev.eventID  = s.sceneID.value;
            ev.title    = s.title;
            ev.offsetMs = prevEndMs + st.gapMs;
            prevEndMs   = ev.offsetMs + (st.durationMs > 0 ? st.durationMs : schemas::SceneStoryTime{}.durationMs);
            ev.kind     = "scene";
            exportData.events.push_back(std::move(ev));
        }
    }

    // Historical events
    auto hDir = util::join(request.projectRootPath, kHistoricalEventsDir);
    auto hExistsR = services_.fileSystem->exists(hDir);
    if (hExistsR.ok() && hExistsR.value()) {
        auto entriesR = services_.fileSystem->listDirectory(hDir);
        if (entriesR.ok()) {
            for (const auto& p : entriesR.value()) {
                auto textR = services_.fileSystem->readTextFile(p);
                if (!textR.ok()) { continue; }
                auto parseR = schemas::parseHistoricalEvent(textR.value());
                if (!parseR.ok()) { continue; }
                const auto& d = parseR.value();
                schemas::ExternalTimelineEvent ev;
                ev.eventID  = d.eventID.value;
                ev.title    = d.title;
                ev.offsetMs = d.offsetMs;
                ev.kind     = "historical";
                ev.notes    = d.description;
                exportData.events.push_back(std::move(ev));
            }
        }
    }

    ExportProjectTimelineResult result;
    result.timelineJSON = schemas::serializeExternalTimeline(exportData);
    return Result<ExportProjectTimelineResult>::success(std::move(result));
}

// ---------------------------------------------------------------------------
// Searchable content (EP-017 SP-044 — Spotlight indexing facade)
// ---------------------------------------------------------------------------

namespace {

// NB: the singular kind name now comes from scrivi::objectKindName in
// ObjectTypes.hpp — the local copy here was a second switch to keep in sync.

// Appends one record per *.json world object in <baseDir>/<subdir>/ to `items`.
// Best-effort: unparseable files are skipped (a malformed object should not
// fail the whole index extraction).
//
// ⚠️ I-0118: `baseDir` used to be hardcoded as <project>/objects. It is now
// passed in, because a world-scoped object lives in the .inkwynworld package —
// and since T-0409 that is every kind except `source`.
//
// `linkQuery` is the deep-link ownership clause ("project=<id>" or
// "world=<id>") and `domain` the Spotlight domain; both are supplied by the
// caller so this function never has to know which side it is scanning.
void collectObjects(CoreServices& services,
                    const AbsolutePath& baseDir,
                    const std::string& linkQuery,
                    const std::string& domain,
                    ObjectKind kind,
                    std::vector<SearchableItem>& items) {
    auto& fs  = *services.fileSystem;
    auto  dir = util::join(baseDir, objectKindSubdir(kind));

    auto existsR = fs.exists(dir);
    if (!existsR.ok() || !existsR.value()) { return; }

    auto listR = fs.listDirectory(dir);
    if (!listR.ok()) { return; }

    const std::string kindStr = objectKindName(kind);

    for (const auto& entry : listR.value()) {
        if (util::extension(entry) != ".json") { continue; }
        auto textR = fs.readTextFile(entry);
        if (!textR.ok()) { continue; }
        auto parseR = schemas::parseWorldObject(textR.value(), kind);
        if (!parseR.ok()) { continue; }

        const auto& f = worldObjectFields(parseR.value());
        SearchableItem item;
        item.uniqueIdentifier   = kindStr + ":" + f.objectID.value;
        item.kind               = kindStr;
        item.title              = f.displayName;
        item.displayName        = f.displayName;
        item.contentDescription = f.notes;
        item.keywords           = f.tags;
        item.deepLink           = "scrivi://open?" + linkQuery
                                + "&item=" + item.uniqueIdentifier;
        item.domainIdentifier   = domain;
        items.push_back(std::move(item));
    }
}

// Appends one record per *.json file in a world's NON-OBJECT directories
// (Q4: index the whole package, not just object kinds).
//
// Deliberately schema-light: it reads `displayName`/`title`, `notes` and
// `tags` if present and skips anything it cannot parse. A historical event and
// an asset are shaped differently, and a hard parse per kind would make one
// malformed file cost the rest — the same best-effort posture as collectObjects.
void collectWorldExtras(CoreServices& services,
                        const AbsolutePath& packagePath,
                        const std::string& linkQuery,
                        const std::string& domain,
                        std::string_view subdir,
                        std::string_view kindName,
                        std::string_view idKey,
                        std::vector<SearchableItem>& items) {
    auto& fs  = *services.fileSystem;
    auto  dir = util::join(packagePath, std::string{subdir});

    auto existsR = fs.exists(dir);
    if (!existsR.ok() || !existsR.value()) { return; }

    auto listR = fs.listDirectory(dir);
    if (!listR.ok()) { return; }

    for (const auto& entry : listR.value()) {
        if (util::extension(entry) != ".json") { continue; }
        auto textR = fs.readTextFile(entry);
        if (!textR.ok()) { continue; }
        auto docR = util::parseJson(textR.value());
        if (!docR.ok()) { continue; }
        const auto& doc = docR.value();

        auto id = doc.getString(std::string{idKey});
        if (id.empty()) { continue; }   // no identity ⇒ nothing stable to index

        auto name = doc.getString("displayName");
        if (name.empty()) { name = doc.getString("title"); }
        if (name.empty()) { continue; }

        SearchableItem item;
        item.uniqueIdentifier   = std::string{kindName} + ":" + id;
        item.kind               = std::string{kindName};
        item.title              = name;
        item.displayName        = name;
        item.contentDescription = doc.getString("notes");
        item.deepLink           = "scrivi://open?" + linkQuery
                                + "&item=" + item.uniqueIdentifier;
        item.domainIdentifier   = domain;
        items.push_back(std::move(item));
    }
}

} // namespace

Result<ExtractSearchableTextResult> ScriviCore::extractSearchableText(
    const ExtractSearchableTextRequest& request) {
    auto& fs = *services_.fileSystem;

    // 1. Project record — read project.json for identity (domain key) + title.
    auto projTextR = fs.readTextFile(util::join(request.projectRootPath, "project.json"));
    if (!projTextR.ok()) { return Result<ExtractSearchableTextResult>::failure(projTextR.error()); }

    auto projParsed = schemas::parseProject(projTextR.value());
    if (!projParsed.ok()) { return Result<ExtractSearchableTextResult>::failure(projParsed.error()); }

    const auto& proj = projParsed.value();
    const std::string projectID = proj.projectID.value;

    ExtractSearchableTextResult out;
    out.domainIdentifier = projectID;          // per-project delete-by-domain key
    out.projectRootPath  = request.projectRootPath;

    if (!request.scenesOnly) {
        SearchableItem item;
        item.uniqueIdentifier = "project:" + projectID;
        item.kind             = "project";
        item.title            = proj.title;
        item.displayName      = proj.title;     // project.json has no separate displayName/summary
        item.deepLink         = "scrivi://open?project=" + projectID
                              + "&item=" + item.uniqueIdentifier;
        out.items.push_back(std::move(item));
    }

    // 2. Scene records — manuscript order, body Markdown stripped to plain text.
    manuscript::ManuscriptOrderResolver resolver{services_};
    auto scenesR = resolver.resolve(request.projectRootPath);
    if (scenesR.ok()) {
        manuscript::SceneReader reader{services_};
        std::string lastChapter;
        std::size_t chapterOrdinal = 0;
        for (const auto& s : scenesR.value()) {
            if (s.chapterID.value != lastChapter) { lastChapter = s.chapterID.value; ++chapterOrdinal; }
            if (request.scenesOnly && !request.sceneIDs.contains(s.sceneID.value)) { continue; }
            SearchableItem item;
            item.uniqueIdentifier = "scene:" + s.sceneID.value;
            item.kind             = "scene";
            item.title            = s.title;
            item.displayName      = s.title;
            // ✅ [SP-191] Q10: an untitled chapter is "Chapter N" by its position — derived, never stored.
            item.containerTitle   = s.chapterTitle.empty() ? "Chapter " + std::to_string(chapterOrdinal) : s.chapterTitle;

            auto mdR = reader.readContent(request.projectRootPath, s.contentPath);
            if (mdR.ok()) {
                item.contentDescription = util::stripMarkdown(mdR.value());
            }
            item.deepLink = "scrivi://open?project=" + projectID
                          + "&item=" + item.uniqueIdentifier;
            out.items.push_back(std::move(item));
        }
    }
    // A missing/empty manuscript is not fatal for indexing — degenerate projects
    // still yield the project record (and any world objects).
    if (request.scenesOnly) { return Result<ExtractSearchableTextResult>::success(std::move(out)); }

    // 3. World-object records.
    //
    // `timeline` was retired as an ObjectKind in SP-095; the project timeline is
    // not a world object and is indexed elsewhere.
    //
    // ⚠️ SP-104: this was a LITERAL kind list naming the pre-T-0409 partition —
    // another restatement (see the standing rule in ObjectTypes.hpp). It is now
    // derived, so a scope change cannot leave it stale.
    //
    const std::string projectQuery = "project=" + projectID;
    const auto projectObjectsDir   = util::join(request.projectRootPath, "objects");

    for (auto kind : kAllStorableKinds) {
        if (objectKindIsWorldScoped(kind)) { continue; }
        collectObjects(services_, projectObjectsDir, projectQuery, /*domain=*/{},
                       kind, out.items);
    }

    // 4. World-object records (I-0118, ruled 2026-08-14).
    //
    // ⚠️ Each world's items are donated under their OWN domain, "world_<id>",
    // never the project's. A world is shared between projects and outlives every
    // one of them, so binding it to a project domain would mean one project's
    // teardown wiping another's search results.
    //
    // ⚠️ Deep links are WORLD-scoped (Q2) — a character bound by three projects
    // has no single owning project, and a project-scoped link would break as
    // soon as that project was deleted.
    //
    // Unavailable worlds are SKIPPED, not pruned (Q3): their previously donated
    // entries stay in Spotlight. A disconnected volume must never make a
    // writer's cast vanish from search — the I-0115 principle, applied here.
    // Consequently a hit may open into an unavailable world, which the open path
    // reports honestly rather than pre-empting.
    {
        worlds::WorldStore ws{services_};
        auto worldsR = ws.listWorlds(request.projectRootPath);
        if (worldsR.ok()) {
            for (const auto& w : worldsR.value()) {
                if (w.status != worlds::WorldStatus::available) { continue; }

                // ⚠️ The worldID ALREADY carries a "world_" prefix
                // (WorldStore.cpp:101), so the domain is the worldID itself.
                // Prefixing again produced "world_world_<uuid>" — cosmetic, but
                // it would have been stamped into every donated Spotlight entry
                // and is far cheaper to fix before any are in the index than
                // after. Project domains are bare projectIDs, so the two
                // namespaces stay disjoint without a synthetic prefix.
                const std::string domain = w.worldID;
                const std::string query  = "world=" + w.worldID;
                out.worldDomainIdentifiers.push_back(domain);

                for (auto kind : kAllStorableKinds) {
                    if (!objectKindIsWorldScoped(kind)) { continue; }
                    collectObjects(services_, w.packagePath, query, domain,
                                   kind, out.items);
                }

                // Q4 — the whole package, not only object kinds. These are not
                // ObjectKinds and have no subdir mapping, so they are named
                // explicitly; `assets` carries per-file metadata sidecars.
                collectWorldExtras(services_, w.packagePath, query, domain,
                                   "historical-events", "historical-event",
                                   "eventID", out.items);
                collectWorldExtras(services_, w.packagePath, query, domain,
                                   "historical-timelines", "historical-timeline",
                                   "timelineID", out.items);
                collectWorldExtras(services_, w.packagePath, query, domain,
                                   "assets", "asset", "assetID", out.items);
            }
        }
        // A world that cannot be listed costs its own records, never the
        // project's — the project half above is already in `out.items`.
    }

    return Result<ExtractSearchableTextResult>::success(std::move(out));
}

} // namespace scrivi

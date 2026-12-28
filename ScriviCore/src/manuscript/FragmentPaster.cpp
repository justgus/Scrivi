#include "manuscript/FragmentPaster.hpp"

#include "manuscript/ChapterCreator.hpp"
#include "manuscript/ChapterDeleter.hpp"
#include "manuscript/ChapterRenamer.hpp"
#include "manuscript/ManuscriptOrderResolver.hpp"
#include "manuscript/SceneCreator.hpp"
#include "manuscript/SceneDeleter.hpp"
#include "manuscript/SceneReader.hpp"
#include "manuscript/SceneRenamer.hpp"
#include "manuscript/SceneWriter.hpp"
#include "schemas/SceneMetaJson.hpp"
#include "util/PathUtils.hpp"

#include <memory>
#include <optional>
#include <unordered_map>

namespace scrivi::manuscript {

namespace {

Error invalidArg(std::string message)
{
    return Error{ErrorCode::invalidArgument, std::move(message), "", ""};
}

} // namespace

FragmentPaster::FragmentPaster(CoreServices& services)
    : services_(services) {}

namespace {

// The whole manuscript, resolved from disk, as a lookup (the overloads without one).
Result<FragmentPaster::SceneLookup> resolvingLookup(CoreServices& services, const AbsolutePath& root)
{
    ManuscriptOrderResolver resolver{services};
    auto resolvedR = resolver.resolve(root);
    if (!resolvedR.ok())
        return Result<FragmentPaster::SceneLookup>::failure(resolvedR.error());
    auto byID = std::make_shared<std::unordered_map<std::string, ResolvedScene>>();
    for (const auto& s : resolvedR.value())
        byID->emplace(s.sceneID.value, s);
    return Result<FragmentPaster::SceneLookup>::success([byID](const SceneID& id) -> std::optional<ResolvedScene> {
        const auto it = byID->find(id.value);
        return it == byID->end() ? std::nullopt : std::optional<ResolvedScene>{it->second};
    });
}

}   // namespace

Result<PasteFragmentResult> FragmentPaster::paste(const PasteFragmentRequest& request)
{
    using R = Result<PasteFragmentResult>;
    if (request.fragment.pieces.empty())
        return R::failure(invalidArg("empty fragment: nothing to paste"));
    auto lookup = resolvingLookup(services_, request.projectRootPath);
    if (!lookup.ok())
        return R::failure(lookup.error());
    return paste(request, lookup.value());
}

Result<PasteFragmentResult> FragmentPaster::paste(const PasteFragmentRequest& request, const SceneLookup& lookup)
{
    using R = Result<PasteFragmentResult>;

    const Fragment& frag = request.fragment;
    if (frag.pieces.empty())
        return R::failure(invalidArg("empty fragment: nothing to paste"));

    const AbsolutePath& root = request.projectRootPath;

    // Locate the caret's scene (identity + paths + chapter).
    const std::optional<ResolvedScene> found = lookup(request.caretSceneID);
    if (!found)
        return R::failure(invalidArg("caret scene not in manuscript: " + request.caretSceneID.value));
    const ResolvedScene target = *found;

    // Read the target body and split it at the caret.
    SceneReader reader{services_};
    auto bodyR = reader.readContent(root, target.contentPath);
    if (!bodyR.ok())
        return R::failure(bodyR.error());
    const std::string& body = bodyR.value();
    if (request.caretByteOffset > body.size())
        return R::failure(invalidArg("caret byte offset past end of scene body"));
    const std::string head = body.substr(0, request.caretByteOffset);
    const std::string tail = body.substr(request.caretByteOffset);

    SceneCreator   sceneCreator{services_};
    ChapterCreator chapterCreator{services_};
    SceneWriter    writer{services_};
    SceneRenamer   sceneRenamer{services_};
    ChapterRenamer chapterRenamer{services_};

    // Apply a captured title to a freshly-created scene (T-0357). Empty title = leave as created
    // (a scene born untitled stays untitled). metaPath is the scene.meta.json relative path.
    auto applySceneTitle = [&](const RelativePath& metaPath, const std::string& title) -> Result<void> {
        if (title.empty()) return Result<void>::success();
        RenameSceneRequest rn;
        rn.projectRootPath = root;
        rn.metadataPath    = metaPath;
        rn.newTitle        = title;
        auto r = sceneRenamer.rename(rn);
        if (!r.ok()) return Result<void>::failure(r.error());
        return Result<void>::success();
    };
    // ✅ SP-220 Q4: an import's seed gives a freshly-created scene its outline, tags and status.
    auto applySceneSeed = [&](const RelativePath& metaPath, const std::string& seed) -> Result<void> {
        if (seed.empty()) return Result<void>::success();
        auto parsedSeed = schemas::parseSceneMeta(seed);
        if (!parsedSeed.ok()) return Result<void>::failure(parsedSeed.error());
        const auto abs = util::join(root, metaPath);
        auto text = services_.fileSystem->readTextFile(abs);
        if (!text.ok()) return Result<void>::failure(text.error());
        auto meta = schemas::parseSceneMeta(text.value());
        if (!meta.ok()) return Result<void>::failure(meta.error());
        meta.value().outline = parsedSeed.value().outline;
        meta.value().tags    = parsedSeed.value().tags;
        meta.value().status  = parsedSeed.value().status;
        meta.value().todo    = parsedSeed.value().todo;     // [SP-302] Q15, Q6
        meta.value().origin  = parsedSeed.value().origin;
        return services_.fileSystem->atomicWriteTextFile(abs, schemas::serializeSceneMeta(meta.value()));
    };
    // Apply a captured chapter title to a freshly-created chapter (T-0357).
    auto applyChapterTitle = [&](const RelativePath& metaPath, const std::string& title) -> Result<void> {
        if (title.empty()) return Result<void>::success();
        RenameChapterRequest rn;
        rn.projectRootPath = root;
        rn.metadataPath    = metaPath;
        rn.newTitle        = title;
        auto r = chapterRenamer.rename(rn);
        if (!r.ok()) return Result<void>::failure(r.error());
        return Result<void>::success();
    };

    // Small helper: persist `text` into a scene given its identity + paths.
    std::map<std::string, std::string> written;
    auto saveBody = [&](const SceneID& id, const RelativePath& metaPath,
                        const RelativePath& contentPath, const std::string& text) -> Result<void> {
        SaveSceneRequest sv;
        sv.projectID         = request.projectID;
        sv.projectRootPath   = root;
        sv.appSupportRoot    = request.appSupportRoot;
        sv.sceneID           = id;
        sv.sceneMetadataPath = metaPath;
        sv.sceneContentPath  = contentPath;
        sv.markdown          = text;
        sv.author            = request.author;
        auto r = writer.save(sv);
        if (!r.ok()) return Result<void>::failure(r.error());
        written[id.value] = text;   // [I-0297]
        return Result<void>::success();
    };

    PasteFragmentResult result;
    result.targetSceneID = target.sceneID;

    // The "running insertion point": the scene the NEXT piece appends after / the scene whose
    // body the trailing tail-suffix is appended to. Starts at the target scene.
    SceneID      runSceneID       = target.sceneID;
    RelativePath runSceneMetaPath = target.metadataPath;
    RelativePath runSceneContent  = target.contentPath;
    std::string  runSceneBody;              // the body we will write to runScene at the end
    ChapterID    runChapterID     = target.chapterID;

    // Piece 0 (opensWith None) is the leading/head partial: its text extends the head, and the
    // target scene's new body becomes head + piece0.text (the tail is dealt with at the end).
    // The join is DIRECT concatenation, not a blank-line seam: the caret sits mid-text, so a
    // flat-document insert continues the paragraph (user-ruled 2026-07-27). A blank-line seam
    // is never used in paste — each cross-boundary piece becomes its own scene, so the scene
    // split IS the boundary.
    runSceneBody = head + frag.pieces.front().text;
    if (request.firstPieceNamesTarget) {
        auto st = applySceneTitle(target.metadataPath, frag.pieces.front().sceneTitle);
        if (!st.ok()) return R::failure(st.error());
        auto sd = applySceneSeed(target.metadataPath, frag.pieces.front().sceneMeta);
        if (!sd.ok()) return R::failure(sd.error());
    }

    // Subsequent pieces each create a scene or a chapter after the running insertion point.
    for (std::size_t i = 1; i < frag.pieces.size(); ++i) {
        const FragmentPiece& piece = frag.pieces[i];
        if (request.onPiece) request.onPiece(i);

        if (piece.opensWith == OpensWith::Chapter) {
            // Flush the running scene body before moving on, so createChapter sees a coherent tree.
            auto w = saveBody(runSceneID, runSceneMetaPath, runSceneContent, runSceneBody);
            if (!w.ok()) return R::failure(w.error());

            CreateChapterRequest chReq;
            chReq.projectRootPath = root;
            chReq.appSupportRoot  = request.appSupportRoot;
            chReq.projectID       = request.projectID;
            chReq.author          = request.author;
            chReq.afterChapterID  = runChapterID;
            auto ch = chapterCreator.create(chReq);
            if (!ch.ok()) return R::failure(ch.error());

            result.createdChapterIDs.push_back(ch.value().chapterID);
            result.createdSceneIDs.push_back(ch.value().firstSceneID);

            // Restore the captured chapter + first-scene titles (T-0357). A chapter piece carries
            // both its chapterTitle and (as any piece) its sceneTitle for the scene it opens.
            auto ct = applyChapterTitle(ch.value().chapterMetadataPath, piece.chapterTitle);
            if (!ct.ok()) return R::failure(ct.error());
            auto st = applySceneTitle(ch.value().firstSceneMetadataPath, piece.sceneTitle);
            if (!st.ok()) return R::failure(st.error());
            auto sd = applySceneSeed(ch.value().firstSceneMetadataPath, piece.sceneMeta);
            if (!sd.ok()) return R::failure(sd.error());

            runChapterID     = ch.value().chapterID;
            runSceneID       = ch.value().firstSceneID;
            runSceneMetaPath = ch.value().firstSceneMetadataPath;
            runSceneContent  = ch.value().firstSceneContentPath;
            runSceneBody     = piece.text;
        } else {
            // opensWith Scene (or None, which only ever applies to piece 0): a new scene in the
            // running chapter, immediately after the running scene.
            auto w = saveBody(runSceneID, runSceneMetaPath, runSceneContent, runSceneBody);
            if (!w.ok()) return R::failure(w.error());

            CreateSceneRequest scReq;
            scReq.projectRootPath = root;
            scReq.appSupportRoot  = request.appSupportRoot;
            scReq.projectID       = request.projectID;
            scReq.chapterID       = runChapterID;
            scReq.afterSceneID    = runSceneID;
            scReq.author          = request.author;
            auto sc = sceneCreator.create(scReq);
            if (!sc.ok()) return R::failure(sc.error());

            result.createdSceneIDs.push_back(sc.value().sceneID);

            // Restore the captured scene title (T-0357).
            auto st = applySceneTitle(sc.value().metadataPath, piece.sceneTitle);
            if (!st.ok()) return R::failure(st.error());
            auto sd = applySceneSeed(sc.value().metadataPath, piece.sceneMeta);
            if (!sd.ok()) return R::failure(sd.error());

            runSceneID       = sc.value().sceneID;
            runSceneMetaPath = sc.value().metadataPath;
            runSceneContent  = sc.value().contentPath;
            runSceneBody     = piece.text;
        }
    }

    // The target scene's tail-suffix follows the WHOLE pasted run: append it to the running
    // insertion point (after the last piece's text). Flat-document model — direct concatenation
    // (the tail continues the text where the last piece left off, no paragraph break).
    runSceneBody = runSceneBody + tail;

    // Persist the final running scene body.
    auto w = saveBody(runSceneID, runSceneMetaPath, runSceneContent, runSceneBody);
    if (!w.ok()) return R::failure(w.error());

    result.writtenTexts = std::move(written);
    // [I-0297]: the write's own report of what it changed — never looked up from a cached index.
    result.affectedChapterIDs.push_back(target.chapterID);
    for (const auto& id : result.createdChapterIDs) result.affectedChapterIDs.push_back(id);
    return R::success(std::move(result));
}

Result<UncutPasteResult> FragmentPaster::uncutPaste(const UncutPasteRequest& request)
{
    using R = Result<UncutPasteResult>;
    if (request.fragment.pieces.empty())
        return R::failure(invalidArg("empty fragment: nothing to un-paste"));
    auto lookup = resolvingLookup(services_, request.projectRootPath);
    if (!lookup.ok())
        return R::failure(lookup.error());
    return uncutPaste(request, lookup.value());
}

Result<UncutPasteResult> FragmentPaster::uncutPaste(const UncutPasteRequest& request, const SceneLookup& lookup)
{
    using R = Result<UncutPasteResult>;

    const Fragment& frag = request.fragment;
    if (frag.pieces.empty())
        return R::failure(invalidArg("empty fragment: nothing to un-paste"));

    const AbsolutePath& root = request.projectRootPath;

    // ✅ [I-0297]: the target and every created scene, each looked up ONCE and all of them BEFORE any delete — so every
    // later answer (the chapters a deleted scene was in) is the pre-write one the write itself used.
    std::unordered_map<std::string, std::optional<ResolvedScene>> looked;
    auto findScene = [&](const std::string& id) -> const ResolvedScene* {
        auto it = looked.find(id);
        if (it == looked.end()) it = looked.emplace(id, lookup(SceneID{id})).first;
        return it->second ? &*it->second : nullptr;
    };
    (void)findScene(request.targetSceneID.value);
    for (const auto& sid : request.createdSceneIDs) (void)findScene(sid.value);

    const ResolvedScene* target = findScene(request.targetSceneID.value);
    if (target == nullptr)
        return R::failure(invalidArg("target scene not in manuscript: " + request.targetSceneID.value));

    SceneReader reader{services_};

    // Restore the target's original head: paste made target = head + piece0.text, so strip the
    // trailing piece0.text (by byte length) to recover `head`.
    auto targetBodyR = reader.readContent(root, target->contentPath);
    if (!targetBodyR.ok())
        return R::failure(targetBodyR.error());
    const std::string& targetBody = targetBodyR.value();
    const std::string& firstPieceText = frag.pieces.front().text;
    if (targetBody.size() < firstPieceText.size() ||
        targetBody.compare(targetBody.size() - firstPieceText.size(),
                           firstPieceText.size(), firstPieceText) != 0)
        return R::failure(invalidArg("target scene does not end with the pasted head text — "
                                     "not a state this fragment's paste produced"));
    const std::string head = targetBody.substr(0, targetBody.size() - firstPieceText.size());

    // Restore the original tail: the paste appended the target's tail after the LAST piece's text
    // in the last created scene (or, if the fragment created no scenes, the tail followed piece0 in
    // the target itself — but then createdSceneIDs is empty and head already holds everything up to
    // piece0, with the tail right after it: strip piece0 from target gives head, and the tail sits
    // between head and the stripped piece0. That single-scene case is a same-scene paste, which is
    // not a cross-boundary structured paste; guarded by the caller. Here createdSceneIDs is non-empty).
    std::string tail;
    if (!request.createdSceneIDs.empty()) {
        const ResolvedScene* lastCreated = findScene(request.createdSceneIDs.back().value);
        if (lastCreated == nullptr)
            return R::failure(invalidArg("created scene not in manuscript: " +
                                         request.createdSceneIDs.back().value));
        auto lastBodyR = reader.readContent(root, lastCreated->contentPath);
        if (!lastBodyR.ok())
            return R::failure(lastBodyR.error());
        const std::string& lastBody = lastBodyR.value();
        const std::string& lastPieceText = frag.pieces.back().text;
        if (lastBody.size() < lastPieceText.size() ||
            lastBody.compare(0, lastPieceText.size(), lastPieceText) != 0)
            return R::failure(invalidArg("last created scene does not begin with the pasted tail "
                                         "text — not a state this fragment's paste produced"));
        tail = lastBody.substr(lastPieceText.size());
    }

    std::string restored;
    // 1. Fold the restored body back into the target BEFORE deleting anything (so a later failure
    //    never loses text). Direct write, matching FragmentCutter's fold — no authorship re-stamp.
    {
        auto& fs = *services_.fileSystem;
        auto write = fs.atomicWriteTextFile(util::join(root, target->contentPath), head + tail);
        if (!write.ok())
            return R::failure(write.error());
        restored = head + tail;   // [I-0297]
    }

    // 2. Delete every created scene (reading order doesn't matter for deletion by ID). A created
    //    scene inside a created chapter is removed when its chapter is deleted below, so skip those
    //    to avoid a double-delete; delete only scenes NOT owned by a created chapter.
    std::unordered_map<std::string, bool> createdChapterSet;
    for (const auto& ch : request.createdChapterIDs)
        createdChapterSet.emplace(ch.value, true);

    // [I-0297]: what this un-paste changes, from its OWN resolution (taken above, before any delete).
    std::vector<ChapterID> affected{target->chapterID};
    for (const auto& sid : request.createdSceneIDs)
        if (const ResolvedScene* sc = findScene(sid.value)) affected.push_back(sc->chapterID);
    for (const auto& cid : request.createdChapterIDs) affected.push_back(cid);

    SceneDeleter sceneDeleter{services_};
    for (const auto& sid : request.createdSceneIDs) {
        const ResolvedScene* sc = findScene(sid.value);
        if (sc == nullptr) continue;                                  // already gone
        if (createdChapterSet.count(sc->chapterID.value)) continue;   // removed with its chapter
        DeleteSceneRequest del;
        del.projectRootPath = root;
        del.sceneID         = sid;
        auto d = sceneDeleter.remove(del);
        if (!d.ok()) return R::failure(d.error());
    }

    // 3. Delete every created chapter (removes its folder + the scenes it owned).
    ChapterDeleter chapterDeleter{services_};
    for (const auto& cid : request.createdChapterIDs) {
        DeleteChapterRequest del;
        del.projectRootPath = root;
        del.chapterID       = cid;
        auto d = chapterDeleter.remove(del);
        if (!d.ok()) return R::failure(d.error());
    }

    UncutPasteResult result;
    result.survivingSceneID = target->sceneID;
    result.survivingText    = std::move(restored);
    result.affectedChapterIDs = std::move(affected);
    return R::success(std::move(result));
}

} // namespace scrivi::manuscript

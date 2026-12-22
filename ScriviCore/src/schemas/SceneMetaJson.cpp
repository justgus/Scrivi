#include "SceneMetaJson.hpp"
#include "SchemaUtils.hpp"

#include <filesystem>

namespace scrivi::schemas {

std::string serializeSceneMeta(const SceneMetaData& d) {
    util::JsonDoc createdBy;
    createdBy.setString("identityID",            d.createdByIdentityID);
    createdBy.setString("personaID",             d.createdByPersonaID);
    createdBy.setString("displayNameAtCreation", d.createdByDisplayName);

    util::JsonDoc modifiedBy;
    modifiedBy.setString("identityID",               d.modifiedByIdentityID);
    modifiedBy.setString("personaID",                d.modifiedByPersonaID);
    modifiedBy.setString("displayNameAtModification",d.modifiedByDisplayName);

    util::JsonDoc content;
    content.setString("path",       d.contentPath);
    content.setString("format",     "markdown");
    content.setString("encoding",   "utf-8");
    content.setString("encryption", "none");

    util::JsonDoc stats;
    stats.setInt("wordCount",      static_cast<int>(d.wordCount));
    stats.setInt("characterCount", static_cast<int>(d.characterCount));

    util::JsonDoc storyTimeDoc;
    storyTimeDoc.setInt64("offsetMs",       d.storyTime.offsetMs);
    storyTimeDoc.setString("offsetSource",  d.storyTime.offsetSource);
    storyTimeDoc.setInt64("gapMs",          d.storyTime.gapMs);
    storyTimeDoc.setInt64("durationMs",     d.storyTime.durationMs);
    storyTimeDoc.setString("durationSource",d.storyTime.durationSource);
    if (!d.storyTime.inferenceHint.empty()) {
        storyTimeDoc.setString("inferenceHint", d.storyTime.inferenceHint);
    }
    if (d.storyTime.inferenceConfidence >= 0.0) {
        storyTimeDoc.setDouble("inferenceConfidence", d.storyTime.inferenceConfidence);
    }
    util::JsonDoc storyStructureDoc;
    if (!d.storyTime.bandID.empty()) {
        storyStructureDoc.setString("bandID",       d.storyTime.bandID);
        storyStructureDoc.setString("assignedAt",   d.storyTime.bandAssignedAt);
    }
    storyTimeDoc.setSubDoc("storyStructure", std::move(storyStructureDoc));

    util::JsonDoc doc;
    doc.setString("schema",     "scrivi.scene.v1");
    doc.setString("sceneID",    d.sceneID.value);
    doc.setString("title",      d.title);
    doc.setString("slug",       d.slug);
    doc.setString("status",     d.status);
    doc.setString("createdAt",  d.createdAt);
    doc.setString("modifiedAt", d.modifiedAt);
    doc.setSubDoc("createdBy",  std::move(createdBy));
    doc.setSubDoc("modifiedBy", std::move(modifiedBy));
    doc.setSubDoc("content",    std::move(content));
    doc.setSubDoc("stats",      std::move(stats));
    doc.setSubDoc("storyTime",  std::move(storyTimeDoc));

    // Writing-tool card content (SP-091, T-0392). Emitted only when non-empty so a scene
    // that never used these cards keeps the pre-SP-091 sidecar shape byte-for-byte —
    // no spurious diffs in Git for projects that don't use them.
    for (const auto& tag : d.tags) {
        doc.appendStringToArray("tags", tag);
    }
    if (!d.outline.empty()) {
        doc.setString("outline", d.outline);
    }
    for (const auto& item : d.todo) {
        util::JsonDoc todoDoc;
        todoDoc.setString("text", item.text);
        todoDoc.setBool("done",   item.done);
        doc.appendToArray("todo", std::move(todoDoc));
    }
    if (!d.origin.empty()) {
        if (auto o = util::parseJson(d.origin); o.ok()) { doc.setSubDoc("origin", std::move(o.value())); }
    }

    return doc.dump();
}

Result<SceneMetaData> parseSceneMeta(std::string_view json) {
    auto r = parseAndValidateSchema(json, "scrivi.scene.v1");
    if (!r.ok()) { return Result<SceneMetaData>::failure(r.error()); }
    auto& doc = r.value();

    for (const auto* key : {"sceneID", "title", "status"}) {
        auto v = requireField(doc, key);
        if (!v.ok()) { return Result<SceneMetaData>::failure(v.error()); }
    }

    SceneMetaData data;
    data.sceneID.value = doc.getString("sceneID");
    data.title         = doc.getString("title");
    data.slug          = doc.getString("slug");
    data.status        = doc.getString("status");
    data.createdAt     = doc.getString("createdAt");
    data.modifiedAt    = doc.getString("modifiedAt");

    auto createdBy = doc.getSubDoc("createdBy");
    data.createdByIdentityID  = createdBy.getString("identityID");
    data.createdByPersonaID   = createdBy.getString("personaID");
    data.createdByDisplayName = createdBy.getString("displayNameAtCreation");

    auto modifiedBy = doc.getSubDoc("modifiedBy");
    data.modifiedByIdentityID  = modifiedBy.getString("identityID");
    data.modifiedByPersonaID   = modifiedBy.getString("personaID");
    data.modifiedByDisplayName = modifiedBy.getString("displayNameAtModification");

    auto content = doc.getSubDoc("content");
    // EP-027 §8.1: `contentPath` is a BARE FILENAME, resolved against the scene's own
    // chapter folder. Legacy sidecars stored a full `manuscript/chapter-NNN/…md` path;
    // after the chapter folder is reslugged that path dangles (I-0076). Normalise to the
    // basename on read so every consumer (validator, listScenesByOrder, renameSceneFiles)
    // resolves it in the scene's actual folder regardless of the stored shape. The stale
    // on-disk value is rewritten to bare by `migrateScenes`.
    data.contentPath =
        std::filesystem::path(content.getString("path")).filename().string();

    auto stats = doc.getSubDoc("stats");
    data.wordCount      = static_cast<std::size_t>(stats.getInt("wordCount"));
    data.characterCount = static_cast<std::size_t>(stats.getInt("characterCount"));

    if (doc.contains("storyTime")) {
        auto st = doc.getSubDoc("storyTime");
        data.storyTime.offsetMs            = st.getInt64("offsetMs", 0);
        data.storyTime.offsetSource        = st.getString("offsetSource", "default");
        data.storyTime.gapMs               = st.getInt64("gapMs", 0);
        data.storyTime.durationMs          = st.getInt64("durationMs", 3'600'000);
        data.storyTime.durationSource      = st.getString("durationSource", "default");
        data.storyTime.inferenceHint       = st.getString("inferenceHint");
        data.storyTime.inferenceConfidence = st.getDouble("inferenceConfidence", -1.0);
        auto ss = st.getSubDoc("storyStructure");
        data.storyTime.bandID         = ss.getString("bandID");
        data.storyTime.bandAssignedAt = ss.getString("assignedAt");
    }

    // Writing-tool card content (SP-091, T-0392) — ADDITIVE. A sidecar written before
    // SP-091 has none of these keys; each read below yields empty, so such a file parses
    // unchanged. This is the compatibility guarantee the sprint's exit criteria test.
    data.tags = doc.getStringArray("tags");

    data.outline = doc.getString("outline");

    const std::size_t todoCount = doc.arraySize("todo");
    data.todo.reserve(todoCount);
    for (std::size_t i = 0; i < todoCount; ++i) {
        auto item = doc.arrayItem("todo", i);
        SceneTodoItem entry;
        entry.text = item.getString("text");
        entry.done = item.getBool("done", false);
        // Skip structurally empty rows rather than surfacing blank todos to the writer.
        if (!entry.text.empty()) {
            data.todo.push_back(std::move(entry));
        }
    }
    if (doc.contains("origin")) { data.origin = doc.getSubDoc("origin").dump(-1); }

    return Result<SceneMetaData>::success(std::move(data));
}

} // namespace scrivi::schemas

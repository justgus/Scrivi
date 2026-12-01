#include "keep/ProjectSummary.hpp"

#include "identity/AuthorStore.hpp"
#include "keep/KeepTunables.hpp"
#include "manuscript/ManuscriptOrderResolver.hpp"
#include "util/PathUtils.hpp"

#include <mutex>
#include <set>
#include <unordered_set>

namespace scrivi::keep {

namespace {

constexpr const char* kCacheSchema = "scrivi.summaryCache.v1";

std::string cacheDir(const std::string& root) { return util::join(root, ".scrivi-cache"); }
std::string cachePath(const std::string& root) { return util::join(cacheDir(root), "summary.json"); }

// Roots whose cache this process has already marked stale, so a run of index drops writes the marker once.
std::mutex& staleMutex() { static std::mutex m; return m; }
std::set<std::string>& staleWritten() { static std::set<std::string> s; return s; }

void writeCacheDoc(FileSystem& fs, const std::string& root, const util::JsonDoc& doc) {
    if (!fs.createDirectories(cacheDir(root)).ok()) { return; }
    (void)fs.atomicWriteTextFile(cachePath(root), doc.dump(2));   // derived: a failure costs a later scan, nothing more
}

struct Cached {
    bool fresh = false;
    manuscript::ManuscriptTotals totals;
};

Cached readCache(FileSystem& fs, const std::string& root) {
    Cached c;
    auto text = fs.readTextFile(cachePath(root));
    if (!text.ok()) { return c; }
    auto doc = util::parseJson(text.value());
    if (!doc.ok() || !doc.value().isObject()) { return c; }
    const auto& d = doc.value();
    if (d.getString("schema") != kCacheSchema || d.getBool("stale", true)) { return c; }
    c.fresh                = true;
    c.totals.wordCount     = static_cast<std::size_t>(d.getInt64("wordCount"));
    c.totals.sceneCount    = static_cast<std::size_t>(d.getInt64("sceneCount"));
    c.totals.chapterCount  = static_cast<std::size_t>(d.getInt64("chapterCount"));
    c.totals.modifiedAt    = d.getString("modifiedAt");
    return c;
}

util::JsonDoc cacheDoc(const manuscript::ManuscriptTotals& t) {
    util::JsonDoc d;
    d.setString("schema", kCacheSchema);
    d.setBool("stale", false);
    d.setInt64("wordCount", static_cast<int64_t>(t.wordCount));
    d.setInt64("sceneCount", static_cast<int64_t>(t.sceneCount));
    d.setInt64("chapterCount", static_cast<int64_t>(t.chapterCount));
    d.setString("modifiedAt", t.modifiedAt);
    return d;
}

bool knownForm(std::string_view f) { return f == kShortStory || f == kNovella || f == kNovel; }

std::uint64_t defaultBar(std::string_view form) {
    if (form == kShortStory) { return kShortStoryBar; }
    if (form == kNovella) { return kNovellaBar; }
    return kNovelBar;
}

}  // namespace

void writeSummaryCache(FileSystem& fs, const std::string& root, const manuscript::ManuscriptTotals& totals) {
    {
        std::lock_guard lock(staleMutex());
        staleWritten().erase(root);
    }
    writeCacheDoc(fs, root, cacheDoc(totals));
}

void markSummaryStale(FileSystem& fs, const std::string& root) {
    {
        std::lock_guard lock(staleMutex());
        if (!staleWritten().insert(root).second) { return; }
    }
    auto exists = fs.exists(cachePath(root));
    if (!exists.ok() || !exists.value()) { return; }   // no cache: nothing to mark
    util::JsonDoc d;
    d.setString("schema", kCacheSchema);
    d.setBool("stale", true);
    writeCacheDoc(fs, root, d);
}

void applySaveToSummaryCache(FileSystem& fs, const std::string& root, std::uint64_t before, std::uint64_t after,
                             const std::string& modifiedAt) {
    auto c = readCache(fs, root);
    if (!c.fresh) { return; }
    // ⚠️ A total below the scene's old count means the cache is not what this save assumed: mark it stale, never guess.
    if (c.totals.wordCount < before) {
        markSummaryStale(fs, root);
        return;
    }
    c.totals.wordCount = c.totals.wordCount - before + after;
    if (modifiedAt > c.totals.modifiedAt) { c.totals.modifiedAt = modifiedAt; }
    writeSummaryCache(fs, root, c.totals);
}

std::uint64_t Literary::effectiveBar() const { return bar > 0 ? bar : defaultBar(form); }

Literary literaryOf(const util::JsonDoc& projectJson) {
    const auto l = projectJson.getSubDoc("literary");
    Literary lit;
    lit.form = l.getString("form", std::string(kNovel));
    if (!knownForm(lit.form)) { lit.form = std::string(kNovel); }   // an unknown form reads as a novel (Q5)
    const int64_t bar = l.getInt64("bar");
    lit.bar = bar > 0 ? static_cast<std::uint64_t>(bar) : 0;
    lit.dismissedFor = l.getString("suggestionDismissedFor");
    return lit;
}

std::string suggestionFor(const Literary& lit, std::uint64_t words) {
    std::string s;
    if (lit.form == kShortStory && words >= kSuggestNovellaAt) { s = std::string(kNovella); }
    if (lit.form == kNovella && words >= kSuggestNovelAt) { s = std::string(kNovel); }
    if (!s.empty() && lit.dismissedFor == lit.form) { return {}; }   // dismissed until the form changes (K21.9)
    return s;
}

util::JsonDoc literaryJson(const Literary& lit) {
    util::JsonDoc d;
    d.setString("form", lit.form);
    d.setInt64("bar", static_cast<int64_t>(lit.effectiveBar()));
    d.setBool("barIsDefault", lit.bar == 0);
    d.setString("dismissedFor", lit.dismissedFor);
    return d;
}

Result<util::JsonDoc> setLiterary(FileSystem& fs, const std::string& root, const util::JsonDoc& patch) {
    using R = Result<util::JsonDoc>;
    const auto refuse = [](std::string m) { return R::failure({.code = ErrorCode::validationError, .message = std::move(m)}); };
    if (!patch.isObject()) { return refuse("the literary patch must be a JSON object"); }
    const auto path = util::join(root, "project.json");
    auto text = fs.readTextFile(path);
    if (!text.ok()) { return R::failure(text.error()); }
    auto parsed = util::parseJson(text.value());
    if (!parsed.ok()) { return R::failure(util::inFile(parsed.error(), path)); }
    if (!parsed.value().isObject()) {
        return R::failure({.code = ErrorCode::invalidArgument, .message = "project.json is not a JSON object"});
    }
    auto doc = std::move(parsed.value());
    Literary lit = literaryOf(doc);

    if (patch.contains("form")) {
        const std::string form = patch.getString("form");
        if (!knownForm(form)) { return refuse("unknown literary form: " + form); }
        if (form != lit.form) { lit.dismissedFor.clear(); }   // a new classification: suggestions may return
        lit.form = form;
    }
    if (patch.contains("bar")) {
        const double bar = patch.getDouble("bar", 0.0);   // `null` reads as 0: restore the form's default
        if (bar == 0.0) {
            lit.bar = 0;
        } else if (!(bar >= 1 && bar <= static_cast<double>(kMaxBar)) || bar != static_cast<double>(static_cast<int64_t>(bar))) {
            return refuse("the bar must be a whole number of words from 1 to 10,000,000");
        } else {
            lit.bar = static_cast<std::uint64_t>(bar);
        }
    }
    if (patch.getBool("dismissSuggestion")) { lit.dismissedFor = lit.form; }

    util::JsonDoc stored;
    stored.setString("form", lit.form);
    if (lit.bar > 0) { stored.setInt64("bar", static_cast<int64_t>(lit.bar)); }
    if (!lit.dismissedFor.empty()) { stored.setString("suggestionDismissedFor", lit.dismissedFor); }
    doc.setSubDoc("literary", std::move(stored));
    if (auto w = fs.atomicWriteTextFile(path, doc.dump(2)); !w.ok()) { return R::failure(w.error()); }
    return R::success(literaryJson(lit));
}

Result<util::JsonDoc> summarizeProject(CoreServices& services, const std::string& root) {
    using R = Result<util::JsonDoc>;
    auto& fs = *services.fileSystem;
    const auto path = util::join(root, "project.json");
    auto text = fs.readTextFile(path);
    if (!text.ok()) { return R::failure(text.error()); }
    auto parsed = util::parseJson(text.value());
    if (!parsed.ok()) { return R::failure(util::inFile(parsed.error(), path)); }
    const auto& project = parsed.value();
    if (!project.isObject()) {
        return R::failure({.code = ErrorCode::invalidArgument, .message = "project.json is not a JSON object", .path = path});
    }

    util::JsonDoc out;
    out.setString("projectID", project.getString("projectID"));
    out.setString("title", project.getString("title"));
    out.setString("createdAt", project.getString("createdAt"));

    identity::AuthorStore authors(services, root);
    auto view = authors.read(IdentityID{});
    if (!view.ok()) { return R::failure(view.error()); }
    for (const auto& a : view.value().authors) {
        util::JsonDoc e;
        e.setString("personaID", a.personaID.value);
        e.setString("displayName", a.displayName);
        e.setBool("unnamed", a.unnamed);
        out.appendToArray("authors", std::move(e));
    }

    auto cached = readCache(fs, root);
    manuscript::ManuscriptTotals totals = cached.totals;
    if (!cached.fresh) {
        manuscript::ManuscriptOrderResolver resolver{services};
        auto scenes = resolver.resolve(root);
        if (!scenes.ok()) { return R::failure(scenes.error()); }
        totals = {};
        std::unordered_set<std::string> chapters;
        for (const auto& s : scenes.value()) {
            totals.wordCount += s.wordCount;
            chapters.insert(s.chapterID.value);
            if (s.modifiedAt > totals.modifiedAt) { totals.modifiedAt = s.modifiedAt; }
        }
        totals.sceneCount   = scenes.value().size();
        totals.chapterCount = chapters.size();
    }
    out.setInt64("wordCount", static_cast<int64_t>(totals.wordCount));
    out.setString("wordCountSource", cached.fresh ? "cache" : "scan");
    out.setInt64("sceneCount", static_cast<int64_t>(totals.sceneCount));
    out.setInt64("chapterCount", static_cast<int64_t>(totals.chapterCount));
    out.setString("modifiedAt", totals.modifiedAt);

    const Literary lit = literaryOf(project);
    out.setString("form", lit.form);
    out.setInt64("bar", static_cast<int64_t>(lit.effectiveBar()));
    out.setBool("barIsDefault", lit.bar == 0);
    out.setString("suggestion", suggestionFor(lit, totals.wordCount));
    if (project.contains("artwork")) out.setSubDoc("artwork", project.getSubDoc("artwork"));   // SP-250: the current artwork
    return R::success(std::move(out));
}

}  // namespace scrivi::keep

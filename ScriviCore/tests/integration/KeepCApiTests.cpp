// EP-061 S1 (SP-245): the Keep's core through the C ABI — the Keep store and its inverses (T-0707), the project summary and
// its cache (T-0708), form / bar / suggestion (T-0709), the Folio construction (T-0710) and Organize (T-0711).
// Rulings: docs/Sprints/Sprint-SP-245.md Q1–Q9. Through `scrivi_*`, never the facade ([I-0113]); the summary's read count
// through `summarizeProject` on a CountingFileSystem, the function the endpoint is a wrapper over.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_string.hpp>

#include "keep/ProjectSummary.hpp"
#include "mocks/CountingFileSystem.hpp"
#include "platform/LocalFileSystem.hpp"
#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <atomic>
#include <array>
#include <cmath>
#include <tuple>
#include <set>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <unistd.h>
#include <vector>

namespace {

namespace fs = std::filesystem;
using scrivi::util::JsonDoc;
using scrivi::util::parseJson;

JsonDoc envelope(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    return std::move(parsed.value());
}

JsonDoc ok(const char* raw) {
    auto e = envelope(raw);
    INFO("envelope: " << e.dump());
    REQUIRE(e.getBool("ok"));
    return e.getSubDoc("result");
}

bool refused(const char* raw) { return !envelope(raw).getBool("ok"); }

std::string slurp(const fs::path& p) {
    std::ifstream in(p);
    return {std::istreambuf_iterator<char>(in), {}};
}

fs::path freshDir(const std::string& stem) {
    static std::atomic<int> n{0};
    auto d = fs::temp_directory_path() / ("scrivi-keep-" + stem + "-" + std::to_string(::getpid()) + "-" +
                                          std::to_string(n.fetch_add(1)));
    fs::remove_all(d);
    fs::create_directories(d);
    return d;
}

struct Scene { std::string id, meta, content; };

// A project of `n` scenes in one chapter; scene i holds `words[i]` words ("w w w …"), saved through scrivi_save_scene.
struct KeepProject {
    fs::path base, root, support;
    std::string projectID;
    std::vector<Scene> scenes;

    explicit KeepProject(int n, int wordsEach = 3) {
        base = freshDir("project");
        root = base / "Keep.inkwyn";
        support = base / "support";
        fs::create_directories(support);
        projectID = ok(scrivi_create_project(r(), s(), "Keep Test", "keep-test", "identity-001", "persona-001", "Ada"))
                        .getString("projectID");
        JsonDoc opened = ok(scrivi_open_project(r(), s(), "identity-001"));
        const std::string chapterID = opened.arrayItem("scenes", 0).getString("chapterID");
        std::string after = opened.getSubDoc("activeScene").getString("sceneID");
        for (int i = 1; i < n; ++i) {
            after = ok(scrivi_create_scene(r(), s(), projectID.c_str(), chapterID.c_str(), after.c_str(), "",
                                           "identity-001", "persona-001", "Ada")).getString("sceneID");
        }
        JsonDoc reopened = ok(scrivi_open_project(r(), s(), "identity-001"));
        for (std::size_t i = 0; i < reopened.arraySize("scenes"); ++i) {
            const JsonDoc sc = reopened.arrayItem("scenes", i);
            scenes.push_back({sc.getString("sceneID"), sc.getString("metadataPath"), sc.getString("contentPath")});
        }
        REQUIRE(static_cast<int>(scenes.size()) == n);
        for (const auto& sc : scenes) { save(sc, wordsEach); }
    }
    ~KeepProject() {
        scrivi_free(scrivi_close_project(r()));
        std::error_code ec;
        fs::remove_all(base, ec);
    }
    [[nodiscard]] const char* r() const { return root.c_str(); }
    [[nodiscard]] const char* s() const { return support.c_str(); }
    void save(const Scene& sc, int words) {
        std::string text;
        for (int i = 0; i < words; ++i) { text += (i ? " w" : "w"); }
        ok(scrivi_save_scene(projectID.c_str(), r(), s(), sc.id.c_str(), sc.meta.c_str(), sc.content.c_str(),
                             text.c_str(), 0, 0, 0.0, "identity-001", "persona-001", "Ada"));
    }
    JsonDoc summary() const { return ok(scrivi_get_project_summary(r())); }
    void buildIndex() const { ok(scrivi_list_story_times(r())); }   // an index-served read builds the index
    void close() const { scrivi_free(scrivi_close_project(r())); }
};

JsonDoc op(const std::string& json) {
    auto p = parseJson(json);
    REQUIRE(p.ok());
    return std::move(p.value());
}

}  // namespace

// ---- T-0707: the Keep store -----------------------------------------------------------------------------------------

TEST_CASE("Keep: an empty Keep, then admit, and each op's inverse restores the exact prior state", "[keep][capi]") {
    const auto support = freshDir("store");
    const char* as = support.c_str();
    const JsonDoc empty = ok(scrivi_keep_get(as)).getSubDoc("keep");
    CHECK(empty.getString("shelfSide") == "right");
    CHECK(empty.arraySize("works") == 0);

    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"p1","lastPath":"/a/One.inkwyn","x":100,"y":50})"));
    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"p2","lastPath":"/a/Two.inkwyn","x":300,"y":80,"scale":1.5})"));
    const std::string before = ok(scrivi_keep_get(as)).getSubDoc("keep").dump();
    CHECK(slurp(support / "keep.json").find("scrivi.keep.v1") != std::string::npos);

    const std::vector<std::string> ops = {
        R"({"op":"move","projectID":"p1","x":400.5,"y":-20})",
        R"({"op":"scale","projectID":"p2","scale":0.5})",
        R"({"op":"restack","projectID":"p1","z":9})",
        R"({"op":"shelve","projectID":"p1"})",
        R"({"op":"setPath","projectID":"p2","lastPath":"/b/Two.inkwyn"})",
        R"({"op":"setShelfSide","side":"left"})",
        R"({"op":"remove","projectID":"p2"})",
        R"({"op":"batch","ops":[{"op":"move","projectID":"p1","x":1,"y":2},{"op":"scale","projectID":"p1","scale":2}]})",
    };
    for (const auto& o : ops) {
        INFO(o);
        const JsonDoc applied = ok(scrivi_keep_apply(as, o.c_str()));
        CHECK(applied.getSubDoc("keep").dump() != before);
        const JsonDoc undone = ok(scrivi_keep_apply(as, applied.getSubDoc("inverse").dump().c_str()));
        CHECK(undone.getSubDoc("keep").dump() == before);
        // …and the inverse of the inverse redoes it.
        const JsonDoc redone = ok(scrivi_keep_apply(as, undone.getSubDoc("inverse").dump().c_str()));
        CHECK(redone.getSubDoc("keep").dump() == applied.getSubDoc("keep").dump());
        ok(scrivi_keep_apply(as, redone.getSubDoc("inverse").dump().c_str()));
    }
    fs::remove_all(support);
}

TEST_CASE("Keep: the Shelf is last in, first; reorder and unshelve restore their slot", "[keep][capi]") {
    const auto support = freshDir("shelf");
    const char* as = support.c_str();
    for (const char* id : {"a", "b", "c"}) {
        ok(scrivi_keep_apply(as, (std::string(R"({"op":"admit","projectID":")") + id + R"(","lastPath":"","x":0,"y":0})").c_str()));
        ok(scrivi_keep_apply(as, (std::string(R"({"op":"shelve","projectID":")") + id + R"("})").c_str()));
    }
    CHECK(ok(scrivi_keep_get(as)).getSubDoc("keep").getStringArray("shelf") == std::vector<std::string>{"c", "b", "a"});
    ok(scrivi_keep_apply(as, R"({"op":"reorderShelf","projectID":"a","index":0})"));
    CHECK(ok(scrivi_keep_get(as)).getSubDoc("keep").getStringArray("shelf") == std::vector<std::string>{"a", "c", "b"});
    const JsonDoc out = ok(scrivi_keep_apply(as, R"({"op":"unshelve","projectID":"c"})"));
    CHECK(out.getSubDoc("keep").getStringArray("shelf") == std::vector<std::string>{"a", "b"});
    const JsonDoc back = ok(scrivi_keep_apply(as, out.getSubDoc("inverse").dump().c_str()));
    CHECK(back.getSubDoc("keep").getStringArray("shelf") == std::vector<std::string>{"a", "c", "b"});
    fs::remove_all(support);
}

TEST_CASE("Keep: shelve stamps shelvedAt; unshelve clears it; every inverse restores the same stamp (SP-249 Q11)", "[keep][capi]") {
    const auto support = freshDir("shelvedAt");
    const char* as = support.c_str();
    auto workOf = [](const JsonDoc& keep, const std::string& id) {
        for (std::size_t i = 0; i < keep.arraySize("works"); ++i) {
            if (keep.arrayItem("works", i).getString("projectID") == id) { return keep.arrayItem("works", i); }
        }
        FAIL("no work " << id);
        return JsonDoc{};
    };
    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"a","lastPath":"","x":0,"y":0})"));
    CHECK_FALSE(workOf(ok(scrivi_keep_get(as)).getSubDoc("keep"), "a").contains("shelvedAt"));   // omitted off the Shelf
    const JsonDoc shelved = ok(scrivi_keep_apply(as, R"({"op":"shelve","projectID":"a"})"));
    const std::string stamp = workOf(shelved.getSubDoc("keep"), "a").getString("shelvedAt");
    CHECK(stamp.size() == 20);   // 2026-11-30T12:00:00Z
    CHECK(stamp.back() == 'Z');
    CHECK(slurp(support / "keep.json").find(stamp) != std::string::npos);

    const JsonDoc given = ok(scrivi_keep_apply(as, R"({"op":"batch","ops":[{"op":"unshelve","projectID":"a"},)"
                                                   R"({"op":"shelve","projectID":"a","shelvedAt":"2020-01-02T03:04:05Z"}]})"));
    CHECK(workOf(given.getSubDoc("keep"), "a").getString("shelvedAt") == "2020-01-02T03:04:05Z");
    ok(scrivi_keep_apply(as, given.getSubDoc("inverse").dump().c_str()));
    CHECK(workOf(ok(scrivi_keep_get(as)).getSubDoc("keep"), "a").getString("shelvedAt") == stamp);

    const JsonDoc off = ok(scrivi_keep_apply(as, R"({"op":"unshelve","projectID":"a"})"));
    CHECK_FALSE(workOf(off.getSubDoc("keep"), "a").contains("shelvedAt"));
    ok(scrivi_keep_apply(as, off.getSubDoc("inverse").dump().c_str()));               // undo the unshelve…
    CHECK(workOf(ok(scrivi_keep_get(as)).getSubDoc("keep"), "a").getString("shelvedAt") == stamp);   // …same stamp

    const JsonDoc removed = ok(scrivi_keep_apply(as, R"({"op":"remove","projectID":"a"})"));
    const JsonDoc back = ok(scrivi_keep_apply(as, removed.getSubDoc("inverse").dump().c_str()));
    CHECK(workOf(back.getSubDoc("keep"), "a").getString("shelvedAt") == stamp);
    CHECK(back.getSubDoc("keep").getStringArray("shelf") == std::vector<std::string>{"a"});
    fs::remove_all(support);
}

TEST_CASE("Keep: setAside and resume — from the surface or the Shelf, each inverse exact (SP-294 Q1)", "[keep][capi][SP-294]") {
    const auto support = freshDir("setAside");
    const char* as = support.c_str();
    auto workOf = [](const JsonDoc& keep, const std::string& id) {
        for (const char* list : {"works", "trunk"}) {
            for (std::size_t i = 0; i < keep.arraySize(list); ++i) {
                if (keep.arrayItem(list, i).getString("projectID") == id) { return keep.arrayItem(list, i); }
            }
        }
        FAIL("no work " << id);
        return JsonDoc{};
    };
    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"a","lastPath":"","x":10,"y":20})"));
    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"b","lastPath":"","x":0,"y":0})"));
    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"c","lastPath":"","x":0,"y":0})"));
    ok(scrivi_keep_apply(as, R"({"op":"shelve","projectID":"b"})"));
    ok(scrivi_keep_apply(as, R"({"op":"shelve","projectID":"c"})"));   // shelf: c, b
    const std::string before = ok(scrivi_keep_get(as)).getSubDoc("keep").dump();

    // From the surface: stamped, moved to the Trunk's list; the inverse resumes it at its place.
    JsonDoc out = ok(scrivi_keep_apply(as, R"({"op":"setAside","projectID":"a","setAsideAt":"2026-12-17T00:00:00Z"})"));
    CHECK(workOf(out.getSubDoc("keep"), "a").getString("setAsideAt") == "2026-12-17T00:00:00Z");
    CHECK(ok(scrivi_keep_apply(as, out.getSubDoc("inverse").dump().c_str())).getSubDoc("keep").dump() == before);

    // From the Shelf: it leaves shelf[] and its shelvedAt; the inverse puts it back in its slot with its stamp.
    out = ok(scrivi_keep_apply(as, R"({"op":"setAside","projectID":"b"})"));
    CHECK(out.getSubDoc("keep").getStringArray("shelf") == std::vector<std::string>{"c"});
    CHECK_FALSE(workOf(out.getSubDoc("keep"), "b").contains("shelvedAt"));
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"shelve","projectID":"b"})")));   // refused while set aside
    const JsonDoc back = ok(scrivi_keep_apply(as, out.getSubDoc("inverse").dump().c_str()));
    CHECK(back.getSubDoc("keep").dump() == before);
    // …and the inverse of that sets it aside again with the same stamp.
    const JsonDoc again = ok(scrivi_keep_apply(as, back.getSubDoc("inverse").dump().c_str()));
    CHECK(workOf(again.getSubDoc("keep"), "b").getString("setAsideAt") == workOf(out.getSubDoc("keep"), "b").getString("setAsideAt"));

    // Resume to a chosen place; a second resume, or a second setAside, is refused and changes nothing.
    const JsonDoc resumed = ok(scrivi_keep_apply(as, R"({"op":"resume","projectID":"b","x":5,"y":6})"));
    CHECK_FALSE(workOf(resumed.getSubDoc("keep"), "b").contains("setAsideAt"));
    CHECK(workOf(resumed.getSubDoc("keep"), "b").getDouble("x") == 5);
    const std::string now = ok(scrivi_keep_get(as)).getSubDoc("keep").dump();
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"resume","projectID":"b"})")));
    CHECK(ok(scrivi_keep_get(as)).getSubDoc("keep").dump() == now);
    ok(scrivi_keep_apply(as, R"({"op":"setAside","projectID":"c"})"));
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"setAside","projectID":"c"})")));

    // remove's inverse restores a set-aside work as set aside.
    const JsonDoc removed = ok(scrivi_keep_apply(as, R"({"op":"remove","projectID":"c"})"));
    const JsonDoc restored = ok(scrivi_keep_apply(as, removed.getSubDoc("inverse").dump().c_str()));
    CHECK_FALSE(workOf(restored.getSubDoc("keep"), "c").getString("setAsideAt").empty());
    fs::remove_all(support);
}

TEST_CASE("Keep: two lists — any number of versions in the Trunk, one in the Keep (SP-314, I-0452)", "[keep][capi][SP-314]") {
    const auto support = freshDir("versions");
    const char* as = support.c_str();
    const auto keep = [&] { return ok(scrivi_keep_get(as)).getSubDoc("keep"); };
    const auto apply = [&](const std::string& op) { return ok(scrivi_keep_apply(as, op.c_str())); };
    const auto admit = [](const std::string& path) { return R"({"op":"admit","projectID":"p","lastPath":")" + path + R"(","x":1,"y":2})"; };

    // Set aside, the work is not in the Keep: another version goes in, and is set aside beside it.
    apply(admit("/one.inkwyn"));
    CHECK(refused(scrivi_keep_apply(as, admit("/two.inkwyn").c_str())));   // one in the Keep at a time
    apply(R"({"op":"setAside","projectID":"p","setAsideAt":"2026-12-25T00:00:00Z"})");
    CHECK(keep().arraySize("works") == 0);
    apply(admit("/two.inkwyn"));
    apply(R"({"op":"setAside","projectID":"p","setAsideAt":"2026-12-26T00:00:00Z"})");
    apply(admit("/three.inkwyn"));
    REQUIRE(keep().arraySize("trunk") == 2);
    const std::string one = keep().arrayItem("trunk", 0).getString("id"), two = keep().arrayItem("trunk", 1).getString("id");
    CHECK(one != two);
    CHECK(one != "p");   // never the Keep's own key

    // Resume is refused while another is there; as a batch they change places, and its inverse is exact.
    const std::string before = keep().dump();
    CHECK(refused(scrivi_keep_apply(as, (R"({"op":"resume","id":")" + one + "\"}").c_str())));
    const JsonDoc swapped = apply(R"({"op":"batch","ops":[{"op":"setAside","projectID":"p"},{"op":"resume","id":")" + one + "\"}]}");
    CHECK(swapped.getSubDoc("keep").arrayItem("works", 0).getString("lastPath") == "/one.inkwyn");
    CHECK(swapped.getSubDoc("keep").arraySize("trunk") == 2);
    CHECK(apply(swapped.getSubDoc("inverse").dump()).getSubDoc("keep").dump() == before);

    // By projectID alone: the one set aside last. A version keeps its ID when it is set aside again.
    apply(R"({"op":"remove","projectID":"p"})");   // the Keep's, never the Trunk's
    REQUIRE(keep().arraySize("trunk") == 2);
    CHECK(apply(R"({"op":"resume","projectID":"p"})").getSubDoc("keep").arrayItem("works", 0).getString("lastPath") == "/two.inkwyn");
    CHECK(apply(R"({"op":"setAside","projectID":"p"})").getSubDoc("keep").arrayItem("trunk", 1).getString("id") == two);

    // remove and setPath name a version; remove's inverse puts it back where it was.
    const std::string both = keep().dump();
    const JsonDoc gone = apply(R"({"op":"remove","id":")" + one + "\"}");
    CHECK(gone.getSubDoc("keep").arraySize("trunk") == 1);
    CHECK(apply(gone.getSubDoc("inverse").dump()).getSubDoc("keep").dump() == both);
    apply(R"({"op":"setPath","lastPath":"/moved.inkwyn","id":")" + one + "\"}");
    CHECK(keep().arrayItem("trunk", 0).getString("lastPath") == "/moved.inkwyn");
    CHECK(keep().arrayItem("trunk", 0).getString("id") == one);
    fs::remove_all(support);
}

TEST_CASE("Keep: a keep.json from before SP-314 — its works marked set aside are the Trunk's", "[keep][capi][SP-314]") {
    const auto support = freshDir("legacy");
    fs::create_directories(support);
    std::ofstream(support / "keep.json") << R"({"schema":"scrivi.keep.v1","shelfSide":"left","works":[
        {"projectID":"a","lastPath":"/a","x":1,"y":2,"scale":1,"z":3,"setAsideAt":"2026-12-25T00:00:00Z"},
        {"projectID":"b","lastPath":"/b","x":4,"y":5,"scale":1,"z":6}]})";
    const char* as = support.c_str();
    const JsonDoc keep = ok(scrivi_keep_get(as)).getSubDoc("keep");
    REQUIRE(keep.arraySize("works") == 1);
    REQUIRE(keep.arraySize("trunk") == 1);
    CHECK(keep.arrayItem("trunk", 0).getString("projectID") == "a");
    const std::string id = keep.arrayItem("trunk", 0).getString("id");
    CHECK_FALSE(id.empty());
    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"a","lastPath":"/a2","x":0,"y":0})"));   // the user's case
    CHECK(ok(scrivi_keep_get(as)).getSubDoc("keep").arrayItem("trunk", 0).getString("id") == id);   // the same once written
    fs::remove_all(support);
}

TEST_CASE("Keep: a refused op changes nothing — a batch is all or nothing", "[keep][capi]") {
    const auto support = freshDir("refuse");
    const char* as = support.c_str();
    ok(scrivi_keep_apply(as, R"({"op":"admit","projectID":"p1","lastPath":"","x":0,"y":0})"));
    const std::string before = slurp(support / "keep.json");
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"admit","projectID":"p1","lastPath":"","x":0,"y":0})")));   // twice
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"move","projectID":"nope","x":0,"y":0})")));
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"scale","projectID":"p1","scale":9})")));
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"unshelve","projectID":"p1"})")));
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"setShelfSide","side":"top"})")));
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"fly","projectID":"p1"})")));
    CHECK(refused(scrivi_keep_apply(as, "not json")));
    CHECK(refused(scrivi_keep_apply(as, R"({"op":"batch","ops":[{"op":"move","projectID":"p1","x":5,"y":5},{"op":"move","projectID":"nope","x":1,"y":1}]})")));
    CHECK(slurp(support / "keep.json") == before);
    fs::remove_all(support);
}

// ---- T-0708: the project summary -------------------------------------------------------------------------------------

TEST_CASE("Summary: a project's title, authors and words without opening it; the cache follows the index", "[keep][capi]") {
    KeepProject p(3, 4);   // 3 scenes × 4 words
    p.close();
    // Nothing built an index since the saves were applied to no cache: the first summary scans.
    JsonDoc s = p.summary();
    CHECK(s.getString("title") == "Keep Test");
    CHECK(s.getString("projectID") == p.projectID);
    CHECK(s.getInt64("wordCount") == 12);
    CHECK(s.getInt64("sceneCount") == 3);
    CHECK(s.getInt64("chapterCount") == 1);
    REQUIRE(s.arraySize("authors") == 1);
    CHECK(s.arrayItem("authors", 0).getString("displayName") == "Ada");
    CHECK(s.getString("form") == "novel");
    CHECK(s.getInt64("bar") == 50000);
    CHECK(s.getBool("barIsDefault"));
    CHECK(s.getString("suggestion").empty());
    CHECK_FALSE(s.getString("modifiedAt").empty());

    // An index build writes the cache; from then on the summary reads it.
    p.buildIndex();
    CHECK(p.summary().getString("wordCountSource") == "cache");
    CHECK(p.summary().getInt64("wordCount") == 12);

    // A save keeps it current (through the index while it is held)…
    p.save(p.scenes[1], 10);
    s = p.summary();
    CHECK(s.getString("wordCountSource") == "cache");
    CHECK(s.getInt64("wordCount") == 18);

    // …and with no index held, on the cache itself.
    p.close();
    p.save(p.scenes[0], 1);
    s = p.summary();
    CHECK(s.getString("wordCountSource") == "cache");
    CHECK(s.getInt64("wordCount") == 15);

    // A structural edit marks it stale until the next build; the summary is still exact (a scan).
    p.buildIndex();
    const std::string chapterID = ok(scrivi_open_project(p.r(), p.s(), "identity-001")).arrayItem("scenes", 0).getString("chapterID");
    ok(scrivi_create_scene(p.r(), p.s(), p.projectID.c_str(), chapterID.c_str(), p.scenes[2].id.c_str(), "",
                           "identity-001", "persona-001", "Ada"));
    s = p.summary();
    CHECK(s.getInt64("sceneCount") == 4);
    CHECK(s.getInt64("wordCount") == 15);
    p.buildIndex();
    s = p.summary();
    CHECK(s.getString("wordCountSource") == "cache");
    CHECK(s.getInt64("sceneCount") == 4);
    CHECK(s.getInt64("wordCount") == 15);
}

TEST_CASE("Summary: an edit that drops the index makes the cache stale — the next summary is still exact", "[keep][capi]") {
    KeepProject p(3, 4);
    p.buildIndex();
    REQUIRE(p.summary().getString("wordCountSource") == "cache");
    ok(scrivi_delete_scene(p.r(), p.scenes[2].id.c_str()));   // drops the whole index; nothing rebuilds it yet
    const JsonDoc s = p.summary();
    CHECK(s.getString("wordCountSource") == "scan");
    CHECK(s.getInt64("sceneCount") == 2);
    CHECK(s.getInt64("wordCount") == 8);
}

TEST_CASE("Summary: a cut across scenes, its undo and its redo keep the cache fresh AND exact (I-0431)", "[keep][capi]") {
    KeepProject p(4, 4);   // "w w w w" each
    p.buildIndex();
    const auto check = [&](int words, int scenes) {
        const JsonDoc s = p.summary();
        CHECK(s.getString("wordCountSource") == "cache");
        CHECK(s.getInt64("wordCount") == words);
        CHECK(s.getInt64("sceneCount") == scenes);
    };
    const auto cut = [&](const std::string& range) {
        return ok(scrivi_range_cut(p.r(), range.c_str(), "identity-001", "persona-001", "Ada"));
    };
    // From after scene 0's second word to before scene 2's last: "w w" + " w" is left of the three.
    const std::string range = ok(scrivi_range_read(p.r(), p.scenes[0].id.c_str(), 3, p.scenes[2].id.c_str(), 5)).getSubDoc("range").dump();
    const JsonDoc gone = cut(range);
    check(7, 2);
    const JsonDoc back = ok(scrivi_range_paste(p.r(), gone.getSubDoc("range").dump().c_str(), gone.getString("undoCaretSceneID").c_str(),
                                               gone.getInt64("undoCaretByte"), "w w w", "identity-001", "persona-001", "Ada"));
    check(16, 4);
    cut(back.getSubDoc("range").dump());
    check(7, 2);
}

TEST_CASE("Summary: with its cache, a fixed number of file reads however many scenes", "[keep][capi]") {
    const auto readsFor = [](int scenes) {
        KeepProject p(scenes);
        p.buildIndex();
        p.close();
        scrivi::platform::LocalFileSystem real;
        scrivi::testing::CountingFileSystem counting{real};
        scrivi::CoreServices services;
        services.fileSystem = &counting;
        auto r = scrivi::keep::summarizeProject(services, p.root.string());
        REQUIRE(r.ok());
        CHECK(r.value().getString("wordCountSource") == "cache");
        CHECK(r.value().getInt64("sceneCount") == scenes);
        return counting.total().reads();
    };
    const auto few = readsFor(2);
    const auto many = readsFor(25);
    CHECK(few == many);
    CHECK(many <= 5);   // project.json, the personas, the members, the cache
}

TEST_CASE("Summary: a missing project is refused", "[keep][capi]") {
    const auto d = freshDir("missing");
    CHECK(refused(scrivi_get_project_summary((d / "Nope.inkwyn").c_str())));
    fs::remove_all(d);
}

// ---- T-0709: form, bar and suggestion ---------------------------------------------------------------------------------

TEST_CASE("Literary: form, bar and a dismissed suggestion persist in project.json and travel with it", "[keep][capi]") {
    KeepProject p(1, 0);
    p.close();
    JsonDoc lit = ok(scrivi_set_project_literary(p.r(), R"({"form":"shortStory"})"));
    CHECK(lit.getString("form") == "shortStory");
    CHECK(lit.getInt64("bar") == 5000);
    CHECK(lit.getBool("barIsDefault"));

    // A long short story: the application suggests a novella — never changes the form itself.
    p.save(p.scenes[0], 17500);
    p.close();
    JsonDoc s = p.summary();
    CHECK(s.getString("form") == "shortStory");
    CHECK(s.getString("suggestion") == "novella");

    // Dismissed: it stays dismissed while the form stays…
    ok(scrivi_set_project_literary(p.r(), R"({"dismissSuggestion":true})"));
    CHECK(p.summary().getString("suggestion").empty());
    // …a novella at 50,000 is a different suggestion, under a different form.
    ok(scrivi_set_project_literary(p.r(), R"({"form":"novella"})"));
    CHECK(p.summary().getString("suggestion").empty());   // 17,500 words: not yet
    p.save(p.scenes[0], 50000);
    p.close();
    CHECK(p.summary().getString("suggestion") == "novel");

    // The writer's own bar, then back to the form's default.
    lit = ok(scrivi_set_project_literary(p.r(), R"({"bar":42000})"));
    CHECK(lit.getInt64("bar") == 42000);
    CHECK_FALSE(lit.getBool("barIsDefault"));
    CHECK(p.summary().getInt64("bar") == 42000);
    lit = ok(scrivi_set_project_literary(p.r(), R"({"bar":null})"));
    CHECK(lit.getInt64("bar") == 30000);

    // In project.json, every other key kept.
    const std::string json = slurp(p.root / "project.json");
    CHECK(json.find("\"literary\"") != std::string::npos);
    CHECK(json.find("Keep Test") != std::string::npos);

    CHECK(refused(scrivi_set_project_literary(p.r(), R"({"form":"epic"})")));
    CHECK(refused(scrivi_set_project_literary(p.r(), R"({"bar":-5})")));
    CHECK(refused(scrivi_set_project_literary(p.r(), R"({"bar":2.5})")));
    CHECK(refused(scrivi_set_project_literary(p.r(), "[]")));
}

// ---- T-0710: the Folio construction -----------------------------------------------------------------------------------

namespace {

JsonDoc folio(const std::string& form, long long words, long long bar, const std::string& id = "project-0001") {
    const std::string in = R"({"projectID":")" + id + R"(","form":")" + form + R"(","words":)" + std::to_string(words) +
                           R"(,"bar":)" + std::to_string(bar) + "}";
    return ok(scrivi_folio_construction(in.c_str()));
}

std::vector<std::string> rowsOf(const JsonDoc& volume) { return volume.getStringArray("rows"); }

int count(const std::vector<std::string>& rows, char c) {
    int n = 0;
    for (const auto& r : rows) { n += static_cast<int>(std::ranges::count(r, c)); }
    return n;
}

}  // namespace

TEST_CASE("Folio: the same input gives the same cells; another work gives other cells", "[keep][capi]") {
    CHECK(folio("novel", 20000, 50000).dump() == folio("novel", 20000, 50000).dump());
    CHECK(rowsOf(folio("novel", 20000, 50000).getSubDoc("primary")) !=
          rowsOf(folio("novel", 20000, 50000, "project-0002").getSubDoc("primary")));
}

TEST_CASE("Folio: nascent 3:2, mature 2:3 with a clean edge; notches 2/1/0 cut into the top (Q6, Q7)", "[keep][capi]") {
    const JsonDoc nascent = folio("novel", 0, 50000).getSubDoc("primary");
    CHECK(nascent.getInt("envelopeHeight") == 32);   // 48 × 32
    CHECK(nascent.getInt64("filledCells") == 0);
    const JsonDoc mature = folio("novel", 50000, 50000).getSubDoc("primary");
    CHECK(mature.getBool("complete"));
    CHECK(mature.getInt("envelopeHeight") == 72);    // 48 × 72
    CHECK(mature.getInt64("filledCells") == mature.getInt64("usableCells"));
    CHECK_FALSE(mature.contains("rows"));            // complete: every usable cell

    CHECK(folio("shortStory", 100, 5000).getSubDoc("primary").arraySize("notches") == 2);
    CHECK(folio("novella", 100, 30000).getSubDoc("primary").arraySize("notches") == 1);
    CHECK(folio("novel", 100, 50000).getSubDoc("primary").arraySize("notches") == 0);
    const auto rows = rowsOf(folio("novella", 100, 30000).getSubDoc("primary"));
    CHECK(rows[0].substr(18, 12) == std::string(12, ' '));   // the V's mouth on the top edge, at the centre
    CHECK(rows[5].substr(23, 2) == "  ");                    // its point, six rows down
    CHECK(rows[6].find(' ') == std::string::npos);
}

TEST_CASE("Folio: growth only adds cells and shrinking removes them in reverse (K21.10)", "[keep][capi]") {
    std::vector<std::string> previous;
    for (long long words = 0; words <= 50000; words += 2500) {
        const auto rows = rowsOf(folio("novel", words, 50000).getSubDoc("primary"));
        if (words == 50000) { break; }   // complete: rows omitted
        for (std::size_t r = 0; r < previous.size(); ++r) {
            for (std::size_t c = 0; c < previous[r].size(); ++c) {
                if (previous[r][c] == '#') { REQUIRE(rows[r][c] == '#'); }
            }
        }
        CHECK(rows.size() >= previous.size());   // the envelope never shrinks while growing
        previous = rows;
    }
    // The cells fill from the top: at a quarter of the bar the first row is full and the last rows are empty.
    const auto quarter = rowsOf(folio("novel", 12500, 50000).getSubDoc("primary"));
    CHECK(quarter.front() == std::string(48, '#'));
    CHECK(count(quarter, '#') > 0);
    CHECK(quarter.back().find('#') == std::string::npos);
}

TEST_CASE("Folio: past the bar, each further volume holds one more bar (Q8)", "[keep][capi]") {
    const JsonDoc one = folio("novel", 75000, 50000);
    CHECK(one.getInt64("volumeCount") == 2);
    CHECK(one.getSubDoc("primary").getBool("complete"));
    CHECK(one.getInt64("retiredCount") == 0);
    REQUIRE(one.contains("growing"));
    CHECK(one.getSubDoc("growing").getInt("index") == 1);
    CHECK_FALSE(one.getSubDoc("growing").getBool("complete"));

    const JsonDoc three = folio("novel", 150000, 50000);   // exactly three bars: three complete volumes
    CHECK(three.getInt64("volumeCount") == 3);
    CHECK(three.getInt64("retiredCount") == 2);
    CHECK_FALSE(three.contains("growing"));

    // SP-247 Q12: a further volume keeps the work's own form — no anticipatory notch.
    CHECK(folio("shortStory", 6000, 5000).getSubDoc("growing").arraySize("notches") == 2);
    CHECK(folio("novella", 31000, 30000).getSubDoc("growing").arraySize("notches") == 1);

    // SP-247 Q13/Q15: at most six behind, for every form; the hindmost is always the LAST volume, still building.
    const JsonDoc seven = folio("novel", 320000, 50000);   // 6.4 bars: five complete behind, the sixth growing
    CHECK(seven.getInt64("retiredCount") == 5);
    CHECK(seven.getSubDoc("growing").getInt("index") == 6);
    CHECK_FALSE(seven.getBool("elided"));
    for (const auto& [form, words, bar] : {std::tuple{"shortStory", 518000LL, 5000LL}, {"novella", 518000LL, 30000LL},
                                           {"novel", 518000LL, 50000LL}}) {
        const JsonDoc many = folio(form, words, bar);
        const long long count = (words + bar - 1) / bar;
        CHECK(many.getInt64("volumeCount") == count);
        CHECK(many.getBool("elided"));
        CHECK(many.getInt64("retiredCount") == 5);
        REQUIRE(many.contains("growing"));
        CHECK(many.getSubDoc("growing").getInt("index") == count - 1);
    }
    const JsonDoc exact = folio("novel", 400000, 50000);   // eight full bars: six complete behind, none building
    CHECK(exact.getBool("elided"));
    CHECK(exact.getInt64("retiredCount") == 6);
    CHECK_FALSE(exact.contains("growing"));
}

TEST_CASE("Folio: bad input is refused", "[keep][capi]") {
    CHECK(refused(scrivi_folio_construction(R"({"projectID":"p","form":"epic","words":1,"bar":10})")));
    CHECK(refused(scrivi_folio_construction(R"({"projectID":"p","form":"novel","words":-1,"bar":10})")));
    CHECK(refused(scrivi_folio_construction(R"({"projectID":"p","form":"novel","words":1,"bar":0})")));
    CHECK(refused(scrivi_folio_construction(R"({"form":"novel","words":1,"bar":10})")));
    CHECK(refused(scrivi_folio_construction("nope")));
}

// ---- T-0711: Organize -------------------------------------------------------------------------------------------------

namespace {

std::string worksJson(int n, double w = 120, double h = 180) {
    std::string s;
    for (int i = 0; i < n; ++i) {
        if (i) { s += ","; }
        s += R"({"projectID":"w)" + std::to_string(i) + R"(","width":)" + std::to_string(w) + R"(,"height":)" +
             std::to_string(h) + R"(,"title":"T)" + std::to_string(n - i) + R"(","form":")" +
             (i % 2 ? "novella" : "novel") + R"("})";
    }
    return s;
}

}  // namespace

TEST_CASE("Organize: deterministic, uses actual sizes, orders and groups", "[keep][capi]") {
    const std::string in = R"({"order":"title","group":"none","spacing":"balanced","works":[)" + worksJson(6) + "]}";
    const JsonDoc a = ok(scrivi_keep_organize(in.c_str()));
    CHECK(a.dump() == ok(scrivi_keep_organize(in.c_str())).dump());
    REQUIRE(a.arraySize("positions") == 6);
    CHECK(a.arrayItem("positions", 0).getString("projectID") == "w5");   // "T1" sorts first
    CHECK_FALSE(a.getBool("overlapped"));
    // Every Folio inside the surface.
    for (std::size_t i = 0; i < a.arraySize("positions"); ++i) {
        const JsonDoc p = a.arrayItem("positions", i);
        CHECK(p.getDouble("x") >= 0);
        CHECK(p.getDouble("x") + 120 <= 1600);
        CHECK(p.getDouble("y") >= 0);
    }
    // Grouped by form, novels (rank 2) after novellas (rank 1): the first is a novella.
    const std::string grouped = R"({"order":"none","group":"form","spacing":"compact","works":[)" + worksJson(6) + "]}";
    CHECK(ok(scrivi_keep_organize(grouped.c_str())).arrayItem("positions", 0).getString("projectID") == "w1");
}

TEST_CASE("Organize: too many to fit overlap rather than shrink (K22.7)", "[keep][capi]") {
    const std::string in = R"({"order":"none","group":"none","spacing":"spacious","works":[)" + worksJson(80) + "]}";
    const JsonDoc r = ok(scrivi_keep_organize(in.c_str()));
    CHECK(r.getBool("overlapped"));
    for (std::size_t i = 0; i < r.arraySize("positions"); ++i) {
        CHECK(r.arrayItem("positions", i).getDouble("y") + 180 <= 1000 + 60);   // within the surface, give or take a nudge
    }
}

// T-0716 (SP-246): strewn across the desk, not in rows; apart whenever they fit (user, 2026-11-29).
TEST_CASE("Organize: strews works apart across the surface", "[keep][capi]") {
    const auto rects = [](const JsonDoc& r, double w, double h) {
        std::vector<std::array<double, 4>> out;
        for (std::size_t i = 0; i < r.arraySize("positions"); ++i) {
            const JsonDoc p = r.arrayItem("positions", i);
            out.push_back({p.getDouble("x"), p.getDouble("y"), w, h});
        }
        return out;
    };
    const auto overlaps = [](const std::array<double, 4>& a, const std::array<double, 4>& b) {
        return a[0] < b[0] + b[2] && b[0] < a[0] + a[2] && a[1] < b[1] + b[3] && b[1] < a[1] + a[3];
    };
    // Desk-sized Folios: they fit, so none overlaps, and they reach across the surface rather than a band of rows.
    for (const int n : {3, 6, 12}) {
        const std::string in = R"({"works":[)" + worksJson(n, 240, 160) + "]}";
        const auto r = rects(ok(scrivi_keep_organize(in.c_str())), 240, 160);
        CHECK_FALSE(ok(scrivi_keep_organize(in.c_str())).getBool("overlapped"));
        std::set<long> ys;
        double minX = 1e9, maxX = -1e9, minY = 1e9, maxY = -1e9;
        for (std::size_t i = 0; i < r.size(); ++i) {
            for (std::size_t j = i + 1; j < r.size(); ++j) { CHECK_FALSE(overlaps(r[i], r[j])); }
            ys.insert(std::lround(r[i][1]));
            minX = std::min(minX, r[i][0]); maxX = std::max(maxX, r[i][0] + 240);
            minY = std::min(minY, r[i][1]); maxY = std::max(maxY, r[i][1] + 160);
            CHECK(r[i][0] >= 0); CHECK(r[i][0] + 240 <= 1600); CHECK(r[i][1] >= 0); CHECK(r[i][1] + 160 <= 1000);
        }
        CHECK(ys.size() == r.size());   // no two on one line
        if (n >= 6) { CHECK(maxX - minX > 1000); CHECK(maxY - minY > 600); }   // strewn, not huddled
    }
    // Phone-sized Folios (twice as large): six still lie apart; twelve cannot, so they overlap — never shrink.
    const std::string six = R"({"works":[)" + worksJson(6, 480, 320) + "]}";
    CHECK_FALSE(ok(scrivi_keep_organize(six.c_str())).getBool("overlapped"));
    const std::string twelve = R"({"works":[)" + worksJson(12, 480, 320) + "]}";
    const JsonDoc crowded = ok(scrivi_keep_organize(twelve.c_str()));
    CHECK(crowded.getBool("overlapped"));
    for (const auto& q : rects(crowded, 480, 320)) {
        CHECK(q[0] >= 0); CHECK(q[0] + 480 <= 1600); CHECK(q[1] >= 0); CHECK(q[1] + 320 <= 1000);
    }
}

TEST_CASE("Organize: refuses unknown options and bad works", "[keep][capi]") {
    CHECK(refused(scrivi_keep_organize(R"({"order":"colour","works":[]})")));
    CHECK(refused(scrivi_keep_organize(R"({"group":"genre","works":[]})")));
    CHECK(refused(scrivi_keep_organize(R"({"spacing":"tight","works":[]})")));
    CHECK(refused(scrivi_keep_organize(R"({"works":[{"projectID":"a","width":0,"height":1}]})")));
    CHECK(refused(scrivi_keep_organize(R"({"works":[{"projectID":"a","width":1,"height":1},{"projectID":"a","width":1,"height":1}]})")));
}

// SP-246 Q11 (TU-11): room for a newly admitted work — the centre, neighbours jostled only slightly, no chain reactions.
TEST_CASE("Make room: the newcomer goes at the centre; only works it overlaps move, and only slightly", "[keep][capi]") {
    // Incoming 300 × 200 at the centre of 1600 × 1000: (650, 400)–(950, 600).
    const std::string in = R"({"incoming":{"projectID":"new","width":300,"height":200},"works":[
        {"projectID":"left","x":500,"y":420,"width":200,"height":150},
        {"projectID":"far","x":50,"y":50,"width":200,"height":150},
        {"projectID":"under","x":650,"y":400,"width":300,"height":200}]})";
    const JsonDoc r = ok(scrivi_keep_make_room(in.c_str()));
    CHECK(r.dump() == ok(scrivi_keep_make_room(in.c_str())).dump());   // deterministic
    CHECK(r.getSubDoc("position").getDouble("x") == 650);
    CHECK(r.getSubDoc("position").getDouble("y") == 400);
    REQUIRE(r.arraySize("moves") == 2);                                  // "far" does not overlap: it stays
    const double cap = 0.25 * 300;
    for (std::size_t i = 0; i < 2; ++i) {
        const auto m = r.arrayItem("moves", i);
        CHECK(m.getString("projectID") != "far");
        if (m.getString("projectID") == "left") {
            // Its centre (600, 495) is left of the newcomer's (800, 500): it moves left, by what clears it (50), not more.
            CHECK(m.getDouble("x") < 500);
            CHECK(500 - m.getDouble("x") <= cap + 1e-6);
            CHECK(m.getDouble("x") + 200 <= 650 + 1e-6);
        } else {
            // Exactly under the newcomer: clearing it would take the whole width, so it moves only the cap.
            CHECK(std::hypot(m.getDouble("x") - 650, m.getDouble("y") - 400) <= cap + 1e-6);
            CHECK(std::hypot(m.getDouble("x") - 650, m.getDouble("y") - 400) > 0);
        }
    }
}

TEST_CASE("Make room: an empty Keep moves nothing; a work is never pushed off the surface", "[keep][capi]") {
    const JsonDoc empty = ok(scrivi_keep_make_room(R"({"incoming":{"projectID":"n","width":300,"height":200}})"));
    CHECK(empty.arraySize("moves") == 0);
    // A tiny surface: the overlapped work is already at the edge, and may not cross it.
    const JsonDoc r = ok(scrivi_keep_make_room(R"({"surface":{"width":400,"height":300},
        "incoming":{"projectID":"n","width":300,"height":200},
        "works":[{"projectID":"a","x":0,"y":50,"width":200,"height":200}]})"));
    for (std::size_t i = 0; i < r.arraySize("moves"); ++i) { CHECK(r.arrayItem("moves", i).getDouble("x") >= 0); }
}

TEST_CASE("Make room: refuses bad input", "[keep][capi]") {
    CHECK(refused(scrivi_keep_make_room("[]")));
    CHECK(refused(scrivi_keep_make_room(R"({"incoming":{"width":3,"height":2}})")));
    CHECK(refused(scrivi_keep_make_room(R"({"incoming":{"projectID":"n","width":0,"height":2}})")));
    CHECK(refused(scrivi_keep_make_room(R"({"incoming":{"projectID":"n","width":3,"height":2},
        "works":[{"projectID":"n","x":0,"y":0,"width":1,"height":1}]})")));
}

// EP-066 SP-255 Q1 (Epic Q2): rummaging's push, in the core — the Mac's rule (SP-248 Q5), so both platforms push alike.
TEST_CASE("Rummage: each overlapped work is pushed away by a quarter of its shorter side; others and the dragged stay",
          "[keep][capi]") {
    // Dragged 200 × 200 at (500, 400): centre (600, 500).
    const std::string in = R"({"dragged":{"projectID":"d","x":500,"y":400,"width":200,"height":200},"works":[
        {"projectID":"d","x":500,"y":400,"width":200,"height":200},
        {"projectID":"right","x":650,"y":400,"width":200,"height":120},
        {"projectID":"under","x":500,"y":400,"width":200,"height":200},
        {"projectID":"far","x":50,"y":50,"width":200,"height":150}]})";
    const JsonDoc r = ok(scrivi_keep_rummage(in.c_str()));
    CHECK(r.dump() == ok(scrivi_keep_rummage(in.c_str())).dump());   // deterministic
    REQUIRE(r.arraySize("moves") == 2);   // not the dragged work, not "far"
    for (std::size_t i = 0; i < 2; ++i) {
        const auto m = r.arrayItem("moves", i);
        const std::string id = m.getString("projectID");
        if (id == "right") {
            // Its centre (750, 460) from (600, 500): along (150, -40) normalised, by 120 / 4 = 30.
            const double len = std::hypot(150.0, -40.0);
            CHECK(m.getDouble("x") == Catch::Approx(650 + 150 / len * 30));
            CHECK(m.getDouble("y") == Catch::Approx(400 - 40 / len * 30));
        } else {
            CHECK(id == "under");   // dead centre: right, by 200 / 4
            CHECK(m.getDouble("x") == Catch::Approx(550));
            CHECK(m.getDouble("y") == Catch::Approx(400));
        }
    }
}

TEST_CASE("Rummage: nothing overlapped moves nothing; a pushed work keeps a quarter on the surface; bad input refused",
          "[keep][capi]") {
    const JsonDoc none = ok(scrivi_keep_rummage(R"({"dragged":{"projectID":"d","x":0,"y":0,"width":10,"height":10},
        "works":[{"projectID":"a","x":500,"y":500,"width":10,"height":10}]})"));
    CHECK(none.arraySize("moves") == 0);
    // At the right edge of a 400-wide surface, pushed right: held with a quarter of its 100-wide side (25) still on it.
    const JsonDoc edge = ok(scrivi_keep_rummage(R"({"surface":{"width":400,"height":300},
        "dragged":{"projectID":"d","x":280,"y":100,"width":100,"height":100},
        "works":[{"projectID":"a","x":370,"y":100,"width":100,"height":100}]})"));
    REQUIRE(edge.arraySize("moves") == 1);
    CHECK(edge.arrayItem("moves", 0).getDouble("x") == Catch::Approx(375));
    CHECK(refused(scrivi_keep_rummage("[]")));
    CHECK(refused(scrivi_keep_rummage(R"({"dragged":{"x":0,"y":0,"width":1,"height":1}})")));
    CHECK(refused(scrivi_keep_rummage(R"({"dragged":{"projectID":"d","x":0,"y":0,"width":0,"height":1}})")));
    CHECK(refused(scrivi_keep_rummage(R"({"dragged":{"projectID":"d","x":0,"y":0,"width":1,"height":1},
        "works":[{"projectID":"a","x":0,"y":0,"width":1,"height":1},{"projectID":"a","x":0,"y":0,"width":1,"height":1}]})")));
}

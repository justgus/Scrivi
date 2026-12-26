// EP-065 S7 (SP-301, T-0926): a passage followed through its work's later edits (Q2, Q3, Q5), and the Mosaic's follow, adopt and
// object tiles (Q1, Q6, Q8, Q9).
#include <catch2/catch_test_macros.hpp>
#include "scrivi/scrivi.h"
#include "util/Json.hpp"
#include <atomic>
#include <filesystem>
#include <fstream>
#include <iterator>
#include <string>
#include <vector>
#include <unistd.h>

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
    JsonDoc env = envelope(raw);
    INFO("envelope: " << env.dump());
    REQUIRE(env.getBool("ok"));
    return env.getSubDoc("result");
}
bool failed(const char* raw) { return !envelope(raw).getBool("ok"); }

// A project of three scenes, its history open.
struct Work {
    fs::path base;
    std::string root, support, projectID, chapter;
    std::vector<std::string> scene;
    Work() {
        static std::atomic<int> n{0};
        base = fs::temp_directory_path() / ("scrivi-follow-" + std::to_string(::getpid()) + "-" + std::to_string(n++));
        root = (base / "W.inkwyn").string();
        support = (base / "support").string();
        fs::create_directories(root);
        fs::create_directories(support);
        projectID = ok(scrivi_create_project(root.c_str(), support.c_str(), "W", "w", "identity-001", "persona-001", "A")).getString("projectID");
        const auto o = ok(scrivi_open_project(root.c_str(), support.c_str(), "identity-001"));
        scene.push_back(o.getSubDoc("activeScene").getString("sceneID"));
        chapter = o.arrayItem("scenes", 0).getString("chapterID");
        for (int i = 0; i < 2; ++i)
            scene.push_back(ok(scrivi_create_scene(root.c_str(), support.c_str(), projectID.c_str(), chapter.c_str(), scene.back().c_str(), "",
                                                   "identity-001", "persona-001", "A")).getString("sceneID"));
        scrivi_free(scrivi_history_open(root.c_str()));
        for (const auto& s : scene) scrivi_free(scrivi_history_seed_scene(root.c_str(), s.c_str(), ""));   // as the app does before a first edit
    }
    ~Work() {
        scrivi_free(scrivi_history_close(root.c_str()));
        std::error_code ec;
        fs::remove_all(base, ec);
    }
    std::string now() const { return ok(scrivi_trunk_revisions(root.c_str(), "{}")).getString("current"); }
    std::string write(int s, const std::string& text) const {
        scrivi_free(scrivi_history_record_event(root.c_str(), scene[s].c_str(), text.c_str(), R"({"kind":"typing","cursorBefore":0,"cursorAfter":0})"));
        return now();
    }
    void barrier(const JsonDoc& params) const { (void)ok(scrivi_history_record_barrier(root.c_str(), params.dump().c_str())); }
    void undo() const { scrivi_free(scrivi_history_undo(root.c_str())); }
    // The provenance of `words` in `text`, the scene's at `event`.
    JsonDoc taken(const std::string& event, int s, const std::string& text, const std::string& words) const {
        JsonDoc p;
        p.setString("projectID", projectID);
        p.setString("eventID", event);
        p.setString("sceneID", scene[s]);
        p.setInt64("offsetUtf8", static_cast<int64_t>(text.find(words)));
        p.setInt64("length", static_cast<int64_t>(words.size()));
        return p;
    }
    JsonDoc follow(const JsonDoc& p) const {
        JsonDoc in;
        in.appendToArray("passages", std::move(parseJson(p.dump()).value()));
        const auto r = ok(scrivi_trunk_follow(root.c_str(), in.dump().c_str()));
        REQUIRE(r.arraySize("passages") == 1);
        return r.arrayItem("passages", 0);
    }
    // What the work's history holds where `p` says.
    std::string read(const JsonDoc& p) const {
        const auto w = ok(scrivi_trunk_work_at(root.c_str(), p.getString("eventID").c_str()));
        for (std::size_t i = 0; i < w.arraySize("scenes"); ++i) {
            const auto s = w.arrayItem("scenes", i);
            if (s.getString("sceneID") == p.getString("sceneID"))
                return w.getString("text").substr(static_cast<std::size_t>(s.getInt64("startUtf8") + p.getInt64("offsetUtf8")),
                                                  static_cast<std::size_t>(p.getInt64("length")));
        }
        return {};
    }
};

const std::string kText = "Night fell. The cat sat by the café door. Rain came.";
const std::string kWords = "The cat sat by the café door.";

}  // namespace

TEST_CASE("[SP-301] follow: what is written inside a passage is its own; beside it is not (AC2)", "[trunk][SP-301]") {
    Work w;
    const auto p = w.taken(w.write(0, kText), 0, kText, kWords);
    CHECK(w.follow(p).getString("state") == "same");
    // Beside it, and in another scene: not its words — even where the change could be read as inside ("The dog ran. " before "The").
    w.write(0, "Night fell. The dog ran. The cat sat by the café door. Rain came.");
    CHECK(w.follow(p).getString("state") == "same");
    w.write(0, kText);   // and taken out again
    CHECK(w.follow(p).getString("state") == "same");
    w.write(0, "Night fell. The cat sat by the café door. The rain came. More rain.");
    w.write(1, "Another scene: The cat sat.");
    CHECK(w.follow(p).getString("state") == "same");
    // Inside it: a word added, then its first word changed. The event is the last that changed IT, and names its place there.
    w.write(0, "Night fell. The cat sat by the café door. The rain came.");
    w.write(0, "Night fell. The cat sat quietly by the café door. The rain came.");
    const auto changed = w.write(0, "Night fell. A cat sat quietly by the café door. The rain came.");
    w.write(0, "At last night fell. A cat sat quietly by the café door. The rain came.");
    const auto f = w.follow(p);
    REQUIRE(f.getString("state") == "newer");
    CHECK(f.getString("text") == "A cat sat quietly by the café door.");
    CHECK(f.getSubDoc("provenance").getString("eventID") == changed);
    CHECK(w.read(f.getSubDoc("provenance")) == f.getString("text"));
    CHECK(!f.getString("at").empty());
    CHECK(!f.getBool("otherBranch"));
    CHECK(w.follow(f.getSubDoc("provenance")).getString("state") == "same");   // adopted, it is up to date
    // Changed back to what it was: nothing newer to say.
    w.write(0, "Night fell. A cat sat quietly by the café door. The rain came.");
    w.write(0, "Night fell. The cat sat quietly by the café door. The rain came.");
    w.write(0, "Night fell. The cat sat by the café door. The rain came.");
    CHECK(w.follow(p).getString("state") == "same");
}

TEST_CASE("[SP-301] follow: removed, undone, and put back elsewhere (AC3)", "[trunk][SP-301]") {
    Work w;
    const auto p = w.taken(w.write(0, kText), 0, kText, kWords);
    w.write(0, "Night fell. Rain came.");
    CHECK(w.follow(p).getString("state") == "gone");
    w.undo();   // the edit undone: it recovers by itself
    CHECK(w.follow(p).getString("state") == "same");
    w.write(0, "Night fell. Rain came.");
    w.write(2, "Later. " + kWords);   // cut, and pasted in another scene
    CHECK(w.follow(p).getString("state") == "same");
    // Its scene deleted from the manuscript.
    const std::string two = "Two lights burned.";
    const auto q = w.taken(w.write(1, two), 1, two, "lights burned");
    scrivi_free(scrivi_history_close(w.root.c_str()));
    (void)ok(scrivi_delete_scene(w.root.c_str(), w.scene[1].c_str()));
    CHECK(w.follow(q).getString("state") == "gone");
    // An event the history does not hold; a work that is not there.
    auto lost = w.taken("evt_nope", 0, kText, kWords);
    CHECK(w.follow(lost).getString("state") == "unresolved");
    CHECK(failed(scrivi_trunk_follow((w.root + "-away").c_str(), R"({"passages":[]})")));
    CHECK(failed(scrivi_trunk_follow(w.root.c_str(), "[]")));
}

// [SP-310] The look after an edit reads only the chapters that changed: over a share, all of Dumas's cost 19 s each time.
TEST_CASE("[SP-310] the manuscript's order is read again only where its folders changed", "[trunk][SP-310]") {
    Work w;
    const auto event = w.write(0, kText);
    const auto made = ok(scrivi_create_chapter(w.root.c_str(), w.support.c_str(), w.projectID.c_str(), "identity-001", "persona-001", "A", w.chapter.c_str()));
    const std::string other = made.getString("chapterID");
    const auto addScene = [&](const std::string& chapter) {   // changes the chapter's folder, as every save does
        return ok(scrivi_create_scene(w.root.c_str(), w.support.c_str(), w.projectID.c_str(), chapter.c_str(), "", "", "identity-001", "persona-001", "A")).getString("sceneID");
    };
    w.scene.push_back(addScene(other));
    scrivi_free(scrivi_history_seed_scene(w.root.c_str(), w.scene[3].c_str(), ""));
    w.write(3, "Two lights burned.");
    const auto inManuscript = [&](int s) {
        const auto at = ok(scrivi_trunk_work_at(w.root.c_str(), w.now().c_str()));
        for (std::size_t i = 0; i < at.arraySize("scenes"); ++i)
            if (at.arrayItem("scenes", i).getString("sceneID") == w.scene[s]) return at.arrayItem("scenes", i).getBool("current");
        return false;
    };
    CHECK(inManuscript(0));
    CHECK(inManuscript(3));
    // Another ID put in the second chapter's sidecar, its folder untouched: seen only if the file is opened again.
    fs::path sidecar;
    std::string text;
    for (const auto& e : fs::recursive_directory_iterator(fs::path(w.root) / "manuscript")) {
        const auto name = e.path().filename().string();
        if (!name.ends_with(".meta.json") || name == "chapter.meta.json" || name == "manuscript.meta.json") continue;
        std::ifstream in(e.path(), std::ios::binary);
        const std::string t{std::istreambuf_iterator<char>(in), {}};
        if (t.find(w.scene[3]) != std::string::npos) { sidecar = e.path(); text = t; }
    }
    REQUIRE_FALSE(sidecar.empty());
    auto& last = text[text.find(w.scene[3]) + w.scene[3].size() - 1];
    last = last == '0' ? '1' : '0';
    std::ofstream(sidecar, std::ios::binary) << text;
    (void)addScene(w.chapter);
    CHECK(inManuscript(0));
    CHECK(inManuscript(3));         // its chapter did not change: not opened
    (void)addScene(other);
    CHECK_FALSE(inManuscript(3));   // it did: read again
    // The look goes by the same order: a scene deleted is gone at once.
    const auto p = w.taken(event, 0, kText, kWords);
    CHECK(w.follow(p).getString("state") == "same");
    scrivi_free(scrivi_history_close(w.root.c_str()));
    (void)ok(scrivi_delete_scene(w.root.c_str(), w.scene[0].c_str()));
    CHECK(w.follow(p).getString("state") == "gone");
}

TEST_CASE("[SP-301] follow: through a split and a merge; a split through it cannot be told (AC3)", "[trunk][SP-301]") {
    Work w;
    const auto e = w.write(0, kText);
    const auto p = w.taken(e, 0, kText, kWords), whole = w.taken(e, 0, kText, "door. Rain");
    const auto rewrite = [&](const std::vector<std::pair<int, std::string>>& after, const std::vector<std::pair<int, std::string>>& before) {
        JsonDoc b, texts, was, payload;
        b.setString("barrierKind", "structural");
        for (const auto& [s, t] : after) texts.setString(w.scene[s], t);
        for (const auto& [s, t] : before) was.setString(w.scene[s], t);
        payload.setString("op", "x");
        b.setSubDoc("sceneTexts", std::move(texts));
        b.setSubDoc("sceneTextsBefore", std::move(was));
        b.setSubDoc("structuralPayload", std::move(payload));
        w.barrier(b);
    };
    rewrite({{0, "Night fell."}, {1, "The cat sat by the café door."}, {2, "Rain came."}}, {{0, kText}});
    CHECK(w.follow(p).getString("state") == "same");   // its words, whole, in the new scene
    CHECK(w.follow(whole).getString("state") == "unresolved");   // divided
    w.write(1, "The black cat sat by the café door.");   // and it is followed there
    auto f = w.follow(p);
    REQUIRE(f.getString("state") == "newer");
    CHECK(f.getSubDoc("provenance").getString("sceneID") == w.scene[1]);
    CHECK(f.getString("text") == "The black cat sat by the café door.");
    rewrite({{0, "Night fell.\n\nThe black cat sat by the café door."}}, {{0, "Night fell."}, {1, "The black cat sat by the café door."}});   // merged back
    w.write(0, "Night fell.\n\nThe black cat slept by the café door.");
    f = w.follow(p);
    REQUIRE(f.getString("state") == "newer");
    CHECK(f.getString("text") == "The black cat slept by the café door.");
    CHECK(f.getSubDoc("provenance").getString("sceneID") == w.scene[0]);
    CHECK(w.read(f.getSubDoc("provenance")) == f.getString("text"));
}

TEST_CASE("[SP-301] follow: its own branch, said when the work is on another; several scenes (AC2)", "[trunk][SP-301]") {
    Work w;
    w.write(0, kText);
    const std::string first = "Night fell. The cat slept. Rain came.";
    const auto p = w.taken(w.write(0, first), 0, first, "The cat slept.");
    w.write(0, "Night fell. The cat slept well. Rain came.");
    w.undo();
    w.undo();
    w.write(0, "Night fell. No cat. Rain came.");   // the work goes another way
    const auto f = w.follow(p);
    CHECK(f.getBool("otherBranch"));
    REQUIRE(f.getString("state") == "newer");
    CHECK(f.getString("text") == "The cat slept well.");

    const std::string a = "One. The end of one.", b = "The start of two. Two.";
    w.write(1, a);
    const auto e = w.write(2, b);
    auto across = w.taken(e, 1, a, "The end of one.");
    across.appendToArray("scenes", w.taken(e, 1, a, "The end of one."));
    across.appendToArray("scenes", w.taken(e, 2, b, "The start of two."));
    CHECK(w.follow(across).getString("state") == "same");
    w.write(2, "The very start of two. Two.");
    const auto g = w.follow(across);
    REQUIRE(g.getString("state") == "newer");
    CHECK(g.getString("text") == "The end of one.\n\nThe very start of two.");
    REQUIRE(g.getSubDoc("provenance").arraySize("scenes") == 2);
    CHECK(w.read(g.getSubDoc("provenance").arrayItem("scenes", 1).getString("sceneID").empty() ? JsonDoc{} : [&] {
        auto s = g.getSubDoc("provenance").arrayItem("scenes", 1);
        s.setString("eventID", g.getSubDoc("provenance").getString("eventID"));
        return s;
    }()) == "The very start of two.");
}

TEST_CASE("[SP-301] Mosaic: follow, keep, adopt and World objects are acts; earlier states keep their words (AC1, AC4, AC5)", "[trunk][mosaic][SP-301]") {
    Work w;
    const char* s = w.support.c_str();
    const std::string id = ok(scrivi_mosaic_create(s, "M")).getSubDoc("mosaic").getString("mosaicID");
    const auto act = [&](const std::string& ops) { return ok(scrivi_mosaic_apply(s, id.c_str(), ("{\"ops\":[" + ops + "]}").c_str())); };
    const auto refused = [&](const std::string& ops) { return failed(scrivi_mosaic_apply(s, id.c_str(), ("{\"ops\":[" + ops + "]}").c_str())); };
    const auto tile = [&](std::size_t i) { return ok(scrivi_mosaic_get(s, id.c_str())).getSubDoc("mosaic").arrayItem("tiles", i); };
    const std::string from = R"("provenance":{"projectID":"p","eventID":"e1","sceneID":"s1","offsetUtf8":0,"length":3})";
    const std::string object = R"("kind":"object","objectID":"obj_1","displayName":"Athos","worldID":"world_1","projectID":"p","x":0,"y":0)";
    const auto made = act(R"({"op":"add","tiles":[{"kind":"passage","x":0,"y":0,"text":"Old",)" + from + R"(},{"kind":"note","x":9,"y":0,"text":"n"},{)" +
                          object + R"(,"objectKind":"character"}]})").getStringArray("made");
    REQUIRE(made.size() == 3);
    const auto op = [&](const char* name, int i, const std::string& rest) { return R"({"op":")" + std::string(name) + R"(","id":")" + made[i] + "\"" + rest + "}"; };
    CHECK(!tile(0).getBool("follow"));   // pinned unless asked
    CHECK(tile(2).getString("displayName") == "Athos");
    CHECK(refused(op("adopt", 0, R"(,"text":"New",)" + from)));   // not following
    CHECK(refused(op("follow", 1, R"(,"on":true)")));
    CHECK(refused(R"({"op":"order","ids":[")" + made[2] + "\"]}"));   // Q9
    CHECK(refused(R"({"op":"add","tiles":[{)" + object + R"(,"objectKind":"scene"}]})"));   // not a World's
    CHECK(refused(R"({"op":"add","tiles":[{)" + object + "}]}"));
    (void)act(R"({"op":"link","from":")" + made[0] + R"(","to":")" + made[2] + "\"}");
    const auto following = act(op("follow", 0, R"(,"on":true)")).getSubDoc("mosaic").getString("eventID");
    CHECK(tile(0).getBool("follow"));
    (void)act(op("follow", 0, R"(,"on":true,"seen":"e2")"));
    CHECK(tile(0).getString("seen") == "e2");
    CHECK(refused(op("adopt", 0, R"(,"text":"",)" + from)));
    (void)act(op("adopt", 0, R"(,"text":"New","provenance":{"projectID":"p","eventID":"e3","sceneID":"s1","offsetUtf8":0,"length":3})"));
    CHECK(tile(0).getString("text") == "New");
    CHECK(tile(0).getSubDoc("provenance").getString("eventID") == "e3");
    CHECK(!tile(0).contains("seen"));
    CHECK(tile(0).getBool("follow"));
    const auto then = ok(scrivi_mosaic_go_to(s, id.c_str(), following.c_str())).getSubDoc("mosaic").arrayItem("tiles", 0);
    CHECK(then.getString("text") == "Old");
    CHECK(then.getSubDoc("provenance").getString("eventID") == "e1");
    (void)act(op("follow", 0, R"(,"on":false)"));
    CHECK(!tile(0).contains("follow"));
}

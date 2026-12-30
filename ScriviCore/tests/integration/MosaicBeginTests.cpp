// EP-065 S8 (SP-302, T-0930): a new work from a Mosaic's order — its scenes, outlines, tags, To Dos, World links and origins, the
// Mosaic and the sources untouched, and nothing left when it fails (Q2–Q8, Q13–Q15).
#include <catch2/catch_test_macros.hpp>
#include "scrivi/scrivi.h"
#include "util/Json.hpp"
#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <string>
#include <thread>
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
JsonDoc copyDoc(const JsonDoc& d) { return std::move(parseJson(d.dump(0)).value()); }

// Every file under `root` and what it holds.
std::map<std::string, std::string> files(const fs::path& root) {
    std::map<std::string, std::string> out;
    for (const auto& e : fs::recursive_directory_iterator(root)) {
        if (!e.is_regular_file()) continue;
        std::ifstream in(e.path(), std::ios::binary);
        std::ostringstream text;
        text << in.rdbuf();
        out[fs::relative(e.path(), root).string()] = text.str();
    }
    return out;
}

struct Place {
    fs::path base;
    std::string support, mosaic, source, projectID, scene, event, text = "Night fell. The cat sat by the café door.";
    Place() {
        static std::atomic<int> n{0};
        base = fs::temp_directory_path() / ("scrivi-begin-" + std::to_string(::getpid()) + "-" + std::to_string(n++));
        support = (base / "support").string();
        source = (base / "Source.inkwyn").string();
        fs::create_directories(support);
        projectID = ok(scrivi_create_project(source.c_str(), support.c_str(), "The Road", "road", "identity-001", "persona-001", "A")).getString("projectID");
        scene = ok(scrivi_open_project(source.c_str(), support.c_str(), "identity-001")).getSubDoc("activeScene").getString("sceneID");
        scrivi_free(scrivi_history_open(source.c_str()));
        scrivi_free(scrivi_history_seed_scene(source.c_str(), scene.c_str(), ""));
        scrivi_free(scrivi_history_record_event(source.c_str(), scene.c_str(), text.c_str(), R"({"kind":"typing","cursorBefore":0,"cursorAfter":0})"));
        event = ok(scrivi_trunk_revisions(source.c_str(), "{}")).getString("current");
        scrivi_free(scrivi_history_close(source.c_str()));
        mosaic = ok(scrivi_mosaic_create(support.c_str(), "Cats")).getSubDoc("mosaic").getString("mosaicID");
    }
    ~Place() { std::error_code ec; fs::remove_all(base, ec); }
    std::map<std::string, std::string> works;   // projectID → its path, sent as sources beside `source`

    // [SP-312] A Folio of three scenes: "Dawn" (two, the first with everything a scene can have) and "Dusk".
    std::string folio() {
        order({passage("# Dawn\n\nOne lamp.\n\nTwo.\n\n# Dusk\n\nThree cats.", {{"s1", 9}, {"s2", 4}, {"s3", 11}})});
        const auto id = begin("Folio.inkwyn").getString("projectID"), root = at("Folio.inkwyn");
        const auto first = ok(scrivi_open_project(root.c_str(), support.c_str(), "identity-001")).arrayItem("scenes", 0);
        const auto sceneID = first.getString("sceneID"), meta = first.getString("metadataPath");
        (void)ok(scrivi_rename_scene(root.c_str(), meta.c_str(), "The Lamp"));
        (void)ok(scrivi_set_scene_outline(root.c_str(), sceneID.c_str(), "Lit."));
        (void)ok(scrivi_set_scene_tags(root.c_str(), sceneID.c_str(), R"(["light"])"));
        (void)ok(scrivi_set_scene_todo(root.c_str(), sceneID.c_str(), R"([{"text":"Oil","done":true}])"));
        (void)ok(scrivi_set_scene_story_time(root.c_str(), sceneID.c_str(), 5000, "manual", 0, 0, "manual"));
        works[id] = root;
        return id;
    }
    std::string work(const std::string& id, const std::string& title = "Folio") const {
        JsonDoc t;
        t.setString("kind", "work");
        t.setString("projectID", id);
        t.setString("title", title);
        return add(std::move(t));
    }

    JsonDoc apply(JsonDoc op) const {
        JsonDoc ops;
        ops.appendToArray("ops", std::move(op));
        return ok(scrivi_mosaic_apply(support.c_str(), mosaic.c_str(), ops.dump().c_str()));
    }
    std::string add(JsonDoc tile, int x = 0, int y = 0) const {
        tile.setInt64("x", x);
        tile.setInt64("y", y);
        JsonDoc op;
        op.setString("op", "add");
        op.appendToArray("tiles", std::move(tile));
        return apply(std::move(op)).getStringArray("made").at(0);
    }
    std::string note(const std::string& words, int x = 0, int y = 0) const {
        JsonDoc t;
        t.setString("kind", "note");
        t.setString("text", words);
        return add(std::move(t), x, y);
    }
    // `spans`: {scene, length} each; empty: the source scene's `words`.
    std::string passage(const std::string& words, const std::vector<std::pair<std::string, int>>& spans = {}, const std::string& project = "") const {
        JsonDoc p;
        p.setString("projectID", project.empty() ? projectID : project);
        p.setString("workTitle", project.empty() ? "The Road" : "Gone");
        p.setString("eventID", event);
        p.setString("sceneID", spans.empty() ? scene : spans[0].first);
        p.setInt64("offsetUtf8", spans.empty() && text.find(words) != std::string::npos ? static_cast<int64_t>(text.find(words)) : 0);
        p.setInt64("length", static_cast<int64_t>(spans.empty() ? static_cast<int>(words.size()) : spans[0].second));
        if (spans.size() > 1)
            for (const auto& [s, n] : spans) {
                JsonDoc e;
                e.setString("sceneID", s);
                e.setInt64("offsetUtf8", 0);
                e.setInt64("length", n);
                p.appendToArray("scenes", std::move(e));
            }
        JsonDoc t;
        t.setString("kind", "passage");
        t.setString("text", words);
        t.setSubDoc("provenance", std::move(p));
        return add(std::move(t));
    }
    void connect(const std::string& a, const std::string& b) const {
        JsonDoc op;
        op.setString("op", "link");
        op.setString("from", a);
        op.setString("to", b);
        (void)apply(std::move(op));
    }
    void order(const std::vector<std::string>& ids) const {
        JsonDoc op;
        op.setString("op", "order");
        for (const auto& i : ids) op.appendStringToArray("ids", i);
        (void)apply(std::move(op));
    }
    void annotate(const std::string& id, const std::string& lists) const {
        (void)apply(std::move(parseJson(R"({"op":"annotate","id":")" + id + "\"," + lists + "}").value()));
    }
    std::string at(const std::string& name) const { return (base / name).string(); }
    JsonDoc options(const std::string& name, const std::string& form = "") const {
        JsonDoc np;
        np.setString("projectRootPath", at(name));
        np.setString("title", "New Cats");
        np.setString("identityID", "identity-001");
        np.setString("personaID", "persona-001");
        np.setString("displayName", "A Writer");
        if (!form.empty()) np.setString("form", form);
        JsonDoc src;
        src.setString(projectID, source);
        for (const auto& [id, path] : works) src.setString(id, path);
        JsonDoc o;
        o.setSubDoc("newProject", std::move(np));
        o.setSubDoc("sources", std::move(src));
        return o;
    }
    JsonDoc begin(const std::string& name) const { return ok(scrivi_mosaic_begin(support.c_str(), mosaic.c_str(), options(name).dump().c_str())); }
    JsonDoc preview() const { return ok(scrivi_mosaic_begin(support.c_str(), mosaic.c_str(), R"({"preview":true})")); }
    JsonDoc previewWith() const {   // as the apps ask: with the works
        auto o = options("Preview.inkwyn");
        o.setBool("preview", true);
        return ok(scrivi_mosaic_begin(support.c_str(), mosaic.c_str(), o.dump().c_str()));
    }

    struct Scene { std::string id, chapter, chapterTitle, text; JsonDoc notes; };
    std::vector<Scene> read(const std::string& name) const {
        std::vector<Scene> out;
        const auto root = at(name);
        const auto o = ok(scrivi_open_project(root.c_str(), support.c_str(), "identity-001"));
        for (std::size_t i = 0; i < o.arraySize("scenes"); ++i) {
            const auto s = o.arrayItem("scenes", i);
            Scene r;
            r.id = s.getString("sceneID");
            r.chapter = s.getString("chapterID");
            r.chapterTitle = s.getString("chapterTitle");
            std::ifstream in(fs::path(root) / s.getString("contentPath"), std::ios::binary);
            std::ostringstream text;
            text << in.rdbuf();
            r.text = text.str();
            r.notes = ok(scrivi_get_scene_notes(root.c_str(), r.id.c_str()));
            out.push_back(std::move(r));
        }
        return out;
    }
};

}  // namespace

TEST_CASE("Begin a Story: the order becomes a work's scenes; the Mosaic and the source are untouched; it can be done again (SP-302 AC1, AC2, AC4, AC9)",
          "[trunk][mosaic][capi][SP-302]") {
    Place p;
    const auto cat = p.passage("The cat sat by the café door."), night = p.passage("Night fell."), again = p.passage("Night fell.");
    const auto loose = p.passage("Night");
    const auto low = p.note("Then the street.", 0, 90), high = p.note("Who owns it?", 50, 10), plan = p.note("They meet at dawn."), idle = p.note("Idle.");
    p.connect(high, cat);
    p.connect(cat, low);
    p.connect(idle, loose);
    p.annotate(cat, R"("tags":["cat","door","cat",""],"todo":[{"text":"Name it","done":false},{"text":"Colour","done":true},{"text":""}])");
    p.annotate(high, R"("tags":["owner"],"todo":[{"text":"Ask Ann"}])");
    p.annotate(plan, R"("tags":["dawn"])");
    p.order({cat, plan, night, again});

    const auto preview = p.preview();
    CHECK(preview.getInt64("sceneCount") == 4);
    CHECK(preview.getInt64("chapterCount") == 1);
    CHECK(preview.getInt64("planned") == 1);
    CHECK(preview.getInt64("words") == 11);
    CHECK(preview.getSubDoc("leftOut").getInt64("notes") == 1);
    CHECK_FALSE(preview.contains("projectRoot"));

    const auto mosaicBefore = ok(scrivi_mosaic_get(p.support.c_str(), p.mosaic.c_str())).dump();
    const auto sourceBefore = files(p.source);
    const auto r = p.begin("One.inkwyn");
    CHECK_FALSE(r.contains("skipped"));
    CHECK(ok(scrivi_mosaic_get(p.support.c_str(), p.mosaic.c_str())).dump() == mosaicBefore);
    CHECK(files(p.source) == sourceBefore);

    const auto scenes = p.read("One.inkwyn");
    REQUIRE(scenes.size() == 4);
    CHECK(scenes[0].text == "The cat sat by the café door.");
    CHECK(scenes[1].text.empty());
    CHECK(scenes[2].text == "Night fell.");
    CHECK(scenes[3].text == "Night fell.");
    CHECK(scenes[0].notes.getString("outline") == "Who owns it?\n\nThen the street.");
    CHECK(scenes[1].notes.getString("outline") == "They meet at dawn.");
    CHECK(scenes[2].notes.getString("outline").empty());
    CHECK(scenes[0].notes.getStringArray("tags") == std::vector<std::string>{"cat", "door", "owner"});
    CHECK(scenes[1].notes.getStringArray("tags") == std::vector<std::string>{"dawn"});
    REQUIRE(scenes[0].notes.arraySize("todo") == 3);
    CHECK_FALSE(scenes[0].notes.arrayItem("todo", 0).getBool("done"));
    CHECK(scenes[0].notes.arrayItem("todo", 1).getBool("done"));
    CHECK(scenes[0].notes.arrayItem("todo", 2).getString("text") == "Ask Ann");

    const auto origin = scenes[0].notes.getSubDoc("origin");
    CHECK(origin.getString("workTitle") == "The Road");
    CHECK(origin.getString("eventID") == p.event);
    CHECK(origin.getInt64("offsetUtf8") == 12);
    CHECK(origin.getString("mosaicID") == p.mosaic);
    CHECK_FALSE(origin.getString("takenAt").empty());
    CHECK_FALSE(scenes[1].notes.contains("origin"));

    // Its History begins with the act, holding every scene's words; the origin outlives an edit.
    const auto root = p.at("One.inkwyn");
    CHECK(ok(scrivi_open_project(root.c_str(), p.support.c_str(), "identity-001")).getSubDoc("activeScene").getString("sceneID") == scenes[0].id);
    (void)ok(scrivi_history_open(root.c_str()));
    const auto tree = ok(scrivi_trunk_work_at(root.c_str(), ok(scrivi_trunk_revisions(root.c_str(), "{}")).getString("current").c_str()));
    CHECK(tree.getString("text").find("The cat sat by the café door.") != std::string::npos);
    scrivi_free(scrivi_history_close(root.c_str()));
    (void)ok(scrivi_set_scene_outline(root.c_str(), scenes[0].id.c_str(), "Changed"));
    CHECK(ok(scrivi_get_scene_notes(root.c_str(), scenes[0].id.c_str())).getSubDoc("origin").dump() == origin.dump());

    CHECK(p.begin("Two.inkwyn").getString("projectID") != r.getString("projectID"));
    CHECK(p.read("Two.inkwyn").size() == 4);
}

TEST_CASE("Begin a Story: a passage of several scenes keeps its scenes and chapters, when it divides exactly (SP-302 Q3)", "[trunk][mosaic][capi][SP-302]") {
    Place p;
    const std::string a = "One.\n\nStill one.", b = "Two *lean", c = "Three.";
    const int n = static_cast<int>(a.size());
    const auto whole = p.passage("# Dawn\n\n" + a + "\n\n" + b + "*\n\n# Dusk\n\n" + c, {{"s1", n}, {"brk", 0}, {"s2", static_cast<int>(b.size())}, {"s3", static_cast<int>(c.size())}});
    const auto odd = p.passage("Nothing here fits.", {{"s1", 90}, {"s2", 4}});
    const auto one = p.passage("# Noon\n\nFour.", {{"s4", 5}});
    p.annotate(whole, R"("tags":["t"],"todo":[{"text":"x"}])");
    p.order({whole, odd, one});
    CHECK(p.preview().getInt64("chapterCount") == 3);
    (void)p.begin("Long.inkwyn");
    const auto s = p.read("Long.inkwyn");
    REQUIRE(s.size() == 5);
    CHECK(s[0].text == a);
    CHECK(s[1].text == b + "*");
    CHECK(s[2].text == c);
    CHECK(s[3].text == "Nothing here fits.");
    CHECK(s[4].text == "Four.");
    CHECK(s[0].chapterTitle == "Dawn");
    CHECK(s[1].chapter == s[0].chapter);
    CHECK(s[2].chapterTitle == "Dusk");
    CHECK(s[3].chapter == s[2].chapter);
    CHECK(s[4].chapterTitle == "Noon");
    CHECK(s[1].notes.getSubDoc("origin").getString("sceneID") == "s2");
    CHECK(s[2].notes.getStringArray("tags") == std::vector<std::string>{"t"});
    CHECK(s[0].notes.arraySize("todo") == 1);
    CHECK(s[1].notes.arraySize("todo") == 0);
}

TEST_CASE("Begin a Story: a passage from the Spyglass keeps its scenes; the written break is not prose (SP-302 Q3)", "[trunk][mosaic][capi][SP-302]") {
    Place p;
    const std::string mine = "* * *\n\nTwo.";   // the writer's own, at a scene's beginning
    p.order({p.passage("One.\n\n* * *\n\n" + mine + "\n\n# Dusk\n\nThree.\n\n* * *\n\nFour.",
                       {{"s1", 4}, {"s2", static_cast<int>(mine.size())}, {"s3", 6}, {"s4", 5}}),
             p.passage("One.\n\n" + mine, {{"s1", 4}, {"s2", static_cast<int>(mine.size())}})});
    (void)p.begin("Read.inkwyn");
    const auto s = p.read("Read.inkwyn");
    std::vector<std::string> texts;
    for (const auto& x : s) texts.push_back(x.text);
    CHECK(texts == std::vector<std::string>{"One.", mine, "Three.", "Four.", "One.", mine});
    CHECK(s.at(2).chapterTitle == "Dusk");
}

TEST_CASE("Begin a Story: World links are carried by reference; what cannot be reached is said (SP-302 AC3)", "[trunk][mosaic][capi][SP-302]") {
    Place p;
    const auto near = p.at("Near.inkwynworld"), far = p.at("Far.inkwynworld");
    const auto world = [&](const std::string& path, const char* name) {
        return ok(scrivi_create_world(p.source.c_str(), path.c_str(), name, "")).getString("worldID");
    };
    const auto nearID = world(near, "Near"), farID = world(far, "Far");
    const auto person = [&](const char* name, const std::string& w) {
        return ok(scrivi_create_object(p.source.c_str(), "character", name, name, "identity-001", "persona-001", "A", w.c_str())).getString("objectID");
    };
    const auto athos = person("Athos", nearID), milady = person("Milady", farID);
    (void)ok(scrivi_create_edge(p.source.c_str(), athos.c_str(), p.scene.c_str(), "appears-in", "at the door"));
    (void)ok(scrivi_create_edge(p.source.c_str(), milady.c_str(), p.scene.c_str(), "appears-in", ""));
    const auto cat = p.passage("The cat sat by the café door."), night = p.passage("Night fell."), gone = p.passage("Lost.", {}, "elsewhere");
    p.order({cat, night, gone});
    fs::rename(far, p.at("Moved.away"));
    const auto worldBefore = files(near);

    const auto r = p.begin("Tied.inkwyn");
    CHECK(r.getStringArray("linkedKinds") == std::vector<std::string>{"character"});
    CHECK(r.getInt64("links") == 2);
    std::map<std::string, std::string> why;
    for (std::size_t i = 0; i < r.arraySize("skipped"); ++i) why[r.arrayItem("skipped", i).getString("name")] = r.arrayItem("skipped", i).getString("why");
    CHECK(why == std::map<std::string, std::string>{{"Milady", "world"}, {"Gone", "work"}});
    CHECK(files(near) == worldBefore);
    const auto root = p.at("Tied.inkwyn");
    // SP-311 Q5: made elsewhere and copied, it says nothing of where it was made, and finds its World when both are moved together.
    for (const auto& [name, text] : files(root)) { INFO(name); CHECK(text.find("inkwyn-scratch") == std::string::npos); }
    const auto bound = files(root).at("worlds/" + nearID + "/binding.json");
    CHECK(parseJson(bound).value().getSubDoc("reference").getString("lastKnownPath") == "../Near.inkwynworld");
    const auto s = p.read("Tied.inkwyn");
    REQUIRE(s.size() == 3);
    CHECK(s[2].text == "Lost.");
    for (int i = 0; i < 2; ++i) {
        const auto edges = ok(scrivi_list_edges_for(root.c_str(), s[i].id.c_str()));
        REQUIRE(edges.arraySize("edges") == 1);
        CHECK(edges.arrayItem("edges", 0).dump().find(athos) != std::string::npos);
        CHECK(edges.arrayItem("edges", 0).getString("note") == "at the door");
    }
}

TEST_CASE("Begin a Story: refused or failed, it leaves nothing and touches nothing already there (SP-302 AC5)", "[trunk][mosaic][capi][SP-302]") {
    Place p;
    const auto temp = p.at("temp");   // this test's own, so that what is left in it can be told
    fs::create_directories(temp);
    const char* had = std::getenv("TMPDIR");
    const std::string before = had != nullptr ? had : "";
    setenv("TMPDIR", temp.c_str(), 1);
    struct Back { const std::string& to; ~Back() { if (to.empty()) unsetenv("TMPDIR"); else setenv("TMPDIR", to.c_str(), 1); } } back{before};
    const auto fail = [&](const JsonDoc& options) {
        const auto e = envelope(scrivi_mosaic_begin(p.support.c_str(), p.mosaic.c_str(), options.dump().c_str()));
        CHECK_FALSE(e.getBool("ok"));
        return e.getSubDoc("error").getString("detail");
    };
    CHECK(fail(p.options("None.inkwyn")) == "nothingOrdered");
    p.order({p.passage("Night fell.")});
    fs::create_directories(p.at("There.inkwyn"));
    std::ofstream(fs::path(p.at("There.inkwyn")) / "mine.txt") << "mine";
    CHECK(fail(p.options("There.inkwyn")) == "exists");
    CHECK(files(p.at("There.inkwyn")).size() == 1);
    (void)fail(p.options("Bad.inkwyn", "epic"));   // the form is refused after the project was made
    CHECK_FALSE(fs::exists(p.at("Bad.inkwyn")));
    CHECK_FALSE(fs::exists(p.at("None.inkwyn")));
    std::ofstream(p.at("file")) << "x";
    (void)fail(p.options("file/Under.inkwyn"));   // SP-311: a place that cannot be written
    CHECK(files(p.base).at("file") == "x");
    (void)p.begin("Good.inkwyn");
    CHECK(fs::is_empty(temp));
    const auto mosaicBefore = ok(scrivi_mosaic_get(p.support.c_str(), p.mosaic.c_str())).dump();
    (void)p.preview();
    CHECK(ok(scrivi_mosaic_get(p.support.c_str(), p.mosaic.c_str())).dump() == mosaicBefore);
}

TEST_CASE("Mosaic: tags and To Dos are one act each, undone, and only a passage's or a note's (SP-302 Q14, Q15)", "[trunk][mosaic][capi][SP-302]") {
    Place p;
    const auto n = p.note("x");
    p.annotate(n, R"("tags":["a"],"todo":[{"text":"b","done":true}])");
    p.annotate(n, R"("tags":[])");
    const auto tile = [&] { return ok(scrivi_mosaic_get(p.support.c_str(), p.mosaic.c_str())).getSubDoc("mosaic").arrayItem("tiles", 0); };
    CHECK_FALSE(tile().contains("tags"));
    CHECK(tile().arraySize("todo") == 1);
    (void)ok(scrivi_mosaic_undo(p.support.c_str(), p.mosaic.c_str()));
    CHECK(tile().getStringArray("tags") == std::vector<std::string>{"a"});
    JsonDoc work;
    work.setString("kind", "work");
    work.setString("projectID", "w");
    const auto w = p.add(std::move(work));
    CHECK_FALSE(envelope(scrivi_mosaic_apply(p.support.c_str(), p.mosaic.c_str(), (R"({"ops":[{"op":"annotate","id":")" + w + R"(","tags":["a"]}]})").c_str())).getBool("ok"));
}

TEST_CASE("Begin a Story: 100 passages (SP-302 Q12)", "[trunk][mosaic][capi][SP-302]") {
    Place p;
    std::vector<std::string> ids;
    for (int i = 0; i < 100; ++i) ids.push_back(p.passage("Night fell."));
    p.order(ids);
    const auto t = std::chrono::steady_clock::now();
    (void)p.begin("Hundred.inkwyn");
    const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - t).count();
    WARN("SP-302 100 passages: " << ms << " ms");
    CHECK(p.read("Hundred.inkwyn").size() == 100);
}

TEST_CASE("Begin a Story: a Folio in the order becomes its scenes there, with all that goes with them (SP-312 AC1, AC2, AC6)", "[trunk][mosaic][capi][SP-312]") {
    Place p;
    const auto folio = p.folio(), root = p.at("Folio.inkwyn");
    const auto near = p.at("Near.inkwynworld");
    const auto world = ok(scrivi_create_world(root.c_str(), near.c_str(), "Near", "")).getString("worldID");
    const auto athos = ok(scrivi_create_object(root.c_str(), "character", "Athos", "athos", "identity-001", "persona-001", "A", world.c_str())).getString("objectID");
    const auto was = p.read("Folio.inkwyn");
    REQUIRE(was.size() == 3);
    (void)ok(scrivi_create_edge(root.c_str(), athos.c_str(), was[2].id.c_str(), "appears-in", "asleep"));

    const auto before = p.passage("Night fell."), whole = p.work(folio), after = p.passage("The cat sat by the café door."), again = p.work(folio);
    const auto high = p.note("Who lit it?", 0, 5);
    p.connect(high, whole);
    p.annotate(high, R"("tags":["ask"],"todo":[{"text":"Ask Ann"}])");
    p.order({before, whole, after, again});
    const auto sourceBefore = files(root), worldBefore = files(near);
    const auto mosaicBefore = ok(scrivi_mosaic_get(p.support.c_str(), p.mosaic.c_str())).dump();

    const auto seen = p.previewWith();
    CHECK(seen.getInt64("sceneCount") == 8);
    CHECK(seen.getInt64("chapterCount") == 6);   // before · Dawn · Dusk · after · Dawn · Dusk
    CHECK(seen.getInt64("words") == 2 + 5 + 7 + 5);
    CHECK(seen.getInt64("works") == 2);
    CHECK_FALSE(seen.contains("unread"));
    CHECK(seen.getSubDoc("leftOut").getInt64("notes") == 0);
    CHECK_FALSE(fs::exists(p.at("Preview.inkwyn")));

    const auto r = p.begin("Both.inkwyn");
    CHECK_FALSE(r.contains("skipped"));
    CHECK(r.getInt64("links") == 2);
    CHECK(files(root) == sourceBefore);
    CHECK(files(near) == worldBefore);
    CHECK(ok(scrivi_mosaic_get(p.support.c_str(), p.mosaic.c_str())).dump() == mosaicBefore);

    const auto s = p.read("Both.inkwyn");
    std::vector<std::string> texts, chapters;
    for (const auto& x : s) { texts.push_back(x.text); if (chapters.empty() || x.chapter != chapters.back()) chapters.push_back(x.chapter); }
    REQUIRE(texts == std::vector<std::string>{"Night fell.", "One lamp.", "Two.", "Three cats.", "The cat sat by the café door.", "One lamp.", "Two.", "Three cats."});
    CHECK(chapters.size() == 6);
    CHECK(s[0].chapterTitle != "Dawn");
    CHECK(s[1].chapterTitle == "Dawn");
    CHECK(s[2].chapter == s[1].chapter);
    CHECK(s[3].chapterTitle == "Dusk");
    CHECK(s[4].chapterTitle != "Dusk");
    CHECK(s[7].chapterTitle == "Dusk");
    CHECK(s[1].notes.getString("outline") == "Lit.\n\nWho lit it?");
    CHECK(s[1].notes.getStringArray("tags") == std::vector<std::string>{"light", "ask"});
    REQUIRE(s[1].notes.arraySize("todo") == 2);
    CHECK(s[1].notes.arrayItem("todo", 0).getBool("done"));
    CHECK(s[2].notes.getString("outline").empty());
    CHECK(s[5].notes.getString("outline") == "Lit.");   // the note is connected to the other tile
    CHECK(ok(scrivi_list_edges_for(p.at("Both.inkwyn").c_str(), s[3].id.c_str())).arraySize("edges") == 1);

    // Its title goes with it, its story time stays behind; each scene says where it came from, at the revision the Folio was at.
    const auto opened = ok(scrivi_open_project(p.at("Both.inkwyn").c_str(), p.support.c_str(), "identity-001"));
    CHECK(opened.arrayItem("scenes", 1).getString("title") == "The Lamp");
    CHECK(files(p.at("Both.inkwyn")).at(opened.arrayItem("scenes", 1).getString("metadataPath")).find("5000") == std::string::npos);
    const auto origin = s[1].notes.getSubDoc("origin");
    CHECK(origin.getString("projectID") == folio);
    CHECK(origin.getString("workTitle") == "Folio");
    CHECK(origin.getString("sceneID") == was[0].id);
    CHECK(origin.getString("sceneTitle") == "The Lamp");
    CHECK(origin.getString("chapterTitle") == "Dawn");
    CHECK(origin.getInt64("length") == 9);
    CHECK_FALSE(origin.getString("takenAt").empty());
    CHECK(ok(scrivi_trunk_work_at(root.c_str(), origin.getString("eventID").c_str())).getString("text").find("One lamp.") != std::string::npos);
}

TEST_CASE("Begin a Story: a Folio alone is enough; its words are those it has now (SP-312 AC1)", "[trunk][mosaic][capi][SP-312]") {
    Place p;
    const auto folio = p.folio(), root = p.at("Folio.inkwyn");
    p.order({p.work(folio)});
    CHECK(p.previewWith().getInt64("words") == 5);
    const auto s0 = ok(scrivi_open_project(root.c_str(), p.support.c_str(), "identity-001")).arrayItem("scenes", 1);
    (void)ok(scrivi_save_scene(folio.c_str(), root.c_str(), p.support.c_str(), s0.getString("sceneID").c_str(), s0.getString("metadataPath").c_str(),
                               s0.getString("contentPath").c_str(), "Two more words.", 0, 0, 0, "identity-001", "persona-001", "A"));
    CHECK(p.previewWith().getInt64("words") == 7);
    (void)p.begin("Alone.inkwyn");
    const auto s = p.read("Alone.inkwyn");
    REQUIRE(s.size() == 3);
    CHECK(s[0].chapterTitle == "Dawn");
    CHECK(s[1].text == "Two more words.");
}

TEST_CASE("Begin a Story: each version of a work is its own Folio; a passage's source is the version that holds it (SP-314 AC1, Q12)", "[trunk][mosaic][capi][SP-314]") {
    Place p;
    const auto folio = p.folio(), root = p.at("Folio.inkwyn"), other = p.at("Folio copy.inkwyn");
    fs::copy(root, other, fs::copy_options::recursive);
    const auto s0 = ok(scrivi_open_project(other.c_str(), p.support.c_str(), "identity-001")).arrayItem("scenes", 1);
    (void)ok(scrivi_save_scene(folio.c_str(), other.c_str(), p.support.c_str(), s0.getString("sceneID").c_str(), s0.getString("metadataPath").c_str(),
                               s0.getString("contentPath").c_str(), "Changed.", 0, 0, 0, "identity-001", "persona-001", "A"));
    const auto placed = [&](const std::string& version) {
        JsonDoc t;
        t.setString("kind", "work");
        t.setString("projectID", folio);
        t.setString("version", version);
        t.setString("title", "Folio");
        return p.add(std::move(t));
    };
    const auto a = placed("one"), b = placed("two");

    // The road's copy goes on by itself: the passage is in its History alone.
    const auto road = p.at("Source copy.inkwyn");
    fs::copy(p.source, road, fs::copy_options::recursive);
    scrivi_free(scrivi_history_open(road.c_str()));
    p.text += " Then dawn.";
    scrivi_free(scrivi_history_record_event(road.c_str(), p.scene.c_str(), p.text.c_str(), R"({"kind":"typing","cursorBefore":0,"cursorAfter":0})"));
    p.event = ok(scrivi_trunk_revisions(road.c_str(), "{}")).getString("current");
    scrivi_free(scrivi_history_close(road.c_str()));
    const auto words = p.passage("Then dawn.");
    p.order({a, b, words});

    p.works["one"] = root;
    p.works["two"] = other;
    auto o = p.options("Both.inkwyn");
    JsonDoc versions;
    JsonDoc list;
    list.appendStringToArray("a", p.source);
    list.appendStringToArray("a", road);
    versions.copyMember(p.projectID, list, "a");
    o.setSubDoc("versions", std::move(versions));
    (void)ok(scrivi_mosaic_begin(p.support.c_str(), p.mosaic.c_str(), o.dump().c_str()));
    const auto s = p.read("Both.inkwyn");
    REQUIRE(s.size() == 7);
    CHECK(s[1].text == "Two.");
    CHECK(s[4].text == "Changed.");
    CHECK_FALSE(s[6].notes.getSubDoc("origin").getString("takenAt").empty());

    p.works.erase("two");   // the version placed is not held: never another in its stead
    auto without = p.options("Neither.inkwyn");
    CHECK(envelope(scrivi_mosaic_begin(p.support.c_str(), p.mosaic.c_str(), without.dump().c_str())).getSubDoc("error").getString("detail") == "workUnread");
}

TEST_CASE("Begin a Story: a Folio that cannot be read is named, and nothing is made without it (SP-312 AC2)", "[trunk][mosaic][capi][SP-312]") {
    Place p;
    const auto folio = p.folio(), root = p.at("Folio.inkwyn");
    p.order({p.passage("Night fell."), p.work(folio)});
    const auto refused = [&] {
        const auto seen = p.previewWith();
        CHECK(seen.getStringArray("unread") == std::vector<std::string>{"Folio"});
        CHECK(seen.getInt64("works") == 0);
        CHECK(seen.getInt64("sceneCount") == 1);
        const auto e = envelope(scrivi_mosaic_begin(p.support.c_str(), p.mosaic.c_str(), p.options("No.inkwyn").dump().c_str()));
        CHECK(e.getSubDoc("error").getString("detail") == "workUnread");
        CHECK(e.getSubDoc("error").getString("message").find("Folio") != std::string::npos);
        CHECK_FALSE(fs::exists(p.at("No.inkwyn")));
    };
    fs::rename(root, p.at("Away.inkwyn"));
    refused();
    fs::rename(p.at("Away.inkwyn"), root);
    (void)p.previewWith();   // its order is kept now: a scene's words gone since are still missed
    const auto words = fs::path(root) / ok(scrivi_open_project(root.c_str(), p.support.c_str(), "identity-001")).arrayItem("scenes", 2).getString("contentPath");
    fs::rename(words, p.at("words.md"));
    refused();
    fs::rename(p.at("words.md"), words);
    CHECK(p.begin("Yes.inkwyn").getInt64("sceneCount") == 4);
}

TEST_CASE("Begin a Story: how far it has come can be asked from another thread, and nothing else waits for it (I-0450)", "[trunk][mosaic][capi][SP-312]") {
    Place p;
    std::string many;   // 200 scenes, so that it can be seen on its way
    std::vector<std::pair<std::string, int>> spans;
    for (int i = 0; i < 200; ++i) { many += many.empty() ? "One." : "\n\nOne."; spans.emplace_back("s" + std::to_string(i), 4); }
    p.order({p.passage(many, spans)});
    const auto to = p.at("Slow.inkwyn");
    const auto progress = [&] { return ok(scrivi_mosaic_begin_progress(to.c_str())); };
    CHECK_FALSE(progress().contains("fraction"));
    std::atomic<bool> over{false};
    std::vector<double> seen;
    bool renamed = false;
    std::thread asking([&] {
        while (!over) {
            const auto now = parseJson([&] { const char* raw = scrivi_mosaic_begin_progress(to.c_str()); std::string t = raw; scrivi_free(raw); return t; }());
            const auto r = now.value().getSubDoc("result");
            if (r.contains("fraction")) {
                seen.push_back(r.getDouble("fraction"));
                if (!renamed && seen.back() > 0) {   // the writer goes on with the Mosaic
                    scrivi_free(scrivi_mosaic_apply(p.support.c_str(), p.mosaic.c_str(), R"({"ops":[{"op":"rename","name":"Meanwhile"}]})"));
                    renamed = true;
                }
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
    });
    const auto r = p.begin("Slow.inkwyn");
    over = true;
    asking.join();
    CHECK(r.getInt64("sceneCount") == 200);
    REQUIRE(seen.size() > 3);
    CHECK(std::ranges::is_sorted(seen));
    CHECK(seen.front() >= 0);
    CHECK(seen.back() <= 1);
    CHECK(seen.back() > seen.front());
    CHECK(renamed);
    CHECK_FALSE(progress().contains("fraction"));   // nothing is left behind, however it ends
    CHECK_FALSE(envelope(scrivi_mosaic_begin(p.support.c_str(), p.mosaic.c_str(), ("{\"newProject\":{\"projectRootPath\":\"" + to + "\",\"title\":\"T\"}}").c_str())).getBool("ok"));
    CHECK_FALSE(progress().contains("fraction"));
}

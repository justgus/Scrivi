// [SP-295] (EP-065 S2): the word index follows the whole history exactly, catches up to equal a rebuild, survives a torn
// file, and the search answers in passages.
#include <catch2/catch_test_macros.hpp>

#include "history/HistoryStore.hpp"
#include "platform/LocalFileSystem.hpp"
#include "scrivi/scrivi.h"
#include "trunk/Search.hpp"
#include "trunk/Unicode.hpp"
#include "util/Json.hpp"

#include <algorithm>
#include <atomic>
#include <filesystem>
#include <fstream>
#include <map>
#include <iterator>
#include <random>
#include <string>
#include <unistd.h>
#include <cmath>

using scrivi::util::JsonDoc;
using scrivi::util::parseJson;

namespace {

JsonDoc okResult(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    JsonDoc env = std::move(parsed.value());
    INFO("envelope: " << env.dump());
    REQUIRE(env.getBool("ok"));
    return env.getSubDoc("result");
}

struct Root {
    std::string path;
    Root() {
        static std::atomic<int> n{0};
        path = (std::filesystem::temp_directory_path() /
                ("scrivi-trunk-search-" + std::to_string(::getpid()) + "-" + std::to_string(n++) + ".inkwyn")).string();
    }
    ~Root() { std::error_code ec; std::filesystem::remove_all(path, ec); }
    const char* c() const { return path.c_str(); }
};

void record(const char* root, const char* scene, const std::string& text) {
    JsonDoc p;
    p.setString("kind", "typing");
    p.setInt64("cursorBefore", 0);
    p.setInt64("cursorAfter", 0);
    scrivi_free(scrivi_history_record_event(root, scene, text.c_str(), p.dump().c_str()));
}

JsonDoc search(const char* root, const std::string& query, bool matchCase = false) {
    JsonDoc q;
    q.setString("query", query);
    q.setBool("matchCase", matchCase);
    q.setInt64("limit", 500);
    return okResult(scrivi_trunk_search_work(root, q.dump().c_str()));
}

}  // namespace

TEST_CASE("[SP-295] the index holds exactly the words of the text at every event", "[trunk][SP-295]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    std::mt19937 rng(7);
    const char* pieces[] = {"garden", " ", "the ", "Garden", "-", "'s", "quiet", ". ", "café", "o", "gar", "den"};
    std::string a = "The garden was quiet.", b = "Night fell.";
    for (int i = 0; i < 400; ++i) {
        std::string& t = rng() % 3 ? a : b;
        const char* scene = &t == &a ? "scene_a" : "scene_b";
        if (rng() % 9 == 0) {   // undo, then the next record forks a branch: take the core's text back
            auto r = okResult(scrivi_history_undo(root.c()));
            for (std::size_t k = 0; k < r.arraySize("changes"); ++k) {
                auto c = r.arrayItem("changes", k);
                (c.getString("sceneID") == "scene_a" ? a : b) = c.getString("newText");
            }
            continue;
        }
        std::size_t pos = t.empty() ? 0 : rng() % (t.size() + 1);
        while (pos < t.size() && (static_cast<unsigned char>(t[pos]) & 0xC0) == 0x80) ++pos;
        if (rng() % 3 == 0 && !t.empty()) {
            std::size_t end = std::min(t.size(), pos + 1 + rng() % 6);
            while (end < t.size() && (static_cast<unsigned char>(t[end]) & 0xC0) == 0x80) ++end;
            const std::string was = t.substr(pos, end - pos);
            t.erase(pos, end - pos);
            if (rng() % 3 == 0) {   // [SP-308] made italic or bold, or plain, with or without a word beside it
                std::string now;
                if (was.find('*') == std::string::npos) now = rng() % 2 ? "*" + was + "*" : "**" + was + "**";
                else for (const char c : was) if (c != '*') now += c;
                t.insert(pos, rng() % 2 ? now : now + pieces[rng() % std::size(pieces)]);
            }
        } else {
            t.insert(pos, pieces[rng() % std::size(pieces)]);
        }
        record(root.c(), scene, t);
    }
    scrivi_free(scrivi_history_close(root.c()));

    scrivi::platform::LocalFileSystem fs;
    auto whole = scrivi::history::HistoryStore::loadWhole(root.path + "/history", &fs);
    REQUIRE(whole.service);
    const auto& h = *whole.service;
    scrivi::trunk::TreeView tree(h);
    REQUIRE(tree.children[tree.root].size() >= 1);
    std::size_t forks = 0;
    for (const auto& k : tree.children) forks += k.size() > 1;
    REQUIRE(forks > 3);   // branches were made

    auto index = scrivi::trunk::WordIndex::build(tree);
    index.prepare();
    REQUIRE(index.badDiffs == 0);
    for (std::uint32_t e = 0; e < tree.ids.size(); ++e) {
        std::map<std::pair<std::string, std::string>, int> want, have;
        for (const auto& [scene, text] : h.textsAt(tree.ids[e])) {
            for (const auto& w : scrivi::trunk::words(text)) {
                ++want[{scene, scrivi::trunk::wordKey(std::string_view(text).substr(w.begin, w.end - w.begin), true)}];
            }
        }
        for (std::uint32_t i = 0; i < index.hits.size(); ++i) {
            const auto& hit = index.hits[i];
            if (tree.tin[e] < tree.tin[hit.birth] || tree.tin[e] >= tree.tout[hit.birth]) continue;
            bool dead = false;
            for (auto d : index.deathsOf(i)) dead |= tree.tin[e] >= tree.tin[d] && tree.tin[e] < tree.tout[d];
            if (!dead) ++have[{index.scenes[hit.scene], index.exacts[hit.exact]}];
        }
        INFO("event " << tree.ids[e]);
        REQUIRE(have == want);
    }
}

TEST_CASE("[SP-295] a caught-up index equals a rebuild; a torn one is rebuilt", "[trunk][SP-295]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), "scene_a", "The garden was quiet.");
    record(root.c(), "scene_a", "The garden was quiet at night.");
    scrivi_free(scrivi_history_undo(root.c()));   // the head now has an undone step below it
    {
        auto r = search(root.c(), "garden");
        REQUIRE(r.getSubDoc("index").getBool("rebuilt"));
    }
    record(root.c(), "scene_a", "The old garden was quiet.");   // a fork beside the undone step
    record(root.c(), "scene_b", "A gardener came.");
    {
        auto r = search(root.c(), "garden*");
        REQUIRE(r.getSubDoc("index").getBool("caughtUp"));
        REQUIRE_FALSE(r.getSubDoc("index").getBool("rebuilt"));
        REQUIRE(r.getInt64("total") == 2);
    }
    {
        auto r = search(root.c(), "garden*");   // nothing new
        REQUIRE_FALSE(r.getSubDoc("index").getBool("caughtUp"));
        REQUIRE_FALSE(r.getSubDoc("index").getBool("rebuilt"));
    }
    scrivi_free(scrivi_history_close(root.c()));

    const std::string file = root.path + "/.scrivi-cache/trunk-index.bin";
    std::string bytes;
    { std::ifstream in(file, std::ios::binary); bytes.assign(std::istreambuf_iterator<char>(in), {}); }
    std::vector<std::string> events;
    auto loaded = scrivi::trunk::WordIndex::deserialize(bytes, events);
    REQUIRE(loaded);
    scrivi::platform::LocalFileSystem fs;
    auto whole = scrivi::history::HistoryStore::loadWhole(root.path + "/history", &fs);
    scrivi::trunk::TreeView tree(*whole.service);
    bool rebuilt = false, changed = false;
    auto caught = scrivi::trunk::WordIndex::catchUp(std::move(loaded), events, tree, rebuilt, changed);
    REQUIRE_FALSE(changed);
    REQUIRE(caught.canonical(tree) == scrivi::trunk::WordIndex::build(tree).canonical(tree));

    // Torn: the trailer is gone.
    { std::ofstream out(file, std::ios::binary | std::ios::trunc); out << bytes.substr(0, bytes.size() / 2); }
    REQUIRE(okResult(scrivi_trunk_index_status(root.c())).getString("state") == "missing");
    scrivi_free(scrivi_history_open(root.c()));
    REQUIRE(search(root.c(), "garden").getSubDoc("index").getBool("rebuilt"));
    REQUIRE(okResult(scrivi_trunk_index_status(root.c())).getString("state") == "built");
    scrivi_free(scrivi_history_close(root.c()));
}

TEST_CASE("[SP-308] words made italic or bold, or plain again, stay one passage", "[trunk][SP-308]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    for (const char* t : {"The saffron lantern went out.", "The *saffron* lantern went out.", "The **saffron** lantern went out.",
                          "The **saffron lantern** went out.", "The saffron lantern went out.", "Gone."}) record(root.c(), "scene_a", t);
    const auto r = search(root.c(), "saffron");
    REQUIRE(r.getInt64("total") == 1);
    const auto one = r.arrayItem("results", 0);
    CHECK(one.getSubDoc("occurrences").getInt64("events") == 5);
    CHECK(one.getSubDoc("passage").getInt64("offsetUtf8") == 4);   // where it was first written
    CHECK(search(root.c(), "\"saffron lantern\"").getInt64("total") == 1);
    // As it was found: made italic and a new paragraph begun, recorded as one change; accents beside it; then bold, and the paragraph typed.
    record(root.c(), "scene_b", "Élan. The juniper lantern went out\\.");
    record(root.c(), "scene_b", "Élan. The *juniper* lantern went out\\.\n\n");
    record(root.c(), "scene_b", "Élan. The **juniper** lantern went out\\.\n\nÈve.");
    CHECK(search(root.c(), "juniper").getInt64("total") == 1);
    // Other words in their place are another passage.
    record(root.c(), "scene_a", "The saffron lantern.");
    CHECK(search(root.c(), "saffron").getInt64("total") == 2);
    scrivi_free(scrivi_history_close(root.c()));
}

TEST_CASE("[SP-295] a result is a passage, with its occurrences", "[trunk][SP-295]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), "scene_a", "The garden was quiet.");              // 1
    record(root.c(), "scene_a", "The garden was quiet. Rain came.");    // 2
    record(root.c(), "scene_a", "The garden was loud. Rain came.");     // 3: "quiet" ends
    {   // one passage for "garden": written once, carried through all three
        auto r = search(root.c(), "garden");
        REQUIRE(r.getInt64("total") == 1);
        auto res = r.arrayItem("results", 0);
        REQUIRE(res.getSubDoc("occurrences").getInt64("events") == 3);
        REQUIRE(res.getSubDoc("occurrences").getBool("inCurrentText"));
        REQUIRE(res.getSubDoc("match").getString("text") == "garden");
        REQUIRE(res.getSubDoc("match").getString("before") == "The ");
        REQUIRE_FALSE(res.getBool("inManuscript"));   // no manuscript in this bare history
    }
    {   // gone from today's text, still found
        auto r = search(root.c(), "quiet");
        REQUIRE(r.getInt64("total") == 1);
        auto occ = r.arrayItem("results", 0).getSubDoc("occurrences");
        REQUIRE(occ.getInt64("events") == 2);
        REQUIRE_FALSE(occ.getBool("inCurrentText"));
    }
    // AND NOT holds within one scene at one event.
    REQUIRE(search(root.c(), "garden AND NOT loud").arrayItem("results", 0).getSubDoc("occurrences").getInt64("events") == 2);
    REQUIRE(search(root.c(), "garden NOT garden").getInt64("total") == 0);
    REQUIRE(search(root.c(), "quiet OR loud").getInt64("total") == 2);
    // Phrases: punctuation counts, white space is any run.
    REQUIRE(search(root.c(), "\"garden was\"").getInt64("total") == 1);
    REQUIRE(search(root.c(), "\"quiet. Rain\"").getInt64("total") == 1);
    REQUIRE(search(root.c(), "\"quiet Rain\"").getInt64("total") == 0);
    REQUIRE(search(root.c(), "\"arden\"").getInt64("total") == 0);   // a phrase begins at a word's edge
    // Case.
    REQUIRE(search(root.c(), "RAIN").getInt64("total") == 1);
    REQUIRE(search(root.c(), "RAIN", true).getInt64("total") == 0);
    // A malformed query is an answer with an error, not a failure.
    {
        auto r = search(root.c(), "garden AND");
        REQUIRE(r.contains("error"));
        REQUIRE_FALSE(r.contains("results"));
    }
    // A branch: undo, then write differently — "garden" now lives on two branches.
    scrivi_free(scrivi_history_undo(root.c()));
    record(root.c(), "scene_a", "The garden was still. Rain came.");
    {
        auto res = search(root.c(), "garden").arrayItem("results", 0);
        REQUIRE(res.getSubDoc("occurrences").getInt64("events") == 4);
        REQUIRE(res.getSubDoc("occurrences").arraySize("branches") == 2);
    }
    scrivi_free(scrivi_history_close(root.c()));
}

TEST_CASE("[SP-295] the parser endpoint and the Trunk World's entries", "[trunk][SP-295]") {
    auto p = okResult(scrivi_trunk_parse_query(R"j({"query":"garden AND (\"old wall\" OR ivy*)"})j"));
    REQUIRE(p.getBool("valid"));
    REQUIRE(p.getSubDoc("tree").getString("kind") == "and");
    auto bad = okResult(scrivi_trunk_parse_query(R"({"query":"(garden"})"));
    REQUIRE_FALSE(bad.getBool("valid"));
    REQUIRE(bad.getSubDoc("error").getInt64("column") >= 0);

    Root support;
    std::filesystem::create_directories(support.path);
    auto admit = [&](const char* mode, const char* text) {
        JsonDoc e;
        e.setString("mode", mode);
        e.setString("projectID", "proj_x");
        e.setString("eventID", "evt_x");
        e.setString("sceneID", "scene_a");
        e.setInt64("offsetUtf8", 0);
        e.setInt64("length", 4);
        if (text) e.setString("text", text);
        okResult(scrivi_trunk_admit(support.c(), e.dump().c_str()));
    };
    admit("setAside", "The garden wall fell.");
    admit("copy", "Ivy on the wall.");
    admit("retained", nullptr);
    auto r = okResult(scrivi_trunk_search_entries(support.c(), R"({"query":"wall NOT ivy"})"));
    REQUIRE(r.getInt64("total") == 1);
    REQUIRE(r.arrayItem("results", 0).getInt64("startUtf8") == 11);
    REQUIRE(okResult(scrivi_trunk_search_entries(support.c(), R"({"query":"wall"})")).getInt64("total") == 2);
}

TEST_CASE("[SP-295] a deleted passage on another branch is found and cited; one passage, or two", "[trunk][SP-295]") {
    namespace fs = std::filesystem;
    Root base;
    fs::create_directories(base.path + "/as");
    const std::string root = base.path + "/p.inkwyn", as = base.path + "/as";
    const auto created = okResult(scrivi_create_project(root.c_str(), as.c_str(), "Cited", "cited", "identity-001", "persona-001", "T"));
    const auto first = created.getSubDoc("firstScene");
    const std::string scene = first.getString("sceneID");
    okResult(scrivi_rename_scene(root.c_str(), first.getString("metadataPath").c_str(), "The Orchard"));
    const auto opened = okResult(scrivi_open_project(root.c_str(), as.c_str(), "identity-001")).arrayItem("scenes", 0);
    const std::string chapterTitle = opened.getString("chapterTitle");

    const char* r = root.c_str();
    scrivi_free(scrivi_history_open(r));
    std::string text = "The garden lay under snow.";
    record(r, scene.c_str(), text);
    for (int i = 0; i < 300; ++i) { text += " x"; record(r, scene.c_str(), text); }   // inherited through 300 events
    // A branch that writes "lantern", then is left: undo it and write on.
    std::string lanternID;
    {
        JsonDoc p;
        p.setString("kind", "typing");
        p.setInt64("cursorBefore", 0);
        p.setInt64("cursorAfter", 0);
        lanternID = okResult(scrivi_history_record_event(r, scene.c_str(), (text + " A lantern burned.").c_str(), p.dump().c_str()))
                        .getString("eventID");
    }
    scrivi_free(scrivi_history_undo(r));
    record(r, scene.c_str(), text + " Dawn came.");

    {
        auto res = search(r, "garden");
        REQUIRE(res.getInt64("total") == 1);   // one passage, written once
        REQUIRE(res.arrayItem("results", 0).getSubDoc("occurrences").getInt64("events") == 303);
    }
    {
        auto res = search(r, "lantern");       // gone from every branch's head but the one it was left on
        REQUIRE(res.getInt64("total") == 1);
        auto hit = res.arrayItem("results", 0);
        REQUIRE(hit.getBool("inManuscript"));
        REQUIRE(hit.getString("sceneTitle") == "The Orchard");
        REQUIRE(hit.getString("chapterTitle") == chapterTitle);
        REQUIRE_FALSE(hit.getSubDoc("occurrences").getBool("inCurrentText"));
        REQUIRE(hit.getSubDoc("match").getString("before").ends_with(" A "));   // back to the sentence's start (240 bytes at most)
        REQUIRE(hit.getSubDoc("match").getString("after") == " burned.");
    }
    // The same words written a second time: a second passage.
    record(r, scene.c_str(), text + " Dawn came. The garden woke.");
    REQUIRE(search(r, "garden").getInt64("total") == 2);

    // Searching changes nothing in the work: its history files are the same before and after.
    auto snapshot = [&] {
        std::string all;
        for (const auto& e : fs::recursive_directory_iterator(root + "/history")) {
            if (!e.is_regular_file()) continue;
            std::ifstream in(e.path(), std::ios::binary);
            all += e.path().string() + std::string(std::istreambuf_iterator<char>(in), {});
        }
        return all;
    };
    const std::string before = snapshot();
    search(r, "garden OR lantern");
    search(r, "\"lay under\"");
    REQUIRE(snapshot() == before);

    // Delete Permanently: the deleted branch is gone, and the index is built again without it.
    REQUIRE(okResult(scrivi_history_delete_branch(r, lanternID.c_str())).getBool("ok"));
    REQUIRE(okResult(scrivi_trunk_index_status(r)).getString("state") == "missing");   // its words left the disk too
    {
        auto res = search(r, "lantern");
        REQUIRE(res.getInt64("total") == 0);
        REQUIRE(res.getSubDoc("index").getBool("rebuilt"));
    }
    scrivi_free(scrivi_history_close(r));
}

// SP-295 second pass: an edit while the history is open is taken from it in memory (not the files). What that finds must be
// what a cold build from the files finds — new events on a fork, a new scene, and a branch archived during the session.
TEST_CASE("[SP-295] a search after edits in the open history equals a cold build", "[trunk][SP-295]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), "scene_a", "Alpha one.");
    JsonDoc p;
    p.setString("kind", "typing");
    p.setInt64("cursorBefore", 0);
    p.setInt64("cursorAfter", 0);
    const std::string undone = okResult(scrivi_history_record_event(root.c(), "scene_a", "Alpha one two.", p.dump().c_str())).getString("eventID");
    scrivi_free(scrivi_history_undo(root.c()));
    record(root.c(), "scene_a", "Alpha one three.");
    REQUIRE(search(root.c(), "alpha").getSubDoc("index").getBool("rebuilt"));

    okResult(scrivi_history_purge_branch(root.c(), undone.c_str()));   // archived: gone from the open tree, kept here
    record(root.c(), "scene_c", "Gamma rays.");
    record(root.c(), "scene_a", "Alpha one three, and four.");
    const std::string query = "two OR gamma OR four OR alpha";
    auto warm = search(root.c(), query);
    REQUIRE(warm.getSubDoc("index").getBool("caughtUp"));
    REQUIRE_FALSE(warm.getSubDoc("index").getBool("rebuilt"));
    scrivi_free(scrivi_history_close(root.c()));

    std::filesystem::remove(root.path + "/.scrivi-cache/trunk-index.bin");
    scrivi_free(scrivi_history_open(root.c()));
    auto cold = search(root.c(), query);
    REQUIRE(cold.getSubDoc("index").getBool("rebuilt"));
    REQUIRE(warm.getInt64("total") == cold.getInt64("total"));
    REQUIRE(warm.getInt64("total") >= 4);
    JsonDoc a, b;
    a.copyMember("r", warm, "results");
    b.copyMember("r", cold, "results");
    REQUIRE(a.dump() == b.dump());
    scrivi_free(scrivi_history_close(root.c()));
}

TEST_CASE("[SP-296] the Trunk's Ground: seeded polygons, the same for the same seed", "[trunk][SP-296]") {
    auto ground = [](const std::string& in) { return okResult(scrivi_trunk_ground(in.c_str())); };
    const auto a = ground(R"({"seed":"world_1"})");
    REQUIRE(a.dump() == ground(R"({"seed":"world_1"})").dump());
    REQUIRE(a.dump() != ground(R"({"seed":"world_2"})").dump());
    for (auto [complexity, count] : {std::pair{"simple", 8}, {"balanced", 14}, {"rich", 22}}) {
        const auto g = ground(std::string(R"({"seed":"s","complexity":")") + complexity + "\"}");
        REQUIRE(g.arraySize("primitives") == static_cast<std::size_t>(count));
    }
    double lastR = 1e9;
    const std::size_t n = a.arraySize("primitives");
    for (std::size_t i = 0; i < n; ++i) {
        const auto p = a.arrayItem("primitives", i);
        const std::string kind = p.getString("kind");
        const auto pts = p.getDoubleArray("points");
        const std::size_t sides = kind == "triangle" ? 3 : kind == "pentagon" ? 5 : 8;
        REQUIRE((kind == "chamfered" || kind == "triangle" || kind == "pentagon"));
        REQUIRE(pts.size() == sides * 2);
        const double r = p.getDouble("r");
        for (std::size_t k = 0; k < pts.size(); k += 2) REQUIRE(std::hypot(pts[k], pts[k + 1]) <= r + 1e-3);
        for (double side : p.getDoubleArray("open")) REQUIRE((side >= 0 && side < static_cast<double>(sides)));
        REQUIRE(r <= lastR);   // back to front: large first
        lastR = r;
        REQUIRE(p.contains("drift"));
        REQUIRE(p.contains("breathe"));
    }
    for (std::size_t i = 0; i < a.arraySize("links"); ++i) {
        const auto l = a.arrayItem("links", i);
        REQUIRE((l.getInt("from") >= 0 && static_cast<std::size_t>(l.getInt("from")) < n));
        REQUIRE((l.getInt("to") >= 0 && static_cast<std::size_t>(l.getInt("to")) < n));
    }
    auto refused = [](const char* in) {
        const char* raw = scrivi_trunk_ground(in);
        auto parsed = parseJson(raw);
        scrivi_free(raw);
        return !parsed.value().getBool("ok");
    };
    REQUIRE(refused(R"({})"));
    REQUIRE(refused(R"({"seed":"s","complexity":"baroque"})"));
}

TEST_CASE("[SP-296] a closed work that cannot match is skipped; a change to it is not", "[trunk][SP-296]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), "scene_a", "The garden at night.");
    scrivi_free(scrivi_history_close(root.c()));
    REQUIRE_FALSE(search(root.c(), "garden").getBool("skipped"));   // read once: its words are known from here
    REQUIRE(search(root.c(), "orchard").getBool("skipped"));
    REQUIRE(search(root.c(), "garden AND orchard").getBool("skipped"));
    REQUIRE(search(root.c(), "\"night orchard\"").getBool("skipped"));    // a phrase needs every one of its words
    REQUIRE_FALSE(search(root.c(), "\"night garden\"").getBool("skipped"));   // both there: only the search can say
    REQUIRE_FALSE(search(root.c(), "garden OR orchard").getBool("skipped"));
    REQUIRE_FALSE(search(root.c(), "orch* OR gard*").getBool("skipped"));
    REQUIRE(search(root.c(), "orch*").getBool("skipped"));
    REQUIRE_FALSE(search(root.c(), "garden NOT orchard").getBool("skipped"));
    REQUIRE(search(root.c(), "Garden", true).getBool("skipped"));          // Match Case: only "garden" was written

    scrivi_free(scrivi_history_open(root.c()));   // open: never skipped (its words are changing)
    record(root.c(), "scene_a", "The garden at night, and the orchard.");
    REQUIRE(search(root.c(), "orchard").getInt64("total") == 1);
    scrivi_free(scrivi_history_close(root.c()));
    REQUIRE_FALSE(search(root.c(), "orchard").getBool("skipped"));   // changed since: read again, and found
    REQUIRE(search(root.c(), "orchard").getInt64("total") == 1);
}

TEST_CASE("[SP-296] goneOnly keeps only text the work no longer holds", "[trunk][SP-296]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), "scene_a", "The garden at night.");
    record(root.c(), "scene_a", "The orchard at night.");   // "garden" is gone; "night" stays
    auto gone = [&](const char* q) {
        const std::string in = std::string(R"({"query":")") + q + R"(","goneOnly":true})";
        return okResult(scrivi_trunk_search_work(root.c(), in.c_str()));
    };
    REQUIRE(gone("garden").getInt64("total") == 1);
    REQUIRE(gone("night").getInt64("total") == 0);
    REQUIRE(search(root.c(), "night").getInt64("total") == 1);
    scrivi_free(scrivi_history_close(root.c()));
}

// ---------------------------------------------------------------------------------------------------------------------
// [SP-297] (EP-065 S4): Discovery — a work's profile, the scenes filter, the arrangement.

namespace {

JsonDoc discover(const std::string& input) { return okResult(scrivi_trunk_discover(input.c_str())); }

std::vector<std::string> orderOf(const JsonDoc& d) { return d.getStringArray("order"); }

bool adjacent(const std::vector<std::string>& v, const std::string& a, const std::string& b) {
    for (std::size_t i = 0; i + 1 < v.size(); ++i)
        if ((v[i] == a && v[i + 1] == b) || (v[i] == b && v[i + 1] == a)) return true;
    return false;
}

}  // namespace

TEST_CASE("[SP-297] a work's profile: World objects tied to its scenes, by ID; its words", "[trunk][SP-297]") {
    Root root;
    const std::string support = root.path + "-support", world = root.path + "-World.inkwynworld";
    struct Gone { std::string a, b; ~Gone() { std::error_code ec; std::filesystem::remove_all(a, ec); std::filesystem::remove_all(b, ec); } } gone{support, world};
    std::filesystem::create_directories(root.path);
    std::filesystem::create_directories(support);
    okResult(scrivi_create_project(root.c(), support.c_str(), "Profile", "profile", "identity-001", "persona-001", "Author"));
    const std::string scene = okResult(scrivi_open_project(root.c(), support.c_str(), "identity-001")).getSubDoc("activeScene").getString("sceneID");
    const std::string worldID = okResult(scrivi_create_world(root.c(), world.c_str(), "World", "Year One")).getString("worldID");
    auto make = [&](const char* name, const char* slug = "") {   // a namesake needs its own slug
        return okResult(scrivi_create_object(root.c(), "character", name, slug, "identity-001", "persona-001", "Author", worldID.c_str()))
            .getString("objectID");
    };
    const std::string john = make("John"), johnToo = make("John", "john-2"), sister = make("Anne");
    okResult(scrivi_create_edge(root.c(), john.c_str(), scene.c_str(), "appears-in", ""));
    okResult(scrivi_create_edge(root.c(), john.c_str(), sister.c_str(), "sibling-of", ""));   // object to object: not followed
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), scene.c_str(), "The garden. The garden at night, and the garden again.");

    const auto p = okResult(scrivi_trunk_work_profile(root.c()));
    REQUIRE(p.arraySize("objects") == 1);   // John (by ID); not his namesake, not his sister
    const auto o = p.arrayItem("objects", 0);
    CHECK(o.getString("objectID") == john);
    CHECK(o.getString("kind") == "character");
    CHECK(o.getString("displayName") == "John");
    CHECK(o.getString("worldID") == worldID);
    CHECK(o.getStringArray("scenes") == std::vector<std::string>{scene});
    CHECK(johnToo != john);
    const auto w = p.getSubDoc("words");
    CHECK(w.getInt64("garden") == 3);
    CHECK(w.getInt64("the") == 3);
    CHECK(w.getInt64("night") == 1);
    // Asked again: the same answer; a new edge is seen (the edge log is part of what it is kept by).
    scrivi_free(scrivi_history_close(root.c()));
    CHECK(okResult(scrivi_trunk_work_profile(root.c())).arraySize("objects") == 1);
    okResult(scrivi_create_edge(root.c(), johnToo.c_str(), scene.c_str(), "appears-in", ""));
    CHECK(okResult(scrivi_trunk_work_profile(root.c())).arraySize("objects") == 2);
}

TEST_CASE("[SP-297] the scenes filter: only passages in those scenes, before the total", "[trunk][SP-297]") {
    Root root;
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), "scene_a", "A garden here.");
    record(root.c(), "scene_b", "A garden there.");
    REQUIRE(search(root.c(), "garden").getInt64("total") == 2);
    JsonDoc q;
    q.setString("query", "garden");
    q.appendStringToArray("scenes", "scene_b");
    const auto r = okResult(scrivi_trunk_search_work(root.c(), q.dump().c_str()));
    REQUIRE(r.getInt64("total") == 1);
    CHECK(r.arrayItem("results", 0).getString("sceneID") == "scene_b");
    q.erase("scenes");
    q.copyMember("scenes", parseJson(R"({"a":[]})").value(), "a");   // no scenes: nothing
    CHECK(okResult(scrivi_trunk_search_work(root.c(), q.dump().c_str())).getInt64("total") == 0);
}

TEST_CASE("[SP-297] Discovery: identity not names, words by rarity, a seed, criteria, related", "[trunk][SP-297]") {
    // x and y share John (one character); z has another John — a different object with the same name, so not related.
    const std::string objects = R"([
        {"id":"x","objects":["character_john"]},
        {"id":"w","objects":[]},
        {"id":"z","objects":["character_john2"]},
        {"id":"y","objects":["character_john","location_paris"]}])";
    for (const char* seed : {"one", "two", "three", "four"}) {
        const auto o = orderOf(discover(std::string(R"({"seed":")") + seed + R"(","weights":{"relational":100,"lexical":0,"chance":0},"objects":)" + objects + "}"));
        REQUIRE(o.size() == 4);   // something sharing nothing is still placed
        CHECK(adjacent(o, "x", "y"));
    }
    // Words: two entries about a garden sit together; a word everything has moves nothing.
    const std::string texts = R"([
        {"id":"a","text":"the garden of roses in bloom"},
        {"id":"b","text":"the iron mask in the prison"},
        {"id":"c","text":"roses in the garden, in bloom"},
        {"id":"d","text":"the prison and the iron key"}])";
    for (const char* seed : {"one", "two", "three"}) {
        const auto o = orderOf(discover(std::string(R"({"seed":")") + seed + R"(","weights":{"relational":0,"lexical":100,"chance":0},"objects":)" + texts + "}"));
        CHECK(adjacent(o, "a", "c"));
        CHECK(adjacent(o, "b", "d"));
    }
    // The same seed, the same order; some other seed, another (chance alone).
    const std::string many = R"([{"id":"1"},{"id":"2"},{"id":"3"},{"id":"4"},{"id":"5"},{"id":"6"},{"id":"7"}])";
    auto chanceOrder = [&](const std::string& seed) {
        return orderOf(discover(R"({"seed":")" + seed + R"(","weights":{"relational":0,"lexical":0,"chance":1},"objects":)" + many + "}"));
    };
    CHECK(chanceOrder("s") == chanceOrder("s"));
    bool differs = false;
    for (const char* s : {"t", "u", "v", "w"}) differs = differs || chanceOrder(s) != chanceOrder("s");
    CHECK(differs);
    // All weights 0: the order given.
    CHECK(orderOf(discover(R"({"seed":"s","weights":{"relational":0,"lexical":0,"chance":0},"objects":)" + many + "}")) ==
          std::vector<std::string>{"1", "2", "3", "4", "5", "6", "7"});
    // Criteria: only what is tied to every one.
    auto o = orderOf(discover(R"({"seed":"s","criteria":["character_john"],"objects":)" + objects + "}"));
    std::ranges::sort(o);
    CHECK(o == std::vector<std::string>{"x", "y"});
    CHECK(orderOf(discover(R"({"seed":"s","criteria":["character_john","location_paris"],"objects":)" + objects + "}")) ==
          std::vector<std::string>{"y"});
    // Related: it first, then only what shares a World object with it.
    CHECK(orderOf(discover(R"({"seed":"s","related":"x","objects":)" + objects + "}")) == std::vector<std::string>{"x", "y"});
    // Refused: no seed; a related object that is not there.
    auto refused = [](const std::string& in) {
        const char* raw = scrivi_trunk_discover(in.c_str());
        auto env = parseJson(raw);
        scrivi_free(raw);
        return env.ok() && !env.value().getBool("ok");
    };
    CHECK(refused(R"({"objects":[]})"));
    CHECK(refused(R"({"seed":"s","related":"nobody","objects":[]})"));
}

TEST_CASE("[SP-299] the work at an event: today's order, the text then, a scene gone; its revisions and branches", "[trunk][SP-299]") {
    Root root;
    const std::string support = root.path + "-support";
    struct Gone { std::string a; ~Gone() { std::error_code ec; std::filesystem::remove_all(a, ec); } } gone{support};
    std::filesystem::create_directories(root.path);
    std::filesystem::create_directories(support);
    const auto created = okResult(scrivi_create_project(root.c(), support.c_str(), "Palimpsest", "palimpsest", "identity-001", "persona-001", "Author"));
    const auto opened = okResult(scrivi_open_project(root.c(), support.c_str(), "identity-001"));
    const std::string projectID = created.getString("projectID");
    const std::string s1 = opened.getSubDoc("activeScene").getString("sceneID");
    const std::string chapter = opened.arrayItem("scenes", 0).getString("chapterID");
    const auto make = [&](const std::string& after) {
        return okResult(scrivi_create_scene(root.c(), support.c_str(), projectID.c_str(), chapter.c_str(), after.c_str(), "",
                                            "identity-001", "persona-001", "Author")).getString("sceneID");
    };
    const std::string s2 = make(s1), s3 = make(s2);
    const auto last = [&] {
        return okResult(scrivi_trunk_revisions(root.c(), "{}")).getString("current");
    };
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), s1.c_str(), "One.");
    const std::string e1 = last();
    record(root.c(), s2.c_str(), "Two.");
    record(root.c(), s3.c_str(), "Three.");
    const std::string e3 = last();
    record(root.c(), s1.c_str(), "One again.");
    const std::string e4 = last();
    scrivi_free(scrivi_history_close(root.c()));
    okResult(scrivi_delete_scene(root.c(), s3.c_str()));

    const auto early = okResult(scrivi_trunk_work_at(root.c(), e1.c_str()));
    CHECK(early.arraySize("scenes") == 1);   // s2, s3 not written yet
    CHECK(early.getString("text").ends_with("One."));
    CHECK(early.getString("text").starts_with("# "));   // its chapter's heading

    const auto at3 = okResult(scrivi_trunk_work_at(root.c(), e3.c_str()));
    const std::string text = at3.getString("text");
    REQUIRE(at3.arraySize("scenes") == 3);
    CHECK(at3.arrayItem("scenes", 0).getString("sceneID") == s1);
    CHECK(at3.arrayItem("scenes", 1).getString("sceneID") == s2);
    const auto g = at3.arrayItem("scenes", 2);
    CHECK(g.getString("sceneID") == s3);
    CHECK(!g.getBool("current"));   // deleted since: after, under its own heading
    CHECK(text.substr(static_cast<std::size_t>(g.getInt64("startUtf8")), static_cast<std::size_t>(g.getInt64("lengthUtf8"))) == "Three.");
    CHECK(text.find("# No longer in the manuscript") != std::string::npos);
    CHECK(text.find("One.\n\n* * *\n\nTwo.") != std::string::npos);   // the old text, a scene break
    CHECK(okResult(scrivi_trunk_work_at(root.c(), e4.c_str())).getString("text").find("One again.") != std::string::npos);
    CHECK(!okResult(scrivi_trunk_work_at(root.c(), e4.c_str())).getString("at").empty());

    // [SP-308]: the manuscript's order is kept between reads, and read again once it changes.
    const auto order = [&] {
        std::vector<std::string> out;
        const auto w = okResult(scrivi_trunk_work_at(root.c(), e4.c_str()));
        for (std::size_t i = 0; i < w.arraySize("scenes"); ++i) out.push_back(w.arrayItem("scenes", i).getString("sceneID"));
        return out;
    };
    CHECK(order() == std::vector<std::string>{s1, s2, s3});
    const char* again = scrivi_trunk_work_at(root.c(), e4.c_str());
    const auto env = parseJson(again);
    scrivi_free(again);
    CHECK(env.value().getSubDoc("trace").getInt64("fileOps", -1) == 0);
    const std::string between = make(s1);   // never written in: as it is on disk
    CHECK(order() == std::vector<std::string>{s1, between, s2, s3});
    okResult(scrivi_delete_scene(root.c(), between.c_str()));
    CHECK(order() == std::vector<std::string>{s1, s2, s3});

    // A second session, and a branch: undo to e3's state, then write.
    scrivi_free(scrivi_history_open(root.c()));
    scrivi_free(scrivi_history_undo(root.c()));
    record(root.c(), s2.c_str(), "Two, otherwise.");
    const std::string fork = last();
    scrivi_free(scrivi_history_close(root.c()));
    const auto rev = okResult(scrivi_trunk_revisions(root.c(), "{}"));
    CHECK(rev.getString("tip") == fork);
    REQUIRE(rev.arraySize("sessions") == 2);   // the first session's events up to e3, then this one's
    CHECK(rev.arrayItem("sessions", 0).getString("lastEventID") == e3);
    CHECK(rev.arrayItem("sessions", 1).getString("lastEventID") == fork);
    REQUIRE(rev.arraySize("branches") == 2);
    CHECK(rev.arrayItem("branches", 0).getString("tipEventID") == fork);   // newest first
    CHECK(rev.arrayItem("branches", 0).getBool("current"));
    CHECK(rev.arrayItem("branches", 1).getString("tipEventID") == e4);
    CHECK(!rev.arrayItem("branches", 1).getBool("current"));
    // Through the other branch: its sessions, to its tip — and nothing about the work changed.
    JsonDoc through;
    through.setString("through", e4);
    const auto other = okResult(scrivi_trunk_revisions(root.c(), through.dump().c_str()));
    CHECK(other.getString("tip") == e4);
    CHECK(other.getString("current") == fork);
    CHECK(other.arraySize("sessions") == 1);
    const auto otherText = okResult(scrivi_trunk_work_at(root.c(), fork.c_str())).getString("text");
    CHECK(otherText.find("Two, otherwise.") != std::string::npos);
    CHECK(otherText.find("One again.") == std::string::npos);   // that edit is on the other branch

    // The root: the work before its first recorded edit — a passage taken then names it.
    CHECK(okResult(scrivi_trunk_work_at(root.c(), "evt_root")).getString("text").find("One again.") == std::string::npos);
    CHECK(okResult(scrivi_trunk_revisions(root.c(), R"({"through":"evt_root"})")).arraySize("sessions") >= 1);

    // Refused: an event not in the history; a work that is not there.
    const auto refused = [](const char* raw) {
        const auto parsed = parseJson(raw);
        scrivi_free(raw);
        return !parsed.value().getBool("ok");
    };
    CHECK(refused(scrivi_trunk_work_at(root.c(), "evt_nope")));
    CHECK(refused(scrivi_trunk_work_at((root.path + "-missing").c_str(), e1.c_str())));
}

TEST_CASE("[I-0443] a work that is not there is an error, and nothing is made where it was", "[trunk][I-0443]") {
    Root root;
    const auto refused = [](const char* raw) {
        auto env = parseJson(raw);
        scrivi_free(raw);
        return env.ok() && !env.value().getBool("ok", true);
    };
    const auto bothRefuse = [&] {
        CHECK(refused(scrivi_trunk_search_work(root.c(), R"({"query":"garden"})")));
        CHECK(refused(scrivi_trunk_work_profile(root.c())));
        CHECK_FALSE(std::filesystem::exists(root.path));
    };
    bothRefuse();
    // Searched while it was there, then gone: the words kept in memory do not answer for it either, nor is its index saved.
    scrivi_free(scrivi_history_open(root.c()));
    record(root.c(), "scene_a", "The garden was quiet.");
    (void)search(root.c(), "garden");
    record(root.c(), "scene_a", "The garden was quiet at night.");
    (void)search(root.c(), "garden");
    scrivi_free(scrivi_history_close(root.c()));
    (void)search(root.c(), "garden");
    const std::string away = root.path + ".away";
    std::filesystem::rename(root.path, away);
    bothRefuse();
    std::filesystem::rename(away, root.path);
    CHECK(search(root.c(), "garden").getInt64("total") > 0);
}

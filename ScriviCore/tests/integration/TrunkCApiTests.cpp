// EP-065 S1 (SP-294, T-0900): the Trunk World — `trunkEntry`, its six endpoints, the three modes (Q3–Q5, Q7).
#include <catch2/catch_test_macros.hpp>
#include "scrivi/scrivi.h"
#include "util/Json.hpp"
#include <atomic>
#include <filesystem>
#include <string>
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

struct Support {
    fs::path base;
    Support() {
        static std::atomic<int> n{0};
        base = fs::temp_directory_path() / ("scrivi-trunk-" + std::to_string(::getpid()) + "-" + std::to_string(n.fetch_add(1)));
        fs::remove_all(base);
    }
    ~Support() { fs::remove_all(base); }
    const char* as() const { return base.c_str(); }
};

const char* kSetAside = R"({"mode":"setAside","projectID":"p1","workTitle":"The Road","eventID":"e1","sceneID":"s1",)"
                        R"("offsetUtf8":12,"length":19,"text":"No, thank you. Why?","note":"for later"})";

}  // namespace

TEST_CASE("Trunk: the World on first use; an entry admitted, listed, read, removed and restored with its History (SP-294 AC2)",
          "[trunk][capi][SP-294]") {
    Support s;
    CHECK(ok(scrivi_trunk_list(s.as())).arraySize("entries") == 0);
    CHECK(fs::exists(s.base / "Trunk.inkwynworld" / "world.json"));

    const JsonDoc admitted = ok(scrivi_trunk_admit(s.as(), kSetAside));
    const JsonDoc e = admitted.getSubDoc("entry");
    const std::string id = e.getString("entryID");
    CHECK(id.rfind("trunkEntry_", 0) == 0);
    CHECK(e.getString("mode") == "setAside");
    CHECK(e.getString("text") == "No, thank you. Why?");
    CHECK(e.getString("note") == "for later");
    CHECK(e.getString("displayName") == "No, thank you. Why?");
    CHECK_FALSE(e.contains("schema"));
    const JsonDoc from = e.getSubDoc("provenance");
    CHECK(from.getString("projectID") == "p1");
    CHECK(from.getString("eventID") == "e1");
    CHECK(from.getString("sceneID") == "s1");
    CHECK(from.getInt64("offsetUtf8") == 12);
    CHECK(from.getInt64("length") == 19);
    CHECK(admitted.getSubDoc("inverse").getString("op") == "remove");
    CHECK(fs::exists(s.base / "Trunk.inkwynworld" / "trunk-entries" / (id + ".json")));

    CHECK(ok(scrivi_trunk_list(s.as())).arraySize("entries") == 1);
    CHECK(ok(scrivi_trunk_get(s.as(), id.c_str())).getSubDoc("entry").getString("text") == "No, thank you. Why?");

    const JsonDoc removed = ok(scrivi_trunk_remove(s.as(), id.c_str()));
    CHECK(removed.getSubDoc("inverse").getString("op") == "restore");
    CHECK(ok(scrivi_trunk_list(s.as())).arraySize("entries") == 0);
    CHECK(failed(scrivi_trunk_get(s.as(), id.c_str())));
    CHECK(failed(scrivi_trunk_remove(s.as(), id.c_str())));             // already gone

    const JsonDoc restored = ok(scrivi_trunk_restore(s.as(), id.c_str()));
    CHECK(restored.getSubDoc("entry").getString("text") == "No, thank you. Why?");
    CHECK(restored.getSubDoc("inverse").getString("op") == "remove");
    CHECK(ok(scrivi_trunk_list(s.as())).arraySize("entries") == 1);
    CHECK(failed(scrivi_trunk_restore(s.as(), id.c_str())));            // nothing waiting

    const JsonDoc h = ok(scrivi_trunk_history(s.as(), id.c_str()));
    REQUIRE(h.arraySize("entries") == 3);
    CHECK(h.arrayItem("entries", 0).getString("op") == "create");
    CHECK(h.arrayItem("entries", 1).getString("op") == "remove");
    CHECK(h.arrayItem("entries", 2).getString("op") == "restore");
}

TEST_CASE("Trunk: the three modes — a copy keeps its text, a retained discovery keeps only its provenance (SP-294 Q4)",
          "[trunk][capi][SP-294]") {
    Support s;
    const JsonDoc copy = ok(scrivi_trunk_admit(s.as(),
        R"({"mode":"copy","projectID":"p1","eventID":"e2","sceneID":"s1","offsetUtf8":0,"length":4,"text":"Line one\nLine two"})"));
    CHECK(copy.getSubDoc("entry").getString("displayName") == "Line one");   // the first line names it
    const JsonDoc kept = ok(scrivi_trunk_admit(s.as(),
        R"({"mode":"retained","projectID":"p1","workTitle":"The Road","eventID":"e3","sceneID":"s2","offsetUtf8":5,"length":30})"));
    CHECK_FALSE(kept.getSubDoc("entry").contains("text"));
    CHECK(kept.getSubDoc("entry").getString("displayName") == "The Road");

    // Refused, and nothing written.
    for (const char* bad : {
             R"({"mode":"retained","projectID":"p","eventID":"e","sceneID":"s","offsetUtf8":0,"length":1,"text":"copied"})",
             R"({"mode":"copy","projectID":"p","eventID":"e","sceneID":"s","offsetUtf8":0,"length":1})",
             R"({"mode":"discard","projectID":"p","eventID":"e","sceneID":"s","offsetUtf8":0,"length":1,"text":"x"})",
             R"({"mode":"copy","eventID":"e","sceneID":"s","offsetUtf8":0,"length":1,"text":"x"})",
             R"({"mode":"copy","projectID":"p","sceneID":"s","offsetUtf8":0,"length":1,"text":"x"})",
             R"({"mode":"copy","projectID":"p","eventID":"e","sceneID":"s","offsetUtf8":-1,"length":1,"text":"x"})",
             R"(["not an object"])"}) {
        INFO(bad);
        CHECK(failed(scrivi_trunk_admit(s.as(), bad)));
    }
    CHECK(ok(scrivi_trunk_list(s.as())).arraySize("entries") == 2);
    for (const char* bad : {"collected_x", "trunkEntry_../x", ""}) CHECK(failed(scrivi_trunk_get(s.as(), bad)));

    // A long first line is cut at a character, never inside one.
    std::string text(59, 'a');
    text += "é and more";
    const JsonDoc longOne = ok(scrivi_trunk_admit(s.as(),
        (R"({"mode":"copy","projectID":"p","eventID":"e","sceneID":"s","offsetUtf8":0,"length":1,"text":")" + text + "\"}").c_str()));
    CHECK(longOne.getSubDoc("entry").getString("displayName") == std::string(59, 'a') + "…");
}

TEST_CASE("Trunk: trunkEntry is the Trunk's — no ordinary world makes its folder or writes it (SP-294 Q3)", "[trunk][capi][SP-294]") {
    Support s;
    const fs::path root = s.base / "W.inkwyn";
    ok(scrivi_create_project(root.c_str(), s.as(), "W", "w", "identity-001", "persona-001", "Kit"));
    const JsonDoc world = ok(scrivi_create_world(root.c_str(), (s.base / "E.inkwynworld").c_str(), "E", ""));
    CHECK(failed(scrivi_create_object(root.c_str(), "trunkEntry", "X", "x", "identity-001", "persona-001", "T",
                                      world.getString("worldID").c_str())));
    CHECK_FALSE(fs::exists(s.base / "E.inkwynworld" / "trunk-entries"));
    scrivi_free(scrivi_close_project(root.c_str()));
}

TEST_CASE("[SP-298] an entry across scenes keeps every span; the scenes filter finds it by any", "[trunk][capi][SP-298]") {
    Support s;
    const std::string across = R"({"mode":"setAside","projectID":"p1","eventID":"e1","sceneID":"s1","offsetUtf8":4,"length":6,)"
                               R"("text":"# One\n\ngarden\n\nmore","chapterTitle":"One","sceneTitle":"The Garden","scenes":[{"sceneID":"s1","offsetUtf8":4,"length":6},)"
                               R"({"sceneID":"s2","offsetUtf8":0,"length":4}]})";
    const JsonDoc e = ok(scrivi_trunk_admit(s.as(), across.c_str())).getSubDoc("entry");
    const JsonDoc from = e.getSubDoc("provenance");
    CHECK(from.getString("sceneID") == "s1");
    CHECK(from.getString("chapterTitle") == "One");
    CHECK(from.getString("sceneTitle") == "The Garden");
    REQUIRE(from.arraySize("scenes") == 2);
    CHECK(from.arrayItem("scenes", 1).getString("sceneID") == "s2");
    CHECK(from.arrayItem("scenes", 1).getInt64("length") == 4);
    const std::string id = e.getString("entryID");
    CHECK(ok(scrivi_trunk_get(s.as(), id.c_str())).getSubDoc("entry").getSubDoc("provenance").arraySize("scenes") == 2);
    // one scene: no scenes member; no titles given, none kept
    const JsonDoc plain = ok(scrivi_trunk_admit(s.as(), kSetAside)).getSubDoc("entry").getSubDoc("provenance");
    CHECK(plain.arraySize("scenes") == 0);
    CHECK(!plain.contains("chapterTitle"));
    CHECK(!plain.contains("sceneTitle"));

    const auto find = [&](const char* scene) {
        JsonDoc q;
        q.setString("query", "garden");
        q.appendStringToArray("scenes", scene);
        return ok(scrivi_trunk_search_entries(s.as(), q.dump().c_str())).getInt64("total");
    };
    CHECK(find("s1") == 1);
    CHECK(find("s2") == 1);   // the second span
    CHECK(find("s9") == 0);

    // refused: one span, a scene twice, a first span not the entry's own, a negative length
    for (const char* spans : {R"([{"sceneID":"s1","offsetUtf8":4,"length":6}])",
                              R"([{"sceneID":"s1","offsetUtf8":4,"length":6},{"sceneID":"s1","offsetUtf8":0,"length":1}])",
                              R"([{"sceneID":"s2","offsetUtf8":0,"length":4},{"sceneID":"s1","offsetUtf8":4,"length":6}])",
                              R"([{"sceneID":"s1","offsetUtf8":4,"length":6},{"sceneID":"s2","offsetUtf8":0,"length":-1}])"}) {
        const std::string bad = R"({"mode":"copy","projectID":"p1","eventID":"e1","sceneID":"s1","offsetUtf8":4,"length":6,)"
                                R"("text":"x","scenes":)" + std::string(spans) + "}";
        INFO(spans);
        CHECK(failed(scrivi_trunk_admit(s.as(), bad.c_str())));
    }
    CHECK(ok(scrivi_trunk_list(s.as())).arraySize("entries") == 2);   // nothing refused was written
}

TEST_CASE("[SP-306] a passage set aside remembers its cut, in the Trunk or out of it, for its own work's package alone", "[trunk][capi][SP-306]") {
    Support s;
    const std::string work = (s.base / "The Road.inkwyn").string(), other = (s.base / "Copy.inkwyn").string();
    const auto cuts = [&](const std::string& id, const std::string& root) { return ok(scrivi_trunk_cuts(s.as(), id.c_str(), root.c_str())); };
    CHECK(cuts("p1", work).arraySize("cuts") == 0);
    CHECK_FALSE(fs::exists(s.base / "Trunk.inkwynworld"));   // asking makes no Trunk World

    const std::string id = ok(scrivi_trunk_admit(s.as(), kSetAside)).getSubDoc("entry").getString("entryID");
    CHECK(cuts("p1", work).arraySize("cuts") == 0);          // no cut noted yet
    const std::string cut = R"({"beforeEventID":"e1","cutEventID":"e2","projectRoot":")" + work + "/\"}";
    (void)ok(scrivi_trunk_note_cut(s.as(), id.c_str(), cut.c_str()));
    const JsonDoc one = cuts("p1", work);
    REQUIRE(one.arraySize("cuts") == 1);
    CHECK(one.arrayItem("cuts", 0).getString("entryID") == id);
    CHECK(one.arrayItem("cuts", 0).getString("beforeEventID") == "e1");
    CHECK(one.arrayItem("cuts", 0).getString("cutEventID") == "e2");
    CHECK(one.arrayItem("cuts", 0).getBool("inTrunk"));
    CHECK_FALSE(ok(scrivi_trunk_get(s.as(), id.c_str())).getSubDoc("entry").contains("cut"));

    CHECK(cuts("p1", other).arraySize("cuts") == 0);         // a copy, or a moved work (Q5)
    CHECK(cuts("p2", work).arraySize("cuts") == 0);

    (void)ok(scrivi_trunk_remove(s.as(), id.c_str()));
    REQUIRE(cuts("p1", work).arraySize("cuts") == 1);
    CHECK_FALSE(cuts("p1", work).arrayItem("cuts", 0).getBool("inTrunk"));
    (void)ok(scrivi_trunk_note_cut(s.as(), id.c_str(), cut.c_str()));   // an undo that came first
    (void)ok(scrivi_trunk_restore(s.as(), id.c_str()));
    CHECK(cuts("p1", work).arrayItem("cuts", 0).getBool("inTrunk"));

    const std::string copy = ok(scrivi_trunk_admit(s.as(),
        R"({"mode":"copy","projectID":"p1","eventID":"e1","sceneID":"s1","offsetUtf8":0,"length":1,"text":"x"})")).getSubDoc("entry").getString("entryID");
    CHECK(failed(scrivi_trunk_note_cut(s.as(), copy.c_str(), cut.c_str())));   // a copy cut nothing
    CHECK(failed(scrivi_trunk_note_cut(s.as(), "trunkEntry_none", cut.c_str())));
    CHECK(failed(scrivi_trunk_note_cut(s.as(), id.c_str(), R"({"beforeEventID":"e1","projectRoot":"/x"})")));
    CHECK(failed(scrivi_trunk_note_cut(s.as(), id.c_str(), R"({"beforeEventID":"e1","cutEventID":"e1","projectRoot":"/x"})")));
}

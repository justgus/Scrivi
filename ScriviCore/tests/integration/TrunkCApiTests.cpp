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

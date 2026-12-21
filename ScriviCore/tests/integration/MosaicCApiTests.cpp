// EP-065 S6 (SP-300, T-0921): Mosaics — every act, undo and redo after reopening, branches, earlier states (Q1–Q4, Q8–Q10).
#include <catch2/catch_test_macros.hpp>
#include "scrivi/scrivi.h"
#include "util/Json.hpp"
#include <atomic>
#include <chrono>
#include <filesystem>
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

bool failed(const char* raw) { return !envelope(raw).getBool("ok"); }

struct Support {
    fs::path base;
    Support() {
        static std::atomic<int> n{0};
        base = fs::temp_directory_path() / ("scrivi-mosaic-" + std::to_string(::getpid()) + "-" + std::to_string(n.fetch_add(1)));
        fs::remove_all(base);
    }
    ~Support() { fs::remove_all(base); }
    const char* as() const { return base.c_str(); }
};


const char* kPassage = R"({"kind":"passage","x":10.4,"y":20,"text":"No, “thank you”.\nWhy?","provenance":{"projectID":"p1","workTitle":)"
                       R"("The Road","eventID":"e1","sceneID":"s1","offsetUtf8":12,"length":19}})";

JsonDoc act(const Support& s, const std::string& id, const std::string& ops) {
    return ok(scrivi_mosaic_apply(s.as(), id.c_str(), ("{\"ops\":[" + ops + "]}").c_str()));
}
std::string q(const std::string& v) { return "\"" + v + "\""; }
// The state alone, without where its History stands.
std::string body(JsonDoc m) {
    for (const char* k : {"eventID", "at", "undo", "redo"}) m.erase(k);
    return m.dump(0);
}
JsonDoc copyDoc(const JsonDoc& d) { return std::move(parseJson(d.dump(0)).value()); }
JsonDoc get(const Support& s, const std::string& id) { return ok(scrivi_mosaic_get(s.as(), id.c_str())).getSubDoc("mosaic"); }
// Another Mosaic opened in between: this one's History is closed and must be replayed from the disk.
void reopen(const Support& s) { (void)ok(scrivi_mosaic_create(s.as(), "elsewhere")); }

}  // namespace

TEST_CASE("Mosaic: layout, links and order are apart; every act undone and redone, across a reopen (SP-300 AC1–AC5)",
          "[trunk][mosaic][capi][SP-300]") {
    Support s;
    const std::string id = ok(scrivi_mosaic_create(s.as(), "")).getSubDoc("mosaic").getString("mosaicID");
    std::vector<std::string> states{body(get(s, id))};
    const auto step = [&](const std::string& ops) {
        JsonDoc r = act(s, id, ops);
        states.push_back(body(r.getSubDoc("mosaic")));
        CHECK(states.back() == body(get(s, id)));
        return r;
    };
    // The same passage twice, a work, a note.
    const auto made = step(R"({"op":"add","tiles":[)" + std::string(kPassage) + "," + kPassage +
                           R"(,{"kind":"work","x":300,"y":0,"projectID":"p1","title":"The Road"},{"kind":"note","x":0,"y":400,"text":"why here?"}]})")
                          .getStringArray("made");
    REQUIRE(made.size() == 4);
    const std::string a = made[0], b = made[1], w = made[2], note = made[3];
    CHECK(get(s, id).arrayItem("tiles", 0).getInt64("x") == 10);
    CHECK(get(s, id).arrayItem("tiles", 0).getSubDoc("provenance").getString("eventID") == "e1");

    (void)step(R"({"op":"order","ids":[)" + q(b) + "," + q(a) + "]}");
    const auto beforeMove = get(s, id);
    (void)step(R"({"op":"move","tiles":[{"id":)" + q(a) + R"(,"x":-500,"y":7},{"id":)" + q(w) + R"(,"x":1,"y":2}]})");
    CHECK(get(s, id).sameMember("order", beforeMove));   // AC4: a drag never reorders
    const std::string link = step(R"({"op":"link","from":)" + q(a) + R"(,"to":)" + q(note) + R"(,"direction":"forward","name":"echoes"})")
                                 .getStringArray("made").at(0);
    (void)step(R"({"op":"editLink","id":)" + q(link) + R"(,"reverse":true,"direction":"both","name":"","note":"both ways"})");
    {
        const auto l = get(s, id).arrayItem("links", 0);
        CHECK(l.getString("from") == note);
        CHECK(l.getString("direction") == "both");
        CHECK_FALSE(l.contains("name"));
        CHECK(l.getString("note") == "both ways");
    }
    const auto beforeOrder = get(s, id);
    (void)step(R"({"op":"order","ids":[)" + q(a) + "," + q(note) + "," + q(b) + "]}");
    CHECK(get(s, id).sameMember("tiles", beforeOrder));   // AC4: reordering never moves a tile
    (void)step(R"({"op":"note","id":)" + q(note) + R"(,"text":"because — “so”"})");
    (void)step(R"({"op":"rename","name":"The Duel"})");
    const auto gone = step(R"({"op":"remove","ids":[)" + q(a) + "]}").getSubDoc("mosaic");
    CHECK(gone.arraySize("tiles") == 3);
    CHECK_FALSE(gone.contains("links"));   // its connection went with it
    CHECK(gone.getStringArray("order") == std::vector<std::string>{note, b});
    CHECK(gone.getString("undo") == "remove");

    reopen(s);
    for (std::size_t i = states.size() - 1; i-- > 0;) {
        const auto r = ok(scrivi_mosaic_undo(s.as(), id.c_str()));
        CHECK(r.getBool("moved"));
        CHECK(body(r.getSubDoc("mosaic")) == states[i]);
    }
    CHECK_FALSE(ok(scrivi_mosaic_undo(s.as(), id.c_str())).getBool("moved"));
    CHECK_FALSE(get(s, id).contains("undo"));
    reopen(s);
    CHECK(body(get(s, id)) == states[0]);
    for (std::size_t i = 1; i < states.size(); ++i)
        CHECK(body(ok(scrivi_mosaic_redo(s.as(), id.c_str())).getSubDoc("mosaic")) == states[i]);
    CHECK_FALSE(get(s, id).contains("redo"));
}

TEST_CASE("Mosaic: an earlier state, an act made there, and both branches kept (SP-300 AC5, AC-T18)", "[trunk][mosaic][capi][SP-300]") {
    Support s;
    const std::string id = ok(scrivi_mosaic_create(s.as(), "M")).getSubDoc("mosaic").getString("mosaicID");
    const auto note = [&](const std::string& t) {
        std::this_thread::sleep_for(std::chrono::milliseconds(3));   // event IDs order by the millisecond
        return act(s, id, R"({"op":"add","tiles":[{"kind":"note","x":0,"y":0,"text":)" + q(t) + "}]}").getSubDoc("mosaic");
    };
    const auto one = note("one"), two = note("two"), three = note("three");
    CHECK(body(ok(scrivi_mosaic_go_to(s.as(), id.c_str(), one.getString("eventID").c_str())).getSubDoc("mosaic")) == body(copyDoc(one)));
    const auto other = note("other");   // the fork
    reopen(s);
    auto states = ok(scrivi_mosaic_states(s.as(), id.c_str()));
    REQUIRE(states.arraySize("states") == 5);
    CHECK(states.arrayItem("states", 0).getString("eventID") == other.getString("eventID"));
    CHECK(states.arrayItem("states", 0).getBool("current"));
    CHECK(states.arrayItem("states", 1).getBool("otherBranch"));   // three
    CHECK(states.arrayItem("states", 2).getBool("otherBranch"));   // two
    CHECK_FALSE(states.arrayItem("states", 3).getBool("otherBranch"));
    CHECK(states.arrayItem("states", 4).getString("act") == "create");
    CHECK(states.arrayItem("states", 4).getString("at") == ok(scrivi_mosaic_list(s.as())).arrayItem("mosaics", 0).getString("createdAt"));
    // Across to the other branch's tip and back, exact, and still so after a reopen.
    CHECK(body(ok(scrivi_mosaic_go_to(s.as(), id.c_str(), three.getString("eventID").c_str())).getSubDoc("mosaic")) == body(copyDoc(three)));
    reopen(s);
    CHECK(get(s, id).getString("eventID") == three.getString("eventID"));
    CHECK(body(ok(scrivi_mosaic_undo(s.as(), id.c_str())).getSubDoc("mosaic")) == body(copyDoc(two)));
    CHECK(body(ok(scrivi_mosaic_go_to(s.as(), id.c_str(), other.getString("eventID").c_str())).getSubDoc("mosaic")) == body(copyDoc(other)));
    CHECK(failed(scrivi_mosaic_go_to(s.as(), id.c_str(), "evt_nope")));
}

TEST_CASE("Mosaic: many, deleted and restored with its History; a lost History keeps the state (SP-300 AC1)", "[trunk][mosaic][capi][SP-300]") {
    Support s;
    CHECK_FALSE(ok(scrivi_mosaic_list(s.as())).contains("mosaics"));
    const std::string one = ok(scrivi_mosaic_create(s.as(), "One")).getSubDoc("mosaic").getString("mosaicID");
    const std::string two = ok(scrivi_mosaic_create(s.as(), "")).getSubDoc("mosaic").getString("mosaicID");
    for (const auto& id : {one, two}) (void)act(s, id, R"({"op":"add","tiles":[)" + std::string(kPassage) + "]}");
    auto list = ok(scrivi_mosaic_list(s.as()));
    REQUIRE(list.arraySize("mosaics") == 2);
    CHECK(list.arrayItem("mosaics", 0).getInt64("tiles") == 1);

    (void)ok(scrivi_mosaic_delete(s.as(), two.c_str()));
    CHECK(ok(scrivi_mosaic_list(s.as())).arraySize("mosaics") == 1);
    CHECK(failed(scrivi_mosaic_get(s.as(), two.c_str())));
    CHECK(failed(scrivi_mosaic_apply(s.as(), two.c_str(), R"({"ops":[{"op":"rename","name":"x"}]})")));
    CHECK(failed(scrivi_mosaic_delete(s.as(), two.c_str())));
    (void)ok(scrivi_mosaic_restore(s.as(), two.c_str()));
    CHECK(get(s, two).getString("undo") == "add");

    (void)get(s, one);   // `two` is closed
    fs::remove_all(s.base / "Trunk.inkwynworld" / "history" / two);
    CHECK(get(s, two).arraySize("tiles") == 1);
}

TEST_CASE("Mosaic: what it refuses writes nothing (SP-300 Q2, AC6)", "[trunk][mosaic][capi][SP-300]") {
    Support s;
    const std::string id = ok(scrivi_mosaic_create(s.as(), "M")).getSubDoc("mosaic").getString("mosaicID");
    const auto t = act(s, id, R"({"op":"add","tiles":[)" + std::string(kPassage) + "]}").getStringArray("made").at(0);
    const auto before = get(s, id).dump();
    for (const std::string& bad : std::vector<std::string>{
             R"({"op":"note","id":)" + q(t) + R"(,"text":"rewritten"})",   // AC-T20: a passage's words
             std::string(R"({"op":"add","tiles":[{"kind":"passage","x":0,"y":0,"text":"no source"}]})"),
             std::string(R"({"op":"add","tiles":[{"kind":"note","text":"nowhere"}]})"),
             std::string(R"({"op":"add","tiles":[{"kind":"character","x":0,"y":0}]})"),
             R"({"op":"link","from":)" + q(t) + R"(,"to":)" + q(t) + "}",
             R"({"op":"order","ids":[)" + q(t) + "," + q(t) + "]}",
             R"({"op":"rename","name":"half"},{"op":"remove","ids":["tile_nope"]})",   // all or nothing
             std::string(R"({"op":"dance"})")}) {
        INFO(bad);
        CHECK(failed(scrivi_mosaic_apply(s.as(), id.c_str(), ("{\"ops\":[" + bad + "]}").c_str())));
    }
    CHECK(get(s, id).dump() == before);
    for (const char* bad : {"trunkEntry_x", "mosaic_../x", ""}) CHECK(failed(scrivi_mosaic_get(s.as(), bad)));
    CHECK(failed(scrivi_create_object(s.as(), "mosaic", "X", "x", "identity-001", "persona-001", "T", "")));
}

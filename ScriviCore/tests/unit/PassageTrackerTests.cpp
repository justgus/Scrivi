// SP-294 T-0901 (EP-065 Q5): the passage-identity spike's unit cases (tools/PassageTracker.hpp — not product code).
#include <catch2/catch_test_macros.hpp>
#include "PassageTracker.hpp"

using scrivi::history::Diff;
using scrivi::history::EventKind;
using scrivi::history::EventNode;
using scrivi::history::HistoryService;
using scrivi::spike::Fate;
using scrivi::spike::SceneState;
using scrivi::spike::Tracker;

namespace {

Diff change(std::size_t at, std::string removed, std::string inserted) {
    Diff d;
    d.offsetUtf8 = at;
    d.removed = std::move(removed);
    d.inserted = std::move(inserted);
    return d;
}

// The passages a scene's segments name, in order, with the text each piece holds.
std::vector<std::pair<std::string, std::string>> pieces(const Tracker& t, const SceneState& s) {
    std::vector<std::pair<std::string, std::string>> out;
    for (const auto& g : s.segs) out.emplace_back(t.origins[g.passage], s.text.substr(g.start, g.end - g.start));
    return out;
}

using Pieces = std::vector<std::pair<std::string, std::string>>;

}  // namespace

TEST_CASE("Spike: typing inside a passage splits it; a deletion through it cuts it; each keeps its writer (SP-294 Q6)",
          "[spike][SP-294]") {
    Tracker t;
    SceneState s;
    t.reset(s, "Hello world.", "root");
    REQUIRE(t.apply(s, change(5, "", " bright"), "e1"));
    CHECK(s.text == "Hello bright world.");
    CHECK(pieces(t, s) == Pieces{{"root", "Hello"}, {"e1", " bright"}, {"root", " world."}});

    SceneState typed = s;
    REQUIRE(t.apply(typed, change(9, "", "X"), "e2"));   // " bri|ght"
    CHECK(pieces(t, typed) == Pieces{{"root", "Hello"}, {"e1", " bri"}, {"e2", "X"}, {"e1", "ght"}, {"root", " world."}});
    CHECK(Tracker::covers(typed));

    SceneState cut = s;
    REQUIRE(t.apply(cut, change(9, "ght wo", ""), "e3"));
    CHECK(cut.text == "Hello brirld.");
    CHECK(pieces(t, cut) == Pieces{{"root", "Hello"}, {"e1", " bri"}, {"root", "rld."}});
    CHECK(Tracker::covers(cut));

    // An insertion exactly at a passage's edge leaves it whole, on either side.
    SceneState edge = s;
    REQUIRE(t.apply(edge, change(12, "", "!"), "e4"));
    CHECK(pieces(t, edge) == Pieces{{"root", "Hello"}, {"e1", " bright"}, {"e4", "!"}, {"root", " world."}});

    // A diff that does not match the text is refused and changes nothing.
    SceneState wrong = s;
    CHECK_FALSE(t.apply(wrong, change(0, "Jello", "J"), "bad"));
    CHECK(wrong.text == s.text);
}

TEST_CASE("Spike: Replace All's hunks, all in the old text; a cut and paste writes a NEW passage (SP-294 Q6)", "[spike][SP-294]") {
    Tracker t;
    SceneState s;
    t.reset(s, "a cat, a cat, a cat", "root");
    Diff all = change(2, "cat", "dog");
    all.more.push_back({.offsetUtf8 = 9, .removed = "cat", .inserted = "dog"});
    all.more.push_back({.offsetUtf8 = 16, .removed = "cat", .inserted = "doggo"});
    REQUIRE(t.apply(s, all, "r1"));
    CHECK(s.text == "a dog, a dog, a doggo");
    CHECK(pieces(t, s) == Pieces{{"root", "a "}, {"r1", "dog"}, {"root", ", a "}, {"r1", "dog"}, {"root", ", a "}, {"r1", "doggo"}});
    CHECK(Tracker::covers(s));

    // Cut "a dog, " from the front, paste it at the end: the pasted words are the paste's, not the original writer's.
    REQUIRE(t.apply(s, change(0, "a dog, ", ""), "cut"));
    REQUIRE(t.apply(s, change(s.text.size(), "", ", a dog"), "paste"));
    CHECK(s.text == "a dog, a doggo, a dog");
    CHECK(pieces(t, s).back() == std::pair<std::string, std::string>{"paste", ", a dog"});
}

TEST_CASE("Spike: the whole tree — two branches walked, every diff checked, fates on the current path (SP-294 Q6)",
          "[spike][SP-294]") {
    HistoryService h("sess", "2026-12-17T00:00:00Z");
    h.addLoadedFloor("s", "Hello world.");
    auto node = [&](const char* id, const char* parent, Diff d) {
        EventNode n;
        n.eventID = id;
        n.parentID = parent;
        n.kind = EventKind::Typing;
        n.sceneID = "s";
        n.diff = std::move(d);
        n.timestamp = "2026-12-17T00:00:01Z";
        n.sessionID = "sess";
        h.addLoadedNode(std::move(n));
    };
    node("e1", "evt_root", change(5, "", " bright"));
    node("e2", "e1", change(9, "", "X"));          // one branch: typing inside e1's passage
    node("e3", "e1", change(9, "ght wo", ""));     // the other (an undo, then a new edit): a deletion through it
    h.setPointers("evt_root", "e2", "sess");
    h.finalizeLoad();
    REQUIRE(h.nodes().size() == 4);

    Tracker t;
    const auto rep = t.run(h);
    CHECK(rep.events == 4);
    CHECK(rep.leaves == 2);
    CHECK(rep.badDiffs == 0);
    CHECK(rep.badCoverage == 0);
    // At e2: the floor's passage is split (around e1), e1's is split (around e2), e2's is whole; e3's is not on the path.
    CHECK(rep.atHead.at(Fate::split) == 2);
    CHECK(rep.atHead.at(Fate::whole) == 1);
    CHECK_FALSE(rep.atHead.contains(Fate::gone));
}

#pragma once
// [SP-295] T-0903 (Epic Q4, Q5): follows every passage — the bytes one event inserted — and every MATCH (a word, or a
// phrase) through each later edit of its scene, on every branch of the whole history, archived events included. The
// spike's tracker ([SP-294] T-0901, tools/PassageTracker.hpp) made product code, with matches added.
//
// A match is born where it is first found and dies at the event whose change touches it (its first or last byte, or the
// byte on either side); after each change the text between the surviving matches around it is searched again. So at
// every event the live matches are exactly what a fresh search of that event's text finds. A barrier that rewrites a
// scene, or a diff that does not fit the text (an archive written before [I-0424]), starts the scene over as one passage.
#include "history/HistoryService.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <string>
#include <unordered_map>
#include <vector>

namespace scrivi::trunk {

// What the Trunk reads of one event: ~5 KB less than a whole `EventNode` (its fifteen strings and six maps), so the
// Trunk keeps this copy and lets the loaded history go (SP-295's second pass).
struct TrunkEvent {
    history::EventKind kind = history::EventKind::Typing;
    std::string sceneID;
    history::Diff diff;
    std::vector<std::pair<std::string, std::string>> sceneTexts;   // a barrier's or structural op's rewritten scenes
    std::string timestamp;
};

// The whole history as a tree of indices, and each event's place in a depth-first order (its subtree is [tin, tout)).
struct TreeView {
    std::vector<std::string> ids;
    std::unordered_map<std::string, std::uint32_t> at;
    std::vector<std::int32_t> parent;
    std::vector<std::vector<std::uint32_t>> children;
    std::vector<std::uint32_t> tin, tout, byTin;   // byTin[t]: the event at depth-first position t
    std::uint32_t root = 0, current = 0;
    std::vector<TrunkEvent> events;
    std::map<std::string, std::string> floors;     // each scene's first text
    explicit TreeView(const history::HistoryService& h);
    // Adds the events of the OPEN history it lacks, numbered after its own, and takes its current event: the files are not
    // read again for an edit. False if a new event's parent is unknown here (a replaced history): load the files instead.
    bool addFrom(const history::HistoryService& live);

private:
    void add(const std::string& id, const history::EventNode& n);
    void order();
};

// A diff applied to a text, clamped as the core's own replay clamps it.
std::string applyDiffText(const std::string& old, const history::Diff& d);

// Where a byte was written: the event, which change of it (or, for a scene's start or rewrite, 0), and its place in what
// that change inserted.
struct PassageKey {
    std::uint32_t event = 0, hunk = 0, offset = 0;
    bool operator==(const PassageKey&) const = default;
};

struct Found {
    std::size_t start, end;   // bytes, in the scene's text
    std::uint32_t id;         // the matcher's own (a word's folded entry; a phrase's number)
    std::uint32_t id2 = 0;    // and a second (a word's exact entry, for Match Case)
};

// Finds the matches inside [from, to) of `text`. Context outside it may be read (a word's edge).
using Finder = std::function<void(const std::string& text, std::size_t from, std::size_t to, std::vector<Found>& out)>;

// The scenes' texts, passages and live matches at one event (copied at a fork).
struct ReplaySegment { std::uint32_t event, hunk, origin; std::size_t start, end; };   // origin: offset in what it inserted
struct ReplayLive { std::uint32_t match; std::size_t start, end; };
struct ReplayScene { std::string text; std::vector<ReplaySegment> segs; std::vector<ReplayLive> live; };
struct ReplayState { std::uint32_t at = 0; std::unordered_map<std::uint32_t, ReplayScene> scenes; };

struct ReplaySink {
    // A match is born: returns its number, which onDeath names.
    std::function<std::uint32_t(std::uint32_t scene, std::uint32_t event, const Found&, const PassageKey&)> onBirth;
    std::function<void(std::uint32_t match, std::uint32_t event)> onDeath;
};

class Replay {
public:
    Replay(const TreeView& tree, Finder finder, ReplaySink sink);
    // Scenes are numbered as they are met; only scenes `wanted` returns true for are followed (all, if empty).
    std::function<bool(const std::string& sceneID)> wanted;
    std::vector<std::string> scenes;   // scene number → ID
    std::uint32_t sceneNumber(const std::string& sceneID);

    // From the root: every event. `kept` (if given) gets the state at `keepAt`, for a later `continueFrom`.
    void runAll(std::uint32_t keepAt, ReplayState* kept);
    // From a saved state, into only the events `only` marks (the new ones below it; the old ones are already indexed).
    void continueFrom(ReplayState state, std::uint32_t keepAt, ReplayState* kept, const std::vector<bool>* only);

    std::size_t badDiffs = 0;   // diffs that did not fit their scene's text (each started the scene over)

private:
    const std::vector<bool>* only_ = nullptr;
    void walk(ReplayState state, bool includeStart, std::uint32_t keepAt, ReplayState* kept);
    void visit(std::uint32_t event, ReplayState& state);
    const TreeView& tree_;
    Finder find_;
    ReplaySink sink_;
    std::unordered_map<std::string, std::uint32_t> sceneAt_;
};

}  // namespace scrivi::trunk

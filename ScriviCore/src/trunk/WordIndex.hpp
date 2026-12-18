#pragma once
// [SP-295] T-0903 (Epic Q4, Q5; Sprint Q1, Q3): a work's word index — every word ever in its text, each with where it was
// written (its passage), when it appeared and the events that ended it — built by Replay from the whole history and kept
// in the package's `.scrivi-cache/trunk-index.bin` (derived: missing, stale or unreadable, it is built again).
#include "trunk/Replay.hpp"

#include <cstdint>
#include <deque>
#include <optional>
#include <span>
#include <string>
#include <unordered_map>
#include <vector>

namespace scrivi::trunk {

struct WordHit {
    std::uint32_t word = 0, exact = 0;   // the folded and the exact (NFC) entry
    std::uint32_t scene = 0, birth = 0;  // birth: an event, by the tree's number
    std::uint32_t start = 0, end = 0;    // bytes in the scene's text at its birth
    PassageKey passage;
};

// Lists of numbers by key, flat (one array and its offsets): no allocation per key.
struct FlatLists {
    std::vector<std::uint32_t> first, items;   // key k's items are [first[k], first[k + 1])
    std::span<const std::uint32_t> operator[](std::size_t k) const { return {items.data() + first[k], items.data() + first[k + 1]}; }
};

class WordIndex {
public:
    std::vector<std::string> words, exacts, scenes;
    // Deques: they grow by blocks, so a catch-up's few new words never double the whole (a vector kept ~half again idle).
    std::deque<WordHit> hits;
    std::deque<std::pair<std::uint32_t, std::uint32_t>> deaths;   // (hit, event)
    ReplayState head;            // the state at head.at, where a catch-up continues
    std::size_t badDiffs = 0;

    // Built in full from `tree` (event numbers are the tree's).
    static WordIndex build(const TreeView& tree);

    // Brings a loaded index up to `tree`: continues below its head when every new event is there and the head had no
    // descendants; otherwise builds again. `rebuilt` says which.
    static WordIndex catchUp(std::optional<WordIndex> loaded, const std::vector<std::string>& loadedEvents,
                             const TreeView& tree, bool& rebuilt, bool& changed);
    // The same tree, grown by `TreeView::addFrom`: the events from `firstNew` on are new, the rest numbered as before.
    static WordIndex extend(WordIndex index, const TreeView& tree, std::uint32_t firstNew, bool& rebuilt, bool& changed);

    // The file: event numbers are written as IDs (the tree's numbering is not stable from one load to the next).
    std::string serialize(const TreeView& tree) const;
    // nullopt if the bytes are not a whole index of this version and Unicode; `events` gets its event IDs.
    static std::optional<WordIndex> deserialize(const std::string& bytes, std::vector<std::string>& events);

    // Canonical text of the index (hits with their deaths, by IDs): equal for a caught-up index and a full rebuild.
    std::string canonical(const TreeView& tree) const;

    // Lookups, built on demand.
    FlatLists byWord, byExact;   // entry → hits
    FlatLists deathLists;        // hit → events
    std::span<const std::uint32_t> deathsOf(std::uint32_t hit) const { return deathLists[hit]; }
    void prepare();   // once per change
    bool prepared = false;
    std::unordered_map<std::string, std::uint32_t> wordAt, exactAt, sceneAt;

private:
    std::uint32_t intern(std::vector<std::string>& table, std::unordered_map<std::string, std::uint32_t>& at, std::string s);
    void run(const TreeView& tree, std::optional<ReplayState> from, const std::vector<bool>* only);
    static WordIndex continueBelowHead(WordIndex index, const TreeView& tree, const std::vector<std::uint32_t>& fresh,
                                       bool& rebuilt, bool& changed);
};

}  // namespace scrivi::trunk

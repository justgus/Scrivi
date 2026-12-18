#pragma once
// [SP-295] T-0903 (Epic Q4, Q5; Sprint Q1, Q3): a work's word index — every word ever in its text, each with where it was
// written (its passage), when it appeared and the events that ended it — built by Replay from the whole history and kept
// in the package's `.scrivi-cache/trunk-index.bin` (derived: missing, stale or unreadable, it is built again).
#include "trunk/Replay.hpp"

#include <cstdint>
#include <optional>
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

class WordIndex {
public:
    std::vector<std::string> words, exacts, scenes;
    std::vector<WordHit> hits;
    std::vector<std::pair<std::uint32_t, std::uint32_t>> deaths;   // (hit, event)
    ReplayState head;            // the state at head.at, where a catch-up continues
    std::size_t badDiffs = 0;

    // Built in full from `tree` (event numbers are the tree's).
    static WordIndex build(const history::HistoryService& h, const TreeView& tree);

    // Brings a loaded index up to `tree`: continues below its head when every new event is there and the head had no
    // descendants; otherwise builds again. `rebuilt` says which.
    static WordIndex catchUp(std::optional<WordIndex> loaded, const std::vector<std::string>& loadedEvents,
                             const history::HistoryService& h, const TreeView& tree, bool& rebuilt, bool& changed);

    // The file: event numbers are written as IDs (the tree's numbering is not stable from one load to the next).
    std::string serialize(const TreeView& tree) const;
    // nullopt if the bytes are not a whole index of this version and Unicode; `events` gets its event IDs.
    static std::optional<WordIndex> deserialize(const std::string& bytes, std::vector<std::string>& events);

    // Canonical text of the index (hits with their deaths, by IDs): equal for a caught-up index and a full rebuild.
    std::string canonical(const TreeView& tree) const;

    // Lookups, built on demand.
    std::vector<std::vector<std::uint32_t>> byWord, byExact;   // entry → hits
    std::vector<std::vector<std::uint32_t>> deathsOf;          // hit → events
    void prepare();   // once per change
    bool prepared = false;
    std::unordered_map<std::string, std::uint32_t> wordAt, exactAt, sceneAt;

private:
    std::uint32_t intern(std::vector<std::string>& table, std::unordered_map<std::string, std::uint32_t>& at, std::string s);
    void run(const history::HistoryService& h, const TreeView& tree, std::optional<ReplayState> from, const std::vector<bool>* only);
};

}  // namespace scrivi::trunk

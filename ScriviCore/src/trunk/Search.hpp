#pragma once
// [SP-295] T-0904 (Sprint Q5, Q6; AC-T09, AC-T10): a query over one work's whole history. A result is one passage — the
// event (and change) that wrote the matched text, and the place in it — with every event it survives in as its
// occurrences. Words come from the WordIndex; a phrase is followed through the history by its own Replay, over only the
// scenes where all its words ever were.
#include "trunk/Query.hpp"
#include "trunk/Unicode.hpp"
#include "trunk/WordIndex.hpp"

#include <map>
#include <optional>
#include <unordered_set>
#include <string>
#include <vector>

namespace scrivi::trunk {

struct SceneInfo { std::string title, chapterTitle; };   // as the manuscript has it now

struct SearchRequest {
    std::string query;
    bool matchCase = false;
    std::size_t offset = 0, limit = 50;
    bool goneOnly = false;   // [SP-296] Q2: only passages no longer in the work's current text (before paging and total)
    std::optional<std::unordered_set<std::string>> scenes;   // [SP-297] Q6: only passages in these scenes (before paging and total)
};

struct SearchResult {
    std::string sceneID, sceneTitle, chapterTitle;
    bool inManuscript = false;
    std::string passageEventID, writtenAt;
    std::uint32_t passageHunk = 0, passageOffset = 0;
    std::string shownAtEventID, shownAt;           // the event its text is shown at: where it first appeared
    std::size_t startUtf8 = 0, endUtf8 = 0;        // in the scene's text at that event
    std::string before, text, after;
    std::size_t occurrences = 0;                   // events it survives in
    std::string firstEventID, firstAt, lastEventID, lastAt;
    bool inCurrentText = false;
    std::vector<std::string> branches;             // each branch it survives on, by its root event
};

struct SearchOutcome {
    bool ok = false;
    QueryError error;
    std::size_t total = 0;
    std::vector<SearchResult> results;
};

// [SP-296] Q1(b): false only when the query cannot match a text whose words are `table` (folded, or exact for Match Case) —
// a word or phrase it needs is not there. NOT proves nothing, so it never rules a work out.
bool couldMatch(const QueryNode& q, const std::vector<std::string>& table,
                const std::unordered_map<std::string, std::uint32_t>& at, bool matchCase);

SearchOutcome search(const TreeView& tree, WordIndex& index,
                     const std::map<std::string, SceneInfo>& manuscript, const SearchRequest& request);

// The same grammar on loose texts (the Trunk World's entries): which of them match, and where the first match is.
struct TextMatch { std::size_t index, startUtf8, endUtf8; };
SearchOutcome searchTexts(const std::vector<std::string>& texts, const SearchRequest& request, std::vector<TextMatch>& matches);

// Phrases in [from, to) of `text`, leftmost first, not overlapping; each must begin and end at a word's edge where it
// begins or ends with a letter or digit. `keys` are phraseKey()s; Found::id is the key's number.
void findPhrases(const std::string& text, std::size_t from, std::size_t to, const std::vector<std::u32string>& keys,
                 bool matchCase, std::vector<Found>& out);

}  // namespace scrivi::trunk

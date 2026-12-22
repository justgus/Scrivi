#pragma once
// [SP-301] T-0926 (Q2, Q3, Q5; spec §6.6): follows a passage from the event it was taken at, through each later edit of its
// scenes, to one later event below it. Words changed or added INSIDE it belong to it; words added just before or after do not.
// Where a scene is rewritten whole (a split, a merge), its words are looked for in the rewritten scenes: found once, it goes on.

#include "history/HistoryService.hpp"

#include <map>
#include <set>
#include <string>
#include <vector>

namespace scrivi::trunk {

struct FollowSpan { std::string sceneID; std::size_t offset = 0, length = 0; };

struct Followed {
    enum class State { same, newer, gone, unresolved } state = State::same;
    std::string text;                 // newer: its words now (several scenes' joined by a blank line, as when admitted)
    std::string eventID;              // newer: the event that last changed it, and its spans there
    std::vector<FollowSpan> spans;
};

struct FollowAsk { std::string eventID; std::vector<FollowSpan> spans; };

// `to`: an event at or below every ask's. `present`: the scenes the work has now (empty: not asked, another branch) — a
// passage in none of them is gone. Every ask is answered from ONE walk of the history.
std::vector<Followed> follow(const history::HistoryService& h, const std::string& to, const std::vector<FollowAsk>& asks,
                             const std::set<std::string>& present);

}  // namespace scrivi::trunk

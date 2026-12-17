#pragma once
// EP-063 S4 (SP-264, T-0785): the Hall's device-local arrangement — rulings Q2–Q4, Q9, Q10, Q13, Q14.
//
// `<appSupportRoot>/hall.json`, schema scrivi.hall.v1: per pen-name tab, the order of its editions and Groups, and its Groups
// (named, members in order); the spacing; the tab last shown. Presentation only (R3): no edition is ever changed by it.
//
// A tab's state is changed only by ops; each returns the op that undoes it. A tab op's inverse is `restoreTab` with the tab as it
// was — the whole tab, so undoing a drag, a Group or an Organize puts back exactly what was there.

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <cstdint>
#include <functional>
#include <map>
#include <set>
#include <string>
#include <string_view>
#include <vector>

namespace scrivi::hall {

// What the arrangement needs to know of an edition: its ID, and what Organize… sorts by and Find… matches.
struct HallEdition {
    std::string id;
    std::string toldAt;                 // ISO 8601
    std::string title;
    std::string subtitle;
    std::vector<std::string> authors;   // credited names
    std::string form;                   // shortStory | novella | novel | ""
    int64_t words = -1;                 // -1: not counted (a kept PDF or EPUB)
    std::string workID;                 // SP-281 Q9: the work it is an edition of
};

// A tab as the editions make it: a pen name (or "uncredited") and the editions crediting it, newest Tell first.
struct HallTabInput {
    std::string id;
    std::string name;
    std::vector<HallEdition> editions;
};

struct HallGroup {
    std::string name;
    std::vector<std::string> members;   // edition IDs, in order; never fewer than two once normalized
    std::string featured;               // EP-064 S3 (SP-269 Q7): the member at the carousel's front; empty = the first
};

// SP-269 Q7: who is at the front once `featured` has left the Group — the member that took its place in order (the next, else the
// previous), found from the members `before`; empty if none remains.
std::string refeatured(const std::string& featured, const std::vector<std::string>& before, const std::vector<std::string>& after);

struct HallTabState {
    std::vector<std::string> items;            // edition IDs and group IDs, in grid order
    std::map<std::string, HallGroup> groups;   // by group ID
    // SP-281 Q10–Q12: how the tab was last organized. Any order but "manual" STANDS: a new edition lands in its place, and with
    // `groupEditions` joins its work's Group. A hand arrangement (reorder, group, add/remove, ungroup) turns it to "manual".
    std::string order = "manual";              // manual | told | title | form | length
    bool ascending = false;
    bool groupEditions = false;
};

struct HallState {
    std::string shownTab;
    // SP-294 Q2: editions withdrawn from the Hall's presentation (a work set aside in the Trunk). Device-local; the edition itself
    // never changes. A withdrawn edition is in no tab and found by no Find.
    std::set<std::string> withdrawn;
    std::string spacing = "balanced";          // compact | balanced | spacious
    std::map<std::string, HallTabState> tabs;  // by tab ID; a tab no longer shown keeps its state
};

Result<HallState> parseHall(std::string_view json);
std::string serializeHall(const HallState& state);

// Q4, Q13: fits each tab's state to its editions — an edition gone is forgotten, a Group of one becomes its member, a Group of
// none goes, an edition never arranged goes to the front (newest first). SP-281 Q12: then, with `groupEditions`, a new edition
// joins its work's Group (one made for it is named for its newest edition, so a read that does not save it names it the same),
// and a tab ordered by anything but "manual" is put back in that order.
void normalizeHall(HallState& state, const std::vector<HallTabInput>& tabs);

// Ops (field "op"); every tab op names its "tab":
//   reorder {item, index}   group {name, members:[editionID…] (≥2, top-level), groupID?}   addToGroup {group, edition, index?}
//   removeFromGroup {edition, index}   renameGroup {group, name}   ungroup {group}   organize {key: manual|told|title|form|length,
//   ascending, groupEditions?} (SP-281 Q9: each work's editions in one Group, newest first, before the order; Q11: manual keeps the
//   order; Q10: the tab remembers all three)   restoreTab {state:{items, groups:[{groupID, name, members, featured?}]}}   showTab {tab}   setSpacing {spacing}
//   setFeatured {group, edition} (SP-269 Q7: the carousel's front; a member of the Group)
//   withdraw {edition} / unwithdraw {edition} (SP-294 Q2; no tab: across every tab. withdraw's inverse also restores each tab's
//   arrangement exactly; a bare unwithdraw brings the edition back to the front)
//   batch {ops:[…]} (all or nothing; its inverse is the inverses in reverse order)
// `state` must be normalized; it is changed only on success. `newGroupID` names a Group the op does not.
Result<util::JsonDoc> applyHallOp(HallState& state, const util::JsonDoc& op, const std::vector<HallTabInput>& tabs,
                                  const std::function<std::string()>& newGroupID);

// {shownTab, spacing, tabs:[{id, name, order, ascending, groupEditions, items:[{editionID} | {groupID, name, members:[…]}]}]} —
// `state` normalized.
util::JsonDoc hallView(const HallState& state, const std::vector<HallTabInput>& tabs);

// Q10: the tab's editions matching every word of `query` (title, subtitle, credited names, form, year), ignoring case and
// accents — in grid order, a Group's members where the Group stands. An empty query matches nothing.
std::vector<std::string> hallFind(const HallTabInput& tab, const HallTabState& state, std::string_view query);

// Lower case, accents removed (Latin-1 and Latin Extended-A). shortcut: other scripts pass through unchanged; use ICU-style
// folding if the Hall's search must fold Greek, Cyrillic or ligatures.
std::string foldForSearch(std::string_view text);

}  // namespace scrivi::hall

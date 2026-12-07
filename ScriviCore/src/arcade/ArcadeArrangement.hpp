#pragma once
// EP-064 S2 (SP-268, T-0801): the Arcade's arrangement — rulings Q2–Q5, Q13.
//
// `<appSupportRoot>/arcade.json`, schema scrivi.arcade.v1, device-local (R3): the order of the arches and the spacing. An arch is a
// Collection (`collection_…`, exactly one each) or one work standing alone (`collected_…`, at most one each); the ID says which.
// A work in no Collection always has its own arch. Collections themselves (members, their order, History) are the World's (S1).
//
// One op may change both: `collection` carries any S1 Collection op. Whatever an op does, its inverse is one `batch` that undoes
// the Collection changes, then puts the arches back as they were — so one drag is one Undo, across both stores (Q4).

#include "arcade/ArcadeCollections.hpp"
#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <cstdint>
#include <functional>
#include <string>
#include <string_view>
#include <vector>

namespace scrivi::arcade {

// What the arrangement needs of a collected work: Organize…'s keys and Find…'s fields.
struct ArcadeWork {
    std::string id;
    std::string title;
    std::string subtitle;
    std::vector<std::string> contributors;   // names, in order
    std::string addedAt;                     // ISO 8601
    int64_t bytes = -1;                      // the original's size; -1 unknown
};

struct ArcadeState {
    std::vector<std::string> arches;   // Collection and work IDs, in order
    std::string spacing = "balanced";  // compact | balanced | spacious
};

Result<ArcadeState> parseArcade(std::string_view json);
std::string serializeArcade(const ArcadeState& state);

// Q3: fits the arches to what exists — a gone ID forgotten, a duplicate dropped; a Collection or a work with no arch (and, for a
// work, no Collection) goes to the front, newest first.
void normalizeArcade(ArcadeState& state, const Collections& collections, const std::vector<ArcadeWork>& works);

// Ops (field "op"):
//   place {arch, index}   standAlone {work, index?} (a work already standing alone moves)   unstand {work} (refused if that would
//   leave it in no arch)   organize {key: manual|title|author|added|size, ascending}   setSpacing {spacing}
//   restore {arches:[…], spacing?}   collection {collectionOp, index?} (index: where a Collection it makes goes)   batch {ops:[…]}
// A work a Collection op leaves in no arch gets its own where that Collection's arch stood. All or nothing: on failure neither
// `state` nor `collections` is changed. On success both are normalized and the inverse is returned; `createdCollection` names a
// Collection the op made.
Result<util::JsonDoc> applyArrangementOp(ArcadeState& state, Collections& collections, const util::JsonDoc& op,
                                         const std::vector<ArcadeWork>& works, const std::string& now,
                                         const std::function<std::string()>& newCollectionID, std::string* createdCollection = nullptr);

// {spacing, arches:[{collectionID, name, description, members, createdBy, createdAt} | {collectedID}]}
util::JsonDoc arrangementView(const ArcadeState& state, const Collections& collections);

// Q13: every occurrence matching every word of `query` (title, subtitle, contributors, or its Collection's name), folded as the
// Hall's, in arch order: {arch, work}; an empty Collection whose name matches is {arch, ""}. An empty query matches nothing.
struct ArcadeMatch {
    std::string arch;
    std::string work;
};
std::vector<ArcadeMatch> arcadeFind(const ArcadeState& state, const Collections& collections, const std::vector<ArcadeWork>& works,
                                    std::string_view query);

}  // namespace scrivi::arcade

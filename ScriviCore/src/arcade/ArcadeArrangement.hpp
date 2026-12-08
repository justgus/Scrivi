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
#include <map>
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
    std::string lastOpenedAt;                // ISO 8601; empty = never opened (SP-271 Q14)
};

struct ArcadeState {
    std::vector<std::string> arches;   // Collection and work IDs, in order
    std::string spacing = "balanced";  // compact | balanced | spacious
    std::map<std::string, std::string> featured;   // EP-064 S3 (SP-269 Q7): Collection → the work at its carousel's front
};

Result<ArcadeState> parseArcade(std::string_view json);
std::string serializeArcade(const ArcadeState& state);

// Q3: fits the arches to what exists — a gone ID forgotten, a duplicate dropped; a Collection or a work with no arch (and, for a
// work, no Collection) goes to the front, newest first. A featured work no longer in its Collection is forgotten (the first is shown).
void normalizeArcade(ArcadeState& state, const Collections& collections, const std::vector<ArcadeWork>& works);

// Ops (field "op"):
//   place {arch, index}   standAlone {work, index?} (a work already standing alone moves)   unstand {work} (refused if that would
//   leave it in no arch)   organize {key: manual|title|author|added|size, ascending}   setSpacing {spacing}
//   restore {arches:[…], spacing?, featured?:{collectionID: workID}}   collection {collectionOp, index?} (index: where a Collection
//   it makes goes)   setFeatured {collection, work} (SP-269 Q7)   batch {ops:[…]}
// A featured work a Collection op takes out of its Collection gives the front to the member that took its place (the next, else the
// previous), and the inverse puts the front back as it was (SP-269 Q8).
// A work a Collection op leaves in no arch gets its own where that Collection's arch stood. All or nothing: on failure neither
// `state` nor `collections` is changed. On success both are normalized and the inverse is returned; `createdCollection` names a
// Collection the op made.
Result<util::JsonDoc> applyArrangementOp(ArcadeState& state, Collections& collections, const util::JsonDoc& op,
                                         const std::vector<ArcadeWork>& works, const std::string& now,
                                         const std::function<std::string()>& newCollectionID, std::string* createdCollection = nullptr);

// {spacing, featured:{collectionID: workID}, arches:[{collectionID, name, description, members, createdBy, createdAt} | {collectedID}]}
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

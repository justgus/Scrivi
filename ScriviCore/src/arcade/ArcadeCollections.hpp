#pragma once
// EP-064 S1 (SP-267, T-0799): Collections — rulings Q10 (and Q9's memberships).
//
// A Collection is a World object (`collections/<id>.json`): a name, a description, its members (collected-work IDs, in order,
// never copies) and who made it. It changes only by ops, each returning the op that undoes it; a refused op changes nothing.
// Pure: the caller loads, saves and writes History.

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <functional>
#include <map>
#include <set>
#include <string>
#include <vector>

namespace scrivi::arcade {

struct Collection {
    std::string id;            // collection_…
    std::string name;
    std::string description;
    std::vector<std::string> members;
    std::string createdBy;     // the identity in use when it was made ("" if none was given)
    std::string createdAt;     // ISO 8601
    std::string provenance;    // SP-270 Q8: an imported Collection's {package, exportedAt, importedAt, originalID}, as JSON; "" if none
};

using Collections = std::map<std::string, Collection>;   // by ID

// Ops (field "op"):
//   create {name, description?, members?:[…], collectionID?, createdBy?}   rename {collection, name}
//   describe {collection, description}   add {collection, work, index?}   removeMember {collection, work}
//   reorder {collection, work, index}   move {from, to, work, index?}   copy {to, work, index?}   delete {collection}
//   restore {state:{collectionID, name, description, members, createdBy, createdAt}}   batch {ops:[…]} (all or nothing)
// `works`: the collected works that exist; a member must be one. `now` stamps a new Collection; `newID` names one when the
// op does not. On success `state` is changed and the inverse op is returned; on failure `state` is untouched.
Result<util::JsonDoc> applyCollectionOp(Collections& state, const util::JsonDoc& op, const std::set<std::string>& works,
                                        const std::string& now, const std::function<std::string()>& newID);

// {collectionID, name, description, members, createdBy, createdAt}
util::JsonDoc collectionView(const Collection& c);
Collection collectionFrom(const util::JsonDoc& view);

// What changed between two states of one Collection, as History's `changes` ({field: {before?, after?}}); empty: nothing.
util::JsonDoc collectionChanges(const Collection* before, const Collection* after);

}  // namespace scrivi::arcade

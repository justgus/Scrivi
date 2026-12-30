#pragma once
// EP-061 S1 (SP-245, T-0707): the Keep's device-local arrangement — rulings R3, Q1, Q2.
//
// `<appSupportRoot>/keep.json`, schema scrivi.keep.v1: which works are on this device's Keep, where (logical Keep units,
// KeepTunables kSurface*), their stacking order and scale, the Shelf's side and its order (front first). A Folio's form,
// bar and artwork are NOT here — they travel in the project (R3).
//
// Every change is an OP; applying one returns the op that undoes it (Q2), so the app's undo stack holds inverses and one
// gesture is one op (a `batch` when it changes several things). An op that is refused changes nothing — a batch included.

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <cstdint>
#include <string>
#include <vector>

namespace scrivi::keep {

struct KeepWork {
    std::string id;         // SP-314: which VERSION of the work this is, for as long as it is held: "<projectID>~<from its first path>"
    std::string projectID;
    std::string lastPath;   // a hint: Apple resolves the project through its bookmark
    double x = 0, y = 0;
    double scale = 1.0;
    int64_t z = 0;          // higher is nearer the front
    std::string shelvedAt;  // SP-249 Q11: when it was last shelved (ISO 8601 UTC); empty when it is not on the Shelf
    std::string setAsideAt; // SP-294 Q1: when it was set aside (the Trunk\'s list only)
};

struct KeepState {
    std::string shelfSide = "right";
    std::vector<KeepWork> works;      // in the Keep, shelved or not: one version of a work at most
    std::vector<KeepWork> trunk;      // SP-314: set aside in the Trunk: any number of versions of the same work
    std::vector<std::string> shelf;   // the shelved works' projectIDs, front (most recently shelved) first
};

Result<KeepState> parseKeep(std::string_view json);
std::string serializeKeep(const KeepState& state);
util::JsonDoc keepJson(const KeepState& state);

// Ops (field "op"):
//   admit {projectID, lastPath, x, y, scale?, z?, shelfIndex?}   remove {projectID}      setPath {projectID, lastPath}
//   move {projectID, x, y}   scale {projectID, scale}   restack {projectID, z}
//   shelve {projectID, index?, shelvedAt?}   unshelve {projectID}   reorderShelf {projectID, index}   setShelfSide {side}
//   (admit's shelfIndex and shelve take shelvedAt? — an inverse restores it; otherwise `now`)
//   setAside {projectID, setAsideAt?}  (from the surface or the Shelf; leaves shelf[])
//   resume {projectID, x?, y?, shelfIndex?, shelvedAt?}  (to the surface, at x/y if given; setAside's inverse uses shelfIndex
//   to return a work to its Shelf slot)   — SP-294 Q1; admit takes setAsideAt? so remove's inverse restores it
//   batch {ops:[…]}  (all or nothing; its inverse is the inverses in reverse order)
// Returns the inverse op; `state` is changed only on success.
Result<util::JsonDoc> applyKeepOp(KeepState& state, const util::JsonDoc& op, const std::string& now);

}  // namespace scrivi::keep

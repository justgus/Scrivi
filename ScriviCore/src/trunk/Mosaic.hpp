#pragma once
// [SP-300] T-0921 (EP-065 Q10; Sprint Q1–Q4, Q8–Q10; spec §6.6): what a Mosaic holds and what an act may do to it. A Mosaic is
// tiles (passages, works, the writer's notes) laid out freely, links between them, and an optional order — three separate
// parts: no act on one changes another, except that a removed tile takes its links and its place in the order with it.
// Pure: the endpoints (scrivi_mosaic_*) keep the state in the Trunk World and its History.

#include "util/Json.hpp"

#include <functional>
#include <string>
#include <vector>

namespace scrivi::trunk {

struct MosaicEdit {
    util::JsonDoc state;            // the whole new state
    std::string act;                // its first op's name: what the History calls the change
    std::vector<std::string> made;  // the ids of the tiles and links it made, in order
};

// `state` with `ops` ({ops:[…]}, see scrivi.h) applied in order, all or nothing. `mint(prefix)` makes a new id.
Result<MosaicEdit> applyMosaicOps(const util::JsonDoc& state, const util::JsonDoc& ops,
                                  const std::function<std::string(const char*)>& mint);

// An empty Mosaic of that name.
util::JsonDoc emptyMosaic(const std::string& name);

}  // namespace scrivi::trunk

#pragma once
// EP-061 S1 (SP-245, T-0711): Organize… — K22.7–K22.8, K24, ruling Q9.
//
// An organic compact arrangement from the works' ACTUAL sizes: rows packed left to right and centred, each Folio nudged by
// a small seeded offset so it reads as arranged by hand, not a grid. When the rows do not fit the surface they are drawn
// closer, so Folios OVERLAP rather than shrink or leave for the Shelf. Deterministic for the same input. Pure: no I/O.

#include "util/Json.hpp"

namespace scrivi::keep {

// Input {surface?:{width,height}, order, descending?, group, spacing, works:[{projectID, width, height, title?,
// lastModified?, created?, extent?, form?, penName?}]}.
//   order: "none" (as given) | "title" | "lastModified" | "created" | "extent"
//   group: "none" | "form" | "penName"          spacing: "compact" | "balanced" | "spacious"
// Output {positions:[{projectID, x, y}] (top-left, in Keep units), overlapped}. Refuses an unknown option or a work with
// no projectID, a repeated one, or a size that is not positive.
Result<util::JsonDoc> organize(const util::JsonDoc& input);

// SP-246 Q11: room for a newly admitted work. It goes at the centre of the surface; each work it overlaps is JOSTLED
// directly away from it by the distance that clears it, but never more than kAdmissionJostle of the newcomer's size, and
// kept inside the surface where it already was. Overlap may remain (it is allowed). Only works the newcomer overlaps move —
// no chain reactions (K22.6). Deterministic; pure.
// Input {surface?:{width,height}, works:[{projectID, x, y, width, height}], incoming:{projectID, width, height}}.
// Output {position:{x, y}, moves:[{projectID, x, y}]} (top-left, Keep units). Refuses a bad size or a repeated projectID.
Result<util::JsonDoc> makeRoom(const util::JsonDoc& input);

}  // namespace scrivi::keep

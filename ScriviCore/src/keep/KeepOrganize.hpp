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

}  // namespace scrivi::keep

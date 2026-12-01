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

// EP-066 SP-255 Q1 (Epic Q2): RUMMAGING's push, moved here from the Mac's KeepModel so the platforms cannot drift. A shake
// while dragging (detected by the app — it is input) pushes each work the dragged one overlaps directly away from the dragged
// work's centre by a quarter of that work's own SHORTER side (a work dead-centre under it goes right) — SP-248 Q5: X and Y,
// never Z. Each pushed work keeps a quarter of its shorter side on the surface (the drag's soft bounds, K22.1). Pure.
// Input {surface?:{width,height}, dragged:{projectID, x, y, width, height}, works:[{projectID, x, y, width, height}]}.
// Output {moves:[{projectID, x, y}]} — OMITTED when nothing is overlapped. The dragged work in `works` is ignored.
Result<util::JsonDoc> rummage(const util::JsonDoc& input);

}  // namespace scrivi::keep

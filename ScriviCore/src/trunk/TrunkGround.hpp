#pragma once
// [SP-296] T-0906 (EP-065 Q12, Sprint Q7; spec §6.4 T07): the Trunk's Ground — flat, inscribed polygons (chamfered rectangles,
// triangles, pentagons and articulated derivatives), on the Keep's Ground pattern (keep/KeepGround.hpp): seeded, nonsemantic
// (nothing stands for a work), every primitive carrying its own motion for the app to play against time. No Weave.
//
// Coordinates: x and y as fractions of the surface; a primitive's `points` around its centre, and `r`, in fractions of the
// surface's SHORTER side (a pentagon stays regular on any window). Integer seeding only (keep/Seed.hpp). Pure: no I/O.

#include "util/Json.hpp"

namespace scrivi::trunk {

// Input {seed: string (the Trunk World's ID; any fixed text before it exists), complexity?: "simple" | "balanced" | "rich"}.
// Output {primitives:[{kind: chamfered | triangle | pentagon, x, y, r (circumradius), points:[x0, y0, …] (the outline, closed,
// at angle 0), angle (radians, its orientation at rest), width, open?:[side…] (sides left undrawn: a broken outline),
// inset?: ratio (a smaller concentric copy inside it), drift:{dx, dy, period, phase}, rotation (radians a second), breathe:{amp,
// period, phase}}], links?:[{from, to, width}]}, back to front. Side i runs from point i to point i + 1.
Result<util::JsonDoc> ground(const util::JsonDoc& input);

}  // namespace scrivi::trunk

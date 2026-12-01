#pragma once
// EP-061 S6a (SP-252, T-0734): the Keep's Ground — K19, AC-K05/K06, rulings Q2–Q6, Q11.
//
// A flat, inscribed composition of circular primitives, seeded ONLY by which works are presented on the Keep (never the Shelf,
// never their order or positions): the same membership gives the same base on every device and platform (AC-K05). The empty
// Keep has its own, richer base (Q6). Nothing here stands for a work — no circle per Folio, no anchor (K19.3) — and nothing is
// per-frame: each primitive carries its motion (drift, rotation, breathing) as ranges and phases the app plays against time (Q2).
//
// Coordinates: x and y as fractions of the surface; radii and lengths as fractions of its SHORTER side, so a circle stays a
// circle on any window shape (K19.5, AC-K07). Integer seeding only (keep/Seed.hpp). Pure: no I/O.

#include "util/Json.hpp"

namespace scrivi::keep {

// Input {membership:[projectID…] (order ignored; repeats ignored), complexity?: "simple" | "balanced" | "rich" (default balanced)}.
// Output {empty, primitives:[{kind, x, y, r, width, …kind's own fields, drift:{dx, dy, period, phase}, rotation, breathe:{amp,
// period, phase}}], links?:[{from, to, width}]}, back to front. Kinds: circle · segmented {gaps:[{start, sweep}…]} · interrupted
// {start, sweep} · eccentric {r2, ox, oy} · arc {start, sweep} · satellite {angle, r2} · orbit {angle, bead} · radial {marks:
// [angle…], inner, outer}; a ring may carry innerArcs {ratio, arcs:[{start, sweep}…]} — the dashed inner ring — and, outside it,
// ticks {start, count, step, from, to} (a short run of radial marks) and outerArc {radius, start, sweep}; all turn with the ring.
// A link joins two primitives' centres by index (nonsemantic) and so follows their drift. Angles in
// radians, clockwise from 3 o'clock; rotation in radians a second; periods in seconds.
Result<util::JsonDoc> ground(const util::JsonDoc& input);

}  // namespace scrivi::keep

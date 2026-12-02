#pragma once
// EP-061 S6b (SP-253, T-0737): the Keep's Weave — K20, AC-K08, rulings Q1, Q2, Q4, Q5.
//
// An elevated, nonsemantic network of threads, seeded ONLY by which works are presented on the Keep (never the Shelf, never their
// order or positions), in its own seed domain ("keep.weave"), apart from the Ground's and the artwork's. Paths walk a coarse
// lattice in orthogonal and 45° runs, with an occasional rounded turn; most are closed loops; some branch off a loop and end
// (termini), run off the edge, or bridge to another loop. A NODE is only where paths actually join (a spur's end on a loop) —
// never a mere crossing; the app finds the crossings and their over/under order. Density is set by the setting, never by the
// count of works; the empty Keep has its own, fuller profile. Pure: no I/O.

#include "util/Json.hpp"

namespace scrivi::keep {

// Input {membership:[projectID…] (order and repeats ignored), density?: "sparse" | "normal" | "dense" (default normal)}.
// Output {empty, paths:[{points:[x0, y0, x1, y1, …], closed, kind: "loop" | "terminus" | "offscreen" | "bridge"}],
// nodes:[{x, y, paths:[index…]}], motion:[{ax, ay, kx, ky, period, phase}]}.
// x and y are fractions of a SQUARE whose side is the surface's LONGER side, centred on it — so a 45° run stays 45° on any window
// shape (the shorter side shows the middle of it); a path that runs off goes up to one lattice cell (1/8) beyond. `motion` is a
// slow displacement field the app plays against time — d(p, t) = Σ (ax, ay)·sin(kx·x + ky·y + 2πt/period + phase) — so points
// at the same place move together: a node stays joined, and the whole Weave sways within a tether of ≤ 1.2 % (Q4).
Result<util::JsonDoc> weave(const util::JsonDoc& input);

// EP-066 S5b (SP-259, T-0762, Epic Q2): the Weave's crossings and their over/under ORDER — moved here from the Mac's Swift so every
// platform draws the over-under the user signed off (K20, SP-252 Q7) from one place.
// Input {threads:[{points:[x0, y0, …], closed}], nodes?:[x0, y0, …], base?:[crossing…]} in any one unit (the caller's points).
// Output {crossings:[{x, y, upper, lower, upperDirection:[dx, dy], lowerDirection:[dx, dy], along}]} — `upper`/`lower` thread
// indices; `along` the crossing's place on the lower-numbered of its two threads (segment index + fraction).
// The order: along each thread in turn, crossings alternate over and under, keeping any order an earlier thread set. With `base`
// (the crossings of the Weave AT REST) a moving crossing keeps the order of the base crossing it came from, matched by SEQUENCE
// along the thread (rotated on a loop, the rotation that moves them least) — never by nearness; one with no counterpart is ordered
// afresh. A crossing within 1 unit of a node is a join, not a crossing: dropped after ordering. Pure, no I/O.
Result<util::JsonDoc> weaveCrossings(const util::JsonDoc& input);

}  // namespace scrivi::keep

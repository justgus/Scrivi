#pragma once
// EP-063 S5a (SP-265, T-0789): Yggdrasil — a pen name's tree and the season it is in (H13.1–H13.4, H13.9–H13.14; AC-H08, AC-H09).
//
// Made here so every platform draws the same tree (Epic I-Q10). Pure: no I/O, integer seeding only (keep/Seed.hpp).
//
// THE TREE — tree {penNameID (1–256 chars), detail?: "simple" | "balanced" (default) | "rich"} →
//   {version, penNameID, detail, bounds:{minX, minY, maxX, maxY}, limbs:[…], sites:{…}}.
// Seeded only by the pen-name ID (Q3): a rename keeps the tree; editions, counts and words never enter it. Every limb draws
// from its own seed, derived from its place in the hierarchy, so a finer detail ADDS twigs, leaves and bark marks and never
// moves the roots, the trunk or the major branches (levels 0–2) (Q4).
//
// Geometry (y grows DOWN, the screen's way). The trunk's foot is at (0, 0) and the tree grows toward −y; units are arbitrary —
// `bounds` holds every limb and leaf at rest, roots included, so a renderer aspect-fits it whole (AC-H08).
// A limb: {parent (−1 = the trunk's foot), at (0–1 along the parent), angle (radians, turned from the parent's tangent at `at`
// — from straight up when parent is −1; positive turns clockwise on screen), length, width (at its base), tip (its width at the
// tip, as a fraction of `width`), curve, level (0 = trunk; roots are 1, their forks 2 …), root (bool), phase, flex, bark:[0–1…]}.
// In a limb's own frame (its base at the origin, pointing up): point(u) = (curve·length·u², −length·u), 0 ≤ u ≤ 1, and the
// tangent there is turned atan(2·curve·u) from up. A child's frame is its parent's, moved to point(at) and turned by
// atan(2·curve·at) + angle. `bark` are the limb's grain lines, as offsets across its width. `phase` and `flex` are for the
// breeze (S5b). Parents come before their children.
// Sites — each leaf, with what it may carry — as parallel arrays: limb, at, angle (from the limb's tangent), size, shade (0–1,
// its own green), hue (0–1, its own autumn colour), emerge, turn, drop, blossom (its thresholds, all strictly inside 0–1).
//
// THE SEASON — season {date: "YYYY-MM-DD" or "YYYY-MM-DDTHH:MM[:SS]" (the device's local time), hemisphere?: "northern"
// (default) | "southern"} → {position (0–1 through the calendar year, 1 January 00:00 = 0, leap years their own length),
// month (0–12, the botanical month: Northern's calendar, Southern's half a year on), bud, leafOut, blossom, turn, fall
// (channels, 0–1)}. Its only inputs are the date and the hemisphere — never anything the writer did (AC-H09).
//
// HOW A SITE READS THE SEASON (normative — every renderer does exactly this):
//   a leaf is out        iff emerge < leafOut and fall < drop;   grown = min(1, 0.45 + (leafOut − emerge)·5)
//   a bud shows          iff emerge < bud and emerge ≥ leafOut
//   a blossom is open    iff blossom < blossom-channel
//   the leaf has turned  clamp((turn-channel − turn) / 0.25, 0, 1)   (0 = its own green, 1 = its own autumn hue)
// So each leaf comes, turns and falls on its own day, and nothing visible jumps at the turn of the year: the channels reset
// only while no leaf is out.
//
// HOW THE WOOD IS DRAWN (Apple's `TreeRenderer`, Inkwyn/Views/HallTree.swift, is the reference; signed off 2026-12-05): one wood,
// one colour, composited as one layer, no straight line. Each limb grows out of its parent as a STRAND — a tapering curve that
// starts inside the parent, running along it, and bends into the limb's base — so the trunk becomes its branches; each root
// begins 0.45 of the trunk's flared foot out on its own side and its strand runs DOWN out of the trunk, so the trunk becomes its
// roots. Limbs are rounded at both ends and never wider than their parent where they leave it; grain runs on through strands.
//
// HOW THE TREE MOVES (EP-063 S5b, SP-266 — the renderer owns motion, Epic I-Q10; Apple's `TreeMotion` and `Breeze` in
// Inkwyn/Views/HallTree.swift are the reference). Behaviour, not numbers — every renderer does this:
//   - Two clocks, never mixed: the season (above) from the date; the breeze from elapsed VISIBLE time. Nothing is simulated while
//     the tree cannot be seen, and nothing about motion is stored.
//   - The breeze is intermittent: gusts with their own direction, strength and length, then stillness, in which nothing is
//     redrawn. A gust rises and dies away with no rebound, and crosses the crown from its upwind side. Winter: rare, brief
//     shivers of the bare twigs.
//   - A gust adds to each limb's turn in proportion to its `flex` (and its `phase` varies it); that turn is applied in the frame
//     walk, so a branch carries every child, twig, leaf and blossom. The roots and the trunk never move.
//   - Each leaf flutters on its own, in a gust and as an awakening passes; never in stillness.
//   - A LOOSE leaf is one out today and gone tomorrow (`fall` a day ahead ≥ its `drop`); a share of them let go of their own
//     sites in a gust, each at its own moment, fall drifting and tumbling to the roots' line inside `bounds`, and are not drawn
//     again on that showing. A blossom closing by tomorrow sheds its petals the same way.
//   - A Tell's awakening rises as light: the roots' tips first, then the main roots, the trunk, the branches by level, the sites;
//     then rest. By season: blossoms brighten (a few single petals loosen), leaves flutter, loose leaves let go, bare twigs
//     shiver. Nothing about the tree is different afterwards.
//   - Rest stops the breeze, never the calendar or an awakening; Reduce Motion stops all motion and shows the season's state.

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

namespace scrivi::hall {

Result<util::JsonDoc> tree(const util::JsonDoc& input);
Result<util::JsonDoc> season(const util::JsonDoc& input);

}  // namespace scrivi::hall

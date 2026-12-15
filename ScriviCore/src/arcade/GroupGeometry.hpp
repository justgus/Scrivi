#pragma once

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

// EP-069 S3 (SP-286, T-0868): the Group presenter's geometry — what every platform must agree on (Epic Q4, SP-286 Q1).
// The Arcade's arches and the Hall's open Groups: a Group's covers side by side while they fit, overlapping evenly past that
// (the FIRST in front), and a radial carousel once overlap would leave less than `kOnset` of each cover showing — back to a line
// only above `kRelease` (hysteresis, SP-269 Q4). Moved from the Mac's `GroupGeometry` (GroupPresenter.swift, SP-269 TU-20).
// The ring's DRAWING (angle per cover, lift, scale, opacity) stays with each platform's drawing. Pure, no I/O.
//
// Input  {widths:[w…] (each ≥ 0), gap ≥ 0, maxWidth ≥ 0, rotation?: the front's index, unwrapped (turning is continuous)}.
// Output {width, step? (absent while side by side), exposed, carouselFromLine, carouselFromCarousel, lineXs:[x…], radius,
//         and with rotation: front (the front cover's index) and offsets:[k…] (each cover's place round the ring from the
//         front, in (−n/2, n/2])}.
namespace scrivi::arcade {

inline constexpr double kGroupOnset = 0.30;     // a carousel when overlap would show less than this share of each cover…
inline constexpr double kGroupRelease = 0.38;   // …and a line again only above this one

Result<util::JsonDoc> groupGeometry(const util::JsonDoc& input);

}  // namespace scrivi::arcade

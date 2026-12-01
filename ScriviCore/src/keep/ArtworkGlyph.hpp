#pragma once
// EP-061 S5a (SP-250, T-0729): the Folio's generated character and its colour.
//
// A character that RESEMBLES Chinese characters / kanji without being one (SP-250 Q2): brush strokes (horizontal, vertical,
// falling, dot, rise, turns, hooks) built into components, set in CJK's own layouts (left–right, top–bottom, three-part,
// enclosures), on a unit square (y down). Strokes are emitted IN STROKE ORDER — the drawn-in appearance replays them (SP-251).
// The colour is the one farthest (OKLab) from the colours to avoid — the works on this device's Keep and Shelf (R2-Q3).
//
// Deterministic for (seed, version): integer SplitMix64 only, coordinates rounded to 4 decimals, so every platform draws
// the same character. A committed character is stored with its strokes (T-0728), so a later version never changes it (Q10).

#include "util/Json.hpp"

#include <string>
#include <vector>

namespace scrivi::keep {

inline constexpr int kGlyphGeneratorVersion = 1;

// `style` (SP-250 studies): "kanji" — denser, radical-led; "rune" — straight staves and twigs; anything else — the first study's mix.
// {version, seed, style, layout, strokes:[{kind, path:[x,y,w,…], outline:[x,y,…]}], colour:{field, ink, l, c, h}}
// `path` is the brush's centre line with its width at each point; `outline` is the filled brush shape. Unit square, y down.
util::JsonDoc generateGlyph(const std::string& seed, const std::vector<std::string>& avoidColours, const std::string& style = "");

}  // namespace scrivi::keep

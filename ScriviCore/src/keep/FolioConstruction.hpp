#pragma once
// EP-061 S1 (SP-245, T-0710): how a Folio is built from its words — K21.1–K21.15, rulings Q6–Q8.
//
// A Folio is a logical grid (Q7 / SP-247 Q13: 48 × 72 cells at maturity). Its envelope grows from 48 × 32 (landscape 3:2) to 48 × 72
// (portrait 2:3) as its words go from 0 to the bar; cells fill in a fixed, seeded order biased top to bottom, so the LOWER
// edge is the ragged frontier and shrinking removes cells in exactly the reverse order (shredding). The order is a function
// of the work's identity alone, so the same words give the same Folio on every run and platform (K21.10).
// Q6: the form's V notches are cut into the TOP edge — short story 2 (at ⅓, ⅔), novella 1 (centre), novel 0.
// Q8: past the bar, each further volume holds one more bar. SP-247 Q12/Q13: further volumes stand BEHIND the primary, in the
// work's own form (no anticipatory notch — a suggestion is shown apart), growing one at a time, at most kMaxBehindVolumes.
// Pure: no I/O.

#include "util/Json.hpp"

#include <cstdint>
#include <string>
#include <string_view>
#include <vector>

namespace scrivi::keep {

// The notch centres (in cells from the left edge) for a form; empty for a novel.
std::vector<int> notchCentres(std::string_view form);
// One volume's rows, top first: '#' filled, '.' inside the envelope and empty, ' ' cut away by a notch.
// `wordsInVolume` is clamped to [0, bar].
std::vector<std::string> volumeRows(std::string_view projectID, int volumeIndex, std::string_view notchForm,
                                    std::uint64_t wordsInVolume, std::uint64_t bar);

// The whole construction: {grid, form, wordCount, bar, volumeCount, retiredCount, primary, growing?}; each volume
// {index, complete, envelopeHeight, filledCells, usableCells, notches:[{centre, depth}], rows (omitted when complete)}.
util::JsonDoc folioConstruction(std::string_view projectID, std::string_view form, std::uint64_t words, std::uint64_t bar);

}  // namespace scrivi::keep

#pragma once
// [SP-297] T-0912 (EP-065 Q8; Sprint Q1–Q4, Q6, Q7; spec §6.3, AC-T11): the Scriptorium's Discovery arrangement. What rests
// in the Trunk is ordered so that neighbours belong together — by the World objects their scenes are tied to (identity, never
// names), by the words they share (weighted by rarity), and by chance (a seed; Recompose… draws a new one). Presentation
// only: nothing is read or written. Integer seeding (keep/Seed.hpp), so every platform draws the same order.

#include "util/Json.hpp"

namespace scrivi::trunk {

// Input {objects:[{id, objects?:[World object ID…], words?:{word: count} (a work's, from trunk_work_profile), text? (an
// entry's, tokenized here)}], weights?:{relational, lexical, chance} (≥ 0; default 50 / 30 / 20), seed: string,
// criteria?:[World object ID…], related?: id}.
// Output {order:[id…]}:
//   criteria — only the objects tied to EVERY criterion (Q6), then arranged as below;
//   related  — that object first, then only those sharing a World object with it, most related first (Q7);
//   otherwise a chain (Q4a): it starts where the seed says and always steps to the most related object left. Each influence
//   is scaled to [0, 1] across the pairs before the weights mix them, so a word everything shares moves nothing. All weights
//   0: the input order.
Result<util::JsonDoc> discover(const util::JsonDoc& input);

}  // namespace scrivi::trunk

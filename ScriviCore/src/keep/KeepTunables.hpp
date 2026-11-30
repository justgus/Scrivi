#pragma once
// EP-061 S1 (SP-245): the Keep's numbers. The ones Revision 0.4 approves (docs/Inkwyn_Revision_0.4/registers/
// Developer_Tunables.md §1) are marked APPROVED; the rest are SP-245's ruled defaults (Q1, Q6, Q7, Q9) — developer
// tunables, not writer settings.

#include <cstddef>
#include <string_view>

namespace scrivi::keep {

// Literary forms, as stored in project.json `literary.form`.
inline constexpr std::string_view kShortStory = "shortStory";
inline constexpr std::string_view kNovella    = "novella";
inline constexpr std::string_view kNovel      = "novel";

// APPROVED (K21.4–K21.9): default maturity targets ("the bar") and the application's reclassification suggestions.
inline constexpr std::size_t kShortStoryBar   = 5'000;
inline constexpr std::size_t kNovellaBar      = 30'000;
inline constexpr std::size_t kNovelBar        = 50'000;
inline constexpr std::size_t kSuggestNovellaAt = 17'500;   // a short story this long: suggest novella
inline constexpr std::size_t kSuggestNovelAt   = 50'000;   // a novella this long: suggest novel
inline constexpr std::size_t kMaxBar          = 10'000'000;

// Q7, amended by SP-247 Q13 (four times the cells, each a quarter the size): the Folio's logical construction grid —
// 48 × 72 cells at maturity (2:3), 48 × 32 nascent (3:2).
inline constexpr int kGridWidth          = 48;
inline constexpr int kGridMatureHeight   = 72;
inline constexpr int kGridNascentHeight  = 32;
inline constexpr int kFrontierJitterRows = 6;    // how ragged the lower frontier is, in rows
// SP-247 Q13: at most this many volumes stand behind the primary, for every form (the notch tells the form, not the count).
inline constexpr int kMaxBehindVolumes   = 6;
// Q6: V notches cut into the top edge, depth ⅛ of the width; a 90° V (half-width = depth).
inline constexpr int kNotchDepth         = kGridWidth / 8;

// Q1: Keep positions are logical units on this reference surface; the app maps it to its window.
inline constexpr double kSurfaceWidth  = 1600.0;
inline constexpr double kSurfaceHeight = 1000.0;
inline constexpr double kMinScale      = 0.25;
inline constexpr double kMaxScale      = 4.0;

// Q9: Organize's gaps, as a fraction of the median Folio height.
inline constexpr double kCompactGap   = 0.08;
inline constexpr double kBalancedGap  = 0.18;
inline constexpr double kSpaciousGap  = 0.32;

// SP-246 Q11 (TU-11 "local admission displacement"): the most a work is jostled to make room for a new one, as a fraction
// of the newcomer's larger side — "only slightly", so the writer never loses track of where it was. Overlap stays allowed.
inline constexpr double kAdmissionJostle = 0.25;

}  // namespace scrivi::keep

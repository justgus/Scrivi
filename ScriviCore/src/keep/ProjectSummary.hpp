#pragma once
// EP-061 S1 (SP-245, T-0708 / T-0709): what the Keep shows of a project WITHOUT opening it — rulings Q3, Q4, Q5.
//
// The word total is DERIVED (Q3): `.scrivi-cache/summary.json` holds the totals the open project's manuscript index last
// knew — written when the index is built or rebuilt, kept current by each save, and marked STALE whenever the index is
// dropped. A summary reads project.json, the authors and that cache: a fixed number of files however many scenes there
// are. A missing or stale cache is answered by reading every scene sidecar once (`wordCountSource: "scan"`), writing
// nothing. ⚠️ A word count a scene sidecar does not hold cannot be in the total: this only ever sums the sidecars.
//
// Form, bar and the dismissed suggestion live in project.json `literary` (they travel with the project, R3).

#include "manuscript/ProjectIndex.hpp"
#include "scrivi/Result.hpp"
#include "scrivi/Services.hpp"
#include "util/Json.hpp"

#include <cstdint>
#include <string>

namespace scrivi::keep {

// ---- the summary cache (derived; a failure to write it never fails anything) ----
void writeSummaryCache(FileSystem& fs, const std::string& root, const manuscript::ManuscriptTotals& totals);
void markSummaryStale(FileSystem& fs, const std::string& root);
// A save changed one scene from `before` to `after` words: adjust a FRESH cache; leave a stale or missing one alone.
void applySaveToSummaryCache(FileSystem& fs, const std::string& root, std::uint64_t before, std::uint64_t after,
                             const std::string& modifiedAt);

// ---- literary form and the bar (project.json `literary`) ----
struct Literary {
    std::string form;             // shortStory | novella | novel (absent: novel, Q5)
    std::uint64_t bar = 0;        // the writer's bar; 0: the form's default
    std::string dismissedFor;     // the form the suggestion was dismissed under ("" none)
    [[nodiscard]] std::uint64_t effectiveBar() const;
};
Literary literaryOf(const util::JsonDoc& projectJson);
// "novella" | "novel" | "" — the application's suggestion (K21.4–K21.9), "" when dismissed under the current form.
std::string suggestionFor(const Literary& lit, std::uint64_t words);
// Patch {form?, bar? (a whole number of words, or null / 0 to restore the form's default), dismissSuggestion?: true}.
// Edits project.json in place (unknown keys kept); returns the new {form, bar, barIsDefault, dismissedFor}.
Result<util::JsonDoc> setLiterary(FileSystem& fs, const std::string& root, const util::JsonDoc& patch);
util::JsonDoc literaryJson(const Literary& lit);

// ---- the summary ----
// {projectID, title, authors:[{personaID, displayName, unnamed}], wordCount, wordCountSource ("cache"|"scan"), sceneCount,
//  chapterCount, createdAt, modifiedAt, form, bar, barIsDefault, suggestion ("" none)}.
Result<util::JsonDoc> summarizeProject(CoreServices& services, const std::string& root);

}  // namespace scrivi::keep

#pragma once
// EP-064 S6 (SP-272, T-0820): marks — rulings Q2–Q5.
//
// A mark is a World object (`marks/<id>.json`): one bookmark, highlight, annotation, quotation or citation at an exact place in
// one collected work. It changes only by ops, each returning the op that undoes it; a refused op changes nothing. Pure: the
// caller loads the mark, saves or deletes it, and writes its History from `changes`.

#include "scrivi/Result.hpp"
#include "util/Json.hpp"

#include <functional>
#include <optional>
#include <set>
#include <string>

namespace scrivi::arcade {

// Ops (field "op"):
//   create {collectedID, kind, locator:{…}, fraction, excerpt?, note?, label?, markID?}
//   update {markID, kind?, note?, label?}      ("" clears a note or a label)
//   delete {markID}
//   restore {state:{the whole mark}}           (undoes a delete)
// `current`: the stored mark the op names (nullopt for create, or when there is none). `works`: the collected works that exist.
struct MarkChange {
    std::optional<util::JsonDoc> after;   // the mark to store; nullopt = delete its file
    util::JsonDoc inverse;
    std::string historyOp;                // "create" | "update" | "delete" | "restore"
    util::JsonDoc changes;                // {field:{before?, after?}}
};

Result<MarkChange> applyMarkOp(const std::optional<util::JsonDoc>& current, const util::JsonDoc& op,
                               const std::set<std::string>& works, const std::string& now,
                               const std::function<std::string()>& newID);

// The mark ID an op names ("" for a create).
std::string markIDOf(const util::JsonDoc& op);

bool isMarkKind(std::string_view kind);

// SP-273 Q7: Copy as Quotation — “excerpt” — Author, Title, label. The authors: the work's contributors whose role is author
// ("A and B", "A, B and C"), left out when there are none; the label only when given. Markdown italicises the title.
struct Quotation { std::string text, markdown; };
Quotation quotationText(const std::string& excerpt, const util::JsonDoc& work, const std::string& label);

}  // namespace scrivi::arcade

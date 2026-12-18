#pragma once
// [SP-295] T-0902: the Trunk's query grammar (Epic Q6, AC-T06–T08).
//
//   query   := or
//   or      := and ( "OR" and )*
//   and     := not ( [ "AND" ] not )*          two terms side by side mean AND
//   not     := "NOT" not | primary             NOT binds tightest, then AND, then OR
//   primary := "(" or ")" | phrase | word
//
// Operators are AND, OR, NOT in capitals; "and" is a word. A word is one word (letters, marks, digits, an inner ' ’ -) in
// which ? is one character and * zero or more; \? \* \\ are literal. A phrase is quoted ("…" or “…”); inside it ? and * are
// literal, \" (or \”) is a quote, \\ a backslash, and punctuation counts. A malformed query is an error at its position —
// never a guess.
#include <cstddef>
#include <string>
#include <vector>

namespace scrivi::trunk {

// Inside a word pattern: these stand for the wildcards (outside Unicode, so no text holds them).
inline constexpr char32_t kAnyOne = 0x110000;    // ?
inline constexpr char32_t kAnyRun = 0x110001;    // *

struct QueryNode {
    enum class Kind { word, phrase, all, any, none };   // all = AND, any = OR, none = NOT (one child)
    Kind kind = Kind::word;
    std::u32string text;            // word: the pattern (wildcards as kAnyOne / kAnyRun); phrase: its text, unescaped
    std::vector<QueryNode> kids;
    std::size_t offsetUtf8 = 0;     // where it starts in the query
};

struct QueryError {
    std::string message;
    std::size_t offsetUtf8 = 0;
    std::size_t column = 0;         // in characters (code points)
};

struct ParsedQuery {
    bool ok = false;
    QueryNode root;
    QueryError error;
};

ParsedQuery parseQuery(const std::string& query);

// The word pattern's key (as wordKey: NFC, folded unless matchCase), wildcards kept.
std::u32string patternKey(const std::u32string& pattern, bool matchCase);
bool hasWildcard(const std::u32string& pattern);
// `key` (a word's key) against a pattern key.
bool patternMatches(const std::u32string& patternKey, const std::u32string& key);
// A phrase's comparable form: NFC, folded unless matchCase, every run of whitespace one space, trimmed.
std::u32string phraseKey(std::u32string_view phrase, bool matchCase);

}  // namespace scrivi::trunk

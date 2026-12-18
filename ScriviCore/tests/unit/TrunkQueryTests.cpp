// [SP-295] T-0902 (Epic Q6, AC-T06–T08): the Trunk's Unicode and its search grammar.
#include <catch2/catch_test_macros.hpp>

#include "trunk/Query.hpp"
#include "trunk/Unicode.hpp"

using namespace scrivi::trunk;

namespace {

std::string key(const char* w, bool matchCase = false) { return wordKey(w, matchCase); }

std::vector<std::string> wordsOf(const std::string& text) {
    std::vector<std::string> out;
    for (const auto& w : words(text)) out.push_back(text.substr(w.begin, w.end - w.begin));
    return out;
}

// The tree as text: W(pattern) P(phrase) AND(...) OR(...) NOT(...); wildcards as ? and *.
std::string shape(const QueryNode& n) {
    auto text = [](const std::u32string& t) {
        std::u32string s;
        for (char32_t c : t) s += c == kAnyOne ? U'?' : c == kAnyRun ? U'*' : c;
        return encodeUtf8(s);
    };
    switch (n.kind) {
        case QueryNode::Kind::word: return "W(" + text(n.text) + ")";
        case QueryNode::Kind::phrase: return "P(" + text(n.text) + ")";
        case QueryNode::Kind::none: return "NOT(" + shape(n.kids.front()) + ")";
        default: {
            std::string s = n.kind == QueryNode::Kind::all ? "AND(" : "OR(";
            for (std::size_t i = 0; i < n.kids.size(); ++i) s += (i ? "," : "") + shape(n.kids[i]);
            return s + ")";
        }
    }
}

std::string parsed(const char* q) {
    auto p = parseQuery(q);
    return p.ok ? shape(p.root) : "ERR@" + std::to_string(p.error.column) + ":" + p.error.message;
}

bool matches(const char* pattern, const char* word, bool matchCase = false) {
    auto p = parseQuery(pattern);
    REQUIRE(p.ok);
    return patternMatches(patternKey(p.root.text, matchCase), decodeUtf8(wordKey(word, matchCase)));
}

}  // namespace

TEST_CASE("Trunk Unicode: NFC, case folding and what a word is (SP-295 Q2)", "[trunk][SP-295]") {
    CHECK(unicodeVersion() == std::string("17.0.0"));
    CHECK(encodeUtf8(nfc(decodeUtf8("e\xCC\x81"))) == "\xC3\xA9");                 // e + U+0301 → é
    CHECK(encodeUtf8(nfc(decodeUtf8("\xE1\x84\x80\xE1\x85\xA1\xE1\x86\xA8"))) == "\xEA\xB0\x81");   // ᄀ ᅡ ᆨ → 각
    CHECK(encodeUtf8(nfc(decodeUtf8("\xE1\xB8\x8B\xCC\xA3"))) == "\xE1\xB8\x8D\xCC\x87");   // ḋ + dot below → ḍ + dot above
    CHECK(encodeUtf8(nfc(decodeUtf8("\xE2\x84\xAB"))) == "\xC3\x85");                 // Å (Angstrom sign) → Å
    CHECK(key("Garden") == key("GARDEN"));
    CHECK(key("Stra\xC3\x9F" "e") == key("STRASSE"));                                 // ß folds to ss
    CHECK(key("Caf\xC3\xA9") == key("CAFE\xCC\x81"));                                  // composed and decomposed é
    CHECK(key("Garden", true) != key("garden", true));
    CHECK(wordsOf("Don't, she said: well-being \xE2\x80\x94 the 3rd time's \"it\"; 'quoted' - no.") ==
          std::vector<std::string>{"Don't", "she", "said", "well-being", "the", "3rd", "time's", "it", "quoted", "no"});
    CHECK(wordsOf("don\xE2\x80\x99t caf\xC3\xA9 na\xC3\xAF" "ve") ==
          std::vector<std::string>{"don\xE2\x80\x99t", "caf\xC3\xA9", "na\xC3\xAFve"});
}

TEST_CASE("Trunk grammar: operators, precedence, adjacency, parentheses (AC-T08)", "[trunk][SP-295]") {
    CHECK(parsed("garden") == "W(garden)");
    CHECK(parsed("garden rose") == "AND(W(garden),W(rose))");
    CHECK(parsed("garden AND rose") == "AND(W(garden),W(rose))");
    CHECK(parsed("a OR b c") == "OR(W(a),AND(W(b),W(c)))");                 // AND over OR
    CHECK(parsed("NOT a b") == "AND(NOT(W(a)),W(b))");                       // NOT over AND
    CHECK(parsed("(a OR b) c") == "AND(OR(W(a),W(b)),W(c))");
    CHECK(parsed("a (b OR (c NOT d))") == "AND(W(a),OR(W(b),AND(W(c),NOT(W(d)))))");
    CHECK(parsed("garden and rose") == "AND(W(garden),W(and),W(rose))");    // lowercase is a word
    CHECK(parsed("NOT NOT a") == "NOT(NOT(W(a)))");
}

TEST_CASE("Trunk grammar: malformed queries are errors at their position, never guesses (AC-T08)", "[trunk][SP-295]") {
    CHECK(parsed("") == "ERR@0:Type a word or a phrase");
    CHECK(parsed("garden AND") == "ERR@7:Expected a word or a phrase after AND");
    CHECK(parsed("garden OR") == "ERR@7:Expected a word or a phrase after OR");
    CHECK(parsed("AND garden") == "ERR@0:Expected a word or a phrase before AND");
    CHECK(parsed("a (b OR c") == "ERR@2:This parenthesis is never closed");
    CHECK(parsed("a b)") == "ERR@3:This parenthesis was never opened");
    CHECK(parsed("()") == "ERR@0:Empty parentheses");
    CHECK(parsed("say \"hello") == "ERR@4:This quote is never closed");
    CHECK(parsed("\"  \"") == "ERR@0:Empty phrase");
    CHECK(parsed("NOT garden") == "ERR@0:A search needs a word or a phrase that is not under NOT");
    CHECK(parsed("No, thank") == "ERR@0:Punctuation outside quotes is not searched: put “No,” in quotes, or leave the punctuation out");
    CHECK(parsed("*") == "ERR@0:A wildcard needs at least one letter or digit beside it");
    CHECK(parsed("a\\b") == "ERR@1:Only \\?, \\* and \\\\ are escapes outside quotes");
    CHECK(parsed("caf\xC3\xA9 AND") == "ERR@5:Expected a word or a phrase after AND");   // a column counts characters
}

TEST_CASE("Trunk grammar: quoted phrases keep punctuation; wildcards only outside quotes (AC-T06, AC-T07)", "[trunk][SP-295]") {
    CHECK(parsed("\"No, thank you.\"") == "P(No, thank you.)");
    CHECK(parsed("\"Why?\"") == "P(Why?)");                                   // ? is literal in quotes
    CHECK(parsed("\"say \\\"no\\\"\"") == "P(say \"no\")");
    CHECK(parsed("\xE2\x80\x9CNo thank you.\xE2\x80\x9D") == "P(No thank you.)");   // curly quotes delimit too
    CHECK(parsed("don't well-being") == "AND(W(don't),W(well-being))");
    CHECK(parsed("gard?n colo*r \\*") == "ERR@14:Punctuation outside quotes is not searched: put “\\*” in quotes, or leave the punctuation out");
    CHECK(parsed("gard?n colo*r") == "AND(W(gard?n),W(colo*r))");

    CHECK(matches("garden", "Garden"));
    CHECK_FALSE(matches("garden", "gardens"));          // no morphology (Epic Q7)
    CHECK_FALSE(matches("woman", "women"));
    CHECK(matches("wom?n", "women"));
    CHECK(matches("colo*r", "color"));
    CHECK(matches("colo*r", "colour"));
    CHECK_FALSE(matches("colo?r", "color"));            // ? is exactly one
    CHECK(matches("garden*", "gardens"));
    CHECK_FALSE(matches("Garden", "garden", true));     // Match Case

    CHECK(phraseKey(U"No,   thank\nyou.", false) == phraseKey(U"no, thank you.", false));   // whitespace runs are equal
    CHECK(phraseKey(U"No, thank you.", false) != phraseKey(U"No thank you.", false));       // punctuation is not dropped
    CHECK(phraseKey(U"don't", false) != phraseKey(U"don’t", false));                     // nor are quote styles made equal
}

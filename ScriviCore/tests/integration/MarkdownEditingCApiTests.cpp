// SP-174 / T-0601 — the Format-command and balanced-edit endpoints, tested THROUGH `scrivi_*` (a facade test cannot see the
// boundary). Offsets are UTF-16 units: the emoji cases prove it (👋 is 2 units, 4 bytes).

#include <catch2/catch_test_macros.hpp>

#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <string>

using scrivi::util::JsonDoc;
using scrivi::util::parseJson;

namespace {
JsonDoc envelope(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    return std::move(parsed.value());
}
JsonDoc ok(const char* raw) {
    JsonDoc env = envelope(raw);
    INFO("envelope: " << env.dump());
    REQUIRE(env.getBool("ok"));
    return env.getSubDoc("result");
}
std::string applyEdit(const std::string& text, const JsonDoc& r) {
    // Test texts here are ASCII except where a case says otherwise, so UTF-16 offsets equal byte offsets.
    const JsonDoc range = r.getSubDoc("range");
    std::string out = text;
    out.replace(static_cast<std::size_t>(range.getInt("location")), static_cast<std::size_t>(range.getInt("length")),
                r.getString("replacement"));
    return out;
}
}  // namespace

TEST_CASE("markdown ABI: emphasis, paragraph and list-Return edits return ONE edit with its selection", "[markdown-abi]") {
    const std::string t = "Some words to make bold here.";
    JsonDoc e = ok(scrivi_markdown_emphasis_edit(t.c_str(), 4, 15, 2, -1));
    REQUIRE_FALSE(e.getBool("refused"));
    CHECK(applyEdit(t, e) == "Some **words to make** bold here.");
    CHECK(e.getSubDoc("selection").getInt("location") == 7);
    CHECK(e.getSubDoc("selection").getInt("length") == 13);

    JsonDoc h = ok(scrivi_markdown_paragraph_edit("Title\n\nbody", 2, 0, "heading2"));
    CHECK(applyEdit("Title\n\nbody", h) == "## Title\n\nbody");

    JsonDoc l = ok(scrivi_markdown_list_return_edit("1. alpha\n\n2. beta", 8));
    CHECK(applyEdit("1. alpha\n\n2. beta", l) == "1. alpha\n\n2. \n\n3. beta");
    CHECK(ok(scrivi_markdown_list_return_edit("plain", 2)).getBool("refused"));   // not in a list item
}

TEST_CASE("markdown ABI: [I-0353] a paragraph format on an EMPTY line applies to what is typed next", "[markdown-abi]") {
    // An empty scene, and the blank line after a paragraph: the line starts with the marker alone, the caret after it.
    struct Case { const char* format; const char* marker; };
    for (const Case c : {Case{"heading1", "# "}, Case{"heading2", "## "}, Case{"heading3", "### "},
                         Case{"bulletList", "- "}, Case{"numberedList", "1. "}}) {
        INFO(c.format);
        JsonDoc empty = ok(scrivi_markdown_paragraph_edit("", 0, 0, c.format));
        REQUIRE_FALSE(empty.getBool("refused"));
        CHECK(applyEdit("", empty) == c.marker);
        CHECK(empty.getSubDoc("selection").getInt("location") == static_cast<int>(std::string(c.marker).size()));

        const std::string t = "First.\n\n";
        JsonDoc after = ok(scrivi_markdown_paragraph_edit(t.c_str(), 8, 0, c.format));
        REQUIRE_FALSE(after.getBool("refused"));
        CHECK(applyEdit(t, after) == t + c.marker);
    }
    // A numbered item after an ordered list continues its numbering.
    JsonDoc next = ok(scrivi_markdown_paragraph_edit("1. one\n\n2. two\n\n", 16, 0, "numberedList"));
    CHECK(applyEdit("1. one\n\n2. two\n\n", next) == "1. one\n\n2. two\n\n3. ");
    // Q2: Body on an empty line succeeds with nothing to change (the platforms neither beep nor record it).
    JsonDoc body = ok(scrivi_markdown_paragraph_edit("First.\n\n", 8, 0, "body"));
    REQUIRE_FALSE(body.getBool("refused"));
    CHECK(body.getSubDoc("range").getInt("length") == 0);
    CHECK(body.getString("replacement").empty());
    // A SELECTION of blank lines is still refused: there is no caret line to start.
    CHECK(ok(scrivi_markdown_paragraph_edit("A\n\n\n\nB", 2, 2, "heading1")).getBool("refused"));
}

TEST_CASE("markdown ABI: balanced edit, copy, style at caret, paste pieces", "[markdown-abi]") {
    JsonDoc plain = ok(scrivi_markdown_balanced_edit("plain text", 5, 0, "x", 0));
    CHECK(plain.getBool("plain"));
    JsonDoc cut = ok(scrivi_markdown_balanced_edit("**bold** and", 4, 7, "", 0));
    REQUIRE_FALSE(cut.getBool("plain"));
    CHECK(applyEdit("**bold** and", cut) == "**bo**d");
    JsonDoc copy = ok(scrivi_markdown_balanced_copy("**bold** and", 4, 7));
    CHECK(copy.getString("source") == "**ld** an");
    CHECK(copy.getString("presented") == "ld an");
    CHECK(ok(scrivi_markdown_style_at_caret("a **bold** b", 5)).getInt("style") == 2);
    JsonDoc pieces = ok(scrivi_markdown_balance_paste_pieces(R"(["one","two"])", 2));
    CHECK(pieces.getInt("count") == 2);
}

TEST_CASE("markdown ABI: [I-0430] a whole heading's range takes its mark, in UTF-16 units", "[markdown-abi]") {
    const JsonDoc r = ok(scrivi_markdown_with_block_mark("\xF0\x9F\x91\x8B\n\n## Inn", 7, 3)).getSubDoc("range");
    CHECK(r.getInt("location") == 4);
    CHECK(r.getInt("length") == 6);
    CHECK_FALSE(envelope(scrivi_markdown_with_block_mark("a", 0, 5)).getBool("ok"));
    const JsonDoc p = ok(scrivi_markdown_balance_paste_pieces(R"(["## Inn","End"])", 4));
    CHECK(p.getStringArray("pieces") == std::vector<std::string>{"Inn", "End"});
}

TEST_CASE("markdown ABI: offsets are UTF-16 units — an emoji before the selection counts as 2", "[markdown-abi]") {
    // "👋 words" — 👋 occupies UTF-16 units 0–1, the space 2, "words" 3–7.
    JsonDoc w = ok(scrivi_markdown_word_range("👋 words", 5));
    REQUIRE(w.getBool("found"));
    CHECK(w.getSubDoc("range").getInt("location") == 3);
    CHECK(w.getSubDoc("range").getInt("length") == 5);
    JsonDoc e = ok(scrivi_markdown_emphasis_edit("👋 words", 3, 5, 2, -1));
    REQUIRE_FALSE(e.getBool("refused"));
    CHECK(e.getSubDoc("range").getInt("location") == 3);
    CHECK(e.getString("replacement") == "**words**");
}

TEST_CASE("markdown ABI: bad input is refused with an error, never read out of range", "[markdown-abi]") {
    CHECK_FALSE(envelope(scrivi_markdown_emphasis_edit("abc", 2, 5, 2, -1)).getBool("ok"));    // past the end
    CHECK_FALSE(envelope(scrivi_markdown_emphasis_edit("abc", 0, 1, 4, -1)).getBool("ok"));    // not a style bit
    CHECK_FALSE(envelope(scrivi_markdown_paragraph_edit("abc", 0, 0, "heading9")).getBool("ok"));
    CHECK_FALSE(envelope(scrivi_markdown_word_range("abc", -1)).getBool("ok"));
    CHECK_FALSE(envelope(scrivi_markdown_balance_paste_pieces("not json", 2)).getBool("ok"));
    CHECK(ok(scrivi_markdown_emphasis_edit("   ", 0, 3, 2, -1)).getBool("refused"));          // nothing visible to format
}

// ---------------------------------------------------------------------------
// SP-174 Plan 2 — the PARITY FIXTURE: 5,661 answers generated by Apple's Swift implementation (ScriviInteropTests
// `MarkdownEditingParityTests`) BEFORE it was removed, replayed through `scrivi_*`. Each line pins the core's answer; where it
// differs from Apple's (`"swift"` present) the `"why"` names an accepted class — I-0284 (Apple renders no emphasis in a block
// with a hard break) or symbol-as-punctuation (md4c counts an emoji as punctuation; SP-165 Q4).
// ---------------------------------------------------------------------------
#include <fstream>

namespace {
JsonDoc json(const std::string& text) {
    auto parsed = parseJson(text);
    REQUIRE(parsed.ok());
    return std::move(parsed.value());
}
std::pair<int, int> pair(const JsonDoc& args, std::string_view key) {
    REQUIRE(args.arraySize(key) == 2);
    return {std::stoi(args.arrayItem(key, 0).dump(-1)), std::stoi(args.arrayItem(key, 1).dump(-1))};
}
JsonDoc rangeArray(const JsonDoc& r) {
    return json("[" + std::to_string(r.getInt("location")) + "," + std::to_string(r.getInt("length")) + "]");
}
// An edit envelope in the fixture's shape.
JsonDoc fixtureEdit(const JsonDoc& r) {
    JsonDoc out;
    if (r.getBool("refused")) { out.setBool("refused", true); return out; }
    out.setSubDoc("range", rangeArray(r.getSubDoc("range")));
    out.setString("replacement", r.getString("replacement"));
    out.setSubDoc("selection", rangeArray(r.getSubDoc("selection")));
    return out;
}
// The core's answer for one fixture line, in the fixture's shape.
JsonDoc answer(const JsonDoc& line) {
    const std::string op = line.getString("op"), scene = line.getString("scene");
    const JsonDoc args = line.getSubDoc("args");
    const char* s = scene.c_str();
    JsonDoc out;
    if (op == "emphasis") {
        const auto [l, n] = pair(args, "sel");
        return fixtureEdit(ok(scrivi_markdown_emphasis_edit(s, l, n, args.getInt("bit"), -1)));
    }
    if (op == "emphasisWord") {
        const auto [l, n] = pair(args, "sel");
        return fixtureEdit(ok(scrivi_markdown_emphasis_edit(s, l, n, args.getInt("bit"), args.getInt("caret"))));
    }
    if (op == "wordRange") {
        const JsonDoc r = ok(scrivi_markdown_word_range(s, args.getInt("caret")));
        out.setSubDoc("range", r.getBool("found") ? rangeArray(r.getSubDoc("range")) : json("null"));
        return out;
    }
    if (op == "paragraph") {
        const auto [l, n] = pair(args, "sel");
        return fixtureEdit(ok(scrivi_markdown_paragraph_edit(s, l, n, args.getString("format").c_str())));
    }
    if (op == "listReturn") { return fixtureEdit(ok(scrivi_markdown_list_return_edit(s, args.getInt("caret")))); }
    if (op == "balancedEdit") {
        const auto [l, n] = pair(args, "sel");
        const JsonDoc r = ok(scrivi_markdown_balanced_edit(s, l, n, args.getString("replacement").c_str(),
                                                          args.getBool("own") ? 1 : 0));
        if (r.getBool("plain")) { out.setBool("plain", true); return out; }
        out.setSubDoc("range", rangeArray(r.getSubDoc("range")));
        out.setString("replacement", r.getString("replacement"));
        out.setInt("caret", r.getInt("caret"));
        return out;
    }
    if (op == "copy") {
        const auto [l, n] = pair(args, "sel");
        const JsonDoc r = ok(scrivi_markdown_balanced_copy(s, l, n));
        out.setString("source", r.getString("source"));
        out.setString("presented", r.getString("presented"));
        return out;
    }
    if (op == "styleAtCaret") {
        out.setInt("style", ok(scrivi_markdown_style_at_caret(s, args.getInt("caret"))).getInt("style"));
        return out;
    }
    FAIL("unknown op " << op);
    return out;
}
}  // namespace

TEST_CASE("markdown ABI: every answer of Apple's parity fixture, replayed through scrivi_*", "[markdown-abi]") {
    std::ifstream in(std::string(SCRIVI_TEST_FIXTURES_DIR) + "/markdown_editing_parity.jsonl");
    REQUIRE(in.good());
    std::string text;
    int lines = 0, differing = 0, wrong = 0;
    while (std::getline(in, text)) {
        if (text.empty()) { continue; }
        ++lines;
        const JsonDoc line = json(text);
        if (line.contains("swift")) {
            ++differing;
            const std::string why = line.getString("why");
            INFO(text);
            CHECK((why == "I-0284" || why == "symbol-as-punctuation" || why == "I-0353" || why == "I-0436"));   // an UNEXPLAINED difference never enters the fixture
        }
        const std::string expected = line.getSubDoc("expected").dump(-1), actual = answer(line).dump(-1);
        if (expected != actual && ++wrong <= 10) {
            INFO(text);
            CHECK(actual == expected);
        }
    }
    CHECK(lines == 5661);
    CHECK(differing == 182);   // [I-0353] +12: a caret at the scene's end, or on its empty last line, is no longer refused
                               // [I-0436] +17: typing over a selection that took in a hidden mark keeps the mark
    CHECK(wrong == 0);
}

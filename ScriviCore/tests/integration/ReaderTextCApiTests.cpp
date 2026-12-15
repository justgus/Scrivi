#include <catch2/catch_test_macros.hpp>

#include "scrivi/scrivi.h"
#include "markdown/MarkdownText.hpp"
#include "util/Json.hpp"

#include <fstream>
#include <sstream>
#include <vector>
#include <string>

// EP-069 S6a (SP-289 Q2, Q9; T-0877) — scrivi_reader_text: the text a reader draws, the rule Apple's `EditionReaderText` drew by.
// The Mac's interop test holds Apple's builder to this function; `fixtures/reader/marks-golden.json` holds both platforms' marks.

using scrivi::util::JsonDoc;
using scrivi::util::parseJson;

namespace {

JsonDoc readerText(const std::string& md)
{
    const char* raw = scrivi_reader_text(md.c_str());
    REQUIRE(raw != nullptr);
    auto parsed = parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    JsonDoc env = std::move(parsed.value());
    REQUIRE(env.getBool("ok"));
    return env.getSubDoc("result");
}

std::string drawn(const std::string& md) { return readerText(md).getString("text"); }

// Every segment copies its source units exactly; segments are ordered and never overlap.
void checkSegments(const std::string& md)
{
    const JsonDoc r = readerText(md);
    const auto text = scrivi::markdown::toUnits(r.getString("text"));
    const auto source = scrivi::markdown::toUnits(md);
    int64_t drawnEnd = 0, sourceEnd = 0;
    for (std::size_t i = 0; i < r.arraySize("segments"); ++i) {
        const auto s = r.arrayItem("segments", i);
        const auto d = s.getInt64("drawn"), from = s.getInt64("source"), n = s.getInt64("length");
        CHECK(d >= drawnEnd);
        CHECK(from >= sourceEnd);
        REQUIRE(d + n <= static_cast<int64_t>(text.size()));
        REQUIRE(from + n <= static_cast<int64_t>(source.size()));
        CHECK(text.substr(static_cast<std::size_t>(d), static_cast<std::size_t>(n))
              == source.substr(static_cast<std::size_t>(from), static_cast<std::size_t>(n)));
        drawnEnd = d + n;
        sourceEnd = from + n;
    }
}

std::string fixture(const std::string& name)
{
    std::ifstream in(std::string(SCRIVI_TEST_FIXTURES_DIR) + "/reader/" + name, std::ios::binary);
    REQUIRE(in.good());
    std::stringstream s;
    s << in.rdbuf();
    return s.str();
}

} // namespace

TEST_CASE("reader text: blocks joined by one blank line, each block's last newline dropped", "[reader-text]")
{
    CHECK(drawn("One.\nTwo.\n\n\n\nThree.\n") == "One.\nTwo.\n\nThree.");
    CHECK(drawn("A\n   \t\nB") == "A\n\nB");   // a line of spaces and tabs is blank
    CHECK(drawn("\n\nA\n\n") == "A");
    CHECK(drawn("").empty());
}

TEST_CASE("reader text: emphasis markers and heading prefixes dropped, list prefixes and escapes kept", "[reader-text]")
{
    CHECK(drawn("# The *Marsh*") == "The Marsh");
    CHECK(drawn("A **bold** and _soft_ word.") == "A bold and soft word.");
    CHECK(drawn("- one\n- two") == "- one\n- two");
    CHECK(drawn("1\\. not a list, \\*not emphasis\\*") == "1\\. not a list, \\*not emphasis\\*");
}

TEST_CASE("reader text: a link leaves its words, an anchor nothing, an image stays", "[reader-text]")
{
    CHECK(drawn("See [the map](https://example.com/m) here.") == "See the map here.");
    CHECK(drawn("Go [back \\] up](#top).") == "Go back ] up.");
    CHECK(drawn("<a id=\"x\"></a>Start, <a name=\"y\"/>end.") == "Start, end.");
    CHECK(drawn("![a picture](p.png) stays") == "![a picture](p.png) stays");
    CHECK(drawn("[not a link] (x)") == "[not a link] (x)");
    CHECK(drawn("[a](has space)") == "[a](has space)");
    CHECK(drawn("A [link with *emphasis*](#e) in it.") == "A link with emphasis in it.");
}

TEST_CASE("reader text: segments copy their source exactly", "[reader-text]")
{
    for (const std::string& md : std::vector<std::string>{"# The *Marsh* Book\n\nThe **heron** [stood](#s) still.\n\n<a id=\"a\"></a>- x",
                                  "Caf\xC3\xA9 \xF0\x9F\x9B\xB6 *boat*\n\n\n## Two", fixture("golden.md")}) {
        checkSegments(md);
    }
}

TEST_CASE("reader text: the golden readable fixture's words sit at their golden offsets", "[reader-text]")
{
    const auto text = scrivi::markdown::toUnits(drawn(fixture("golden.md")));
    auto golden = parseJson(fixture("marks-golden.json"));
    REQUIRE(golden.ok());
    const JsonDoc readable = golden.value().getSubDoc("readable");
    CHECK(readable.getInt64("textLength") == static_cast<int64_t>(text.size()));
    REQUIRE(readable.arraySize("words") > 0);
    for (std::size_t i = 0; i < readable.arraySize("words"); ++i) {
        const auto w = readable.arrayItem("words", i);
        const auto at = static_cast<std::size_t>(w.getInt64("offset")), n = static_cast<std::size_t>(w.getInt64("length"));
        REQUIRE(at + n <= text.size());
        CHECK(scrivi::markdown::toUtf8(text.substr(at, n)) == w.getString("word"));
    }
}

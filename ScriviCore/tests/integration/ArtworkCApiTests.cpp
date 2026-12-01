// EP-061 S5a (SP-250): the Folio's artwork through the C ABI — the generated character and its colour (T-0729).
// Rulings: docs/Sprints/Sprint-SP-250.md (Q2, Q9, Q10, R2-Q1, R2-Q3). Through `scrivi_*`, never the facade ([I-0113]).

#include <catch2/catch_test_macros.hpp>

#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <atomic>
#include <cmath>
#include <cstdlib>
#include <filesystem>
#include <fstream>
#include <unistd.h>
#include <set>
#include <string>
#include <vector>

namespace {

using scrivi::util::JsonDoc;

JsonDoc ok(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    INFO("envelope: " << parsed.value().dump());
    REQUIRE(parsed.value().getBool("ok"));
    return parsed.value().getSubDoc("result");
}

std::string generate(const std::string& seed, const std::string& avoid = "") {
    const std::string in = R"({"seed":")" + seed + R"(")" + (avoid.empty() ? "" : R"(,"avoid":[)" + avoid + "]") + "}";
    return ok(scrivi_artwork_generate(in.c_str())).dump(0);
}

namespace fs = std::filesystem;

fs::path freshDir(const std::string& stem) {
    static std::atomic<int> n{0};
    auto d = fs::temp_directory_path() /
             ("scrivi-artwork-" + stem + "-" + std::to_string(::getpid()) + "-" + std::to_string(n.fetch_add(1)));
    fs::remove_all(d);
    fs::create_directories(d);
    return d;
}

std::string slurp(const fs::path& p) {
    std::ifstream in(p, std::ios::binary);
    return {std::istreambuf_iterator<char>(in), {}};
}

// A project, and a stand-in for the app's rendered image (the core copies bytes; it never decodes them).
struct ArtProject {
    fs::path base = freshDir("p"), root = base / "Art.inkwyn", support = base / "support", image = base / "render.png";
    ArtProject() {
        fs::create_directories(support);
        ok(scrivi_create_project(root.c_str(), support.c_str(), "Art", "art", "identity-001", "persona-001", "Ada"));
        std::ofstream(image, std::ios::binary) << "PNG-BYTES-1";
    }
    ~ArtProject() { fs::remove_all(base); }
    std::string commit(const std::string& seed) const {
        const std::string design = ok(scrivi_artwork_generate((R"({"seed":")" + seed + R"("})").c_str())).dump(0);
        return ok(scrivi_artwork_commit(root.c_str(), (R"({"mode":"glyph","design":)" + design + "}").c_str(), image.c_str()))
            .getString("current");
    }
};

}  // namespace

TEST_CASE("Artwork store: a commit is one entry, current, its image in the package (T-0728, AC2)", "[keep][artwork]") {
    ArtProject p;
    auto none = ok(scrivi_artwork_history(p.root.c_str()));
    CHECK(none.getString("current").empty());
    CHECK(none.arraySize("entries") == 0);
    CHECK_FALSE(ok(scrivi_get_project_summary(p.root.c_str())).contains("artwork"));

    const std::string first = p.commit("s1");
    auto h = ok(scrivi_artwork_history(p.root.c_str()));
    REQUIRE(h.arraySize("entries") == 1);
    const auto e = h.arrayItem("entries", 0);
    CHECK(h.getString("current") == first);
    CHECK(e.getString("entryID") == first);
    CHECK(first.rfind("art_", 0) == 0);   // its own prefix, not the object provider's kind
    CHECK(e.getString("mode") == "glyph");
    CHECK(slurp(p.root / e.getString("image")) == "PNG-BYTES-1");
    CHECK(e.getSubDoc("design").arraySize("strokes") >= 4);   // the strokes, in stroke order, kept with it (SP-251)
    CHECK(e.getSubDoc("design").getString("seed") == "s1");

    // The summary draws the Folio from project.json alone.
    auto summary = ok(scrivi_get_project_summary(p.root.c_str()));
    const auto art = summary.getSubDoc("artwork");
    CHECK(art.getString("entryID") == first);
    CHECK(art.getString("image") == e.getString("image"));
    CHECK(art.getString("field") == e.getSubDoc("design").getSubDoc("colour").getString("field"));
}

TEST_CASE("Artwork store: Another Symbol adds an entry; restore adds one and destroys none (R2-Q2, AC3)", "[keep][artwork]") {
    ArtProject p;
    const std::string a = p.commit("s1");
    std::ofstream(p.image, std::ios::binary) << "PNG-BYTES-2";
    const std::string b = p.commit("s2");
    CHECK(a != b);
    auto restored = ok(scrivi_artwork_restore(p.root.c_str(), a.c_str()));
    const std::string c = restored.getString("current");
    CHECK(c != a);
    CHECK(restored.getSubDoc("entry").getString("restoredFrom") == a);

    auto h = ok(scrivi_artwork_history(p.root.c_str()));
    REQUIRE(h.arraySize("entries") == 3);
    CHECK(h.getString("current") == c);
    CHECK(h.arrayItem("entries", 0).getString("entryID") == a);
    CHECK(h.arrayItem("entries", 1).getString("entryID") == b);
    // The restored entry is the old design and the old appearance, as its own file.
    const auto restoredEntry = h.arrayItem("entries", 2);
    CHECK(restoredEntry.getSubDoc("design").dump(0) == h.arrayItem("entries", 0).getSubDoc("design").dump(0));
    CHECK(slurp(p.root / restoredEntry.getString("image")) == "PNG-BYTES-1");
    CHECK(slurp(p.root / h.arrayItem("entries", 1).getString("image")) == "PNG-BYTES-2");
    CHECK(ok(scrivi_get_project_summary(p.root.c_str())).getSubDoc("artwork").getString("entryID") == c);
}

TEST_CASE("Artwork store: what is refused changes nothing", "[keep][artwork]") {
    ArtProject p;
    const auto refused = [](const char* raw) {
        auto d = scrivi::util::parseJson(raw);
        scrivi_free(raw);
        return !d.value().getBool("ok");
    };
    CHECK(refused(scrivi_artwork_commit(p.root.c_str(), R"({"mode":"mural","design":{}})", p.image.c_str())));
    CHECK(refused(scrivi_artwork_commit(p.root.c_str(), R"({"mode":"glyph","design":{}})", (p.base / "none.png").c_str())));
    CHECK(refused(scrivi_artwork_restore(p.root.c_str(), "no-such-entry")));
    CHECK(ok(scrivi_artwork_history(p.root.c_str())).arraySize("entries") == 0);
    CHECK_FALSE(fs::exists(p.root / "artwork" / "history.json"));
}

TEST_CASE("Artwork store: the artwork travels in an archive (AC5)", "[keep][artwork]") {
    ArtProject p;
    const std::string id = p.commit("travel");
    const auto archive = p.base / "Art.inkwynarchive", dest = p.base / "unpacked";
    fs::create_directories(dest);
    ok(scrivi_export_archive(p.root.c_str(), archive.c_str(), 0));
    auto imported = ok(scrivi_import_archive(archive.c_str(), dest.c_str(), R"({"projectFolderName":"Copy.inkwyn"})"));
    const std::string copy = imported.getString("projectRoot");
    auto h = ok(scrivi_artwork_history(copy.c_str()));
    CHECK(h.getString("current") == id);
    CHECK(slurp(fs::path(copy) / h.arrayItem("entries", 0).getString("image")) == "PNG-BYTES-1");
    CHECK(ok(scrivi_get_project_summary(copy.c_str())).getSubDoc("artwork").getString("entryID") == id);
}

TEST_CASE("Artwork: the same seed gives the same character; another seed another (T-0729, Q9)", "[keep][artwork]") {
    CHECK(generate("a1b2c3d4e5f60718") == generate("a1b2c3d4e5f60718"));
    std::set<std::string> layouts;
    int differing = 0;
    const std::string first = generate("seed-0");
    for (int i = 1; i < 40; ++i) {
        const std::string g = generate("seed-" + std::to_string(i));
        if (g != first) ++differing;
        auto d = scrivi::util::parseJson(g);
        layouts.insert(d.value().getString("layout"));
    }
    CHECK(differing == 39);
    CHECK(layouts.size() >= 8);   // the layouts vary, not one shape recoloured
}

TEST_CASE("Artwork: a character is 4 to 16 strokes, each a closed brush shape inside the square (T-0729)", "[keep][artwork]") {
    for (int i = 0; i < 60; ++i) {
        auto d = scrivi::util::parseJson(generate("bounds-" + std::to_string(i)));
        REQUIRE(d.ok());
        const auto& g = d.value();
        CHECK(g.getInt("version") == 1);
        const auto n = g.arraySize("strokes");
        CHECK(n >= 4);
        CHECK(n <= 16);
        CHECK(g.getString("style").size() > 0);   // the style it was drawn in, chosen at random when none is asked
        for (std::size_t k = 0; k < n; ++k) {
            const auto s = g.arrayItem("strokes", k);
            const auto path = s.getDoubleArray("path"), outline = s.getDoubleArray("outline");
            CHECK(path.size() % 3 == 0);
            CHECK(path.size() >= 6);
            CHECK(outline.size() >= 8);
            for (double v : outline) { CHECK(v > -0.05); CHECK(v < 1.05); }
        }
    }
}

TEST_CASE("Artwork: the colour is the farthest from the colours to avoid (R2-Q3)", "[keep][artwork]") {
    auto colourOf = [](const std::string& g) { return scrivi::util::parseJson(g).value().getSubDoc("colour"); };
    const auto alone = colourOf(generate("colour-1"));
    CHECK(alone.getString("field").size() == 7);
    // Avoiding the colour it would have chosen alone moves it away from that colour.
    const auto moved = colourOf(generate("colour-1", "\"" + alone.getString("field") + "\""));
    CHECK(moved.getString("field") != alone.getString("field"));
    // Hue distance between the two is substantial (both chroma ≥ 0.08).
    const double dh = std::fabs(moved.getDouble("h") - alone.getDouble("h"));
    CHECK(std::min(dh, 360 - dh) > 40);
}

TEST_CASE("Artwork: each style when asked; never a listed real character (R3)", "[keep][artwork]") {
    std::set<std::string> seen;
    for (const std::string style : {"mixed", "kanji", "rune"}) {
        for (int i = 0; i < 150; ++i) {
            const std::string seed = style + std::to_string(i) + R"(","style":")" + style;
            auto parsed = scrivi::util::parseJson(generate(seed));
            const auto& g = parsed.value();
            CHECK(g.getString("style") == style);
            std::string layout = g.getString("layout");
            for (std::size_t at; (at = layout.find("+d")) != std::string::npos;) layout.erase(at, 2);
            for (std::size_t at; (at = layout.find("treen")) != std::string::npos;) layout.erase(at + 4, 1);
            for (const char* real : {"[ren|tree]", "[kou1|moon2]", "[moon2|cross2c]", "[water|tree]", "[water|cross2c]",
                                     "(kou1/kou1)", "{okou0}", "{otree}"}) {
                CHECK(layout != real);
            }
            if (style == "rune") {   // straight cuts only
                for (std::size_t k = 0; k < g.arraySize("strokes"); ++k) CHECK(g.arrayItem("strokes", k).getString("kind") == "r");
            }
        }
    }
    // Unasked, all three appear.
    for (int i = 0; i < 60; ++i) seen.insert(scrivi::util::parseJson(generate("any-" + std::to_string(i))).value().getString("style"));
    CHECK(seen == std::set<std::string>{"mixed", "kanji", "rune"});
}

TEST_CASE("Artwork: a Generated Design — the accent border first, then the sigil; never chosen at random (SP-251 D1)", "[keep][artwork]") {
    for (int i = 0; i < 80; ++i) {
        auto parsed = scrivi::util::parseJson(generate("design-" + std::to_string(i) + R"(","style":"design)"));
        const auto& g = parsed.value();
        CHECK(g.getString("style") == "design");
        CHECK(g.getSubDoc("colour").getString("accent").size() == 7);
        const auto n = g.arraySize("strokes");
        REQUIRE(n >= 2);
        bool sigil = false;
        for (std::size_t k = 0; k < n; ++k) {
            const auto st = g.arrayItem("strokes", k);
            const bool accent = st.getString("tone") == "accent";
            if (!accent) sigil = true;
            CHECK_FALSE((sigil && accent));   // no border stroke after the sigil has begun
            for (double v : st.getDoubleArray("outline")) { CHECK(v > -0.02); CHECK(v < 1.02); }
        }
        CHECK(sigil);
    }
    for (int i = 0; i < 60; ++i) {   // unasked, a glyph style — a design is only ever asked for
        CHECK(scrivi::util::parseJson(generate("unasked-" + std::to_string(i))).value().getString("style") != "design");
    }
}

TEST_CASE("Artwork: a seed is required", "[keep][artwork]") {
    const char* raw = scrivi_artwork_generate(R"({"seed":""})");
    auto d = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    CHECK_FALSE(d.value().getBool("ok"));
}

// The study (SP-250 step 0): 24 characters, each colour avoiding all the ones before it. Hidden; writes the JSON array to
// $SCRIVI_ARTWORK_STUDY, in $SCRIVI_ARTWORK_STUDY_STYLE. Run: ScriviCoreTests "[.artstudy]".
TEST_CASE("Artwork study: 24 characters", "[.artstudy]") {
    const char* out = std::getenv("SCRIVI_ARTWORK_STUDY");
    REQUIRE(out != nullptr);
    const char* style = std::getenv("SCRIVI_ARTWORK_STUDY_STYLE");
    std::string avoid, all = "[";
    for (int i = 0; i < 24; ++i) {
        const std::string seed = std::string("study-") + std::to_string(i) + R"(","style":")" + (style ? style : "");
        const std::string g = generate(seed, avoid);
        const auto field = scrivi::util::parseJson(g).value().getSubDoc("colour").getString("field");
        avoid += (avoid.empty() ? "\"" : ",\"") + field + "\"";
        all += (i ? "," : "") + g;
    }
    std::ofstream(out) << all << "]";
}

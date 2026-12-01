// EP-061 S5a (SP-250): the Folio's artwork through the C ABI — the generated character and its colour (T-0729).
// Rulings: docs/Sprints/Sprint-SP-250.md (Q2, Q9, Q10, R2-Q1, R2-Q3). Through `scrivi_*`, never the facade ([I-0113]).

#include <array>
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

// EP-061 S6a (SP-252, T-0734): the Ground's base through the C ABI.
namespace {
std::string groundOf(const std::string& membership, const std::string& complexity = "balanced") {
    const std::string in = R"({"membership":[)" + membership + R"(],"complexity":")" + complexity + R"("})";
    return ok(scrivi_keep_ground(in.c_str())).dump(0);
}
}  // namespace

TEST_CASE("Ground: the same membership gives the same base, whatever the order or repeats (AC-K05)", "[keep][ground]") {
    const std::string abc = groundOf(R"("a","b","c")");
    CHECK(groundOf(R"("c","a","b")") == abc);
    CHECK(groundOf(R"("b","c","a","a")") == abc);
    CHECK(groundOf(R"("a","b")") != abc);   // a membership change recomposes
    CHECK(groundOf(R"("a","b","c")", "rich") != abc);
}

TEST_CASE("Ground: the empty Keep has its own, richer base; complexity sets the count (Q6)", "[keep][ground]") {
    auto count = [](const std::string& g) { return scrivi::util::parseJson(g).value().arraySize("primitives"); };
    const std::string empty = groundOf("");
    CHECK(scrivi::util::parseJson(empty).value().getBool("empty"));
    CHECK_FALSE(scrivi::util::parseJson(groundOf(R"("a")")).value().getBool("empty"));
    CHECK(count(groundOf(R"("a")", "simple")) == 8);
    CHECK(count(groundOf(R"("a")", "balanced")) == 14);
    CHECK(count(groundOf(R"("a")", "rich")) == 22);
    CHECK(count(empty) == 22);   // balanced + 8
}

TEST_CASE("Ground: every primitive inscribed, bounded and tethered; no evenly ticked dial (K19.4, Q5)", "[keep][ground]") {
    for (int i = 0; i < 40; ++i) {
        auto parsed = scrivi::util::parseJson(groundOf("\"w" + std::to_string(i) + "\"", "rich"));
        const auto& g = parsed.value();
        for (std::size_t k = 0; k < g.arraySize("primitives"); ++k) {
            const auto p = g.arrayItem("primitives", k);
            CHECK(p.getDouble("r") > 0.0);
            CHECK(p.getDouble("r") <= 0.45);
            const auto d = p.getSubDoc("drift");
            CHECK(std::hypot(d.getDouble("dx"), d.getDouble("dy")) <= 0.0121);   // extremely subtle: a tether of 1.2 % at most
            CHECK(p.getSubDoc("breathe").getDouble("amp") <= 0.008);
            CHECK(std::fabs(p.getDouble("rotation")) <= 0.01);
            if (p.contains("innerArcs")) {   // the dashed inner ring turns with its ring
                CHECK(p.getDouble("rotation") != 0.0);
                CHECK(p.getSubDoc("innerArcs").arraySize("arcs") >= 3);
            }
            if (p.getString("kind") == "radial") {
                const auto marks = p.getDoubleArray("marks");
                CHECK(marks.size() >= 3);
                CHECK(marks.size() <= 7);   // never twelve
            }
        }
    }
}

TEST_CASE("Ground: rings carry their inner arcs, as the original study's did", "[keep][ground]") {
    int withArcs = 0;
    for (int i = 0; i < 20; ++i) {
        auto parsed = scrivi::util::parseJson(groundOf("\"v" + std::to_string(i) + "\""));
        for (std::size_t k = 0; k < parsed.value().arraySize("primitives"); ++k)
            if (parsed.value().arrayItem("primitives", k).contains("innerArcs")) ++withArcs;
    }
    CHECK(withArcs > 20);
}

TEST_CASE("Ground: some rings carry a short run of outer ticks and an outer arc — never ticks round a whole ring", "[keep][ground]") {
    int marked = 0;
    for (int i = 0; i < 20; ++i) {
        auto parsed = scrivi::util::parseJson(groundOf("\"t" + std::to_string(i) + "\""));
        for (std::size_t k = 0; k < parsed.value().arraySize("primitives"); ++k) {
            const auto p = parsed.value().arrayItem("primitives", k);
            if (!p.contains("ticks")) continue;
            ++marked;
            const auto t = p.getSubDoc("ticks");
            CHECK(t.getInt("count") * t.getDouble("step") <= 1.3);   // one short sector: not a dial
            CHECK(t.getDouble("from") > p.getDouble("r"));            // outside the ring
            CHECK(p.getSubDoc("outerArc").getDouble("radius") > t.getDouble("to"));
            CHECK(p.getDouble("rotation") != 0.0);
        }
    }
    CHECK(marked > 5);
}

TEST_CASE("Ground: an unknown complexity is refused", "[keep][ground]") {
    const char* raw = scrivi_keep_ground(R"({"membership":[],"complexity":"baroque"})");
    auto d = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    CHECK_FALSE(d.value().getBool("ok"));
}

// EP-061 S6b (SP-253, T-0737): the Weave's network through the C ABI.
namespace {
std::string weaveOf(const std::string& membership, const std::string& density = "normal") {
    const std::string in = R"({"membership":[)" + membership + R"(],"density":")" + density + R"("})";
    return ok(scrivi_keep_weave(in.c_str())).dump(0);
}
}  // namespace

TEST_CASE("Weave: the same membership gives the same network, whatever the order or repeats; its own seed", "[keep][weave]") {
    const std::string abc = weaveOf(R"("a","b","c")");
    CHECK(weaveOf(R"("c","a","b")") == abc);
    CHECK(weaveOf(R"("b","c","a","a")") == abc);
    CHECK(weaveOf(R"("a","b")") != abc);
    CHECK(weaveOf(R"("a","b","c")", "dense") != abc);
}

TEST_CASE("Weave: density sets the paths, never the number of works; the empty Keep is fuller (Q2)", "[keep][weave]") {
    auto count = [](const std::string& w) { return scrivi::util::parseJson(w).value().arraySize("paths"); };
    CHECK(count(weaveOf(R"("a")", "sparse")) <= 4);
    CHECK(count(weaveOf(R"("a")", "normal")) >= 5);
    CHECK(count(weaveOf(R"("a")", "normal")) <= 7);
    CHECK(count(weaveOf(R"("a","b","c","d","e","f","g","h")", "normal")) <= 7);   // eight works, still Normal's paths
    CHECK(count(weaveOf(R"("a")", "dense")) >= 8);
    CHECK(scrivi::util::parseJson(weaveOf("")).value().getBool("empty"));
    CHECK(count(weaveOf("")) >= 7);
}

TEST_CASE("Weave: mostly loops; runs orthogonal or 45°; nodes only where paths join; subtle motion (K20, Q1, Q4)", "[keep][weave]") {
    int loops = 0, open = 0, termini = 0, offscreen = 0, bridges = 0, nodes = 0;
    for (int i = 0; i < 40; ++i) {
        auto parsed = scrivi::util::parseJson(weaveOf("\"w" + std::to_string(i) + "\""));
        const auto& w = parsed.value();
        std::vector<std::vector<double>> pts;
        for (std::size_t k = 0; k < w.arraySize("paths"); ++k) {
            const auto p = w.arrayItem("paths", k);
            const auto xy = p.getDoubleArray("points");
            pts.push_back(xy);
            REQUIRE(xy.size() >= 4);
            const std::string kind = p.getString("kind");
            (p.getBool("closed") ? loops : open)++;
            CHECK(p.getBool("closed") == (kind == "loop"));
            termini += kind == "terminus"; offscreen += kind == "offscreen"; bridges += kind == "bridge";
            for (double v : xy) { CHECK(v >= -0.126); CHECK(v <= 1.126); }   // at most one cell beyond the edge
            if (kind == "offscreen") {
                const double x = xy[xy.size() - 2], y = xy.back();
                CHECK((x < 0 || x > 1 || y < 0 || y > 1));
            }
            for (std::size_t j = 2; j + 1 < xy.size(); j += 2) {   // each step: orthogonal, 45°, or a chord of a rounded turn
                const double dx = std::fabs(xy[j] - xy[j - 2]), dy = std::fabs(xy[j + 1] - xy[j - 1]);
                const bool lattice = dx < 1e-6 || dy < 1e-6 || std::fabs(dx - dy) < 1e-6;
                CHECK((lattice || (dx < 0.126 && dy < 0.126)));
            }
        }
        for (std::size_t k = 0; k < w.arraySize("nodes"); ++k) {   // a node lies ON every path it joins
            ++nodes;
            const auto n = w.arrayItem("nodes", k);
            const auto joined = n.getDoubleArray("paths");
            CHECK(joined.size() >= 2);
            for (double idx : joined) {
                const auto& xy = pts[std::size_t(idx)];
                bool on = false;
                for (std::size_t j = 0; j + 1 < xy.size(); j += 2)
                    on = on || (std::fabs(xy[j] - n.getDouble("x")) < 1e-4 && std::fabs(xy[j + 1] - n.getDouble("y")) < 1e-4);
                CHECK(on);
            }
        }
        double sum = 0;
        for (std::size_t k = 0; k < w.arraySize("motion"); ++k) {
            const auto m = w.arrayItem("motion", k);
            sum += std::hypot(m.getDouble("ax"), m.getDouble("ay"));
        }
        CHECK(sum <= 0.0121);   // a tether of 1.2 % at most
    }
    CHECK(loops > open);   // closed loops predominate
    CHECK(termini > 0);
    CHECK(offscreen > 0);
    CHECK(bridges > 0);
    CHECK(nodes >= 40);
}

TEST_CASE("Weave: loops interlace — most cross another loop (user, 2026-11-30: \"More overlap between loops\")", "[keep][weave]") {
    auto crosses = [](const std::vector<double>& a, const std::vector<double>& b) {
        auto seg = [](const std::vector<double>& p, std::size_t i) {   // closed: segment i, wrapping
            const std::size_t n = p.size() / 2, j = (i + 1) % n;
            return std::array<double, 4>{p[2 * i], p[2 * i + 1], p[2 * j], p[2 * j + 1]};
        };
        for (std::size_t i = 0; i < a.size() / 2; ++i)
            for (std::size_t j = 0; j < b.size() / 2; ++j) {
                const auto s = seg(a, i), t = seg(b, j);
                const double rx = s[2] - s[0], ry = s[3] - s[1], qx = t[2] - t[0], qy = t[3] - t[1], den = rx * qy - ry * qx;
                if (std::fabs(den) < 1e-9) continue;
                const double u = ((t[0] - s[0]) * qy - (t[1] - s[1]) * qx) / den, v = ((t[0] - s[0]) * ry - (t[1] - s[1]) * rx) / den;
                if (u > 0 && u < 1 && v > 0 && v < 1) return true;
            }
        return false;
    };
    int loops = 0, crossing = 0;
    for (int i = 0; i < 40; ++i) {
        auto parsed = scrivi::util::parseJson(weaveOf("\"x" + std::to_string(i) + "\""));
        std::vector<std::vector<double>> ls;
        for (std::size_t k = 0; k < parsed.value().arraySize("paths"); ++k)
            if (parsed.value().arrayItem("paths", k).getBool("closed")) ls.push_back(parsed.value().arrayItem("paths", k).getDoubleArray("points"));
        for (std::size_t a = 0; a < ls.size(); ++a) {
            ++loops;
            for (std::size_t b = 0; b < ls.size(); ++b)
                if (a != b && crosses(ls[a], ls[b])) { ++crossing; break; }
        }
    }
    CHECK(crossing * 10 >= loops * 7);   // at least 70 % of loops cross another
}

TEST_CASE("Weave: an unknown density is refused", "[keep][weave]") {
    const char* raw = scrivi_keep_weave(R"({"membership":[],"density":"baroque"})");
    auto d = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    CHECK_FALSE(d.value().getBool("ok"));
}

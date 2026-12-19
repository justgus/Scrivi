// EP-063 S5a (SP-265, T-0789): Yggdrasil — the tree and the season through the C ABI (AC-H08, AC-H09; Sprint Q2–Q4, Q6).

#include <catch2/catch_test_macros.hpp>
#include <catch2/matchers/catch_matchers_floating_point.hpp>

#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <cmath>
#include <cstdint>
#include <string>
#include <vector>

using scrivi::util::JsonDoc;

namespace {

JsonDoc result(const char* raw) {
    REQUIRE(raw != nullptr);
    auto parsed = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    INFO("envelope: " << parsed.value().dump());
    REQUIRE(parsed.value().getBool("ok"));
    return parsed.value().getSubDoc("result");
}

bool refused(const char* raw) {
    auto parsed = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    return parsed.ok() && !parsed.value().getBool("ok");
}

JsonDoc treeOf(const std::string& id, const std::string& detail = "balanced") {
    const std::string in = R"({"penNameID":")" + id + R"(","detail":")" + detail + R"("})";
    return result(scrivi_hall_tree(in.c_str()));
}

JsonDoc seasonOf(const std::string& date, const std::string& hemisphere = "northern") {
    const std::string in = R"({"date":")" + date + R"(","hemisphere":")" + hemisphere + R"("})";
    return result(scrivi_hall_season(in.c_str()));
}

// The tree without its bounds: only seeded numbers and rounding, no trigonometry — the same bytes on every platform.
std::string structure(const JsonDoc& t) {
    std::string s;
    for (std::size_t i = 0; i < t.arraySize("limbs"); ++i) s += t.arrayItem("limbs", i).dump(0);
    return s + t.getSubDoc("sites").dump(0);
}

std::uint64_t fnv(const std::string& s) {
    std::uint64_t h = 1469598103934665603ULL;
    for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
    return h;
}

// A limb's majors — everything but its bark, which detail adds to.
std::vector<std::string> majors(const JsonDoc& t) {
    std::vector<std::string> out;
    for (std::size_t i = 0; i < t.arraySize("limbs"); ++i) {
        const JsonDoc l = t.arrayItem("limbs", i);
        if (l.getInt("level") > 2) continue;
        out.push_back(std::to_string(l.getInt("level")) + (l.getBool("root") ? "r " : "b ") + std::to_string(l.getDouble("at")) +
                      " " + std::to_string(l.getDouble("angle")) + " " + std::to_string(l.getDouble("length")) + " " +
                      std::to_string(l.getDouble("width")) + " " + std::to_string(l.getDouble("curve")));
    }
    return out;
}

// HallTree.hpp's normative rule, once, for the tests: how many leaves are out, buds showing, blossoms open.
struct Visible { int leaves = 0, buds = 0, blossoms = 0, turned = 0; std::vector<char> state; };

Visible visible(const JsonDoc& sites, const JsonDoc& season) {
    const auto emerge = sites.getDoubleArray("emerge"), drop = sites.getDoubleArray("drop"),
               blossom = sites.getDoubleArray("blossom"), turn = sites.getDoubleArray("turn");
    const double bud = season.getDouble("bud"), leafOut = season.getDouble("leafOut"), bloom = season.getDouble("blossom"),
                 turning = season.getDouble("turn"), fall = season.getDouble("fall");
    Visible v;
    for (std::size_t i = 0; i < emerge.size(); ++i) {
        const bool out = emerge[i] < leafOut && fall < drop[i];
        const bool budding = emerge[i] < bud && emerge[i] >= leafOut;
        const bool open = blossom[i] < bloom;
        const bool turned = out && (turning - turn[i]) / 0.25 >= 0.5;
        v.leaves += out; v.buds += budding; v.blossoms += open; v.turned += turned;
        v.state.push_back(static_cast<char>(out | budding << 1 | open << 2 | turned << 3));
    }
    return v;
}

}  // namespace

TEST_CASE("Hall tree: one ID, one tree on every platform; another ID, another tree (AC-H08, Q3)", "[hall][tree]") {
    const std::string a = structure(treeOf("pen-a"));
    CHECK(structure(treeOf("pen-a")) == a);
    CHECK(structure(treeOf("pen-b")) != a);
    // ⚠️ Golden: a change here changes every writer's tree. Only change it on purpose (and after a render study).
    CHECK(fnv(structure(treeOf("golden-pen-name", "balanced"))) == 0xdab0be493db4da10ULL);
}

TEST_CASE("Hall tree: detail adds, never moves the roots, the trunk or the major branches (Q4)", "[hall][tree]") {
    for (const char* id : {"pen-a", "pen-b", "3F2A-uuid-like"}) {
        const JsonDoc simple = treeOf(id, "simple"), balanced = treeOf(id, "balanced"), rich = treeOf(id, "rich");
        CHECK(majors(simple) == majors(balanced));
        CHECK(majors(rich) == majors(balanced));
        CHECK(simple.arraySize("limbs") < balanced.arraySize("limbs"));
        CHECK(balanced.arraySize("limbs") < rich.arraySize("limbs"));
        const auto leaves = [](const JsonDoc& t) { return t.getSubDoc("sites").getDoubleArray("emerge").size(); };
        INFO(leaves(simple) << " / " << leaves(balanced) << " / " << leaves(rich) << " leaves");
        CHECK(leaves(simple) >= 300);
        CHECK(leaves(rich) <= 8000);   // what a renderer can draw (S5b: every frame)
    }
}

TEST_CASE("Hall tree: roots and crown inside the bounds; parents before children; thresholds inside 0–1", "[hall][tree]") {
    for (int k = 0; k < 12; ++k) {
        const JsonDoc t = treeOf("pen-" + std::to_string(k), k % 3 == 0 ? "simple" : k % 3 == 1 ? "balanced" : "rich");
        const JsonDoc b = t.getSubDoc("bounds");
        const double minX = b.getDouble("minX"), minY = b.getDouble("minY"), maxX = b.getDouble("maxX"),
                     maxY = b.getDouble("maxY");
        CHECK(minY < -250);   // the crown above the foot
        CHECK(maxY > 20);     // the roots below it (H13.9: mandatory)
        // Walk the frames as HallTree.hpp defines them, independently of the core.
        struct F { double x, y, turn; };
        std::vector<F> f;
        std::vector<JsonDoc> limbs;
        int roots = 0;
        for (std::size_t i = 0; i < t.arraySize("limbs"); ++i) {
            JsonDoc l = t.arrayItem("limbs", i);
            const int p = l.getInt("parent");
            REQUIRE(p < static_cast<int>(i));
            roots += l.getBool("root") && p < 0;
            if (p < 0) f.push_back({0, 0, l.getDouble("angle")});
            else {
                const JsonDoc& q = limbs[static_cast<std::size_t>(p)];
                const double at = l.getDouble("at"), cu = q.getDouble("curve"), len = q.getDouble("length");
                const double lx = cu * len * at * at, ly = -len * at, c = std::cos(f[p].turn), s = std::sin(f[p].turn);
                f.push_back({f[p].x + lx * c - ly * s, f[p].y + lx * s + ly * c, f[p].turn + std::atan(2 * cu * at) + l.getDouble("angle")});
            }
            limbs.push_back(std::move(l));
        }
        CHECK(roots >= 11);
        for (std::size_t i = 0; i < limbs.size(); ++i) {
            const double cu = limbs[i].getDouble("curve"), len = limbs[i].getDouble("length");
            const double x = f[i].x + (cu * len) * std::cos(f[i].turn) + len * std::sin(f[i].turn);
            const double y = f[i].y + (cu * len) * std::sin(f[i].turn) - len * std::cos(f[i].turn);
            CHECK(x >= minX); CHECK(x <= maxX); CHECK(y >= minY); CHECK(y <= maxY);
        }
        const JsonDoc sites = t.getSubDoc("sites");
        for (const char* key : {"emerge", "turn", "drop", "blossom"})
            for (double v : sites.getDoubleArray(key)) { CHECK(v > 0); CHECK(v < 1); }
        for (double v : sites.getDoubleArray("limb")) CHECK(v < static_cast<double>(limbs.size()));
    }
}

TEST_CASE("Hall tree: an empty ID or an unknown detail is refused", "[hall][tree]") {
    CHECK(refused(scrivi_hall_tree(R"({"penNameID":""})")));
    CHECK(refused(scrivi_hall_tree(R"({"penNameID":"a","detail":"baroque"})")));
    CHECK(refused(scrivi_hall_tree("[]")));
}

TEST_CASE("Hall season: the year's shape — bare winter, spring blossom, full summer, autumn turning (AC-H09)", "[hall][tree]") {
    const JsonDoc sites = treeOf("pen-a").getSubDoc("sites");
    const std::size_t n = sites.getDoubleArray("emerge").size();
    const Visible jan = visible(sites, seasonOf("2026-01-15")), apr = visible(sites, seasonOf("2026-04-12")),
                  jul = visible(sites, seasonOf("2026-07-15")), oct = visible(sites, seasonOf("2026-10-20")),
                  dec = visible(sites, seasonOf("2026-12-20"));
    CHECK(jan.leaves == 0);
    CHECK(dec.leaves == 0);
    CHECK(apr.blossoms > 0);
    CHECK(apr.leaves > 0);
    CHECK(apr.leaves < static_cast<int>(n));   // unfolding, leaf by leaf
    CHECK(jul.leaves == static_cast<int>(n));
    CHECK(jul.blossoms == 0);
    CHECK(jul.turned == 0);
    CHECK(oct.turned > 0);
    CHECK(oct.leaves < static_cast<int>(n));   // falling, leaf by leaf
    CHECK(oct.leaves > 0);
}

TEST_CASE("Hall season: continuous through the year, its turn and a leap day — nothing visible jumps (AC-H09)", "[hall][tree]") {
    const JsonDoc sites = treeOf("pen-b", "simple").getSubDoc("sites");
    const std::size_t n = sites.getDoubleArray("emerge").size();
    // Every six hours through 2027 into 2028, past 29 February: at most 4 % of the sites change between two readings.
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    std::vector<char> last;
    int worst = 0;
    for (int y : {2027, 2028})
        for (int m = 1; m <= (y == 2027 ? 12 : 3); ++m)
            for (int d = 1; d <= days[m - 1] + (y == 2028 && m == 2 ? 1 : 0); ++d)
                for (int h : {0, 6, 12, 18}) {
                    char date[64];   // GCC sizes each int field at its widest
                    std::snprintf(date, sizeof date, "%04d-%02d-%02dT%02d:00", y, m, d, h);
                    const Visible v = visible(sites, seasonOf(date));
                    if (!last.empty()) {
                        int changed = 0;
                        for (std::size_t i = 0; i < n; ++i) changed += v.state[i] != last[i];
                        worst = std::max(worst, changed);
                    }
                    last = v.state;
                }
    INFO("the most sites changed in six hours: " << worst << " of " << n);
    CHECK(worst <= static_cast<int>(n) / 25);
    // The turn of the year itself: the last minute of one, the first of the next.
    CHECK(visible(sites, seasonOf("2027-12-31T23:59")).state == visible(sites, seasonOf("2028-01-01T00:00")).state);
}

TEST_CASE("Hall season: the Southern Hemisphere is the Northern half a year on; its only inputs are date and hemisphere", "[hall][tree]") {
    for (const char* date : {"2026-01-10", "2026-04-01T08:30", "2026-07-20", "2026-10-31T23:00"}) {
        const double north = seasonOf(date).getDouble("month"), south = seasonOf(date, "southern").getDouble("month");
        CHECK_THAT(south, Catch::Matchers::WithinAbs(std::fmod(north + 6, 12), 1e-4));
    }
    CHECK(seasonOf("2026-07-15", "southern").getDouble("leafOut") == 0);   // a southern July is bare
    CHECK_THAT(seasonOf("2028-12-31T12:00").getDouble("position"), Catch::Matchers::WithinAbs(365.5 / 366, 1e-6));
}

TEST_CASE("Hall season: a malformed or impossible date, or an unknown hemisphere, is refused", "[hall][tree]") {
    for (const char* in : {R"({"date":"2026-02-29"})", R"({"date":"2026-13-01"})", R"({"date":"yesterday"})",
                           R"({"date":"2026-01-01T24:00"})", R"({"date":"2026-1-1"})", R"({"date":"2026-01-01","hemisphere":"east"})"})
        CHECK(refused(scrivi_hall_season(in)));
    CHECK(result(scrivi_hall_season(R"({"date":"2028-02-29"})")).getDouble("position") > 0);
}

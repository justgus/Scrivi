// EP-069 S3 (SP-286, T-0868): the Group presenter's geometry through the C ABI (SP-286 Q1). The expectations are the Mac's own
// (`GroupPresenterGeometryTests`, SP-269 Q3, Q4, Q6), which held when the geometry was Swift's.

#include <catch2/catch_approx.hpp>
#include <catch2/catch_test_macros.hpp>

#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <string>
#include <vector>

using scrivi::util::JsonDoc;

namespace {

JsonDoc geometry(const std::string& in) {
    const char* raw = scrivi_group_geometry(in.c_str());
    REQUIRE(raw != nullptr);
    auto parsed = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    INFO("envelope: " << parsed.value().dump());
    REQUIRE(parsed.value().getBool("ok"));
    return parsed.value().getSubDoc("result");
}

bool refused(const std::string& in) {
    const char* raw = scrivi_group_geometry(in.c_str());
    auto parsed = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    return parsed.ok() && !parsed.value().getBool("ok", true);
}

std::string covers(int n, double w) {
    std::string s = "[";
    for (int i = 0; i < n; ++i) { s += (i ? "," : "") + std::to_string(w); }
    return s + "]";
}

JsonDoc line(int n, double maxWidth = 400) {
    return geometry(R"({"widths":)" + covers(n, 80) + R"(,"gap":8,"maxWidth":)" + std::to_string(maxWidth) + "}");
}

JsonDoc turned(double rotation, int n = 10) {
    return geometry(R"({"widths":)" + covers(n, 80) + R"(,"gap":8,"maxWidth":400,"rotation":)" + std::to_string(rotation) + "}");
}

}  // namespace

TEST_CASE("Group geometry: side by side while they fit; overlap past the width; a carousel below 30 %, a line only above 38 %",
          "[arcade][group]") {
    const JsonDoc fits = line(3);
    CHECK_FALSE(fits.contains("step"));
    CHECK(fits.getDouble("width") == 256);
    CHECK(fits.getDouble("exposed") == 1);
    CHECK_FALSE(fits.getBool("carouselFromLine"));
    CHECK(fits.getDoubleArray("lineXs") == std::vector<double>{0, 88, 176});

    const JsonDoc overlap = line(6);
    CHECK(overlap.getDouble("width") == 400);
    CHECK(overlap.getDouble("step") == 64);
    CHECK_FALSE(overlap.getBool("carouselFromLine"));
    CHECK(overlap.getDoubleArray("lineXs") == std::vector<double>{0, 64, 128, 192, 256, 320});   // the first in front, at 0

    const JsonDoc crowded = line(15);   // 320 / 14 ≈ 23 → 29 %
    CHECK(crowded.getDouble("exposed") < 0.30);
    CHECK(crowded.getBool("carouselFromLine"));
    const JsonDoc between = line(12);   // 320 / 11 ≈ 29 → 36 %: hysteresis
    CHECK_FALSE(between.getBool("carouselFromLine"));
    CHECK(between.getBool("carouselFromCarousel"));

    CHECK(geometry(R"({"widths":[80],"gap":8,"maxWidth":40})").getDouble("width") == 80);   // one cover never squeezed
    CHECK(line(3).getDouble("radius") == Catch::Approx((256 - 60) / 2.0));                  // the front centred, sides inside
    const JsonDoc none = geometry(R"({"widths":[],"gap":8,"maxWidth":400,"rotation":3})");
    CHECK(none.getDouble("width") == 0);
    CHECK(none.getInt("front") == 0);
}

TEST_CASE("Group geometry: the ring — offsets the short way round, the front's index from a rotation", "[arcade][group]") {
    CHECK(turned(0).getDoubleArray("offsets")[9] == -1);   // just behind on the left
    CHECK(turned(9).getDoubleArray("offsets")[1] == 2);
    CHECK(turned(0).getDoubleArray("offsets")[5] == 5);    // the back
    CHECK(turned(-1).getInt("front") == 9);
    CHECK(turned(12.4).getInt("front") == 2);
    CHECK(turned(2.5).getInt("front") == 3);               // half away from zero, as the Mac's `rounded()`
    CHECK(turned(0.25).getDoubleArray("offsets")[0] == Catch::Approx(-0.25));   // turning is continuous
    CHECK_FALSE(line(3).contains("front"));                // no rotation asked, none given
}

TEST_CASE("Group geometry: bad input refused", "[arcade][group]") {
    CHECK(refused("[]"));
    CHECK(refused(R"({"widths":[80,"x"],"gap":8,"maxWidth":400})"));
    CHECK(refused(R"({"widths":[-1],"gap":8,"maxWidth":400})"));
    CHECK(refused(R"({"widths":[80],"gap":-8,"maxWidth":400})"));
    CHECK(refused(R"({"widths":[80],"gap":8,"maxWidth":400,"rotation":"front"})"));
}

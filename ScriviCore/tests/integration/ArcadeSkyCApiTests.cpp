// EP-064 S7 (SP-274, T-0828, T-0829): the Arcade's sky through the C ABI (AC-A12–AC-A15; Sprint Q2–Q9).
//
// FIXTURES: JPL Horizons, observer tables, fetched 2026-12-09 (scratchpad script; the query for each row):
//   https://ssd.jpl.nasa.gov/api/horizons.api?format=text&COMMAND='10' (Sun) or '301' (Moon)&EPHEM_TYPE='OBSERVER'
//   &CENTER='coord@399'&COORD_TYPE='GEODETIC'&SITE_COORD='<lon>,<lat>,0'&TLIST='<YYYY-MM-DD HH:MM>'&TLIST_TYPE='CAL'
//   &TIME_TYPE='UT'&QUANTITIES='4,10'&APPARENT='REFRACTED'&ANG_FORMAT='DEG'&EXTRA_PREC='YES'
// Rise and set: the same for the Sun with START_TIME / STOP_TIME over the day, STEP_SIZE='1m', R_T_S_ONLY='YES' — the upper
// limb on the refracted horizon. ⚠️ Rows below −1° are APPARENT='AIRLESS': below the horizon the sky fades refraction out
// (nothing there is seen through the air), where Horizons keeps applying its formula (+0.65° at −6°).

#include <catch2/catch_test_macros.hpp>

#include "arcade/ArcadeSky.hpp"
#include "scrivi/scrivi.h"
#include "util/Json.hpp"

#include <cmath>
#include <numbers>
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

std::string refusal(const char* raw) {
    auto parsed = scrivi::util::parseJson(raw);
    scrivi_free(raw);
    REQUIRE(parsed.ok());
    REQUIRE_FALSE(parsed.value().getBool("ok"));
    return parsed.value().getSubDoc("error").getString("detail");
}

JsonDoc skyAt(const std::string& instant, double lat, double lon, const std::string& extra = "") {
    const std::string in = R"({"instant":")" + instant + R"(","reference":{"latitude":)" + std::to_string(lat) +
                           R"(,"longitude":)" + std::to_string(lon) + "}" + extra + "}";
    return result(scrivi_arcade_sky(in.c_str()));
}

JsonDoc simplifiedAt(const std::string& instant, int offsetMinutes) {
    const std::string in = R"({"instant":")" + instant + R"(","utcOffsetMinutes":)" + std::to_string(offsetMinutes) + "}";
    return result(scrivi_arcade_sky(in.c_str()));
}

JsonDoc bodyOf(const JsonDoc& sky, const std::string& id) {
    for (std::size_t i = 0; i < sky.arraySize("bodies"); ++i)
        if (sky.arrayItem("bodies", i).getString("id") == id) return sky.arrayItem("bodies", i);
    FAIL("no body " << id);
    return {};
}

constexpr double kRad = std::numbers::pi / 180;
double separation(double alt1, double az1, double alt2, double az2) {   // degrees on the sky
    const double c = std::sin(alt1 * kRad) * std::sin(alt2 * kRad) + std::cos(alt1 * kRad) * std::cos(alt2 * kRad) * std::cos((az1 - az2) * kRad);
    return std::acos(std::clamp(c, -1.0, 1.0)) / kRad;
}

std::string iso(int64_t unixSeconds) {
    const int64_t days = unixSeconds / 86400, secs = unixSeconds % 86400;
    // civil from days (H. Hinnant)
    const int64_t z = days + 719468, era = z / 146097, doe = z - era * 146097;
    const int64_t yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365, doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    const int64_t mp = (5 * doy + 2) / 153, d = doy - (153 * mp + 2) / 5 + 1, m = mp < 10 ? mp + 3 : mp - 9, y = yoe + era * 400 + (m <= 2);
    char buf[96];   // GCC sizes every field at its widest
    std::snprintf(buf, sizeof buf, "%04lld-%02lld-%02lldT%02lld:%02lld:%02lldZ", (long long)y, (long long)m, (long long)d,
                  (long long)(secs / 3600), (long long)(secs / 60 % 60), (long long)(secs % 60));
    return buf;
}

int64_t unixOf(const std::string& s) {   // "YYYY-MM-DDTHH:MM:SSZ"
    int y, mo, d, h, mi, se;
    std::sscanf(s.c_str(), "%d-%d-%dT%d:%d:%dZ", &y, &mo, &d, &h, &mi, &se);
    y -= mo <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (era * 146097 + doe - 719468) * 86400 + h * 3600 + mi * 60 + se;
}

struct Position { const char* site; const char* body; double lat, lon; const char* instant; double altitude, azimuth, illuminated; };
const Position kHorizons[] = {
    {"newYork", "sun", 40.7128, -74.0060, "2026-03-20T10:30:00Z", -6.382815, 84.571788, 1.00000},
    {"newYork", "sun", 40.7128, -74.0060, "2026-03-20T23:30:00Z", -4.959424, 274.471463, 1.00000},
    {"newYork", "sun", 40.7128, -74.0060, "2026-05-16T04:00:00Z", -28.970391, 345.836642, 1.00000},
    {"newYork", "sun", 40.7128, -74.0060, "2026-05-25T20:00:00Z", 45.992268, 257.985395, 1.00000},
    {"newYork", "sun", 40.7128, -74.0060, "2026-05-31T04:00:00Z", -26.148215, 346.125199, 1.00000},
    {"newYork", "sun", 40.7128, -74.0060, "2026-06-21T16:00:00Z", 68.886087, 140.487755, 1.00000},
    {"newYork", "sun", 40.7128, -74.0060, "2026-12-21T04:00:00Z", -69.344989, 322.673187, 1.00000},
    {"newYork", "moon", 40.7128, -74.0060, "2026-03-20T10:30:00Z", -11.745180, 66.456946, 0.02644},
    {"newYork", "moon", 40.7128, -74.0060, "2026-03-20T23:30:00Z", 19.508161, 270.509700, 0.04609},
    {"newYork", "moon", 40.7128, -74.0060, "2026-05-16T04:00:00Z", -29.046659, 357.844512, 0.00840},
    {"newYork", "moon", 40.7128, -74.0060, "2026-05-25T20:00:00Z", 10.300079, 104.293940, 0.74378},
    {"newYork", "moon", 40.7128, -74.0060, "2026-05-31T04:00:00Z", 21.345294, 170.141293, 0.99720},
    {"newYork", "moon", 40.7128, -74.0060, "2026-06-21T16:00:00Z", -9.771374, 83.601324, 0.48344},
    {"newYork", "moon", 40.7128, -74.0060, "2026-12-21T04:00:00Z", 57.507847, 244.277612, 0.87602},
    {"longyearbyen", "sun", 78.2232, 15.6267, "2026-06-21T22:00:00Z", 12.099735, 346.088835, 1.00000},
    {"longyearbyen", "sun", 78.2232, 15.6267, "2026-12-21T11:00:00Z", -11.664464, 181.045214, 1.00000},
    {"longyearbyen", "moon", 78.2232, 15.6267, "2026-06-21T22:00:00Z", 0.005110, 255.972652, 0.50330},
    {"longyearbyen", "moon", 78.2232, 15.6267, "2026-12-21T11:00:00Z", 13.531536, 38.897283, 0.89998},
    {"sydney", "sun", -33.8688, 151.2093, "2026-09-01T02:00:00Z", 47.812722, 358.270281, 1.00000},
    {"sydney", "sun", -33.8688, 151.2093, "2026-09-01T12:00:00Z", -53.078795, 232.525014, 1.00000},
    {"sydney", "moon", -33.8688, 151.2093, "2026-09-01T02:00:00Z", -48.402990, 252.839223, 0.83703},
    {"sydney", "moon", -33.8688, 151.2093, "2026-09-01T12:00:00Z", 0.911637, 68.758573, 0.79266},
    {"apia", "sun", -13.8333, -171.7667, "2026-07-01T00:00:00Z", 52.378264, 348.990644, 1.00000},
    {"apia", "sun", -13.8333, -171.7667, "2026-07-01T12:00:00Z", -78.473524, 35.575823, 1.00000},
    {"apia", "moon", -13.8333, -171.7667, "2026-07-01T00:00:00Z", -51.207989, 187.309521, 0.99026},
    {"apia", "moon", -13.8333, -171.7667, "2026-07-01T12:00:00Z", 75.383470, 135.223720, 0.97840},
    {"quito", "sun", -0.2299, -78.5249, "2026-03-20T17:00:00Z", 84.626237, 87.161637, 1.00000},
    {"quito", "moon", -0.2299, -78.5249, "2026-03-20T17:00:00Z", 62.741531, 62.465498, 0.03821}
};

struct RiseSet { const char* site; double lat, lon; const char* event; const char* instant; };
const RiseSet kRiseSet[] = {
    {"newYork", 40.7128, -74.0060, "set", "2026-06-21T00:31:00Z"},
    {"newYork", 40.7128, -74.0060, "rise", "2026-06-21T09:26:00Z"},
    {"newYorkWinter", 40.7128, -74.0060, "rise", "2026-12-21T12:17:00Z"},
    {"newYorkWinter", 40.7128, -74.0060, "set", "2026-12-21T21:32:00Z"},
    {"sydney", -33.8688, 151.2093, "set", "2026-09-01T07:37:00Z"},
    {"sydney", -33.8688, 151.2093, "rise", "2026-09-01T20:13:00Z"}
};

const Position& fixture(const std::string& site, const std::string& body, const std::string& instant) {
    for (const auto& p : kHorizons)
        if (site == p.site && body == p.body && instant == p.instant) return p;
    FAIL("no fixture");
    return kHorizons[0];
}

}  // namespace

TEST_CASE("arcade sky: the Sun and the Moon match JPL Horizons within Q3's tolerances", "[arcade][sky]") {
    for (const auto& p : kHorizons) {
        const auto b = bodyOf(skyAt(p.instant, p.lat, p.lon), p.body);
        INFO(p.site << " " << p.body << " " << p.instant << ": alt " << b.getDouble("altitude") << " vs " << p.altitude
                    << ", az " << b.getDouble("azimuth") << " vs " << p.azimuth);
        const double sep = separation(b.getDouble("altitude"), b.getDouble("azimuth"), p.altitude, p.azimuth);
        CHECK(sep <= (std::string(p.body) == "sun" ? 0.05 : 0.2));
        CHECK(std::abs(b.getDouble("illuminatedFraction") - p.illuminated) <= 0.01);
    }
}

TEST_CASE("arcade sky: sunrise and sunset within two minutes of Horizons", "[arcade][sky]") {
    for (const auto& r : kRiseSet) {
        const int64_t expected = unixOf(r.instant);
        // The upper limb on the refracted horizon: the apparent centre at minus the semi-diameter.
        const auto limb = [&](int64_t t) {
            const auto s = bodyOf(skyAt(iso(t), r.lat, r.lon), "sun");
            return s.getDouble("altitude") + s.getDouble("angularDiameter") / 2;
        };
        const bool rising = std::string(r.event) == "rise";
        int64_t found = 0;
        for (int64_t t = expected - 20 * 60; t < expected + 20 * 60; t += 10) {
            const double a = limb(t), b = limb(t + 10);
            if ((rising && a < 0 && b >= 0) || (!rising && a >= 0 && b < 0)) { found = t + 10; break; }
        }
        INFO(r.site << " " << r.event << " " << r.instant << " → " << iso(found));
        REQUIRE(found != 0);
        CHECK(std::llabs(found - expected) <= 120);
    }
}

TEST_CASE("arcade sky: AC-A13's cases are coherent", "[arcade][sky]") {
    SECTION("midnight in December: night, the Sun far below") {
        const auto s = skyAt("2026-12-21T04:00:00Z", 40.7128, -74.006);
        CHECK(s.getString("twilight") == "night");
        CHECK_FALSE(s.getBool("simplified"));
        CHECK(bodyOf(s, "sun").getDouble("altitude") < -18);
    }
    SECTION("each twilight in turn through a March dawn, never skipping one") {
        const std::vector<std::string> order = {"night", "astronomical", "nautical", "civil", "day"};
        std::size_t at = 0;
        for (int64_t t = unixOf("2026-03-20T08:30:00Z"); t <= unixOf("2026-03-20T11:30:00Z"); t += 60) {
            const auto tw = skyAt(iso(t), 40.7128, -74.006).getString("twilight");
            if (tw != order[at]) { REQUIRE(at + 1 < order.size()); CHECK(tw == order[++at]); }
        }
        CHECK(at == order.size() - 1);
    }
    SECTION("the Moon by day, and below the horizon") {
        const auto day = skyAt("2026-05-25T20:00:00Z", 40.7128, -74.006);
        CHECK(bodyOf(day, "sun").getDouble("altitude") > 0);
        CHECK(bodyOf(day, "moon").getDouble("altitude") > 0);
        CHECK(fixture("newYork", "moon", "2026-05-25T20:00:00Z").altitude > 0);
        const auto below = skyAt("2026-05-16T04:00:00Z", 40.7128, -74.006);
        CHECK(bodyOf(below, "moon").getDouble("altitude") < 0);
        CHECK(bodyOf(below, "moon").getDouble("illuminatedFraction") < 0.03);   // new
        CHECK(bodyOf(skyAt("2026-05-31T04:00:00Z", 40.7128, -74.006), "moon").getDouble("illuminatedFraction") > 0.97);   // full
    }
    SECTION("polar day and polar night at Longyearbyen") {
        for (int h = 0; h < 24; ++h) {
            const std::string hh = (h < 10 ? "0" : "") + std::to_string(h);
            CHECK(bodyOf(skyAt("2026-06-21T" + hh + ":00:00Z", 78.2232, 15.6267), "sun").getDouble("altitude") > 0);
            const auto winter = skyAt("2026-12-21T" + hh + ":00:00Z", 78.2232, 15.6267);
            CHECK(bodyOf(winter, "sun").getDouble("altitude") < 0);
            CHECK(winter.getString("twilight") != "day");
            CHECK(winter.getString("twilight") != "civil");   // the Sun is at best ~11.7° down at noon: nautical
        }
    }
    SECTION("the southern hemisphere: the noon Sun stands in the north") {
        const auto s = bodyOf(skyAt("2026-09-01T02:00:00Z", -33.8688, 151.2093), "sun");
        CHECK(s.getDouble("altitude") > 30);
        CHECK((s.getDouble("azimuth") < 30 || s.getDouble("azimuth") > 330));
    }
    SECTION("DST: one instant written either side of the clock change gives one sky; utcOffsetMinutes is ignored") {
        const auto a = skyAt("2026-03-08T07:30:00Z", 40.7128, -74.006);
        const auto b = skyAt("2026-03-08T03:30:00-04:00", 40.7128, -74.006);
        const auto c = skyAt("2026-03-08T02:30:00-05:00", 40.7128, -74.006, R"(,"utcOffsetMinutes":-240)");
        CHECK(a.dump() == b.dump());
        CHECK(a.dump() == c.dump());
    }
}

TEST_CASE("arcade sky: without a reference, the simplified cycle on the local clock (Q6)", "[arcade][sky]") {
    // New York's winter clock (UTC−5): 06:00, 12:00 and 18:00 local.
    const auto dawn = simplifiedAt("2026-01-10T11:00:00Z", -300), noon = simplifiedAt("2026-01-10T17:00:00Z", -300),
               dusk = simplifiedAt("2026-01-10T23:00:00Z", -300);
    CHECK(dawn.getBool("simplified"));
    CHECK(std::abs(bodyOf(dawn, "sun").getDouble("altitude")) < 0.01);
    CHECK(std::abs(bodyOf(dawn, "sun").getDouble("azimuth") - 90) < 0.01);
    CHECK(std::abs(bodyOf(noon, "sun").getDouble("altitude") - 50) < 0.01);
    CHECK(std::abs(bodyOf(noon, "sun").getDouble("azimuth") - 180) < 0.01);
    CHECK(std::abs(bodyOf(dusk, "sun").getDouble("altitude")) < 0.01);
    CHECK(std::abs(bodyOf(dusk, "sun").getDouble("azimuth") - 270) < 0.01);
    // The real phase: the full Moon of 2026-05-31 rises near 18:00 local, in the east.
    const auto full = simplifiedAt("2026-05-30T22:00:00Z", -240);   // 18:00 EDT
    const auto m = bodyOf(full, "moon");
    CHECK(m.getDouble("illuminatedFraction") > 0.95);
    CHECK(std::abs(m.getDouble("altitude")) < 12);
    CHECK(std::abs(m.getDouble("azimuth") - 90) < 15);
    // The same local hour in another zone is the same simplified Sun.
    CHECK(bodyOf(simplifiedAt("2026-01-10T03:00:00Z", 540), "sun").dump() == bodyOf(noon, "sun").dump());   // 12:00 Tokyo
}

TEST_CASE("arcade sky: the key light is continuous minute to minute (Q8)", "[arcade][sky]") {
    for (const bool referenced : {true, false}) {
        double lastI = -1, lastW = 0, lastAlt = 0, lastAz = 0;
        std::string sources;
        for (int64_t t = unixOf("2026-05-30T20:00:00Z"); t <= unixOf("2026-05-31T14:00:00Z"); t += 60) {
            const auto s = referenced ? skyAt(iso(t), 40.7128, -74.006) : simplifiedAt(iso(t), -240);
            const auto l = s.getSubDoc("light");
            const double i = l.getDouble("intensity"), w = l.getDouble("warmth");
            CHECK(i > 0);
            CHECK(i <= 1.0);
            CHECK(std::abs(w) <= 1.0);
            if (lastI >= 0) {
                INFO(iso(t) << " referenced " << referenced);
                CHECK(std::abs(i - lastI) <= 0.01);
                CHECK(std::abs(w - lastW) <= 0.05);
                // The fastest swing is the handover between the setting full Moon and the rising Sun: the light passes over
                // the zenith in ~20 minutes (measured: 8.6°/min simplified, 6.4°/min referenced), faint as the two cancel.
                CHECK(separation(l.getDouble("altitude"), l.getDouble("azimuth"), lastAlt, lastAz) <= 10.0);
            }
            lastI = i; lastW = w; lastAlt = l.getDouble("altitude"); lastAz = l.getDouble("azimuth");
            if (sources.empty() || sources.back() != l.getString("source")[0]) sources += l.getString("source")[0];
        }
        INFO("sources " << sources);
        CHECK(sources.find('s') != std::string::npos);   // by day the Sun
        CHECK(sources.find('m') != std::string::npos);   // the full Moon by night
    }
}

TEST_CASE("arcade sky: the Moon's lit limb faces the Sun", "[arcade][sky]") {
    for (const char* instant : {"2026-05-25T20:00:00Z", "2026-05-21T01:30:00Z", "2026-06-12T09:00:00Z"}) {
        const auto s = skyAt(instant, 40.7128, -74.006);
        const auto sun = bodyOf(s, "sun"), moon = bodyOf(s, "moon");
        // On a sky drawn azimuth-right, altitude-up, near the Moon: the direction to the Sun, clockwise from up.
        const double dAz = std::remainder(sun.getDouble("azimuth") - moon.getDouble("azimuth"), 360.0);
        const double am = moon.getDouble("altitude") * kRad, as = sun.getDouble("altitude") * kRad;
        // the great-circle bearing from the Moon to the Sun, measured from up (towards the zenith), clockwise (towards larger azimuth)
        const double bearing = std::atan2(std::cos(as) * std::sin(dAz * kRad),
                                          std::cos(am) * std::sin(as) - std::sin(am) * std::cos(as) * std::cos(dAz * kRad)) / kRad;
        const double limb = moon.getDouble("brightLimbAngle");
        INFO(instant << ": limb " << limb << " vs bearing to the Sun " << bearing);
        CHECK(std::abs(std::remainder(limb - bearing, 360.0)) <= 20);
    }
}

TEST_CASE("arcade sky: stars and constellations (Q9)", "[arcade][sky]") {
    // Meeus example 21.b: θ Persei (its proper motion already applied) from J2000 to 2028 Nov 13.19 TD.
    const auto p = scrivi::arcade::precessJ2000(41.054063, 49.227750, (2462088.69 - 2451545.0) / 36525.0);
    CHECK(std::abs(p.ra - 41.547214) < 2e-4);
    CHECK(std::abs(p.dec - 49.348483) < 2e-4);

    const auto s = skyAt("2026-12-21T04:00:00Z", 40.7128, -74.006, R"(,"stars":true,"constellations":true)");
    const std::size_t n = s.arraySize("stars");
    CHECK(n > 250);
    CHECK(n < 600);
    bool polaris = false;
    for (std::size_t i = 0; i < n; ++i) {
        const auto st = s.arrayItem("stars", i);
        CHECK(st.getDouble("altitude") > 0);
        CHECK(st.getDouble("magnitude") <= 4.5);
        // Polaris (V 2.0) sits within a degree of the pole, so its altitude is the latitude
        if (std::abs(st.getDouble("magnitude") - 2.02) < 0.01 && std::abs(st.getDouble("altitude") - 40.71) < 1.0 &&
            (st.getDouble("azimuth") < 2 || st.getDouble("azimuth") > 358)) polaris = true;
    }
    CHECK(polaris);
    CHECK(s.arraySize("constellations") == 150);
    for (std::size_t i = 0; i < s.arraySize("constellations"); ++i) {
        const auto pts = s.arrayItem("constellations", i).getDoubleArray("points");
        CHECK(pts.size() >= 4);
        CHECK(pts.size() % 2 == 0);
    }
    // Not asked, not given; asked by day, an empty list rather than none.
    CHECK_FALSE(skyAt("2026-12-21T04:00:00Z", 40.7128, -74.006).contains("stars"));
    CHECK(skyAt("2026-06-21T16:00:00Z", 40.7128, -74.006, R"(,"stars":true)").contains("stars"));
}

TEST_CASE("arcade sky: the places (Q5) and the refusals", "[arcade][sky]") {
    const auto ny = result(scrivi_arcade_sky_places(R"({"query":"new york"})"));
    REQUIRE(ny.arraySize("places") == 1);
    CHECK(ny.arrayItem("places", 0).getString("zone") == "America/New_York");
    CHECK(std::abs(ny.arrayItem("places", 0).getDouble("latitude") - 40.7142) < 1e-3);
    CHECK(ny.arrayItem("places", 0).getString("countryCode") == "US");
    const auto sp = result(scrivi_arcade_sky_places(R"({"query":"São"})"));
    bool saoPaulo = false;
    for (std::size_t i = 0; i < sp.arraySize("places"); ++i) saoPaulo |= sp.arrayItem("places", i).getString("name") == "Sao Paulo";
    CHECK(saoPaulo);
    CHECK(result(scrivi_arcade_sky_places(R"({"query":""})")).arraySize("places") == 50);
    CHECK(result(scrivi_arcade_sky_places(R"({"query":"zzzz"})")).arraySize("places") == 0);

    CHECK(refusal(scrivi_arcade_sky(R"({"instant":"2026-13-01T00:00:00Z"})")) == "invalidInstant");
    CHECK(refusal(scrivi_arcade_sky(R"({"instant":"2026-06-21 16:00"})")) == "invalidInstant");
    CHECK(refusal(scrivi_arcade_sky(R"({"instant":"2026-06-21T16:00:00Z","reference":{"latitude":91,"longitude":0}})")) == "invalidReference");
    CHECK(refusal(scrivi_arcade_sky(R"({"instant":"2026-06-21T16:00:00Z","reference":{"latitude":10}})")) == "invalidReference");
}

// EP-069 S7 (SP-291 Q2, T-0886): the view, the light's effect and the description, as the Mac's T-0831 tests asked of Swift.
namespace {
const std::string kScene = R"(,"scene":{"illumination":)";
JsonDoc sceneAt(const std::string& instant, double illumination = 1, double shadow = 1, const std::string& extra = "") {
    return skyAt(instant, 40.7, -74.0, kScene + std::to_string(illumination) + R"(,"shadow":)" + std::to_string(shadow) + "}" + extra);
}
std::vector<double> rgb(const JsonDoc& l, const char* key) { return l.getDoubleArray(key); }
}  // namespace

TEST_CASE("arcade sky scene: covers within the cap; a night floor on the stone; the light's side; Off is plain", "[arcade][sky]") {
    for (const char* instant : {"2026-12-20T14:00:00Z", "2026-12-21T05:00:00Z", "2026-06-21T09:30:00Z", "2026-06-21T23:30:00Z"}) {
        for (double strength : {0.0, 0.5, 1.0, 1.25}) {
            const auto l = sceneAt(instant, strength, 1.5).getSubDoc("scene").getSubDoc("lighting");
            for (double c : rgb(l, "cover")) { CHECK(c >= 0.85 * 0.85); CHECK(c <= 1); }
            const auto lit = rgb(l, "stoneLit");
            CHECK((lit[0] + lit[1] + lit[2]) / 3 >= 0.2);   // an arch is always clearly seen
            CHECK(l.getDouble("shadowOpacity") >= 0);
            CHECK(l.getDouble("shadowOpacity") <= 0.7);
        }
    }
    const auto noon = sceneAt("2026-12-20T17:00:00Z").getSubDoc("scene").getSubDoc("lighting");
    const auto night = sceneAt("2026-12-21T05:00:00Z").getSubDoc("scene").getSubDoc("lighting");
    CHECK_FALSE(noon.getBool("skyDark"));
    CHECK(night.getBool("skyDark"));
    CHECK(noon.getDouble("shadowOpacity") > night.getDouble("shadowOpacity"));
    CHECK(sceneAt("2026-12-20T14:00:00Z").getSubDoc("scene").getSubDoc("lighting").getDouble("side") < 0);   // morning: left
    CHECK(sceneAt("2026-12-20T20:30:00Z").getSubDoc("scene").getSubDoc("lighting").getDouble("side") > 0);
    const auto off = sceneAt("2026-12-20T14:00:00Z", 0, 0).getSubDoc("scene").getSubDoc("lighting");
    CHECK(rgb(off, "stoneLit") == std::vector<double>{0.80, 0.77, 0.70});
    CHECK(rgb(off, "cover") == std::vector<double>{1, 1, 1});
    CHECK(off.getDouble("shadowOpacity") == 0);
}

TEST_CASE("arcade sky scene: the description — twilight, the Moon waxing before the full Moon of 24 December, waning after", "[arcade][sky]") {
    const auto evening = sceneAt("2026-12-20T23:00:00Z").getSubDoc("scene").getString("description");   // 18:00 in New York
    CHECK(evening.rfind("Sky: ", 0) == 0);
    CHECK(evening.find("waxing gibbous") != std::string::npos);
    CHECK(sceneAt("2026-12-28T10:00:00Z").getSubDoc("scene").getString("description").find("waning gibbous") != std::string::npos);
    const auto simplified = result(scrivi_arcade_sky(R"({"instant":"2026-12-20T23:00:00Z","scene":{}})"));
    CHECK(simplified.getSubDoc("scene").getString("description").rfind("Simplified sky: ", 0) == 0);
    CHECK(simplified.getSubDoc("scene").getSubDoc("view").getDouble("centre") == 180);
    CHECK(skyAt("2026-12-20T23:00:00Z", -33.9, 151.2, kScene + "1}").getSubDoc("scene").getSubDoc("view").getDouble("centre") == 0);
}

TEST_CASE("arcade sky scene: every body, star and line point placed in the view; none without scene", "[arcade][sky]") {
    const auto sky = sceneAt("2026-12-21T05:00:00Z", 1, 1, R"(,"stars":true,"constellations":true)");
    for (std::size_t i = 0; i < sky.arraySize("bodies"); ++i) {
        const auto b = sky.arrayItem("bodies", i);
        CHECK(std::abs(b.getDouble("x") - std::remainder(b.getDouble("azimuth") - 180, 360) / 240) < 1e-4);
        CHECK(std::abs(b.getDouble("y") - b.getDouble("altitude") / 90) < 1e-4);
    }
    REQUIRE(sky.arraySize("stars") > 0);
    CHECK(sky.arrayItem("stars", 0).contains("x"));
    const auto line = sky.arrayItem("constellations", 0);
    CHECK(line.getDoubleArray("xy").size() == line.getDoubleArray("points").size());
    const auto plain = skyAt("2026-12-21T05:00:00Z", 40.7, -74.0, R"(,"stars":true)");
    CHECK_FALSE(plain.contains("scene"));
    CHECK_FALSE(plain.arrayItem("bodies", 0).contains("x"));
}

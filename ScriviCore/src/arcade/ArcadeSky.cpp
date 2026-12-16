// EP-064 S7 (SP-274, T-0828, T-0829): the Arcade's sky. The contract is in ArcadeSky.hpp.
//
// The Sun: Meeus, *Astronomical Algorithms* ch. 25 (≈0.01°). The Moon: the truncated ELP series of Montenbruck & Pfleger's
// MiniMoon (≈0.05°, Q3's ±0.2° with room), plus the largest terms of Meeus ch. 47's distance for the parallax. Sidereal time
// and precession: Meeus ch. 12 and 21. No nutation or aberration (≈20″). ΔT held at 69 s (2026: a few seconds' error, which
// moves the Moon by about 3″).
#include "arcade/ArcadeSky.hpp"

#include "arcade/ArcadeSkyData.hpp"

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>
#include <numbers>
#include <string>

namespace scrivi::arcade {
namespace {

using R = Result<util::JsonDoc>;
R bad(const std::string& m, const std::string& detail) {
    return R::failure({.code = ErrorCode::invalidArgument, .message = m, .detail = detail});
}

constexpr double kPi = std::numbers::pi;
constexpr double kRad = kPi / 180.0;
double rad(double d) { return d * kRad; }
double deg(double r) { return r / kRad; }
double norm360(double d) { d = std::fmod(d, 360.0); return d < 0 ? d + 360.0 : d; }
double frac(double x) { return x - std::floor(x); }
double rd(double v, double s = 1e4) { return std::round(v * s) / s; }
double smooth(double a, double b, double x) {
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

// ── The instant ─────────────────────────────────────────────────────────────────────────────────────────────────────────

int64_t daysFromCivil(int y, unsigned m, unsigned d) {   // H. Hinnant's algorithm: days since 1970-01-01
    y -= m <= 2;
    const int64_t era = (y >= 0 ? y : y - 399) / 400;
    const unsigned yoe = static_cast<unsigned>(y - era * 400);
    const unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    const unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + static_cast<int64_t>(doe) - 719468;
}

// "YYYY-MM-DDTHH:MM[:SS[.fff]](Z|±HH:MM)" → Unix seconds. False on anything else.
bool parseInstant(const std::string& s, double& unixSeconds) {
    int y, mo, d, h, mi, n = 0;
    if (std::sscanf(s.c_str(), "%4d-%2d-%2dT%2d:%2d%n", &y, &mo, &d, &h, &mi, &n) != 5 || n != 16) return false;
    double sec = 0;
    std::size_t i = 16;
    if (i < s.size() && s[i] == ':') {
        if (i + 3 > s.size() || !std::isdigit(static_cast<unsigned char>(s[i + 1])) || !std::isdigit(static_cast<unsigned char>(s[i + 2]))) return false;
        sec = (s[i + 1] - '0') * 10 + (s[i + 2] - '0');
        i += 3;
        if (i < s.size() && s[i] == '.') {
            double scale = 0.1;
            for (++i; i < s.size() && std::isdigit(static_cast<unsigned char>(s[i])); ++i, scale /= 10) sec += (s[i] - '0') * scale;
        }
    }
    int offset = 0;
    if (i < s.size() && s[i] == 'Z' && i + 1 == s.size()) {
    } else if (i + 6 == s.size() && (s[i] == '+' || s[i] == '-') && s[i + 3] == ':') {
        int oh, om;
        if (std::sscanf(s.c_str() + i + 1, "%2d:%2d", &oh, &om) != 2 || oh > 23 || om > 59) return false;
        offset = (s[i] == '-' ? -1 : 1) * (oh * 60 + om);
    } else {
        return false;
    }
    static const int days[] = {31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    if (mo < 1 || mo > 12 || d < 1 || d > days[mo - 1] || h > 23 || mi > 59 || sec >= 61) return false;
    unixSeconds = static_cast<double>(daysFromCivil(y, static_cast<unsigned>(mo), static_cast<unsigned>(d))) * 86400.0 + h * 3600.0 +
           mi * 60.0 + sec - offset * 60.0;
    return true;
}

// ── Positions ───────────────────────────────────────────────────────────────────────────────────────────────────────────

struct Equatorial { double ra, dec, distanceKm, eclipticLongitude; };   // degrees, of date

double obliquity(double T) {   // mean, Meeus 22.2
    return 23.0 + 26.0 / 60 + 21.448 / 3600 - (46.8150 * T + 0.00059 * T * T - 0.001813 * T * T * T) / 3600;
}

Equatorial toEquatorial(double lambda, double beta, double eps, double distanceKm) {
    const double l = rad(lambda), b = rad(beta), e = rad(eps);
    const double ra = std::atan2(std::sin(l) * std::cos(e) - std::tan(b) * std::sin(e), std::cos(l));
    const double dec = std::asin(std::sin(b) * std::cos(e) + std::cos(b) * std::sin(e) * std::sin(l));
    return {norm360(deg(ra)), deg(dec), distanceKm, norm360(lambda)};
}

Equatorial sun(double T) {   // Meeus ch. 25, apparent
    const double L0 = 280.46646 + 36000.76983 * T + 0.0003032 * T * T;
    const double M = rad(357.52911 + 35999.05029 * T - 0.0001537 * T * T);
    const double e = 0.016708634 - 0.000042037 * T - 0.0000001267 * T * T;
    const double C = (1.914602 - 0.004817 * T - 0.000014 * T * T) * std::sin(M) + (0.019993 - 0.000101 * T) * std::sin(2 * M) +
                     0.000289 * std::sin(3 * M);
    const double nu = M + rad(C);
    const double au = 1.000001018 * (1 - e * e) / (1 + e * std::cos(nu));
    const double omega = rad(125.04 - 1934.136 * T);
    const double lambda = L0 + C - 0.00569 - 0.00478 * std::sin(omega);
    return toEquatorial(lambda, 0, obliquity(T) + 0.00256 * std::cos(omega), au * 149597870.7);
}

Equatorial moon(double T) {   // Montenbruck & Pfleger, MiniMoon; distance from Meeus 47.A's leading terms
    const double ars = 3600.0 * 180.0 / kPi;
    const double L0 = frac(0.606433 + 1336.855225 * T);
    const double l = 2 * kPi * frac(0.374897 + 1325.552410 * T);
    const double ls = 2 * kPi * frac(0.993133 + 99.997361 * T);
    const double D = 2 * kPi * frac(0.827361 + 1236.853086 * T);
    const double F = 2 * kPi * frac(0.259086 + 1342.227825 * T);
    const double dL = 22640 * std::sin(l) - 4586 * std::sin(l - 2 * D) + 2370 * std::sin(2 * D) + 769 * std::sin(2 * l) -
                      668 * std::sin(ls) - 412 * std::sin(2 * F) - 212 * std::sin(2 * l - 2 * D) - 206 * std::sin(l + ls - 2 * D) +
                      192 * std::sin(l + 2 * D) - 165 * std::sin(ls - 2 * D) - 125 * std::sin(D) - 110 * std::sin(l + ls) +
                      148 * std::sin(l - ls) - 55 * std::sin(2 * F - 2 * D);
    const double S = F + (dL + 412 * std::sin(2 * F) + 541 * std::sin(ls)) / ars;
    const double h = F - 2 * D;
    const double N = -526 * std::sin(h) + 44 * std::sin(l + h) - 31 * std::sin(-l + h) - 23 * std::sin(ls + h) +
                     11 * std::sin(-ls + h) - 25 * std::sin(-2 * l + F) + 21 * std::sin(-l + F);
    const double lambda = 360.0 * frac(L0 + dL / 1296000.0);
    const double beta = deg((18520.0 * std::sin(S) + N) / ars);
    const double r = 385000.56 + (-20905355 * std::cos(l) - 3699111 * std::cos(2 * D - l) - 2955968 * std::cos(2 * D) -
                                  569925 * std::cos(2 * l) + 48888 * std::cos(ls) - 3149 * std::cos(2 * F) +
                                  246158 * std::cos(2 * D - 2 * l) - 152138 * std::cos(2 * D - ls - l) -
                                  170733 * std::cos(2 * D + l) - 204586 * std::cos(2 * D - ls) - 129620 * std::cos(ls - l) +
                                  108743 * std::cos(D) + 104755 * std::cos(ls + l) + 10321 * std::cos(2 * D - 2 * F) +
                                  79661 * std::cos(l - 2 * F) - 34782 * std::cos(4 * D - l)) / 1000.0;
    return toEquatorial(lambda, beta, obliquity(T), r);
}

double gmst(double jdUT) {   // Meeus 12.4, degrees
    const double T = (jdUT - 2451545.0) / 36525.0;
    return norm360(280.46061837 + 360.98564736629 * (jdUT - 2451545.0) + 0.000387933 * T * T - T * T * T / 38710000.0);
}

Equatorial precess(double ra0, double dec0, double T) {   // J2000 → of date, Meeus 21.2–21.4
    const double zeta = rad((2306.2181 * T + 0.30188 * T * T + 0.017998 * T * T * T) / 3600);
    const double z = rad((2306.2181 * T + 1.09468 * T * T + 0.018203 * T * T * T) / 3600);
    const double th = rad((2004.3109 * T - 0.42665 * T * T - 0.041833 * T * T * T) / 3600);
    const double a = rad(ra0), d = rad(dec0);
    const double A = std::cos(d) * std::sin(a + zeta);
    const double B = std::cos(th) * std::cos(d) * std::cos(a + zeta) - std::sin(th) * std::sin(d);
    const double C = std::sin(th) * std::cos(d) * std::cos(a + zeta) + std::cos(th) * std::sin(d);
    return {norm360(deg(std::atan2(A, B) + z)), deg(std::asin(std::clamp(C, -1.0, 1.0))), 0, 0};
}

struct Horizontal { double altitude, azimuth, parallactic; };   // geometric altitude; azimuth from north through east

Horizontal horizontal(double hourAngle, double dec, double lat) {
    const double H = rad(hourAngle), d = rad(dec), p = rad(lat);
    const double alt = std::asin(std::clamp(std::sin(p) * std::sin(d) + std::cos(p) * std::cos(d) * std::cos(H), -1.0, 1.0));
    const double az = std::atan2(std::sin(H), std::cos(H) * std::sin(p) - std::tan(d) * std::cos(p));
    const double q = std::atan2(std::sin(H), std::tan(p) * std::cos(d) - std::sin(d) * std::cos(H));
    return {deg(alt), norm360(deg(az) + 180.0), deg(q)};
}

double apparent(double h) {   // Sæmundsson's refraction, faded out between −1° and −3° so nothing below the horizon jumps
    const auto refr = [](double a) { return 1.02 / std::tan(rad(a + 10.3 / (a + 5.11))) / 60.0; };
    if (h >= -1) return h + refr(h);
    return h + refr(-1) * std::clamp((h + 3) / 2, 0.0, 1.0);
}

double moonLimbFromSun(double sunH, double sunDec, double moonH, double moonDec, double moonParallactic) {
    // Meeus 48.5 with hour angles (αs − αm = Hm − Hs), then turned from the vertex: clockwise from up, azimuth to the right.
    const double ds = rad(sunDec), dm = rad(moonDec), da = rad(moonH - sunH);
    const double chi = deg(std::atan2(std::cos(ds) * std::sin(da), std::sin(ds) * std::cos(dm) - std::cos(ds) * std::sin(dm) * std::cos(da)));
    return norm360(-(chi - moonParallactic));
}

util::JsonDoc body(const char* id, double altitude, double azimuth, double diameter, double fraction, double limb) {
    util::JsonDoc b;
    b.setString("id", id);
    b.setString("kind", id);
    b.setDouble("altitude", rd(altitude));
    b.setDouble("azimuth", rd(azimuth));
    b.setDouble("angularDiameter", rd(diameter));
    b.setDouble("illuminatedFraction", rd(fraction));
    b.setDouble("brightLimbAngle", rd(limb, 1e2));
    return b;
}

struct Vec { double x, y, z; };
Vec unit(double alt, double az) { return {std::cos(rad(alt)) * std::sin(rad(az)), std::cos(rad(alt)) * std::cos(rad(az)), std::sin(rad(alt))}; }

// EP-069 S7 (SP-291 Q2, T-0886): the view and the light's effect on what stands before the sky — the Mac's `SkyFrame`,
// `ArcadeLighting` and `SkyDescription`, moved here so every renderer agrees. Read from the rounded values the result carries.
struct View {
    double centre;   // it faces the equator: south in the north, north in the south
    double offset(double az) const { return std::remainder(az - centre, 360.0); }
    double x(double az) const { return offset(az) / 240.0; }   // 240° across the width; −0.5…0.5 is in view
    static double y(double alt) { return alt / 90.0; }         // 0 at the horizon, 1 at the zenith
};

struct RGB { double r, g, b; };
RGB clamp01(RGB c) { return {std::clamp(c.r, 0.0, 1.0), std::clamp(c.g, 0.0, 1.0), std::clamp(c.b, 0.0, 1.0)}; }
RGB mix(RGB a, RGB o, double t) { return clamp01({a.r + (o.r - a.r) * t, a.g + (o.g - a.g) * t, a.b + (o.b - a.b) * t}); }
RGB scaled(RGB a, double k) { return clamp01({a.r * k, a.g * k, a.b * k}); }
RGB times(RGB a, RGB o) { return {a.r * o.r, a.g * o.g, a.b * o.b}; }
std::vector<double> arr(RGB c) { return {c.r, c.g, c.b}; }

util::JsonDoc lighting(const util::JsonDoc& light, const View& view, double illumination, double shadow) {
    const double warmth = light.getDouble("warmth"), intensity = light.getDouble("intensity");
    const double directional = light.getDouble("directional"), altitude = light.getDouble("altitude");
    const RGB white{1, 1, 1}, black{0, 0, 0}, warm{1, 0.82, 0.6}, cool{0.7, 0.8, 1}, stone{0.80, 0.77, 0.70};
    const RGB colour = warmth >= 0 ? mix(white, warm, warmth) : mix(white, cool, -warmth);
    const double level = 0.35 + 0.65 * intensity;   // the floor: an arch is always clearly seen at night
    const double side = std::sin(view.offset(light.getDouble("azimuth")) * kRad);   // −1 from the left … +1 from the right
    const double u = std::min(1.0, illumination);
    const RGB lit = mix(stone, scaled(times(stone, colour), level), illumination);
    const RGB shade = mix(lit, black, 0.35 * directional * u);
    // Shadows fall away from the light, longer as it lowers; strength from how directional it is.
    const double lowness = std::min(3.0, 1 / std::tan(std::max(altitude, 6.0) * kRad));
    util::JsonDoc l, off;
    l.setDoubleArray("colour", arr(colour));
    l.setDouble("level", level);
    l.setDouble("side", side);
    l.setDouble("illumination", illumination);
    l.setDoubleArray("stoneLit", arr(lit));
    l.setDoubleArray("stoneShade", arr(shade));
    l.setDoubleArray("edge", arr(scaled(shade, 0.7)));
    off.setDouble("dx", -side * 5 * lowness);
    off.setDouble("dy", 3 + 2 * lowness);
    l.setSubDoc("shadowOffset", std::move(off));
    l.setDouble("shadowOpacity", std::min(0.7, 0.45 * directional * std::min(1.0, intensity * 1.4) * shadow));
    // Covers: never tinted past 15 %, never darker than 85 % — legible at any hour.
    l.setDoubleArray("cover", arr(scaled(mix(white, colour, 0.15 * u), 1 - 0.15 * u * (1 - intensity))));
    l.setDoubleArray("weave", arr(mix(white, colour, 0.10 * u)));
    l.setBool("skyDark", intensity < 0.5);   // the Weave's palette follows the sky's brightness, not the theme
    return l;
}

std::string compass(double az) {
    static const char* names[] = {"north", "northeast", "east", "southeast", "south", "southwest", "west", "northwest"};
    return names[int(std::fmod(az + 22.5, 360.0) / 45) % 8];
}

std::string phaseName(double k, bool waxing) {
    if (k < 0.03) return "new";
    if (k < 0.47) return waxing ? "waxing crescent" : "waning crescent";
    if (k < 0.53) return waxing ? "first quarter" : "last quarter";
    if (k < 0.97) return waxing ? "waxing gibbous" : "waning gibbous";
    return "full";
}

// What a screen reader says of the sky: its twilight, and the Moon's phase and place.
std::string description(const util::JsonDoc& out, double latitude) {
    double sunAlt = 0, sunAz = 0, moonAlt = 0, moonAz = 0, k = 0;
    for (std::size_t i = 0; i < out.arraySize("bodies"); ++i) {
        const auto b = out.arrayItem("bodies", i);
        if (b.getString("kind") == "sun") { sunAlt = b.getDouble("altitude"); sunAz = b.getDouble("azimuth"); }
        else { moonAlt = b.getDouble("altitude"); moonAz = b.getDouble("azimuth"); k = b.getDouble("illuminatedFraction"); }
    }
    const bool morning = std::remainder(sunAz, 360.0) > 0 && sunAz < 180;
    const std::string tw = out.getString("twilight");
    const std::string time = tw == "day" ? "day" : tw == "civil" ? (morning ? "dawn" : "dusk") : tw == "night" ? "night"
                                                              : (morning ? "early twilight" : "late twilight");
    std::string s = (out.getBool("simplified") ? "Simplified sky: " : "Sky: ") + time + ".";
    // Waxing while the Moon trails the Sun westward: its hour angle the smaller (Meeus 13.5, azimuth from the north here).
    const auto hourAngle = [&](double alt, double az) {
        const double a = (az - 180) * kRad, h = alt * kRad, phi = latitude * kRad;
        return deg(std::atan2(std::sin(a), std::cos(a) * std::sin(phi) + std::tan(h) * std::cos(phi)));
    };
    const std::string phase = phaseName(k, std::remainder(hourAngle(sunAlt, sunAz) - hourAngle(moonAlt, moonAz), 360.0) > 0);
    if (moonAlt > 0) {
        const std::string height = moonAlt < 20 ? "low " : moonAlt > 50 ? "high " : "";
        s += " The Moon, " + phase + ", " + height + "in the " + compass(moonAz) + ".";
    } else {
        s += " The Moon, " + phase + ", is down.";
    }
    return s;
}

}  // namespace

R sky(const util::JsonDoc& input) {
    if (!input.isObject()) return bad("input must be a JSON object", "invalidInstant");
    const std::string instant = input.getString("instant");
    double unixSeconds = 0;
    if (!parseInstant(instant, unixSeconds)) return bad("instant must be YYYY-MM-DDTHH:MM[:SS] with Z or an offset: " + instant, "invalidInstant");
    const bool referenced = input.contains("reference");
    double lat = 40.0, lon = 0.0;
    if (referenced) {
        const auto ref = input.getSubDoc("reference");
        if (!ref.isObject() || !ref.contains("latitude") || !ref.contains("longitude")) return bad("reference needs latitude and longitude", "invalidReference");
        lat = ref.getDouble("latitude");
        lon = ref.getDouble("longitude");
        if (!(lat >= -90 && lat <= 90) || !(lon >= -180 && lon <= 180)) return bad("reference is outside ±90°, ±180°", "invalidReference");
    }
    const int offsetMinutes = input.getInt("utcOffsetMinutes", 0);
    const bool scene = input.contains("scene");   // SP-291 Q2: the view and the light's effect, for every renderer
    const View view{lat >= 0 ? 180.0 : 0.0};
    const auto placeIn = [&](util::JsonDoc& j, double alt, double az) {
        if (scene) { j.setDouble("x", view.x(az)); j.setDouble("y", View::y(alt)); }   // unrounded: the view's edge is exact
    };

    const double jd = unixSeconds / 86400.0 + 2440587.5;
    const double T = (jd + 69.0 / 86400.0 - 2451545.0) / 36525.0;
    const auto s = sun(T);
    const auto m = moon(T);

    // The phase is the instant's alone (Meeus 48.2–48.3), in both modes.
    const double ds = rad(s.dec), dm = rad(m.dec);
    const double cosPsi = std::sin(ds) * std::sin(dm) + std::cos(ds) * std::cos(dm) * std::cos(rad(s.ra - m.ra));
    const double psi = std::acos(std::clamp(cosPsi, -1.0, 1.0));
    const double phaseAngle = std::atan2(s.distanceKm * std::sin(psi), m.distanceKm - s.distanceKm * std::cos(psi));
    const double fraction = (1 + std::cos(phaseAngle)) / 2;

    double lst, sunH, sunDec, moonH, moonDec;
    if (referenced) {
        lst = norm360(gmst(jd) + lon);
        sunH = lst - s.ra;  sunDec = s.dec;
        moonH = lst - m.ra; moonDec = m.dec;
    } else {   // Q6: the equinox sky at 40° N, local mean noon at 12:00 on the device's clock; the Moon by its elongation
        lon = offsetMinutes / 4.0;
        lst = norm360(gmst(jd) + lon);
        const double localHours = frac((unixSeconds / 3600.0 + offsetMinutes / 60.0) / 24.0) * 24.0;
        sunH = (localHours - 12.0) * 15.0;  sunDec = 0;
        moonH = sunH - norm360(m.eclipticLongitude - s.eclipticLongitude);  moonDec = 0;
    }

    const auto sh = horizontal(sunH, sunDec, lat);
    auto mh = horizontal(moonH, moonDec, lat);
    double moonDistance = m.distanceKm;
    if (referenced) {   // topocentric: parallax lowers the Moon by up to ~1° near the horizon
        constexpr double Re = 6378.14;
        const double geo = mh.altitude;
        mh.altitude = geo - deg(std::asin(std::clamp(Re / m.distanceKm * std::cos(rad(geo)), -1.0, 1.0)));
        moonDistance = std::sqrt(m.distanceKm * m.distanceKm + Re * Re - 2 * m.distanceKm * Re * std::sin(rad(geo)));
    }

    util::JsonDoc out;
    out.setString("environment", "earth");
    out.setBool("simplified", !referenced);
    const double sa = sh.altitude;
    out.setString("twilight", sa >= -0.833 ? "day" : sa >= -6 ? "civil" : sa >= -12 ? "nautical" : sa >= -18 ? "astronomical" : "night");
    const double sunApp = referenced ? apparent(sh.altitude) : sh.altitude;
    const double moonApp = referenced ? apparent(mh.altitude) : mh.altitude;
    {
        auto sb = body("sun", sunApp, sh.azimuth, 0.53313 * 149597870.7 / s.distanceKm, 1.0, 0.0);
        auto mb = body("moon", moonApp, mh.azimuth, 2 * deg(std::asin(1737.4 / moonDistance)), fraction,
                       moonLimbFromSun(sunH, sunDec, moonH, moonDec, mh.parallactic));
        placeIn(sb, rd(sunApp), rd(sh.azimuth));
        placeIn(mb, rd(moonApp), rd(mh.azimuth));
        out.appendToArray("bodies", std::move(sb));
        out.appendToArray("bodies", std::move(mb));
    }

    // Q8: the key light — continuous, a blend of directions weighted by each source's share.
    const double day = smooth(-12, 20, sa);
    const double wSun = 0.94 * day;
    const double wMoon = (1 - day) * 0.30 * fraction * smooth(-2, 15, moonApp);
    const double wSky = 0.06;
    const double intensity = wSun + wMoon + wSky;
    const Vec us = unit(std::max(sunApp, 0.0), sh.azimuth), um = unit(std::max(moonApp, 0.0), mh.azimuth);
    const Vec bodies{wSun * us.x + wMoon * um.x, wSun * us.y + wMoon * um.y, wSun * us.z + wMoon * um.z};
    const Vec v{bodies.x, bodies.y, bodies.z + wSky};
    const double horiz = std::hypot(v.x, v.y);
    const double sunWarm = sunApp >= 0 ? 1 - 0.8 * smooth(0, 40, sunApp) : -0.3 + 1.3 * smooth(-12, 0, sunApp);
    util::JsonDoc light;
    light.setString("source", wSun >= wMoon && wSun >= wSky ? "sun" : wMoon >= wSky ? "moon" : "sky");
    light.setDouble("altitude", rd(deg(std::atan2(v.z, horiz))));
    light.setDouble("azimuth", rd(horiz < 1e-9 ? 0.0 : norm360(deg(std::atan2(v.x, v.y)))));
    light.setDouble("intensity", rd(intensity));
    light.setDouble("warmth", rd((wSun * sunWarm - 0.7 * wMoon - 0.5 * wSky) / intensity));
    light.setDouble("directional", rd(std::sqrt(bodies.x * bodies.x + bodies.y * bodies.y + bodies.z * bodies.z) / intensity));
    out.setSubDoc("light", std::move(light));

    const auto place = [&](double ra2000, double dec2000) {
        const auto p = precess(ra2000, dec2000, T);
        auto h = horizontal(lst - p.ra, p.dec, lat);
        h.altitude = apparent(h.altitude);
        return h;
    };
    if (input.getBool("stars")) {
        out.setDoubleArray("stars", {});   // an empty array when none is up, so a reader can tell "asked" from "not asked"
        util::JsonDoc list;
        for (const auto& st : skydata::stars()) {
            const auto h = place(st.ra, st.dec);
            if (h.altitude <= 0) continue;
            util::JsonDoc j;
            j.setDouble("altitude", rd(h.altitude, 1e3));
            j.setDouble("azimuth", rd(h.azimuth, 1e3));
            j.setDouble("magnitude", st.vmag);
            j.setDouble("colour", st.bv);
            placeIn(j, rd(h.altitude, 1e3), rd(h.azimuth, 1e3));
            out.appendToArray("stars", std::move(j));
        }
    }
    if (input.getBool("constellations")) {
        const auto pts = skydata::linePoints();
        for (const auto& line : skydata::lines()) {
            std::vector<double> flat, xy;
            for (int i = 0; i < line.count; ++i) {
                const auto h = place(pts[line.start + i].ra, pts[line.start + i].dec);
                flat.push_back(rd(h.altitude, 1e3));
                flat.push_back(rd(h.azimuth, 1e3));
                xy.push_back(view.x(flat[flat.size() - 1]));
                xy.push_back(View::y(flat[flat.size() - 2]));
            }
            util::JsonDoc j;
            j.setString("id", line.constellation);
            j.setDoubleArray("points", flat);
            if (scene) j.setDoubleArray("xy", xy);
            out.appendToArray("constellations", std::move(j));
        }
    }
    if (scene) {
        const auto in = input.getSubDoc("scene");
        util::JsonDoc sc, v;
        v.setDouble("centre", view.centre);
        v.setDouble("horizon", 0.9);   // the horizon at 90 % of the height: a low ground band below (SP-275 Q2)
        sc.setSubDoc("view", std::move(v));
        sc.setSubDoc("lighting", lighting(out.getSubDoc("light"), view, in.getDouble("illumination", 1), in.getDouble("shadow", 1)));
        sc.setString("description", description(out, lat));
        out.setSubDoc("scene", std::move(sc));
    }
    return R::success(std::move(out));
}

namespace {
// Lower-case ASCII, with the Latin-1 Supplement's accented letters folded to their base (the names are mostly ASCII).
std::string fold(const std::string& s) {
    static const char* from[] = {"á", "à", "â", "ä", "ã", "å", "é", "è", "ê", "ë", "í", "ì", "î", "ï", "ó", "ò", "ô", "ö", "õ",
                                 "ú", "ù", "û", "ü", "ñ", "ç", "Á", "É", "Í", "Ó", "Ú", "Ñ", "Ç"};
    static const char to[] = "aaaaaaeeeeiiiiooooouuuuncaeiounc";
    std::string out;
    for (std::size_t i = 0; i < s.size();) {
        bool done = false;
        for (std::size_t k = 0; k < std::size(from); ++k) {
            const std::string_view f = from[k];
            if (s.compare(i, f.size(), f) == 0) { out += to[k]; i += f.size(); done = true; break; }
        }
        if (!done) { out += static_cast<char>(std::tolower(static_cast<unsigned char>(s[i]))); ++i; }
    }
    return out;
}
}  // namespace

RaDec precessJ2000(double ra, double dec, double T) {
    const auto p = precess(ra, dec, T);
    return {p.ra, p.dec};
}

R skyPlaces(const util::JsonDoc& input) {
    if (!input.isObject()) return bad("input must be a JSON object", "invalidArgument");
    const std::string query = fold(input.getString("query"));
    util::JsonDoc out;
    out.setDoubleArray("places", {});
    int n = 0;
    for (const auto& p : skydata::places()) {
        if (!query.empty() && fold(p.name).find(query) == std::string::npos) continue;
        util::JsonDoc j;
        j.setString("name", p.name);
        j.setString("zone", p.zone);
        j.setString("countryCode", std::string(p.countries).substr(0, 2));
        j.setDouble("latitude", p.latitude);
        j.setDouble("longitude", p.longitude);
        out.appendToArray("places", std::move(j));
        if (++n == 50) break;
    }
    return R::success(std::move(out));
}

}  // namespace scrivi::arcade

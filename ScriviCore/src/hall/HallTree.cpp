#include "hall/HallTree.hpp"

#include "keep/Seed.hpp"

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string>
#include <vector>

namespace scrivi::hall {
namespace {

using R = Result<util::JsonDoc>;
constexpr double kPi = 3.14159265358979323846;
constexpr double kTau = 2 * kPi;

double rd(double v, double q) { return std::round(v * q) / q; }

// ⚠️ ONE DRAW PER STATEMENT. C++ does not fix the order in which a function's arguments or a `+` / `*`'s operands are
// evaluated (GCC goes right to left, Clang left to right), so two draws in one expression grow a different tree on Linux.
// Each draw is named first, in the order the tree was signed off with (left to right).
struct Rng {
    keep::SplitMix64 g;
    double unit() { return static_cast<double>(g.next() >> 11) * (1.0 / 9007199254740992.0); }
    double range(double a, double b) { return a + (b - a) * unit(); }
    int pick(int n) { return static_cast<int>(g.below(static_cast<std::uint64_t>(n))); }
    // Strictly inside (0, 1), so a channel at exactly 0 or 1 is all-or-nothing.
    double open() { return 0.001 + 0.998 * unit(); }
};

// A child's seed from its parent's and its place: a limb's shape never depends on how many limbs were made before it,
// so a finer detail cannot move the major structure (Q4).
std::uint64_t childSeed(std::uint64_t parent, std::uint64_t index) {
    keep::SplitMix64 m{parent ^ (0xD1B54A32D192ED03ULL * (index + 1))};
    m.next();
    return m.next();
}

struct Limb {
    int parent = -1;
    double at = 0, angle = 0, length = 0, width = 0, tip = 0.12, curve = 0;
    int level = 0;
    bool root = false;
    double phase = 0, flex = 0;
    std::vector<double> bark;
};

struct Site {
    int limb;
    double at, angle, size, shade, hue, emerge, turn, drop, blossom;
};

struct Detail { int depth; int barkMarks; int rootForkDepth; double leafScale; int leaves[3]; };

struct Grower {
    const Detail& d;
    std::vector<Limb> limbs;
    std::vector<Site> sites;

    void bark(Limb& l, std::uint64_t seed) {
        if (l.width < 2.5) return;
        Rng r{keep::SplitMix64{seed ^ 0xBA4CULL}};
        for (int i = 0; i < d.barkMarks; ++i) l.bark.push_back(rd(r.range(0.08, 0.92), 1000));
    }

    // A branch at `level`; `d.depth − level` levels may grow beneath it.
    void branch(int parent, double at, double angle, double length, double width, int level, std::uint64_t seed) {
        Rng r{keep::SplitMix64{seed}};
        Limb l;
        l.parent = parent; l.at = at; l.angle = angle; l.length = length; l.width = width; l.level = level;
        // Limbs arch upward, away from the side they lean to — the crown domes (the reference, H13.9); the trunk barely bends.
        if (level == 0) {
            l.curve = r.range(-0.08, 0.08);
        } else {
            const double arch = r.range(0.06, 0.3);
            const double jitter = r.range(-0.06, 0.06);
            l.curve = -(angle < 0 ? -1 : 1) * arch + jitter;
        }
        l.tip = level == 0 ? 0.42 : r.range(0.1, 0.18);
        l.phase = r.range(0, kTau);
        l.flex = std::min(1.0, 0.12 * level + r.range(0, 0.15));
        bark(l, seed);
        const int me = static_cast<int>(limbs.size());
        limbs.push_back(std::move(l));
        const int remaining = d.depth - level;

        if (remaining > 0) {
            // Level 1 off the trunk: five to seven, climbing it irregularly; above that two or three, and often a leader.
            const int n = level == 0 ? 5 + r.pick(3) : level < 3 ? 2 + r.pick(2) : 2;
            int side = r.pick(2) ? 1 : -1;
            for (int i = 0; i < n; ++i) {
                const double cAt = level == 0 ? std::min(0.94, 0.4 + (0.52 * i + r.range(-0.12, 0.12) * 0.52) / (n - 1))
                                              : r.range(0.35, 0.92);
                if (r.range(0, 1) < 0.78) side = -side;   // mostly alternating, never quite (H13.9: asymmetric)
                const double cAngle = side * (level == 0 ? r.range(0.6, 1.3) : r.range(0.3, 1.0));
                const double cLen = length * (level == 0 ? r.range(0.62, 0.9) : r.range(0.52, 0.78));
                const double cWidth = width * (level == 0 ? r.range(0.3, 0.42) : r.range(0.45, 0.6));
                branch(me, rd(cAt, 1000), cAngle, cLen, cWidth, level + 1, childSeed(seed, static_cast<std::uint64_t>(i)));
            }
            if (level == 0 || r.range(0, 1) < 0.65) {   // the leader carries the limb on
                const double lAngle = r.range(-0.3, 0.3);
                const double lLen = length * r.range(0.5, 0.68);
                const double lWidth = width * r.range(0.5, 0.6);
                branch(me, 0.97, lAngle, lLen, lWidth, level + 1, childSeed(seed, 99));
            }
        }
        if (level >= 2 && remaining <= 2) leaves(me, remaining, seed);
    }

    void leaves(int limb, int remaining, std::uint64_t seed) {
        Rng r{keep::SplitMix64{seed ^ 0x1EAFULL}};
        const int n = d.leaves[std::min(remaining, 2)];   // finer detail: more twigs, so fewer, smaller leaves on each
        for (int i = 0; i < n; ++i) {
            Site s{};
            s.limb = limb;
            s.at = remaining == 0 ? r.range(0.15, 1.0) : r.range(0.4, 1.0);
            const int leafSide = r.pick(2) ? 1 : -1;
            s.angle = leafSide * r.range(0.35, 1.6);
            s.size = r.range(6.5, 13) * d.leafScale;
            s.shade = r.unit();
            s.hue = r.unit();
            s.emerge = r.open();
            s.turn = 0.001 + 0.749 * r.unit();
            // It falls after it has turned, give or take: the fall channel trails the turn channel. Spread evenly — never
            // clamped, which would pile the late ones onto one value and drop them in the same hour.
            s.drop = 0.02 + 0.96 * (0.7 * (s.turn - 0.001) / 0.749 + 0.3 * r.unit());
            s.blossom = r.open();
            sites.push_back(s);
        }
    }

    // Visible roots: eleven to fifteen spreading at the ground, forking (H13.9: extensive, mandatory).
    void roots(std::uint64_t seed) {
        Rng r{keep::SplitMix64{seed ^ 0x2007ULL}};
        const int n = 13 + r.pick(6);
        for (int i = 0; i < n; ++i) {
            const double spread = -1 + 2.0 * (i + r.range(0.2, 0.8)) / n;   // −1 … 1, left to right
            const double out = std::abs(spread);
            // Spreading along the ground from the foot: the outer ones near level and long, the inner ones diving.
            const double angle = (spread < 0 ? -1 : 1) * (kPi / 2 + r.range(0.04, 0.18) + (1 - out) * 0.5);
            const double len = r.range(110, 220) * (0.55 + 0.65 * out);
            root(-1, 0, angle, len, r.range(10, 22) * (1.15 - 0.4 * out), 1, childSeed(seed ^ 0x2007ULL, i));
        }
    }

    void root(int parent, double at, double angle, double length, double width, int level, std::uint64_t seed) {
        Rng r{keep::SplitMix64{seed}};
        Limb l;
        l.parent = parent; l.at = at; l.angle = angle; l.length = length; l.width = width; l.level = level; l.root = true;
        l.curve = (angle < 0 ? -1 : 1) * r.range(0.02, 0.14);   // bending down into the earth as it goes
        l.tip = r.range(0.08, 0.16);
        l.phase = r.range(0, kTau);
        bark(l, seed);
        const int me = static_cast<int>(limbs.size());
        limbs.push_back(std::move(l));
        if (level > d.rootForkDepth) return;
        const int forks = level == 1 ? 3 + r.pick(3) : 1 + r.pick(2);
        const double down = angle < 0 ? -1 : 1;
        for (int i = 0; i < forks; ++i) {
            const double fAt = rd(r.range(0.25, 0.9), 1000);
            const double fSide = r.range(0, 1) < 0.7 ? down : -down;
            const double fAngle = fSide * r.range(0.25, 0.8);
            const double fLen = length * r.range(0.3, 0.6);
            const double fWidth = width * r.range(0.35, 0.5);
            root(me, fAt, fAngle, fLen, fWidth, level + 1, childSeed(seed, static_cast<std::uint64_t>(i)));
        }
    }
};

// Where each limb sits at rest: its base and its frame's turn, walking parents first (they always come before children).
struct Frame { double x, y, turn; };

std::vector<Frame> frames(const std::vector<Limb>& limbs) {
    std::vector<Frame> f(limbs.size());
    for (std::size_t i = 0; i < limbs.size(); ++i) {
        const Limb& l = limbs[i];
        if (l.parent < 0) { f[i] = {0, 0, l.angle}; continue; }
        const Limb& p = limbs[static_cast<std::size_t>(l.parent)];
        const Frame& pf = f[static_cast<std::size_t>(l.parent)];
        const double lx = p.curve * p.length * l.at * l.at, ly = -p.length * l.at;
        const double c = std::cos(pf.turn), s = std::sin(pf.turn);
        f[i] = {pf.x + lx * c - ly * s, pf.y + lx * s + ly * c, pf.turn + std::atan(2 * p.curve * l.at) + l.angle};
    }
    return f;
}

R badArgument(const std::string& m) { return R::failure({.code = ErrorCode::invalidArgument, .message = m}); }

double smooth(double a, double b, double x) {
    const double t = std::clamp((x - a) / (b - a), 0.0, 1.0);
    return t * t * (3 - 2 * t);
}

bool leap(int y) { return (y % 4 == 0 && y % 100 != 0) || y % 400 == 0; }

}  // namespace

R tree(const util::JsonDoc& input) {
    if (!input.isObject()) return badArgument("input must be a JSON object");
    const std::string id = input.getString("penNameID", "");
    if (id.empty() || id.size() > 256) return badArgument("penNameID must be 1–256 characters");
    const std::string detailName = input.getString("detail", "balanced");
    static const Detail simple{4, 2, 1, 1.3, {9, 5, 2}}, balanced{5, 4, 2, 1.0, {7, 4, 2}}, rich{6, 6, 3, 0.8, {3, 2, 1}};
    const Detail* d = detailName == "simple" ? &simple : detailName == "balanced" ? &balanced : detailName == "rich" ? &rich
                                                                                                                       : nullptr;
    if (!d) return badArgument("unknown detail: " + detailName);

    const std::uint64_t seed = keep::seedFor("hall.tree", id);
    Grower g{*d, {}, {}};
    {
        Rng r{keep::SplitMix64{seed}};
        const double lean = r.range(-0.07, 0.07), length = r.range(235, 275), width = r.range(62, 76);
        g.branch(-1, 0, lean, length, width, 0, childSeed(seed, 1));
    }
    g.roots(seed);

    // Bounds at rest: every limb's outline and every leaf's reach.
    const auto f = frames(g.limbs);
    double minX = std::numeric_limits<double>::max(), minY = minX, maxX = -minX, maxY = -minX;
    auto take = [&](double x, double y, double pad) {
        minX = std::min(minX, x - pad); maxX = std::max(maxX, x + pad);
        minY = std::min(minY, y - pad); maxY = std::max(maxY, y + pad);
    };
    auto at = [&](std::size_t i, double u, double& x, double& y) {
        const Limb& l = g.limbs[i];
        const double lx = l.curve * l.length * u * u, ly = -l.length * u, c = std::cos(f[i].turn), s = std::sin(f[i].turn);
        x = f[i].x + lx * c - ly * s;
        y = f[i].y + lx * s + ly * c;
    };
    for (std::size_t i = 0; i < g.limbs.size(); ++i)
        for (int k = 0; k <= 8; ++k) {
            const double u = k / 8.0;
            double x, y;
            at(i, u, x, y);
            take(x, y, g.limbs[i].width * (1 - u * (1 - g.limbs[i].tip)) / 2);
        }
    for (const auto& s : g.sites) {
        double x, y;
        at(static_cast<std::size_t>(s.limb), s.at, x, y);
        take(x, y, s.size * 2.2);
    }

    util::JsonDoc out;
    out.setInt("version", 1);
    out.setString("penNameID", id);
    out.setString("detail", detailName);
    util::JsonDoc b;
    b.setDouble("minX", rd(minX, 100)); b.setDouble("minY", rd(minY, 100));
    b.setDouble("maxX", rd(maxX, 100)); b.setDouble("maxY", rd(maxY, 100));
    out.setSubDoc("bounds", std::move(b));
    for (const auto& l : g.limbs) {
        util::JsonDoc j;
        j.setInt("parent", l.parent);
        j.setDouble("at", rd(l.at, 1000));
        j.setDouble("angle", rd(l.angle, 10000));
        j.setDouble("length", rd(l.length, 100));
        j.setDouble("width", rd(l.width, 100));
        j.setDouble("tip", rd(l.tip, 1000));
        j.setDouble("curve", rd(l.curve, 10000));
        j.setInt("level", l.level);
        j.setBool("root", l.root);
        j.setDouble("phase", rd(l.phase, 1000));
        j.setDouble("flex", rd(l.flex, 1000));
        j.setDoubleArray("bark", l.bark);
        out.appendToArray("limbs", std::move(j));
    }
    std::vector<double> limb, sat, angle, size, shade, hue, emerge, turn, drop, blossom;
    for (const auto& s : g.sites) {
        limb.push_back(s.limb); sat.push_back(rd(s.at, 1000)); angle.push_back(rd(s.angle, 1000));
        size.push_back(rd(s.size, 100)); shade.push_back(rd(s.shade, 1000)); hue.push_back(rd(s.hue, 1000));
        emerge.push_back(rd(s.emerge, 10000)); turn.push_back(rd(s.turn, 10000)); drop.push_back(rd(s.drop, 10000));
        blossom.push_back(rd(s.blossom, 10000));
    }
    util::JsonDoc sites;
    sites.setDoubleArray("limb", limb); sites.setDoubleArray("at", sat); sites.setDoubleArray("angle", angle);
    sites.setDoubleArray("size", size); sites.setDoubleArray("shade", shade); sites.setDoubleArray("hue", hue);
    sites.setDoubleArray("emerge", emerge); sites.setDoubleArray("turn", turn); sites.setDoubleArray("drop", drop);
    sites.setDoubleArray("blossom", blossom);
    out.setSubDoc("sites", std::move(sites));
    return R::success(std::move(out));
}

R season(const util::JsonDoc& input) {
    if (!input.isObject()) return badArgument("input must be a JSON object");
    const std::string date = input.getString("date", "");
    const std::string hemisphere = input.getString("hemisphere", "northern");
    if (hemisphere != "northern" && hemisphere != "southern") return badArgument("unknown hemisphere: " + hemisphere);
    int y = 0, mo = 0, da = 0, h = 0, mi = 0, se = 0;
    const int n = std::sscanf(date.c_str(), "%4d-%2d-%2dT%2d:%2d:%2d", &y, &mo, &da, &h, &mi, &se);
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    const bool shapeOK = (n == 3 && date.size() == 10) || (n == 5 && date.size() == 16) || (n == 6 && date.size() == 19);
    if (!shapeOK || y < 1 || mo < 1 || mo > 12 || da < 1 || da > days[mo - 1] + (mo == 2 && leap(y) ? 1 : 0) || h > 23 ||
        mi > 59 || se > 59 || h < 0 || mi < 0 || se < 0)
        return badArgument("date must be YYYY-MM-DD or YYYY-MM-DDTHH:MM[:SS]: " + date);

    int dayOfYear = da - 1;
    for (int m = 1; m < mo; ++m) dayOfYear += days[m - 1] + (m == 2 && leap(y) ? 1 : 0);
    const double position = (dayOfYear + (h * 3600 + mi * 60 + se) / 86400.0) / (leap(y) ? 366.0 : 365.0);
    const double botanical = std::fmod(position + (hemisphere == "southern" ? 0.5 : 0.0), 1.0);
    const double m = botanical * 12;   // 0 = the start of January (Northern)

    // Spring's channels belong to the first half of the botanical year, autumn's to the second; each resets only while no
    // leaf is out (winter), so nothing visible jumps at the turn of the year.
    const bool spring = m < 6;
    const double bud = spring ? smooth(1.3, 2.8, m) : 0;
    const double leafOut = spring ? smooth(2.4, 4.8, m) : 1;
    const double bloomX = std::clamp((m - 3.5) / 1.1, -1.0, 1.0);
    const double blossom = 0.35 * (1 - bloomX * bloomX) * (1 - bloomX * bloomX);
    const double turn = spring ? 0 : smooth(8.0, 10.0, m);
    const double fall = spring ? 0 : smooth(8.8, 10.8, m);

    util::JsonDoc out;
    out.setDouble("position", rd(position, 1e6));
    out.setDouble("month", rd(m, 1e5));
    out.setString("hemisphere", hemisphere);
    out.setDouble("bud", rd(bud, 1e4));
    out.setDouble("leafOut", rd(leafOut, 1e4));
    out.setDouble("blossom", rd(blossom, 1e4));
    out.setDouble("turn", rd(turn, 1e4));
    out.setDouble("fall", rd(fall, 1e4));
    return R::success(std::move(out));
}

}  // namespace scrivi::hall

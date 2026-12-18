// [SP-296] T-0906: see TrunkGround.hpp.
#include "trunk/TrunkGround.hpp"

#include "keep/Seed.hpp"

#include <algorithm>
#include <cmath>
#include <string>
#include <vector>

namespace scrivi::trunk {
namespace {

constexpr double kTau = 6.28318530717958647692;

double r4(double v) { return std::round(v * 10000.0) / 10000.0; }

struct Rng {
    keep::SplitMix64 g;
    double unit() { return static_cast<double>(g.next() >> 11) * (1.0 / 9007199254740992.0); }
    double range(double a, double b) { return a + (b - a) * unit(); }
    int pick(int n) { return static_cast<int>(g.below(static_cast<std::uint64_t>(n))); }
    bool chance(double p) { return unit() < p; }
};

struct Prim {
    std::string kind;
    double x = 0, y = 0, r = 0;
    std::vector<double> points;
};

// The outline at angle 0, around the centre, circumradius r.
std::vector<double> outline(Rng& rng, const std::string& kind, double r) {
    std::vector<double> pts;
    auto regular = [&](int n) {
        for (int i = 0; i < n; ++i) {
            const double a = -kTau / 4 + kTau * i / n;   // a point upward
            pts.push_back(r4(r * std::cos(a)));
            pts.push_back(r4(r * std::sin(a)));
        }
    };
    if (kind == "triangle") regular(3);
    else if (kind == "pentagon") regular(5);
    else {   // chamfered: a rectangle of some proportion, its corners cut
        const double aspect = rng.range(0.45, 1.0), a = std::atan(aspect);
        const double w = r * std::cos(a), h = r * std::sin(a), c = std::min(w, h) * rng.range(0.15, 0.4);
        const double xy[] = {-w + c, -h, w - c, -h, w, -h + c, w, h - c, w - c, h, -w + c, h, -w, h - c, -w, -h + c};
        for (double v : xy) pts.push_back(r4(v));
    }
    return pts;
}

void motion(Rng& rng, util::JsonDoc& e) {
    // As subtle as the Keep's at its default; the app's Activity setting scales these.
    util::JsonDoc drift;
    const double amp = rng.range(0.004, 0.012), a = rng.range(0, kTau);
    drift.setDouble("dx", r4(amp * std::cos(a)));
    drift.setDouble("dy", r4(amp * std::sin(a)));
    drift.setDouble("period", r4(rng.range(60, 180)));
    drift.setDouble("phase", r4(rng.range(0, kTau)));
    e.setSubDoc("drift", std::move(drift));
    e.setDouble("rotation", r4(rng.range(0.002, 0.008) * (rng.chance(0.5) ? 1 : -1)));
    util::JsonDoc breathe;
    breathe.setDouble("amp", r4(rng.range(0.004, 0.008)));
    breathe.setDouble("period", r4(rng.range(20, 60)));
    breathe.setDouble("phase", r4(rng.range(0, kTau)));
    e.setSubDoc("breathe", std::move(breathe));
}

}  // namespace

Result<util::JsonDoc> ground(const util::JsonDoc& input) {
    using R = Result<util::JsonDoc>;
    if (!input.isObject()) return R::failure({.code = ErrorCode::invalidArgument, .message = "input must be a JSON object"});
    const std::string seed = input.getString("seed");
    if (seed.empty()) return R::failure({.code = ErrorCode::invalidArgument, .message = "seed is required"});
    const std::string complexity = input.getString("complexity", "balanced");
    int count = 0;
    if (complexity == "simple") count = 8;
    else if (complexity == "balanced") count = 14;
    else if (complexity == "rich") count = 22;
    else return R::failure({.code = ErrorCode::invalidArgument, .message = "unknown complexity: " + complexity});
    Rng rng{keep::SplitMix64{keep::seedFor("trunk.ground", seed)}};

    std::vector<Prim> prims;
    std::vector<util::JsonDoc> extras;
    static const char* kinds[] = {"chamfered", "chamfered", "triangle", "pentagon"};
    for (int i = 0; i < count; ++i) {
        Prim p;
        const double u = rng.unit();   // many small, some medium, few large — as the Keep's
        p.r = u < 0.55 ? rng.range(0.025, 0.07) : u < 0.87 ? rng.range(0.09, 0.2) : rng.range(0.24, 0.42);
        std::vector<const Prim*> hosts;
        for (const auto& q : prims) if (q.r > p.r * 1.4) hosts.push_back(&q);
        if (!hosts.empty() && rng.chance(0.35)) {   // some nest on a larger one
            const Prim& h = *hosts[static_cast<std::size_t>(rng.pick(static_cast<int>(hosts.size())))];
            const double a = rng.range(0, kTau), d = rng.range(0, 0.2) * h.r;
            p.x = h.x + d * std::cos(a);
            p.y = h.y + d * std::sin(a);
        } else {
            p.x = rng.range(0.04, 0.96);
            p.y = rng.range(0.06, 0.94);
        }
        p.kind = kinds[rng.pick(4)];
        p.points = outline(rng, p.kind, p.r);
        util::JsonDoc e;
        e.setDouble("angle", r4(rng.range(0, kTau)));
        const int sides = static_cast<int>(p.points.size() / 2);
        if (p.r >= 0.05 && rng.chance(0.35)) {   // articulated: one or two sides left open
            const int first = rng.pick(sides);
            std::vector<double> open{static_cast<double>(first)};
            if (sides > 4 && rng.chance(0.4)) open.push_back((first + 2) % sides);
            std::sort(open.begin(), open.end());
            e.setDoubleArray("open", open);   // side numbers
        }
        if (p.r >= 0.06 && rng.chance(0.4)) e.setDouble("inset", r4(rng.range(0.7, 0.85)));   // a concentric frame
        motion(rng, e);
        prims.push_back(std::move(p));
        extras.push_back(std::move(e));
    }
    std::vector<std::size_t> order(prims.size());
    for (std::size_t i = 0; i < order.size(); ++i) order[i] = i;
    std::stable_sort(order.begin(), order.end(), [&](std::size_t a, std::size_t b) { return prims[a].r > prims[b].r; });   // large behind

    util::JsonDoc out;
    for (std::size_t i : order) {
        util::JsonDoc j = std::move(extras[i]);
        const Prim& p = prims[i];
        j.setString("kind", p.kind);
        j.setDouble("x", r4(p.x));
        j.setDouble("y", r4(p.y));
        j.setDouble("r", r4(p.r));
        j.setDoubleArray("points", p.points);
        j.setDouble("width", r4(rng.range(0.6, 1.4)));
        out.appendToArray("primitives", std::move(j));
    }
    // A few nonsemantic links between near small and medium primitives, by index (back-to-front order), following their drift.
    const int links = complexity == "simple" ? 1 : complexity == "balanced" ? 2 : 3;
    std::vector<int> joinable;
    for (int i = 0; i < static_cast<int>(order.size()); ++i) if (prims[order[static_cast<std::size_t>(i)]].r < 0.2) joinable.push_back(i);
    for (int k = 0, tries = 0; k < links && joinable.size() >= 2 && tries < 40; ++tries) {
        const int a = joinable[static_cast<std::size_t>(rng.pick(static_cast<int>(joinable.size())))];
        const int b = joinable[static_cast<std::size_t>(rng.pick(static_cast<int>(joinable.size())))];
        const Prim& pa = prims[order[static_cast<std::size_t>(a)]];
        const Prim& pb = prims[order[static_cast<std::size_t>(b)]];
        if (a == b || std::hypot(pa.x - pb.x, pa.y - pb.y) > 0.3) continue;
        ++k;
        util::JsonDoc l;
        l.setInt("from", a);
        l.setInt("to", b);
        l.setDouble("width", r4(rng.range(0.5, 0.9)));
        out.appendToArray("links", std::move(l));
    }
    return R::success(std::move(out));
}

}  // namespace scrivi::trunk

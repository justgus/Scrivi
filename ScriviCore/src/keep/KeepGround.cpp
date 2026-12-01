#include "keep/KeepGround.hpp"

#include "keep/Seed.hpp"

#include <algorithm>
#include <cmath>
#include <set>
#include <string>
#include <vector>

namespace scrivi::keep {
namespace {

constexpr double kTau = 6.28318530717958647692;

double r4(double v) { return std::round(v * 10000.0) / 10000.0; }

struct Rng {
    SplitMix64 g;
    double unit() { return static_cast<double>(g.next() >> 11) * (1.0 / 9007199254740992.0); }
    double range(double a, double b) { return a + (b - a) * unit(); }
    int pick(int n) { return static_cast<int>(g.below(static_cast<std::uint64_t>(n))); }
    bool chance(double p) { return unit() < p; }
};

struct Prim {
    std::string kind;
    double x = 0, y = 0, r = 0;
    util::JsonDoc extra;
};

// A kind for a primitive of radius r: the small ones are the plain shapes; only a larger one carries radial marks (a small
// marked ring reads as a dial). ⛔ Never an evenly ticked ring, never a crosshair (K19.4).
std::string kindFor(Rng& rng, double r) {
    struct W { const char* kind; int weight; double minR; };
    static const W kinds[] = {{"circle", 3, 0}, {"segmented", 3, 0.05}, {"interrupted", 3, 0}, {"eccentric", 2, 0.06},
                              {"arc", 3, 0}, {"satellite", 2, 0.06}, {"orbit", 2, 0.05}, {"radial", 1, 0.12}};
    int total = 0;
    for (const auto& k : kinds) if (r >= k.minR) total += k.weight;
    int roll = rng.pick(total);
    for (const auto& k : kinds) {
        if (r < k.minR) continue;
        if ((roll -= k.weight) < 0) return k.kind;
    }
    return "circle";
}

void shape(Rng& rng, Prim& p) {
    auto& e = p.extra;
    if (p.kind == "segmented") {   // uneven segments, uneven gaps
        const int n = 3 + rng.pick(5);
        std::vector<double> cuts;
        for (int i = 0; i < n; ++i) cuts.push_back(rng.range(0, kTau));
        std::sort(cuts.begin(), cuts.end());
        for (int i = 0; i < n; ++i) {
            const double from = cuts[i], to = i + 1 < n ? cuts[i + 1] : cuts[0] + kTau, gap = rng.range(0.08, 0.25);
            if (to - from <= gap + 0.05) continue;
            util::JsonDoc seg;
            seg.setDouble("start", r4(from + gap / 2));
            seg.setDouble("sweep", r4(to - from - gap));
            e.appendToArray("gaps", std::move(seg));
        }
    } else if (p.kind == "interrupted") {
        e.setDouble("start", r4(rng.range(0, kTau)));
        e.setDouble("sweep", r4(rng.range(4.2, 5.6)));
    } else if (p.kind == "arc") {
        e.setDouble("start", r4(rng.range(0, kTau)));
        e.setDouble("sweep", r4(rng.range(0.7, 2.4)));
    } else if (p.kind == "eccentric") {
        const double r2 = p.r * rng.range(0.45, 0.75), off = (p.r - r2) * rng.range(0.6, 0.9), a = rng.range(0, kTau);
        e.setDouble("r2", r4(r2));
        e.setDouble("ox", r4(off * std::cos(a)));
        e.setDouble("oy", r4(off * std::sin(a)));
    } else if (p.kind == "satellite") {
        e.setDouble("angle", r4(rng.range(0, kTau)));
        e.setDouble("r2", r4(p.r * rng.range(0.18, 0.3)));
    } else if (p.kind == "orbit") {
        e.setDouble("angle", r4(rng.range(0, kTau)));
        e.setDouble("bead", r4(std::clamp(p.r * 0.05, 0.003, 0.007)));   // a bead, never a planet
    } else if (p.kind == "radial") {   // three to seven marks at IRREGULAR angles — never a dial's even ticks
        const int n = 3 + rng.pick(5);
        std::vector<double> marks;
        for (int i = 0; i < n; ++i) marks.push_back(rng.range(0, kTau));
        std::sort(marks.begin(), marks.end());
        e.setDoubleArray("marks", [&] { std::vector<double> m; for (double a : marks) m.push_back(r4(a)); return m; }());
        e.setDouble("inner", r4(p.r * rng.range(0.72, 0.85)));
        e.setDouble("outer", r4(p.r * rng.range(0.92, 1.0)));
    }
}

// The original Living Geometry study's ring: a concentric dashed ring just inside the main one — long and short arcs with small
// gaps — that turns with it (user, 2026-11-30: "the rings also included 'inner arc segments' that would rotate as well").
void innerArcs(Rng& rng, Prim& p) {
    const bool ring = p.kind == "circle" || p.kind == "interrupted" || p.kind == "eccentric" || p.kind == "satellite" || p.kind == "orbit";
    if (!ring || p.r < 0.05 || !rng.chance(0.6)) return;
    util::JsonDoc inner;
    inner.setDouble("ratio", r4(rng.range(0.82, 0.9)));
    bool longOne = rng.chance(0.5);
    for (double at = rng.range(0, 0.4); at < kTau - 0.25;) {
        const double sweep = longOne ? rng.range(0.6, 0.9) : rng.range(0.2, 0.35), gap = rng.range(0.06, 0.12);
        const double fit = std::min(sweep, kTau - at - gap);
        if (fit < 0.12) break;
        util::JsonDoc arc;
        arc.setDouble("start", r4(at));
        arc.setDouble("sweep", r4(fit));
        inner.appendToArray("arcs", std::move(arc));
        at += fit + gap;
        longOne = !longOne;
    }
    p.extra.setSubDoc("innerArcs", std::move(inner));
}

// The same study's ring also carried, just OUTSIDE it, a short run of fine radial ticks and a short arc a little further out
// (user, 2026-11-30: "yes, restore the ticks and outer arc"). A run of ticks over one short sector — never ticks round a whole
// ring, which would be a dial (K19.4). Both turn with the ring.
void outerMarks(Rng& rng, Prim& p) {
    const bool ring = p.kind == "circle" || p.kind == "interrupted" || p.kind == "satellite" || p.kind == "orbit";
    if (!ring || p.r < 0.06 || !rng.chance(0.4)) return;
    util::JsonDoc ticks;
    ticks.setDouble("start", r4(rng.range(0, kTau)));
    ticks.setInt("count", 5 + rng.pick(5));                                 // 5–9
    ticks.setDouble("step", r4(rng.range(0.1, 0.14)));                      // ≤ 1.3 rad of the ring, at most
    ticks.setDouble("from", r4(p.r + 0.004));
    ticks.setDouble("to", r4(p.r + rng.range(0.012, 0.018)));
    p.extra.setSubDoc("ticks", std::move(ticks));
    util::JsonDoc arc;
    arc.setDouble("radius", r4(p.r + rng.range(0.02, 0.026)));
    arc.setDouble("start", r4(rng.range(0, kTau)));
    arc.setDouble("sweep", r4(rng.range(1.0, 1.8)));
    p.extra.setSubDoc("outerArc", std::move(arc));
}

void motion(Rng& rng, Prim& p) {
    auto& e = p.extra;
    // Extremely subtle at the default (Calm) — the user, 2026-11-30: "I was hoping for an extremely subtle default motion." The
    // app's Activity setting scales these (Still 0, Lively more); a tether never more than 1.2 % of the surface.
    util::JsonDoc drift;
    const double amp = rng.range(0.004, 0.012), a = rng.range(0, kTau);
    drift.setDouble("dx", r4(amp * std::cos(a)));
    drift.setDouble("dy", r4(amp * std::sin(a)));
    drift.setDouble("period", r4(rng.range(60, 180)));
    drift.setDouble("phase", r4(rng.range(0, kTau)));
    e.setSubDoc("drift", std::move(drift));
    // Articulated parts turn, each at its own slow rate; a plain circle with nothing inside it has nothing to turn.
    const bool turns = (p.kind != "circle" && p.kind != "eccentric") || e.contains("innerArcs") || e.contains("ticks");
    e.setDouble("rotation", turns ? r4(rng.range(0.002, 0.01) * (rng.chance(0.5) ? 1 : -1)) : 0.0);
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
    const std::string complexity = input.getString("complexity", "balanced");
    int count = 0;
    if (complexity == "simple") count = 8;
    else if (complexity == "balanced") count = 14;
    else if (complexity == "rich") count = 22;
    else return R::failure({.code = ErrorCode::invalidArgument, .message = "unknown complexity: " + complexity});

    // AC-K05: the membership as a SET — order, repeats and positions never reach the seed.
    const auto given = input.getStringArray("membership");
    const std::set<std::string> members(given.begin(), given.end());
    std::string identity;
    for (const auto& id : members) identity += id + "\n";
    const bool empty = members.empty();
    if (empty) { identity = "the empty Keep"; count += 8; }   // Q6: richer, more prominent
    Rng rng{SplitMix64{seedFor("keep.ground", identity)}};

    std::vector<Prim> prims;
    for (int i = 0; i < count; ++i) {
        Prim p;
        const double u = rng.unit();   // broad, weighted sizes: many small, some medium, few large (K19.4)
        p.r = u < 0.55 ? rng.range(0.025, 0.07) : u < 0.87 ? rng.range(0.09, 0.2) : rng.range(0.24, 0.42);
        // Some nest on a larger one (concentric clusters); the rest anywhere.
        std::vector<const Prim*> hosts;
        for (const auto& q : prims) if (q.r > p.r * 1.4) hosts.push_back(&q);
        if (!hosts.empty() && rng.chance(0.35)) {
            const Prim& h = *hosts[static_cast<std::size_t>(rng.pick(static_cast<int>(hosts.size())))];
            const double a = rng.range(0, kTau), d = rng.range(0, 0.2) * h.r;
            p.x = h.x + d * std::cos(a);
            p.y = h.y + d * std::sin(a);
        } else {
            p.x = rng.range(0.04, 0.96);
            p.y = rng.range(0.06, 0.94);
        }
        p.kind = kindFor(rng, p.r);
        shape(rng, p);
        innerArcs(rng, p);
        outerMarks(rng, p);
        motion(rng, p);
        prims.push_back(std::move(p));
    }
    std::stable_sort(prims.begin(), prims.end(), [](const Prim& a, const Prim& b) { return a.r > b.r; });   // large behind

    util::JsonDoc out;
    out.setBool("empty", empty);
    for (auto& p : prims) {
        auto parsed = util::parseJson(p.extra.dump(0));   // every primitive has its motion, so this is always an object
        util::JsonDoc j = std::move(parsed.value());
        j.setString("kind", p.kind);
        j.setDouble("x", r4(p.x));
        j.setDouble("y", r4(p.y));
        j.setDouble("r", r4(p.r));
        j.setDouble("width", r4(rng.range(0.6, 1.4)));
        out.appendToArray("primitives", std::move(j));
    }
    // A few nonsemantic links between small and medium primitives — by index, so they follow their ends' drift.
    const int links = complexity == "simple" ? 1 : complexity == "balanced" ? 2 : 3;
    std::vector<int> joinable;
    for (int i = 0; i < static_cast<int>(prims.size()); ++i) if (prims[static_cast<std::size_t>(i)].r < 0.2) joinable.push_back(i);
    for (int k = 0, tries = 0; k < links && joinable.size() >= 2 && tries < 40; ++tries) {
        const int a = joinable[static_cast<std::size_t>(rng.pick(static_cast<int>(joinable.size())))];
        const int b = joinable[static_cast<std::size_t>(rng.pick(static_cast<int>(joinable.size())))];
        const auto& pa = prims[static_cast<std::size_t>(a)];
        const auto& pb = prims[static_cast<std::size_t>(b)];
        // Near neighbours only: a link across the whole surface reads as a scratch, not a part of the composition.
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

}  // namespace scrivi::keep

#include "keep/KeepWeave.hpp"

#include "keep/Seed.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace scrivi::keep {
namespace {

constexpr double kTau = 6.28318530717958647692;
constexpr int kCells = 16;   // the lattice over the surface; paths may run one cell beyond each edge

double r4(double v) { return std::round(v * 10000.0) / 10000.0; }

struct Rng {
    SplitMix64 g;
    double unit() { return static_cast<double>(g.next() >> 11) * (1.0 / 9007199254740992.0); }
    double range(double a, double b) { return a + (b - a) * unit(); }
    int pick(int n) { return static_cast<int>(g.below(static_cast<std::uint64_t>(n))); }
    int between(int a, int b) { return a + pick(b - a + 1); }   // inclusive
    bool chance(double p) { return unit() < p; }
};

struct Pt { double x, y; };
using Lattice = std::pair<int, int>;

struct Path {
    std::vector<Pt> points;
    bool closed = false;
    std::string kind;
    std::vector<Lattice> attachable;   // lattice points ON the path where a spur may join it
    int x0 = 0, y0 = 0, w = 0, h = 0;  // a loop's rectangle
};

// The eight directions, clockwise from east: a turn is ±1 (45°) or ±2 (90°).
const int kDir[8][2] = {{1, 0}, {1, 1}, {0, 1}, {-1, 1}, {-1, 0}, {-1, -1}, {0, -1}, {1, -1}};

void push(Path& p, Pt q) {
    if (!p.points.empty() && std::fabs(p.points.back().x - q.x) < 1e-9 && std::fabs(p.points.back().y - q.y) < 1e-9) return;
    p.points.push_back(q);
}

// A straight run in unit steps, so every lattice point along it is on the path (a place a spur may join).
void run(Path& p, Lattice from, Lattice to) {
    const int dx = (to.first > from.first) - (to.first < from.first), dy = (to.second > from.second) - (to.second < from.second);
    for (Lattice at = from;; at = {at.first + dx, at.second + dy}) {
        push(p, {double(at.first), double(at.second)});
        p.attachable.push_back(at);
        if (at == to) break;
    }
}

// A loop: a lattice rectangle whose corners are each plain, chamfered (a 45° cut) or rounded (a quarter circle) — orthogonal and
// diagonal runs with occasional curves (K20).
// `host`: a loop to interlace with (user, 2026-11-30: "More overlap between loops") — the new one straddles a corner region of it,
// so their sides cross; the clash check still refuses one that runs along or touches it.
Path loop(Rng& rng, const Path* host) {
    const int w = rng.between(4, 10), h = rng.between(4, 10);
    const int c = std::min(w, h) >= 6 ? rng.between(1, 2) : 1;   // the size of a corner's cut or curve, in cells
    int x0 = rng.between(-1, kCells + 1 - w), y0 = rng.between(-1, kCells + 1 - h);
    if (host) {   // a corner of the new rectangle lies strictly inside the host, the opposite corner outside it
        x0 = std::clamp(host->x0 + rng.between(1, host->w - 1) - (rng.chance(0.5) ? 0 : w), -1, kCells + 1 - w);
        y0 = std::clamp(host->y0 + rng.between(1, host->h - 1) - (rng.chance(0.5) ? 0 : h), -1, kCells + 1 - h);
    }
    const Lattice corner[4] = {{x0, y0}, {x0 + w, y0}, {x0 + w, y0 + h}, {x0, y0 + h}};
    const int in[4][2] = {{0, -1}, {1, 0}, {0, 1}, {-1, 0}};   // the direction of travel INTO each corner (clockwise)
    Path p;
    p.closed = true;
    p.kind = "loop";
    p.x0 = x0; p.y0 = y0; p.w = w; p.h = h;
    // Each corner's entry and exit point (c cells back along the side it arrives on, c cells on along the side it leaves by).
    std::vector<std::pair<Lattice, Lattice>> cut(4);
    std::vector<int> type(4);
    for (int k = 0; k < 4; ++k) {
        const double roll = rng.unit();
        type[k] = roll < 0.45 ? 0 : roll < 0.8 ? 1 : 2;   // plain · chamfered · rounded
        const auto [cx, cy] = corner[k];
        const int* o = in[(k + 1) % 4];
        cut[k] = type[k] == 0 ? std::make_pair(corner[k], corner[k])
                              : std::make_pair(Lattice{cx - in[k][0] * c, cy - in[k][1] * c}, Lattice{cx + o[0] * c, cy + o[1] * c});
    }
    for (int k = 0; k < 4; ++k) {
        const auto [entry, exit] = cut[k];
        if (type[k] == 2) {   // a quarter circle of c cells, centred inside the turn, flattened into short chords
            const Pt centre{double(entry.first + exit.first - corner[k].first), double(entry.second + exit.second - corner[k].second)};
            const double a0 = std::atan2(entry.second - centre.y, entry.first - centre.x);
            const double a1 = std::atan2(exit.second - centre.y, exit.first - centre.x);
            double sweep = a1 - a0;
            while (sweep > kTau / 2) sweep -= kTau;
            while (sweep < -kTau / 2) sweep += kTau;
            push(p, {double(entry.first), double(entry.second)});
            p.attachable.push_back(entry);
            for (int j = 1; j < 16; ++j) {
                const double a = a0 + sweep * j / 16;
                push(p, {centre.x + c * std::cos(a), centre.y + c * std::sin(a)});
            }
        } else {
            run(p, entry, entry);
        }
        // Then the side to the next corner's entry (a chamfer is the diagonal step from this entry to this exit).
        run(p, exit, cut[(k + 1) % 4].first);
    }
    if (p.points.size() > 1) {   // the run back to the first corner ends where the loop began
        const auto& a = p.points.front();
        const auto& b = p.points.back();
        if (std::fabs(a.x - b.x) < 1e-9 && std::fabs(a.y - b.y) < 1e-9) p.points.pop_back();
    }
    return p;
}

// On the surface or its edge: an off-screen spur walks until it is a cell beyond.
bool within(Lattice q) { return q.first >= 0 && q.first <= kCells && q.second >= 0 && q.second <= kCells; }

// A spur from a loop: it ends (a terminus), runs off the nearest edge, or bridges to another loop (two nodes).
// `paths` holds the loops first (`loops` of them), then earlier spurs; a spur joins and bridges only loops.
Path spur(Rng& rng, const std::vector<Path>& paths, int loops, int from, std::string kind) {
    const auto& host = paths[std::size_t(from)].attachable;
    Lattice at = host[std::size_t(rng.pick(int(host.size())))];
    Path p;
    p.kind = kind;
    run(p, at, at);
    if (kind == "bridge") {   // diagonal steps until level with the target, then straight: a lattice route
        const auto& to = paths[std::size_t((from + 1 + rng.pick(loops - 1)) % loops)].attachable;
        const Lattice target = to[std::size_t(rng.pick(int(to.size())))];
        while (at != target) {
            const int dx = (target.first > at.first) - (target.first < at.first), dy = (target.second > at.second) - (target.second < at.second);
            at = {at.first + dx, at.second + dy};
            push(p, {double(at.first), double(at.second)});
        }
        return p;
    }
    int d = rng.pick(8);
    if (kind == "offscreen") {   // head for the nearest edge, then keep going until a cell beyond it
        const int toEdge[4] = {kCells - at.first, kCells - at.second, at.first, at.second};   // E, S, W, N
        const int base = int(std::min_element(toEdge, toEdge + 4) - toEdge) * 2;
        for (int step = 0; step < 2 * kCells && within(at); ++step) {
            d = step > 0 && rng.chance(0.25) ? (base + (rng.chance(0.5) ? 1 : 7)) % 8 : base;   // now and then a 45° jog
            at = {at.first + kDir[d][0], at.second + kDir[d][1]};
            push(p, {double(at.first), double(at.second)});
        }
        return p;
    }
    const int steps = rng.between(3, 7);   // a terminus: a short walk that turns 45° or 90° now and then
    for (int s = 0; s < steps; ++s) {
        if (s > 0 && rng.chance(0.35)) d = (d + (rng.chance(0.5) ? 1 : 7) * (rng.chance(0.3) ? 2 : 1)) % 8;
        const Lattice next{at.first + kDir[d][0], at.second + kDir[d][1]};
        if (next.first < -1 || next.first > kCells + 1 || next.second < -1 || next.second > kCells + 1) break;   // a cell beyond, at most
        at = next;
        push(p, {double(at.first), double(at.second)});
    }
    return p;
}

// Collinear points dropped: each straight run one segment, so a crossing falls INSIDE both runs.
// `keep`: points that stay vertices anyway (the nodes).
std::vector<Pt> runs(const std::vector<Pt>& pts, bool closed, const std::vector<Pt>& keep = {}) {
    std::vector<Pt> out;
    const std::size_t n = pts.size();
    for (std::size_t i = 0; i < n; ++i) {
        if (!closed && (i == 0 || i + 1 == n)) { out.push_back(pts[i]); continue; }
        const Pt& a = pts[(i + n - 1) % n];
        const Pt& b = pts[i];
        const Pt& c = pts[(i + 1) % n];
        const double cross = (b.x - a.x) * (c.y - b.y) - (b.y - a.y) * (c.x - b.x);
        const double dot = (b.x - a.x) * (c.x - b.x) + (b.y - a.y) * (c.y - b.y);
        const bool node = std::any_of(keep.begin(), keep.end(), [&](const Pt& q) { return std::hypot(q.x - b.x, q.y - b.y) < 1e-6; });
        if (std::fabs(cross) > 1e-9 || dot < 0 || node) out.push_back(b);
    }
    return out;
}

std::vector<std::pair<Pt, Pt>> segmentsOf(const std::vector<Pt>& pts, bool closed) {
    std::vector<std::pair<Pt, Pt>> s;
    for (std::size_t i = 0; i + 1 < pts.size(); ++i) s.push_back({pts[i], pts[i + 1]});
    if (closed && pts.size() > 2) s.push_back({pts.back(), pts.front()});
    return s;
}

// K20: threads cross cleanly or join at a node — never run along each other, and never touch (a corner on another thread, a
// thread ending on one) except at `allowed`, the new path's own nodes.
bool clashes(const std::pair<Pt, Pt>& s, const std::pair<Pt, Pt>& t, const std::vector<Pt>& allowed) {
    constexpr double eps = 1e-6;
    const double rx = s.second.x - s.first.x, ry = s.second.y - s.first.y, qx = t.second.x - t.first.x, qy = t.second.y - t.first.y;
    const double den = rx * qy - ry * qx, wx = t.first.x - s.first.x, wy = t.first.y - s.first.y;
    if (std::fabs(den) < eps) {   // parallel: a clash only if on one line AND overlapping
        if (std::fabs(wx * ry - wy * rx) > eps) return false;
        const double len2 = rx * rx + ry * ry;
        const double a = (wx * rx + wy * ry) / len2, b = ((t.second.x - s.first.x) * rx + (t.second.y - s.first.y) * ry) / len2;
        return std::max(a, b) > eps && std::min(a, b) < 1 - eps;
    }
    const double u = (wx * qy - wy * qx) / den, v = (wx * ry - wy * rx) / den;
    if (u < -eps || u > 1 + eps || v < -eps || v > 1 + eps) return false;
    if (u > eps && u < 1 - eps && v > eps && v < 1 - eps) return false;   // a clean crossing
    const Pt at{s.first.x + u * rx, s.first.y + u * ry};
    for (const auto& q : allowed) if (std::hypot(q.x - at.x, q.y - at.y) < 1e-4) return false;
    return true;
}

bool clashes(const Path& p, const std::vector<Path>& placed, const std::vector<Pt>& allowed) {
    const auto mine = segmentsOf(runs(p.points, p.closed), p.closed);
    for (const auto& q : placed)
        for (const auto& t : segmentsOf(runs(q.points, q.closed), q.closed))
            for (const auto& s : mine) if (clashes(s, t, allowed)) return true;
    for (std::size_t i = 0; i < mine.size(); ++i)   // nor along or onto itself
        for (std::size_t j = i + 2; j < mine.size(); ++j)
            if (!(p.closed && i == 0 && j + 1 == mine.size()) && clashes(mine[i], mine[j], {})) return true;
    return false;
}

}  // namespace

Result<util::JsonDoc> weave(const util::JsonDoc& input) {
    using R = Result<util::JsonDoc>;
    if (!input.isObject()) return R::failure({.code = ErrorCode::invalidArgument, .message = "input must be a JSON object"});
    const std::string density = input.getString("density", "normal");
    int loops = 0, spurs = 0;   // Q2: ~5–8 paths at Normal
    if (density == "sparse") { loops = 3; spurs = 1; }
    else if (density == "normal") { loops = 4; spurs = 3; }
    else if (density == "dense") { loops = 6; spurs = 4; }
    else return R::failure({.code = ErrorCode::invalidArgument, .message = "unknown density: " + density});

    // AC-K05 (as for the Ground): the membership as a SET — order, repeats and positions never reach the seed.
    const auto given = input.getStringArray("membership");
    const std::set<std::string> members(given.begin(), given.end());
    std::string identity;
    for (const auto& id : members) identity += id + "\n";
    const bool empty = members.empty();
    if (empty) { identity = "the empty Keep"; loops += 2; spurs += 1; }   // Q2: a fuller profile
    Rng rng{SplitMix64{seedFor("keep.weave", identity)}};

    std::vector<Path> paths;
    for (int i = 0; i < loops; ++i) {
        for (int attempt = 0; attempt < 40; ++attempt) {   // deterministic: the same draws in the same order
            const Path* host = !paths.empty() && rng.chance(0.85) ? &paths[std::size_t(rng.pick(int(paths.size())))] : nullptr;
            Path p = loop(rng, host);
            if (!clashes(p, paths, {})) { paths.push_back(std::move(p)); break; }
        }
    }
    loops = int(paths.size());
    std::map<Lattice, std::set<int>> joins;   // a node: where a spur's end lies on another path
    for (int i = 0; i < spurs; ++i) {
        const double roll = rng.unit();
        const std::string kind = roll < 0.4 ? "terminus" : roll < 0.7 || loops < 2 ? "offscreen" : "bridge";
        int from = 0;
        Path p;
        for (int attempt = 0; attempt < 40; ++attempt) {
            from = rng.pick(loops);
            Path q = spur(rng, paths, loops, from, kind);
            if (q.points.size() < 2) continue;
            std::vector<Pt> allowed{q.points.front()};
            if (kind == "bridge") allowed.push_back(q.points.back());
            if (!clashes(q, paths, allowed)) { p = std::move(q); break; }
        }
        if (p.points.size() < 2) continue;
        const int index = int(paths.size());
        auto at = [](const Pt& q) { return Lattice{int(std::lround(q.x)), int(std::lround(q.y))}; };
        joins[at(p.points.front())].insert({from, index});
        if (kind == "bridge") {
            const Lattice end = at(p.points.back());
            for (int k = 0; k < loops; ++k)
                if (std::find(paths[std::size_t(k)].attachable.begin(), paths[std::size_t(k)].attachable.end(), end) !=
                    paths[std::size_t(k)].attachable.end()) joins[end].insert({k, index});
        }
        paths.push_back(std::move(p));
    }

    std::vector<Pt> nodePoints;
    for (const auto& [at, which] : joins) nodePoints.push_back({double(at.first), double(at.second)});
    util::JsonDoc out;
    out.setBool("empty", empty);
    for (const auto& p : paths) {
        util::JsonDoc j;
        std::vector<double> flat;
        for (const auto& q : runs(p.points, p.closed, nodePoints)) { flat.push_back(r4(q.x / kCells)); flat.push_back(r4(q.y / kCells)); }
        j.setDoubleArray("points", flat);
        j.setBool("closed", p.closed);
        j.setString("kind", p.kind);
        out.appendToArray("paths", std::move(j));
    }
    for (const auto& [at, which] : joins) {
        util::JsonDoc n;
        n.setDouble("x", r4(double(at.first) / kCells));
        n.setDouble("y", r4(double(at.second) / kCells));
        n.setDoubleArray("paths", std::vector<double>(which.begin(), which.end()));
        out.appendToArray("nodes", std::move(n));
    }
    // Q4: three slow waves; their amplitudes sum to at most 1.2 % of the surface — extremely subtle at the default.
    for (int i = 0; i < 3; ++i) {
        util::JsonDoc w;
        const double amp = rng.range(0.002, 0.004), a = rng.range(0, kTau);
        w.setDouble("ax", r4(amp * std::cos(a)));
        w.setDouble("ay", r4(amp * std::sin(a)));
        w.setDouble("kx", r4(rng.range(-6, 6)));
        w.setDouble("ky", r4(rng.range(-6, 6)));
        w.setDouble("period", r4(rng.range(60, 180)));
        w.setDouble("phase", r4(rng.range(0, kTau)));
        out.appendToArray("motion", std::move(w));
    }
    return R::success(std::move(out));
}

}  // namespace scrivi::keep

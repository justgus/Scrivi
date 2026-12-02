#include "keep/KeepWeave.hpp"

#include "keep/Seed.hpp"

#include <algorithm>
#include <cmath>
#include <map>
#include <set>
#include <string>
#include <tuple>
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

// --- T-0762: the crossings and their order (a straight port of the Mac's `WeaveRenderer.crossings`, SP-253) -------------------

namespace {

struct XThread { std::vector<Pt> points; bool closed = false; };
struct Hit { Pt point; int a, b; double ta, tb; Pt da, db; };
struct BaseCrossing { int upper, lower; double along; };

std::vector<std::pair<Pt, Pt>> segments(const XThread& t) {
    std::vector<std::pair<Pt, Pt>> s;
    for (std::size_t i = 0; i + 1 < t.points.size(); ++i) s.emplace_back(t.points[i], t.points[i + 1]);
    if (t.closed && t.points.size() > 1) s.emplace_back(t.points.back(), t.points.front());
    return s;
}

Pt direction(const std::pair<Pt, Pt>& s) {
    const double dx = s.second.x - s.first.x, dy = s.second.y - s.first.y, l = std::max(std::hypot(dx, dy), 1e-9);
    return {dx / l, dy / l};
}

// Segment p→p2 against q→q2: the point and each one's fraction, half-open [0, 1) so a shared vertex counts once.
bool intersect(Pt p, Pt p2, Pt q, Pt q2, Pt& at, double& u, double& v) {
    const double rx = p2.x - p.x, ry = p2.y - p.y, sx = q2.x - q.x, sy = q2.y - q.y;
    const double den = rx * sy - ry * sx;
    if (std::fabs(den) <= 1e-9) return false;
    u = ((q.x - p.x) * sy - (q.y - p.y) * sx) / den;
    v = ((q.x - p.x) * ry - (q.y - p.y) * rx) / den;
    if (!(u >= 0 && u < 1 && v >= 0 && v < 1)) return false;
    at = {p.x + u * rx, p.y + u * ry};
    return true;
}

double position(const Hit& h, int thread) { return h.a == thread ? h.ta : h.tb; }

}  // namespace

Result<util::JsonDoc> weaveCrossings(const util::JsonDoc& input) {
    using R = Result<util::JsonDoc>;
    const auto refuse = [](std::string m) { return R::failure({.code = ErrorCode::invalidArgument, .message = std::move(m)}); };
    if (!input.isObject()) return refuse("input must be a JSON object");
    std::vector<XThread> threads;
    for (std::size_t i = 0; i < input.arraySize("threads"); ++i) {
        const auto t = input.arrayItem("threads", i);
        const auto flat = t.getDoubleArray("points");
        if (flat.size() % 2 != 0) return refuse("a thread's points must be x, y pairs");
        XThread x{.closed = t.getBool("closed")};
        for (std::size_t k = 0; k < flat.size(); k += 2) {
            if (!std::isfinite(flat[k]) || !std::isfinite(flat[k + 1])) return refuse("a thread's point is not a number");
            x.points.push_back({flat[k], flat[k + 1]});
        }
        threads.push_back(std::move(x));
    }
    const auto nodeFlat = input.getDoubleArray("nodes");
    if (nodeFlat.size() % 2 != 0) return refuse("nodes must be x, y pairs");
    std::vector<BaseCrossing> base;
    const bool hasBase = input.arraySize("base") > 0;
    for (std::size_t i = 0; i < input.arraySize("base"); ++i) {
        const auto b = input.arrayItem("base", i);
        const int up = b.getInt("upper", -1), lo = b.getInt("lower", -1);
        if (up < 0 || lo < 0 || up >= int(threads.size()) || lo >= int(threads.size())) return refuse("a base crossing names no thread");
        base.push_back({up, lo, b.getDouble("along")});
    }

    // Every crossing: each pair of segments, a thread against itself too (not its neighbours, nor a loop's last against its first).
    std::vector<Hit> hits;
    std::vector<std::vector<std::pair<Pt, Pt>>> segs;
    for (const auto& t : threads) segs.push_back(segments(t));
    const int n = int(threads.size());
    for (int a = 0; a < n; ++a) {
        for (int b = a; b < n; ++b) {
            for (std::size_t i = 0; i < segs[a].size(); ++i) {
                for (std::size_t j = 0; j < segs[b].size(); ++j) {
                    if (a == b && (j <= i + 1 || (threads[a].closed && i == 0 && j == segs[a].size() - 1))) continue;
                    Pt at{}; double u = 0, v = 0;
                    if (!intersect(segs[a][i].first, segs[a][i].second, segs[b][j].first, segs[b][j].second, at, u, v)) continue;
                    hits.push_back({at, a, b, double(i) + u, double(j) + v, direction(segs[a][i]), direction(segs[b][j])});
                }
            }
        }
    }
    // Alternate along each thread in turn (the Celtic rule), keeping what an earlier thread set.
    std::vector<int> over(hits.size(), -1);   // 1: hit.a passes over hit.b
    for (int t = 0; t < n; ++t) {
        std::vector<std::tuple<double, std::size_t, bool>> along;
        for (std::size_t k = 0; k < hits.size(); ++k) {
            if (hits[k].a == t) along.emplace_back(hits[k].ta, k, true);
            if (hits[k].b == t) along.emplace_back(hits[k].tb, k, false);
        }
        std::stable_sort(along.begin(), along.end(), [](const auto& l, const auto& r) { return std::get<0>(l) < std::get<0>(r); });
        bool next = true;   // t's state at its next crossing: over
        for (const auto& [_, k, isA] : along) {
            if (over[k] >= 0) { const bool o = over[k] == 1; next = !(isA ? o : !o); }
            else { over[k] = (isA ? next : !next) ? 1 : 0; next = !next; }
        }
    }
    // K20: a moving crossing keeps its base counterpart's order — matched by sequence along the lower-numbered thread.
    std::map<std::size_t, int> inherited;   // hit → the upper thread its base counterpart had
    if (hasBase) {
        std::set<std::pair<int, int>> pairs;
        for (const auto& h : hits) pairs.insert({std::min(h.a, h.b), std::max(h.a, h.b)});
        for (const auto& pair : pairs) {
            const int m = pair.first;
            const double length = double(segs[m].size());
            std::vector<std::size_t> now;
            for (std::size_t k = 0; k < hits.size(); ++k) {
                if (std::min(hits[k].a, hits[k].b) == pair.first && std::max(hits[k].a, hits[k].b) == pair.second) now.push_back(k);
            }
            std::stable_sort(now.begin(), now.end(), [&](std::size_t l, std::size_t r) { return position(hits[l], m) < position(hits[r], m); });
            std::vector<BaseCrossing> was;
            for (const auto& b : base) {
                if (std::min(b.upper, b.lower) == pair.first && std::max(b.upper, b.lower) == pair.second) was.push_back(b);
            }
            std::stable_sort(was.begin(), was.end(), [](const auto& l, const auto& r) { return l.along < r.along; });
            if (now.size() != was.size() || now.empty()) continue;
            const bool closed = threads[m].closed;
            const auto cost = [&](std::size_t r) {
                double sum = 0;
                for (std::size_t i = 0; i < now.size(); ++i) {
                    const double d = std::fabs(position(hits[now[i]], m) - was[(i + r) % was.size()].along);
                    sum += closed ? std::min(d, length - d) : d;
                }
                return sum;
            };
            std::size_t best = 0;   // the rotation that moves the crossings least (a loop's start may have been passed)
            if (closed) {
                for (std::size_t r = 1; r < now.size(); ++r) if (cost(r) < cost(best)) best = r;
            }
            for (std::size_t i = 0; i < now.size(); ++i) inherited[now[i]] = was[(i + best) % was.size()].upper;
        }
    }
    util::JsonDoc out;
    out.setDoubleArray("crossings", {});   // present even when there are none
    for (std::size_t k = 0; k < hits.size(); ++k) {
        const Hit& h = hits[k];
        bool aOver = over[k] != 0;   // -1 (never set) reads as over, as the Mac's `?? true`
        if (const auto it = inherited.find(k); it != inherited.end()) aOver = it->second == h.a;
        bool atNode = false;
        for (std::size_t q = 0; q + 1 < nodeFlat.size(); q += 2) {
            if (std::hypot(nodeFlat[q] - h.point.x, nodeFlat[q + 1] - h.point.y) < 1) { atNode = true; break; }
        }
        if (atNode) continue;
        util::JsonDoc c;
        c.setDouble("x", h.point.x);
        c.setDouble("y", h.point.y);
        c.setInt("upper", aOver ? h.a : h.b);
        c.setInt("lower", aOver ? h.b : h.a);
        const Pt ud = aOver ? h.da : h.db, ld = aOver ? h.db : h.da;
        c.setDoubleArray("upperDirection", {ud.x, ud.y});
        c.setDoubleArray("lowerDirection", {ld.x, ld.y});
        c.setDouble("along", position(h, std::min(h.a, h.b)));
        out.appendToArray("crossings", std::move(c));
    }
    return R::success(std::move(out));
}

}  // namespace scrivi::keep

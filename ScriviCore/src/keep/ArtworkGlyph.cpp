#include "keep/ArtworkGlyph.hpp"

#include "keep/Seed.hpp"

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstdlib>

namespace scrivi::keep {
namespace {

constexpr double kPi = 3.14159265358979323846;

double r4(double v) { return std::round(v * 10000.0) / 10000.0; }

struct Pt { double x = 0, y = 0; };

struct Box {
    double x = 0, y = 0, w = 1, h = 1;
    [[nodiscard]] Pt at(double u, double v) const { return {x + u * w, y + v * h}; }
    [[nodiscard]] Box inset(double f) const { return {x + w * f, y + h * f, w * (1 - 2 * f), h * (1 - 2 * f)}; }
    [[nodiscard]] Box sub(double u0, double v0, double u1, double v1) const {
        return {x + u0 * w, y + v0 * h, (u1 - u0) * w, (v1 - v0) * h};
    }
};

// The brush's strokes. A compound stroke (a turn, a hook) is one stroke, as a brush draws it.
enum class Kind { H, S, P, N, D, T, HZ, HG, SG, SZ, HZG, R };   // R: a rune's cut line

const char* kindName(Kind k) {
    switch (k) {
        case Kind::H: return "h";     case Kind::S: return "s";    case Kind::P: return "p";
        case Kind::N: return "n";     case Kind::D: return "d";    case Kind::T: return "t";
        case Kind::HZ: return "hz";   case Kind::HG: return "hg";  case Kind::SG: return "sg";
        case Kind::SZ: return "sz";   case Kind::HZG: return "hzg";  case Kind::R: return "r";
    }
    return "?";
}

struct Stroke {
    Kind kind;
    std::vector<Pt> key;        // the stroke's key points; straight runs between them, a curve when `curve` is set
    Pt bend{};                  // P / N / T: the control point of the curve
    bool curve = false;
    bool needle = false;        // S: ends in a fine point rather than a pressed stop
    bool accent = false;        // a Generated Design's border: drawn in the accent colour, finer (SP-251 D1)
};

struct Rng {   // the generator's random source, and the style it draws in
    SplitMix64 g;
    bool kanji = false;
    std::string label;   // what the last component drew ("kou1" is 日) — the real-character check reads it
    int flats = 0;       // kanji: flat radicals placed (艹 宀 灬 心) — one per character, or they stack
    double unit() { return static_cast<double>(g.next() >> 11) * (1.0 / 9007199254740992.0); }
    double range(double a, double b) { return a + (b - a) * unit(); }
    int pick(int n) { return static_cast<int>(g.below(static_cast<std::uint64_t>(n))); }
    bool chance(double p) { return unit() < p; }
};

// --- strokes -----------------------------------------------------------------------------------------------------------

Stroke hStroke(Pt a, Pt b) { return {Kind::H, {a, {b.x, b.y - 0.05 * (b.x - a.x)}}}; }   // a horizontal rises a little
Stroke sStroke(Pt a, Pt b, bool needle = false) { Stroke s{Kind::S, {a, b}}; s.needle = needle; return s; }
Stroke curved(Kind k, Pt a, Pt c, Pt b) { Stroke s{k, {a, b}}; s.bend = c; s.curve = true; return s; }
Stroke turn(Kind k, std::vector<Pt> pts) { return {k, std::move(pts)}; }

// The falling strokes: P sweeps down to the left, N down to the right.
Stroke pStroke(Pt a, Pt b) { return curved(Kind::P, a, {a.x - 0.1 * (a.x - b.x), a.y + 0.6 * (b.y - a.y)}, b); }
Stroke nStroke(Pt a, Pt b) { return curved(Kind::N, a, {a.x + 0.35 * (b.x - a.x), a.y + 0.75 * (b.y - a.y)}, b); }
Stroke dStroke(Pt a, double size, bool left = false) {
    size *= 1.3;   // a dot is longer than the brush is wide, or it reads as a blot
    const Pt b{a.x + (left ? -0.6 : 0.6) * size, a.y + size};
    return curved(Kind::D, a, {a.x + (left ? -0.05 : 0.35) * size, a.y + 0.6 * size}, b);
}
Stroke tStroke(Pt a, Pt b) { return curved(Kind::T, a, {a.x + 0.4 * (b.x - a.x), a.y + 0.55 * (b.y - a.y)}, b); }

// --- components (each emits its strokes in stroke order) ----------------------------------------------------------------

enum Fit : unsigned { kAny = 7, kNarrow = 1, kSquare = 2, kFlat = 4 };

Fit fitOf(const Box& b) {
    const double r = b.w / b.h;
    return r < 0.62 ? kNarrow : r > 1.6 ? kFlat : kSquare;
}

using Out = std::vector<Stroke>;

// 口 日 目 田 — a box, perhaps divided. Order: left side, top-and-right turn, inner strokes, closing bottom.
void kou(Box b, Rng& r, Out& o) {
    const double sq = std::min(b.w, b.h * 1.1);
    b = {b.x + (b.w - sq) / 2, b.y, sq, b.h};
    const double v0 = r.range(0.05, 0.15), v1 = r.range(0.85, 0.95);
    o.push_back(sStroke(b.at(0.08, v0), b.at(0.1, v1)));
    o.push_back(turn(Kind::HZ, {b.at(0.08, v0), b.at(0.92, v0 - 0.03), b.at(0.88, v1)}));
    const int inner = r.pick(std::clamp(static_cast<int>(b.h / 0.11) - 1, 1, 4));   // 0 … 3 inner lines, as room allows
    if (inner == 3 && r.chance(0.5)) {   // 田
        r.label += "t";
        const double m = (v0 + v1) / 2;
        o.push_back(sStroke(b.at(0.5, v0 + 0.02), b.at(0.5, v1 - 0.02)));
        o.push_back(hStroke(b.at(0.12, m), b.at(0.86, m)));
    } else {
        r.label += std::to_string(inner);
        for (int i = 1; i <= inner; ++i) {
            const double v = v0 + (v1 - v0) * i / (inner + 1);
            o.push_back(hStroke(b.at(0.12, v), b.at(0.86, v)));
        }
    }
    o.push_back(hStroke(b.at(0.1, v1), b.at(0.9, v1 - 0.01)));
}

// 十 土 王 干 — horizontals crossed by a vertical. The last horizontal closes it when it sits below the crossing.
void cross(Box b, Rng& r, Out& o) {
    const int n = 1 + r.pick(std::clamp(static_cast<int>(b.h / 0.14), 1, 3));
    std::vector<double> vs;
    for (int i = 0; i < n; ++i) vs.push_back(n == 1 ? r.range(0.4, 0.55) : 0.15 + 0.7 * i / (n - 1));
    const bool closes = n >= 2 && r.chance(0.7);
    const double top = closes ? vs.front() - r.range(0.0, 0.1) : 0.06, bottom = closes ? vs.back() : 0.94;
    for (int i = 0; i < n - (closes ? 1 : 0); ++i) {
        const double inset = (i == 0 && n > 1) ? r.range(0.15, 0.25) : r.range(0.05, 0.12);
        o.push_back(hStroke(b.at(inset, vs[i]), b.at(1 - inset, vs[i])));
    }
    const double u = r.range(0.47, 0.53);
    const bool hook = !closes && r.chance(0.4);
    r.label += std::to_string(n) + (closes ? "c" : "") + (hook ? "g" : "");
    if (hook) o.push_back(turn(Kind::SG, {b.at(u, top), b.at(u, 0.88), b.at(u - 0.12, 0.8)}));
    else o.push_back(sStroke(b.at(u, top), b.at(u, bottom), !closes && r.chance(0.5)));
    if (closes) o.push_back(hStroke(b.at(0.04, vs.back()), b.at(0.96, vs.back())));
}

// 木 — a horizontal, a vertical, then the two falling strokes (a dot for the right one when narrow).
void tree(Box b, Rng& r, Out& o) {
    const double v = r.range(0.25, 0.35), u = 0.5;
    o.push_back(hStroke(b.at(0.08, v), b.at(0.92, v)));
    o.push_back(r.chance(0.3) ? turn(Kind::SG, {b.at(u, 0.04), b.at(u, 0.9), b.at(u - 0.12, 0.82)})
                              : sStroke(b.at(u, 0.04), b.at(u, 0.96)));
    o.push_back(pStroke(b.at(u - 0.03, v + 0.04), b.at(0.06, 0.78)));
    if (fitOf(b) == kNarrow) { r.label += "n"; o.push_back(dStroke(b.at(u + 0.08, v + 0.12), 0.12 * b.h)); }
    else o.push_back(nStroke(b.at(u + 0.03, v + 0.04), b.at(0.95, 0.8)));
}

// 人 大 夫 — the falling pair, perhaps under horizontals.
void person(Box b, Rng& r, Out& o) {
    const int hs = r.pick(3);
    r.label += std::to_string(hs);
    const double top = hs ? r.range(0.04, 0.12) : 0.06;
    for (int i = 0; i < hs; ++i) {
        const double v = r.range(0.25, 0.35) + 0.16 * i;
        o.push_back(hStroke(b.at(0.1 + 0.08 * (hs - 1 - i), v), b.at(0.9 - 0.08 * (hs - 1 - i), v)));
    }
    const double join = hs ? r.range(0.45, 0.55) : r.range(0.3, 0.4);
    o.push_back(pStroke(b.at(0.52, top), b.at(0.06, 0.94)));
    o.push_back(nStroke(b.at(0.5, join), b.at(0.95, 0.94)));
}

// 井 非-like — two horizontals and two verticals, the left one falling.
void frame(Box b, Rng& r, Out& o) {
    const double v0 = r.range(0.25, 0.35), v1 = r.range(0.6, 0.7);
    o.push_back(hStroke(b.at(0.08, v0), b.at(0.92, v0)));
    o.push_back(hStroke(b.at(0.04, v1), b.at(0.96, v1)));
    o.push_back(pStroke(b.at(0.36, 0.05), b.at(0.2, 0.95)));
    o.push_back(sStroke(b.at(0.66, 0.05), b.at(0.66, 0.95), r.chance(0.5)));
}

// 山 凵-like — a middle vertical, the left turn, the right vertical.
void mountain(Box b, Rng& r, Out& o) {
    const double base = r.range(0.82, 0.92);
    o.push_back(sStroke(b.at(0.5, 0.06), b.at(0.5, base)));
    o.push_back(turn(Kind::SZ, {b.at(0.12, r.range(0.3, 0.45)), b.at(0.12, base), b.at(0.88, base - 0.02)}));
    o.push_back(sStroke(b.at(0.88, r.range(0.3, 0.45)), b.at(0.88, base + 0.02)));
}

// 力 刀-like — a turn with a hook, then the falling stroke through it.
void force(Box b, Rng& r, Out& o) {
    const double v = r.range(0.25, 0.35);
    o.push_back(turn(Kind::HZG, {b.at(0.1, v), b.at(0.85, v - 0.03), b.at(0.78, 0.92), b.at(0.62, 0.84)}));
    o.push_back(pStroke(b.at(0.48, 0.04), b.at(0.08, 0.95)));
}

// 亻 — the left radical: a short falling stroke, then a vertical.
void renRadical(Box b, Rng&, Out& o) {
    o.push_back(pStroke(b.at(0.75, 0.04), b.at(0.08, 0.42)));
    o.push_back(sStroke(b.at(0.45, 0.28), b.at(0.45, 0.96)));
}

// 氵 — two dots and a rising stroke.
void waterRadical(Box b, Rng&, Out& o) {
    o.push_back(dStroke(b.at(0.25, 0.08), 0.12 * b.h));
    o.push_back(dStroke(b.at(0.15, 0.36), 0.12 * b.h));
    o.push_back(tStroke(b.at(0.12, 0.9), b.at(0.85, 0.58)));
}

// 艹 — a horizontal crossed by two short verticals.
void grassRadical(Box b, Rng& r, Out& o) {
    const double v = r.range(0.4, 0.55);
    o.push_back(hStroke(b.at(0.04, v), b.at(0.96, v)));
    o.push_back(sStroke(b.at(0.32, 0.06), b.at(0.34, 0.94)));
    o.push_back(sStroke(b.at(0.68, 0.06), b.at(0.66, 0.94), true));
}

// 宀 冖 — the roof: a dot (or not), a short left vertical, the hooked horizontal.
void roofRadical(Box b, Rng& r, Out& o) {
    if (r.chance(0.7)) { r.label += "d"; o.push_back(dStroke(b.at(0.48, 0.02), 0.3 * b.h)); }
    o.push_back(sStroke(b.at(0.08, 0.42), b.at(0.1, 0.96)));
    o.push_back(turn(Kind::HG, {b.at(0.08, 0.42), b.at(0.92, 0.4), b.at(0.84, 0.96)}));
}

// 灬 — four dots across.
void dotsRadical(Box b, Rng&, Out& o) {
    o.push_back(dStroke(b.at(0.12, 0.3), 0.4 * b.h, true));
    o.push_back(dStroke(b.at(0.36, 0.28), 0.4 * b.h));
    o.push_back(dStroke(b.at(0.6, 0.28), 0.4 * b.h));
    o.push_back(dStroke(b.at(0.82, 0.26), 0.42 * b.h));
}

// An INVENTED component (SP-250 Q2: resembling, never copying): three to five strokes on a 3 × 3 lattice, ordered by the
// stroke-order rules — top before bottom, left before right, a horizontal before a vertical that starts on its row.
void lattice(Box b, Rng& r, Out& o) {
    struct Placed { double top, left; int rank; Stroke s; };
    std::vector<Placed> ps;
    const auto at = [&](int c, int row) { return b.at(0.1 + 0.4 * c, 0.1 + 0.4 * row); };
    const int n = 3 + r.pick(3);
    bool rowUsed[3] = {}, colUsed[3] = {}, cellUsed[3][3] = {};   // never two strokes on one line, nor a dot on a stroke
    for (int i = 0, tries = 0; i < n && tries < 40; ++tries) {
        const int row = r.pick(3), c = r.pick(3), kind = r.pick(6);
        const bool h = kind < 2, v = kind == 2 || kind == 3;
        if ((h && rowUsed[row]) || (v && colUsed[c]) || (!h && !v && cellUsed[row][c])) continue;
        if (h) rowUsed[row] = true;
        if (v) colUsed[c] = true;
        cellUsed[row][c] = true;
        ++i;
        switch (kind) {
            case 0: case 1: {   // a horizontal across one or two cells
                const int c1 = std::min(2, c + 1 + r.pick(2));
                const int c0 = c1 == c ? std::max(0, c - 1) : c;
                ps.push_back({at(c0, row).y, at(c0, row).x, 0, hStroke({at(c0, row).x - 0.05 * b.w, at(c0, row).y},
                                                                      {at(c1, row).x + 0.05 * b.w, at(c1, row).y})});
                break;
            }
            case 2: case 3: {   // a vertical down one or two cells
                const int r1 = std::min(2, row + 1 + r.pick(2));
                const int r0 = r1 == row ? std::max(0, row - 1) : row;
                ps.push_back({at(c, r0).y, at(c, r0).x, 1, sStroke({at(c, r0).x, at(c, r0).y - 0.04 * b.h},
                                                                   {at(c, r1).x, at(c, r1).y + 0.04 * b.h}, r.chance(0.3))});
                break;
            }
            case 4: {           // a falling stroke from this cell down to the left
                const Pt a = at(c, row);
                ps.push_back({a.y, a.x, 2, pStroke(a, {std::max(b.x, a.x - 0.35 * b.w), std::min(b.y + b.h, a.y + 0.4 * b.h)})});
                break;
            }
            default: {          // a dot
                const Pt a = at(c, row);
                ps.push_back({a.y, a.x, 3, dStroke({a.x - 0.04 * b.w, a.y - 0.06 * b.h}, 0.14 * std::min(b.w, b.h) / 0.8)});
                break;
            }
        }
    }
    std::stable_sort(ps.begin(), ps.end(), [](const Placed& a, const Placed& c) {
        if (std::fabs(a.top - c.top) > 1e-6) return a.top < c.top;
        if (a.rank != c.rank) return a.rank < c.rank;
        return a.left < c.left;
    });
    for (auto& p : ps) o.push_back(std::move(p.s));
}

// 扌 — a short horizontal, the hooked vertical, the rising stroke.
void handRadical(Box b, Rng&, Out& o) {
    o.push_back(hStroke(b.at(0.06, 0.3), b.at(0.9, 0.28)));
    o.push_back(turn(Kind::SG, {b.at(0.52, 0.04), b.at(0.52, 0.9), b.at(0.32, 0.82)}));
    o.push_back(tStroke(b.at(0.08, 0.72), b.at(0.92, 0.5)));
}

// 言 — a dot, three horizontals, a small box below.
void speechRadical(Box b, Rng& r, Out& o) {
    o.push_back(dStroke(b.at(0.42, 0.0), 0.1 * b.h));
    o.push_back(hStroke(b.at(0.06, 0.2), b.at(0.94, 0.19)));
    const int lines = 1 + r.pick(2);
    for (int i = 0; i < lines; ++i) {
        const double v = 0.33 + 0.12 * i;
        o.push_back(hStroke(b.at(0.2, v), b.at(0.8, v)));
    }
    kou(b.sub(0.12, 0.6, 0.88, 1), r, o);
    r.label = "speech";
}

// 月 — the left stroke falling at its foot, the hooked turn, two inner horizontals.
void moonRadical(Box b, Rng& r, Out& o) {
    o.push_back(curved(Kind::P, b.at(0.18, 0.04), b.at(0.2, 0.7), b.at(0.04, 0.96)));
    o.push_back(turn(Kind::HZG, {b.at(0.18, 0.04), b.at(0.86, 0.04), b.at(0.86, 0.9), b.at(0.72, 0.84)}));
    const int lines = 1 + r.pick(2);
    r.label += std::to_string(lines);
    for (int i = 0; i < lines; ++i) {
        const double v = 0.34 + 0.24 * i;
        o.push_back(hStroke(b.at(0.22, v), b.at(0.82, v)));
    }
}

// 心 — a dot, the reclining hook, two dots.
void heartRadical(Box b, Rng&, Out& o) {
    o.push_back(dStroke(b.at(0.06, 0.4), 0.3 * b.h));
    o.push_back(turn(Kind::SG, {b.at(0.3, 0.12), b.at(0.36, 0.86), b.at(0.84, 0.84), b.at(0.84, 0.58)}));
    o.push_back(dStroke(b.at(0.5, 0.18), 0.28 * b.h));
    o.push_back(dStroke(b.at(0.8, 0.26), 0.3 * b.h));
}

// 火 — two dots, the falling pair.
void fireRadical(Box b, Rng&, Out& o) {
    o.push_back(dStroke(b.at(0.18, 0.32), 0.14 * b.h, true));
    o.push_back(dStroke(b.at(0.74, 0.26), 0.14 * b.h));
    o.push_back(curved(Kind::P, b.at(0.5, 0.04), b.at(0.5, 0.6), b.at(0.06, 0.96)));
    o.push_back(nStroke(b.at(0.5, 0.52), b.at(0.96, 0.96)));
}

// 刂 — a short vertical, then the long hooked one.
void knifeRadical(Box b, Rng&, Out& o) {
    o.push_back(sStroke(b.at(0.25, 0.14), b.at(0.25, 0.66)));
    o.push_back(turn(Kind::SG, {b.at(0.75, 0.04), b.at(0.75, 0.92), b.at(0.52, 0.84)}));
}

struct Component {
    const char* name;
    void (*make)(Box, Rng&, Out&);
    unsigned fits;
    int weight;        // the first study's mix
    int kanjiWeight;   // kanji: the radicals carry it; the invented lattice is rare
};

const std::array<Component, 19> kComponents{{
    {"lat", lattice, kAny, 9, 1},
    {"kou", kou, kAny, 5, 4},                {"cross", cross, kAny, 4, 3},          {"tree", tree, kNarrow | kSquare, 3, 3},
    {"person", person, kSquare | kFlat, 2, 2}, {"frame", frame, kSquare, 2, 1},    {"shan", mountain, kSquare | kFlat, 2, 2},
    {"li", force, kNarrow | kSquare, 2, 2},  {"ren", renRadical, kNarrow, 2, 3},   {"water", waterRadical, kNarrow, 2, 3},
    {"grass", grassRadical, kFlat, 3, 3},    {"roof", roofRadical, kFlat, 3, 3},   {"huo", dotsRadical, kFlat, 1, 2},
    {"hand", handRadical, kNarrow, 0, 3},    {"speech", speechRadical, kNarrow | kSquare, 0, 3},
    {"moon", moonRadical, kNarrow | kSquare, 0, 3}, {"xin", heartRadical, kFlat | kSquare, 0, 2},
    {"fire", fireRadical, kNarrow | kSquare, 0, 2}, {"dao", knifeRadical, kNarrow, 0, 2},
}};

bool isFlat(const Component& c) { return c.make == grassRadical || c.make == roofRadical || c.make == dotsRadical || c.make == heartRadical; }

int weightOf(const Component& c, const Rng& r) {
    if (r.kanji && isFlat(c) && r.flats > 0) return 0;   // kanji: one flat radical, or they stack like shelves
    return r.kanji ? c.kanjiWeight : c.weight;
}

// A component for `b`, never the one just placed beside it (林 is a real character, not an invention). Returns its index.
int component(Box b, Rng& r, Out& o, int exclude) {
    const unsigned fit = fitOf(b);
    int total = 0;
    for (int i = 0; i < static_cast<int>(kComponents.size()); ++i)
        if ((kComponents[i].fits & fit) && i != exclude) total += weightOf(kComponents[i], r);
    int k = r.pick(total);
    for (int i = 0; i < static_cast<int>(kComponents.size()); ++i) {
        const auto& c = kComponents[i];
        if (!(c.fits & fit) || i == exclude || weightOf(c, r) == 0) continue;
        if ((k -= weightOf(c, r)) < 0) {
            const Box in = b.inset(0.06);
            r.label = c.name;
            if (isFlat(c)) ++r.flats;
            c.make(in, r, o);
            if (c.make != lattice && r.chance(0.2)) {
                r.label += "+d";   // a variation: an added dot, as 犬 is 大 with one — the mix, not the radical, makes it new
                const bool right = r.chance(0.6);
                o.push_back(dStroke(in.at(right ? 0.78 : 0.12, 0.02), 0.16 * std::min(in.w, in.h), !right));
            }
            return i;
        }
    }
    return -1;
}

// --- layouts (CJK's own; parts in reading order, which is stroke order) -------------------------------------------------

// Returns the index of the last component placed (so its neighbour differs), or -1.
int part(Box b, Rng& r, Out& o, int depth, std::string& layout, int exclude = -1, bool underTB = false) {
    const int roll = r.pick(100);
    const bool top = depth == 0;
    const Fit fit = fitOf(b);
    // Never one component alone at the top: a lone radical is very often a real character (口, 目, 王).
    if (depth >= 2 || fit == kNarrow || (!top && roll < (r.kanji ? 35 : 55))) {   // kanji: denser, more parts
        const int k = component(b, r, o, exclude);
        layout += r.label;
        return k;
    }
    // A part is split only while its halves stay large enough to hold strokes apart (unit square: the character is 0.8).
    const bool canLR = b.w >= 0.5, canTB = b.h >= 0.5 && !(r.kanji && underTB);   // kanji: never three layers stacked
    if (!canLR && !canTB) {
        const int k = component(b, r, o, exclude);
        layout += r.label;
        return k;
    }
    if (canLR && fit != kFlat && (!canTB || (top ? roll < 50 : roll < 75))) {   // left | right
        const double s = r.chance(0.6) ? r.range(0.32, 0.42) : 0.5;
        layout += "[";
        const int left = part(b.sub(0, 0, s - 0.02, 1), r, o, depth + 1, layout);
        layout += "|";
        const int right = part(b.sub(s + 0.02, 0, 1, 1), r, o, depth + 1, layout, left);
        layout += "]";
        return right;
    }
    if (!canTB) {                                           // left | right was not taken, and stacking is not allowed here
        const int k = component(b, r, o, exclude);
        layout += r.label;
        return k;
    }
    if (!canLR || !top || roll < 78) {                      // top / bottom
        const double s = r.chance(0.6) ? r.range(0.3, 0.42) : 0.5;
        layout += "(";
        const int upper = part(b.sub(0, 0, 1, s - 0.02), r, o, depth + 1, layout, -1, true);
        layout += "/";
        const int lower = part(b.sub(0, s + 0.02, 1, 1), r, o, depth + 1, layout, upper, true);
        layout += ")";
        return lower;
    } else if (roll < 86) {                                 // 囗: left, top-and-right, the inside, then the closing bottom
        layout += "{o";
        const double v0 = 0.04, v1 = 0.96;
        o.push_back(sStroke(b.at(0.06, v0), b.at(0.08, v1)));
        o.push_back(turn(Kind::HZ, {b.at(0.06, v0), b.at(0.94, v0 - 0.02), b.at(0.92, v1)}));
        part(b.sub(0.2, 0.18, 0.8, 0.82), r, o, depth + 2, layout);
        o.push_back(hStroke(b.at(0.08, v1), b.at(0.92, v1)));
        layout += "}";
        return -1;
    }
    if (roll < 93) {                                 // 厂: the top, the long falling stroke, then the inside
        layout += "{f";
        o.push_back(hStroke(b.at(0.12, 0.08), b.at(0.96, 0.06)));
        o.push_back(pStroke(b.at(0.16, 0.08), b.at(0.02, 0.96)));
        part(b.sub(0.3, 0.26, 1, 1), r, o, depth + 2, layout);
        layout += "}";
        return -1;
    }
    {                                                // 冂: left, the hooked turn, then the inside
        layout += "{n";
        o.push_back(sStroke(b.at(0.06, 0.06), b.at(0.06, 0.96)));
        o.push_back(turn(Kind::HZG, {b.at(0.06, 0.06), b.at(0.94, 0.04), b.at(0.92, 0.94), b.at(0.82, 0.88)}));
        part(b.sub(0.2, 0.22, 0.8, 0.9), r, o, depth + 2, layout);
        layout += "}";
        return -1;
    }
}

// --- the brush ------------------------------------------------------------------------------------------------------------

double bump(double t, double at, double width) { const double d = (t - at) / width; return std::exp(-d * d); }

// The brush's width at `t` (0 … 1 along the stroke), relative to the character's stroke weight.
double profile(const Stroke& s, double t, const std::vector<double>& corners) {
    double w = 0.9 + 0.14 * bump(t, 0.02, 0.05);             // the entry
    for (double c : corners) w += 0.18 * bump(t, c, 0.04);    // the pressed turn
    switch (s.kind) {
        case Kind::H: return 0.82 + 0.1 * (1 - t) + 0.3 * bump(t, 0.95, 0.06);   // thinning along, pressed at the stop
        case Kind::S: return s.needle ? w * (1 - 0.85 * std::clamp((t - 0.7) / 0.3, 0.0, 1.0)) : w + 0.1 * bump(t, 0.97, 0.05);
        case Kind::P: return (1.2 - 1.02 * std::pow(t, 1.1)) + 0.25 * bump(t, 0.02, 0.05);
        case Kind::N: return t < 0.82 ? 0.5 + 0.85 * (t / 0.82) : 1.35 - 1.1 * ((t - 0.82) / 0.18);
        case Kind::D: return 0.3 + 0.95 * std::min(1.0, t / 0.7);   // a teardrop: fine entry, round full end
        case Kind::T: return 1.3 - 1.12 * t;
        case Kind::HG: case Kind::SG: case Kind::HZG: {       // the hook tapers to a point
            const double hook = corners.empty() ? 0.85 : corners.back();
            return t <= hook ? w : w * (1 - 0.85 * (t - hook) / (1 - hook));
        }
        case Kind::HZ: case Kind::SZ: return w + 0.15 * bump(t, 0.98, 0.04);
        case Kind::R: return 1.0 - 0.18 * bump(t, 0.0, 0.08) - 0.18 * bump(t, 1.0, 0.08);   // cut: even, eased at the ends
    }
    return w;
}

// The stroke's centre line, sampled, with each corner's position along it (0 … 1).
std::vector<Pt> centreLine(const Stroke& s, std::vector<double>& corners) {
    std::vector<Pt> pts;
    if (s.curve) {
        constexpr int n = 18;
        for (int i = 0; i <= n; ++i) {
            const double t = static_cast<double>(i) / n, u = 1 - t;
            pts.push_back({u * u * s.key[0].x + 2 * u * t * s.bend.x + t * t * s.key[1].x,
                           u * u * s.key[0].y + 2 * u * t * s.bend.y + t * t * s.key[1].y});
        }
        return pts;
    }
    std::vector<double> segLen;
    double total = 0;
    for (std::size_t i = 1; i < s.key.size(); ++i) {
        segLen.push_back(std::hypot(s.key[i].x - s.key[i - 1].x, s.key[i].y - s.key[i - 1].y));
        total += segLen.back();
    }
    double run = 0;
    for (std::size_t i = 1; i < s.key.size(); ++i) {
        const int n = std::max(2, static_cast<int>(std::ceil(segLen[i - 1] / 0.02)));
        const double clear = 0.05 / std::max(segLen[i - 1], 1e-9);   // keep inner samples clear of a turn
        for (int j = (i == 1 ? 0 : 1); j <= n; ++j) {
            const double t = static_cast<double>(j) / n;
            const bool nearTurn = (i > 1 && t < clear) || (i + 1 < s.key.size() && t > 1 - clear);
            if (nearTurn && j != n) continue;
            pts.push_back({s.key[i - 1].x + t * (s.key[i].x - s.key[i - 1].x), s.key[i - 1].y + t * (s.key[i].y - s.key[i - 1].y)});
        }
        run += segLen[i - 1];
        if (i + 1 < s.key.size() && total > 0) corners.push_back(run / total);
    }
    return pts;
}

void emit(const Stroke& s, double weight, util::JsonDoc& out) {
    std::vector<double> corners;
    const auto pts = centreLine(s, corners);
    const std::size_t n = pts.size();
    std::vector<double> along(n, 0.0);
    for (std::size_t i = 1; i < n; ++i) along[i] = along[i - 1] + std::hypot(pts[i].x - pts[i - 1].x, pts[i].y - pts[i - 1].y);
    const double len = std::max(along.back(), 1e-9);

    std::vector<double> path, left, right;
    std::vector<double> width(n);
    for (std::size_t i = 0; i < n; ++i) {
        width[i] = weight * std::max(0.08, profile(s, along[i] / len, corners));
        path.insert(path.end(), {r4(pts[i].x), r4(pts[i].y), r4(width[i])});
    }
    const auto dir = [&](std::size_t a, std::size_t b) {
        const double dx = pts[b].x - pts[a].x, dy = pts[b].y - pts[a].y, l = std::max(std::hypot(dx, dy), 1e-12);
        return Pt{dx / l, dy / l};
    };
    for (std::size_t i = 0; i < n; ++i) {
        const Pt d0 = dir(i == 0 ? 0 : i - 1, i == 0 ? 1 : i), d1 = dir(i + 1 < n ? i : n - 2, i + 1 < n ? i + 1 : n - 1);
        Pt m{d0.x + d1.x, d0.y + d1.y};
        const double ml = std::hypot(m.x, m.y);
        m = ml < 1e-9 ? d1 : Pt{m.x / ml, m.y / ml};
        const Pt nrm{-m.y, m.x};
        const double miter = 1.0 / std::max(0.7, nrm.x * -d1.y + nrm.y * d1.x);   // keep the width through a turn
        const double h = width[i] / 2 * miter;
        left.insert(left.end(), {pts[i].x + nrm.x * h, pts[i].y + nrm.y * h});
        right.insert(right.end(), {pts[i].x - nrm.x * h, pts[i].y - nrm.y * h});
    }
    // The outline: down one side, round the end, back up the other, round the start.
    std::vector<double> outline;
    const auto cap = [&](std::size_t i, Pt d) {   // a round end: a half circle from one side to the other
        const double h = width[i] / 2;
        const Pt nrm{d.y, -d.x};   // from the left side towards the right, through the tip
        for (int k = 1; k < 6; ++k) {
            const double a = kPi * k / 6, c = std::cos(a), sn = std::sin(a);
            outline.insert(outline.end(), {r4(pts[i].x + h * (-nrm.x * c + d.x * sn)), r4(pts[i].y + h * (-nrm.y * c + d.y * sn))});
        }
    };
    for (std::size_t i = 0; i < n; ++i) outline.insert(outline.end(), {r4(left[2 * i]), r4(left[2 * i + 1])});
    cap(n - 1, dir(n - 2, n - 1));
    for (std::size_t i = n; i-- > 0;) outline.insert(outline.end(), {r4(right[2 * i]), r4(right[2 * i + 1])});
    const Pt d0 = dir(0, 1);
    cap(0, {-d0.x, -d0.y});

    util::JsonDoc j;
    j.setString("kind", kindName(s.kind));
    if (s.accent) j.setString("tone", "accent");
    j.setDoubleArray("path", path);
    j.setDoubleArray("outline", outline);
    out.appendToArray("strokes", std::move(j));
}

// --- colour (OKLab / OKLCH) ---------------------------------------------------------------------------------------------

struct Lab { double L, a, b; };
struct Rgb { double r, g, b; };   // linear

double toLinear(double c) { return c <= 0.04045 ? c / 12.92 : std::pow((c + 0.055) / 1.055, 2.4); }
double toGamma(double c) { return c <= 0.0031308 ? 12.92 * c : 1.055 * std::pow(c, 1 / 2.4) - 0.055; }

Rgb labToRgb(Lab c) {
    const double l = std::pow(c.L + 0.3963377774 * c.a + 0.2158037573 * c.b, 3);
    const double m = std::pow(c.L - 0.1055613458 * c.a - 0.0638541728 * c.b, 3);
    const double s = std::pow(c.L - 0.0894841775 * c.a - 1.2914855480 * c.b, 3);
    return {4.0767416621 * l - 3.3077115913 * m + 0.2309699292 * s, -1.2684380046 * l + 2.6097574011 * m - 0.3413193965 * s,
            -0.0041960863 * l - 0.7034186147 * m + 1.7076147010 * s};
}

Lab rgbToLab(Rgb c) {
    const double l = std::cbrt(0.4122214708 * c.r + 0.5363325363 * c.g + 0.0514459929 * c.b);
    const double m = std::cbrt(0.2119034982 * c.r + 0.6806995451 * c.g + 0.1073969566 * c.b);
    const double s = std::cbrt(0.0883024619 * c.r + 0.2817188376 * c.g + 0.6299787005 * c.b);
    return {0.2104542553 * l + 0.7936177850 * m - 0.0040720468 * s, 1.9779984951 * l - 2.4285922050 * m + 0.4505937099 * s,
            0.0259040371 * l + 0.7827717662 * m - 0.8086757660 * s};
}

Lab lch(double L, double C, double hDeg) { return {L, C * std::cos(hDeg * kPi / 180), C * std::sin(hDeg * kPi / 180)}; }

bool inGamut(Rgb c) { return c.r >= 0 && c.r <= 1 && c.g >= 0 && c.g <= 1 && c.b >= 0 && c.b <= 1; }

std::string hex(Rgb c) {
    const auto byte = [](double v) { return static_cast<int>(std::lround(std::clamp(toGamma(std::clamp(v, 0.0, 1.0)), 0.0, 1.0) * 255)); };
    char buf[8];
    std::snprintf(buf, sizeof buf, "#%02x%02x%02x", byte(c.r), byte(c.g), byte(c.b));
    return buf;
}

bool parseHex(const std::string& s, Lab& out) {
    if (s.size() != 7 || s[0] != '#') return false;
    char* end = nullptr;
    const long v = std::strtol(s.c_str() + 1, &end, 16);
    if (end != s.c_str() + 7) return false;
    out = rgbToLab({toLinear(((v >> 16) & 255) / 255.0), toLinear(((v >> 8) & 255) / 255.0), toLinear((v & 255) / 255.0)});
    return true;
}

util::JsonDoc colour(const std::string& seed, const std::vector<std::string>& avoid) {
    std::vector<Lab> taken;
    for (const auto& h : avoid) { Lab l{}; if (parseHex(h, l)) taken.push_back(l); }
    Rng r{SplitMix64{seedFor("artwork.colour", seed)}};
    double bestScore = -1, L = 0.6, C = 0.12, H = 0;
    for (int i = 0; i < 96; ++i) {   // the in-gamut candidate farthest from every colour taken (R2-Q3)
        const double l = r.range(0.48, 0.66), c = r.range(0.05, 0.11), h = r.range(0, 360);   // quiet: a binding, not an icon
        if (!inGamut(labToRgb(lch(l, c, h)))) continue;
        const Lab p = lch(l, c, h);
        double nearest = 1e9;
        for (const auto& t : taken) nearest = std::min(nearest, std::hypot(p.L - t.L, p.a - t.a, p.b - t.b));
        if (nearest > bestScore) { bestScore = nearest; L = l; C = c; H = h; }
        if (taken.empty()) break;
    }
    // The ink: the field's own hue, deep on a light field, pale on a darker one.
    const Lab ink = L >= 0.6 ? lch(0.26, std::min(C, 0.07), H) : lch(0.96, 0.02, H);
    util::JsonDoc d;
    d.setString("field", hex(labToRgb(lch(L, C, H))));
    d.setString("ink", hex(labToRgb(ink)));
    // A Generated Design's border (SP-251 D1): the hue turned away, lighter or deeper than the field — quiet, never loud.
    d.setString("accent", hex(labToRgb(lch(L >= 0.6 ? L - 0.2 : L + 0.18, std::min(C, 0.07), std::fmod(H + 40, 360)))));
    d.setDouble("l", r4(L));
    d.setDouble("c", r4(C));
    d.setDouble("h", r4(H));
    return d;
}

// --- runes (SP-250 study 2: resembling, never copying, the runic letters) -------------------------------------------------
//
// Staves and twigs, all straight: one stave (or two, joined by crossing branches), with twigs off it — up or down, left or
// right — and pockets (a twig that turns back to the stave, as ᚦ ᚱ ᛒ do). Order: the staves, then their branches top down.
void rune(Rng& r, Out& o, std::string& layout) {
    const Box b{0.24, 0.08, 0.52, 0.84};   // a rune is tall
    const auto line = [](std::vector<Pt> pts) { return Stroke{Kind::R, std::move(pts)}; };
    struct Branch { double y; Stroke s; };
    std::vector<Branch> branches;
    if (r.chance(0.3)) {   // two staves
        layout = "rr";
        o.push_back(line({b.at(0.1, 0), b.at(0.1, 1)}));
        o.push_back(line({b.at(0.9, 0), b.at(0.9, 1)}));
        // (A V from the tops is not offered: with the two staves it is an M — study 3's #2, #22.)
        if (r.chance(0.5)) {   // crossing, as in a bound pair
            const double y = r.range(0.15, 0.35);
            branches.push_back({y, line({b.at(0.1, y), b.at(0.9, y + 0.45)})});
            branches.push_back({y + 0.01, line({b.at(0.9, y), b.at(0.1, y + 0.45)})});
        } else {               // one bar, slanted
            const double y = r.range(0.3, 0.6);
            branches.push_back({y, line({b.at(0.1, y - 0.1), b.at(0.9, y + 0.1)})});
        }
        for (int t = 0, twigs = 1 + r.pick(2); t < twigs; ++t) {   // twigs outward
            const bool left = r.chance(0.5);
            const double y = r.range(0.05, 0.5), x = left ? 0.1 : 0.9, dx = left ? -0.35 : 0.35;
            branches.push_back({y, line({b.at(x, y), b.at(x + dx, y + (y < 0.3 || r.chance(0.5) ? 0.25 : -0.25))})});   // rising only from below the top
        }
    } else {
        layout = "r";
        // A bind-rune's density: three to five branches, on both sides — a single letter has one to three on one side.
        const double x = 0.5;
        o.push_back(line({b.at(x, 0), b.at(x, 1)}));
        const int twigs = 3 + r.pick(3);
        // Each side of the stave has six marks (0, 0.2 … 1); a branch spans two neighbouring marks on its side and never
        // shares one with another branch there — so no two branches cross or touch (study 3's #8, #17).
        bool used[2][6] = {};
        for (int i = 0, tries = 0; i < twigs && tries < 60; ++tries) {
            const int side = (i % 2 == 0) == r.chance(0.8) ? 1 : 0;   // mostly alternating sides
            const int from = r.pick(5), to = from + 1;               // the branch runs from mark `from` to mark `to`
            if (used[side][from] || used[side][to]) continue;
            used[side][from] = used[side][to] = true;
            ++i;
            const double y0 = 0.2 * from, y1 = 0.2 * to, reach = r.range(0.4, 0.62) * (side ? 1 : -1);
            switch (r.pick(3)) {
                case 0:  branches.push_back({y0, line({b.at(x, y0), b.at(x + reach, y1)})}); break;               // falling
                case 1:  branches.push_back({y0, line({b.at(x, y1), b.at(x + reach, y0)})}); break;               // rising
                default: branches.push_back({y0, line({b.at(x, y0), b.at(x + reach, (y0 + y1) / 2), b.at(x, y1)})});   // a pocket
            }
        }
    }
    std::stable_sort(branches.begin(), branches.end(), [](const Branch& a, const Branch& c) { return a.y < c.y; });
    for (auto& br : branches) o.push_back(std::move(br.s));
}

// --- a Generated Design (SP-251, T-0731 — D1): a Manuscript Identity --------------------------------------------------------
//
// A border in the accent colour (a ruled frame, a double frame, corner flourishes or a ring of dots), then a sigil in ink, mirror-
// symmetric about the vertical: a stave, paired branches, and perhaps a ring, a lozenge or a crossing bar. Straight, even cuts —
// geometric, never figurative (VIS-02). Order: the border, then the sigil, so the drawn-in appearance frames first.
void design(Rng& r, Out& o, std::string& layout) {
    const auto line = [](std::vector<Pt> pts, bool accent = false) {
        Stroke s{Kind::R, std::move(pts)};
        s.accent = accent;
        return s;
    };
    const auto frame = [&](double m) {
        return line({{m, m}, {1 - m, m}, {1 - m, 1 - m}, {m, 1 - m}, {m, m}}, true);
    };
    switch (r.pick(4)) {
        case 0: layout = "frame"; o.push_back(frame(0.07)); break;
        case 1: layout = "double"; o.push_back(frame(0.05)); o.push_back(frame(0.1)); break;
        case 2: {
            layout = "corners";
            const double m = 0.07, l = r.range(0.14, 0.22);
            for (const auto& [x, y, dx, dy] : std::array<std::array<double, 4>, 4>{{{m, m, 1, 1}, {1 - m, m, -1, 1},
                                                                                    {1 - m, 1 - m, -1, -1}, {m, 1 - m, 1, -1}}}) {
                o.push_back(line({{x + dx * l, y}, {x, y}, {x, y + dy * l}}, true));
                o.push_back(line({{x + dx * 0.05, y + dy * 0.05}, {x + dx * 0.1, y + dy * 0.1}}, true));
            }
            break;
        }
        default: {
            layout = "dots";
            const int n = 12 + 4 * r.pick(3);
            for (int i = 0; i < n; ++i) {
                const double a = 2 * kPi * i / n;
                Stroke d = dStroke({0.5 + 0.42 * std::cos(a) - 0.01, 0.5 + 0.42 * std::sin(a) - 0.015}, 0.022);
                d.accent = true;
                o.push_back(d);
            }
        }
    }
    // The sigil. (No ring: a ring round a stave with falling branches is ☮ — and no ankh either.)
    const double top = r.range(0.22, 0.28), bottom = 1 - r.range(0.22, 0.28);
    o.push_back(line({{0.5, top}, {0.5, bottom}}));
    const int extra = r.pick(3);   // 0 a lozenge, 1 a base bar, 2 nothing
    // A lozenge holds the middle, so the branches go only to the ends of the stave (they would cross it otherwise).
    const int pairs = extra == 0 ? 1 + r.pick(2) : 1 + r.pick(3);
    bool used[4] = {};
    const double fall = r.chance(0.5) ? 0.08 : -0.08;   // one direction for every pair, or neighbours cross
    for (int i = 0, tries = 0; i < pairs && tries < 20; ++tries) {
        const int slot = r.pick(4);
        if (used[slot] || (extra == 0 && slot != 0 && slot != 3)) continue;
        used[slot] = true;
        ++i;
        const double y = top + (bottom - top) * (0.15 + 0.22 * slot), reach = r.range(0.12, 0.2);
        o.push_back(line({{0.5, y}, {0.5 - reach, y + fall}}));
        o.push_back(line({{0.5, y}, {0.5 + reach, y + fall}}));
    }
    if (extra == 0) {
        layout += "+lozenge";
        const double h = r.range(0.1, 0.13), w = r.range(0.1, 0.14);
        o.push_back(line({{0.5, 0.5 - h}, {0.5 + w, 0.5}, {0.5, 0.5 + h}, {0.5 - w, 0.5}, {0.5, 0.5 - h}}));
    } else if (extra == 1) {   // a base: the stave stands on it, clear of every branch
        layout += "+base";
        o.push_back(line({{0.5 - r.range(0.1, 0.16), bottom}, {0.5 + r.range(0.1, 0.16), bottom}}));
    }
}

// Real characters the components can assemble, by layout signature (a component's label: kou0 口, kou1 日, kou2 目, kout 田,
// cross1 十, cross2 干, cross2c 土 工 士, cross3c 王, moon2 月, person0 人, person1 大, roofd 宀, …). A character matching
// one is drawn again (SP-250: resembling, never copying). Hand-listed from the commonest; not every real character —
// shortcut: no IDS data set (licensing unruled); add one if real characters still show in use.
constexpr std::string_view kRealSignatures[] = {
    // left | right
    "[ren|tree]", "[ren|cross1]", "[ren|cross2c]", "[ren|cross3c]", "[ren|speech]", "[ren|person0]", "[ren|shan]",
    "[water|tree]", "[water|cross1]", "[water|cross2]", "[water|cross2c]", "[water|cross3c]", "[water|kou1]",
    "[water|kou2]", "[water|shan]", "[tree|kou2]", "[tree|cross2]", "[tree|cross2c]", "[tree|cross3c]", "[tree|li]",
    "[tree|shan]",
    "[kou1|moon2]", "[kou1|moon1]", "[moon2|cross2c]", "[moon2|moon2]", "[moon2|dao]", "[kou0|li]", "[kou0|cross1]",
    "[kou0|cross2]", "[kou0|cross2c]", "[kou0|kou0]", "[kou1|kou1]", "[hand|cross2]", "[hand|cross2c]", "[hand|kou0]",
    "[speech|cross1]", "[speech|cross2]", "[speech|cross2c]", "[speech|shan]", "[li|kou0]",
    "[ren|(kou0/tree)]", "[ren|(cross1/kou0)]", "[tree|(cross1/kou0)]",
    "[water|(cross1/kou0)]", "[kou0|(cross1/kou0)]", "[speech|(cross2c/kou0)]", "[(cross1/kou0)|moon2]",
    // top / bottom
    "(roofd/tree)", "(roofd/cross2)", "(kou1/tree)", "(tree/kou1)", "(kou0/tree)", "(tree/kou0)",
    "(cross2c/kou0)", "(cross1/kou0)", "(kou1/cross1)", "(kou1/kou1)", "(kou0/kou0)", "(kout/xin)", "(shan/shan)",
    "(cross2c/cross2c)", "(grass/cross2c)", "(grass/(cross1/kou0))", "(kou0/[kou0|kou0])", "(kou1/cross2c)",
    "(cross1/kou1)", "(person1/kou0)",
    // enclosures
    "{okou0}", "{otree}", "{operson1}", "{operson0}", "{ocross3c}", "{nkou0}", "{fcross2c}", "{okou1}",
    "{ocross2c}",
};

bool isReal(std::string layout) {
    // An added dot or the narrow form of 木 does not make 肛 or 休 any less themselves.
    for (std::size_t at; (at = layout.find("+d")) != std::string::npos;) layout.erase(at, 2);
    for (std::size_t at; (at = layout.find("treen")) != std::string::npos;) layout.erase(at + 4, 1);
    return std::find(std::begin(kRealSignatures), std::end(kRealSignatures), layout) != std::end(kRealSignatures);
}

}  // namespace

util::JsonDoc generateGlyph(const std::string& seed, const std::vector<std::string>& avoidColours, const std::string& requested) {
    // R3: the writer's choice, or one of the three at random (from its own seed domain).
    std::string style = requested;
    if (style != "mixed" && style != "kanji" && style != "rune" && style != "design") {
        static constexpr std::array<const char*, 3> kStyles{"mixed", "kanji", "rune"};
        SplitMix64 pick{seedFor("artwork.style", seed)};
        style = kStyles[pick.below(kStyles.size())];
    }
    Rng r{SplitMix64{seedFor("artwork.glyph", seed)}};
    r.kanji = style == "kanji";
    Out strokes;
    std::string layout;
    if (style == "rune") {
        rune(r, strokes, layout);
    } else if (style == "design") {
        design(r, strokes, layout);
    } else {
        const std::size_t least = r.kanji ? 7 : 4, most = 16;
        for (int attempt = 0; attempt < 48; ++attempt) {   // a character of `least` … `most` strokes that is not a real one
            strokes.clear();
            layout.clear();
            r.flats = 0;
            part({0.1, 0.1, 0.8, 0.8}, r, strokes, 0, layout);
            if (strokes.size() >= least && strokes.size() <= most && !isReal(layout)) break;
        }
    }
    // One weight for the whole character, lighter as it grows busier — as a brush is. A rune is cut evenly.
    const double weight = style == "rune" ? 0.07 : style == "design" ? 0.05 : std::clamp(0.085 - 0.0025 * static_cast<double>(strokes.size()), 0.045, 0.075);

    util::JsonDoc out;
    out.setInt("version", kGlyphGeneratorVersion);
    out.setString("seed", seed);
    out.setString("style", style);
    out.setString("layout", layout);
    for (const auto& s : strokes) emit(s, s.accent ? weight * 0.6 : weight, out);
    out.setSubDoc("colour", colour(seed, avoidColours));
    return out;
}

}  // namespace scrivi::keep

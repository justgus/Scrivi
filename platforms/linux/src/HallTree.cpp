#include "HallTree.hpp"

#include <QImage>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QTransform>

#include <algorithm>
#include <cmath>
#include <functional>
#include <limits>
#include <optional>

// The Mac's TreeRenderer (Inkwyn/Views/HallTree.swift), line for line where it can be: a change there is a change here.

namespace HallTree {
namespace {

constexpr double kInf = std::numeric_limits<double>::infinity();

QList<double> doubles(const QVariant& v)
{
    QList<double> out;
    const QVariantList list = v.toList();
    out.reserve(list.size());
    for (const QVariant& x : list) { out.append(x.toDouble()); }
    return out;
}

// A limb's frame at rest: its base and how far it is turned from straight up.
struct Frame {
    double x = 0, y = 0, turn = 0;
};

double footHalf(const Tree& tree)
{
    for (const Limb& l : tree.limbs) {
        if (l.parent < 0 && !l.root) { return l.width / 2 * 1.7; }
    }
    return 0;
}

// How far from the foot's centre a root begins: most of the trunk's flared half-width.
double rootOffset(const Tree& tree) { return footHalf(tree) * 0.45; }

// Every limb's frame, parents first (HallTree.hpp). `sway` (SP-266 Q2): an extra turn for limb i — the breeze's — carried by
// every child, twig, leaf and blossom.
QList<Frame> frames(const Tree& tree, const std::function<double(int)>& sway = {})
{
    QList<Frame> f;
    f.reserve(tree.limbs.size());
    for (const Limb& l : tree.limbs) {
        if (l.parent < 0 || l.parent >= f.size()) {
            f.append(Frame{l.root ? std::sin(l.angle) * rootOffset(tree) : 0, 0, l.angle});
            continue;
        }
        const Limb& p = tree.limbs[l.parent];
        const Frame pf = f[l.parent];
        const double lx = p.curve * p.length * l.at * l.at, ly = -p.length * l.at;
        const double c = std::cos(pf.turn), s = std::sin(pf.turn);
        const double extra = sway ? sway(int(f.size())) : 0;
        f.append(Frame{pf.x + lx * c - ly * s, pf.y + lx * s + ly * c, pf.turn + std::atan(2 * p.curve * l.at) + l.angle + extra});
    }
    return f;
}

// How the bounds sit in `size`: whole, centred, a margin round it.
QTransform fit(double minX, double minY, double maxX, double maxY, const QSizeF& size, double margin = 0.05)
{
    const double w = maxX - minX, h = maxY - minY;
    if (w <= 0 || h <= 0 || size.width() <= 0 || size.height() <= 0) { return {}; }
    const double k = std::min(size.width() * (1 - 2 * margin) / w, size.height() * (1 - 2 * margin) / h);
    return QTransform(k, 0, 0, k, (size.width() - w * k) / 2 - minX * k, (size.height() - h * k) / 2 - minY * k);
}

// A limb's parent's width where the limb leaves it (infinite for the trunk and the roots).
double cap(const Limb& l, const Tree& tree)
{
    if (l.parent < 0 || l.parent >= tree.limbs.size()) { return kInf; }
    const Limb& p = tree.limbs[l.parent];
    return p.width * (1 - l.at * (1 - p.tip));
}

// Half a limb's width at `u`: the trunk flares into its roots, each root swells where it leaves the trunk, a branch swells into
// a collar — never wider than its parent (`cap`).
double half(const Limb& l, double u, double cap)
{
    const double reach = l.parent < 0 ? (l.root ? 0.25 : 0.22) : 0.14;
    const double near = std::max(0.0, reach - std::max(u, 0.0)) / reach;
    const double swell = l.parent < 0 ? (l.root ? 0.6 : 0.3) : 0.5;
    return std::min(l.width * (1 - std::max(u, 0.0) * (1 - l.tip)) * (1 + near * near * swell), cap) / 2;
}

// A point along a limb, `side` (−1…1) across its width there, in the tree's frame.
QPointF point(const Limb& l, const Frame& f, double u, double side, double cap = kInf)
{
    const double w = half(l, u, cap);
    const double lx = l.curve * l.length * u * u + side * w, ly = -l.length * u;
    const double c = std::cos(f.turn), s = std::sin(f.turn);
    return {f.x + lx * c - ly * s, f.y + lx * s + ly * c};
}

// Continues `p` (at pts[0]) through `pts` as quadratic curves via their midpoints, ending at the last point.
void smooth(const QList<QPointF>& pts, QPainterPath& p)
{
    if (pts.size() <= 2) {
        for (qsizetype i = 1; i < pts.size(); ++i) { p.lineTo(pts[i]); }
        return;
    }
    for (qsizetype i = 1; i < pts.size() - 1; ++i) { p.quadTo(pts[i], (pts[i] + pts[i + 1]) / 2); }
    p.lineTo(pts.last());
}

QPainterPath newPath()
{
    QPainterPath p;
    p.setFillRule(Qt::WindingFill);   // SwiftUI fills non-zero: overlapping petals are not holes
    return p;
}

// How a limb grows out of its parent: a curved, tapering band that starts INSIDE the parent and bends into the limb's base.
struct Strand {
    QPointF s, c1, c2, e;
    double w0 = 0, w1 = 0;   // half-widths at its start and its end
    bool root = false;

    struct At {
        QPointF p;
        QPointF n;
        double w;
    };

    At at(double t) const
    {
        const double u = 1 - t;
        const QPointF p = u * u * u * s + 3 * u * u * t * c1 + 3 * u * t * t * c2 + t * t * t * e;
        const QPointF d = 3 * u * u * (c1 - s) + 6 * u * t * (c2 - c1) + 3 * t * t * (e - c2);
        const double len = std::max(std::hypot(d.x(), d.y()), 1e-9);
        const double q = t * t * (3 - 2 * t);   // eased, so the band swells smoothly into the limb's base
        return {p, QPointF(d.y() / len, -d.x() / len), w0 + (w1 - w0) * q};
    }

    QPainterPath outline(int steps = 12) const
    {
        QList<QPointF> left, right;
        for (int i = 0; i <= steps; ++i) {
            const At a = at(double(i) / steps);
            left.append(a.p - a.n * a.w);
        }
        for (int i = steps; i >= 0; --i) {
            const At a = at(double(i) / steps);
            right.append(a.p + a.n * a.w);
        }
        QPainterPath p = newPath();
        p.moveTo(left[0]);
        smooth(left, p);
        p.lineTo(right[0]);   // across the limb's base: always inside the limb's own rounded base
        smooth(right, p);
        p.quadTo(s, left[0]);   // its start, rounded, inside the parent
        p.closeSubpath();
        return p;
    }

    // A grain line along it, `v` (0–1) across it — the limb's own offsets, so the line runs on into the limb.
    QPainterPath line(double v, int steps = 10) const
    {
        const double from = (root ? 0.45 : 0.72) + (root ? 0.4 : 0.2) * std::fmod(v * 7.31, 1.0);
        QList<QPointF> pts;
        for (int i = 0; i <= steps; ++i) {
            const At a = at(from + (1 - from) * double(i) / steps);
            const double side = (v - 0.5) * 2 * 0.9 * a.w;
            pts.append(a.p + a.n * side);
        }
        QPainterPath p;
        p.moveTo(pts[0]);
        smooth(pts, p);
        return p;
    }
};

std::optional<Strand> strand(int i, const Tree& tree, const QList<Frame>& f, std::optional<int> trunk, double capOf)
{
    const Limb& l = tree.limbs[i];
    int pi = 0;
    double startU = 0, along = 1, side = 1;
    if (l.parent >= 0 && l.parent < tree.limbs.size()) {
        pi = l.parent;
        const Limb& p = tree.limbs[pi];
        startU = std::max(0.0, l.at - std::min(l.at, 3 * half(l, 0, capOf) / std::max(p.length, 1.0)));
        along = 1;
        side = l.angle >= 0 ? 1 : -1;
    } else if (l.root && trunk) {
        pi = *trunk;
        startU = std::min(0.3, 2.2 * footHalf(tree) / std::max(tree.limbs[pi].length, 1.0));
        along = -1;   // down the trunk, into the ground
        side = std::sin(l.angle) >= 0 ? 1 : -1;
    } else {
        return std::nullopt;
    }
    const Limb& p = tree.limbs[pi];
    const Frame pf = f[pi];
    const double ph = half(p, startU, cap(p, tree));
    const QPointF start = point(p, pf, startU, side * (l.root ? 0.3 : 0.15), cap(p, tree));
    const double pturn = pf.turn + std::atan(2 * p.curve * startU);
    const QPointF dirS(std::sin(pturn) * along, -std::cos(pturn) * along);
    const Frame fr = f[i];
    const QPointF end(fr.x, fr.y);
    const QPointF dirE(std::sin(fr.turn), -std::cos(fr.turn));
    const double d = std::hypot(end.x() - start.x(), end.y() - start.y());
    if (d <= 1e-6) { return std::nullopt; }
    const double w1 = half(l, 0, capOf);
    const double lead = l.root ? 0.55 : 0.4;   // a branch turns out sooner, so its band never bulges past its parent's edge
    return Strand{start, start + dirS * d * lead, end - dirE * d * 0.45, end,
                  std::min(w1 * 1.1, ph * (l.root ? 0.6 : 0.5)), w1, l.root};
}

// A limb's outline with no straight line in it: its sides smoothed, its tip rounded, its base rounded back into its parent.
QPainterPath limbOutline(const Limb& l, const Frame& f, int steps, double capOf)
{
    QList<QPointF> left, right;
    for (int i = 0; i <= steps; ++i) { left.append(point(l, f, double(i) / steps, -1, capOf)); }
    for (int i = steps; i >= 0; --i) { right.append(point(l, f, double(i) / steps, 1, capOf)); }
    const double len = std::max(l.length, 1.0);
    const QPointF tip = point(l, f, 1 + half(l, 1, capOf) * 1.6 / len, 0, capOf);
    const QPointF base = point(l, f, -half(l, 0, capOf) * (l.parent < 0 ? 0.6 : 1.2) / len, 0, capOf);
    QPainterPath p = newPath();
    p.moveTo(left[0]);
    smooth(left, p);
    p.quadTo(tip, right[0]);
    smooth(right, p);
    p.quadTo(base, left[0]);
    p.closeSubpath();
    return p;
}

// A grain line along the limb, `v` (0–1) across it, wavering.
QPainterPath barkLine(const Limb& l, const Frame& f, double v, int j, double from, double capOf)
{
    QList<QPointF> pts;
    for (int i = 0; i <= 12; ++i) {
        const double u = from + double(i) / 12 * (0.92 - from);
        pts.append(point(l, f, u, (v - 0.5) * 2 * 0.9 + std::sin(u * 14 + j) * 0.07, capOf));
    }
    QPainterPath p;
    p.moveTo(pts[0]);
    smooth(pts, p);
    return p;
}

// A leaf from its stalk (the origin) outward along −y.
QPainterPath leafPath(double s)
{
    QPainterPath p = newPath();
    p.moveTo(0, 0);
    p.quadTo(QPointF(-s * 0.78, -s * 0.8), QPointF(0, -s * 2));
    p.quadTo(QPointF(s * 0.78, -s * 0.8), QPointF(0, 0));
    return p;
}

QPainterPath midrib(double s)
{
    QPainterPath p;
    p.moveTo(0, 0);
    p.lineTo(0, -s * 1.8);
    p.moveTo(0, -s * 0.6);
    p.lineTo(-s * 0.3, -s);
    p.moveTo(0, -s);
    p.lineTo(s * 0.25, -s * 1.35);
    return p;
}

QPainterPath ellipse(double x, double y, double w, double h)
{
    QPainterPath p = newPath();
    p.addEllipse(QRectF(x, y, w, h));
    return p;
}

// The tree's colours on parchment and on the forest green.
struct Palette {
    struct Rgb {
        double r, g, b;
    };
    bool dark = false;
    QColor bark() const { return dark ? QColor::fromRgbF(0.63, 0.55, 0.42) : QColor::fromRgbF(0.55, 0.44, 0.30); }
    QColor grain() const { return dark ? QColor::fromRgbF(0.34, 0.27, 0.19, 0.85) : QColor::fromRgbF(0.30, 0.22, 0.14, 0.8); }
    QColor leafEdge() const { return QColor::fromRgbF(0.32, 0.39, 0.27, 0.5); }
    QColor vein() const { return QColor::fromRgbF(0.89, 0.86, 0.67, 0.55); }
    QColor bud() const { return QColor::fromRgbF(0.55, 0.36, 0.30); }
    QColor petal() const { return QColor::fromRgbF(0.93, 0.82, 0.80); }
    QColor petalEdge() const { return QColor::fromRgbF(0.73, 0.56, 0.54); }
    QColor pistil() const { return QColor::fromRgbF(0.77, 0.63, 0.35); }
    Rgb glowRgb() const { return dark ? Rgb{1.0, 0.92, 0.62} : Rgb{0.98, 0.84, 0.46}; }   // SP-266 Q6: the awakening's light
    QColor glow(double alpha) const { const Rgb g = glowRgb(); return QColor::fromRgbF(g.r, g.g, g.b, std::clamp(alpha, 0.0, 1.0)); }
    // SwiftUI's `Color.mix(with:by:)`, in plain RGB.
    QColor towardGlow(const QColor& c, double t) const
    {
        const Rgb m = mix({c.redF(), c.greenF(), c.blueF()}, glowRgb(), t);
        return QColor::fromRgbF(float(m.r), float(m.g), float(m.b));
    }

    static Rgb mix(Rgb a, Rgb b, double t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

    // Its own green (`shade`), turning to its own autumn colour (`hue`: gold, copper, red, russet, a late yellow-green).
    QColor leaf(double shade, double hue, double turned, double glow = 0) const
    {
        const Rgb green = mix({0.41, 0.52, 0.27}, {0.60, 0.66, 0.40}, shade);
        static constexpr Rgb autumn[] = {{0.82, 0.66, 0.29}, {0.77, 0.47, 0.22}, {0.69, 0.25, 0.17}, {0.55, 0.29, 0.16},
                                         {0.67, 0.63, 0.27}};
        constexpr int n = 5;
        const double x = hue * (n - 1);
        const int i = std::min(int(x), n - 2);
        const Rgb a = mix(autumn[i], autumn[i + 1], x - i);
        Rgb c = mix(green, a, turned);
        if (glow > 0) { c = mix(c, glowRgb(), glow); }
        return QColor::fromRgbF(float(c.r), float(c.g), float(c.b));
    }
};

QPen pen(const QColor& c, double width)
{
    QPen p(c, width);
    p.setCapStyle(Qt::FlatCap);     // SwiftUI's stroke: butt caps, mitre joins
    p.setJoinStyle(Qt::MiterJoin);
    return p;
}

void drawLayer(QPainter& ctx, const Tree& tree, const Season& season, bool dark, const QSizeF& size, Motion* motion,
               std::optional<double> moment)
{
    const double time = moment.value_or(0);
    // The roots begin `rootOffset` out from the foot, so their ends lie that much further out than the core's bounds.
    const double o = rootOffset(tree);
    const QTransform fitT = fit(tree.minX - o, tree.minY, tree.maxX + o, tree.maxY, size);
    const double k = fitT.m11();   // tree units → pixels
    const std::optional<Breeze::Gust> gust = motion != nullptr && moment ? motion->breeze.gustAt(time) : std::nullopt;
    const std::optional<double> awake = motion != nullptr && moment ? motion->awakening(time) : std::nullopt;   // 0…1+
    const QList<Frame> f = motion != nullptr && moment
                               ? frames(tree, [&](int i) { return motion->sway(i, time, gust, awake); })
                               : frames(tree);
    const Palette ink{dark};

    // All the wood first, then all the grain. Each limb, and the strand by which it grows out of its parent, in one wood.
    std::optional<int> trunk;
    for (int i = 0; i < tree.limbs.size(); ++i) {
        if (tree.limbs[i].parent < 0 && !tree.limbs[i].root) { trunk = i; break; }
    }
    QList<std::optional<Strand>> strands;
    strands.reserve(tree.limbs.size());
    for (int i = 0; i < tree.limbs.size(); ++i) {
        strands.append(tree.limbs[i].width * k > 1.5 ? strand(i, tree, f, trunk, cap(tree.limbs[i], tree)) : std::nullopt);
    }
    for (const bool pass : {true, false}) {
        for (int i = 0; i < tree.limbs.size(); ++i) {
            const Limb& l = tree.limbs[i];
            if (l.root != pass) { continue; }
            if (strands[i]) { ctx.fillPath(fitT.map(strands[i]->outline()), ink.bark()); }
            ctx.fillPath(fitT.map(limbOutline(l, f[i], l.width * k > 6 ? 14 : 6, cap(l, tree))), ink.bark());
        }
    }
    // SP-266 Q6: the awakening's light, rising from the roots' tips through the trunk and out along the branches.
    if (motion != nullptr && awake) {
        for (int i = 0; i < tree.limbs.size(); ++i) {
            const double g = Motion::glow(motion->rank(i), *awake);
            if (g <= 0.02) { continue; }
            const Limb& l = tree.limbs[i];
            if (strands[i]) { ctx.fillPath(fitT.map(strands[i]->outline()), ink.glow(g * 0.5)); }
            ctx.fillPath(fitT.map(limbOutline(l, f[i], 6, cap(l, tree))), ink.glow(g * 0.5));
        }
    }
    // The grain, after all the wood: each line runs up its strand from inside the parent and on along the limb.
    for (int i = 0; i < tree.limbs.size(); ++i) {
        const Limb& l = tree.limbs[i];
        if (l.width * k <= 3) { continue; }
        const double c = cap(l, tree), from = std::isfinite(c) ? std::min(0.5, c / 2 / std::max(l.length, 1.0)) : 0;
        QPainterPath grain;
        for (int j = 0; j < l.bark.size(); ++j) {
            if (strands[i]) { grain.addPath(strands[i]->line(l.bark[j])); }
            grain.addPath(barkLine(l, f[i], l.bark[j], j, from, c));
        }
        ctx.strokePath(fitT.map(grain), pen(ink.grain(), std::max(0.6, std::min(1.8, l.width * k * 0.045))));
    }

    // The sites, each reading the season itself (HallTree.hpp) — and, in motion, fluttering, glowing, letting go (SP-266).
    const Sites& s = tree.sites;
    for (int i = 0; i < s.emerge.size(); ++i) {
        const int li = int(s.limb.value(i, -1));
        if (li < 0 || li >= tree.limbs.size()) { continue; }
        const Limb& l = tree.limbs[li];
        const Frame fr = f[li];
        const double u = s.at[i];
        const double c = std::cos(fr.turn), sn = std::sin(fr.turn);
        const double lx = l.curve * l.length * u * u, ly = -l.length * u;
        const double px = fr.x + lx * c - ly * sn, py = fr.y + lx * sn + ly * c;
        double turn = fr.turn + std::atan(2 * l.curve * u) + s.angle[i];
        double g = 0;   // the awakening's light here
        if (motion != nullptr) {
            if (awake) { g = Motion::glow(std::min(0.95, motion->rank(li) + 0.12), *awake); }
            turn += motion->flutter(i, li, time, gust, g);
        }
        const QTransform place = QTransform().translate(px, py).rotateRadians(turn) * fitT;
        const bool out = s.emerge[i] < season.leafOut && season.fall < s.drop[i];
        if (out && !(motion != nullptr && motion->fallen().contains(i))) {
            const double early = season.leafOut - s.emerge[i];
            const double grown = std::min(1.0, 0.45 + early * 5.0) * s.size[i];
            const double turned = std::clamp((season.turn - s.turn[i]) / 0.25, 0.0, 1.0);
            const QColor colour = ink.leaf(s.shade[i], s.hue[i], turned, g > 0.02 ? g * 0.4 : 0);
            // SP-266 Q4: a loose leaf lets go of its own site when its moment comes, and falls.
            if (motion != nullptr && moment && motion->lets(i, li, time, gust, awake)) {
                motion->detach(i, false, px, py, turn, grown, colour, time, gust);
            } else {
                const QPainterPath leaf = place.map(leafPath(grown));
                ctx.fillPath(leaf, colour);
                if (grown * k > 5) {
                    ctx.strokePath(leaf, pen(ink.leafEdge(), 0.45));
                    ctx.strokePath(place.map(midrib(grown)), pen(ink.vein(), 0.4));
                }
            }
        } else if (s.emerge[i] < season.bud && s.emerge[i] >= season.leafOut) {
            const double b = s.size[i] * 0.28;
            ctx.fillPath(place.map(ellipse(-b * 0.45, -b * 1.6, b * 0.9, b * 1.6)),
                         g > 0.02 ? ink.towardGlow(ink.bud(), g * 0.6) : ink.bud());
        }
        if (s.blossom[i] < season.blossom && !(motion != nullptr && motion->shed().contains(i))) {
            const double r = (2.6 + s.size[i] * 0.17) * (1 + g * 0.15);
            if (motion != nullptr && moment) {
                // SP-266 Q4: a blossom about to close sheds its five petals; Q6: the awakening loosens a few single petals.
                if (motion->sheds(i, li, time, gust)) {
                    for (int j = 0; j < 5; ++j) {
                        const double a = j * 2 * M_PI / 5 + s.hue[i] * 6.283;
                        motion->detach(i, true, px + std::sin(a) * r, py - std::cos(a) * r, a, r, ink.petal(), time, gust);
                    }
                    continue;
                }
                if (awake && motion->loosens(i, g)) {
                    motion->detach(i, true, px, py, s.hue[i] * 6.283, r, ink.petal(), time, gust, true);
                }
            }
            const QTransform at = QTransform().translate(px, py).rotateRadians(s.hue[i] * 6.283) * fitT;
            QPainterPath petals = newPath();
            for (int j = 0; j < 5; ++j) {
                petals.addPath(QTransform().rotateRadians(j * 2 * M_PI / 5).map(ellipse(-r * 0.62, -r * 1.8, r * 1.24, r * 1.9)));
            }
            const QPainterPath placed = at.map(petals);
            ctx.fillPath(placed, g > 0.02 ? ink.towardGlow(ink.petal(), g * 0.4) : ink.petal());
            if (r * k > 2.5) { ctx.strokePath(placed, pen(ink.petalEdge(), 0.45)); }
            ctx.fillPath(at.map(ellipse(-r * 0.38, -r * 0.38, r * 0.76, r * 0.76)), ink.pistil());
        }
    }
    // SP-266 Q4: what has let go, falling — drifting with the wind, tumbling, fading among the roots; inside the tree's bounds.
    if (motion != nullptr && moment) {
        for (const Motion::Flight& fl : motion->flights()) {
            const std::optional<Motion::Placed> pos = motion->position(fl, time);
            if (!pos) { continue; }
            const QTransform place = QTransform().translate(pos->x, pos->y).rotateRadians(pos->turn) * fitT;
            const QPainterPath shape = fl.petal ? ellipse(-fl.size * 0.62, -fl.size * 1.8, fl.size * 1.24, fl.size * 1.9)
                                                : leafPath(fl.size);
            QColor c = fl.colour;
            c.setAlphaF(float(c.alphaF() * pos->opacity));
            ctx.fillPath(place.map(shape), c);
        }
    }
}

}   // namespace

Tree treeFrom(const QVariantMap& json)
{
    Tree t;
    t.penNameID = json.value(QStringLiteral("penNameID")).toString();
    t.detail = json.value(QStringLiteral("detail")).toString();
    const QVariantMap b = json.value(QStringLiteral("bounds")).toMap();
    t.minX = b.value(QStringLiteral("minX")).toDouble();
    t.minY = b.value(QStringLiteral("minY")).toDouble();
    t.maxX = b.value(QStringLiteral("maxX")).toDouble();
    t.maxY = b.value(QStringLiteral("maxY")).toDouble();
    for (const QVariant& v : json.value(QStringLiteral("limbs")).toList()) {
        const QVariantMap m = v.toMap();
        t.limbs.append(Limb{m.value(QStringLiteral("parent")).toInt(), m.value(QStringLiteral("at")).toDouble(),
                            m.value(QStringLiteral("angle")).toDouble(), m.value(QStringLiteral("length")).toDouble(),
                            m.value(QStringLiteral("width")).toDouble(), m.value(QStringLiteral("tip")).toDouble(),
                            m.value(QStringLiteral("curve")).toDouble(), m.value(QStringLiteral("root")).toBool(),
                            doubles(m.value(QStringLiteral("bark"))), m.value(QStringLiteral("level")).toInt(),
                            m.value(QStringLiteral("phase")).toDouble(), m.value(QStringLiteral("flex")).toDouble()});
    }
    const QVariantMap s = json.value(QStringLiteral("sites")).toMap();
    t.sites = Sites{doubles(s.value(QStringLiteral("limb"))),   doubles(s.value(QStringLiteral("at"))),
                    doubles(s.value(QStringLiteral("angle"))),  doubles(s.value(QStringLiteral("size"))),
                    doubles(s.value(QStringLiteral("shade"))),  doubles(s.value(QStringLiteral("hue"))),
                    doubles(s.value(QStringLiteral("emerge"))), doubles(s.value(QStringLiteral("turn"))),
                    doubles(s.value(QStringLiteral("drop"))),   doubles(s.value(QStringLiteral("blossom")))};
    // The arrays are parallel; a short one would index past its end.
    const qsizetype n = std::min({t.sites.limb.size(), t.sites.at.size(), t.sites.angle.size(), t.sites.size.size(),
                                  t.sites.shade.size(), t.sites.hue.size(), t.sites.turn.size(), t.sites.drop.size(),
                                  t.sites.blossom.size()});
    if (t.sites.emerge.size() > n) { t.sites.emerge.resize(n); }
    return t;
}

Season seasonFrom(const QVariantMap& json)
{
    return Season{json.value(QStringLiteral("position")).toDouble(), json.value(QStringLiteral("bud")).toDouble(),
                  json.value(QStringLiteral("leafOut")).toDouble(), json.value(QStringLiteral("blossom")).toDouble(),
                  json.value(QStringLiteral("turn")).toDouble(), json.value(QStringLiteral("fall")).toDouble()};
}

double prominenceOpacity(const QString& prominence)
{
    if (prominence == QLatin1String("subtle")) { return 0.55; }
    if (prominence == QLatin1String("bold")) { return 0.95; }
    return 0.8;
}

void draw(QPainter& g, const Tree& tree, const Season& season, double opacity, bool dark, const QSizeF& size, Motion* motion,
          std::optional<double> time)
{
    if (tree.isEmpty() || size.isEmpty()) { return; }
    const qreal dpr = g.device() != nullptr ? g.device()->devicePixelRatioF() : 1.0;
    QImage layer((size * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    layer.setDevicePixelRatio(dpr);
    layer.fill(Qt::transparent);
    {
        QPainter ctx(&layer);
        ctx.setRenderHint(QPainter::Antialiasing);
        drawLayer(ctx, tree, season, dark, size, motion, time);
    }
    g.save();
    g.setOpacity(g.opacity() * opacity);
    g.drawImage(QPointF(0, 0), layer);
    g.restore();
}

// ---- The breeze (SP-266, T-0793; the Mac's `Breeze`) -------------------------------------------------------------------------

std::uint64_t Breeze::hash(std::uint64_t x)
{
    std::uint64_t z = x + 0x9E3779B97F4A7C15ULL;
    z = (z ^ (z >> 30)) * 0xBF58476D1CE4E5B9ULL;
    z = (z ^ (z >> 27)) * 0x94D049BB133111EBULL;
    return z ^ (z >> 31);
}

double Breeze::unit(std::uint64_t x) { return double(x >> 11) / double(std::uint64_t(1) << 53); }

double Breeze::envelope(double x)
{
    if (!(x > 0 && x < 1)) { return 0; }
    const double s = x < 0.3 ? x / 0.3 : 1 - (x - 0.3) / 0.7;
    return s * s * (3 - 2 * s);
}

std::optional<Breeze::Gust> Breeze::gust(std::int64_t n) const
{
    if (!(activity > 0)) { return std::nullopt; }
    std::uint64_t r = hash(std::uint64_t(n) ^ 0x5EEDB4EE2EULL);
    const auto next = [&r] { r = hash(r); return unit(r); };
    if (bare && !often && next() < 0.6) { return std::nullopt; }
    const double duration = bare ? 1.4 + next() * 1.2 : 3 + next() * 6;
    const double start = double(n) * slot() + next() * std::max(0.0, slot() - duration - 0.5);
    const double strength = (0.45 + 0.55 * next()) * (activity > 1 ? 1.35 : 1);
    const double direction = next() < 0.5 ? -1 : 1;
    return Gust{start, duration, strength, direction, bare};
}

std::optional<Breeze::Gust> Breeze::gustAt(double t) const
{
    const std::optional<Gust> g = gust(std::int64_t(std::floor(t / slot())));
    if (!g || t < g->start || t >= g->end() + crossing) { return std::nullopt; }
    return g;
}

std::optional<Breeze::Gust> Breeze::next(double t) const
{
    const auto n = std::int64_t(std::floor(t / slot()));
    for (std::int64_t i = n; i <= n + 12; ++i) {
        if (const std::optional<Gust> g = gust(i); g && g->end() + crossing > t) { return g; }
    }
    return std::nullopt;
}

// ---- A tree in motion (SP-266; the Mac's `TreeMotion`) -----------------------------------------------------------------------

Motion::Motion(const Tree& tree) : tree_(tree)
{
    const QList<Frame> f = frames(tree);
    const double half = std::max({-tree.minX, tree.maxX, 1.0});
    for (const Frame& fr : f) { across_.append(std::clamp(fr.x / half, -1.0, 1.0)); }
    int maxRoot = 0, maxBranch = 0;
    bool anyRoot = false, anyBranch = false;
    for (const Limb& l : tree.limbs) {
        if (l.root) { maxRoot = anyRoot ? std::max(maxRoot, l.level) : l.level; anyRoot = true; }
        else { maxBranch = anyBranch ? std::max(maxBranch, l.level) : l.level; anyBranch = true; }
    }
    const double mr = anyRoot ? maxRoot : 1, mb = anyBranch ? maxBranch : 1;
    for (const Limb& l : tree.limbs) {   // when the awakening reaches each limb: 0…0.75, the roots' tips first
        if (l.root) { rank_.append(0.25 * (mr - l.level) / std::max(1.0, mr - 1)); }
        else if (l.level == 0) { rank_.append(0.3); }
        else { rank_.append(0.35 + 0.35 * (l.level - 1) / std::max(1.0, mb - 1)); }
    }
}

std::optional<double> Motion::awakening(double t) const
{
    if (!awakenedAt) { return std::nullopt; }
    const double a = (t - *awakenedAt) / awakeningDuration;
    return a >= 0 && a < 1.15 ? std::optional(a) : std::nullopt;
}

double Motion::glow(double rank, double a)
{
    const double x = (a * 1.1 - rank) / 0.09;
    return std::exp(-x * x);
}

double Motion::reach(int i, double t, const Breeze::Gust& g) const
{
    const double x = g.direction > 0 ? (across_[i] + 1) / 2 : (1 - across_[i]) / 2;
    return Breeze::envelope((t - g.start - x * Breeze::crossing) / g.duration);
}

// Q2: limb i's own extra turn. Roots and trunk never move; a branch sways by its `flex` — or, in winter, shivers; the awakening
// sends a shiver through bare twigs.
double Motion::sway(int i, double t, const std::optional<Breeze::Gust>& gust, std::optional<double> awake) const
{
    const Limb& l = tree_.limbs[i];
    if (l.root || l.parent < 0) { return 0; }
    double a = 0;
    if (gust) {
        const double e = reach(i, t, *gust);
        if (gust->shiver) {
            if (l.level >= 2) { a += e * l.flex * 0.025 * std::sin(2 * M_PI * 8 * t + l.phase); }
        } else {
            a += gust->direction * gust->strength * e * l.flex * 0.07 * (0.8 + 0.2 * std::sin(2 * M_PI * 0.55 * t + l.phase));
        }
    }
    if (awake && breeze.bare && l.level >= 2) { a += glow(rank_[i], *awake) * l.flex * 0.02 * std::sin(2 * M_PI * 8 * t + l.phase); }
    return a;
}

// Q2: a site's own flutter — stronger in a gust and as the awakening passes; none in stillness.
double Motion::flutter(int i, int limb, double t, const std::optional<Breeze::Gust>& gust, double g) const
{
    double e = g * 0.6;
    if (gust && !gust->shiver) { e += reach(limb, t, *gust) * gust->strength; }
    if (e <= 0.001) { return 0; }
    const double f = 1.2 + 1.8 * std::fmod(double(i), 1.618) / 1.618;
    return e * 0.28 * std::sin(2 * M_PI * f * t + i * 2.4);
}

double Motion::unitOf(int i, double salt) const
{
    return Breeze::unit(Breeze::hash((std::uint64_t(i) * 0x2545F4914F6CDD1DULL) ^ std::uint64_t(std::int64_t(salt * 10))));
}

// Q4: does loose leaf i let go now? A third of the loose leaves go in a gust, each at its own moment in it; in autumn the
// awakening lets half of them go as its light reaches them (Q6).
bool Motion::lets(int i, int limb, double t, const std::optional<Breeze::Gust>& gust, std::optional<double> awake) const
{
    if (fallen_.contains(i) || !tomorrow || !(tomorrow->fall >= tree_.sites.drop[i])) { return false; }
    if (gust && !gust->shiver) {
        const double h = unitOf(i, gust->start);
        if (h < 0.35 && t >= gust->start + gust->duration * (0.15 + 0.6 * h / 0.35)) { return true; }
    }
    return awake && unitOf(i, 0) < 0.5 && *awake * 1.1 >= std::min(0.95, rank_[limb] + 0.12);
}

// Q4: does blossom i — closing by tomorrow — shed its petals now (in a gust, at its own moment)?
bool Motion::sheds(int i, int /*limb*/, double t, const std::optional<Breeze::Gust>& gust) const
{
    if (shed_.contains(i) || !tomorrow || !(tree_.sites.blossom[i] >= tomorrow->blossom) || !gust || gust->shiver) { return false; }
    const double h = unitOf(i, gust->start);
    return h < 0.5 && t >= gust->start + gust->duration * (0.15 + 0.6 * h / 0.5);
}

// Q6: in spring the awakening loosens a single petal from a few open blossoms as its light reaches them (the blossom stays).
bool Motion::loosens(int i, double g)
{
    if (g <= 0.6 || loosened_.contains(i) || unitOf(i, 1) >= 0.04) { return false; }
    loosened_.insert(i);
    return true;
}

void Motion::detach(int i, bool petal, double x, double y, double turn, double size, const QColor& colour, double t,
                    const std::optional<Breeze::Gust>& gust, bool keep)
{
    if (petal) { if (!keep) { shed_.insert(i); } } else { fallen_.insert(i); }
    const double drift = (gust ? (gust->shiver ? 0 : gust->direction * gust->strength) : 0) + (unitOf(i, t) - 0.5) * 0.6;
    flights_.append(Flight{i, petal, x, y, turn, size, colour, t, drift, petal ? 5.0 : 4.2});
}

// Where a falling leaf or petal is at t — down to the roots' line, drifting, tumbling, fading at the end; none once gone.
std::optional<Motion::Placed> Motion::position(const Flight& fl, double t) const
{
    const double a = (t - fl.start) / fl.duration;
    if (!(a >= 0 && a < 1)) { return std::nullopt; }
    const double w = tree_.maxX - tree_.minX;
    const double y = fl.y + (tree_.maxY * 0.4 - fl.y) * std::pow(a, 1.4);
    const double x = std::min(tree_.maxX, std::max(tree_.minX, fl.x + fl.drift * w * 0.12 * a + std::sin(a * 9 + fl.site) * fl.size * 1.5));
    return Placed{x, y, fl.turn + (fl.petal ? 4 : 2.5) * a * (fl.drift >= 0 ? 1 : -1), a < 0.75 ? 1 : (1 - a) / 0.25};
}

double Motion::busyUntil(double t)
{
    flights_.removeIf([t](const Flight& f) { return t - f.start >= f.duration; });
    double end = t;
    if (const std::optional<Breeze::Gust> g = breeze.gustAt(t)) { end = std::max(end, g->end() + Breeze::crossing); }
    // SP-280: an awakening still playing keeps the tree moving too.
    if (awakenedAt && t < *awakenedAt + awakeningDuration * 1.15) { end = std::max(end, *awakenedAt + awakeningDuration * 1.15); }
    for (const Flight& fl : flights_) { end = std::max(end, fl.start + fl.duration); }
    return end;
}

void Motion::record(double seconds)
{
    costs_.append(seconds);
    if (costs_.size() < 10) { return; }
    double sum = 0;
    for (double c : costs_) { sum += c; }
    const double mean = sum / costs_.size();
    costs_.clear();
    lastMeanMs = mean * 1000;
    if (mean > 0.028 && onPressure) { const auto p = std::move(onPressure); onPressure = nullptr; p(); }
}

}   // namespace HallTree

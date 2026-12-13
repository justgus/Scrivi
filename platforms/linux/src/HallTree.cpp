#include "HallTree.hpp"

#include <QImage>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>
#include <QPen>
#include <QTransform>

#include <algorithm>
#include <cmath>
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

// Every limb's frame, parents first (HallTree.hpp).
QList<Frame> frames(const Tree& tree)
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
        f.append(Frame{pf.x + lx * c - ly * s, pf.y + lx * s + ly * c, pf.turn + std::atan(2 * p.curve * l.at) + l.angle});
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
    bool dark = false;
    QColor bark() const { return dark ? QColor::fromRgbF(0.63, 0.55, 0.42) : QColor::fromRgbF(0.55, 0.44, 0.30); }
    QColor grain() const { return dark ? QColor::fromRgbF(0.34, 0.27, 0.19, 0.85) : QColor::fromRgbF(0.30, 0.22, 0.14, 0.8); }
    QColor leafEdge() const { return QColor::fromRgbF(0.32, 0.39, 0.27, 0.5); }
    QColor vein() const { return QColor::fromRgbF(0.89, 0.86, 0.67, 0.55); }
    QColor bud() const { return QColor::fromRgbF(0.55, 0.36, 0.30); }
    QColor petal() const { return QColor::fromRgbF(0.93, 0.82, 0.80); }
    QColor petalEdge() const { return QColor::fromRgbF(0.73, 0.56, 0.54); }
    QColor pistil() const { return QColor::fromRgbF(0.77, 0.63, 0.35); }

    struct Rgb {
        double r, g, b;
    };
    static Rgb mix(Rgb a, Rgb b, double t) { return {a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t}; }

    // Its own green (`shade`), turning to its own autumn colour (`hue`: gold, copper, red, russet, a late yellow-green).
    QColor leaf(double shade, double hue, double turned) const
    {
        const Rgb green = mix({0.41, 0.52, 0.27}, {0.60, 0.66, 0.40}, shade);
        static constexpr Rgb autumn[] = {{0.82, 0.66, 0.29}, {0.77, 0.47, 0.22}, {0.69, 0.25, 0.17}, {0.55, 0.29, 0.16},
                                         {0.67, 0.63, 0.27}};
        constexpr int n = 5;
        const double x = hue * (n - 1);
        const int i = std::min(int(x), n - 2);
        const Rgb a = mix(autumn[i], autumn[i + 1], x - i);
        const Rgb c = mix(green, a, turned);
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

void drawLayer(QPainter& ctx, const Tree& tree, const Season& season, bool dark, const QSizeF& size)
{
    // The roots begin `rootOffset` out from the foot, so their ends lie that much further out than the core's bounds.
    const double o = rootOffset(tree);
    const QTransform fitT = fit(tree.minX - o, tree.minY, tree.maxX + o, tree.maxY, size);
    const double k = fitT.m11();   // tree units → pixels
    const QList<Frame> f = frames(tree);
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

    // The sites, each reading the season itself (HallTree.hpp).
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
        const double turn = fr.turn + std::atan(2 * l.curve * u) + s.angle[i];
        const QTransform place = QTransform().translate(px, py).rotateRadians(turn) * fitT;
        const bool out = s.emerge[i] < season.leafOut && season.fall < s.drop[i];
        if (out) {
            const double early = season.leafOut - s.emerge[i];
            const double grown = std::min(1.0, 0.45 + early * 5.0) * s.size[i];
            const double turned = std::clamp((season.turn - s.turn[i]) / 0.25, 0.0, 1.0);
            const QPainterPath leaf = place.map(leafPath(grown));
            ctx.fillPath(leaf, ink.leaf(s.shade[i], s.hue[i], turned));
            if (grown * k > 5) {
                ctx.strokePath(leaf, pen(ink.leafEdge(), 0.45));
                ctx.strokePath(place.map(midrib(grown)), pen(ink.vein(), 0.4));
            }
        } else if (s.emerge[i] < season.bud && s.emerge[i] >= season.leafOut) {
            const double b = s.size[i] * 0.28;
            ctx.fillPath(place.map(ellipse(-b * 0.45, -b * 1.6, b * 0.9, b * 1.6)), ink.bud());
        }
        if (s.blossom[i] < season.blossom) {
            const double r = 2.6 + s.size[i] * 0.17;
            const QTransform at = QTransform().translate(px, py).rotateRadians(s.hue[i] * 6.283) * fitT;
            QPainterPath petals = newPath();
            for (int j = 0; j < 5; ++j) {
                petals.addPath(QTransform().rotateRadians(j * 2 * M_PI / 5).map(ellipse(-r * 0.62, -r * 1.8, r * 1.24, r * 1.9)));
            }
            const QPainterPath placed = at.map(petals);
            ctx.fillPath(placed, ink.petal());
            if (r * k > 2.5) { ctx.strokePath(placed, pen(ink.petalEdge(), 0.45)); }
            ctx.fillPath(at.map(ellipse(-r * 0.38, -r * 0.38, r * 0.76, r * 0.76)), ink.pistil());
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
                            doubles(m.value(QStringLiteral("bark")))});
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

void draw(QPainter& g, const Tree& tree, const Season& season, double opacity, bool dark, const QSizeF& size)
{
    if (tree.isEmpty() || size.isEmpty()) { return; }
    const qreal dpr = g.device() != nullptr ? g.device()->devicePixelRatioF() : 1.0;
    QImage layer((size * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    layer.setDevicePixelRatio(dpr);
    layer.fill(Qt::transparent);
    {
        QPainter ctx(&layer);
        ctx.setRenderHint(QPainter::Antialiasing);
        drawLayer(ctx, tree, season, dark, size);
    }
    g.save();
    g.setOpacity(g.opacity() * opacity);
    g.drawImage(QPointF(0, 0), layer);
    g.restore();
}

}   // namespace HallTree

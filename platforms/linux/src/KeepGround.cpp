#include "KeepGround.hpp"

#include <QDateTime>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QTimeZone>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace KeepGround {
namespace {

constexpr double kTau = 2 * std::numbers::pi;

// One shape as drawn: its place and size (interpolated while the Ground changes) and how opaque.
struct Placed {
    QVariantMap p;
    double x, y, r, alpha;
    double drawn = 1.0;
};

double num(const QVariantMap& m, const char* key, double fallback = 0) { return m.contains(key) ? m.value(key).toDouble() : fallback; }

// Lines as polylines, so a shape can be traced part-way (the Awakening) exactly as the Mac's trimmedPath does: by length.
using Lines = QList<QPolygonF>;

// SwiftUI's addArc(clockwise: false) in a y-down space: the angle increases from start; a negative sweep goes the long way.
QPolygonF arc(QPointF c, double radius, double start, double sweep)
{
    if (sweep < 0) { sweep = std::fmod(sweep, kTau) + kTau; }
    const int n = std::max(8, int(std::ceil(sweep * radius / 1.5)));
    QPolygonF poly;
    poly.reserve(n + 1);
    for (int i = 0; i <= n; ++i) {
        const double a = start + sweep * i / n;
        poly << QPointF(c.x() + radius * std::cos(a), c.y() + radius * std::sin(a));
    }
    return poly;
}

QPolygonF ring(QPointF c, double radius) { return arc(c, radius, 0, kTau); }

Lines trimmed(const Lines& lines, double fraction)
{
    if (fraction >= 1) { return lines; }
    double total = 0;
    for (const QPolygonF& l : lines) {
        for (int i = 1; i < l.size(); ++i) { total += QLineF(l[i - 1], l[i]).length(); }
    }
    double left = total * std::max(fraction, 0.0);
    Lines out;
    for (const QPolygonF& l : lines) {
        if (left <= 0) { break; }
        QPolygonF part;
        part << l.value(0);
        for (int i = 1; i < l.size() && left > 0; ++i) {
            const double d = QLineF(l[i - 1], l[i]).length();
            if (d <= left) {
                part << l[i];
                left -= d;
            } else {
                part << l[i - 1] + (l[i] - l[i - 1]) * (left / d);
                left = 0;
            }
        }
        out << part;
    }
    return out;
}

void stroke(QPainter& g, const Lines& lines, double drawn, const QColor& colour, double width, Qt::PenCapStyle cap)
{
    QPen pen(colour, width, Qt::SolidLine, cap, Qt::RoundJoin);
    g.setPen(pen);
    g.setBrush(Qt::NoBrush);
    for (const QPolygonF& l : trimmed(lines, drawn)) {
        if (l.size() < 2) { continue; }
        QPainterPath path;
        path.addPolygon(l);
        if (drawn >= 1 && QLineF(l.first(), l.last()).length() < 1e-6) { path.closeSubpath(); }   // a ring: no seam
        g.drawPath(path);
    }
}

QColor faded(QColor c, double k)
{
    c.setAlphaF(std::clamp(c.alphaF() * k, 0.0, 1.0));
    return c;
}

void drawPlaced(QPainter& g, const QList<Placed>& shapes, const QVariantList& links, bool empty, double t, const Style& style,
                const QSizeF& size)
{
    const double side = std::min(size.width(), size.height());
    const QColor base = ink(style, empty);
    const double unit = std::max(side / 700, 0.6);   // a line's width scales gently with the surface
    const double k = style.activity;
    const auto wave = [t](const QVariantMap& m) {
        return std::sin(2 * std::numbers::pi * t / std::max(num(m, "period"), 1.0) + num(m, "phase"));
    };
    QList<QPointF> centres;
    for (const Placed& s : shapes) {
        const QVariantMap drift = s.p.value("drift").toMap();
        const double w = wave(drift) * k;
        centres << QPointF((s.x + num(drift, "dx") * w) * size.width(), (s.y + num(drift, "dy") * w) * size.height());
    }
    g.save();
    g.setRenderHint(QPainter::Antialiasing);
    for (qsizetype i = 0; i < shapes.size(); ++i) {
        const Placed& shape = shapes[i];
        if (shape.alpha <= 0.01 || shape.drawn <= 0) { continue; }
        const QVariantMap& p = shape.p;
        const QColor inkC = faded(base, shape.alpha);
        const QString kind = p.value("kind").toString();
        const double pr = num(p, "r"), width = num(p, "width");
        const QVariantMap breathe = p.value("breathe").toMap();
        const QPointF c = centres[i];
        const double r = shape.r * side * (1 + num(breathe, "amp") * k * wave(breathe));
        const double turn = num(p, "rotation") * k * t;
        const double grow = pr > 0 ? r / (pr * side) : 1;   // breathing (and a change) scale everything attached to the ring
        const double line = width * unit;
        const auto draw = [&](const Lines& l, const QColor& col, double w, Qt::PenCapStyle cap = Qt::RoundCap) {
            stroke(g, l, shape.drawn, col, w, cap);
        };
        if (kind == QLatin1String("segmented")) {
            for (const QVariant& v : p.value("gaps").toList()) {
                const QVariantMap a = v.toMap();
                draw({arc(c, r, num(a, "start") + turn, num(a, "sweep"))}, inkC, line);
            }
        } else if (kind == QLatin1String("interrupted") || kind == QLatin1String("arc")) {
            draw({arc(c, r, num(p, "start") + turn, num(p, "sweep", std::numbers::pi))}, inkC, line);
        } else if (kind == QLatin1String("eccentric")) {
            draw({ring(c, r)}, inkC, line);
            draw({ring(QPointF(c.x() + num(p, "ox") * side * grow, c.y() + num(p, "oy") * side * grow),
                       num(p, "r2", pr / 2) * side * grow)}, inkC, line);
        } else if (kind == QLatin1String("satellite")) {
            draw({ring(c, r)}, inkC, line);
            const double a = num(p, "angle") + turn;
            draw({ring(QPointF(c.x() + r * std::cos(a), c.y() + r * std::sin(a)), num(p, "r2", 0.02) * side)}, inkC, line);
        } else if (kind == QLatin1String("orbit")) {
            draw({ring(c, r)}, inkC, line);
            const double a = num(p, "angle") + turn, b = num(p, "bead", 0.005) * side;
            g.setPen(Qt::NoPen);
            g.setBrush(faded(inkC, shape.drawn));
            g.drawEllipse(QPointF(c.x() + r * std::cos(a), c.y() + r * std::sin(a)), b, b);
        } else if (kind == QLatin1String("radial")) {
            draw({ring(c, r)}, faded(inkC, 0.7), line * 0.6, Qt::FlatCap);
            const double inner = num(p, "inner", pr * 0.8) / pr * r, outer = num(p, "outer", pr) / pr * r;
            Lines marks;
            for (const QVariant& m : p.value("marks").toList()) {
                const double a = m.toDouble() + turn;
                marks << QPolygonF{QPointF(c.x() + inner * std::cos(a), c.y() + inner * std::sin(a)),
                                   QPointF(c.x() + outer * std::cos(a), c.y() + outer * std::sin(a))};
            }
            draw(marks, inkC, line);
        } else {
            draw({ring(c, r)}, inkC, line);
        }
        if (p.contains("ticks")) {   // a short run of radial ticks outside the ring
            const QVariantMap tk = p.value("ticks").toMap();
            Lines marks;
            const int count = tk.value("count").toInt();
            for (int j = 0; j < count; ++j) {
                const double a = num(tk, "start") + j * num(tk, "step") + turn;
                const double from = num(tk, "from") * side * grow, to = num(tk, "to") * side * grow;
                marks << QPolygonF{QPointF(c.x() + from * std::cos(a), c.y() + from * std::sin(a)),
                                   QPointF(c.x() + to * std::cos(a), c.y() + to * std::sin(a))};
            }
            draw(marks, inkC, line * 0.7);
        }
        if (p.contains("outerArc")) {
            const QVariantMap o = p.value("outerArc").toMap();
            draw({arc(c, num(o, "radius") * side * grow, num(o, "start") + turn, num(o, "sweep"))}, faded(inkC, 0.85), line * 0.7);
        }
        if (p.contains("innerArcs")) {   // the dashed inner ring, turning with its ring
            const QVariantMap ia = p.value("innerArcs").toMap();
            for (const QVariant& v : ia.value("arcs").toList()) {
                const QVariantMap a = v.toMap();
                draw({arc(c, r * num(ia, "ratio"), num(a, "start") + turn, num(a, "sweep"))}, faded(inkC, 0.85), line * 0.7);
            }
        }
    }
    for (const QVariant& v : links) {
        const QVariantMap l = v.toMap();
        const int from = l.value("from").toInt(), to = l.value("to").toInt();
        if (from < 0 || to < 0 || from >= centres.size() || to >= centres.size()) { continue; }
        stroke(g, {QPolygonF{centres[from], centres[to]}}, 1, faded(base, 0.8), num(l, "width") * unit, Qt::RoundCap);
    }
    g.restore();
}

Placed placed(const QVariantMap& p, double alpha = 1)
{
    return {p, num(p, "x"), num(p, "y"), num(p, "r"), alpha};
}

}   // namespace

double prominenceOpacity(const QString& prominence)
{
    if (prominence == QLatin1String("faint")) { return 0.22; }
    if (prominence == QLatin1String("strong")) { return 0.48; }
    return 0.34;   // Normal raised a step (user, 2026-11-30, on the Mac)
}

double activityScale(const QString& activity)
{
    if (activity == QLatin1String("still")) { return 0; }
    if (activity == QLatin1String("lively")) { return 2.5; }
    return 1;
}

QColor ink(const Style& style, bool empty)
{
    const double o = std::min(style.opacity * (empty ? 1.35 : 1), 0.5);
    return style.dark ? QColor::fromRgbF(0.72, 0.84, 0.74, o) : QColor::fromRgbF(0.42, 0.32, 0.20, o);
}

double secondsSinceReference()
{
    static const QDateTime reference(QDate(2001, 1, 1), QTime(0, 0), QTimeZone::utc());   // Qt 6.4 (CI) has utc(); the TimeSpec form is deprecated
    return reference.msecsTo(QDateTime::currentDateTimeUtc()) / 1000.0;
}

double clock(double s)
{
    return std::floor(s / kCycle) * (kCycle - kRest) + std::min(std::fmod(s, kCycle), kCycle - kRest);
}

double clockNow() { return clock(secondsSinceReference()); }

bool resting(double s) { return std::fmod(s, kCycle) >= kCycle - kRest; }

void draw(QPainter& g, const QVariantMap& ground, double t, const Style& style, const QSizeF& size, std::optional<double> awakening)
{
    QList<Placed> shapes;
    for (const QVariant& v : ground.value("primitives").toList()) {
        Placed s = placed(v.toMap());
        if (awakening) {
            const double fromCentre = std::min(std::hypot(s.x - 0.5, s.y - 0.5) / 0.71, 1.0);
            s.drawn = std::clamp((*awakening - fromCentre * 0.55) / 0.45, 0.0, 1.0);
        }
        shapes << s;
    }
    drawPlaced(g, shapes, awakening.value_or(1) < 0.85 ? QVariantList{} : ground.value("links").toList(),
               ground.value("empty").toBool(), t, style, size);
}

void drawChange(QPainter& g, const QVariantMap& from, const QVariantMap& to, double progress, double t, const Style& style,
                const QSizeF& size)
{
    const double q = progress * progress * (3 - 2 * progress);   // ease in and out
    const QVariantList olds = from.value("primitives").toList(), news = to.value("primitives").toList();
    QList<Placed> shapes;
    for (qsizetype i = 0; i < std::max(olds.size(), news.size()); ++i) {
        const QVariantMap a = i < olds.size() ? olds[i].toMap() : QVariantMap{};
        const QVariantMap b = i < news.size() ? news[i].toMap() : QVariantMap{};
        if (!a.isEmpty() && !b.isEmpty() && a.value("kind") == b.value("kind")) {
            shapes << Placed{b, num(a, "x") + (num(b, "x") - num(a, "x")) * q, num(a, "y") + (num(b, "y") - num(a, "y")) * q,
                             num(a, "r") + (num(b, "r") - num(a, "r")) * q, 1};
        } else {
            if (!a.isEmpty()) { shapes << placed(a, 1 - q); }
            if (!b.isEmpty()) {
                Placed n = placed(b, q);
                n.r *= 0.6 + 0.4 * q;
                shapes << n;
            }
        }
    }
    drawPlaced(g, shapes, q < 0.5 ? QVariantList{} : to.value("links").toList(), to.value("empty").toBool(), t, style, size);
}

}   // namespace KeepGround

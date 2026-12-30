#include "KeepWeave.hpp"

#include <QColor>
#include <QImage>
#include <QPaintDevice>
#include <QPainter>
#include <QPainterPath>

#include <algorithm>
#include <cmath>
#include <numbers>

#include "ScriviBridge.hpp"

namespace KeepWeave {

QColor teal(bool dark) { return dark ? QColor::fromRgbF(0.36, 0.72, 0.67) : QColor::fromRgbF(0.16, 0.50, 0.48); }

namespace {

// WeaveStyle (SP-252 T-0733 ruling: the NARROW gap, the LONG soft shadow).
constexpr double kThreadWidth = 3.0, kGap = 1.2;
constexpr double kShadowOffset = 2.8, kShadowBlur = 2.2, kShadowOpacity = 0.32;
constexpr double kGroundShadowOffset = 1.2, kGroundShadowOpacity = 0.18;
constexpr double kNodeRadius = 4.0;

QColor magenta(bool dark) { return dark ? QColor::fromRgbF(0.84, 0.40, 0.62) : QColor::fromRgbF(0.69, 0.19, 0.44); }

struct Crossing {
    QPointF at;
    int upper = 0, lower = 0;
    QPointF upperDirection, lowerDirection;
};

QVariantList flat(const QPolygonF& p)
{
    QVariantList out;
    out.reserve(p.size() * 2);
    for (const QPointF& q : p) { out << q.x() << q.y(); }
    return out;
}

QVariantList threadList(const QList<Thread>& threads)
{
    QVariantList out;
    for (const Thread& t : threads) { out << QVariantMap{{"points", flat(t.points)}, {"closed", t.closed}}; }
    return out;
}

QPointF vec(const QVariant& v)
{
    const QVariantList l = v.toList();
    return l.size() == 2 ? QPointF(l[0].toDouble(), l[1].toDouble()) : QPointF();
}

QPainterPath polyline(const Thread& t, double drawn)
{
    QPainterPath p;
    if (t.points.isEmpty() || drawn <= 0) { return p; }
    QPolygonF pts = t.points;
    if (t.closed) { pts << pts.first(); }
    if (drawn >= 1) {
        p.addPolygon(pts);
        if (t.closed) { p.closeSubpath(); }
        return p;
    }
    // The Mac's trimmedPath(from: 0, to: drawn): this thread traced by length.
    double total = 0;
    for (int i = 1; i < pts.size(); ++i) { total += QLineF(pts[i - 1], pts[i]).length(); }
    double left = total * drawn;
    p.moveTo(pts.first());
    for (int i = 1; i < pts.size() && left > 0; ++i) {
        const QLineF seg(pts[i - 1], pts[i]);
        if (seg.length() <= left) { p.lineTo(pts[i]); left -= seg.length(); }
        else { p.lineTo(seg.pointAt(left / seg.length())); left = 0; }
    }
    return p;
}

QLineF local(QPointF at, QPointF d, double half) { return {at - d * half, at + d * half}; }

// The upper's stroke widened by the gap, near the crossing only: a rectangle along the upper (butt caps).
QPolygonF cut(const Crossing& c, double reach)
{
    const QPointF d = c.upperDirection, n(-d.y(), d.x());
    const double w = kThreadWidth / 2 + kGap;
    const QPointF a = c.at - d * reach, b = c.at + d * reach;
    return QPolygonF{a + n * w, b + n * w, b - n * w, a - n * w};
}

// shortcut: a Gaussian blur of `radius` drawn as three stacked strokes (the upper's short local shadow only) of falling width that together reach `opacity` at the
// centre (Q5) — QPainter has no blur; the render study judges it. Upgrade to an offscreen blurred layer if the study shows it.
void softStroke(QPainter& g, const QPainterPath& path, double width, double radius, double opacity, Qt::PenCapStyle cap)
{
    const double layer = 1 - std::pow(1 - opacity, 1.0 / 3);
    for (int k = 2; k >= 0; --k) {
        g.setPen(QPen(QColor::fromRgbF(0, 0, 0, layer), width + radius * k, Qt::SolidLine, cap, Qt::RoundJoin));
        g.drawPath(path);
    }
}

}   // namespace

Placed layout(const QVariantMap& weave, const QSizeF& size, double t, double activity, const std::function<QPointF(QPointF)>& push)
{
    const double side = std::max(size.width(), size.height());
    const double ox = (size.width() - side) / 2, oy = (size.height() - side) / 2;
    struct Wave { double ax, ay, kx, ky, period, phase; };
    QList<Wave> waves;
    for (const QVariant& v : weave.value("motion").toList()) {
        const QVariantMap m = v.toMap();
        waves.append({m.value("ax").toDouble(), m.value("ay").toDouble(), m.value("kx").toDouble(), m.value("ky").toDouble(),
                      m.value("period").toDouble(), m.value("phase").toDouble()});
    }
    const auto place = [&](double x, double y) {
        double dx = 0, dy = 0;
        for (const Wave& m : waves) {
            const double s = std::sin(m.kx * x + m.ky * y + 2 * std::numbers::pi * t / m.period + m.phase) * activity;
            dx += m.ax * s;
            dy += m.ay * s;
        }
        const QPointF q(ox + (x + dx) * side, oy + (y + dy) * side);
        return push ? q + push(q) : q;
    };
    Placed out;
    for (const QVariant& v : weave.value("paths").toList()) {
        const QVariantMap p = v.toMap();
        const QVariantList pts = p.value("points").toList();
        Thread th{.closed = p.value("closed").toBool()};
        for (int i = 0; i + 1 < pts.size(); i += 2) { th.points << place(pts[i].toDouble(), pts[i + 1].toDouble()); }
        out.threads << th;
    }
    for (const QVariant& v : weave.value("nodes").toList()) {
        const QVariantMap n = v.toMap();
        out.nodes << place(n.value("x").toDouble(), n.value("y").toDouble());
    }
    return out;
}

QVariantList restCrossings(ScriviBridge& bridge, const QVariantMap& weave, const QSizeF& size)
{
    const Placed rest = layout(weave, size, 0, 0);
    return bridge.keepWeaveCrossings({{"threads", threadList(rest.threads)}}).value("crossings").toList();
}

void draw(QPainter& g, ScriviBridge& bridge, const QVariantMap& weave, const QVariantList& base, double t, double activity, bool dark,
          const QSizeF& size, double opacity, double drawn, double bloom, const QList<Touch>& touches, double reach, const QColor& tint)
{
    const auto tinted = [&](QColor c) {   // as SwiftUI's colorMultiply
        c.setRgbF(c.redF() * tint.redF(), c.greenF() * tint.greenF(), c.blueF() * tint.blueF(), c.alphaF());
        return c;
    };
    if (opacity <= 0.01 || drawn <= 0) { return; }
    std::function<QPointF(QPointF)> push;
    QList<Touch> sources;
    if (!touches.isEmpty()) {
        const Placed rest = layout(weave, size, 0, 0);
        QList<QSet<int>> joins;
        for (const QVariant& v : weave.value("nodes").toList()) {
            QSet<int> s;
            for (const QVariant& i : v.toMap().value("paths").toList()) { s.insert(i.toInt()); }
            joins << s;
        }
        sources = propagated(touches, rest.nodes, joins, reach);
        push = [&](QPointF p) { return field(p, sources, reach); };
    }
    const Placed now = layout(weave, size, activity == 0 && !push ? 0 : t, activity, push);

    QVariantList nodeFlat;
    for (const QPointF& n : now.nodes) { nodeFlat << n.x() << n.y(); }
    QList<Crossing> crossings;
    const QVariantMap answer =
        bridge.keepWeaveCrossings({{"threads", threadList(now.threads)}, {"nodes", nodeFlat}, {"base", base}});
    for (const QVariant& v : answer.value("crossings").toList()) {
        const QVariantMap c = v.toMap();
        crossings.append({QPointF(c.value("x").toDouble(), c.value("y").toDouble()), c.value("upper").toInt(), c.value("lower").toInt(),
                          vec(c.value("upperDirection")), vec(c.value("lowerDirection"))});
    }

    QList<QPainterPath> paths;
    for (const Thread& th : now.threads) { paths << polyline(th, drawn); }
    const double reachAlong = kThreadWidth * 2.5;   // how far along the upper thread the cut and the shadow run

    // 1. The Weave's shadow on the Ground: drawn opaque at half size and laid over it scaled up smoothly — the scaling is the blur.
    // (Translucent wide strokes, stacked as a blur, took 18 ms of a 1600 × 1000 frame.)
    {
        QImage shade((size / 2).toSize(), QImage::Format_ARGB32_Premultiplied);
        shade.fill(Qt::transparent);
        QPainter s(&shade);
        s.setRenderHint(QPainter::Antialiasing);
        s.scale(0.5, 0.5);
        s.translate(kGroundShadowOffset, kGroundShadowOffset * 1.3);
        s.setPen(QPen(Qt::black, kThreadWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        for (const QPainterPath& p : paths) { s.drawPath(p); }
        if (bloom > 0) {
            s.setPen(Qt::NoPen);
            s.setBrush(Qt::black);
            for (const QPointF& n : now.nodes) { s.drawEllipse(n, kNodeRadius * bloom, kNodeRadius * bloom); }
        }
        s.end();
        g.save();
        g.setRenderHint(QPainter::SmoothPixmapTransform);
        g.setOpacity(g.opacity() * opacity * kGroundShadowOpacity);
        g.drawImage(QRectF(QPointF(0, 0), size), shade);
        g.restore();
    }

    // The threads, their cuts and shadows in one layer, laid over the Ground whole — so a fade is the layer's, as the Mac's.
    const qreal dpr = g.device() != nullptr ? g.device()->devicePixelRatioF() : 1.0;
    QImage layer((size * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    layer.setDevicePixelRatio(dpr);
    layer.fill(Qt::transparent);
    QPainter w(&layer);
    w.setRenderHint(QPainter::Antialiasing);
    const QPen threadPen(tinted(teal(dark)), kThreadWidth, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    w.setPen(threadPen);
    w.setBrush(Qt::NoBrush);
    // 2. Each thread, cut where it passes under: clipped by its cuts, even-odd as the Mac's eoFill (so where cuts overlap — three
    // threads through one point — both platforms draw it alike).
    const QRectF bounds(QPointF(-kThreadWidth * 10, -kThreadWidth * 10), size + QSizeF(kThreadWidth * 20, kThreadWidth * 20));
    for (int i = 0; i < paths.size(); ++i) {
        QPainterPath mask;
        mask.setFillRule(Qt::OddEvenFill);
        mask.addRect(bounds);
        bool under = false;
        for (const Crossing& c : crossings) {
            if (c.lower == i) { mask.addPolygon(cut(c, reachAlong)); mask.closeSubpath(); under = true; }
        }
        w.save();
        if (under) { w.setClipPath(mask); }
        w.drawPath(paths[i]);
        w.restore();
    }
    // 3. Each upper thread's shadow on the lower — on the lower thread only, and never in the cut.
    if (drawn >= 1) {
        QPainterPathStroker capsule;
        capsule.setWidth(kThreadWidth);
        capsule.setCapStyle(Qt::RoundCap);
        for (const Crossing& c : crossings) {
            QPainterPath lowerLine, upperLine;
            const QLineF l = local(c.at, c.lowerDirection, reachAlong * 2), u = local(c.at, c.upperDirection, reachAlong * 2);
            lowerLine.moveTo(l.p1());
            lowerLine.lineTo(l.p2());
            upperLine.moveTo(u.p1());
            upperLine.lineTo(u.p2());
            QPainterPath outside;   // and never in the cut
            outside.setFillRule(Qt::OddEvenFill);
            outside.addRect(bounds);
            outside.addPolygon(cut(c, reachAlong));
            outside.closeSubpath();
            w.save();
            w.setClipPath(capsule.createStroke(lowerLine));
            w.setClipPath(outside, Qt::IntersectClip);
            w.translate(kShadowOffset, kShadowOffset * 1.3);
            softStroke(w, upperLine, kThreadWidth, kShadowBlur, kShadowOpacity, Qt::RoundCap);
            w.restore();
        }
    }
    // 4. The junctions: where paths truly connect.
    if (bloom > 0) {
        for (const QPointF& n : now.nodes) {
            w.setBrush(tinted(magenta(dark)));
            w.setPen(QPen(QColor::fromRgbF(0, 0, 0, 0.25), 0.75));
            w.drawEllipse(n, kNodeRadius * bloom, kNodeRadius * bloom);
        }
    }
    w.end();
    g.save();
    g.setOpacity(g.opacity() * opacity);
    g.drawImage(QPointF(0, 0), layer);
    g.restore();
}

QPointF field(QPointF p, const QList<Touch>& sources, double reach)
{
    QPointF d;
    for (const Touch& s : sources) {
        if (s.amount <= 0.01) { continue; }
        const double vx = (p.x() - s.at.x()) / reach, vy = (p.y() - s.at.y()) / reach;
        const double f = s.amount * std::exp(-(vx * vx + vy * vy)) * 1.65;
        d += QPointF(vx * f, vy * f);
    }
    return d;
}

QList<Touch> propagated(const QList<Touch>& touches, const QList<QPointF>& nodes, const QList<QSet<int>>& joins, double reach)
{
    QList<Touch> out = touches;
    for (const Touch& t : touches) {
        QSet<int> near, paths;
        for (int i = 0; i < nodes.size(); ++i) {
            if (QLineF(nodes[i], t.at).length() < reach) { near.insert(i); paths.unite(joins.value(i)); }
        }
        for (int i = 0; i < nodes.size(); ++i) {
            if (!near.contains(i) && joins.value(i).intersects(paths)) { out.append({nodes[i], t.amount * 0.4}); }
        }
    }
    return out;
}

}   // namespace KeepWeave

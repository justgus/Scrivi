#include "TrunkGround.hpp"
#include "LastFolder.hpp"

#include "KeepModel.hpp"
#include "KeepSettings.hpp"
#include "KeepSurface.hpp"
#include "ScriviBridge.hpp"

#include <QGuiApplication>
#include <QPainter>
#include <QPainterPath>
#include <QPolygonF>
#include <QWidget>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace TrunkGround {
namespace {

constexpr double kTau = 2 * std::numbers::pi;

double num(const QVariantMap& m, const char* key) { return m.value(QLatin1String(key)).toDouble(); }
double mid(double a, double b, double q) { return a + (b - a) * q; }

// A shape as it lies now: its centre and scale on the surface, how it is turned, its outline.
struct Pose {
    QPointF c;
    double scale = 0, turn = 0;
    QPolygonF points;
    [[nodiscard]] Pose toward(const Pose& o, double q) const
    {
        Pose p{c + (o.c - c) * q, mid(scale, o.scale, q), turn + std::remainder(o.turn - turn, kTau) * q, {}};
        for (qsizetype i = 0; i < std::min(points.size(), o.points.size()); ++i) { p.points << points[i] + (o.points[i] - points[i]) * q; }
        return p;
    }
};

} // namespace

void draw(QPainter& g, const QVariantMap& ground, double t, const KeepGround::Style& style, const QSizeF& size, const QVariantMap& old,
          double progress)
{
    const double side = std::min(size.width(), size.height()), unit = std::max(side / 700, 0.6), k = style.activity;
    const QColor ink = KeepGround::ink(style, false);
    const auto wave = [t](const QVariantMap& m) { return std::sin(kTau * t / std::max(num(m, "period"), 1.0) + num(m, "phase")); };
    const auto poses = [&](const QVariantList& primitives) {
        QList<Pose> out;
        for (const QVariant& v : primitives) {
            const QVariantMap p = v.toMap(), drift = p.value(QStringLiteral("drift")).toMap(), breathe = p.value(QStringLiteral("breathe")).toMap();
            const double w = wave(drift) * k;
            Pose pose{{(num(p, "x") + num(drift, "dx") * w) * size.width(), (num(p, "y") + num(drift, "dy") * w) * size.height()},
                      side * (1 + num(breathe, "amp") * k * wave(breathe)), num(p, "angle") + num(p, "rotation") * k * t, {}};
            const QVariantList xy = p.value(QStringLiteral("points")).toList();
            for (qsizetype i = 0; i + 1 < xy.size(); i += 2) { pose.points << QPointF(xy[i].toDouble(), xy[i + 1].toDouble()); }
            out.append(pose);
        }
        return out;
    };
    const auto pen = [&](double width, double alpha) {
        QColor c = ink;
        c.setAlphaF(float(c.alphaF() * alpha));
        g.setPen(QPen(c, width * unit, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
    };
    const auto stroke = [&](const QVariantMap& p, const Pose& at, double alpha) {
        if (alpha <= 0.01 || at.points.size() < 2) { return; }
        const auto outline = [&](double ratio) {
            const double cs = std::cos(at.turn) * at.scale * ratio, sn = std::sin(at.turn) * at.scale * ratio;
            QPolygonF pts;
            for (const QPointF& q : at.points) { pts << at.c + QPointF(q.x() * cs - q.y() * sn, q.x() * sn + q.y() * cs); }
            return pts;
        };
        const QPolygonF pts = outline(1);
        const QVariantList open = p.value(QStringLiteral("open")).toList();
        // One path, so lines that meet do not darken each other's ends (the ink is translucent).
        QPainterPath path;
        for (int s = 0; s < pts.size(); ++s) {   // side s: point s to point s + 1 — an open one left undrawn
            if (std::ranges::any_of(open, [s](const QVariant& o) { return o.toInt() == s; })) { continue; }
            path.moveTo(pts[s]);
            path.lineTo(pts[(s + 1) % pts.size()]);
        }
        pen(num(p, "width"), alpha);
        g.drawPath(path);
        if (p.contains(QStringLiteral("inset"))) {
            pen(num(p, "width"), 0.7 * alpha);
            g.drawPolygon(outline(num(p, "inset")));
        }
    };
    const auto join = [&](const QVariantMap& of, const QList<Pose>& at, double alpha) {
        if (alpha <= 0.01) { return; }
        for (const QVariant& v : of.value(QStringLiteral("links")).toList()) {
            const QVariantMap l = v.toMap();
            const int from = l.value(QStringLiteral("from")).toInt(), to = l.value(QStringLiteral("to")).toInt();
            if (from < 0 || to < 0 || from >= at.size() || to >= at.size()) { continue; }
            pen(num(l, "width"), 0.7 * alpha);
            g.drawLine(at[from].c, at[to].c);
        }
    };

    g.setBrush(Qt::NoBrush);
    const double q = progress * progress * (3 - 2 * progress);   // ease in and out
    const QVariantList now = ground.value(QStringLiteral("primitives")).toList();
    const QList<Pose> next = poses(now);
    if (old.isEmpty() || q >= 1) {
        for (qsizetype i = 0; i < now.size(); ++i) { stroke(now[i].toMap(), next[i], 1); }
        join(ground, next, 1);
        return;
    }
    const QVariantList then = old.value(QStringLiteral("primitives")).toList();
    const QList<Pose> was = poses(then);
    for (qsizetype i = 0; i < std::max(then.size(), now.size()); ++i) {
        const QVariantMap a = then.value(i).toMap(), b = now.value(i).toMap();
        const bool same = !a.isEmpty() && a.value(QStringLiteral("kind")) == b.value(QStringLiteral("kind"));
        if (!a.isEmpty()) { stroke(a, same ? was[i].toward(next[i], q) : was[i], 1 - q); }
        if (!b.isEmpty()) { stroke(b, same ? was[i].toward(next[i], q) : next[i], q); }
    }
    join(old, was, std::max(1 - 2 * q, 0.0));
    join(ground, next, std::max(2 * q - 1, 0.0));
}

}   // namespace TrunkGround

namespace { constexpr int kFadeMs = 300; }

TrunkGroundLayer::TrunkGroundLayer(KeepModel* keep, QWidget* on) : QObject(on), keep_(keep), on_(on)
{
    frames_.setInterval(KeepModel::kGroundFrameMs);
    connect(&frames_, &QTimer::timeout, this, [this] {
        if (LastFolder::dialogUp()) { return; }
        on_->update();
        refresh();   // a change ends by itself
    });
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &TrunkGroundLayer::refresh);
}

QString TrunkGroundLayer::pref(const char* key, const QString& fallback) const
{
    const QString v = keep_->preference(QString::fromLatin1(key)).toString();
    return v.isEmpty() ? fallback : v;
}

bool TrunkGroundLayer::still() const
{
    return keep_->reduceMotion() || keep_->preference(QString::fromLatin1(KeepSettings::kTrunkRest)).toBool()
           || pref(KeepSettings::kTrunkActivity, QStringLiteral("calm")) == QLatin1String("still");
}

std::optional<double> TrunkGroundLayer::change() const
{
    if (previous_.isEmpty() || !changed_.isValid() || keep_->reduceMotion()) { return std::nullopt; }
    const double p = changed_.elapsed() / double(KeepModel::kGroundRecomposeMs);
    return p < 1 ? std::optional(p) : std::nullopt;
}

void TrunkGroundLayer::show(const QString& id, QStringList holding)
{
    holding.sort();
    if (id != id_ && !id_.isEmpty() && on_->isVisible() && !isFading()) { fadeFrom(picture()); }
    id_ = id;
    holding_ = std::move(holding);
    refresh();
}

void TrunkGroundLayer::refresh()
{
    const QWindow* win = on_->window()->windowHandle();
    if (!watching_ && win != nullptr) {
        watching_ = true;
        connect(win, &QWindow::visibilityChanged, this, &TrunkGroundLayer::refresh);
    }
    const bool seen = on_->isVisible() && win != nullptr && win->isExposed() && win->visibility() != QWindow::Minimized
                      && QGuiApplication::applicationState() == Qt::ApplicationActive;
    if (!id_.isEmpty() && !isHeld() && (seen || ground_.isEmpty())) {   // a change waits until it can be seen
        const QString seed = (QStringList{id_} + holding_).join(u'\n');
        const QString complexity = pref(KeepSettings::kTrunkComplexity, pref("groundComplexity", QStringLiteral("balanced")));
        if (const QString key = complexity + u'|' + seed; key != key_) {
            key_ = key;
            ScriviBridge b;   // pure, no I/O: on the UI thread, as the Mac
            if (const QVariantMap next = b.trunkGround({{"seed", seed}, {"complexity", complexity}}); next.contains(QStringLiteral("primitives"))) {
                previous_ = madeFor_ == id_ ? ground_ : QVariantMap{};
                if (!previous_.isEmpty()) { changed_.start(); }
                madeFor_ = id_;
                ground_ = next;
                on_->update();
            }
        }
    }
    const bool run = seen && !isHeld() && !ground_.isEmpty() && (!still() || change().has_value() || isFading());
    frames_.setInterval(isFading() ? 16 : KeepModel::kGroundFrameMs);
    if (run && !frames_.isActive()) { frames_.start(); }
    if (!run && frames_.isActive()) {
        frames_.stop();
        on_->update();   // the last state, drawn still
    }
}

void TrunkGroundLayer::draw(QPainter& g)
{
    const bool dark = on_->palette().color(QPalette::Window).lightness() < 128;
    KeepSurface::paintBackdrop(g, on_->rect(), dark);
    if (ground_.isEmpty()) { return; }
    const KeepGround::Style style{KeepGround::prominenceOpacity(pref(KeepSettings::kTrunkProminence, QStringLiteral("normal"))), dark,
                                  still() ? 0.0 : KeepGround::activityScale(pref(KeepSettings::kTrunkActivity, QStringLiteral("calm")))};
    const std::optional<double> p = change();
    TrunkGround::draw(g, ground_, KeepGround::clockNow() - behind_, style, on_->size(), p ? previous_ : QVariantMap{}, p.value_or(1));
}

void TrunkGroundLayer::paint(QPainter& g)
{
    if (isHeld() && held_.deviceIndependentSize().toSize() == on_->size()) { g.drawPixmap(0, 0, held_); return; }
    draw(g);
    if (!isFading()) { was_ = {}; return; }
    g.save();
    g.setOpacity(1 - fade_.elapsed() / double(kFadeMs));
    g.drawPixmap(0, 0, was_);
    g.restore();
}

bool TrunkGroundLayer::isFading() const { return !was_.isNull() && fade_.elapsed() < kFadeMs && !keep_->reduceMotion(); }

void TrunkGroundLayer::fadeFrom(const QPixmap& was)
{
    was_ = keep_->reduceMotion() ? QPixmap() : was;
    fade_.start();
    if (isFading()) { ++fades_; }
    on_->update();
    refresh();
}

QPixmap TrunkGroundLayer::picture()
{
    if (on_->size().isEmpty()) { return {}; }
    QPixmap picture(on_->size() * on_->devicePixelRatioF());
    picture.setDevicePixelRatio(on_->devicePixelRatioF());
    {
        QPainter g(&picture);
        g.setRenderHint(QPainter::Antialiasing);
        draw(g);
    }
    return picture;
}

void TrunkGroundLayer::hold()
{
    if (isHeld() || on_->size().isEmpty()) { return; }
    was_ = {};
    held_ = picture();
    heldAt_ = KeepGround::clockNow();
    refresh();
}

void TrunkGroundLayer::release()
{
    if (!isHeld()) { return; }
    behind_ += KeepGround::clockNow() - heldAt_;
    held_ = {};
    on_->update();
    refresh();
}

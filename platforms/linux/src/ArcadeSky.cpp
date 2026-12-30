#include "ArcadeSky.hpp"

#include <QLinearGradient>
#include <QPainter>
#include <QPainterPath>
#include <QRadialGradient>
#include <QVariantList>

#include <algorithm>
#include <cmath>
#include <vector>

namespace ArcadeSky {
namespace {

struct RGB {
    double r, g, b;
    RGB mix(RGB o, double t) const { return RGB{r + (o.r - r) * t, g + (o.g - g) * t, b + (o.b - b) * t}.clamped(); }
    RGB scaled(double k) const { return RGB{r * k, g * k, b * k}.clamped(); }
    RGB times(RGB o) const { return {r * o.r, g * o.g, b * o.b}; }
    RGB clamped() const { return {std::clamp(r, 0.0, 1.0), std::clamp(g, 0.0, 1.0), std::clamp(b, 0.0, 1.0)}; }
};

RGB rgbOf(const QColor& c) { return {c.redF(), c.greenF(), c.blueF()}; }
QColor colorOf(const QVariant& v)
{
    const QVariantList l = v.toList();
    return l.size() == 3 ? QColor::fromRgbF(float(l[0].toDouble()), float(l[1].toDouble()), float(l[2].toDouble())) : QColor(Qt::white);
}

// The washes by the Sun's height: (altitude, zenith, horizon) — the Mac's `SkyPainter.washes`.
struct Wash { double alt; RGB zenith, horizon; };
const Wash kWashes[] = {
    {-20, {0.03, 0.04, 0.10}, {0.06, 0.07, 0.14}}, {-14, {0.05, 0.07, 0.17}, {0.12, 0.13, 0.25}},
    {-8, {0.10, 0.14, 0.30}, {0.36, 0.30, 0.45}},  {-4, {0.18, 0.24, 0.45}, {0.85, 0.52, 0.45}},
    {0, {0.32, 0.42, 0.65}, {0.98, 0.68, 0.45}},   {5, {0.42, 0.60, 0.85}, {0.98, 0.85, 0.66}},
    {20, {0.36, 0.58, 0.86}, {0.74, 0.85, 0.95}}};
std::pair<RGB, RGB> wash(double alt)
{
    const int n = int(std::size(kWashes));
    int hi = 0;
    while (hi < n && kWashes[hi].alt < alt) { ++hi; }
    if (hi == n) { return {kWashes[n - 1].zenith, kWashes[n - 1].horizon}; }
    if (hi == 0) { return {kWashes[0].zenith, kWashes[0].horizon}; }
    const Wash &a = kWashes[hi - 1], &b = kWashes[hi];
    const double t = (alt - a.alt) / (b.alt - a.alt);
    return {a.zenith.mix(b.zenith, t), a.horizon.mix(b.horizon, t)};
}
RGB earthOf(const Light& light)
{
    const RGB base{0.46, 0.42, 0.36};
    return base.mix(base.times(rgbOf(light.colour)).scaled(light.level), light.illumination);
}
const RGB kGold{0.86, 0.68, 0.30}, kSilver{0.88, 0.89, 0.93};

QVariantList bodies(const QVariantMap& sky, const char* kind)
{
    QVariantList out;
    for (const QVariant& b : sky.value(QStringLiteral("bodies")).toList()) {
        if (b.toMap().value(QStringLiteral("kind")).toString() == QLatin1String(kind)) { out.append(b); }
    }
    return out;
}

double moonGlow(const QVariantMap& sky)
{
    double best = 0;
    for (const QVariant& v : bodies(sky, "moon")) {
        const QVariantMap m = v.toMap();
        const double alt = m.value(QStringLiteral("altitude")).toDouble();
        if (alt > 0) { best = std::max(best, m.value(QStringLiteral("illuminatedFraction")).toDouble() * std::min(1.0, alt / 15)); }
    }
    return best;
}

bool inView(const QVariantMap& m) { return m.contains(QStringLiteral("x")) && std::abs(m.value(QStringLiteral("x")).toDouble()) < 0.5; }

// SwiftUI's `.saturation(s)` on the layer, applied to each colour (Rec. 709 luminance; linear, so gradients agree).
struct Saturate {
    double s;
    QColor operator()(RGB c, double alpha = 1) const
    {
        const double lum = 0.2126 * c.r + 0.7152 * c.g + 0.0722 * c.b;
        const RGB o = RGB{lum + (c.r - lum) * s, lum + (c.g - lum) * s, lum + (c.b - lum) * s}.clamped();
        return QColor::fromRgbF(float(o.r), float(o.g), float(o.b), float(std::clamp(alpha, 0.0, 1.0)));
    }
};

constexpr double kShadowRadius = 6;

}  // namespace

Light Light::from(const QVariantMap& sky)
{
    const QVariantMap l = sky.value(QStringLiteral("scene")).toMap().value(QStringLiteral("lighting")).toMap();
    Light out;
    if (l.isEmpty()) { return out; }
    out.colour = colorOf(l.value(QStringLiteral("colour")));
    out.level = l.value(QStringLiteral("level")).toDouble();
    out.side = l.value(QStringLiteral("side")).toDouble();
    out.illumination = l.value(QStringLiteral("illumination")).toDouble();
    out.stoneLit = colorOf(l.value(QStringLiteral("stoneLit")));
    out.stoneShade = colorOf(l.value(QStringLiteral("stoneShade")));
    out.edge = colorOf(l.value(QStringLiteral("edge")));
    const QVariantMap off = l.value(QStringLiteral("shadowOffset")).toMap();
    out.shadowOffset = QPointF(off.value(QStringLiteral("dx")).toDouble(), off.value(QStringLiteral("dy")).toDouble());
    out.shadowOpacity = l.value(QStringLiteral("shadowOpacity")).toDouble();
    out.cover = colorOf(l.value(QStringLiteral("cover")));
    out.weave = colorOf(l.value(QStringLiteral("weave")));
    out.skyDark = l.value(QStringLiteral("skyDark")).toBool();
    return out;
}

Prominence prominence(const QString& name)
{
    if (name == QLatin1String("subtle")) { return {0.75, 0.8}; }
    if (name == QLatin1String("vivid")) { return {1.25, 1.2}; }
    return {1, 1};
}

QColor earth(const Light& light)
{
    const RGB c = earthOf(light).scaled(0.9);
    return QColor::fromRgbF(float(c.r), float(c.g), float(c.b));
}

double starAlpha(const QVariantMap& sky)
{
    double sunAlt = -30;
    bool any = false;
    for (const QVariant& s : bodies(sky, "sun")) {
        const double a = s.toMap().value(QStringLiteral("altitude")).toDouble();
        sunAlt = any ? std::max(sunAlt, a) : a;
        any = true;
    }
    return std::clamp((-sunAlt - 5) / 8, 0.0, 1.0) * (1 - 0.6 * moonGlow(sky));
}

void draw(QPainter& g, const QVariantMap& sky, const Light& light, Prominence prom, bool constellations, std::optional<double> twinkle,
          QSizeF size)
{
    const Saturate sat{prom.saturation};
    const double horizon = sky.value(QStringLiteral("scene")).toMap().value(QStringLiteral("view")).toMap()
                               .value(QStringLiteral("horizon"), 0.9).toDouble();
    const double horizonY = size.height() * horizon;
    const auto point = [&](double x, double y) { return QPointF(size.width() / 2 + x * size.width(), horizonY - y * horizonY); };
    const auto at = [&](const QVariantMap& m) { return point(m.value(QStringLiteral("x")).toDouble(), m.value(QStringLiteral("y")).toDouble()); };
    const QVariantList suns = bodies(sky, "sun"), moons = bodies(sky, "moon");
    double sunAlt = -30;
    for (int i = 0; i < suns.size(); ++i) {
        const double a = suns[i].toMap().value(QStringLiteral("altitude")).toDouble();
        sunAlt = i == 0 ? a : std::max(sunAlt, a);
    }
    auto [zenith, horizonColour] = wash(sunAlt);
    const double glow = moonGlow(sky), night = std::clamp((-sunAlt - 4) / 10, 0.0, 1.0);
    zenith = zenith.mix({0.14, 0.20, 0.34}, 0.35 * glow * night);
    horizonColour = horizonColour.mix({0.20, 0.26, 0.40}, 0.35 * glow * night);
    QLinearGradient washG(0, 0, 0, horizonY);
    washG.setColorAt(0, sat(zenith));
    washG.setColorAt(1, sat(horizonColour));
    g.fillRect(QRectF(0, 0, size.width(), horizonY), washG);

    g.save();
    g.setPen(Qt::NoPen);
    // Glow about a Sun near or over the horizon; outside the view, its glow alone, at the edge.
    for (const QVariant& v : suns) {
        const QVariantMap s = v.toMap();
        const double alt = s.value(QStringLiteral("altitude")).toDouble();
        if (alt <= -12) { continue; }
        QPointF p = point(s.value(QStringLiteral("x")).toDouble(), std::max(s.value(QStringLiteral("y")).toDouble(), -2.0 / 90));
        p.setX(std::clamp(p.x(), 0.0, size.width()));
        const double r = std::max(size.width(), size.height()) * 0.35;
        const double strength = 0.55 * (1 - std::clamp(alt / 40, 0.0, 1.0)) * std::min(1.0, (alt + 12) / 10);
        QRadialGradient rg(p, r);
        rg.setColorAt(0, sat({1, 0.78, 0.5}, strength));
        rg.setColorAt(1, sat({1, 0.78, 0.5}, 0));
        g.setBrush(rg);
        g.drawEllipse(p, r, r);
    }
    const double alpha = starAlpha(sky);
    if (alpha > 0) {
        if (constellations) {
            QPen pen(sat(kGold, 0.35 * alpha), 0.6);
            pen.setCapStyle(Qt::FlatCap);
            for (const QVariant& v : sky.value(QStringLiteral("constellations")).toList()) {
                const QVariantMap c = v.toMap();
                const QVariantList pts = c.value(QStringLiteral("points")).toList(), xy = c.value(QStringLiteral("xy")).toList();
                QPainterPath path;
                bool pen0 = false;
                for (int i = 0; i + 1 < std::min(pts.size(), xy.size()); i += 2) {
                    const QPointF p = point(xy[i].toDouble(), xy[i + 1].toDouble());
                    if (pts[i].toDouble() > 0 && std::abs(xy[i].toDouble()) < 0.5) {
                        if (pen0) { path.lineTo(p); } else { path.moveTo(p); }
                        pen0 = true;
                    } else {
                        pen0 = false;
                    }
                }
                g.strokePath(path, pen);
            }
        }
        const QVariantList stars = sky.value(QStringLiteral("stars")).toList();
        for (int i = 0; i < stars.size(); ++i) {
            const QVariantMap st = stars[i].toMap();
            if (!inView(st)) { continue; }
            const QPointF p = at(st);
            const double mag = st.value(QStringLiteral("magnitude")).toDouble(), bv = st.value(QStringLiteral("colour")).toDouble();
            const double r = std::max(0.6, 2.6 - 0.45 * mag);
            const RGB tint = bv > 1.0 ? RGB{1, 0.85, 0.7} : bv < 0.2 ? RGB{0.85, 0.9, 1} : RGB{1, 0.95, 0.82};
            double drift = 1;   // Q6: a slow, slight drift on a few stars — the sky's only ambient motion
            if (twinkle && i % 7 == 0) { drift = 1 - 0.3 * (0.5 + 0.5 * std::sin(*twinkle * 0.6 + i)); }
            QPainterPath spark;
            spark.setFillRule(Qt::WindingFill);   // SwiftUI fills non-zero
            spark.moveTo(p.x(), p.y() - 2.2 * r); spark.lineTo(p.x() + 0.45 * r, p.y());
            spark.lineTo(p.x(), p.y() + 2.2 * r); spark.lineTo(p.x() - 0.45 * r, p.y());
            spark.closeSubpath();
            spark.moveTo(p.x() - 2.2 * r, p.y()); spark.lineTo(p.x(), p.y() + 0.45 * r);
            spark.lineTo(p.x() + 2.2 * r, p.y()); spark.lineTo(p.x(), p.y() - 0.45 * r);
            spark.closeSubpath();
            g.fillPath(spark, sat(tint, alpha * drift * std::min(1.0, 1.6 - 0.25 * mag)));
        }
    }
    // The bodies, painted larger than life (a writer's sky, not a planetarium), their size whatever the aspect.
    const double base = std::min(size.width(), size.height()) / 24 * prom.scale;
    for (const QVariant& v : moons) {
        const QVariantMap m = v.toMap();
        if (m.value(QStringLiteral("altitude")).toDouble() <= -2 || !inView(m)) { continue; }
        const QPointF p = at(m);
        const double r = base * 0.8 * std::clamp(m.value(QStringLiteral("angularDiameter")).toDouble() / 0.52, 0.6, 1.6);
        const double k = m.value(QStringLiteral("illuminatedFraction")).toDouble(), w = r * std::abs(1 - 2 * k);
        g.save();
        g.translate(p);
        g.rotate(m.value(QStringLiteral("brightLimbAngle")).toDouble() - 90);   // +x → the lit limb
        g.setBrush(sat(kSilver.mix(zenith, 0.75), 0.55 * night));   // earthshine: by night only
        g.drawEllipse(QPointF(0, 0), r, r);
        QPainterPath lit;   // the right half from the top, then back along the terminator
        lit.moveTo(0, -r);
        lit.arcTo(QRectF(-r, -r, 2 * r, 2 * r), 90, -180);
        const double tw = std::max(w, 0.01);
        lit.arcTo(QRectF(-tw, -r, 2 * tw, 2 * r), 270, k < 0.5 ? 180 : -180);
        lit.closeSubpath();
        QLinearGradient lg(QPointF(r, -r), QPointF(-r, r));
        lg.setColorAt(0, sat(kSilver));
        lg.setColorAt(1, sat({0.78, 0.8, 0.86}));
        g.fillPath(lit, lg);
        g.setClipPath(lit, Qt::IntersectClip);
        for (const auto& [dx, dy, mr] : {std::tuple{0.25, -0.3, 0.28}, {-0.15, 0.1, 0.22}, {0.35, 0.25, 0.16}, {-0.35, -0.35, 0.12}}) {
            g.setBrush(sat({0.55, 0.55, 0.55}, 0.22));   // faint maria
            g.drawEllipse(QPointF(dx * r, dy * r), mr * r, mr * r);
        }
        g.restore();
        g.setBrush(Qt::NoBrush);
        g.setPen(QPen(sat(kSilver, 0.35 * night), 0.6));
        g.drawEllipse(p, r, r);
        g.setPen(Qt::NoPen);
    }
    for (const QVariant& v : suns) {
        const QVariantMap s = v.toMap();
        if (s.value(QStringLiteral("altitude")).toDouble() <= -2 || !inView(s)) { continue; }
        const QPointF p = at(s);
        const double r = base * std::clamp(s.value(QStringLiteral("angularDiameter")).toDouble() / 0.53, 0.6, 1.4);
        QPainterPath rays;
        for (int i = 0; i < 24; ++i) {
            const double a = double(i) / 24 * 2 * M_PI, r0 = r * 1.15, r1 = r * (i % 2 == 0 ? 1.75 : 1.45);
            rays.moveTo(p.x() + r0 * std::cos(a), p.y() + r0 * std::sin(a));
            rays.lineTo(p.x() + r1 * std::cos(a), p.y() + r1 * std::sin(a));
        }
        QPen rayPen(sat(kGold, 0.85), std::max(0.8, r * 0.06));
        rayPen.setCapStyle(Qt::FlatCap);
        g.strokePath(rays, rayPen);
        QRadialGradient disc(QPointF(p.x() - r * 0.3, p.y() - r * 0.3), r * 1.2);
        disc.setColorAt(0, sat({1, 0.93, 0.62}));
        disc.setColorAt(0.5, sat(kGold));
        disc.setColorAt(1, sat({0.72, 0.52, 0.2}));
        g.setBrush(disc);
        g.drawEllipse(p, r, r);
        g.setBrush(Qt::NoBrush);
        g.setPen(QPen(sat({0.55, 0.38, 0.12}), std::max(0.8, r * 0.05)));
        g.drawEllipse(p, r, r);
        g.setPen(Qt::NoPen);
    }
    g.restore();
    // Q2: the low horizon, lit by the key light; fixed, as the sky.
    const RGB ground = earthOf(light);
    QLinearGradient gg(0, horizonY, 0, size.height());
    gg.setColorAt(0, sat(ground));
    gg.setColorAt(1, sat(ground.scaled(0.8)));
    g.fillRect(QRectF(0, horizonY, size.width(), size.height() - horizonY), gg);
}

// A box blur's three passes on the alpha (≈ a Gaussian of σ ≈ radius): the Mac's .shadow(radius: 6).
void blurAlpha(QImage& img, int radius)
{
    const int w = img.width(), h = img.height();
    std::vector<int> a(size_t(w) * size_t(h)), t(a.size());
    for (int y = 0; y < h; ++y) {
        const QRgb* row = reinterpret_cast<const QRgb*>(img.constScanLine(y));
        for (int x = 0; x < w; ++x) { a[size_t(y) * size_t(w) + size_t(x)] = qAlpha(row[x]); }
    }
    const int span = 2 * radius + 1;
    for (int pass = 0; pass < 3; ++pass) {
        for (int y = 0; y < h; ++y) {   // across
            int sum = 0;
            for (int x = -radius; x <= radius; ++x) { sum += a[size_t(y) * size_t(w) + size_t(std::clamp(x, 0, w - 1))]; }
            for (int x = 0; x < w; ++x) {
                t[size_t(y) * size_t(w) + size_t(x)] = sum / span;
                sum += a[size_t(y) * size_t(w) + size_t(std::min(x + radius + 1, w - 1))] - a[size_t(y) * size_t(w) + size_t(std::max(x - radius, 0))];
            }
        }
        for (int x = 0; x < w; ++x) {   // down
            int sum = 0;
            for (int y = -radius; y <= radius; ++y) { sum += t[size_t(std::clamp(y, 0, h - 1)) * size_t(w) + size_t(x)]; }
            for (int y = 0; y < h; ++y) {
                a[size_t(y) * size_t(w) + size_t(x)] = sum / span;
                sum += t[size_t(std::min(y + radius + 1, h - 1)) * size_t(w) + size_t(x)] - t[size_t(std::max(y - radius, 0)) * size_t(w) + size_t(x)];
            }
        }
    }
    for (int y = 0; y < h; ++y) {
        QRgb* row = reinterpret_cast<QRgb*>(img.scanLine(y));
        for (int x = 0; x < w; ++x) { row[x] = qRgba(0, 0, 0, a[size_t(y) * size_t(w) + size_t(x)]); }   // premultiplied black
    }
}

QImage silhouette(const QPainterPath& arch, qreal dpr)
{
    const int pad = int(std::ceil(kShadowRadius * 3));
    const QRectF b = arch.boundingRect().adjusted(-pad, -pad, pad, pad);
    QImage img((b.size() * dpr).toSize(), QImage::Format_ARGB32_Premultiplied);
    img.fill(Qt::transparent);
    {
        QPainter p(&img);
        p.setRenderHint(QPainter::Antialiasing);
        p.scale(dpr, dpr);
        p.translate(-b.topLeft());
        p.fillPath(arch, Qt::black);
    }
    blurAlpha(img, std::max(1, int(std::lround(kShadowRadius / 2 * dpr))));
    img.setDevicePixelRatio(dpr);
    img.setOffset(b.topLeft().toPoint());   // where it sits, relative to the arch's own coordinates
    return img;
}

void drawStone(QPainter& g, const QPainterPath& arch, const Light& light, const QImage& shadow)
{
    if (light.shadowOpacity > 0 && !shadow.isNull()) {
        g.save();
        g.setOpacity(g.opacity() * light.shadowOpacity);
        g.drawImage(QPointF(shadow.offset()) + light.shadowOffset, shadow);
        g.restore();
    }
    const QRectF b = arch.boundingRect();
    QLinearGradient faces(b.left(), 0, b.right(), 0);   // the face towards the light brighter
    faces.setColorAt(0, light.side >= 0 ? light.stoneShade : light.stoneLit);
    faces.setColorAt(1, light.side >= 0 ? light.stoneLit : light.stoneShade);
    g.fillPath(arch, faces);
    g.strokePath(arch, QPen(light.edge, 0.8));
}

// The study's arch (the Mac's `ArchShape`): two piers on plinths, a round head with a keystone; `rise` above the spring line.
QPainterPath archPath(const QRectF& r, double pier, double rise)
{
    constexpr double k = 0.5523;   // a quarter ellipse as one cubic
    const double spring = r.top() + rise;
    QPainterPath p;
    p.setFillRule(Qt::WindingFill);   // as SwiftUI: the plinths and the keystone overlap the piers and the head, never holes
    const auto head = [&](double x0, double x1, double ry, bool reverse) {
        const double rx = (x1 - x0) / 2, cx = x0 + rx, top = spring - ry;
        if (!reverse) {
            p.cubicTo(QPointF(x0, spring - ry * k), QPointF(cx - rx * k, top), QPointF(cx, top));
            p.cubicTo(QPointF(cx + rx * k, top), QPointF(x1, spring - ry * k), QPointF(x1, spring));
        } else {
            p.cubicTo(QPointF(x1, spring - ry * k), QPointF(cx + rx * k, top), QPointF(cx, top));
            p.cubicTo(QPointF(cx - rx * k, top), QPointF(x0, spring - ry * k), QPointF(x0, spring));
        }
    };
    p.moveTo(r.left(), r.bottom());
    p.lineTo(r.left(), spring);
    head(r.left(), r.right(), rise, false);
    p.lineTo(r.right(), r.bottom());
    p.lineTo(r.right() - pier, r.bottom());
    p.lineTo(r.right() - pier, spring);
    head(r.left() + pier, r.right() - pier, std::max(rise - pier, 4.0), true);
    p.lineTo(r.left() + pier, r.bottom());
    p.closeSubpath();
    p.addRect(QRectF(r.left() - 3, r.bottom() - 6, pier + 6, 6));   // plinths
    p.addRect(QRectF(r.right() - pier - 3, r.bottom() - 6, pier + 6, 6));
    const double ks = std::min(14.0, r.width() * 0.12), kh = std::min(rise * 0.4, 16.0);   // the keystone
    p.moveTo(r.center().x() - ks, r.top() + 1);
    p.lineTo(r.center().x() + ks, r.top() + 1);
    p.lineTo(r.center().x() + ks * 0.7, r.top() + kh);
    p.lineTo(r.center().x() - ks * 0.7, r.top() + kh);
    p.closeSubpath();
    return p;
}

}  // namespace ArcadeSky

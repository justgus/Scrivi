#pragma once

#include <QColor>
#include <QImage>
#include <QPainterPath>
#include <QPointF>
#include <QRectF>
#include <QSizeF>
#include <QString>
#include <QVariantMap>

#include <optional>

class QPainter;

// EP-069 S7 (SP-291, T-0887): the Arcade's sky on Linux — the Mac's `SkyPainter` (ArcadeSky.swift) in QPainter, its constants
// alike. The astronomy, the view's places, the key light's effect and the description are the core's (`scrivi_arcade_sky` with
// `scene`, ArcadeSky.hpp); this only draws them.
namespace ArcadeSky {

// The key light's effect on what stands before the sky (the core's `scene.lighting`); unlit until a sky is read.
struct Light {
    QColor colour = Qt::white;
    double level = 1, side = 0, illumination = 0;
    QColor stoneLit = QColor::fromRgbF(0.80f, 0.77f, 0.70f), stoneShade = stoneLit, edge = QColor::fromRgbF(0.56f, 0.539f, 0.49f);
    QPointF shadowOffset;
    double shadowOpacity = 0;
    QColor cover = Qt::white, weave = Qt::white;
    bool skyDark = false;

    static Light from(const QVariantMap& sky);   // the result's `scene.lighting`; unlit without one
    bool operator==(const Light&) const = default;
};

// Settings ▸ Arcade ▸ Sky's Celestial Prominence (SP-275 Q8): the bodies' scale and the sky's saturation.
struct Prominence { double scale = 1, saturation = 1; };
Prominence prominence(const QString& name);   // "subtle" · "normal" · "vivid"

// The low horizon in this light, at its middle: what the Arcade's words are cut into (SP-303 Q7).
QColor earth(const Light& light);

// How bright the stars are (0 by day), and whether any twinkle is drawn (the sky's only ambient motion, Q6).
double starAlpha(const QVariantMap& sky);

// The sky painted: its washes, the glow about a low Sun, stars, constellation lines, the bodies, the lit horizon.
// `twinkle`: seconds of the slow drift, or none when still (Rest, Reduce Motion, hidden).
void draw(QPainter& g, const QVariantMap& sky, const Light& light, Prominence p, bool constellations, std::optional<double> twinkle,
          QSizeF size);

// The stone lit by the sky (SP-275 Q4): its soft shadow away from the light, the face towards it brighter, the edge.
// `shadow` is the arch's own blurred silhouette (`silhouette`), made once per shape.
void drawStone(QPainter& g, const QPainterPath& arch, const Light& light, const QImage& shadow);
// The Mac's `ArchShape`: two piers on plinths, a round head with a keystone; `rise` above the spring line.
QPainterPath archPath(const QRectF& r, double pier, double rise);
void blurAlpha(QImage& img, int radius);   // softens the alpha alone; the colour becomes black
QImage silhouette(const QPainterPath& arch, qreal dpr);   // the Mac's .shadow(radius: 6), black; drawn at `shadowOpacity`

}  // namespace ArcadeSky

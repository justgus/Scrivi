#include "KeepArtwork.hpp"

#include <QColor>
#include <algorithm>
#include <QPainter>
#include <QPainterPath>

namespace KeepArtwork {

namespace {

QColor hex(const QVariant& v, const QColor& fallback)
{
    const QColor c(v.toString());
    return c.isValid() ? c : fallback;
}

}   // namespace

void drawStrokes(QPainter& g, const QVariantMap& design, const QRectF& rect, int count)
{
    const QVariantMap colour = design.value("colour").toMap();
    const QColor ink = hex(colour.value("ink"), Qt::black);
    const QColor accent = colour.contains("accent") ? hex(colour.value("accent"), ink) : ink;
    const QVariantList strokes = design.value("strokes").toList();
    const qsizetype n = count < 0 ? strokes.size() : std::min<qsizetype>(count, strokes.size());
    g.save();
    g.setRenderHint(QPainter::Antialiasing);
    g.setPen(Qt::NoPen);
    for (qsizetype s = 0; s < n; ++s) {
        const QVariantMap stroke = strokes.at(s).toMap();
        const QVariantList o = stroke.value("outline").toList();
        if (o.size() < 6) { continue; }
        QPainterPath p;
        p.setFillRule(Qt::WindingFill);   // SwiftUI's Path fills non-zero; Qt's default is odd-even
        for (qsizetype i = 0; i + 1 < o.size(); i += 2) {
            const QPointF pt(rect.left() + o.at(i).toDouble() * rect.width(), rect.top() + o.at(i + 1).toDouble() * rect.height());
            if (i == 0) { p.moveTo(pt); } else { p.lineTo(pt); }
        }
        p.closeSubpath();
        g.fillPath(p, stroke.value("tone").toString() == QLatin1String("accent") ? accent : ink);
    }
    g.restore();
}

void draw(QPainter& g, const QVariantMap& design, const QRectF& rect, int count)
{
    g.fillRect(rect, hex(design.value("colour").toMap().value("field"), Qt::gray));
    drawStrokes(g, design, rect, count);
}

QImage render(const QVariantMap& design, int side)
{
    QImage image(side, side, QImage::Format_RGB32);
    QPainter g(&image);
    draw(g, design, QRectF(0, 0, side, side));
    return image;
}

}   // namespace KeepArtwork

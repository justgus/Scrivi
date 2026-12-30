#pragma once

#include <QHash>
#include <QPainter>
#include <QPixmap>
#include <QVariantList>

#include <cmath>

// I-0433: what lies over a moving Ground, kept as pictures. A Folio's outline is hundreds of cells and its artwork is scaled each
// time; drawn afresh, ten cost 175 ms a frame. A picture is drawn again when anything in its `looks` differs, so `looks` must name
// everything its drawing reads. The size, the place between two pixels and the screen's scale are added here.
class KeptPictures
{
public:
    // `extent`: all that `draw` touches, in the painter's coordinates.
    template <class Draw> void paint(QPainter& g, const QString& id, QVariantList looks, const QRectF& extent, Draw&& draw)
    {
        const QTransform t = g.worldTransform();
        if (t.type() > QTransform::TxTranslate || g.opacity() < 1) {   // arriving, and changing each frame
            draw(g);
            return;
        }
        const qreal dpr = g.device()->devicePixelRatioF();
        const QPointF at = t.map(extent.topLeft()) * dpr, whole(std::floor(at.x()), std::floor(at.y()));
        const QSize pixels = (extent.size() * dpr).toSize() + QSize(2, 2);
        // A hundredth of a pixel: the arithmetic's own noise is no movement.
        looks << dpr << pixels << int(std::lround((at.x() - whole.x()) * 100)) % 100 << int(std::lround((at.y() - whole.y()) * 100)) % 100;
        Kept& k = kept_[id];
        k.used = true;
        const bool same = k.looks == looks;
        k.looks = std::move(looks);   // on a match too: its maps are then the shared ones, compared at no cost next time
        const QPointF corner = extent.topLeft() + (whole - at) / dpr;
        if (!same || k.picture.isNull()) {
            k.picture = QPixmap(pixels);
            k.picture.setDevicePixelRatio(dpr);
            k.picture.fill(Qt::transparent);
            QPainter p(&k.picture);
            p.setRenderHints(g.renderHints());
            p.setFont(g.font());
            p.translate(-corner);
            draw(p);
            ++drawn_;
        }
        g.drawPixmap(corner, k.picture);
    }
    // At a frame's end: what was not on it is let go.
    void sweep()
    {
        kept_.removeIf([](auto it) { return !it->used; });
        for (Kept& k : kept_) { k.used = false; }
    }
    [[nodiscard]] int drawn() const { return drawn_; }   // how many were drawn afresh, for the tests

private:
    struct Kept { QVariantList looks; QPixmap picture; bool used = false; };
    QHash<QString, Kept> kept_;
    int drawn_ = 0;
};

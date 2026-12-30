#pragma once

#include <QElapsedTimer>
#include <QObject>
#include <QPixmap>
#include <QSizeF>
#include <QStringList>
#include <QTimer>
#include <QVariantMap>

#include <optional>

#include "KeepGround.hpp"

class KeepModel;
class QWidget;

// EP-070 S1 (SP-304, T-0941) — the Trunk's Ground: flat inscribed polygons (chamfered rectangles, triangles, pentagons), some with a
// side left open or a concentric inset. The Mac's TrunkGroundLayer.draw (TrunkView.swift) in QPainter; the core makes it
// (scrivi_trunk_ground), this draws it at a time. The ink, the clock and the settings' scales are the Keep's (KeepGround).
namespace TrunkGround {

// Draws `ground`; with `old`, the old turning into it (`progress` 0…1), as the Keep's: a shape of the same kind at the same place in
// the sequence glides, the others fade.
void draw(QPainter& g, const QVariantMap& ground, double t, const KeepGround::Style& style, const QSizeF& size,
          const QVariantMap& old = {}, double progress = 1);

}   // namespace TrunkGround

// One surface's Ground: the Trunk's, or the open Mosaic's (the Mac's TrunkGrounds and TrunkGroundLayer). Made from what the surface holds,
// so the same things give the same Ground; it glides when that changes, and draws no frame while nobody can see it.
class TrunkGroundLayer : public QObject
{
public:
    TrunkGroundLayer(KeepModel* keep, QWidget* on);

    void show(const QString& id, QStringList holding);   // another `id`: no glide, the old one fades
    void refresh();                                      // shown, hidden, a setting: makes what is due; starts or stops the frames
    void paint(QPainter& g);                             // the backdrop, and the Ground on it
    // SP-309 Q5: while something is dragged it holds still, drawn once; on release it goes on from where it was.
    void hold();
    // Q8: `was` gives way to this Ground, over 0.3 s; at once under Reduce Motion or with nothing to fade.
    void fadeFrom(const QPixmap& was);
    [[nodiscard]] QPixmap picture();                     // as it is now, whole
    [[nodiscard]] bool isFading() const;
    [[nodiscard]] int fades() const { return fades_; }   // begun so far: a slow machine can pass over the 0.3 s unseen
    void release();

    [[nodiscard]] bool isHeld() const { return !held_.isNull(); }
    [[nodiscard]] bool isRunning() const { return frames_.isActive(); }
    [[nodiscard]] QVariantMap ground() const { return ground_; }
    [[nodiscard]] std::optional<double> change() const;   // how far the old has turned into the new

private:
    [[nodiscard]] QString pref(const char* key, const QString& fallback) const;
    [[nodiscard]] bool still() const;
    void draw(QPainter& g);

    KeepModel*    keep_;
    QWidget*      on_;
    QTimer        frames_;
    QString       id_, madeFor_, key_;
    QStringList   holding_;
    QVariantMap   ground_, previous_;
    QElapsedTimer changed_;
    bool          watching_ = false;
    QPixmap       held_, was_;
    QElapsedTimer fade_;
    int           fades_ = 0;
    double        heldAt_ = 0, behind_ = 0;   // seconds
};

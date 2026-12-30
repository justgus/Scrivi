#pragma once

#include <QColor>
#include <QList>
#include <QPointF>
#include <QPolygonF>
#include <QSet>
#include <QSizeF>
#include <QVariantList>
#include <QVariantMap>

#include <functional>

class QPainter;
class ScriviBridge;

// EP-066 S5b (SP-259, T-0763): the Keep's Weave — the Mac's WeaveRenderer and WeaveStyle (KeepWeave.swift) in QPainter, their
// constants named alike. The core makes the network (scrivi_keep_weave) and orders its crossings (scrivi_keep_weave_crossings,
// T-0762); this places, moves and draws it. Nothing per frame is kept but the crossings AT REST, which the caller holds (Q2).
namespace KeepWeave {

[[nodiscard]] QColor teal(bool dark);   // a thread's colour

struct Thread {
    QPolygonF points;
    bool closed = false;
};

struct Placed {
    QList<Thread> threads;
    QList<QPointF> nodes;
};

// A disturbance the Weave answers (T-0764): where, and how far it pushes now, in pixels.
struct Touch {
    QPointF at;
    double amount = 0;
};

// The threads and nodes in pixels at `t`: the core's x, y are fractions of a square on the surface's LONGER side, centred; each
// point moved by the field × `activity` (Still 0, Calm 1, Lively 2.5); then by `push` (the hand). Points at one place move together.
[[nodiscard]] Placed layout(const QVariantMap& weave, const QSizeF& size, double t, double activity,
                            const std::function<QPointF(QPointF)>& push = {});

// The crossings at rest, for `size` — asked WITHOUT nodes, so each moving crossing has its counterpart (the Mac's `base`).
[[nodiscard]] QVariantList restCrossings(ScriviBridge& bridge, const QVariantMap& weave, const QSizeF& size);

// Draws the Weave at `t` over what is already painted: its shadow on the Ground, each thread cut where it passes under, the
// upper's shadow on the lower, the junctions. `base` from restCrossings. `opacity` fades it (recomposition); `drawn` 0…1 traces
// each thread from its start and `bloom` 0…1 grows the nodes (the Awakening). `touches` push it, spreading about `reach`.
void draw(QPainter& g, ScriviBridge& bridge, const QVariantMap& weave, const QVariantList& base, double t, double activity,
          bool dark, const QSizeF& size, double opacity = 1, double drawn = 1, double bloom = 1, const QList<Touch>& touches = {},
          double reach = 200, const QColor& tint = Qt::white);   // tint: SP-291 Q4, the Arcade's sky on the Weave

// T-0764: the hand's field — away from each touch, strongest near 0.7 of `reach`, nothing at the touch and nothing far off.
[[nodiscard]] QPointF field(QPointF p, const QList<Touch>& sources, double reach);
// The touches, plus a share (0.4) at every node joined — by a path — to a node within `reach` of a touch.
[[nodiscard]] QList<Touch> propagated(const QList<Touch>& touches, const QList<QPointF>& nodes, const QList<QSet<int>>& joins,
                                      double reach);

}   // namespace KeepWeave

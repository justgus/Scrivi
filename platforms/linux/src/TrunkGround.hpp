#pragma once

#include <QSizeF>
#include <QVariantMap>

#include "KeepGround.hpp"

// EP-070 S1 (SP-304, T-0941) — the Trunk's Ground: flat inscribed polygons (chamfered rectangles, triangles, pentagons), some with a
// side left open or a concentric inset. The Mac's TrunkGroundLayer.draw (TrunkView.swift) in QPainter; the core makes it
// (scrivi_trunk_ground), this draws it at a time. The ink, the clock and the settings' scales are the Keep's (KeepGround).
namespace TrunkGround {

// Draws `ground`; with `old`, the old turning into it (`progress` 0…1), as the Keep's: a shape of the same kind at the same place in
// the sequence glides, the others fade.
void draw(QPainter& g, const QVariantMap& ground, double t, const KeepGround::Style& style, const QSizeF& size,
          const QVariantMap& old = {}, double progress = 1);

}   // namespace TrunkGround

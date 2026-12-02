#pragma once

#include <QImage>
#include <QRectF>
#include <QVariantMap>

class QPainter;

// EP-066 S4 (SP-257, T-0754): a Folio's artwork design drawn as the Mac's `GlyphArt` draws it (KeepArtwork.swift) — the
// field, then each stroke's closed outline (0–1 coordinates) filled in ink, or in the accent for a design's border.
namespace KeepArtwork {

// The field over `rect`, then the first `count` strokes (all when negative) — the drawn-in appearance draws them one by one.
void draw(QPainter& g, const QVariantMap& design, const QRectF& rect, int count = -1);

// The strokes alone (no field), the first `count` of them.
void drawStrokes(QPainter& g, const QVariantMap& design, const QRectF& rect, int count = -1);

// What is committed: the design at `side` × `side` pixels (Epic Q7: the same 512 px PNG the Mac commits).
[[nodiscard]] QImage render(const QVariantMap& design, int side = 512);

}   // namespace KeepArtwork

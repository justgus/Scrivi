#pragma once

#include <QList>
#include <QSizeF>
#include <QString>
#include <QVariantMap>

class QPainter;

// EP-068 S4 (SP-282, T-0855): Yggdrasil drawn on Linux — the Mac's TreeRenderer and its Palette (HallTree.swift) in QPainter,
// their constants and names alike (SP-282 Q2). The core makes the tree (scrivi_hall_tree) and the season (scrivi_hall_season);
// this draws them still. The breeze, the fall and the awakening are S5's.
namespace HallTree {

struct Limb {
    int parent = -1;
    double at = 0, angle = 0, length = 0, width = 0, tip = 0, curve = 0;
    bool root = false;
    QList<double> bark;
};

// Each leaf and what it may carry, as parallel arrays.
struct Sites {
    QList<double> limb, at, angle, size, shade, hue, emerge, turn, drop, blossom;
};

struct Tree {
    QString penNameID, detail;
    double minX = 0, minY = 0, maxX = 0, maxY = 0;
    QList<Limb> limbs;
    Sites sites;
    [[nodiscard]] bool isEmpty() const { return limbs.isEmpty(); }
};

struct Season {
    double position = 0, bud = 0, leafOut = 0, blossom = 0, turn = 0, fall = 0;
};

[[nodiscard]] Tree treeFrom(const QVariantMap& json);
[[nodiscard]] Season seasonFrom(const QVariantMap& json);

// Settings ▸ Hall ▸ Tree Prominence: subtle 0.55 · normal 0.8 · bold 0.95.
[[nodiscard]] double prominenceOpacity(const QString& prominence);

// The whole tree, roots to crown, aspect-fit into `size` with a 5 % margin, drawn as ONE layer and composited once at
// `opacity` (so wood never darkens where a branch meets its parent — SP-265 round 4).
void draw(QPainter& g, const Tree& tree, const Season& season, double opacity, bool dark, const QSizeF& size);

}   // namespace HallTree

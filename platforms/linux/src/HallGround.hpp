#pragma once

#include "HallTree.hpp"
#include "KeepModel.hpp"
#include "ScriviBridge.hpp"

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QTimer>
#include <QVariantMap>

class QPainter;
class QWidget;

// EP-068 S4 (SP-282, T-0856) — the Hall's Ground on Linux: the Mac's `HallGroundLayer` and `DestinationWeaveLayer`
// (`HallTree.swift`). Painted in the grid's viewport under the covers, so it stays put while they scroll (Q1). Decorative:
// never hit, nothing for AT-SPI.
//   · The shown pen name's tree in its season — none for Uncredited (Q4) — cached at the viewport's size and redrawn only
//     when the season, size, prominence, detail, theme or tab changes; a tab cross-fades (~0.4 s), a hemisphere glides (~2 s),
//     both cut under Reduce Motion (Q5). Still: the breeze, the fall and the awakening are S5's.
//   · The Weave between them: the Keep's `KeepWeave`, seeded by the shown tab's editions at the Hall's density, its ambient
//     motion at the Hall's Activity, ~1.2 s recomposing a change, the hand's disturbance at the Hall's Responsiveness (Q6).
//   · Frames only while the Hall is seen and something moves; the season read when it is shown and every ten minutes (Q6, Q8).
class HallGround : public QObject
{
    Q_OBJECT

public:
    explicit HallGround(QWidget* viewport);
    void setKeep(KeepModel* keep);   // the device's Hall settings and Reduce Motion (SP-282 Q7, Q8); defaults until set

    // What the Ground shows: the tab and its editions (the grid's order, Groups' members included). Read again if changed.
    void show(const QString& tab, const QStringList& editions);
    void paint(QPainter& g);   // at the viewport's size, over its background
    // The hand, in the viewport's points: a passing disturbance (a cover chosen) or one held under a drag, relaxed on release.
    void stir(QPointF at, double strength = 1);
    void hold(QPointF at);
    void release();
    double reach = 180;   // how far a disturbance spreads: about a cover

    // The Hall's clock: now, or with `SCRIVI_HALL_DATE` set, that date plus the time since launch (the Mac's `HallModel.clock`).
    [[nodiscard]] static QDateTime clock();
    [[nodiscard]] static QString localStamp(const QDateTime& t);   // YYYY-MM-DDTHH:MM:SS, local, Gregorian

    // Tests.
    [[nodiscard]] bool hasTree() const { return !tree_.isEmpty(); }
    [[nodiscard]] QString treePenName() const { return tree_.penNameID; }
    [[nodiscard]] const HallTree::Season& season() const { return season_; }
    [[nodiscard]] QVariantMap weave() const { return weave_; }
    [[nodiscard]] bool settled() const { return !fetching_ && !again_; }
    [[nodiscard]] bool framing() const { return frames_.isActive(); }
    [[nodiscard]] bool fading() const;
    [[nodiscard]] bool seen() const;

private:
    [[nodiscard]] QString pref(const char* key, const QString& fallback) const;
    [[nodiscard]] double weaveActivity() const;
    [[nodiscard]] bool reduceMotion() const { return keep_ != nullptr && keep_->reduceMotion(); }
    [[nodiscard]] bool recomposing() const;
    [[nodiscard]] QList<KeepWeave::Touch> touches() const;
    void fetch();             // the tree, the Weave and the season, off the UI thread, for what is shown now
    void settingsChanged();   // a Hall key or Reduce Motion: read again what depends on it
    void gate();              // the frame timer runs only while seen and something moves
    void fadeTo(double seconds);
    const QVariantList& base(const QVariantMap& weave, int slot);
    bool eventFilter(QObject* o, QEvent* e) override;

    QWidget*   viewport_;
    KeepModel* keep_ = nullptr;
    QString    tab_;
    QStringList editions_;

    HallTree::Tree   tree_;
    HallTree::Season season_;
    QHash<QString, HallTree::Tree> trees_;   // by pen name and detail: a tab change back is free
    QVariantMap      weave_, previousWeave_;
    QElapsedTimer    weaveChanged_;
    QString          fetchedKey_, seasonKey_;
    bool             fetching_ = false, again_ = false, hemisphereChanged_ = false;
    QString          hemisphere_;

    // The tree drawn once at the viewport's size; the one before it while a change fades.
    QPixmap       pixmap_, previous_;
    QString       pixmapKey_;
    QElapsedTimer fade_;
    double        fadeSeconds_ = 0;

    ScriviBridge weaveBridge_;   // crossings, per frame (pure)
    struct Base { QVariantMap weave; QSize size; QVariantList crossings; };
    Base base_[2];

    mutable QList<KeepModel::WeaveTouch> touches_;
    QElapsedTimer touchClock_;

    QTimer frames_, seasonTimer_;
    bool   watchingWindow_ = false, wasSeen_ = false;
};

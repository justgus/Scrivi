#pragma once

#include "ArcadeSky.hpp"
#include "HallTree.hpp"
#include "KeepModel.hpp"
#include "KeepSettings.hpp"
#include "ScriviBridge.hpp"

#include <QDateTime>
#include <QElapsedTimer>
#include <QHash>
#include <QObject>
#include <QPixmap>
#include <QTimer>
#include <QVariantMap>

#include <functional>
#include <memory>
#include <optional>

class QPainter;
class QWidget;

// EP-068 S4 (SP-282, T-0856) — the Hall's Ground on Linux: the Mac's `HallGroundLayer` and `DestinationWeaveLayer`
// (`HallTree.swift`). Painted in the grid's viewport under the covers, so it stays put while they scroll (Q1). Decorative:
// never hit, nothing for AT-SPI.
//   · The shown pen name's tree in its season — none for Uncredited (Q4) — cached at the viewport's size and redrawn only
//     when the season, size, prominence, detail, theme or tab changes; a tab cross-fades (~0.4 s), a hemisphere glides (~2 s),
//     both cut under Reduce Motion (Q5).
//   · S5 (SP-283): the tree in motion — the breeze at Ambient Activity, what lets go and falls, a Tell's awakening and the
//     Hall's first showing in a launch (the tree awakens, the Weave draws in; a key or a click ends it). Frames at 30 fps while
//     the tree moves (Q2), none between gusts; Rest and Still stop the breeze, Reduce Motion all of it (Q8).
//   · The Weave between them: the Keep's `KeepWeave`, seeded by the shown tab's editions at the Hall's density, its ambient
//     motion at the Hall's Activity, ~1.2 s recomposing a change, the hand's disturbance at the Hall's Responsiveness (Q6).
//   · Frames only while the Hall is seen and something moves; the season read when it is shown and every ten minutes (Q6, Q8).
class HallGround : public QObject
{
    Q_OBJECT

public:
    // EP-069 S1 (SP-284 Q4): the Arcade's Ground is this one without a tree or a first showing (the sky and its Awakening are
    // S7's), its Weave read from the Arcade's keys (the Mac's `ArcadeModel` weave and Rest keys).
    struct Keys {
        const char* activity;
        const char* density;
        const char* responsiveness;
        const char* rest;
        bool tree;
    };
    static constexpr Keys kHallKeys{KeepSettings::kHallWeaveActivity, KeepSettings::kHallWeaveDensity,
                                    KeepSettings::kHallWeaveResponsiveness, KeepSettings::kHallRest, true};
    static constexpr Keys kArcadeKeys{KeepSettings::kArcadeWeaveActivity, KeepSettings::kArcadeWeaveDensity,
                                      KeepSettings::kArcadeWeaveResponsiveness, KeepSettings::kArcadeRest, false};
    explicit HallGround(QWidget* viewport, Keys keys = kHallKeys);
    void setKeep(KeepModel* keep);   // the device's Hall settings and Reduce Motion (SP-282 Q7, Q8); defaults until set

    // What the Ground shows: the tab and its editions (the grid's order, Groups' members included). Read again if changed.
    void show(const QString& tab, const QStringList& editions);
    void paint(QPainter& g);   // at the viewport's size, over its background
    // The hand, in the viewport's points: a passing disturbance (a cover chosen) or one held under a drag, relaxed on release.
    void stir(QPointF at, double strength = 1);
    void hold(QPointF at);
    void release();
    double reach = 180;   // how far a disturbance spreads: about a cover

    // SP-283 Q5: a Tell made this edition — its tree awakens, once, when a tab holding it is next seen.
    void awaken(const QString& editionID);
    std::function<std::optional<QPointF>(const QString&)> coverAt;   // where an edition's cover is now, in the viewport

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
    [[nodiscard]] HallTree::Motion* motion() const { return motion_.get(); }
    [[nodiscard]] bool treeMoving() const;
    [[nodiscard]] bool arriving() const;
    [[nodiscard]] QString awaiting() const { return awakening_; }
    [[nodiscard]] int frameInterval() const { return frames_.interval(); }
    [[nodiscard]] bool underPressure() const { return pressure_; }
    static void forgetArrival();   // tests: the next showing is the launch's first again

    // SP-291 (T-0888): the Arcade's sky, beneath its Weave — from `scrivi_arcade_sky` once a minute while seen, never while
    // hidden; a change crossfaded over 1 s; the stars twinkling at 10 fps. Rest and Reduce Motion still both. The first
    // showing in a launch rises from midnight to now in 2 s (SP-280), unless Reduce Motion. None for the Hall.
    [[nodiscard]] const ArcadeSky::Light& light() const { return light_; }   // the stone's and the covers'
    [[nodiscard]] const ArcadeSky::Light& skyLight() const { return skyLight_; }   // the sky's own, and its earth's
    [[nodiscard]] QVariantMap sky() const { return sky_; }
    [[nodiscard]] QString skyDescription() const;
    [[nodiscard]] bool rising() const { return sweeping_; }
    [[nodiscard]] static double now();   // the breeze's clock: seconds since 2001-01-01, as the Mac's

signals:
    void skyChanged();   // I-0421: what is drawn over the sky follows its light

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
    void newMotion();         // a new showing: at rest, every leaf the season holds
    void configureMotion();   // the breeze from Ambient Activity, Rest, Reduce Motion and the season
    void checkAwakenings(bool seen);
    void refreshSky(const QDateTime& at, bool newGeneration);
    [[nodiscard]] bool skyFading() const;
    [[nodiscard]] bool twinkles() const;
    [[nodiscard]] bool still() const;
    void endArrival();
    [[nodiscard]] QString detail() const;   // the writer's, or the next lower under frame pressure (Q4)
    const QVariantList& base(const QVariantMap& weave, int slot);
    bool eventFilter(QObject* o, QEvent* e) override;

    QWidget*   viewport_;
    Keys       keys_;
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
    std::optional<HallTree::Season> tomorrow_;

    // SP-283: the tree in motion for this showing; the next gust's wake-up while it is still.
    std::unique_ptr<HallTree::Motion> motion_;
    QTimer        gustTimer_;
    QString       awakening_;       // a Tell's edition, waiting for its tab to be seen (memory only)
    QElapsedTimer arrival_;         // the first showing's awakening, while it plays
    double        arrivalAt_ = 0;
    bool          pressure_ = false;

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
    bool   watchingWindow_ = false, wasSeen_ = false, treeLive_ = false;

    QVariantMap      sky_, previousSky_;
    ArcadeSky::Light light_, skyLight_;   // the stone's (held through the rise, as the Mac's); the sky's own
    QElapsedTimer    skyFade_;
    QTimer           skyTimer_;
    bool             arrivalDecided_ = false, sweeping_ = false;
    QDateTime        sweepFrom_, sweepTo_;
};

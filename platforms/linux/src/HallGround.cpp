#include "HallGround.hpp"
#include "LastFolder.hpp"

#include "AsyncCall.hpp"
#include "KeepGround.hpp"
#include "KeepSettings.hpp"

#include <QApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QJsonObject>
#include <QPainter>
#include <QTimeZone>
#include <QWidget>
#include <QWindow>

#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr double kTabFade = 0.4, kHemisphereGlide = 2.0;   // SP-282 Q5 (the Mac's SP-265 Q11, Q7)
constexpr int kSeasonMs = 10 * 60 * 1000;                  // the season read again every ten minutes while seen (Q6)
constexpr int kMotionMs = 33;                              // SP-283 Q2: 30 fps while the tree moves (≥ 24, SP-280 Q4)
constexpr int kArrivalMs = 2400;                           // the first showing: the tree's awakening is its longest part
bool arrivalPlayed = false;                                // once per launch (SP-280 Q2)
bool arcadeArrivalPlayed = false;                          // the Arcade's own, once per launch too (SP-291 Q5)
constexpr int kSkyMinuteMs = 60 * 1000, kSkyFadeMs = 1000, kTwinkleMs = 100, kSweepMs = 2000;   // SP-275 Q6, SP-280 Q4
const QString kUncredited = QStringLiteral("uncredited");

double smooth(double p) { p = std::clamp(p, 0.0, 1.0); return p * p * (3 - 2 * p); }

// SP-280 Q4: where the Arcade's rise begins — the reference place's local mean midnight (from its longitude: a reference keeps
// no zone), else this computer's; within its first hour, the midnight before, so the sky still turns a full day.
QDateTime sweepStart(const QDateTime& now, std::optional<double> longitude)
{
    const QTimeZone zone = longitude ? QTimeZone(int(std::lround(*longitude / 15 * 3600))) : QTimeZone::systemTimeZone();
    QDateTime m(now.toTimeZone(zone).date(), QTime(0, 0), zone);
    if (m.secsTo(now) < 3600) { m = m.addDays(-1); }
    return m;
}
} // namespace

HallGround::HallGround(QWidget* viewport, Keys keys) : QObject(viewport), viewport_(viewport), keys_(keys)
{
    viewport_->installEventFilter(this);
    frames_.setInterval(KeepModel::kGroundFrameMs);
    connect(&frames_, &QTimer::timeout, this, [this] {
        if (LastFolder::dialogUp()) { return; }
        viewport_->update();
        gate();   // a fade, a recomposition or a touch ends by itself
    });
    gustTimer_.setSingleShot(true);
    connect(&gustTimer_, &QTimer::timeout, this, &HallGround::gate);   // the next gust: frames again
    seasonTimer_.setInterval(kSeasonMs);
    connect(&seasonTimer_, &QTimer::timeout, this, &HallGround::fetch);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &HallGround::gate);
    skyTimer_.setInterval(kSkyMinuteMs);
    connect(&skyTimer_, &QTimer::timeout, this, [this] { if (!sweeping_) { refreshSky(clock(), true); } });
}

void HallGround::setKeep(KeepModel* keep)
{
    keep_ = keep;
    connect(keep_, &KeepModel::changed, this, &HallGround::settingsChanged);
    settingsChanged();
}

// ---- The clock (the Mac's HallModel.clock, SP-265 Q12) -------------------------------------------------------------------

QDateTime HallGround::clock()
{
    static const QDateTime launched = QDateTime::currentDateTime();
    static const QDateTime testDate = [] {
        const QString s = qEnvironmentVariable("SCRIVI_HALL_DATE");
        for (const char* f : {"yyyy-MM-ddTHH:mm:ss", "yyyy-MM-ddTHH:mm", "yyyy-MM-dd"}) {
            const QDateTime d = QDateTime::fromString(s, QString::fromLatin1(f));
            if (d.isValid()) { return d; }
        }
        return QDateTime();
    }();
    const QDateTime now = QDateTime::currentDateTime();
    return testDate.isValid() ? testDate.addMSecs(launched.msecsTo(now)) : now;
}

double HallGround::now() { return KeepGround::secondsSinceReference(); }

void HallGround::forgetArrival() { arrivalPlayed = arcadeArrivalPlayed = false; }

QString HallGround::localStamp(const QDateTime& t)
{
    return t.toLocalTime().toString(QStringLiteral("yyyy-MM-ddTHH:mm:ss"));   // QDateTime's calendar is Gregorian
}

// ---- What is shown ---------------------------------------------------------------------------------------------------------

QString HallGround::pref(const char* key, const QString& fallback) const
{
    const QString v = keep_ != nullptr ? keep_->preference(QString::fromLatin1(key)).toString() : QString();
    return v.isEmpty() ? fallback : v;
}

void HallGround::show(const QString& tab, const QStringList& editions)
{
    if (tab == tab_ && editions == editions_) { return; }
    tab_ = tab;
    editions_ = editions;
    fetch();
}

void HallGround::settingsChanged()
{
    // KeepModel::changed fires for much besides the settings: read again only what a changed setting reaches.
    const QString inputs = pref(KeepSettings::kHallDetail, QStringLiteral("balanced")) + u'|'
                           + pref(keys_.density, QStringLiteral("normal")) + u'|'
                           + pref(KeepSettings::kHallHemisphere, QStringLiteral("northern"));
    if (inputs != seasonKey_) {
        const bool first = seasonKey_.isEmpty();
        seasonKey_ = inputs;
        if (!first) { fetch(); }
    }
    configureMotion();
    if (reduceMotion() && arrival_.isValid()) { endArrival(); }
    if (!keys_.tree && arrivalDecided_ && !sweeping_) { refreshSky(clock(), true); }   // the place, constellations, strengths
    viewport_->update();   // prominence, Rest, Activity, Reduce Motion: drawn again, the frames gated again
    gate();
}

QString HallGround::detail() const
{
    const QString d = pref(KeepSettings::kHallDetail, QStringLiteral("balanced"));
    if (!pressure_) { return d; }
    return d == QLatin1String("rich") ? QStringLiteral("balanced") : QStringLiteral("simple");
}

void HallGround::fetch()
{
    if (fetching_) { again_ = true; return; }
    const QString detail = this->detail();
    const QString density = pref(keys_.density, QStringLiteral("normal"));
    const QString hemisphere = pref(KeepSettings::kHallHemisphere, QStringLiteral("northern"));
    const QString stamp = localStamp(clock());
    const QString tomorrowStamp = localStamp(clock().addDays(1));   // Q4: a leaf out today and gone tomorrow is loose
    const QString tab = tab_;
    const bool credited = keys_.tree && !tab.isEmpty() && tab != kUncredited;   // Q4: no tree for Uncredited, nor the Arcade
    const QString treeKey = tab + u'|' + detail;
    const bool needTree = credited && !trees_.contains(treeKey);
    QStringList members = editions_;
    members.sort();
    const QString weaveKey = tab + u'|' + density + u'|' + members.join(u',');
    const bool needWeave = weaveKey != fetchedKey_;
    fetching_ = true;
    const auto next = [this] {
        fetching_ = false;
        if (again_) { again_ = false; fetch(); }
    };
    AsyncCall::run<QVariantMap>(this, [tab, detail, density, hemisphere, stamp, tomorrowStamp, members, needTree, needWeave] {
        ScriviBridge b;
        QVariantMap r{{QStringLiteral("season"), b.hallSeason({{"date", stamp}, {"hemisphere", hemisphere}})},
                      {QStringLiteral("tomorrow"), b.hallSeason({{"date", tomorrowStamp}, {"hemisphere", hemisphere}})}};
        if (needTree) { r.insert(QStringLiteral("tree"), b.hallTree({{"penNameID", tab}, {"detail", detail}})); }
        if (needWeave && !tab.isEmpty()) {
            r.insert(QStringLiteral("weave"), b.keepWeave({{"membership", members}, {"density", density}}));
        }
        return r;
    }, [this, next, credited, treeKey, needTree, needWeave, weaveKey, hemisphere](QVariantMap r) {
        if (needTree) {
            const HallTree::Tree t = HallTree::treeFrom(r.value(QStringLiteral("tree")).toMap());
            if (!t.isEmpty()) { trees_.insert(treeKey, t); }
        }
        const HallTree::Tree shown = credited ? trees_.value(treeKey) : HallTree::Tree{};
        bool fresh = false;
        if (shown.penNameID != tree_.penNameID || shown.detail != tree_.detail) {
            fadeTo(kTabFade);
            fresh = true;
        } else if (!hemisphere_.isEmpty() && hemisphere != hemisphere_ && !tree_.isEmpty()) {
            fadeTo(kHemisphereGlide);
            fresh = true;
        }
        tree_ = shown;
        hemisphere_ = hemisphere;
        if (const QVariantMap s = r.value(QStringLiteral("season")).toMap(); s.contains(QStringLiteral("position"))) {
            season_ = HallTree::seasonFrom(s);
        }
        if (const QVariantMap s = r.value(QStringLiteral("tomorrow")).toMap(); s.contains(QStringLiteral("position"))) {
            tomorrow_ = HallTree::seasonFrom(s);
        }
        if (fresh || !motion_) { newMotion(); } else { configureMotion(); }
        if (needWeave) {
            QVariantMap w = r.value(QStringLiteral("weave")).toMap();
            if (!w.contains(QStringLiteral("paths"))) { w.clear(); }
            if (!weave_.isEmpty() && !reduceMotion()) {   // the old Weave fades as the new one comes (~1.2 s, as the Keep's)
                previousWeave_ = weave_;
                weaveChanged_.start();
            }
            weave_ = w;
            fetchedKey_ = weaveKey;
        }
        viewport_->update();
        gate();
        next();
    }, next, AsyncCall::kDefaultTimeoutMs);
}

// ---- Motion ----------------------------------------------------------------------------------------------------------------

void HallGround::fadeTo(double seconds)
{
    if (reduceMotion() || pixmap_.isNull()) { previous_ = {}; fade_.invalidate(); return; }   // Q5: a cut
    previous_ = pixmap_;
    pixmapKey_.clear();
    fadeSeconds_ = seconds;
    fade_.start();
}

bool HallGround::fading() const
{
    return fade_.isValid() && fade_.elapsed() < fadeSeconds_ * 1000 && !reduceMotion();
}

bool HallGround::recomposing() const
{
    return !previousWeave_.isEmpty() && weaveChanged_.isValid() && weaveChanged_.elapsed() < KeepModel::kGroundRecomposeMs
           && !reduceMotion();
}

double HallGround::weaveActivity() const
{
    if (reduceMotion() || (keep_ != nullptr && keep_->preference(QString::fromLatin1(keys_.rest)).toBool())) { return 0; }
    return KeepGround::activityScale(pref(keys_.activity, QStringLiteral("calm")));
}

bool HallGround::seen() const
{
    const QWindow* win = viewport_->window()->windowHandle();
    return viewport_->isVisible() && win != nullptr && win->isExposed() && win->visibility() != QWindow::Minimized
           && QGuiApplication::applicationState() == Qt::ApplicationActive;
}

// ---- The tree in motion (SP-283; the Mac's HallTreeLayer.run) --------------------------------------------------------------

void HallGround::newMotion()
{
    motion_ = tree_.isEmpty() ? nullptr : std::make_unique<HallTree::Motion>(tree_);
    if (motion_ && arriving()) { motion_->awakenedAt = arrivalAt_; }   // a tree that arrives during the first showing joins it
    configureMotion();
}

void HallGround::configureMotion()
{
    if (!motion_) { return; }
    const bool rest = keep_ != nullptr && keep_->preference(QString::fromLatin1(keys_.rest)).toBool();
    const double scale = rest || reduceMotion() ? 0 : KeepGround::activityScale(pref(KeepSettings::kHallTreeActivity, QStringLiteral("calm")));
    motion_->breeze = HallTree::Breeze{scale, season_.leafOut < 0.05 || season_.fall > 0.95,
                                       qEnvironmentVariable("SCRIVI_HALL_BREEZE") == QLatin1String("often")};
    motion_->today = season_;
    motion_->tomorrow = tomorrow_;
    motion_->onPressure = [this] {   // Q4: the moving tree a detail lower until the Hall is next shown
        if (pref(KeepSettings::kHallDetail, QStringLiteral("balanced")) != QLatin1String("simple") && !pressure_) {
            pressure_ = true;
            fetch();
        }
    };
}

bool HallGround::treeMoving() const
{
    if (!motion_ || reduceMotion()) { return false; }
    const double t = now();
    return motion_->busyUntil(t) > t;
}

bool HallGround::arriving() const { return arrival_.isValid() && arrival_.elapsed() < kArrivalMs; }

void HallGround::awaken(const QString& editionID)
{
    awakening_ = editionID;
    gate();
}

// Q5: a Tell's waiting awakening, when its tab is seen; Q6: the first showing in a launch. Both at once play as one.
void HallGround::checkAwakenings(bool s)
{
    if (!s || fetching_ || again_) { return; }
    if (!awakening_.isEmpty() && editions_.contains(awakening_)) {
        const QString edition = std::exchange(awakening_, QString());   // once — and before the pulse, which gates again
        if (motion_ && !reduceMotion()) { motion_->awakenedAt = now(); }
        if (coverAt) {
            if (const std::optional<QPointF> at = coverAt(edition)) { stir(*at, 0.8); }   // the accretion pulse (none under Reduce Motion)
        }
    }
    if (!keys_.tree && !arrivalDecided_) {   // SP-291 Q5: the Arcade's Awakening — its Weave drawn in, the sky rising from midnight
        arrivalDecided_ = true;
        if (std::exchange(arcadeArrivalPlayed, true) || reduceMotion()) { refreshSky(clock(), true); return; }
        arrival_.start();
        arrivalAt_ = now();
        const QJsonObject ref = QJsonDocument::fromJson(pref(KeepSettings::kArcadeSkyReference, {}).toUtf8()).object();
        sweepTo_ = clock();
        sweepFrom_ = sweepStart(sweepTo_, ref.isEmpty() ? std::nullopt : std::optional(ref.value(QStringLiteral("longitude")).toDouble()));
        sweeping_ = true;
        refreshSky(sweepFrom_, false);
        qApp->installEventFilter(this);   // a key or a click ends it there
    }
    if (keys_.tree && !arrivalPlayed && !weave_.isEmpty()) {
        arrivalPlayed = true;
        if (reduceMotion()) { return; }   // SP-280 Q6: none under Reduce Motion
        arrival_.start();
        arrivalAt_ = now();
        if (motion_ && !motion_->awakenedAt) { motion_->awakenedAt = arrivalAt_; }
        qApp->installEventFilter(this);   // Q5: a key or a click ends it there
    }
}

void HallGround::endArrival()
{
    if (!arrival_.isValid()) { return; }
    arrival_.invalidate();
    qApp->removeEventFilter(this);
    if (sweeping_) { sweeping_ = false; refreshSky(clock(), true); }   // now's sky, crossfaded as any change
    // Ended early, at rest — unless a Tell's awakening is playing with it.
    if (motion_ && motion_->awakenedAt && *motion_->awakenedAt == arrivalAt_) { motion_->awakenedAt.reset(); }
    viewport_->update();
}

// Frames only while the Hall can be seen and something moves (Q6): the Weave's ambient motion, a fade, a recomposition, a touch,
// the tree's breeze, fall or awakening (SP-283). Between gusts the tree is still and a single-shot wakes it for the next.
void HallGround::gate()
{
    const bool s = seen();
    if (s && !wasSeen_) {
        pressure_ = false;   // Q4: the writer's detail again each time the Hall is shown
        if (motion_) { newMotion(); }   // a new showing: at rest, every leaf back
        if (!tab_.isEmpty()) { fetch(); }   // the season when the Hall is shown
    }
    wasSeen_ = s;
    if (s && !seasonTimer_.isActive()) { seasonTimer_.start(); }
    if (!s) { seasonTimer_.stop(); }
    checkAwakenings(s);
    if (!keys_.tree) {   // the sky: asked when shown and once a minute while seen; never while hidden (SP-275 Q6)
        if (s && arrivalDecided_ && !skyTimer_.isActive()) {
            skyTimer_.start();
            if (!sweeping_) { refreshSky(clock(), true); }
        }
        if (!s) { skyTimer_.stop(); }
    }
    if (arrival_.isValid() && !arriving()) { endArrival(); }
    const bool tree = s && (treeMoving() || arriving());
    const bool busy = (!weave_.isEmpty() && weaveActivity() > 0) || fading() || recomposing() || !touches().isEmpty() || skyFading();
    const bool moves = busy || tree || sweeping_ || twinkles();
    const int interval = tree || sweeping_ ? kMotionMs : busy ? KeepModel::kGroundFrameMs : kTwinkleMs;
    if (frames_.interval() != interval) { frames_.setInterval(interval); }
    if (s && moves && !frames_.isActive()) { frames_.start(); }
    if (!(s && moves) && frames_.isActive()) {
        frames_.stop();
        viewport_->update();   // the last state, drawn still
    }
    if (!tree && treeLive_) { viewport_->update(); }   // the tree still again: drawn once, without what fell
    treeLive_ = tree;
    gustTimer_.stop();
    if (s && motion_ && !tree && !reduceMotion()) {
        const double t = now();
        if (const std::optional<HallTree::Breeze::Gust> g = motion_->breeze.next(t)) {
            gustTimer_.start(int(std::clamp((g->start - t) * 1000, 50.0, 3.6e6)));
        }
    }
}

bool HallGround::eventFilter(QObject* o, QEvent* e)
{
    if (arrival_.isValid() && (e->type() == QEvent::KeyPress || e->type() == QEvent::MouseButtonPress)) {
        endArrival();   // works at once, and ends it there (SP-280 Q5)
        QTimer::singleShot(0, this, &HallGround::gate);
    }
    if (o == viewport_ && (e->type() == QEvent::Show || e->type() == QEvent::Hide)) {
        if (!watchingWindow_ && viewport_->window()->windowHandle() != nullptr) {   // minimized or hidden: no frames
            watchingWindow_ = true;
            connect(viewport_->window()->windowHandle(), &QWindow::visibilityChanged, this, &HallGround::gate);
        }
        QTimer::singleShot(0, this, &HallGround::gate);   // after the change has landed
    }
    return false;
}

// ---- The hand (the Mac's HallModel.stirWeave / holdWeave / releaseWeave, SP-266 Q9) ----------------------------------------

void HallGround::stir(QPointF at, double strength)
{
    if (reduceMotion() || pref(keys_.responsiveness, QStringLiteral("gentle")) == QLatin1String("off")) { return; }
    if (!touchClock_.isValid()) { touchClock_.start(); }
    const double now = touchClock_.elapsed() / 1000.0;
    touches_.removeIf([now](const KeepModel::WeaveTouch& t) { return t.ended(now); });
    touches_.append({.at = at, .start = now, .strength = strength});
    gate();
}

void HallGround::hold(QPointF at)
{
    if (reduceMotion() || pref(keys_.responsiveness, QStringLiteral("gentle")) == QLatin1String("off")) { return; }
    if (!touchClock_.isValid()) { touchClock_.start(); }
    for (const KeepModel::WeaveTouch& t : touches_) {
        if (t.held && t.at == at) { return; }
    }
    release();   // a new disturbance where the drag reaches another cover
    touches_.append({.at = at, .start = touchClock_.elapsed() / 1000.0, .held = true});
    gate();
}

void HallGround::release()
{
    for (KeepModel::WeaveTouch& t : touches_) {
        if (t.held) { t.held = false; t.released = touchClock_.elapsed() / 1000.0; }
    }
}

QList<KeepWeave::Touch> HallGround::touches() const
{
    if (touches_.isEmpty() || !touchClock_.isValid()) { return {}; }
    const double now = touchClock_.elapsed() / 1000.0;
    touches_.removeIf([now](const KeepModel::WeaveTouch& t) { return t.ended(now); });
    const QString r = pref(keys_.responsiveness, QStringLiteral("gentle"));
    const double amplitude = reduceMotion() || r == QLatin1String("off") ? 0 : r == QLatin1String("lively") ? 11 : 5;
    QList<KeepWeave::Touch> out;
    if (amplitude == 0) { touches_.clear(); return out; }
    for (const KeepModel::WeaveTouch& t : touches_) { out.append({t.at, t.envelope(now) * t.strength * amplitude}); }
    return out;
}

// ---- Drawing ---------------------------------------------------------------------------------------------------------------

const QVariantList& HallGround::base(const QVariantMap& weave, int slot)
{
    Base& b = base_[slot];
    if (!b.weave.isSharedWith(weave) || b.size != viewport_->size()) {
        b = {weave, viewport_->size(), KeepWeave::restCrossings(weaveBridge_, weave, viewport_->size())};
    }
    return b.crossings;
}

void HallGround::paint(QPainter& g)
{
    const QSize size = viewport_->size();
    if (size.isEmpty()) { return; }
    if (!keys_.tree) {   // the Arcade's sky, beneath the rest
        // Painted means on screen: a window first shown may not have been when the Ground last looked.
        if (!arrivalDecided_) { QTimer::singleShot(0, this, &HallGround::gate); }
        if (sweeping_) {
            const double p = std::clamp(arrival_.isValid() ? arrival_.elapsed() / double(kSweepMs) : 1.0, 0.0, 1.0);
            if (p >= 1) {
                sweeping_ = false;
                refreshSky(clock(), true);
            } else {   // easing out, so it settles gently on now
                refreshSky(sweepFrom_.addMSecs(qint64(double(sweepFrom_.msecsTo(sweepTo_)) * (1 - std::pow(1 - p, 3)))), false);
            }
        }
        const ArcadeSky::Prominence prominence = ArcadeSky::prominence(pref(KeepSettings::kArcadeSkyProminence, QStringLiteral("normal")));
        const bool lines = keep_ != nullptr && keep_->preference(QString::fromLatin1(KeepSettings::kArcadeSkyConstellations)).toBool();
        const std::optional<double> twinkle = twinkles() ? std::optional(now()) : std::nullopt;
        g.save();
        if (skyFading()) {
            ArcadeSky::draw(g, previousSky_, ArcadeSky::Light::from(previousSky_), prominence, lines, twinkle, size);
            g.setOpacity(smooth(skyFade_.elapsed() / double(kSkyFadeMs)));
        } else {
            previousSky_.clear();
        }
        if (!sky_.isEmpty()) { ArcadeSky::draw(g, sky_, skyLight_, prominence, lines, twinkle, size); }
        g.restore();
    }
    // The Arcade's Weave takes its palette from the sky, and its tint (≤ 10 %), as the Mac's (SP-275 Q5).
    const bool dark = !keys_.tree && !sky_.isEmpty() ? light_.skyDark : viewport_->palette().color(QPalette::Window).lightness() < 128;
    const QColor tint = keys_.tree ? QColor(Qt::white) : light_.weave;
    const double opacity = HallTree::prominenceOpacity(pref(KeepSettings::kHallProminence, QStringLiteral("normal")));
    const qreal dpr = viewport_->devicePixelRatioF();
    // The tree is drawn once and kept until its season, size, style, detail, theme or tab changes (Q1).
    const QString key = QStringLiteral("%1|%2|%3,%4,%5,%6,%7,%8|%9x%10@%11|%12|%13|%14")
                            .arg(tree_.penNameID, tree_.detail).arg(season_.position).arg(season_.bud).arg(season_.leafOut)
                            .arg(season_.blossom).arg(season_.turn).arg(season_.fall).arg(size.width()).arg(size.height())
                            .arg(dpr).arg(opacity).arg(dark ? 1 : 0)
                            .arg(motion_ ? motion_->fallen().size() * 100000 + motion_->shed().size() : 0);   // without what fell
    if (key != pixmapKey_) {
        pixmapKey_ = key;
        pixmap_ = {};
        if (!tree_.isEmpty()) {
            QPixmap p((QSizeF(size) * dpr).toSize());
            p.setDevicePixelRatio(dpr);
            p.fill(Qt::transparent);
            QPainter pp(&p);
            HallTree::draw(pp, tree_, season_, opacity, dark, size, motion_.get());
            pp.end();
            pixmap_ = p;
        }
    }
    g.save();
    if (fading()) {
        const double q = smooth(fade_.elapsed() / (fadeSeconds_ * 1000));
        if (!previous_.isNull()) { g.setOpacity(1 - q); g.drawPixmap(0, 0, previous_); }
        if (!pixmap_.isNull()) { g.setOpacity(q); g.drawPixmap(0, 0, pixmap_); }
    } else if (treeLive_ && motion_) {
        previous_ = {};
        QElapsedTimer cost;
        cost.start();
        HallTree::draw(g, tree_, season_, opacity, dark, size, motion_.get(), now());   // in motion: drawn each frame (Q3)
        motion_->record(cost.nsecsElapsed() / 1e9);
    } else {
        previous_ = {};
        if (!pixmap_.isNull()) { g.drawPixmap(0, 0, pixmap_); }
    }
    g.restore();

    if (weave_.isEmpty() && previousWeave_.isEmpty()) { return; }
    g.setRenderHint(QPainter::Antialiasing);
    const double t = KeepGround::clockNow(), activity = weaveActivity();
    if (recomposing()) {
        const double q = smooth(weaveChanged_.elapsed() / double(KeepModel::kGroundRecomposeMs));
        KeepWeave::draw(g, weaveBridge_, previousWeave_, base(previousWeave_, 1), t, activity, dark, size, 1 - q, 1, 1, {}, reach, tint);
        if (!weave_.isEmpty()) { KeepWeave::draw(g, weaveBridge_, weave_, base(weave_, 0), t, activity, dark, size, q, 1, 1, {}, reach, tint); }
    } else {
        previousWeave_.clear();
        if (!weave_.isEmpty()) {
            double drawn = 1, bloom = 1;
            if (arriving()) {   // the Keep's timing (SP-253 R2-Q2): traced from 0.4 to 1.6 s, the nodes bloomed by 2.0 s
                const double ms = arrival_.elapsed();
                drawn = std::clamp((ms - KeepModel::kWeaveDrawStartMs) / double(KeepModel::kGroundDrawMs - KeepModel::kWeaveDrawStartMs), 0.0, 1.0);
                bloom = std::clamp((ms - KeepModel::kGroundDrawMs) / double(KeepModel::kAwakeningMs - KeepModel::kGroundDrawMs), 0.0, 1.0);
            }
            KeepWeave::draw(g, weaveBridge_, weave_, base(weave_, 0), t, activity, dark, size, 1, drawn, bloom, touches(), reach, tint);
        }
    }
}

// ---- The Arcade's sky (SP-291, T-0888) -----------------------------------------------------------------------------------

bool HallGround::still() const
{
    return reduceMotion() || (keep_ != nullptr && keep_->preference(QString::fromLatin1(keys_.rest)).toBool());
}

bool HallGround::twinkles() const { return !keys_.tree && !still() && !sky_.isEmpty() && ArcadeSky::starAlpha(sky_) > 0; }

bool HallGround::skyFading() const { return !previousSky_.isEmpty() && skyFade_.isValid() && skyFade_.elapsed() < kSkyFadeMs; }

QString HallGround::skyDescription() const
{
    return sky_.value(QStringLiteral("scene")).toMap().value(QStringLiteral("description")).toString();
}

// The sky at `at`, from the core with the device's settings (the Mac's `ArcadeModel.showSky`). `newGeneration`: a change
// crossfades, unless Rest or Reduce Motion; the rise moves one sky instead. The stone keeps its light until the rise ends.
void HallGround::refreshSky(const QDateTime& at, bool newGeneration)
{
    if (keys_.tree) { return; }
    const auto strength = [this](const char* key, double high) {
        const QString s = pref(key, QStringLiteral("normal"));
        return s == QLatin1String("off") ? 0.0 : s == QLatin1String("low") ? 0.5 : s == QLatin1String("high") ? high : 1.0;
    };
    QVariantMap input{{QStringLiteral("instant"), at.toUTC().toString(Qt::ISODate)},
                      {QStringLiteral("stars"), true},
                      {QStringLiteral("constellations"),
                       keep_ != nullptr && keep_->preference(QString::fromLatin1(KeepSettings::kArcadeSkyConstellations)).toBool()},
                      {QStringLiteral("scene"), QVariantMap{{QStringLiteral("illumination"), strength(KeepSettings::kArcadeSkyIllumination, 1.25)},
                                                            {QStringLiteral("shadow"), strength(KeepSettings::kArcadeSkyShadow, 1.5)}}}};
    const QJsonObject ref = QJsonDocument::fromJson(pref(KeepSettings::kArcadeSkyReference, {}).toUtf8()).object();
    if (!ref.isEmpty()) { input.insert(QStringLiteral("reference"), ref.toVariantMap()); }   // none: the simplified sky
    const QVariantMap next = weaveBridge_.arcadeSky(input);
    if (!next.contains(QStringLiteral("scene"))) { return; }   // refused: what is shown stays
    const ArcadeSky::Light light = ArcadeSky::Light::from(next);
    if (next == sky_ && light == skyLight_ && (sweeping_ || light == light_)) { return; }
    if (newGeneration && !sky_.isEmpty() && !still()) {
        previousSky_ = sky_;
        skyFade_.start();
    }
    sky_ = next;
    skyLight_ = light;
    if (!sweeping_) { light_ = light; }
    viewport_->update();
    emit skyChanged();
    if (newGeneration) { gate(); }   // a crossfade wants frames
}

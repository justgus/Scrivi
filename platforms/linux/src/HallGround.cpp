#include "HallGround.hpp"

#include "AsyncCall.hpp"
#include "KeepGround.hpp"
#include "KeepSettings.hpp"

#include <QApplication>
#include <QEvent>
#include <QGuiApplication>
#include <QPainter>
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
const QString kUncredited = QStringLiteral("uncredited");

double smooth(double p) { p = std::clamp(p, 0.0, 1.0); return p * p * (3 - 2 * p); }
} // namespace

HallGround::HallGround(QWidget* viewport) : QObject(viewport), viewport_(viewport)
{
    viewport_->installEventFilter(this);
    frames_.setInterval(KeepModel::kGroundFrameMs);
    connect(&frames_, &QTimer::timeout, this, [this] {
        viewport_->update();
        gate();   // a fade, a recomposition or a touch ends by itself
    });
    gustTimer_.setSingleShot(true);
    connect(&gustTimer_, &QTimer::timeout, this, &HallGround::gate);   // the next gust: frames again
    seasonTimer_.setInterval(kSeasonMs);
    connect(&seasonTimer_, &QTimer::timeout, this, &HallGround::fetch);
    connect(qGuiApp, &QGuiApplication::applicationStateChanged, this, &HallGround::gate);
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

void HallGround::forgetArrival() { arrivalPlayed = false; }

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
                           + pref(KeepSettings::kHallWeaveDensity, QStringLiteral("normal")) + u'|'
                           + pref(KeepSettings::kHallHemisphere, QStringLiteral("northern"));
    if (inputs != seasonKey_) {
        const bool first = seasonKey_.isEmpty();
        seasonKey_ = inputs;
        if (!first) { fetch(); }
    }
    configureMotion();
    if (reduceMotion() && arrival_.isValid()) { endArrival(); }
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
    const QString density = pref(KeepSettings::kHallWeaveDensity, QStringLiteral("normal"));
    const QString hemisphere = pref(KeepSettings::kHallHemisphere, QStringLiteral("northern"));
    const QString stamp = localStamp(clock());
    const QString tomorrowStamp = localStamp(clock().addDays(1));   // Q4: a leaf out today and gone tomorrow is loose
    const QString tab = tab_;
    const bool credited = !tab.isEmpty() && tab != kUncredited;   // Q4: no tree for Uncredited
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
    if (reduceMotion() || (keep_ != nullptr && keep_->preference(QString::fromLatin1(KeepSettings::kHallRest)).toBool())) { return 0; }
    return KeepGround::activityScale(pref(KeepSettings::kHallWeaveActivity, QStringLiteral("calm")));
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
    const bool rest = keep_ != nullptr && keep_->preference(QString::fromLatin1(KeepSettings::kHallRest)).toBool();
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
    if (!arrivalPlayed && !weave_.isEmpty()) {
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
    if (arrival_.isValid() && !arriving()) { endArrival(); }
    const bool tree = s && (treeMoving() || arriving());
    const bool moves = (!weave_.isEmpty() && weaveActivity() > 0) || fading() || recomposing() || !touches().isEmpty() || tree;
    const int interval = tree ? kMotionMs : KeepModel::kGroundFrameMs;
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
    if (reduceMotion() || pref(KeepSettings::kHallWeaveResponsiveness, QStringLiteral("gentle")) == QLatin1String("off")) { return; }
    if (!touchClock_.isValid()) { touchClock_.start(); }
    const double now = touchClock_.elapsed() / 1000.0;
    touches_.removeIf([now](const KeepModel::WeaveTouch& t) { return t.ended(now); });
    touches_.append({.at = at, .start = now, .strength = strength});
    gate();
}

void HallGround::hold(QPointF at)
{
    if (reduceMotion() || pref(KeepSettings::kHallWeaveResponsiveness, QStringLiteral("gentle")) == QLatin1String("off")) { return; }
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
    const QString r = pref(KeepSettings::kHallWeaveResponsiveness, QStringLiteral("gentle"));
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
    const bool dark = viewport_->palette().color(QPalette::Window).lightness() < 128;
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
        KeepWeave::draw(g, weaveBridge_, previousWeave_, base(previousWeave_, 1), t, activity, dark, size, 1 - q);
        if (!weave_.isEmpty()) { KeepWeave::draw(g, weaveBridge_, weave_, base(weave_, 0), t, activity, dark, size, q); }
    } else {
        previousWeave_.clear();
        if (!weave_.isEmpty()) {
            double drawn = 1, bloom = 1;
            if (arriving()) {   // the Keep's timing (SP-253 R2-Q2): traced from 0.4 to 1.6 s, the nodes bloomed by 2.0 s
                const double ms = arrival_.elapsed();
                drawn = std::clamp((ms - KeepModel::kWeaveDrawStartMs) / double(KeepModel::kGroundDrawMs - KeepModel::kWeaveDrawStartMs), 0.0, 1.0);
                bloom = std::clamp((ms - KeepModel::kGroundDrawMs) / double(KeepModel::kAwakeningMs - KeepModel::kGroundDrawMs), 0.0, 1.0);
            }
            KeepWeave::draw(g, weaveBridge_, weave_, base(weave_, 0), t, activity, dark, size, 1, drawn, bloom, touches(), reach);
        }
    }
}

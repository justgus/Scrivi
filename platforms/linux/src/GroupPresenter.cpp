#include "GroupPresenter.hpp"

#include "ScriviBridge.hpp"

#include <QEasingCurve>
#include <QTimer>
#include <QVariantAnimation>

#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
// TU-20: the ring's drawing, as the Mac's `GroupTuning` (GroupPresenter.swift).
constexpr int kSlots = 4;                                  // covers drawn each side of the front (nine in all)
constexpr double kSlotAngle = std::numbers::pi / 5;        // between two covers on the ring
constexpr double kLift = 0.10;                             // the back rises by this share of the cover height
constexpr double kBackScale = 0.55, kBackOpacity = 0.40;   // the smallest and dimmest a cover at the back is drawn

QVariantList numbers(const QList<double>& v)
{
    QVariantList out;
    for (double d : v) { out.append(d); }
    return out;
}
}  // namespace

GroupPresenter::GroupPresenter(QObject* parent)
    : QObject(parent)
    , blendAnim_(new QVariantAnimation(this))
    , turnAnim_(new QVariantAnimation(this))
    , quiet_(new QTimer(this))
{
    blendAnim_->setDuration(350);   // the Mac's .easeInOut(duration: 0.35)
    blendAnim_->setEasingCurve(QEasingCurve::InOutQuad);
    connect(blendAnim_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { blend_ = v.toDouble(); emit changed(); });
    turnAnim_->setDuration(400);    // the Mac's .spring(duration: 0.4)
    turnAnim_->setEasingCurve(QEasingCurve::OutCubic);
    connect(turnAnim_, &QVariantAnimation::valueChanged, this, [this](const QVariant& v) { rotation_ = v.toDouble(); emit changed(); });
    quiet_->setSingleShot(true);
    quiet_->setInterval(160);       // a sideways scroll has stopped: settle (the Mac's ScrollWheelTurner)
    connect(quiet_, &QTimer::timeout, this, [this] { settle(std::round(rotation_), true); });
}

void GroupPresenter::setGroup(const QStringList& ids, const QList<double>& widths, double coverHeight, double gap, double maxWidth,
                              const QString& featured)
{
    const bool same = ids == ids_ && widths == widths_ && coverHeight == coverHeight_ && gap == gap_ && maxWidth == maxWidth_;
    const bool membersChanged = ids != ids_;
    ids_ = ids;
    widths_ = widths;
    coverHeight_ = coverHeight;
    gap_ = gap;
    maxWidth_ = maxWidth;
    if (!same) {
        ringAt_ = -1e9;
        const QVariantMap g = ScriviBridge().groupGeometry({{"widths", numbers(widths)}, {"gap", gap}, {"maxWidth", maxWidth}});
        width_ = g.value(QStringLiteral("width")).toDouble();
        radius_ = g.value(QStringLiteral("radius")).toDouble();
        fromLine_ = g.value(QStringLiteral("carouselFromLine")).toBool();
        fromCarousel_ = g.value(QStringLiteral("carouselFromCarousel")).toBool();
        lineXs_.clear();
        for (const QVariant& x : g.value(QStringLiteral("lineXs")).toList()) { lineXs_.append(x.toDouble()); }
        if (lineXs_.size() != ids.size()) { lineXs_ = QList<double>(ids.size(), 0.0); }   // the core refused: nothing better
    }
    if (!placed_) {   // the first showing: as it is, unanimated
        placed_ = true;
        carousel_ = fromLine_;
        blend_ = carousel_ ? 1 : 0;
        featured_ = featured;
        rotation_ = std::max<qsizetype>(0, ids.indexOf(featured));
        emit modeChanged(carousel_);
        return;
    }
    const bool now = carousel_ ? fromCarousel_ : fromLine_;   // Q4: with hysteresis
    if (now != carousel_) {
        carousel_ = now;
        blendAnim_->stop();
        if (still()) {
            blend_ = now ? 1 : 0;
        } else {
            blendAnim_->setStartValue(blend_);
            blendAnim_->setEndValue(now ? 1.0 : 0.0);
            blendAnim_->start();
        }
        emit modeChanged(now);
    }
    if (featured != featured_ || membersChanged) {
        featured_ = featured;
        follow(featured);
    }
    emit changed();
}

GroupPresenter::Ring GroupPresenter::ring(double rotation) const
{
    if (rotation == ringAt_) { return ringCache_; }
    Ring r;
    r.offsets = QList<double>(ids_.size(), 0.0);
    if (!ids_.isEmpty()) {
        const QVariantMap g = ScriviBridge().groupGeometry(
            {{"widths", numbers(QList<double>(ids_.size(), 0.0))}, {"gap", 0}, {"maxWidth", 0}, {"rotation", rotation}});
        r.front = g.value(QStringLiteral("front")).toInt();
        const QVariantList o = g.value(QStringLiteral("offsets")).toList();
        for (int i = 0; i < std::min(o.size(), r.offsets.size()); ++i) { r.offsets[i] = o.at(i).toDouble(); }
    }
    ringAt_ = rotation;
    ringCache_ = r;
    return r;
}

int GroupPresenter::frontIndex() const { return ring(rotation_).front; }

QString GroupPresenter::front() const { return carousel_ && !ids_.isEmpty() ? ids_.value(frontIndex()) : QString(); }

QList<GroupPresenter::Cover> GroupPresenter::covers() const
{
    QList<Cover> out;
    const Ring r = ring(rotation_);
    const double t = blend_;
    for (int i = 0; i < ids_.size(); ++i) {
        // The Mac's `GroupRing`: a line (blend 0) or the ring (blend 1), and every frame between.
        const double w = widths_.value(i), h = coverHeight_;
        const double k = r.offsets.value(i);
        const double sine = std::sin(k * kSlotAngle), depth = std::cos(k * kSlotAngle);
        const double near = (1 + depth) / 2;   // 1 at the front, 0 at the back
        const double beyond = std::max(0.0, std::abs(k) - kSlots);
        const double shown = std::max(0.0, 1 - beyond * 2);   // fades past the ninth
        const double ringX = width_ / 2 + radius_ * sine - w / 2;
        const double x = lineXs_.value(i) + (ringX - lineXs_.value(i)) * t;
        const double y = -kLift * h * (1 - near) * t;
        const double scale = 1 - (1 - (kBackScale + (1 - kBackScale) * near)) * t;
        Cover c;
        c.id = ids_.at(i);
        c.opacity = 1 - (1 - (kBackOpacity + (1 - kBackOpacity) * near) * shown) * t;
        c.front = !carousel_ || i == r.front;
        c.z = carousel_ ? depth : -i;   // a line: the first in front (the Mac's zIndex)
        const QPointF centre(x + w / 2, y + h / 2);
        c.rect = QRectF(centre.x() - w * scale / 2, centre.y() - h * scale / 2, w * scale, h * scale);
        c.hittable = c.opacity > 0.05;
        out.append(c);
    }
    return out;
}

QList<GroupPresenter::Cover> GroupPresenter::drawOrder() const
{
    QList<Cover> c = covers();
    std::stable_sort(c.begin(), c.end(), [](const Cover& a, const Cover& b) { return a.z < b.z; });
    return c;
}

QString GroupPresenter::coverAt(QPointF p) const
{
    const QList<Cover> c = drawOrder();
    for (auto it = c.crbegin(); it != c.crend(); ++it) {
        if (it->hittable && it->rect.contains(p)) { return it->id; }
    }
    return {};
}

double GroupPresenter::pitch() const   // one cover's turn on screen (Q6: one cover per cover-width moved)
{
    const double widest = widths_.isEmpty() ? coverHeight_ * 0.66 : *std::max_element(widths_.begin(), widths_.end());
    return std::max(24.0, widest * 0.8);
}

void GroupPresenter::animateRotation(double target)
{
    turnAnim_->stop();
    if (still()) {
        rotation_ = target;
        emit changed();
        return;
    }
    turnAnim_->setStartValue(rotation_);
    turnAnim_->setEndValue(target);
    turnAnim_->start();
}

QString GroupPresenter::settle(double target, bool say)
{
    if (ids_.isEmpty()) { return {}; }
    animateRotation(target);
    const QString f = ids_.value(ring(target).front);
    if (say && f != (featured_.isEmpty() ? ids_.first() : featured_)) {
        featured_ = f;
        emit featured(f);
    }
    return f;
}

void GroupPresenter::follow(const QString& id)
{
    if (dragging_ || ids_.isEmpty()) { return; }
    const int i = std::max<qsizetype>(0, ids_.indexOf(id));
    if (i == frontIndex()) { return; }
    const double from = std::round(rotation_);
    animateRotation(from + ring(from).offsets.value(i));
}

QString GroupPresenter::turnBy(int n) { return settle(std::round(rotation_) + n, true); }

QString GroupPresenter::turnTo(const QString& id)   // a back cover clicked comes round the short way
{
    const int i = int(ids_.indexOf(id));
    if (i < 0) { return {}; }
    return settle(rotation_ + ring(rotation_).offsets.value(i), true);
}

void GroupPresenter::beginDrag()
{
    turnAnim_->stop();
    dragging_ = true;
    dragStart_ = rotation_;
}

void GroupPresenter::dragBy(double dx)
{
    if (!dragging_) { return; }
    rotation_ = dragStart_ - dx / pitch();
    emit changed();
}

void GroupPresenter::endDrag()
{
    if (!dragging_) { return; }
    dragging_ = false;
    settle(std::round(rotation_), true);
}

void GroupPresenter::wheel(double dx)
{
    turnAnim_->stop();
    rotation_ -= dx / pitch();
    emit changed();
    quiet_->start();
}

bool GroupPresenter::isTurning() const
{
    return dragging_ || quiet_->isActive() || turnAnim_->state() == QAbstractAnimation::Running ||
           blendAnim_->state() == QAbstractAnimation::Running;
}

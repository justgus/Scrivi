#pragma once

#include <QList>
#include <QObject>
#include <QRectF>
#include <QStringList>
#include <QVariantMap>

#include <functional>

class QTimer;
class QVariantAnimation;

// EP-069 S3 (SP-286, T-0869) — the Group presenter on Linux: the Mac's `GroupPresenter` (GroupPresenter.swift) for a host that
// paints (the Arcade's arches) or wraps it in a widget (the Hall's band, T-0870). Q3: an object, not a widget — it places one
// Group's covers and turns them; the host draws each cover where it says and forwards its mouse, wheel and keys.
// A Group's covers side by side while they fit, overlapping past that (the first in front), and past the onset a radial
// carousel: upright covers on a ring seen slightly from above, the front at full size, at most nine drawn (SP-269 Q2–Q4).
// WHERE they go — the line, the overlap, when it is a carousel, which cover is in front and each one's place round the ring — is
// the core's (`scrivi_group_geometry`, SP-286 Q1), as on the Mac; the ring's drawing below is the Mac's `GroupRing`.
class GroupPresenter : public QObject
{
    Q_OBJECT

public:
    explicit GroupPresenter(QObject* parent = nullptr);

    std::function<bool()> reduceMotion;   // the host's: every turn and the change of mode a cut (Q4)

    // The Group in the host's order, each cover's width at `coverHeight`, the gap between them, the most width it may use, and
    // the host's front (empty: the first). A change of covers, sizes or width asks the core again; a change of mode animates.
    void setGroup(const QStringList& ids, const QList<double>& widths, double coverHeight, double gap, double maxWidth,
                  const QString& featured);
    [[nodiscard]] double width() const { return width_; }
    [[nodiscard]] double coverHeight() const { return coverHeight_; }
    [[nodiscard]] bool isCarousel() const { return carousel_; }
    [[nodiscard]] QStringList ids() const { return ids_; }
    [[nodiscard]] int frontIndex() const;
    [[nodiscard]] QString front() const;   // the front's ID while a carousel; empty in a line

    struct Cover {
        QString id;
        QRectF rect;            // drawn here, relative to the presenter's top-left (may rise above it on the ring)
        double opacity = 1;
        double z = 0;           // higher is nearer
        bool front = true;      // the front, or any cover in a line: the host's own clicks, menus and drags
        bool hittable = true;
    };
    [[nodiscard]] QList<Cover> covers() const;      // in the host's order
    [[nodiscard]] QList<Cover> drawOrder() const;   // back to front
    [[nodiscard]] QString coverAt(QPointF p) const; // the nearest hittable cover under `p`, or empty

    // Turning (Q4). A turn the writer makes settles on a cover and says so (`featured`); `follow` turns to the host's front and
    // says nothing (Find…, an Undo, a drop).
    void follow(const QString& id);
    QString turnBy(int n);              // each returns the front it settles on
    QString turnTo(const QString& id);
    void beginDrag();
    void dragBy(double dx);   // pixels from where the drag began
    void endDrag();
    void wheel(double dx);    // a sideways scroll: turns, and settles once it stops
    [[nodiscard]] bool isTurning() const;

signals:
    void changed();                       // repaint
    void featured(const QString& id);     // a turn the writer made settled on a new front: the host keeps it (Q5)
    void modeChanged(bool carousel);

private:
    struct Ring { int front = 0; QList<double> offsets; };
    [[nodiscard]] Ring ring(double rotation) const;
    QString settle(double target, bool say);
    void animateRotation(double target);
    [[nodiscard]] double pitch() const;
    [[nodiscard]] bool still() const { return reduceMotion && reduceMotion(); }

    QStringList ids_;
    QList<double> widths_, lineXs_;
    double coverHeight_ = 0, gap_ = 0, maxWidth_ = 0, width_ = 0, radius_ = 0;
    bool fromLine_ = false, fromCarousel_ = false;
    bool carousel_ = false, placed_ = false;
    double blend_ = 0, rotation_ = 0, dragStart_ = 0;
    bool dragging_ = false;
    QString featured_;
    mutable double ringAt_ = -1e9;
    mutable Ring ringCache_;
    QVariantAnimation* blendAnim_ = nullptr;
    QVariantAnimation* turnAnim_ = nullptr;
    QTimer* quiet_ = nullptr;
};

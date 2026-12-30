#pragma once

#include <QDateTime>
#include <QPointF>
#include <QPainter>
#include <QTimer>
#include <QWidget>

#include <optional>

#include "KeepModel.hpp"
#include "KeptPictures.hpp"
#include "ScriviBridge.hpp"

// KeepSurface — the Keep, painted (EP-066 Q1): the core's 1600 × 1000 logical surface fitted to the widget (finite, never
// scrolling — K01), each work's Folio drawn from its construction with its writing inside (SP-247), hit-tested here.
// The Linux counterpart of the Mac's `KeepSurface` / `WorkCard` / `FolioShape` (KeepView.swift); the same numbers.
//
// Every gesture has a command (L13): Tab / Shift+Tab / arrows choose a Folio, Return opens it, the Menu key or Shift+F10
// opens its menu. Each Folio is a child of this widget to AT-SPI (KeepSurfaceAccessible), named by its title.
class KeepShelf;

class KeepSurface : public QWidget
{
    Q_OBJECT

public:
    explicit KeepSurface(KeepModel* model, QWidget* parent = nullptr);

    // Logical units → pixels, and where the surface sits in the widget.
    [[nodiscard]] double scale() const;
    [[nodiscard]] QPointF origin() const;
    // A work's Folio on screen (its whole extent, volumes behind included).
    [[nodiscard]] QRectF rectOf(const KeepModel::Work& work) const;
    // The front-most work under a widget point, or empty.
    [[nodiscard]] QString workAt(const QPointF& p) const;
    [[nodiscard]] KeepModel* model() const { return model_; }
    // The name AT-SPI and the menu use for a work.
    [[nodiscard]] QString nameOf(const QString& projectID) const;
    // SP-258 Q9: the Ground draws (20 fps) only while the Keep is seen and something on it moves.
    [[nodiscard]] bool groundRunning() const { return groundTimer_.isActive(); }

    void showMenuFor(const QString& projectID, const QPoint& globalPos);
    // Adjust Size… (SP-255 Q6): a slider beside the Folio, live; one entry on Done, Cancel restores.
    void adjustSize(const QString& projectID);
    void changeBar(const QString& projectID);   // also the Shelf's (a shelved work's menu)
    // SP-256: the Shelf over this surface's edge — a Folio dragged onto it goes onto the Shelf (Q2).
    void setShelf(KeepShelf* shelf) { shelf_ = shelf; }
    // SP-311 (T-0969): this Folio is not drawn until it arrives; empty: every one is.
    void withhold(const QString& projectID) { withheld_ = projectID; }
    // One work's Folio, `shift` from its place on the Keep.
    void paintWork(QPainter& g, KeepModel::Work w, QPointF shift) const;
    // SP-304: the Folio itself, without its writing — the Trunk draws the same one at a place of its own. `r`: its whole extent;
    // `k`: pixels per logical unit.
    static void paintFolio(QPainter& g, const KeepModel& model, const KeepModel::Work& w, const QRectF& r, double k, bool selected,
                           const QPalette& palette);
    // I-0433: all that paintFolio reads, for KeptPictures; empty while its artwork is being drawn in, as it then changes each frame.
    [[nodiscard]] static QVariantList folioLooks(const KeepModel& model, const KeepModel::Work& w, double k, bool selected, const QPalette& palette);
    [[nodiscard]] static QRectF folioExtent(const KeepModel::Work& w, const QRectF& r, double k);   // a suggestion's ghost and the shadow too
    [[nodiscard]] int drawnAfresh() const { return pictures_.drawn(); }   // for the tests
    static void paintBackdrop(QPainter& g, const QRect& rect, bool dark);   // the Landing's warm grey
    [[nodiscard]] static QColor backdropAt(double f, bool dark);                 // its colour that far down, 0…1
    // The gestures' commands, by name — the menu's, the keys' and AT-SPI's (SP-255 Q4). False: not offered for this work.
    bool perform(const QString& projectID, const QString& command);
    [[nodiscard]] QStringList commandsFor(const QString& projectID) const;

signals:
    void openRequested(const QString& projectID);
    void tellRequested(const QString& projectID);   // SP-276 Q5: Tell this Story…
    void setAsideRequested(const QString& projectID);   // SP-304 Q2: Set Aside… — the window asks
    // A right-click on the surface itself: the Keep's own commands there, as on the Mac (SP-246 Q8).
    void surfaceMenuRequested(const QPoint& globalPos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    bool event(QEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool focusNextPrevChild(bool next) override;
    void focusInEvent(QFocusEvent* event) override;

    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;

private:
    void updateGround();   // starts or stops the Ground's frames; plays the Awakening at the first sight
    QTimer groundTimer_;
    // SP-259 (T-0763): the Weave's crossings are the core's, asked each frame (pure, ~0.6 ms); those AT REST are kept per Weave
    // and size (Q2) — the current Weave's and, while it fades out, the previous one's.
    ScriviBridge weaveBridge_;
    struct WeaveBase { QVariantMap weave; QSize size; QVariantList crossings; };
    WeaveBase weaveBase_[2];
    [[nodiscard]] const QVariantList& weaveBase(const QVariantMap& weave, int slot);
    bool   watchingWindow_ = false;
    void step(int by);
    void announceFocus();

    KeepModel* model_;
    KeptPictures pictures_;
    KeepShelf* shelf_ = nullptr;
    // A Folio in hand is drawn above the Shelf, on its own layer in the window (the Mac: never under the Shelf).
    QWidget*   floating_ = nullptr;
    QString    dragged_, withheld_;
    void floatFolio(const QString& projectID);

    // A press on a Folio: a click (selects on release) or, past the drag distance, a drag (SP-255 AC2).
    QString pressID_;
    QPointF pressAt_;
    QPointF pressWork_;   // its top-left then, logical units
    bool    dragging_ = false;
    QString pinchID_;

    // SP-247 Q10 (the Mac's ShakeDetector): three direction reversals, on either axis, within 0.6 s; steps under 2 px ignored.
    struct Shake {
        std::optional<QPointF> last;
        int dx = 0, dy = 0;
        QList<qint64> turns;
        bool feed(QPointF p, qint64 ms);
    } shake_;
};

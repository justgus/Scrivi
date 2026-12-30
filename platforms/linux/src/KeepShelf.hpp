#pragma once

#include <QWidget>

#include <optional>

#include "KeepModel.hpp"

class KeepSurface;
class QLabel;
class QLineEdit;
class QToolButton;

// KeepShelf — the Keep's Shelf on Linux (EP-066 S3, SP-256; the Mac's finished `ShelfView` / `SpineView`, SP-249): a bookshelf
// of spines OVER the Keep's chosen edge (SP-249 Q9), never hidden — 4 across collapsed with the count, 10 across expanded with a
// title search and Arrange by…. Painted, hit-tested here; each spine an AT-SPI child.
//
// Drags (SP-256 Q2, in-window mouse tracking as the Keep's): a Folio dragged over the Shelf opens it and shows the gap where it
// will go (`dragOver`); a spine dragged out returns its work there, within the Shelf reorders.
class KeepShelf : public QWidget
{
    Q_OBJECT

public:
    KeepShelf(KeepModel* model, KeepSurface* surface, QWidget* parent);

    // The Mac's numbers: spines one width — 4 fill the collapsed Shelf, about 8 % of the window (72–140 px).
    static QSizeF spineSize(double windowWidth);
    static constexpr int kCollapsedColumns = 4, kExpandedColumns = 10;
    static constexpr double kPad = 6, kPlank = 3, kRowGap = 6, kHeader = 30;

    // Where it sits in its parent: over the chosen edge, below the destination menu.
    void place(const QRect& area);
    [[nodiscard]] int collapsedWidth() const;   // the edge it always takes
    // A Folio dragged from the Keep: over the Shelf (global point) → the slot it would land in, and the Shelf opens with a gap
    // there; off it → nothing, and a Shelf the drag opened closes. `endDrag` ends either.
    std::optional<int> dragOver(const QPoint& global);
    void endDrag();
    // A spine's rect in this widget (nullopt: not drawn now — beyond the collapsed rows).
    [[nodiscard]] std::optional<QRectF> spineRect(const QString& projectID) const;
    [[nodiscard]] QString titleOf(const QString& projectID) const;
    [[nodiscard]] QString selectedID() const { return selected_; }
    [[nodiscard]] QStringList visibleWorks() const;   // the spines drawn now, front first
    [[nodiscard]] KeepModel* model() const { return model_; }
    void showMenuFor(const QString& projectID, const QPoint& global);
    void select(const QString& projectID);
    void focusShelf();   // Ctrl+Shift+S (SP-256 Q6): open it, focus it, a spine chosen
    bool perform(const QString& projectID, const QString& command);   // AT-SPI's and the keys' commands
    [[nodiscard]] QStringList commandsFor(const QString& projectID) const;

signals:
    void openRequested(const QString& projectID);
    void setAsideRequested(const QString& projectID);   // SP-304 Q2
    void tellRequested(const QString& projectID);   // SP-276 Q5: Tell this Story…

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    struct Slot { QString id; QRectF rect; bool gap = false; };
    [[nodiscard]] QList<Slot> layoutSlots() const;
    [[nodiscard]] int columns() const;
    [[nodiscard]] std::optional<int> slotAt(const QPointF& local) const;
    [[nodiscard]] QString spineAt(const QPointF& local) const;
    void relayout();
    void announceFocus();
    void drawSpine(QPainter& g, const QString& id, const QRectF& r, double fade);

    KeepModel*   model_;
    KeepSurface* surface_;
    QRect        area_;
    QSizeF       spine_;
    QLineEdit*   search_;
    QToolButton* arrange_;
    QToolButton* chevron_;
    QLabel*      count_;
    QString      selected_;
    double       scroll_ = 0;              // expanded: how far down the spines are scrolled
    std::optional<int> dropAt_;            // a gap, where a dragged Folio would land
    bool         expandedByDrag_ = false;
    bool         arrangeDescending_ = false;
    // A spine pressed: a click, or — past the drag distance — a drag (out onto the Keep, or along the Shelf).
    QString      pressID_;
    QPointF      pressAt_;
    bool         dragging_ = false;
    QLabel*      ghost_ = nullptr;         // the dragged spine, following the pointer (a child of the window's page)
};

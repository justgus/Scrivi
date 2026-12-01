#pragma once

#include <QWidget>

#include "KeepModel.hpp"

// KeepSurface — the Keep, painted (EP-066 Q1): the core's 1600 × 1000 logical surface fitted to the widget (finite, never
// scrolling — K01), each work's Folio drawn from its construction with its writing inside (SP-247), hit-tested here.
// The Linux counterpart of the Mac's `KeepSurface` / `WorkCard` / `FolioShape` (KeepView.swift); the same numbers.
//
// Every gesture has a command (L13): Tab / Shift+Tab / arrows choose a Folio, Return opens it, the Menu key or Shift+F10
// opens its menu. Each Folio is a child of this widget to AT-SPI (KeepSurfaceAccessible), named by its title.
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

    void showMenuFor(const QString& projectID, const QPoint& globalPos);

signals:
    void openRequested(const QString& projectID);
    // A right-click on the surface itself: the Keep's own commands there, as on the Mac (SP-246 Q8).
    void surfaceMenuRequested(const QPoint& globalPos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    bool focusNextPrevChild(bool next) override;
    void focusInEvent(QFocusEvent* event) override;

private:
    void step(int by);
    void announceFocus();
    void changeBar(const QString& projectID);

    KeepModel* model_;
};

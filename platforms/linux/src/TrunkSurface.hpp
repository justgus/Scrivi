#pragma once

#include <QElapsedTimer>
#include <QRectF>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include <optional>

#include "KeepModel.hpp"

class QMenu;

// TrunkSurface — THE TRUNK on Linux, painted (EP-070 S1, SP-304, T-0941/T-0942): what rests there — works set aside, as their own
// Folios, and passages as cards — in rows over the polygon Ground, moved about and zoomed. The Mac's `Scriptorium` (TrunkView.swift)
// and the camera of `TrunkModel`; the same numbers.
//
// Every gesture has a command (Q5): arrows choose, the Menu key or Shift+F10 opens the menu, Ctrl + / − / 0 zoom, and Fit All, Focus
// Selection and Actual Size are in the destination menu. Each object is a child of this widget to AT-SPI, named as the Mac's.
class TrunkSurface : public QWidget
{
    Q_OBJECT

public:
    TrunkSurface(QString appSupportRoot, KeepModel* keep, QWidget* parent = nullptr);

    void load();   // the entries, off the UI thread; the works are the Keep's
    [[nodiscard]] bool isLoaded() const { return loaded_; }

    struct Object {
        enum class Kind { Folio, Fragment, Gathering };
        QString id;            // a projectID, or an entryID
        Kind    kind = Kind::Folio;
        QString title, date;   // the work's; its admission, ISO 8601
        QString text, place, mode;   // a passage's
        QRectF  frame;         // logical
    };
    // Rows packed left to right, newest admission first (Q4).
    [[nodiscard]] const QList<Object>& objects() const { return objects_; }
    [[nodiscard]] QString nameOf(const Object& o) const;          // AT-SPI's, as the Mac's
    [[nodiscard]] QString reasonFor(const Object& o) const;       // why a work is not available; empty when it is
    enum class Detail { Mark, Title, Full };
    [[nodiscard]] Detail detailOf(const Object& o) const;         // by its width on screen

    [[nodiscard]] QString selectedID() const { return selected_; }
    void select(const QString& id);   // brings it into view
    [[nodiscard]] QRectF rectOf(const Object& o) const;           // on screen
    [[nodiscard]] QString objectAt(const QPointF& p) const;

    // ---- The camera (Q5): the logical point at the view's centre; remembered on this device ---------------------------------
    struct Camera { double zoom = 1, x = 0, y = 0; };
    static constexpr double kMinZoom = 0.1, kMaxZoom = 4.0, kRowWidth = 1600, kGap = 32;
    [[nodiscard]] Camera camera() const { return camera_; }
    void zoomBy(double factor, std::optional<QPointF> about = std::nullopt);   // the point under `about` stays there
    void pan(QPointF pixels);
    void fitAll();
    void focusSelection();
    void actualSize();

    void addCommands(QMenu* menu, const QString& id);          // one object's
    void addDestinationCommands(QMenu* menu);                  // the chosen object's, and the camera's
    void showMenuFor(const QString& id, const QPoint& globalPos);

    // ---- The Ground (T-0941) ------------------------------------------------------------------------------------------------
    [[nodiscard]] bool groundRunning() const { return frames_.isActive(); }
    [[nodiscard]] QVariantMap ground() const { return ground_; }
    [[nodiscard]] std::optional<double> groundChange() const;   // how far the old has turned into the new

signals:
    void loaded();
    void errorRaised(const QString& message);
    void surfaceMenuRequested(const QPoint& globalPos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    bool event(QEvent* event) override;

private:
    [[nodiscard]] const Object* find(const QString& id) const;
    [[nodiscard]] QPointF origin() const;
    void arrange();
    void setCamera(Camera c);
    void saveCamera();
    void move(int key);
    void removeEntry(const QString& entryID);
    void announceFocus();
    void paintCard(QPainter& g, const Object& o, const QRectF& r) const;
    void paintLabel(QPainter& g, const Object& o, const QRectF& r) const;
    void updateGround();   // asks for the Ground of what rests here; starts or stops its frames
    [[nodiscard]] QString pref(const char* key, const QString& fallback) const;
    [[nodiscard]] bool still() const;

    QString       root_;
    KeepModel*    keep_;
    QList<Object> entries_;    // the passages, their frames not yet placed
    QList<Object> objects_;
    bool          loaded_ = false, loading_ = false, again_ = false;
    QString       selected_;
    Camera        camera_;
    QTimer        cameraSave_;
    QPointF       pressAt_;
    std::optional<Camera> panFrom_;
    QTimer        frames_;
    QVariantMap   ground_, previousGround_;
    QString       groundKey_;
    QElapsedTimer groundChanged_;
    bool          watchingWindow_ = false;
};

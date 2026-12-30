#pragma once

#include <QPainterPath>
#include <QPixmap>
#include <QSet>
#include <QTimer>
#include <QWidget>

#include <functional>
#include <optional>

#include "MosaicModel.hpp"

class QAbstractButton;
class QLabel;
class QListWidget;
class QMenu;
class QPlainTextEdit;
class Inscription;
class QToolButton;

// MosaicSurface — a MOSAIC on Linux (EP-070 S5, SP-309, T-0960, T-0962, T-0963): what the writer gathers, laid out freely, connected and
// ordered as she sees fit. The Mac's `MosaicSurface` (MosaicView.swift). ⛔ Only a note's words can be edited here.
//
// Every gesture has a command by name (AC8): the bar's, the bar at the foot's for what is chosen, and each tile's menu. Arrows choose a tile,
// Shift with them adds to the choice, Ctrl with them only looks and Space then chooses; Return opens; Delete removes; the Menu key has the rest.
// Tiles and connections are this widget's children to AT-SPI.
class MosaicSurface : public QWidget
{
    Q_OBJECT

public:
    MosaicSurface(MosaicModel* model, int top, QWidget* parent = nullptr);   // `top`: where the tabs above it end

    struct Placed { QString id; QRectF frame; int number = 0; qsizetype tile = 0; };   // logical; its place in the order, from 1; in the model's list
    [[nodiscard]] const QList<Placed>& placed() const { return placed_; }
    [[nodiscard]] QRectF rectOf(const QString& id) const;                    // on screen; a connection's: its name or dot
    [[nodiscard]] QString tileAt(const QPointF& p) const;                    // the topmost: later tiles lie above
    [[nodiscard]] QString linkAt(const QPointF& p) const;
    [[nodiscard]] QRectF handle() const;                                     // drawn from, to connect; null unless one tile is chosen
    [[nodiscard]] QString nameOf(const QString& id) const;                   // AT-SPI's
    [[nodiscard]] QString stateOf(const QString& id) const;                  // its number, or that it is not available

    [[nodiscard]] const QSet<QString>& selection() const { return selection_; }
    [[nodiscard]] QString current() const { return current_; }
    void select(const QSet<QString>& ids);
    [[nodiscard]] bool inOrder() const { return ordered_; }
    void setInOrder(bool on);

    // ---- The commands ----------------------------------------------------------------------------------------------------------
    void addNote();
    void open(const QString& id);                    // a note to type in; a passage or a work in the Spyglass; an object to look at; a connection to change
    void removeSelection();
    void connectSelection();
    void addSelectionToOrder();
    void showStates(bool on);
    // SP-310, in MosaicPanels.cpp:
    void review(const QString& id);                  // her words and the work's newer ones, side by side
    void addObject();
    void lookAtObject(const QString& id);
    void annotate(const QString& id);                // tags and To Dos
    void setTrunkWorks(std::function<QSet<QString>()> works) { trunkWorks_ = std::move(works); }
    [[nodiscard]] QRectF newerMark(const QString& id) const;   // on screen; null unless the tile says there are newer words
    // SP-311 (T-0969): Begin a Story's ceremony takes the Mosaic apart. Each tile seen, as it is drawn, and how far it drifts; where each ordered
    // passage leaves from, and its share of the words. `setBare`: draw everything but the tiles.
    struct Part { QPixmap drawn; QPointF at, drift; };
    struct Piece { QPointF from; double weight = 0; };
    [[nodiscard]] QList<Part> parts() const;
    [[nodiscard]] QList<Piece> pieces() const;
    void setBare(bool on) { bare_ = on; }
    void askRename();
    void askDelete();
    void fitAll();
    void focusSelection();
    void actualSize();
    void zoomBy(double factor, std::optional<QPointF> about = std::nullopt);
    void addCommands(QMenu* menu, const QString& id);
    void addDestinationCommands(QMenu* menu);
    void showMenuFor(const QString& id, const QPoint& globalPos);

    [[nodiscard]] QPlainTextEdit* editor() const { return words_; }
    [[nodiscard]] TrunkSurface::Camera camera() const { return camera_; }
    [[nodiscard]] QList<QRect> atFoot() const;   // what stands there now: the words, the chosen tiles' bar, what is said at the left
    [[nodiscard]] TrunkGroundLayer* ground() const { return ground_; }
    [[nodiscard]] QRectF view() const;               // what the bar and the earlier states leave clear

signals:
    void beginRequested();   // SP-311: Begin a Story…
    void footChanged();
    void errorRaised(const QString& message);
    void surfaceMenuRequested(const QPoint& globalPos);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void mouseMoveEvent(QMouseEvent* event) override;
    void mouseReleaseEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;
    void wheelEvent(QWheelEvent* event) override;
    void keyPressEvent(QKeyEvent* event) override;
    void contextMenuEvent(QContextMenuEvent* event) override;
    void focusInEvent(QFocusEvent* event) override;
    void showEvent(QShowEvent* event) override;
    void hideEvent(QHideEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;
    bool event(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    enum class Doing { Nothing, Pressed, Moving, Panning, Pulling };

    void buildBars();
    void buildStates();
    void modelChanged();
    void place();
    void placeOverlays();
    void readStates();
    void stop();                                     // a drag ended, or given up
    void drop(const QString& id, const QPointF& at);
    void step(int key, Qt::KeyboardModifiers m);
    void editLink(const QString& id);
    void look(const MosaicModel::Tile& t);
    void look(const QVariantMap& from);   // where a passage came from
    void look(const KeepModel::Work& w, const QVariantMap& from);
    void addTile(const QVariantMap& tile, const QSizeF& size, std::function<void(const QString&)> made = {});   // to the middle of the view, and chosen
    struct Foot { QRectF notes, mark; QString notesSay, markSays; bool newer = false; double height = 0; };     // in the tile, unscaled
    [[nodiscard]] Foot footOf(const MosaicModel::Tile& t, const QSizeF& size) const;
    [[nodiscard]] QStringList passagesOf(const QStringList& ids, bool following) const;
    void announceFocus();
    void setCamera(TrunkSurface::Camera c);
    void saveCamera();
    void firstLook();
    void intoView(const QString& id);
    void fit(const QList<QRectF>& frames, double fill, double atMost);
    [[nodiscard]] QPointF origin() const;
    [[nodiscard]] QRectF onScreen(const QRectF& logical) const;
    [[nodiscard]] double orderWidth() const;
    [[nodiscard]] QStringList chosen() const;        // the selection, in the Mosaic's own order
    [[nodiscard]] bool available(const MosaicModel::Tile& t) const;
    void paintTile(QPainter& g, const MosaicModel::Tile& t, const Placed& p, const QRectF& r) const;
    void paintLines(QPainter& g) const;

    MosaicModel*           model_;
    int                    top_;
    QString                shown_;                   // the Mosaic `placed_` is of
    QList<Placed>          placed_;
    bool                   ordered_ = false, several_ = false;
    QSet<QString>          selection_;
    QString                current_;
    TrunkSurface::Camera   camera_;
    bool                   looked_ = false;          // this arrangement has a camera of its own
    QString                statesOf_;                // the state the list at the right was read at
    QTimer                 cameraSave_, lookingSoon_;
    std::function<QSet<QString>()> trunkWorks_;
    TrunkGroundLayer*      ground_;

    Doing                  doing_ = Doing::Nothing;
    QPointF                pressAt_, now_;
    QString                pressed_;
    bool                   bare_ = false;
    bool                   alone_ = false;           // a click on one of several chosen: on release it is the only one
    QSet<QString>          moving_;
    TrunkSurface::Camera   panFrom_;

    mutable KeptPictures   pictures_;   // only a cache: painting changes nothing else
    QWidget*               bar_ = nullptr;
    QWidget*               foot_ = nullptr;
    QWidget*               note_ = nullptr;
    Inscription*           begin_ = nullptr;
    int                    footRoom_ = 120;   // Begin a Story, and why not
    QWidget*               panel_ = nullptr;
    QPlainTextEdit*        words_ = nullptr;
    QListWidget*           states_ = nullptr;
    QToolButton*           undo_ = nullptr;
    QToolButton*           redo_ = nullptr;
    QToolButton*           statesButton_ = nullptr;
    QToolButton*           free_ = nullptr;
    QToolButton*           inOrder_ = nullptr;
    QToolButton*           severalButton_ = nullptr;
    QToolButton*           connect_ = nullptr;
    QToolButton*           toOrder_ = nullptr;
    QToolButton*           follow_ = nullptr;
    QToolButton*           review_ = nullptr;
    QToolButton*           annotate_ = nullptr;
    QToolButton*           lookAt_ = nullptr;
    QLabel*                count_ = nullptr;
    QLabel*                looking_ = nullptr;
};

#pragma once

#include <QHash>
#include <QRectF>
#include <QSet>
#include <QTimer>
#include <QVariantMap>
#include <QWidget>

#include <functional>
#include <optional>

#include "KeepModel.hpp"
#include "KeptPictures.hpp"
#include "TrunkGround.hpp"

struct SpyglassTarget;

class MosaicModel;
class QLabel;
class QLineEdit;
class QListWidget;
class QMenu;
class QPushButton;
class QToolButton;

// TrunkSurface — THE TRUNK on Linux, painted (EP-070 S1, SP-304, T-0941/T-0942): what rests there — works set aside, as their own
// Folios, and passages as cards — in rows over the polygon Ground, moved about and zoomed. The Mac's `Scriptorium` (TrunkView.swift)
// and the camera of `TrunkModel`; the same numbers.
//
// Every gesture has a command (Q5): arrows choose, the Menu key or Shift+F10 opens the menu, Ctrl + / − / 0 zoom, and Fit All, Focus
// Selection and Actual Size are in the destination menu. Each object is a child of this widget to AT-SPI, named as the Mac's.
//
// EP-070 S3 (SP-307, T-0952–T-0955), in TrunkSearch.cpp: the search across everything ever written, its results, Discovery, and the
// World criteria. All of it is presentation: nothing here is undoable, and no work is written to.
class TrunkSurface : public QWidget
{
    Q_OBJECT

public:
    TrunkSurface(QString appSupportRoot, KeepModel* keep, QWidget* parent = nullptr);

    static constexpr int kTabs = 40;                          // the tabs above it (SP-309 Q2)
    void setMosaics(MosaicModel* mosaics) { mosaics_ = mosaics; }

    void load();   // the entries, off the UI thread; the works are the Keep's. Then the query left here, and what Discovery needs
    [[nodiscard]] bool isLoaded() const { return loaded_; }

    struct Object {
        enum class Kind { Folio, Fragment, Gathering, Found };   // Found: a work's matches, while a query is shown
        QString id;            // a work's (KeepModel::Work::id), or an entryID
        Kind    kind = Kind::Folio;
        QString title, date;   // the work's; its admission, ISO 8601
        QString text, place, mode;   // a passage's
        QRectF  frame;         // logical
        QVariantMap from;      // a passage's provenance
        qint64  occurrences = 0;   // Found
        double  growth = 1;    // Found: its Folio drawn larger the more it holds
        QString folder;        // SP-314 Q11: a work's, when more than one version of it is held
    };
    // Rows packed left to right: at rest, in the Organization's order; with a query, what matches, most first.
    [[nodiscard]] const QList<Object>& objects() const { return objects_; }
    [[nodiscard]] QString nameOf(const Object& o) const;          // AT-SPI's, as the Mac's
    [[nodiscard]] QString reasonFor(const Object& o) const;       // why a work is not available; empty when it is
    enum class Detail { Mark, Title, Full };
    [[nodiscard]] Detail detailOf(const Object& o) const;         // by its width on screen
    // A Mosaic's tiles are the same cards (SP-309 finding 8).
    [[nodiscard]] static Detail detailAt(double width);
    [[nodiscard]] static Object passage(const QString& id, const QString& text, const QVariantMap& from);
    [[nodiscard]] static QSizeF passageSize(Object::Kind kind);
    [[nodiscard]] static QString passageName(const Object& o);
    static void paintPassage(QPainter& g, const Object& o, const QRectF& r, bool selected, bool unread, const QFont& font, const QPalette& palette,
                             double foot = 0);   // `foot`: left clear below its words
    // I-0433: all that paintPassage reads, for KeptPictures.
    [[nodiscard]] static QVariantList passageLooks(const Object& o, const QRectF& r, bool selected, bool unread, const QFont& font, const QPalette& palette, double foot = 0);
    [[nodiscard]] int drawnAfresh() const { return pictures_.drawn(); }   // for the tests
    static double drawText(QPainter* g, const QString& text, const QFont& font, const QColor& colour, const QRectF& box, int maxLines);   // its height
    [[nodiscard]] static QString titleOf(const KeepModel& keep, const QString& id);
    [[nodiscard]] static QString called(const QString& title, const QString& folder, const QString& between = QStringLiteral(", "));
    static void lookThrough(const KeepModel& keep, const KeepModel::Work& w, const SpyglassTarget& at);   // that version, in the Spyglass
    static void paintFoot(QPainter& g, const QString& name, const QString& second, const QRectF& r, const QSizeF& size, const QFont& font, const QPalette& palette);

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

    // ---- The search (T-0952) --------------------------------------------------------------------------------------------------
    void focusSearch();                 // Ctrl+F
    void search();                      // the field's query, every work the Keep knows, one at a time
    void cancelSearch();                // drops the works still waiting; what was found stays
    void clear();                       // the query, the criteria and the related view: the arrangement and the camera return
    [[nodiscard]] bool isQuerying() const { return !shownQuery_.isEmpty(); }
    [[nodiscard]] bool isSearching() const { return searchLeft_ > 0; }
    [[nodiscard]] QString placeNow(const QString& projectID) const;   // in the Trunk, on the Shelf, in the Keep
    void showPassages(const QString& projectID);                      // chooses the found work; its passages take the keys
    void retain(int row);               // a passage in the panel, kept in the Trunk
    void lookAt(int row);               // the same, in the Spyglass: its work as it stood there

    // ---- Discovery (T-0954, T-0955) -------------------------------------------------------------------------------------------
    enum class Organization { Discovery, Chronological, Origin };
    [[nodiscard]] Organization organization() const { return organization_; }
    void setOrganization(Organization o);
    void recompose();                   // chance deals again; Discovery only
    [[nodiscard]] bool canRecompose() const;
    [[nodiscard]] QVariantList criteriaChoices() const;   // the World objects what rests here is tied to, by kind, then name
    [[nodiscard]] QVariantList criteria() const { return criteria_; }
    void setCriterion(const QVariantMap& object, bool on);
    [[nodiscard]] QSet<QString> worksHere() const;   // set aside, or a passage's
    void showCriteria();                // the list to choose them from
    [[nodiscard]] QString relatedTo() const { return related_; }
    void showRelated(const QString& id);   // Discover Related Material…; empty: Show All
    [[nodiscard]] bool settled() const { return !asking_ && searches_.isEmpty() && reads_.isEmpty() && !discovering_; }   // for the smoke

    void look(const QString& id);       // EP-070 S4 (SP-308 Q2): an object's work in the Spyglass — at its passage, or where the writer last was

    [[nodiscard]] QRectF view() const;  // the part of the surface the search field and the passages leave clear

    // ---- The Ground (T-0941) ------------------------------------------------------------------------------------------------
    [[nodiscard]] TrunkGroundLayer* groundLayer() const { return layer_; }
    [[nodiscard]] bool groundRunning() const { return layer_->isRunning(); }
    [[nodiscard]] QVariantMap ground() const { return layer_->ground(); }
    [[nodiscard]] std::optional<double> groundChange() const { return layer_->change(); }   // how far the old has turned into the new

signals:
    void loaded();
    void viewChanged();    // the passages' panel came or went
    void arrangedAgain();   // what rests here, or what it is tied to, may have changed
    void errorRaised(const QString& message);
    void surfaceMenuRequested(const QPoint& globalPos);
    void addedToMosaic(const QString& mosaicID, const QString& name);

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
    void resizeEvent(QResizeEvent* event) override;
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
    void addToMosaicMenu(QMenu* menu, const std::function<void(const QString& mosaicID)>& chosen);
    [[nodiscard]] QVariantMap passageAt(int row) const;           // of the panel: where it stands in its work's history; empty: none
    void paintLabel(QPainter& g, const Object& o, const QRectF& r) const;
    void updateGround();   // asks for the Ground of what rests here; starts or stops its frames

    // TrunkSearch.cpp
    void buildSearch();
    void placeOverlays();
    void showStatus();                  // the line under the field, the tokens, the related line
    void updatePanel();
    void setSelected(const QString& id);
    void readEntries();
    void dropSearch();
    void endQuery();
    void readProfiles();
    void readWords();
    void discover();
    void bringResultsIntoView();
    [[nodiscard]] QString titleOf(const QString& id) const;
    [[nodiscard]] QString labelOf(const QString& id) const;   // with its folder, where versions have to be told apart
    void resumeWork(const QString& id);
    [[nodiscard]] QList<Object> foundIn(const QList<Object>& resting) const;
    [[nodiscard]] QList<Object> ordered(const QList<Object>& resting) const;
    [[nodiscard]] QVariantList worldObjects(const Object& o) const;
    [[nodiscard]] static QString day(const QString& iso);
    // ⛔ Every whole-history read goes through here, one at a time, to the gate the Spyglass shares (`HistoryGate`). Searches go before
    // the rest; what waits here can still be dropped.
    struct Call { QString projectID; std::function<QVariantMap()> work; std::function<void(const QVariantMap&)> done; };
    void ask(bool search, Call call);
    void runNext();

    struct Finds { QString projectID; qint64 total = 0; QVariantList results; QString unavailable; };
    QList<Call>   searches_, reads_;
    bool          asking_ = false, begin_ = false;
    int           searchGeneration_ = 0, searchLeft_ = 0;
    QString       searching_;           // the work being searched
    QString       shownQuery_, queryError_, said_;
    QStringList   notSearched_;         // Cancel: the works it did not reach
    QList<Finds>  finds_;
    QSet<QString> entryFinds_;
    std::optional<Camera> restingCamera_;
    Organization  organization_ = Organization::Discovery;
    QString       seed_, related_;
    QVariantList  criteria_;            // {objectID, kind, displayName}
    QHash<QString, QVariantMap>  profiles_;
    QHash<QString, QVariantList> tied_; // object → the World objects it is tied to
    QStringList   unprofiled_;
    int           profilesVersion_ = 0;
    QString       neededKey_, discoverKey_;
    bool          discovering_ = false;
    std::optional<QStringList> arranged_;   // the core's order
    QHash<QString, QString> words_;     // a retained entry's, read from its work; empty: they could not be
    QList<Object> resting_;             // everything resting here, newest first, whatever is shown
    QStringList   held_;                // its IDs
    QWidget*      bar_ = nullptr;
    QWidget*      panel_ = nullptr;
    QWidget*      tokens_ = nullptr;
    QWidget*      relatedRow_ = nullptr;
    QLineEdit*    field_ = nullptr;
    QToolButton*  matchCase_ = nullptr;
    QToolButton*  criteriaButton_ = nullptr;
    QToolButton*  clear_ = nullptr;
    QLabel*       status_ = nullptr;
    QLabel*       relatedText_ = nullptr;
    QLabel*       panelTitle_ = nullptr;
    QLabel*       panelMore_ = nullptr;
    QPushButton*  cancel_ = nullptr;
    QListWidget*  passages_ = nullptr;
    QString       panelShows_, tokensShow_;

    QString       root_;
    KeepModel*    keep_;
    MosaicModel*  mosaics_ = nullptr;
    QList<Object> entries_;    // the passages, their frames not yet placed
    QList<Object> objects_;
    bool          loaded_ = false, loading_ = false, again_ = false;
    QString       selected_;
    Camera        camera_;
    QTimer        cameraSave_;
    QPointF       pressAt_;
    std::optional<Camera> panFrom_;
    TrunkGroundLayer* layer_;
    int               footRoom_ = 96;   // Build a Mosaic
    KeptPictures  pictures_;
};

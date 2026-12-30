#pragma once

#include <QHash>
#include <QImage>
#include <QList>
#include <QRectF>
#include <QSet>
#include <QStringList>
#include <QVariantMap>
#include <QWidget>

#include "GroupPresenter.hpp"

#include <functional>
#include <memory>

class HallGround;
class KeepModel;
class QLabel;
class QLineEdit;
class QMenu;
class QPainter;
class QPushButton;
class QScrollBar;
class QUndoStack;

// EP-069 S1 (SP-284, T-0861) — the Arcade on Linux: the Mac's `ArcadeSurface` / `ArchView` (ArcadeView.swift) as one painted
// widget (Q5). Its arches in rows that wrap to the width, each row on one baseline, centred; each work its own arch, a
// Collection's works under its plate — side by side, then overlapping evenly past the arch's widest (Q3; S3 brings the
// presenter and its carousel). Covers in their own proportions, decoded once off the UI thread (I-0411). The stone in the
// Mac's unlit default and the Weave seeded by the works shown, fixed while the arches scroll (Q4).
// EP-069 S2 (SP-285, T-0864–T-0867): arranging — its own Undo, the commands, dragging, Organize…, Find…, Settings ▸ Arcade —
// is ArcadeArrange.cpp's.
inline constexpr const char* kArcadeMime = "application/x-inkwyn-arcade-occurrence";   // "arch\nwork", dragged within the Arcade

class ArcadeSurface : public QWidget
{
    Q_OBJECT

public:
    explicit ArcadeSurface(QString appSupportRoot, QWidget* parent = nullptr);

    void setKeep(KeepModel* keep);   // Reduce Motion, and the device's Arcade settings for the Weave
    void load();                     // reads the works and the arrangement off the UI thread; `loaded` when done
    [[nodiscard]] bool isLoaded() const { return loaded_; }
    [[nodiscard]] bool isEmpty() const { return arches_.isEmpty(); }
    [[nodiscard]] QString appSupportRoot() const { return appSupportRoot_; }

    struct Arch {
        QString id;            // a Collection's ID, or the work's for one standing alone
        bool collection = false;
        QString name, description;
        QStringList members;
    };
    struct Occurrence {        // a work where it is shown: in which arch (a work may be in several Collections)
        QString arch, work;
        bool operator==(const Occurrence& o) const { return arch == o.arch && work == o.work; }
    };
    struct Placed {            // an arch laid out, in content coordinates (before scrolling)
        QString arch;
        QRectF rect, plate;
        double rise = 0;
        QList<QPair<QString, QRectF>> covers;   // each cover where it is drawn, in the arch's order
        QList<GroupPresenter::Cover> drawn;     // the same, as the presenter places them (SP-286): opacity, nearness, front
        QPointF coversAt;                       // the presenter's top-left
    };

    [[nodiscard]] const QList<Arch>& arches() const { return arches_; }
    [[nodiscard]] QVariantMap work(const QString& id) const { return works_.value(id); }
    [[nodiscard]] QString spacing() const { return spacing_; }
    [[nodiscard]] QList<Occurrence> occurrences() const;   // every cover, in arch order
    [[nodiscard]] const QList<Occurrence>& selection() const { return selection_; }
    void select(const Occurrence& o, bool extend = false);
    [[nodiscard]] QList<Placed> layout() const { return placed_; }
    [[nodiscard]] QRectF rectOf(const Occurrence& o) const;      // on screen (scrolled)
    [[nodiscard]] QRectF plateOf(const QString& arch) const;     // on screen
    [[nodiscard]] Occurrence occurrenceAt(QPointF p) const;      // a cover, or a plate (work empty), or none
    [[nodiscard]] QString nameOf(const Occurrence& o) const;     // what AT-SPI says (the Mac's spokenLabel)
    [[nodiscard]] bool coverReady(const QString& id) const;      // tests: its image or its design is in hand
    // EP-069 S3 (SP-286, T-0869): each arch's Group presenter — side by side, overlapping, a carousel (Q3, Q6).
    [[nodiscard]] GroupPresenter* presenter(const QString& arch) const { return presenters_.value(arch); }
    [[nodiscard]] bool isBack(const Occurrence& o) const;        // a cover on a carousel's ring behind its front
    [[nodiscard]] QString featuredOf(const QString& arch) const; // the front kept, or Find…'s while it shows a match (Q5)
    [[nodiscard]] double horizon() const;   // how far down the sky ends, 0…1
    [[nodiscard]] int footRoom() const;     // what the last arch scrolls clear of
    [[nodiscard]] HallGround* ground() const { return ground_; }
    void showMenuFor(const Occurrence& o, QPoint global);
    void addCommands(QMenu* m, const Occurrence& o);             // the cover's or plate's commands; shared with the menus

    // ---- Arranging (S2, ArcadeArrange.cpp) ----
    [[nodiscard]] QUndoStack* undoStack() const { return undo_; }
    struct Entry;   // an undo entry: its steps (ArcadeArrange.cpp)
    // One gesture, one Undo: the steps written in order off the UI thread, each step {arrange: op} | {remove: id, arches,
    // spacing} | {restore: id}; their inverses, in reverse, are its undo (Q1).
    void change(const QVariantMap& op, const QString& undoName, const QString& notice = {});
    void recorded(const QVariantMap& inverse, const QString& undoName);   // a change already written (the bulk add's placement)
    [[nodiscard]] QList<Occurrence> actedOn(const Occurrence& o) const;   // every selected work if `o` is chosen, else `o`
    void sendTo(const Occurrence& o, const QString& collection, bool copy);
    void newCollection(const QList<Occurrence>& picked, bool copy, bool fromSelection);   // asks its name (Q4)
    void standAlone(const Occurrence& o);
    void removeFromCollection(const Occurrence& o);
    void nudge(const Occurrence& o, int by);
    void editCollection(const QString& id, bool describe);
    void deleteCollection(const QString& id);
    void remove(const Occurrence& o);
    void organizeShown();
    void organize(const QString& key, bool ascending, const QString& spacing);
    void setSpacing(const QString& spacing);   // Settings ▸ Arcade: not on the undo stack
    void showFind();
    void endFind();
    void findStep(int by);
    [[nodiscard]] bool finding() const { return finding_; }
    [[nodiscard]] QList<Occurrence> matches() const { return matches_; }
    [[nodiscard]] bool recedes(const Occurrence& o) const;
    [[nodiscard]] QString notice() const;   // the notice shown, if any (Q2)
    void addDestinationCommands(QMenu* menu);
    void addArrangeCommands(QMenu* menu, const Occurrence& o);   // a cover's or a plate's (Q2)
    QWidget* settingsPane(QWidget* parent);   // Settings ▸ Arcade (Q7)

    // Dragging (Q3): where a dragged occurrence would land at `p` (on screen), and dropping it there.
    enum class Zone { None, Before, After, Into, Onto, End };
    struct Target { Zone zone = Zone::None; QString arch; int index = 0; };
    [[nodiscard]] Target targetAt(const Occurrence& dragged, QPointF p) const;
    bool drop(const Occurrence& dragged, const Target& t);
    [[nodiscard]] Target hint() const { return hint_; }

    // The dialogs (tests replace them): 0 Cancel · 1 Move · 2 Copy; a name and a description (empty: cancelled); a text.
    std::function<int(const QString& title)> askMoveCopy;
    std::function<QPair<QString, QString>(const QString& suggested)> askNewCollection;
    std::function<QString(const QString& title, const QString& old, bool multiline, bool& ok)> askText;
    std::function<bool(QVariantMap& choice)> askOrganize;

    // ---- Export and Import Collection…, Associate a File… (S4, SP-287: ArcadeExchange.cpp) ----
    void exportCollection(const QString& collectionID);    // empty: the dialog asks which (Q2)
    void importCollection(const QString& packagePath = {}); // empty: asks for the file; then its preview (Q5)
    void associate(const QString& collectedID, const QString& filePath = {}, bool force = false);   // a missing work's file (Q6)
    [[nodiscard]] QPair<int, int> leftOut(const QString& collectionID) const;   // with documents: {protected, missing here}
    // The file dialogs and the question (tests replace them): where to save; a package (true) or any file; Use It.
    std::function<QString(const QString& suggested)> askSavePath;
    std::function<QString(bool package)> askOpenPath;
    std::function<bool(const QString& question)> askUseAnyway;

    // ---- The Reader (S5, SP-288: ArcadeReader.cpp) ----
    // Q8: Read (the saved place, or the beginning) / Open for Reference / Restart; a protected work says why; another format
    // opens in another app. A missing document: nothing (the commands are disabled).
    void read(const QString& collectedID, bool reference = false, bool restart = false);
    void markRead(const Occurrence& o, bool read);       // the selection, as every multi-work command
    void openElsewhere(const QString& collectedID);      // Open in Another App: the desktop's default
    [[nodiscard]] static bool started(const QVariantMap& work);    // a place kept: Resume and Restart
    [[nodiscard]] static bool isRead(const QVariantMap& work);
    [[nodiscard]] static double readFraction(const QVariantMap& work);   // the ribbon: -1 none (unread), else 0…1
    // Tests replace them: a file handed to the desktop; the protected message (true: Open in Another App).
    std::function<void(const QString& path)> openedExternally;
    std::function<bool(const QString& title)> askProtected;

    // The aspect a cover is drawn at: its image's, or 2:3 for a generated one, clamped 0.5…1.6 (the Mac's `aspect`).
    [[nodiscard]] static double aspect(const QVariantMap& work);

signals:
    void loaded();
    void addRequested(const QStringList& paths);   // files or folders dropped (Q6)
    void chooseRequested(bool folder);             // Add a Work… or Add a Folder… from a menu
    void infoRequested(const QString& collectedID);

protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;
    void wheelEvent(QWheelEvent*) override;
    void mousePressEvent(QMouseEvent*) override;
    void mouseDoubleClickEvent(QMouseEvent*) override;
    void contextMenuEvent(QContextMenuEvent*) override;
    void keyPressEvent(QKeyEvent*) override;
    void mouseMoveEvent(QMouseEvent*) override;
    void mouseReleaseEvent(QMouseEvent*) override;
    void dragEnterEvent(QDragEnterEvent*) override;
    void dragMoveEvent(QDragMoveEvent*) override;
    void dragLeaveEvent(QDragLeaveEvent*) override;
    void dropEvent(QDropEvent*) override;
    void focusInEvent(QFocusEvent*) override;

private:
    struct Job {
        std::function<QVariantList()> steps;
        std::function<void(bool, const QVariantList&)> done;
    };
    void relayout();
    void applyArrangement(const QVariantMap& arrangement);
    void buildArrangement();
    void write(const std::function<QVariantList()>& steps, const std::function<void(bool, const QVariantList&)>& done);
    void runNext();
    void record(const QString& undoName, const QVariantList& steps, const QString& failure, const QString& notice,
                const std::function<void()>& landed = {});
    void replay(const std::shared_ptr<Entry>& e);
    void showNotice(const QString& text);
    void placeOverlays();
    void runFind();
    void paintHint(QPainter& g);
    [[nodiscard]] int archIndex(const QString& id) const;
    [[nodiscard]] QVariantMap dropOp(const QString& work, const QString& from, const Target& t, bool copy, QString& name) const;
    void loadCovers();
    void paintArch(QPainter& g, const Placed& p, const Arch& a);
    void paintCover(QPainter& g, const QRectF& r, const QString& id, bool selected);
    void paintEmpty(QPainter& g);
    void paintRibbon(QPainter& g, const QRectF& r, const QVariantMap& work);
    [[nodiscard]] bool onRibbon(const Occurrence& o, QPointF p) const;
    void openExternally(const QString& path);
    void refuse(const QVariantMap& work);
    void scrollToShow(const QRectF& r);
    void announceFocus();
    [[nodiscard]] const Arch* arch(const QString& id) const;
    [[nodiscard]] double scrollY() const;

    QString appSupportRoot_;
    KeepModel* keep_ = nullptr;
    HallGround* ground_ = nullptr;
    QScrollBar* scroll_ = nullptr;

    QHash<QString, QVariantMap> works_;
    QList<Arch> arches_;
    QString spacing_ = QStringLiteral("balanced");
    QList<Placed> placed_;
    double contentHeight_ = 0;
    QList<Occurrence> selection_;
    bool selecting_ = false;   // Select Works: a click adds or removes, as with Ctrl
    bool loaded_ = false, loading_ = false, again_ = false;

    QHash<QString, QImage> coverArt_;    // by path, decoded once and kept for the launch (the Mac's coverArt)
    QHash<QString, QImage> generated_;   // by seed: the design drawn
    QHash<QString, QImage> shadows_;     // SP-291 Q4: an arch's soft shadow, by its shape and the screen's scale
    QSet<QString> coverLoading_;

    // Arranging (S2)
    QUndoStack* undo_ = nullptr;
    QList<Job> jobs_;
    bool writing_ = false;
    QWidget* noticeBar_ = nullptr;
    QLabel* noticeText_ = nullptr;
    QWidget* findBar_ = nullptr;
    QLineEdit* findField_ = nullptr;
    QLabel* findCount_ = nullptr;
    bool finding_ = false;
    QList<Occurrence> matches_;
    int matchAt_ = -1;
    Occurrence pressed_;
    QPoint pressAt_;
    Target hint_;

    // The Group presenter (S3, SP-286)
    void placeCovers();
    [[nodiscard]] QVariantList spaceOps(const QList<Occurrence>& picked, int index, bool copy) const;   // I-0414
    [[nodiscard]] QVariantMap fronting(const QVariantMap& op, const QString& collection, const QString& work) const;
    QHash<QString, GroupPresenter*> presenters_;
    QHash<QString, QString> featured_;    // the arrangement's: a carousel's front, kept (Q5)
    QHash<QString, QString> findFront_;   // Find…'s match, shown in front while it lasts; never kept
    Occurrence ringPress_;                // a press on a carousel's ring behind its front: a click turns, a drag rotates
    bool ringDragging_ = false;
};

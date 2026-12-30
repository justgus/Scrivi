#pragma once

#include <QHash>
#include <QListWidget>
#include <QSet>
#include <QVariantMap>
#include <QWidget>

#include <functional>
#include <memory>
#include <optional>

class GroupPresenter;
class HallGround;
class KeepModel;
class QDialog;
class QLabel;
class QLineEdit;
class QMenu;
class QPainter;
class QTabBar;
class QUndoStack;

// EP-068 S1 (SP-276, T-0836) — THE HALL on Linux: a tab per pen name over a grid of covers, as the finished Mac Hall
// (`HallModel.swift`, `HallView.swift`). Rulings: SP-276 Q2 (tabs from `scrivi_hall_get`, Uncredited last), Q3 (the core's
// order, read-only; a Group's members side by side as ordinary covers until S3), Q6 (Return to Production… only when the
// Keep knows the work), Q7 (the duplicates offered), Q8 (AT-SPI names, the keyboard, every action in a menu).
//
// ✅ The grid is a QListWidget in icon mode: AT-SPI children, Tab / arrows, Return and the menu key come with it.
// ⚠️ Every core call is off the UI thread (AsyncCall); the Hall is read again each time it is shown.
class HallSurface : public QWidget
{
    Q_OBJECT

public:
    explicit HallSurface(QString appSupportRoot, QWidget* parent = nullptr);

    void load();
    /// SP-277 live pass step 8: asks whether the chosen folder is still there; reads the Hall again if that changed.
    void recheckFolder();
    [[nodiscard]] bool isEmpty() const { return editions_.isEmpty(); }
    [[nodiscard]] bool isLoaded() const { return loaded_; }
    [[nodiscard]] QVariantMap edition(const QString& editionID) const { return editions_.value(editionID); }
    [[nodiscard]] QTabBar* tabBar() const { return tabBar_; }
    [[nodiscard]] QListWidget* grid() const { return grid_; }
    [[nodiscard]] QString shownTab() const { return shownTab_; }

    // Q6: whether the Keep can find a work (its projectID); set by the window that owns the Keep.
    std::function<bool(const QString& projectID)> canReturn;
    // Q7: asks before removing duplicates; the default is a dialog. Tests replace it.
    std::function<bool(const QString& message)> confirmCollapse;

    // SP-277 (T-0843) — where the Hall is kept (R1): `folder` ("" = this device), `asked`, `available`, from the last load.
    [[nodiscard]] QVariantMap folder() const { return folder_; }
    [[nodiscard]] bool isUnavailable() const { return !folder_.value(QStringLiteral("available"), true).toBool(); }
    // R2, Q7: asks once per device where the editions are kept; the default is a dialog, then the folder picker. Tests replace it.
    std::function<void()> askFolder;
    // R4: offers to copy this device's editions (how many) into the folder just chosen; the default is a dialog. Tests replace it.
    std::function<bool(int count)> confirmCopy;
    // A first Tell asks too (Q7): runs `then` at once when this device has been asked, else after the question.
    void whenAsked(const std::function<void()>& then);
    // Chooses `path` ("" = this device) off the UI thread, offers the copy, and reads the Hall again (Q4–Q6, Q9).
    void chooseFolder(const QString& path);
    // Q9: Settings ▸ Hall — where the editions are kept, Change…, Use This Device.
    QWidget* settingsPane(QWidget* parent);
    // SP-282: this device's Hall settings and Reduce Motion live in the Keep's preferences (Q7, Q8).
    void setKeep(KeepModel* keep);
    // SP-282 (T-0856): the Ground under the covers — the shown pen name's tree and the Weave.
    [[nodiscard]] QColor paper() const;   // what Tell a Story is cut into: the grid's own colour, or the page's without one
    [[nodiscard]] HallGround* ground() const { return ground_; }

    // The cover's commands, also reached by the menu key (Q8).
    void showMenuFor(const QString& editionID, const QPoint& globalPos);

    // ===== EP-068 S2 (SP-278) — works finished elsewhere, the records, the exports ===================================
    // Q4: an edition's commands — the cover's menu, and the destination menu's for the chosen cover.
    void addEditionCommands(QMenu* menu, const QString& editionID);
    // Q4: the destination menu's — Add a Completed Work…, Export Bibliography ▸, then the chosen cover's commands.
    void addHallCommands(QMenu* menu);
    // Read this Work: the reader for a read edition; a PDF or ePub in the desktop's viewer (Q5).
    void readEdition(const QString& editionID);
    // T-0844: Q1's choice, then `admit`.
    void addCompletedWork();
    // T-0844: the core's preview, the writer's answers, the admission, its notes; a working copy if asked.
    void admit(const QString& sourcePath);
    void makeWorkingCopy(const QString& editionID);
    void readOriginal(const QString& editionID);
    // T-0845
    void showHistory(const QString& editionID);
    void showInformation(const QString& editionID);
    // T-0846: `format` markdown | html | docx | epub | pdf, or "original" (The Original…).
    void exportWork(const QString& editionID, const QString& format);
    // T-0846: `penNameID` empty: every pen name.
    void exportBibliography(const QString& penNameID, const QString& penName, const QString& format);

    // The work's editions, oldest first (the Mac's `HallModel.history`).
    [[nodiscard]] QList<QVariantMap> history(const QString& editionID) const;
    // "1st Edition" — Literary Information names every edition, the first included.
    [[nodiscard]] static QString ordinalEdition(const QVariantMap& edition);
    // I-0410: the line under a cover, and the reader's title.
    [[nodiscard]] static QString editionCaption(const QVariantMap& edition);

    // The dialogs and pickers S2 opens — each a dialog by default. Tests replace them.
    std::function<QString()> chooseCompletedWork;                                      // Q1: a path, or "" to cancel
    std::function<bool(const QString& fileName, const QVariantMap& preview, const QString& defaultPenName,
                       QVariantMap& answers)> confirmAdmission;                         // the admission dialog
    std::function<QString(const QString& title, const QString& suggested, const QString& filter)> chooseSavePath;
    std::function<QString(const QString& name)> chooseWorkingCopy;                     // the new project's path, or ""
    std::function<void(QDialog* dialog)> present;                                      // Edition History, Literary Information
    std::function<void(const QString& title, const QString& text)> tell;              // a notice or a failure
    std::function<bool(const QString& path)> openExternally;                           // Q5: the desktop's viewer

    // The project an edition returns to: the work's link, else the project it was told from.
    [[nodiscard]] static QString projectOf(const QVariantMap& edition);
    // What a cover says aloud (Q8, the Mac's `spokenLabel`): "Title, 2nd Edition, by A and B, told on 10 Dec 2026".
    [[nodiscard]] static QString spokenLabel(const QVariantMap& edition);
    [[nodiscard]] static QString titleOf(const QVariantMap& edition);
    [[nodiscard]] static QString toldDate(const QVariantMap& edition);
    [[nodiscard]] static QString joinNames(const QStringList& names);   // "A", "A and B", "A, B and C"
    [[nodiscard]] static QStringList authorNames(const QVariantMap& edition);
    // The Mac's `collapseMessage`: what Remove would delete, and what each repeats.
    [[nodiscard]] static QString collapseMessage(const QVariantList& duplicates, const QHash<QString, QVariantMap>& editions);

    // ===== EP-068 S3 (SP-281) — arrangement (HallArrange.cpp) =====================================================
    // A cell's roles: Qt::UserRole is an EDITION's ID (empty on a Group's cell, so the edition commands never act on one);
    // kCellRole the top-level item (an edition's or a Group's ID; empty on an open Group's member); kGroupRole the Group
    // (a Group's own cell, or the Group a member belongs to).
    static constexpr int kCellRole = Qt::UserRole + 1, kGroupRole = Qt::UserRole + 2;
    // EP-069 S3 (SP-286 Q7, T-0870): a large open Group's band — one item the grid's width, its Group in kBandRole; its
    // Qt::UserRole is the front cover's edition, so Return, the menu, a drag and the Weave act on the front as on a member.
    static constexpr int kBandRole = Qt::UserRole + 3;
    [[nodiscard]] GroupPresenter* band(const QString& group) const { return bands_.value(group); }
    [[nodiscard]] QListWidgetItem* bandItem(const QString& group) const;
    [[nodiscard]] QString featuredOf(const QString& group) const;   // Find…'s while it shows a match, else the one kept
    [[nodiscard]] int columns() const;                              // cells across the grid as wide as it is now
    void gridResized();                                             // HallGrid: the bands follow the width
    enum class Zone { Before, Onto, After };

    struct Entry;   // an undo entry's op, shared with the write that fills it (HallArrange.cpp)
    // Q2: the Hall's own stack — each change one entry holding the core's inverse; never saved.
    [[nodiscard]] QUndoStack* undoStack() const { return undo_; }
    // The shown tab's items as the core gives them: {editionID} or {groupID, name, members}.
    [[nodiscard]] QVariantList shownItems() const;
    [[nodiscard]] int indexOf(const QString& item) const;          // top-level, or -1
    [[nodiscard]] QString groupOf(const QString& edition) const;   // the Group holding it, or ""
    [[nodiscard]] bool isGroup(const QString& item) const;
    [[nodiscard]] bool isOpen(const QString& group) const { return open_.contains(group); }
    [[nodiscard]] QString spacing() const { return spacing_; }
    // Q6: the cover's width for the spacing (the Mac's lower bound), its height 3:2, and the gap.
    [[nodiscard]] static QSize coverSize(const QString& spacing);
    [[nodiscard]] static int gapFor(const QString& spacing);
    // Q8 (the Mac's `EditionOrnament`): on a cover's edge — authored, a rule with corner diamonds; coauthored, two strands.
    static void paintOrnament(QPainter& g, const QSizeF& size, bool coauthored, bool dark);

    // Q4 (the Mac's HallDrop): where a drop lands on `cell` (a grid item) at `x` across it (0–1); none when it cannot.
    [[nodiscard]] std::optional<Zone> zoneFor(const QString& dragged, const QListWidgetItem* cell, double x) const;
    // Performs it: a reorder, a Group asked for by name, or a member taken out where it lands. False if it cannot.
    bool drop(const QString& dragged, const QListWidgetItem* cell, Zone zone);
    // Q5's commands.
    void move(const QString& item, int index, const QString& undoName = {});
    void nudge(const QString& item, int by);
    void removeFromGroup(const QString& edition, int index = -1);
    void ungroup(const QString& group);
    void renameGroup(const QString& group);
    void groupWith(const QString& edition);
    void toggleOpen(const QString& group);
    // Q6, SP-281 Q9: one Undo for the order, the editions' grouping and the spacing.
    void organizeShown();
    void organize(const QString& key, bool ascending, const QString& spacing, bool groupEditions);
    // Q7: Find… — a bar above the grid; the non-matches recede; Next / Previous step, scrolling to and choosing each.
    void showFind();
    void findStep(int by);
    void endFind();
    [[nodiscard]] bool finding() const { return finding_; }
    [[nodiscard]] QStringList matches() const { return matches_; }   // cells, in grid order
    // The cover's arrangement commands (Q5): on its menu and in the destination menu for the chosen cell.
    void addArrangeCommands(QMenu* menu, const QListWidgetItem* cell);
    void addDestinationArrangeCommands(QMenu* menu);
    // Tests: every write made so far has landed.
    [[nodiscard]] bool settled() const { return !writing_ && jobs_.isEmpty() && !loading_; }

    // ===== EP-070 S1 (SP-304, T-0940) — Set Aside =================================================================
    // This edition only, on the Hall's own undo: out of every tab and Find on this device.
    void setAsideEdition(const QString& editionID);
    std::function<bool(const QString& name)> confirmSetAside;   // the default asks; tests replace it
    // The Keep's Set Aside, Resume and their undo carry every edition told from the project (KeepModel::withdrawalChanged) —
    // never on the Hall's undo.
    void setWithdrawn(const QString& projectID, bool on);

    // The dialogs S3 opens (tests replace them).
    std::function<QString(const QString& title, const QString& suggested)> askGroupName;   // "" cancels
    std::function<QString(const QString& edition)> chooseGroupTarget;                      // a cell, or "" (Group with…)
    std::function<QString(const QString& name)> askRename;                                 // "" cancels
    std::function<bool(QVariantMap& choice)> askOrganize;   // {key, ascending, spacing, groupEditions}

signals:
    void readRequested(const QString& editionID);
    void returnRequested(const QString& projectID);
    void loaded();
    void folderChanged();
    // SP-278: a working copy was made at `projectRoot` (the window opens it and admits it to the Keep).
    void workingCopyMade(const QString& projectRoot);
    void admitted(const QString& editionID);
    void exported(const QString& path, const QString& error);

private:
    KeepModel* keep_ = nullptr;   // SP-282: the device's preferences (Q7, Q8)
    HallGround* ground_ = nullptr;
    void buildArrangement();   // HallArrange.cpp: the stack, the find bar, the dialogs' defaults
    void grouping(const QString& dragged, const QString& target);
    void change(const QVariantMap& op, const QString& undoName);
    void replay(const std::shared_ptr<Entry>& entry);
    void write(const std::function<QVariantMap()>& op, const std::function<void(bool, const QVariantMap&)>& done);
    void runNext();
    QHash<QString, QVariantMap> unwithdrawals_;   // projectID → the core's exact inverse, this launch
    void applyHall(const QVariantMap& hall);   // a write's result: the tabs, the spacing; the grid again
    void runFind();
    void applySpacing();
    QListWidgetItem* cellItem(const QString& cell) const;
    void readHall();   // `load`, once the folder has answered
    void apply(const QVariantMap& result);
    void rebuildGrid();
    void offerDuplicates();
    void collapse(const QStringList& ids);
    void askWhere();
    void makeWorkingCopyOf(const QVariantMap& edition);
    void exportDone(const QString& path, const QString& error, const QString& failure);

    QWidget*                   unavailable_ = nullptr;   // R7: the folder is not there
    QLabel*                    unavailablePath_ = nullptr;
    QVariantMap                folder_;
    void folderGone();   // the chosen folder did not answer in time: shown as R7
    QVariantMap                art_;   // editionID → its cover, read off the UI thread
    bool                       asking_ = false;

    QString                    root_;
    QTabBar*                   tabBar_ = nullptr;
    QListWidget*               grid_ = nullptr;
    QHash<QString, QVariantMap> editions_;
    QVariantList               tabs_;
    QVariantList               duplicates_;
    QSet<QString>              declined_;   // duplicates the writer kept this session: not asked again
    QString                    shownTab_;
    bool                       loaded_ = false, loading_ = false, again_ = false, rebuilding_ = false;

    // S3
    QUndoStack*                undo_ = nullptr;
    QSet<QString>              open_;          // Groups open in place (this session)
    QString                    spacing_ = QStringLiteral("balanced");
    struct Job { std::function<QVariantMap()> op; std::function<void(bool, const QVariantMap&)> done; };
    QList<Job>                 jobs_;
    bool                       writing_ = false;
    int                        writesLanded_ = 0;   // a load read before one landed is read again
    QWidget*                   findBar_ = nullptr;
    QLineEdit*                 findField_ = nullptr;
    QLabel*                    findCount_ = nullptr;
    QStringList                matches_;       // cells
    int                        matchAt_ = -1;
    bool                       finding_ = false;

    // EP-069 S3 (SP-286, T-0870)
    void bandTurned(const QString& group);   // its front changed: the item's edition and what screen readers hear
    QHash<QString, GroupPresenter*> bands_;   // by Group, kept while it is banded
    QHash<QString, QString>    findFront_;    // Find…'s match, in front while it lasts; never kept
    int                        bandedColumns_ = 0;
    bool                       resizePending_ = false;
public:
    void chooseInBand(const QString& group, const QString& edition);   // a band not turning: the cover its item stands for
};

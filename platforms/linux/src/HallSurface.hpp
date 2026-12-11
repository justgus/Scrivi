#pragma once

#include <QHash>
#include <QListWidget>
#include <QSet>
#include <QVariantMap>
#include <QWidget>

#include <functional>

class QDialog;
class QLabel;
class QMenu;
class QTabBar;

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
};

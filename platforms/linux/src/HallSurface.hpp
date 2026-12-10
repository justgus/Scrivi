#pragma once

#include <QHash>
#include <QListWidget>
#include <QSet>
#include <QVariantMap>
#include <QWidget>

#include <functional>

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

    // The cover's commands, also reached by the menu key (Q8).
    void showMenuFor(const QString& editionID, const QPoint& globalPos);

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

private:
    void apply(const QVariantMap& result);
    void rebuildGrid();
    void offerDuplicates();
    void collapse(const QStringList& ids);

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

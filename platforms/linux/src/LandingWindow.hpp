#pragma once

#include <functional>
#include <optional>

#include <QColor>
#include <QMainWindow>
#include <QTimer>
#include <QVariantMap>

#include "ScriviBridge.hpp"

class AppEnvironment;
class ArcadeSurface;
class HallSurface;
class QUndoStack;
class KeepModel;
class KeepShelf;
class KeepSurface;
class QFrame;
class QLabel;
class QMenu;
class QProgressBar;
class Inscription;
class QPushButton;
class QStackedWidget;
class QToolButton;
class QWidget;
class ShellController;
class TrunkPage;
class TrunkSurface;
struct UndoCommands;

// LandingWindow — THE KEEP's window (EP-066 S1, SP-254): the launch window, its four destinations, and the one open flow
// every way of opening a project reaches. ⚠️ Still named for what it replaced; ⛔ `Landing.qml` is retired (Epic Q1) and
// with it the app's only QML.
//
// ## ⚠️ IT OWNS THE APP-WIDE BRIDGE
// ✅ The identity bootstrap, the open flow ("Opening this project…", the repair dialog, the errors) and Begin a Story live
// here — they lived in the QML. ⛔ No second bridge: [I-0232] measured a duplicate open at ~79% of the first.
//
// ## ⚠️ WHAT ADMITS A WORK (SP-246 Q4/Q10, SP-254 Q3)
// ✅ Begin a Story, Add a Work, File ▸ New and the imports ADMIT. ⛔ File ▸ Open and the session restore open WITHOUT
// admitting: opening a work and putting it in the Keep are different acts.
//
// ## ⚠️ ITS LIFECYCLE (SP-254 Q5, as the Mac)
// ✅ Hidden when a project window finishes loading; shown when the last one closes ([R-Q3]); Window ▸ The Keep brings it
// back. ⛔ Closing it hides, never quits, while projects are open.
class LandingWindow : public QMainWindow
{
    Q_OBJECT

public:
    enum class Destination { Keep, Hall, Arcade, Trunk };

    LandingWindow(AppEnvironment* env, QString defaultProjectsFolder);
    ~LandingWindow() override;

    // main() hands the shell over once both exist: File ▸ New / Open and the imports reach the flows here.
    void setShell(ShellController* shell);

    void raiseToFront();
    // ⚠️ [I-0265] — the first show at launch: at the remembered size, or the designed 820×560.
    void showRestored();

    [[nodiscard]] KeepModel* keep() const { return keep_; }
    [[nodiscard]] ScriviBridge* bridge() { return &bridge_; }
    [[nodiscard]] Destination destination() const { return destination_; }
    void setDestination(Destination d);

    // Begin a Story… — create, admit, open.
    void beginStory();
    // SP-311: the open Mosaic's order as a new work, in the Keep and not opened (T-0968), and its ceremony (T-0969).
    void beginFromMosaic();
    // [I-0450] It is made in the background, one at a time, whatever is shown meanwhile. Runs `then` once none is: now, if so.
    void whenStoryMade(std::function<void()> then);
    [[nodiscard]] bool isMakingStory() const { return making_; }
    // Add a Work ▸ Inkwyn Project… (admit = true) and File ▸ Open (admit = false): pick a package, then open it.
    void openExisting(bool admit);
    // The one open flow (was Landing.qml's `openPath`): asynchronous; ready → (admit) → the editor; repair → the dialog.
    void openPath(const QString& path, bool admit);
    // EP-068 S1 (SP-276 Q5): Tell this Story… for the project at `path` — from a Folio, a spine, a project window's File menu
    // (`dialogParent`: that window), or the Hall's Tell a Story. The Hall is read again after a Tell.
    // SP-279: `afterNewEdition` runs when the dialog closes after a NEW edition (the Keep's Tell shows the Hall).
    void tellProject(const QString& path, QWidget* dialogParent = nullptr, std::function<void()> afterNewEdition = {});
    void tellAStory();   // the Hall's Tell a Story: the Keep's works, then the Tell
    [[nodiscard]] HallSurface* hall() const { return hall_; }
    [[nodiscard]] ArcadeSurface* arcade() const { return arcade_; }
    [[nodiscard]] TrunkSurface* trunk() const { return trunk_; }
    // SP-304 Q2: Set Aside… on a Folio or a spine. The answer: withdraw its Hall editions too? Nothing: Cancel. Tests replace it.
    std::function<std::optional<bool>(const QString& title, bool told)> askSetAside;
    void addToArcade(const QStringList& paths);
    void arcadeInfo(const QString& collectedID);
    // SP-281 Q2: Edit ▸ Undo / Redo act on the destination shown — the Keep's stack or the Hall's; none elsewhere.
    [[nodiscard]] QUndoStack* shownUndoStack() const;
    [[nodiscard]] UndoCommands undoCommands() const;   // the Edit menu's: that stack's, or the Trunk's Mosaics' (SP-309 Q4)
    [[nodiscard]] TrunkPage* trunkPage() const { return trunkPage_; }

protected:
    void closeEvent(QCloseEvent* event) override;
    void showEvent(QShowEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void recordGeometry();
    void buildDestinationMenu();
    void playBegun(const QString& projectID, bool ceremony);
    void whenInKeep(const QString& projectID, std::function<void()> then);   // its place there is written a moment after it is admitted
    void storyMade(const QVariantMap& result);
    void sayStory(const QString& text);                      // the story's panel; empty: gone
    void openWork(const QString& projectID);
    void tellWork(const QString& projectID);
    void setAsideWork(const QString& projectID);
    void showDestinationPage();
    void tintDestination();   // I-0421
    void showError(const QString& message);
    void layoutOverlays();
    void placeStory();                                       // at the foot, left; higher where it would touch what stands there
    void organize();                                         // Organize… (SP-249 Q7)
    void morph(const QString& projectID, bool toShelf);      // SP-256 Q3: the Folio ↔ spine travel

    AppEnvironment*  env_ = nullptr;   // NOT owned
    ShellController* shell_ = nullptr;   // NOT owned (parented to this window by main())
    QString          defaultProjectsFolder_;
    ScriviBridge     bridge_;
    KeepModel*       keep_ = nullptr;
    QWidget*         page_ = nullptr;
    QStackedWidget*  stack_ = nullptr;
    KeepSurface*     surface_ = nullptr;
    KeepShelf*       shelf_ = nullptr;
    QLabel*          skeletonGlyph_ = nullptr;
    QLabel*          skeletonName_ = nullptr;
    QLabel*          skeletonInvitation_ = nullptr;
    QToolButton*     destinationButton_ = nullptr;
    QColor           destinationTint_;          // I-0421: what tintDestination last gave it
    bool             destinationTinted_ = false;
    QMenu*           destinationMenu_ = nullptr;
    Inscription*     begin_ = nullptr;   // each place's invitation; the Trunk's are its page's
    Inscription*     tell_ = nullptr;
    Inscription*     addWork_ = nullptr;
    HallSurface*     hall_ = nullptr;
    ArcadeSurface*   arcade_ = nullptr;
    TrunkPage*       trunkPage_ = nullptr;   // the Trunk and its Mosaics, a tab each
    TrunkSurface*    trunk_ = nullptr;
    QWidget*         opening_ = nullptr;
    QLabel*          error_ = nullptr;
    Destination      destination_ = Destination::Keep;
    // The story being made from a Mosaic, or last made ([I-0450]).
    QFrame*          story_ = nullptr;
    QLabel*          storyText_ = nullptr;
    QProgressBar*    storyBar_ = nullptr;
    QPushButton*     storyShow_ = nullptr;
    QPushButton*     storySkipped_ = nullptr;
    QToolButton*     storyClose_ = nullptr;
    QTimer           storyAsks_;
    bool             making_ = false;
    QVariantMap      storyNew_;                              // what was asked for
    QString          storyID_, storyMosaic_, storyState_;    // the work made; the Mosaic and its state when it was begun
    QVariantList     storyMissing_;
    QList<std::function<void()>> storyThen_;
    QString          openingPath_;
    bool             openingAdmits_ = false, openingReplaces_ = false;
    QVariantMap      pendingLink_;   // SP-290 Q7: a mark's link being followed into the project opening
};

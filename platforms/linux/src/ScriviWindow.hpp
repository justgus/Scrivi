#pragma once

#include <QList>
#include <QMainWindow>
#include <QObject>
#include <QPointer>
#include <QString>
#include <QVariantMap>

#include <functional>

class QTimer;
class QProgressDialog;
class AppEnvironment;
class QAction;
class QStackedWidget;
class QMenu;
class QToolBar;
class EditorShell;
class BufferService;

// ScriviWindow — the Qt Widgets host shell (SP-061, EP-022 T-0234).
//
// EP-020/021 ran the app as a QQmlApplicationEngine loading a top-level QML
// ApplicationWindow. EP-022 locked QPlainTextEdit for the writing surface, and on
// the pinned Qt 6.4 a QWidget cannot embed cleanly inside a QML window — so the
// integration direction inverts: a native QMainWindow hosts the QML.
//
// The window's central widget is a QStackedWidget with two pages:
//   • page 0 — the LANDING QML (Landing.qml) hosted in a QQuickWidget. All of the
//     EP-020/021 flow (create / open / close / recents / identity / QFileDialog)
//     runs unchanged inside it.
//   • page 1 — the native EditorShell (navigator + read-only viewport).
//
// The QML calls into ShellController (a context property "shell") to request the
// swap: shell.openEditor(path, title) shows the editor; the editor's Close returns
// to landing. appSupportRoot is passed through so the editor opens against the same
// stable path the landing used.
class ScriviWindow;

class ShellController : public QObject
{
    Q_OBJECT

public:
    // ⚠️ [SP-146] T-0560 — `env` carries the R3 check; nullptr in tests.
    explicit ShellController(ScriviWindow* window, QString appSupportRoot,
                             AppEnvironment* env = nullptr);

    // Called from Landing.qml on a successful "ready" open, in place of pushing the
    // old placeholder ProjectWindow. Swaps the central stack to the editor and
    // loads the project into it.
    // ⚠️ SP-144 ([I-0232] AC5): `openedProject` is the envelope Landing.qml
    // ALREADY obtained from `openProjectAsync`. Handing it over is what stops the
    // editor opening the same project a SECOND time (~79% of the first open's
    // cost). ✅ This mirrors Apple's `ProjectSession.loadAsync`, which opens once
    // and passes `result.scenes` into the scene loop.
    // ⚠️ QML passes it as a plain JS object; an empty map means "not supplied"
    // and the editor opens the project itself (the reload path).
    Q_INVOKABLE void openEditor(const QString& projectPath, const QString& title,
                                const QVariantMap& openedProject = {});

    // Ask the landing QML to open the New Project panel (SP-077, T-0314). The File ▸
    // New Project menu action emits this; Landing.qml listens via a Connections block
    // and pushes newProjectDialog. A signal (not an invokable) because the C++ side
    // drives the QML, which owns the StackView.
    void requestNewProject() { emit newProjectRequested(); }

    // Ask the landing QML to run the Open Project flow (SP-077, T-0315): its folder
    // picker + open, the same as the landing's Open Project button. File ▸ Open emits
    // this; Landing.qml listens and calls bridge.chooseFolder + openPath.
    void requestOpenProject() { emit openProjectRequested(); }

    // [SP-206] EP-054 S2 — File ▸ Import Archive… and Landing's Import Archive button (Apple:
    // `AppEnvironment.importArchive`): the archive (asked for when `archivePath` is empty), then the folder to unpack
    // into; a clash asks Cancel / Rename / Replace (a world: Cancel / Rename) and calls again; then the project opens
    // through Landing's own open flow — unless a copy of it is already open (Q1: unpacked, not opened, and said so).
    Q_INVOKABLE void importArchive(const QString& archivePath = {});

    // [SP-218] EP-054 S6a — File ▸ Import ▸ Manuscript… (Apple: `AppEnvironment.presentImportManuscript`): a Markdown or text
    // file; with a project open, New Project… or Into This Project (`into`'s structured paste, one undo step); then what was
    // kept only as text (Q8). A new project opens through Landing's own open flow, as an imported archive does.
    void importManuscript(EditorShell* into, bool scrivener = false);   // SP-220: a Scrivener project instead
    // [SP-221] Landing's Import… ▸ Manuscript… / Scrivener Project…: a new project, as with none open.
    Q_INVOKABLE void importNewManuscript(bool scrivener) { importManuscript(nullptr, scrivener); }

signals:
    void newProjectRequested();
    void openProjectRequested();
    // [SP-206] Landing opens this path through its own open flow (repair, recents, R3), as its Open button does.
    void openPathRequested(const QString& path);

private:
    void runImport(const QString& archivePath, const QString& folder, const QVariantMap& options);
    void runManuscriptImport(const QString& source, const QString& projectRoot, EditorShell* into);

    ScriviWindow* window_ = nullptr;
    QString appSupportRoot_;

    // ⚠️ [SP-146] T-0560 — the app-global owner, for the R3 check. ⛔ NOT owned.
    AppEnvironment* env_ = nullptr;
};

class ScriviWindow : public QMainWindow
{
    Q_OBJECT

public:
    // `landing` is the QQuickWidget hosting Landing.qml (page 0). `appSupportRoot`
    // is forwarded to the editor when a project opens.
    // ⚠️ [SP-146] T-0559 — `env` is the app-global owner, constructed in `main()`.
    // ⛔ NOT owned here. ⚠️ nullptr is tolerated so tests can build a window without
    // an app environment; the registry is simply not consulted then.
    ScriviWindow(QWidget* landing, QString appSupportRoot,
                 AppEnvironment* env = nullptr);

    // Build (lazily) + show the editor page for `projectPath`. Returns to landing
    // if the load fails.
    void showEditor(const QString& projectPath, const QString& title,
                    const QVariantMap& openedProject = {});

    // Return the central stack to the landing page (editor Close). File ▸ Open/Close
    // route here — the landing page hosts the full Open UI + the ScriviBridge, so the
    // menu doesn't reimplement that plumbing. File ▸ New additionally asks the landing
    // to open the New Project panel (see setShellController).
    void showLanding();

    // Wire the QML↔C++ boundary controller (created in main after the window) so File ▸
    // New can ask the landing QML to open its New Project panel (SP-077, T-0314).
    void setShellController(ShellController* shell) { shell_ = shell; }

    // Flush any pending editor edits to disk (T-0239).
    // ⚠️ [SP-146] T-0560 — NO LONGER WIRED DIRECTLY TO `aboutToQuit`.
    // ⛔ That hook was SINGULAR BY CONSTRUCTION (one window built by value in
    // `main()`), so with N windows it would flush one and drop the rest.
    // ✅ `AppEnvironment::flushAllWindows()` now calls this on EVERY open window.
    // No-op if no project is open.
    void flushEditor();

    // ⚠️ [SP-146] T-0560 — the projectID this window is showing, or empty.
    // ✅ Used by the window manager and by teardown.
    [[nodiscard]] QString shownProjectID() const;
    [[nodiscard]] QString shownTitle() const { return title_; }

    // ⚠️ [SP-147] T-0567 — apply this project's saved splitter proportions.
    // ✅ Safe with empty lists (nothing stored) — the defaults stay.
    void applySplitterSizes(const QList<int>& paneSizes, const QList<int>& outerSizes);

    // ⚠️ [SP-146] T-0560 — bring this window to the front (R3).
    // ✅ Called when the writer asks to open a project that is ALREADY open.
    void raiseToFront();

    // Focus Mode (T-0982): `AppEnvironment` begins and ends it. `fullScreen`: take the window in or out of full screen too.
    void setFocusMode(bool on, bool fullScreen);

    // EP-026 S5 (SP-179 / T-0606): the editor (for the Buffers palette's actions) and this project's copy buffers, or
    // nullptr when no project is shown.
    [[nodiscard]] EditorShell* editorShell() const { return editor_; }
    [[nodiscard]] BufferService* bufferService() const;
    // View ▸ Show Buffers follows the ONE app-wide palette — every window's check is set from `AppEnvironment`.
    void setBuffersActionChecked(bool on);

    // ✅ [I-0305] (user, 2026-10-15): a close while this project's background work runs WAITS for it, behind
    // `showSavingUpdates`. When work is running, shows the dialog, runs `then` (later, on the GUI thread) once it is done,
    // and returns true; otherwise returns false and runs nothing. A second call while one waits only returns true.
    bool waitForBackgroundWork(std::function<void()> then);
    // The modal "Please wait — saving updates…" dialog with a spinner, shown at once over `parent` (nullptr: app-modal).
    static QProgressDialog* showSavingUpdates(QWidget* parent);

    // [SP-216] Q2 — THE menu bar, built once for both kinds of window: a project window passes itself as `w`; the start
    // window passes nullptr, and every project-only item is greyed for good there (Apple: one menu bar, its project items
    // disabled with no project). Items that need no project (New, Open, Import ▸ Archive…, Settings…, Quit, Help) work in both.
    static void buildMenuBar(QMainWindow* host, ScriviWindow* w, AppEnvironment* env);

private:
    // [SP-232] The toolbar's items, all the menus' own (`buildMenuBar` makes them, then the toolbar from them).
    struct ToolbarActions {
        // EP-060 SP-243 (the Mac's [SP-242] shape): a nullptr in a list is a separator.
        QList<QAction*> view;        // the panels, —, the overlays
        QAction* worlds;
        QList<QAction*> navigate;
        QList<QAction*> create;
        QList<QAction*> merge;
        QMenu* importMenu;
        QMenu* exportMenu;
        QAction* copyAsHtml;
        QList<QAction*> tools;       // Project Settings, Settings, Purge, —, About
        QAction* closeProject;
    };
    static QToolBar* buildToolbar(QMainWindow* host, const ToolbarActions& actions);

public:

    ~ScriviWindow() override;

protected:
    // The window-close (X) path also flushes before the app tears down.
    void closeEvent(QCloseEvent* event) override;
    // EP-026 S5: a project window coming to the front tells the app (the palette follows the FRONT project).
    void changeEvent(QEvent* event) override;
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    // Enable/disable the editor-only actions (Edit, Scene, Chapter, Project, File▸Close)
    // for the current page. Called from showEditor/showLanding.
    void updateMenuState(bool editorActive);

    QStackedWidget*   stack_       = nullptr;
    QWidget*          landing_     = nullptr;
    EditorShell*      editor_      = nullptr;
    ShellController*  shell_       = nullptr;   // QML boundary (New Project panel)
    QString           appSupportRoot_;
    QString           title_;   // ⚠️ [SP-147] T-0567 — recorded so restore can show it

    // ⚠️ [SP-146] T-0559 — the app-global owner, handed down from `main()`.
    // ⛔ NOT owned: it outlives this window. ✅ Passed on to each `EditorShell`.
    AppEnvironment*   env_ = nullptr;
    QPointer<QProgressDialog> waitDialog_;   // [I-0305]: shown while a close waits for background work

    // Actions that are only meaningful with a project open in the editor.
    QList<QAction*> editorOnlyActions_;

    // View ▸ Show Inspector (SP-078, T-0320) — checkable; its check-state is
    // synced to the editor's actual inspector visibility on every page swap.
    QAction* showInspectorAction_ = nullptr;

    // View ▸ Show Timeline (SP-079, T-0323) — checkable; check-state synced to the
    // editor's actual timeline visibility on every page swap.
    QAction* showTimelineAction_ = nullptr;
    QAction* showWorldWarningsAction_ = nullptr;   // [SP-231]
    QAction* showMarkupHintsAction_ = nullptr;   // [SP-182]

    // ⚠️ [I-0256] — View ▸ Show Scene Navigator. ✅ Check-state synced per window in
    // `updateMenuState()`, exactly as the inspector and timeline actions are.
    QAction* showNavigatorAction_ = nullptr;
    QAction* focusAction_ = nullptr;   // T-0556
    QList<QAction*> focusGreyed_;
    bool focusMode_ = false;
    QWidget* topEdge_ = nullptr;
    QTimer* menuBarWatch_ = nullptr;
    void showFocusMenuBar(bool shown);

    // EP-026 S5 (SP-179) — View ▸ Show Buffers (Ctrl+Alt+B), checkable; bound to the app-wide palette.
    QAction* showBuffersAction_ = nullptr;

    // [SP-232] (EP-059 F1; Apple: `ProjectToolbar.swift`): the project window's toolbar, the menus' own actions, and View ▸
    // Show Toolbar (Q5: on by default, per window, not saved). Shown only while the window shows a project.
    QToolBar* toolbar_ = nullptr;
    QAction*  showToolbarAction_ = nullptr;
    bool      toolbarWanted_ = true;
};

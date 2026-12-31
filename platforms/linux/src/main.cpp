#include "DiagnosticLog.hpp"
#include "ScriviBridge.hpp"
#include "ManuscriptTypography.hpp"
#include <QApplication>
#include <QGuiApplication>
#include <QIcon>
#include <cstdio>
#include <QDir>
#include <QFileInfo>

#include "ScriviBuildStamp.hpp"

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "LandingWindow.hpp"
#include "GlyphIcon.hpp"
#include "ManuscriptAccessibility.hpp"
#include "ScriviWindow.hpp"

// Scrivi Linux app entry point.
//
// SP-061 (EP-022, T-0234) flipped the app to a Qt Widgets host. ✅ EP-066 (SP-254) retired its last QML, the Landing:
// the launch window is now the Keep (LandingWindow), all Widgets. It owns the app-wide ScriviBridge and the open flow;
// project windows reach it through the shell controller.
// ⚠️ Build stamp — so a human can tell WHICH BUILD they are running.
//
// ⚠️ This exists because a real question had no answer: with the app pushed to a
// remote rig, "am I testing the build you just changed?" could only be answered
// by comparing file timestamps over SSH. ⚠️ On 2026-08-30 the rig was found to
// be running a DAY-OLD binary that predated the whole sprint — a live pass
// against it would have reported on the wrong code entirely.
//
// ✅ [T-0622]: the version comes from a header GENERATED on every build from git (platforms/linux/cmake/ScriviVersion.cmake):
// `1.0.<commits on HEAD> (<hash>)`, `-dirty` with uncommitted changes. The same numbers as the Apple build, so one commit
// reads the same on every platform. Not __DATE__/__TIME__: those only move when this file recompiles.
namespace {
QString buildStamp()
{
    // The commit names exactly what is running: it matches the rig's `git rev-parse` or it does not.
    return QStringLiteral("Inkwyn (Linux) %1 (%2), Qt %3")
        .arg(QLatin1String(SCRIVI_VERSION), QLatin1String(SCRIVI_COMMIT), QLatin1String(qVersion()));
}
} // namespace

int main(int argc, char* argv[])
{
    // ⚠️ Handled BEFORE QApplication is constructed, so `--version` works with no
    // display at all — over plain SSH, where there is no DISPLAY and a
    // QApplication would abort.
    for (int i = 1; i < argc; ++i) {
        const QString arg = QString::fromLocal8Bit(argv[i]);
        if (arg == QLatin1String("--version") || arg == QLatin1String("-v")) {
            std::printf("%s\n", buildStamp().toUtf8().constData());
            return 0;
        }
    }

    // QApplication (Widgets): the host shell is a QMainWindow, and the New Project
    // folder picker uses a Qt Widgets QFileDialog (ScriviBridge::chooseFolder).
    // SP-288: Qt WebEngine (the Arcade's EPUB Reader) shares GL contexts; it must be asked before the application exists.
    QCoreApplication::setAttribute(Qt::AA_ShareOpenGLContexts);
    // SP-289 live pass: GNOME on Wayland frames no Qt window (and Qt's own frame paints no shadow), so the Reader and the
    // Arcade ran together edge to edge. As an X11 window GNOME frames it, shadow and all. A QT_QPA_PLATFORM already set wins.
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM") && qgetenv("XDG_SESSION_TYPE") == "wayland" &&
        qgetenv("XDG_CURRENT_DESKTOP").contains("GNOME") && !qEnvironmentVariableIsEmpty("DISPLAY")) {
        qputenv("QT_QPA_PLATFORM", "xcb");
    }
    QApplication app(argc, argv);
    QApplication::setApplicationName(QStringLiteral("Scrivi"));
    QApplication::setOrganizationName(QStringLiteral("Caposoft"));
    // ✅ [SP-211] live pass: the dock showed a generic icon — GNOME matches a window to its launcher by the Wayland app id,
    // which Qt takes from the desktop file name (else the binary's, `scrivi_linux`). The launcher is `scrivi.desktop`
    // (docs/Scrivi_Linux_Rig_Setup_v0_1.md §5), its icon `scrivi` in the theme.
    QGuiApplication::setDesktopFileName(QStringLiteral("scrivi"));
    // EP-060 SP-243 Q8: the bundled Inkwyn icon, so a window has it with or without an installed theme icon; an installed
    // `scrivi` theme icon (the launcher's, [EP-056]) still wins where the theme provides one.
    QApplication::setWindowIcon(QIcon::fromTheme(QStringLiteral("scrivi"), GlyphIcon::appIcon()));
    // ✅ EP-048 S5a ([SP-182]): the bundled manuscript faces (compiled in from Resources/Fonts, `fonts.json`'s list).
    BundledFonts::registerAll();
    // ✅ EP-050 S4 ([SP-203]): Orca reads the manuscript as the page shows it, not as it is stored.
    ManuscriptAccessibility::install();
    // [SP-185] T-0612: the diagnostic log (~/.local/state/scrivi/scrivi.log) — from here to the end of the session.
    DiagnosticLog::start(buildStamp());
    // [SP-188] AC11: every GUI-thread core call that took time, touched a file or waited for the project's lock.
    ScriviBridge::guiCoreCallObserver() = [](const ScriviBridge::GuiCoreCall& c) {
        if (c.ms >= 1 || c.fileOps > 0 || c.lockWaitMs > 0) {
            DiagnosticLog::note(QStringLiteral("core: %1 %2 ms, %3 file ops, lock wait %4 ms")
                                    .arg(c.endpoint).arg(c.ms).arg(c.fileOps).arg(c.lockWaitMs));
        }
    };
    // [SP-197] rig: a background call only when it took time or waited, so a pile-up behind the lock shows in the log.
    ScriviBridge::workerCoreCallObserver() = [](const ScriviBridge::GuiCoreCall& c) {
        if (c.ms >= 100 || c.lockWaitMs >= 100) {
            DiagnosticLog::note(QStringLiteral("core: %1 %2 ms, %3 file ops, lock wait %4 ms")
                                    .arg(c.endpoint).arg(c.ms).arg(c.fileOps).arg(c.lockWaitMs));
        }
    };

    // ⚠️ [SP-146] T-0558 — Linux's FIRST app-level state owner.
    //
    // ⛔ BEFORE THIS, app-global state was LOCAL VARIABLES HERE: `appSupportRoot`
    // was resolved on this line and hand-threaded into the QML context,
    // `ScriviWindow` and `ShellController` SEPARATELY (Epic §The app-level owner).
    // ⚠️ That is why `OpenProjectRegistry` ended up on `EditorShell` in [SP-145] —
    // ⛔ there was nowhere else for app-global state to live.
    //
    // ✅ `env` is constructed ONCE and handed down by pointer. ⛔ It is NOT a
    // singleton: Apple constructs its `AppEnvironment` explicitly and passes it,
    // and making the ownership graph explicit is the point of this Epic.
    //
    // ⚠️ T-0558 IS MECHANICAL: `appSupportRoot` keeps its name and value, and every
    // existing consumer is handed the SAME string it was handed before. ✅ The
    // registry and session ownership arrive in T-0559; ⛔ nothing reads `env`'s
    // registry yet.
    AppEnvironment env(scrivi::linux_app::appSupportRoot());
    const QString  appSupportRoot = env.appSupportRoot();

    // Where the New Project folder picker opens by default. In the Docker/VNC
    // harness, /projects is a host-shared bind mount (see build-and-run.sh) — a
    // folder reachable from both macOS and the container. Prefer it when present
    // so users land in the shared drop-zone instead of the app's CWD; otherwise
    // fall back to $HOME.
    QString defaultProjectsFolder = QDir::homePath();
    if (QFileInfo("/projects").isDir()) {
        defaultProjectsFolder = QStringLiteral("/projects");
    }

    // ⚠️ [SP-146] T-0561 ([R-Q3]) — the launch window is its OWN window; project windows are created ON DEMAND by
    // `AppEnvironment::openProjectWindow()`, each editor-only. ✅ EP-066 (SP-254): that window is the Keep.
    auto* landingWindow = new LandingWindow(&env, defaultProjectsFolder);
    env.setLandingWindow(landingWindow);

    // Flush pending editor edits on every quit path (T-0239): the landing Quit
    // button's Qt.quit() reaches QApplication::quit() (above) → aboutToQuit fires
    // → we flush here. This is the reliable hook for the Docker/VNC foreground quit;
    // the window's closeEvent covers the window-X path too.
    // ⚠️ [SP-146] T-0560 — R7: QUIT FLUSHES **EVERY** SESSION, NOT ONE.
    //
    // ⛔ THIS HOOK USED TO BE `&window, &ScriviWindow::flushEditor` — SINGULAR BY
    // CONSTRUCTION. ⚠️ It bound quit to the ONE window `main()` holds, so with N
    // windows it would have flushed that one and SILENTLY DROPPED the edits in
    // every other. ✅ Now it asks the app environment, which flushes each open
    // window in turn.
    QObject::connect(&app, &QCoreApplication::aboutToQuit,
                     &app, [&env] { env.flushAllWindows(); });

    // ShellController is the Keep → editor boundary (it was the QML's, before EP-066).
    // ⚠️ [SP-146] T-0561 — parented to the LANDING window (it is the QML's host),
    // ⛔ no longer to a project window. ✅ `env` carries R3 and window creation:
    // `openEditor` is the single funnel every open flow reaches.
    auto* shell = new ShellController(/*window=*/nullptr, appSupportRoot, &env);
    shell->setParent(landingWindow);
    landingWindow->setShell(shell);
    // ⚠️ [SP-146] T-0561 — each PROJECT window is given the shell controller when
    // it is created (`AppEnvironment::openProjectWindow`), so `File ▸ New`/`Open`
    // from any window can drive the Keep's flow.
    env.setShellController(shell);

    // ⚠️ [SP-146] T-0561 — the app starts on LANDING, with no project window.
    // ✅ Each project window registers itself when its project finishes loading
    // (`ScriviWindow::showEditor`'s `loadFinished` handler).
    // ⚠️ [I-0265] — at its remembered size, not always 820×560.
    landingWindow->showRestored();

    // ⚠️ [SP-147] T-0567 — R4: REOPEN WHAT WAS OPEN AT THE LAST QUIT.
    // ✅ After Landing and the shell controller exist, so each restored window is
    // wired exactly like one opened from Landing. ⛔ The R6 guard lives inside
    // `AppEnvironment::projectsToRestore()`: a headless run (`QT_QPA_PLATFORM=
    // offscreen`) or `SCRIVI_NO_RESTORE` opens NOTHING and leaves `session.ini` intact.
    // SP-258 Q8: only Resume previous workspace (the default) brings the project windows back.
    env.restoreSession(landingWindow->keep()->startupBehavior() == QLatin1String("resumeWorkspace"));   // a project left in Focus: always
    // [SP-231] D2 Q2 (Apple: foregrounding reconnects): coming back to the app re-checks every project's worlds, so a
    // drive plugged back in needs no click.
    QObject::connect(&app, &QGuiApplication::applicationStateChanged, &app, [&env](Qt::ApplicationState state) {
        if (state == Qt::ApplicationActive) { env.reconnectWorlds(); }
    });
    const int exitCode = app.exec();
    DiagnosticLog::stop(exitCode);   // "session ended": its absence means the app crashed or was killed
    return exitCode;
}

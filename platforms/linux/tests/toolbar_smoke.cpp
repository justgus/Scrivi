// toolbar_smoke.cpp — [SP-232] (EP-059 F1, T-0694): every Linux project window has the Mac's toolbar, and every item on it is
// the menus' own action.
//
// A REAL project window through `AppEnvironment`, and the Landing window.
//
// ✅ What it proves:
//   §1 the toolbar is on the project window, with the Mac's items in its order (EP-060 SP-243: 8, View leading), the word
//      under each ([SP-232] Q2);
//   §2 each button IS its menu item's action; each drop-down holds the menus' own actions; the Q3 names in the menus;
//   §3 a toggle on the toolbar changes the pane and the menu's check; a Navigate item moves the caret;
//   §4 a narrow window moves items behind the overflow button; View ▸ Show Toolbar hides and shows it (Q5);
//   §5 the Landing window has none (its Show Toolbar greyed); Close Project takes the toolbar with the project.
//
//   argv[1] = a scratch directory; $XDG_DATA_HOME drives appSupportRoot; Qt offscreen.

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "EditorShell.hpp"
#include "LandingWindow.hpp"
#include "ManuscriptEditor.hpp"
#include "ManuscriptTypography.hpp"
#include "SceneInspector.hpp"
#include "ScriviBridge.hpp"
#include "ScriviWindow.hpp"
#include "TimelinePanel.hpp"

#include <QAction>
#include <QApplication>
#include <QDir>
#include <QImage>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPointer>
#include <QProxyStyle>
#include <QTest>
#include <QTimer>
#include <QTextCursor>
#include <QToolBar>
#include <QToolButton>

#include <cstdio>
#include <functional>

namespace {

int failures = 0;

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

// The menu bar's action with this text (submenus searched), or nullptr.
QAction* menuAction(QMenuBar* bar, const QString& text)
{
    std::function<QAction*(const QList<QAction*>&)> find = [&](const QList<QAction*>& actions) -> QAction* {
        for (QAction* a : actions) {
            if (a->text() == text) { return a; }
            if (a->menu() != nullptr) {
                if (QAction* inner = find(a->menu()->actions())) { return inner; }
            }
        }
        return nullptr;
    };
    return find(bar->actions());
}

ScriviWindow* opened(AppEnvironment& env, const QString& id)
{
    for (int i = 0; i < 3000 && env.windows().window(id) == nullptr; ++i) { QTest::qWait(10); }
    QTest::qWait(100);
    return env.windows().window(id);
}

QStringList shownPanels(ScriviWindow* w)
{
    QStringList out;
    for (const char* name : {"projectToolbar", "navigatorSearch", "editorTitle"}) {
        if (w->findChild<QWidget*>(QString::fromLatin1(name))->isVisible()) { out << QString::fromLatin1(name); }
    }
    if (w->findChild<SceneInspector*>()->isVisible()) { out << QStringLiteral("inspector"); }
    if (w->findChild<TimelinePanel*>()->isVisible()) { out << QStringLiteral("timeline"); }
    return out;
}

// SP-315 (T-0556, T-0982, T-0983) — Focus Mode. `first`: begin and end it, then quit in it; else the next launch.
void focusMode(AppEnvironment& env, ScriviBridge& bridge, const QString& scratch, const QString& appSupport, bool first)
{
    QStringList ids;
    for (const QString& name : {QStringLiteral("One"), QStringLiteral("Two")}) {
        const QString dir = scratch + QLatin1Char('/') + name + QStringLiteral(".inkwyn");
        if (!first) {
            ids << bridge.openProject(dir, appSupport).value(QStringLiteral("projectID")).toString();
            bridge.closeProject(dir);
            continue;
        }
        ids << bridge.createProject(dir, appSupport, name, name.toLower()).value(QStringLiteral("projectID")).toString();
        bridge.closeProject(dir);
        env.openProjectWindow(dir, name, {}, ids.last());
        opened(env, ids.last());
    }
    if (!first) { env.restoreSession(/*everything=*/true); }
    ScriviWindow* one = opened(env, ids.at(0));
    ScriviWindow* two = opened(env, ids.at(1));
    if (one == nullptr || two == nullptr) { check(false, QStringLiteral("Focus: both projects are open")); return; }
    auto* act = one->findChild<QAction*>(QStringLiteral("focusAction"));
    QAction* keep = one->findChild<QAction*>(QStringLiteral("theKeepAction"));
    QAction* timelineItem = menuAction(one->menuBar(), QStringLiteral("Show Timeline"));
    const QStringList all = {QStringLiteral("projectToolbar"), QStringLiteral("navigatorSearch"), QStringLiteral("editorTitle"),
                             QStringLiteral("inspector")};   // the Timeline is hidden by the writer, below
    auto inFocus = [&](const QString& when) {
        check(env.focusWindow() == one && one->isFullScreen() && one->isVisible() && !two->isVisible(),
              when + QStringLiteral(": the project is full screen and the other's window is hidden"));
        check(shownPanels(one).isEmpty() && one->menuBar()->height() == 0,
              when + QStringLiteral(": only the manuscript shows (%1)").arg(shownPanels(one).join(QLatin1Char(' '))));
        check(act->text() == QStringLiteral("End Focus") && act->isEnabled() && !keep->isEnabled() && !timelineItem->isEnabled()
                  && !menuAction(one->menuBar(), QStringLiteral("Open Project…"))->isEnabled(),
              when + QStringLiteral(": End Focus is offered; the ways elsewhere and the panels are grey"));
    };
    auto ended = [&](const QString& when) {
        QTest::qWait(100);
        check(!env.inFocus() && !one->isFullScreen() && two->isVisible(), when + QStringLiteral(": the windows are back"));
        check(shownPanels(one) == all && one->menuBar()->height() > 0,
              when + QStringLiteral(": exactly the panels that showed before (%1)").arg(shownPanels(one).join(QLatin1Char(' '))));
        check(act->text() == QStringLiteral("Begin Focus") && keep->isEnabled() && timelineItem->isEnabled() && !timelineItem->isChecked(),
              when + QStringLiteral(": the menus are back"));
        check(env.sessionStore().focusProject().isEmpty(), when + QStringLiteral(": nothing is remembered"));
    };
    if (!first) {
        inFocus(QStringLiteral("relaunched"));
        act->trigger();
        ended(QStringLiteral("relaunched, ended"));
        return;
    }
    timelineItem->trigger();   // off, before Focus: it must stay off after
    one->resize(1300, 800);
    QTest::qWait(100);
    const QList<int> panes = one->editorShell()->paneSizes();
    act->trigger();
    QTest::qWait(100);
    inFocus(QStringLiteral("begun"));
    // The top edge brings the menu bar down.
    QEvent enter(QEvent::Enter);
    QApplication::sendEvent(one->findChild<QWidget*>(QStringLiteral("focusTopEdge")), &enter);
    QTest::qWait(20);
    check(one->menuBar()->height() > 0, QStringLiteral("the pointer at the top edge brings the menu bar down"));
    // Another project: Stay in Focus, then End Focus and Open.
    auto openTwo = [&](const QString& button) {
        QTimer::singleShot(50, one, [button] {
            for (QWidget* top : QApplication::topLevelWidgets()) {
                if (auto* box = qobject_cast<QMessageBox*>(top)) {
                    for (QAbstractButton* b : box->buttons()) { if (b->text() == button) { b->click(); return; } }
                }
            }
        });
        return env.openProjectWindow(scratch + QStringLiteral("/Two.inkwyn"), QStringLiteral("Two"), {}, ids.at(1));
    };
    check(openTwo(QStringLiteral("Stay in Focus")) == nullptr && env.inFocus(), QStringLiteral("Stay in Focus stays"));
    check(openTwo(QStringLiteral("End Focus and Open")) == two, QStringLiteral("End Focus and Open opens it"));
    ended(QStringLiteral("ended"));
    check(one->editorShell()->paneSizes() == panes, QStringLiteral("the panels have their old widths"));
    // Leaving full screen the desktop's own way.
    act->trigger();
    one->showNormal();
    for (int i = 0; i < 200 && env.inFocus(); ++i) { QTest::qWait(10); }
    ended(QStringLiteral("left full screen"));
    act->trigger();
    env.quitApplication();
    check(env.sessionStore().focusProject() == ids.at(0), QStringLiteral("quitting in Focus remembers it"));
}

}   // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) {
        std::fprintf(stderr, "usage: toolbar_smoke <scratchDir>\n");
        return 2;
    }
    BundledFonts::registerAll();
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString appSupport = scrivi::linux_app::appSupportRoot();
    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Scrivi"), appSupport);
    if (argc > 2) {
        {
            AppEnvironment env(appSupport);
            focusMode(env, bridge, scratch, appSupport, QByteArray(argv[2]) == "focus");
        }
        if (failures == 0) { std::printf("focus-ok\n"); }
        return failures == 0 ? 0 : 1;
    }
    const QString dir = scratch + QStringLiteral("/toolbar.inkwyn");
    const QString projectID = bridge.createProject(dir, appSupport, QStringLiteral("Toolbar"), QStringLiteral("toolbar"))
                                  .value(QStringLiteral("projectID")).toString();
    bridge.closeProject(dir);

    AppEnvironment env(appSupport);
    QPointer<ScriviWindow> w = env.openProjectWindow(dir, QStringLiteral("Toolbar"), {}, projectID);
    for (int i = 0; i < 3000 && env.windows().window(projectID) != w; ++i) {
        QTest::qWait(10);
    }
    check(env.windows().window(projectID) == w, QStringLiteral("project window loaded"));
    w->resize(1400, 700);
    w->raiseToFront();
    QTest::qWait(200);
    EditorShell* shell = w->editorShell();
    QMenuBar* menus = w->menuBar();

    // ── §1 the items, in the Mac's order ──────────────────────────────────────────────────────────────────────────────
    auto* bar = w->findChild<QToolBar*>(QStringLiteral("projectToolbar"));
    check(bar != nullptr && bar->isVisible(), QStringLiteral("§1 the project window has its toolbar"));
    if (bar == nullptr) {
        std::printf("%d failure(s)\n", failures);
        return 1;
    }
    check(bar->toolButtonStyle() == Qt::ToolButtonTextUnderIcon && !bar->isMovable(), QStringLiteral("§1 words under icons, fixed"));
    auto word = [bar](QAction* a) {
        auto* button = qobject_cast<QToolButton*>(bar->widgetForAction(a));
        return button != nullptr && button->menu() != nullptr ? button->text() : a->iconText();
    };
    QStringList words;
    for (QAction* a : bar->actions()) { words << word(a); }
    // EP-060 SP-243: the Mac's [SP-242] shape — 8 items, View leading.
    const QStringList expected = {QStringLiteral("View"), QStringLiteral("Worlds"), QStringLiteral("Navigate"),
                                  QStringLiteral("New"), QStringLiteral("Merge"), QStringLiteral("Import/Export"),
                                  QStringLiteral("Tools"), QStringLiteral("Close Project")};
    check(words == expected, QStringLiteral("§1 the items: %1").arg(words.join(QStringLiteral(" | "))));

    // ── §2 the menus' own actions ──────────────────────────────────────────────────────────────────────────────────────
    const QList<QAction*> items = bar->actions();
    if (items.size() == expected.size()) {
        check(items.at(1) == menuAction(menus, QStringLiteral("Manage Worlds…"))
                  && items.at(7) == menuAction(menus, QStringLiteral("Close Project")),
              QStringLiteral("§2 Worlds and Close Project are the menus' own actions"));
    }
    auto dropDown = [bar](const char* name) {
        auto* button = bar->findChild<QToolButton*>(QString::fromLatin1(name));
        return button != nullptr ? button->menu() : nullptr;
    };
    auto holds = [&](const char* name, const QStringList& texts) {
        QMenu* m = dropDown(name);
        bool all = m != nullptr;
        for (const QString& t : texts) {
            all = all && m->actions().contains(menuAction(menus, t));
        }
        check(all, QStringLiteral("§2 %1 holds the menus' %2").arg(QString::fromLatin1(name), texts.join(QStringLiteral(", "))));
    };
    holds("toolbarView", {QStringLiteral("Show Scene Navigator"), QStringLiteral("Show Inspector"), QStringLiteral("Show Timeline"),
                          QStringLiteral("Show World Warnings"), QStringLiteral("Show Markup Hints"), QStringLiteral("Show Buffers")});
    holds("toolbarNavigate", {QStringLiteral("Go to Scene Start"), QStringLiteral("Go to Scene End"),
                              QStringLiteral("Go to Chapter Start"), QStringLiteral("Go to Chapter End"),
                              QStringLiteral("Go to Manuscript Start"), QStringLiteral("Go to Manuscript End")});
    holds("toolbarNew", {QStringLiteral("New Scene"), QStringLiteral("New Chapter")});
    holds("toolbarMerge", {QStringLiteral("Merge Scene with Previous"), QStringLiteral("Merge Chapter with Previous")});
    holds("toolbarTools", {QStringLiteral("Project Settings…"), QStringLiteral("Settings…"),
                           QStringLiteral("Stale History Branches…"), QStringLiteral("About Inkwyn")});
    // Each drop-down opens with its header (its own word), then a rule; no Qt drop-down arrow; a glyph on every button.
    for (const char* name : {"toolbarView", "toolbarNavigate", "toolbarNew", "toolbarMerge", "toolbarImportExport", "toolbarTools"}) {
        auto* button = bar->findChild<QToolButton*>(QString::fromLatin1(name));
        QMenu* m = button != nullptr ? button->menu() : nullptr;
        const QList<QAction*> acts = m != nullptr ? m->actions() : QList<QAction*>();
        check(acts.size() > 2 && acts.at(0)->text() == button->text() && !acts.at(0)->icon().isNull() && acts.at(1)->isSeparator(),
              QStringLiteral("§2 %1 opens with its header and a rule").arg(QString::fromLatin1(name)));
        check(button != nullptr && !button->icon().isNull() && button->styleSheet().contains(QStringLiteral("menu-indicator")),
              QStringLiteral("§2 %1 has its glyph and no Qt arrow").arg(QString::fromLatin1(name)));
    }
    check(!items.value(1)->icon().isNull() && !items.value(7)->icon().isNull(), QStringLiteral("§2 Worlds and Close have glyphs"));
    // Import/Export: an Import submenu with File ▸ Import's items, an Export submenu with File ▸ Export's and Copy as HTML.
    QMenu* io = dropDown("toolbarImportExport");
    QMenu* importSub = nullptr;
    QMenu* exportSub = nullptr;
    for (QAction* a : io != nullptr ? io->actions() : QList<QAction*>()) {
        if (a->menu() != nullptr && a->menu()->title() == QStringLiteral("Import")) { importSub = a->menu(); }
        if (a->menu() != nullptr && a->menu()->title() == QStringLiteral("Export")) { exportSub = a->menu(); }
    }
    check(importSub != nullptr && importSub->actions().contains(menuAction(menus, QStringLiteral("Manuscript…")))
              && !importSub->icon().isNull(),
          QStringLiteral("§2 Import/Export ▸ Import holds File ▸ Import's items, with its glyph"));
    check(exportSub != nullptr && exportSub->actions().contains(menuAction(menus, QStringLiteral("Copy as HTML")))
              && !exportSub->icon().isNull(),
          QStringLiteral("§2 Import/Export ▸ Export holds Copy as HTML, with its glyph"));
    check(menuAction(menus, QStringLiteral("Split Scene")) == nullptr && menuAction(menus, QStringLiteral("Merge Scene")) == nullptr,
          QStringLiteral("§2 Q3: the Linux names are gone from the menus"));

    // ── §3 they act ────────────────────────────────────────────────────────────────────────────────────────────────────
    QAction* inspectorMenu = menuAction(menus, QStringLiteral("Show Inspector"));
    const bool before = shell->isInspectorVisible();
    inspectorMenu->trigger();   // the View drop-down's item IS this action (§2)
    check(shell->isInspectorVisible() != before && inspectorMenu->isChecked() == shell->isInspectorVisible(),
          QStringLiteral("§3 View ▸ Show Inspector toggles the pane and the menu's check"));
    inspectorMenu->trigger();
    auto* editor = shell->findChild<ManuscriptEditor*>();
    QTextCursor c(editor->document());
    c.movePosition(QTextCursor::End);
    editor->setTextCursor(c);
    QTest::keyClicks(editor, QStringLiteral("Some words."));   // a new project's scene is empty: start and end are one place
    const int end = editor->textCursor().position();
    menuAction(menus, QStringLiteral("Go to Manuscript Start"))->trigger();   // reached through Navigate's drop-down
    check(dropDown("toolbarNavigate")->actions().contains(menuAction(menus, QStringLiteral("Go to Manuscript Start")))
              && editor->textCursor().position() < end,
          QStringLiteral("§3 Navigate ▸ Manuscript Start moves the caret (%1 → %2)").arg(end).arg(editor->textCursor().position()));

    // ── §4 overflow; View ▸ Show Toolbar ──────────────────────────────────────────────────────────────────────────────
    w->resize(420, 700);
    QTest::qWait(100);
    auto* overflow = bar->findChild<QToolButton*>(QStringLiteral("qt_toolbar_ext_button"));
    check(overflow != nullptr && overflow->isVisible(), QStringLiteral("§4 a narrow window: the overflow button"));
    // The live pass: the theme's icon drew nothing. Ours must put ink on the button.
    bool inked = false;
    if (overflow != nullptr) {
        const QImage img = overflow->icon().pixmap(32, 32).toImage();
        for (int y = 0; y < img.height() && !inked; ++y) {
            for (int x = 0; x < img.width() && !inked; ++x) { inked = qAlpha(img.pixel(x, y)) > 0; }
        }
    }
    check(inked && overflow != nullptr && qobject_cast<QProxyStyle*>(overflow->style()) != nullptr,
          QStringLiteral("§4 the overflow button draws the app's own glyph (menu.expansion), never blank"));
    w->resize(1400, 700);
    QTest::qWait(50);
    auto* showToolbar = w->findChild<QAction*>(QStringLiteral("showToolbarAction"));
    check(showToolbar != nullptr && showToolbar->isChecked(), QStringLiteral("§4 View ▸ Show Toolbar is on"));
    if (showToolbar != nullptr) {
        showToolbar->trigger();
        check(!bar->isVisible() && !showToolbar->isChecked(), QStringLiteral("§4 unchecked: no toolbar"));
        showToolbar->trigger();
        check(bar->isVisible(), QStringLiteral("§4 checked: the toolbar again"));
    }

    // ── §5 Landing; Close Project ─────────────────────────────────────────────────────────────────────────────────────
    LandingWindow landing(&env, QString());
    auto* landingShowToolbar = landing.findChild<QAction*>(QStringLiteral("showToolbarAction"));
    check(landing.findChild<QToolBar*>() == nullptr && landingShowToolbar != nullptr && !landingShowToolbar->isEnabled(),
          QStringLiteral("§5 the Landing window has no toolbar, and Show Toolbar greyed ([SP-216]: one menu bar)"));
    QPointer<QToolBar> guard(bar);
    items.at(7)->trigger();   // Close Project
    for (int i = 0; i < 300 && !guard.isNull() && guard->isVisible(); ++i) {
        QTest::qWait(10);
    }
    check(guard.isNull() || !guard->isVisible(), QStringLiteral("§5 Close Project takes the toolbar with the project"));

    if (failures == 0) {
        std::printf("toolbar-ok\n");
        return 0;
    }
    std::printf("%d failure(s)\n", failures);
    return 1;
}

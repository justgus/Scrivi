// keep_smoke — EP-066 S1 (SP-254, T-0742–T-0745): the Keep window on Linux, offscreen, through the real LandingWindow.
//
//   §1 the first launch admits the recents (the unreadable one too, dimmed) and then no recents list exists (Q4)
//   §2 a Folio per work from its summary and construction; each named to AT-SPI (L3, L13)
//   §3 the four destinations (L1)
//   §4 what admits: Add a Work admits, opening an existing work does not, admitting twice moves nothing,
//      cancelling Begin a Story changes nothing (L2, Q3)
//   §5 form and the bar: notches 2/1/0, the bar, the suggestion (L4)
//   §6 a placeholder takes its real ID once its project can be read (Q4)
//   §7 SP-255 (T-0746–T-0749): a click is no undo entry; a drag, a rummage, Ctrl+wheel, a size, Z and Remove from the Keep are
//      each ONE entry, undone and redone exactly (read back from keep.json); the Keep window's Edit ▸ Undo names it
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "KeepSurface.hpp"
#include "LandingWindow.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QApplication>
#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QStackedWidget>
#include <QUndoStack>
#include <QWheelEvent>
#include <QTest>
#include <QTimer>

#include <cstdio>

namespace {

int failures = 0;

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

QByteArray readAll(const QString& path)
{
    QFile f(path);
    return f.open(QIODevice::ReadOnly) ? f.readAll() : QByteArray();
}

KeepModel::Work workFor(KeepModel* keep, const QString& id)
{
    for (const KeepModel::Work& w : keep->surfaceWorks()) {
        if (w.projectID == id) { return w; }
    }
    return {};
}

// The Keep's refreshes are off the UI thread: wait until every card is read and no growth is still showing.
bool settled(KeepModel* keep, int works)
{
    return QTest::qWaitFor([&] {
        if (keep->surfaceWorks().size() != works) { return false; }
        for (const KeepModel::Work& w : keep->surfaceWorks()) {
            if (keep->card(w.projectID).state == KeepModel::CardState::Loading) { return false; }
        }
        return true;
    }, 15000);
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) {
        std::fprintf(stderr, "usage: keep_smoke <scratchDir>\n");
        return 2;
    }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString appSupport = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(appSupport);
    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Keep Tester"), appSupport);

    const QString first = scratch + QStringLiteral("/first.inkwyn");
    const QString firstID = bridge.createProject(first, appSupport, QStringLiteral("The First Work"), QStringLiteral("first"))
                                .value(QStringLiteral("projectID")).toString();
    const QString away = scratch + QStringLiteral("/away.inkwyn");   // on a drive that is not here
    QFile recents(QDir(appSupport).filePath(QStringLiteral("recents.json")));
    recents.open(QIODevice::WriteOnly);
    recents.write(QJsonDocument(QJsonArray{QJsonObject{{"path", first}, {"title", "The First Work"}},
                                           QJsonObject{{"path", away}, {"title", "Away"}}}).toJson());
    recents.close();

    // ── §1 the first launch ────────────────────────────────────────────────────────────────────────────────────────────
    AppEnvironment env(appSupport);
    LandingWindow keepWindow(&env, scratch);
    env.setLandingWindow(&keepWindow);
    keepWindow.show();
    KeepModel* keep = keepWindow.keep();
    check(settled(keep, 2), QStringLiteral("§1 both recents admitted (%1 works)").arg(keep->surfaceWorks().size()));
    check(QFile::exists(QDir(appSupport).filePath(QStringLiteral("keep.json"))), QStringLiteral("§1 keep.json written"));
    check(!QFile::exists(recents.fileName()), QStringLiteral("§1 recents.json gone: no recents list remains"));
    const QString placeholder = KeepModel::kPlaceholderPrefix + away;
    check(keep->card(firstID).state == KeepModel::CardState::Ready, QStringLiteral("§1 the readable work is ready"));
    check(keep->card(placeholder).state == KeepModel::CardState::Unavailable && !keep->card(placeholder).reason.isEmpty(),
          QStringLiteral("§1 the unreadable one is admitted, unavailable, with a reason"));

    // ── §2 the Folio and AT-SPI ────────────────────────────────────────────────────────────────────────────────────────
    check(keep->card(firstID).summary.value(QStringLiteral("title")).toString() == QStringLiteral("The First Work"),
          QStringLiteral("§2 the card carries the summary's title"));
    check(keep->folio(firstID).value(QStringLiteral("primary")).toMap().value(QStringLiteral("envelopeHeight")).toInt()
              == KeepModel::kNascentHeight,
          QStringLiteral("§2 a work with no words: the nascent 3:2 envelope"));
    auto* surface = keepWindow.findChild<KeepSurface*>();
    QAccessibleInterface* a = QAccessible::queryAccessibleInterface(surface);
    check(a != nullptr && a->childCount() == 2, QStringLiteral("§2 two Folios to AT-SPI"));
    bool named = false;
    for (int i = 0; a != nullptr && i < a->childCount(); ++i) {
        named = named || a->child(i)->text(QAccessible::Name) == QStringLiteral("The First Work");
    }
    check(named, QStringLiteral("§2 a Folio is named by its title"));
    keep->select(firstID);
    check(keep->selectedID() == firstID, QStringLiteral("§2 select"));

    // ── §3 destinations ───────────────────────────────────────────────────────────────────────────────────────────────
    auto* stack = keepWindow.findChild<QStackedWidget*>();
    keepWindow.setDestination(LandingWindow::Destination::Hall);
    check(stack->currentIndex() == 1, QStringLiteral("§3 the Hall shows its placeholder"));
    keepWindow.setDestination(LandingWindow::Destination::Keep);
    check(stack->currentIndex() == 0, QStringLiteral("§3 back to the Keep"));

    // ── §4 what admits ────────────────────────────────────────────────────────────────────────────────────────────────
    const QString keepPath = QDir(appSupport).filePath(QStringLiteral("keep.json"));
    const QString second = scratch + QStringLiteral("/second.inkwyn");
    const QString secondID = bridge.createProject(second, appSupport, QStringLiteral("Second"), QStringLiteral("second"))
                                 .value(QStringLiteral("projectID")).toString();
    QByteArray before = readAll(keepPath);
    keepWindow.openPath(second, false);   // File ▸ Open: opens, never admits (Q3)
    QTest::qWait(1500);
    check(readAll(keepPath) == before, QStringLiteral("§4 opening an existing work does not admit it"));
    keepWindow.openPath(second, true);   // Add a Work ▸ Inkwyn Project…
    check(settled(keep, 3), QStringLiteral("§4 Add a Work admits"));
    const KeepModel::Work admitted = workFor(keep, secondID);
    check(admitted.x > 300 && admitted.x < 1100 && admitted.y > 200 && admitted.y < 700,
          QStringLiteral("§4 the newcomer goes near the centre (%1, %2)").arg(admitted.x).arg(admitted.y));
    before = readAll(keepPath);
    keep->admit(secondID, second);
    QTest::qWait(500);
    check(readAll(keepPath) == before, QStringLiteral("§4 admitting it again moves nothing"));
    QTimer::singleShot(200, [] { if (QWidget* m = QApplication::activeModalWidget()) { m->close(); } });
    keepWindow.beginStory();
    QTest::qWait(300);
    check(readAll(keepPath) == before, QStringLiteral("§4 cancelling Begin a Story changes nothing"));

    // ── §5 form and the bar ───────────────────────────────────────────────────────────────────────────────────────────
    const auto notches = [&] {
        return keep->folio(secondID).value(QStringLiteral("primary")).toMap().value(QStringLiteral("notches")).toList().size();
    };
    const auto formIs = [&](const QString& f) {
        return QTest::qWaitFor([&] {
            return keep->card(secondID).summary.value(QStringLiteral("form")).toString() == f
                && keep->folio(secondID).value(QStringLiteral("form")).toString() == f;
        }, 15000);
    };
    keep->setLiterary(secondID, {{QStringLiteral("form"), QStringLiteral("shortStory")}});
    check(formIs(QStringLiteral("shortStory")) && notches() == 2, QStringLiteral("§5 a short story: two notches"));
    keep->setLiterary(secondID, {{QStringLiteral("form"), QStringLiteral("novella")}});
    check(formIs(QStringLiteral("novella")) && notches() == 1, QStringLiteral("§5 a novella: one"));
    keep->setLiterary(secondID, {{QStringLiteral("form"), QStringLiteral("novel")}});
    check(formIs(QStringLiteral("novel")) && notches() == 0, QStringLiteral("§5 a novel: none"));
    keep->setLiterary(secondID, {{QStringLiteral("bar"), 1234}});
    check(QTest::qWaitFor([&] { return keep->card(secondID).summary.value(QStringLiteral("bar")).toInt() == 1234; }, 15000),
          QStringLiteral("§5 Change the Bar…"));

    // ── §5b growth (L5): words written while the Keep was away grow the Folio; past the bar, another volume ─────────────
    {
        const QVariantMap opened = bridge.openProject(second, appSupport);
        const QVariantMap scene = opened.value(QStringLiteral("scenes")).toList().value(0).toMap();
        QStringList body;
        for (int i = 0; i < 3000; ++i) { body << QStringLiteral("word"); }
        bridge.saveScene(secondID, second, appSupport, scene.value(QStringLiteral("sceneID")).toString(),
                         scene.value(QStringLiteral("metadataPath")).toString(),
                         scene.value(QStringLiteral("contentPath")).toString(), body.join(QLatin1Char(' ')), 0, 0, 0);
        bridge.closeProject(second);
    }
    keep->load();
    check(QTest::qWaitFor([&] {
              const QVariantMap f = keep->folio(secondID);
              return f.value(QStringLiteral("wordCount")).toInt() == 3000 && f.value(QStringLiteral("volumeCount")).toInt() >= 2;
          }, 15000),
          QStringLiteral("§5b 3,000 words past a 1,234 bar: grown, with further volumes (%1 words, %2 volumes)")
              .arg(keep->folio(secondID).value(QStringLiteral("wordCount")).toInt())
              .arg(keep->folio(secondID).value(QStringLiteral("volumeCount")).toInt()));
    check(keep->size(workFor(keep, secondID)).height() > KeepModel::kCardHeight,
          QStringLiteral("§5b the Folio is taller than a nascent one"));

    // ── §6 the placeholder takes its real ID ─────────────────────────────────────────────────────────────────────────
    const QString awayID = bridge.createProject(away, appSupport, QStringLiteral("Away"), QStringLiteral("away"))
                               .value(QStringLiteral("projectID")).toString();
    keep->load();
    check(QTest::qWaitFor([&] { return workFor(keep, awayID).projectID == awayID
                                    && workFor(keep, placeholder).projectID.isEmpty(); }, 15000),
          QStringLiteral("§6 the dimmed recents entry becomes its project once it can be read"));
    check(settled(keep, 3) && keep->card(awayID).state == KeepModel::CardState::Ready, QStringLiteral("§6 and is ready"));

    // ── §7 handling and spatial undo (SP-255) ─────────────────────────────────────────────────────────────────────────
    {
        QUndoStack* undo = keep->undoStack();
        // The core's truth: keep.json, read through the bridge, once the queued writes have landed.
        const auto core = [&](const QString& id) {
            for (const QVariant& v : bridge.keepGet(appSupport).value("keep").toMap().value("works").toList()) {
                const QVariantMap w = v.toMap();
                if (w.value("projectID").toString() == id) {
                    return QList<double>{w.value("x").toDouble(), w.value("y").toDouble(), w.value("scale", 1.0).toDouble(),
                                         w.value("z").toDouble()};
                }
            }
            return QList<double>{};
        };
        const auto becomes = [&](const QString& id, const QList<double>& want) {
            return QTest::qWaitFor([&] { return core(id) == want; }, 5000);
        };
        undo->clear();
        // A click selects and brings forward — never an entry (SP-248 Q1).
        const KeepModel::Work a = workFor(keep, firstID);
        QTest::mouseClick(surface, Qt::LeftButton, {}, surface->rectOf(a).center().toPoint());
        QTest::qWait(300);
        check(undo->count() == 0, QStringLiteral("§7 a click is not an undo entry"));

        // A drag: one entry; undo restores the place (and Z) exactly, redo the drag.
        const QList<double> before = core(awayID);
        keep->beginDrag(awayID);
        keep->dragTo(awayID, 300, 300);
        keep->endDrag();
        check(QTest::qWaitFor([&] { return core(awayID).value(0) == 300 && core(awayID).value(1) == 300; }, 5000)
                  && undo->count() == 1 && undo->undoText() == QStringLiteral("Move"),
              QStringLiteral("§7 a drag is one entry, \"Move\""));
        const QList<double> dragged = core(awayID);
        undo->undo();
        check(becomes(awayID, before), QStringLiteral("§7 undo restores the drag exactly (place and Z)"));
        undo->redo();
        check(becomes(awayID, dragged), QStringLiteral("§7 redo makes it again"));

        // A rummage: the drag onto another Folio, a shake — the other pushed aside, never Z — all one entry.
        const KeepModel::Work target = workFor(keep, firstID);
        const QList<double> t0 = core(firstID), d0 = core(awayID);
        const int entries = undo->index();
        keep->beginDrag(awayID);
        keep->dragTo(awayID, target.x, target.y);
        keep->rummage(awayID);
        keep->endDrag();
        QTest::qWait(400);
        const QList<double> t1 = core(firstID);
        check(!t1.isEmpty() && (t1[0] != t0[0] || t1[1] != t0[1]) && t1[3] == t0[3],
              QStringLiteral("§7 a rummage pushes the Folio under it aside in X and Y, never Z"));
        check(undo->index() == entries + 1, QStringLiteral("§7 the drag and its push: one entry"));
        undo->undo();
        check(becomes(firstID, t0) && becomes(awayID, d0), QStringLiteral("§7 one undo puts back both"));

        // Ctrl+wheel: a run of notches is ONE entry, 0.5 s after the last.
        const QPointF at = surface->rectOf(workFor(keep, firstID)).center();
        const QString top = surface->workAt(at);   // the wheel sizes the Folio on top there
        const QList<double> top0 = core(top);
        const int e0 = undo->index();
        for (int i = 0; i < 2; ++i) {
            QWheelEvent wheel(at, surface->mapToGlobal(at), QPoint(), QPoint(0, 120), Qt::NoButton, Qt::ControlModifier,
                              Qt::NoScrollPhase, false);
            QApplication::sendEvent(surface, &wheel);
        }
        check(QTest::qWaitFor([&] { return std::abs(core(top).value(2) - 1.21 * top0.value(2)) < 1e-9; }, 5000)
                  && undo->index() == e0 + 1 && undo->undoText() == QStringLiteral("Change Size"),
              QStringLiteral("§7 two Ctrl+wheel notches: ×1.21, one entry (scale %1, was %2, entries %3→%4 \"%5\", top \"%6\")")
                  .arg(core(top).value(2)).arg(top0.value(2)).arg(e0).arg(undo->count()).arg(undo->undoText(), top));
        undo->undo();
        check(becomes(top, top0), QStringLiteral("§7 undo restores the size and place"));

        // Bring to Front / Send to Back; Restore Default Size.
        keep->sendToBack(firstID);
        QTest::qWait(300);
        double lowest = 1e9;
        for (const KeepModel::Work& each : keep->surfaceWorks()) { lowest = std::min(lowest, core(each.projectID).value(3)); }
        check(core(firstID).value(3) == lowest && undo->undoText() == QStringLiteral("Send to Back"), QStringLiteral("§7 Send to Back"));
        undo->undo();
        check(becomes(firstID, t0), QStringLiteral("§7 undo restores Z"));
        keep->setScale(firstID, 2.0);
        QTest::qWait(300);
        keep->setScale(firstID, 1.0);
        QTest::qWait(300);
        check(core(firstID).value(2) == 1.0, QStringLiteral("§7 Restore Default Size"));

        // AT-SPI: the gestures' commands as actions (SP-255 Q4).
        QAccessibleInterface* s = QAccessible::queryAccessibleInterface(surface);
        QAccessibleInterface* f = nullptr;
        for (int i = 0; s != nullptr && i < s->childCount(); ++i) {
            if (s->child(i)->text(QAccessible::Name) == QStringLiteral("The First Work")) { f = s->child(i); }
        }
        QAccessibleActionInterface* act = f != nullptr ? f->actionInterface() : nullptr;
        const QList<double> m0 = core(firstID);
        check(act != nullptr && act->actionNames().contains(QStringLiteral("Move Right")), QStringLiteral("§7 AT-SPI offers Move Right"));
        if (act != nullptr) { act->doAction(QStringLiteral("Move Right")); }
        check(QTest::qWaitFor([&] { return core(firstID).value(0) == m0.value(0) + KeepModel::kNudge; }, 5000),
              QStringLiteral("§7 Move Right moves it 40 units"));

        // Remove from the Keep: a dimmed Folio, never found; Delete; undo brings it back exactly.
        const QString gone = QStringLiteral("gone-work");
        keep->admit(gone, scratch + QStringLiteral("/never-here.inkwyn"));
        check(QTest::qWaitFor([&] { return keep->card(gone).state == KeepModel::CardState::Unavailable; }, 5000),
              QStringLiteral("§7 a work that cannot be found is dimmed"));
        check(!surface->commandsFor(firstID).contains(QStringLiteral("Remove from the Keep")),
              QStringLiteral("§7 an available Folio offers no Remove from the Keep"));
        const QList<double> g0 = core(gone);
        keep->select(gone);
        surface->setFocus();
        QTest::keyClick(surface, Qt::Key_Delete);
        check(QTest::qWaitFor([&] { return core(gone).isEmpty(); }, 5000) && workFor(keep, gone).projectID.isEmpty(),
              QStringLiteral("§7 Delete removes the dimmed Folio"));
        // The Keep window's Edit ▸ Undo names it, and undoes it.
        QAction* undoAction = keepWindow.findChild<QAction*>(QStringLiteral("keepUndoAction"));
        QMenu* edit = keepWindow.menuBar()->actions().value(1)->menu();
        Q_EMIT edit->aboutToShow();
        check(undoAction != nullptr && undoAction->text() == QStringLiteral("Undo Remove from the Keep") && undoAction->isEnabled(),
              QStringLiteral("§7 Edit ▸ Undo is \"Undo Remove from the Keep\" (%1)").arg(undoAction ? undoAction->text() : QString()));
        Q_EMIT edit->aboutToHide();
        if (undoAction != nullptr) { undoAction->trigger(); }
        check(becomes(gone, g0) && QTest::qWaitFor([&] { return !workFor(keep, gone).projectID.isEmpty(); }, 5000),
              QStringLiteral("§7 undo brings it back exactly where it was"));
    }

    // KEEP_SMOKE_SHOT=<png>: the window as drawn, for a look (not an assertion).
    if (const QByteArray shot = qgetenv("KEEP_SMOKE_SHOT"); !shot.isEmpty()) {
        if (qEnvironmentVariableIsSet("KEEP_SMOKE_DARK")) {   // the Keep reads its scheme from the palette
            QPalette dark;
            dark.setColor(QPalette::Window, QColor(0x2d, 0x2d, 0x2d));
            dark.setColor(QPalette::WindowText, Qt::white);
            dark.setColor(QPalette::Text, Qt::white);
            dark.setColor(QPalette::Base, QColor(0x1e, 0x1e, 0x1e));
            dark.setColor(QPalette::Button, QColor(0x3a, 0x3a, 0x3a));
            dark.setColor(QPalette::ButtonText, Qt::white);
            QApplication::setPalette(dark);
        }
        keep->setLiterary(secondID, {{QStringLiteral("bar"), 6000}});   // half grown: the frontier shows
        (void)QTest::qWaitFor([&] { return keep->folio(secondID).value(QStringLiteral("bar")).toInt() == 6000; }, 15000);
        keepWindow.resize(1200, 760);
        QTest::qWait(300);
        keepWindow.grab().save(QString::fromLocal8Bit(shot));
    }
    if (failures == 0) { std::printf("keep-ok\n"); }
    return failures == 0 ? 0 : 1;
}

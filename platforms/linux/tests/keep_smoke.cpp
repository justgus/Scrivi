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
//   §9 SP-256 (T-0750–T-0752): onto and off the Shelf by menu and by drag (a cancelled drag changes nothing), reorder, Arrange
//      by…, growth held while shelved, Organize… (one entry, its choices remembered), the side, a spine's AT-SPI actions
//   §10 SP-257 (T-0754–T-0757): every available work gets a glyph; Another Symbol, a mode change, a cover
//      and Use This Design each add ONE History entry and never touch Edit ▸ Undo; a new glyph draws in; the style from
//      keep-preferences.json; the art on screen; AT-SPI names it and offers Another Symbol
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "KeepModel.hpp"
#include "KeepShelf.hpp"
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

    // ── §9 the Shelf and Organize… (SP-256) ───────────────────────────────────────────────────────────────────────────
    {
        QUndoStack* undo = keep->undoStack();
        auto* shelf = keepWindow.findChild<KeepShelf*>();
        check(shelf != nullptr && shelf->isVisible(), QStringLiteral("§9 the Shelf is there, never hidden"));
        const auto coreKeep = [&] { return bridge.keepGet(appSupport).value("keep").toMap(); };
        const auto coreShelf = [&] { return coreKeep().value("shelf").toStringList(); };
        const auto placeOf = [&](const QString& id) {
            for (const QVariant& v : coreKeep().value("works").toList()) {
                const QVariantMap w = v.toMap();
                if (w.value("projectID").toString() == id) {
                    return QList<double>{w.value("x").toDouble(), w.value("y").toDouble(), w.value("scale", 1.0).toDouble()};
                }
            }
            return QList<double>{};
        };
        const auto waitShelf = [&](const QStringList& want) {
            return QTest::qWaitFor([&] { return coreShelf() == want; }, 5000);
        };

        // Place on Shelf (the menu's): the front; off the Keep; one entry; undo puts it back exactly.
        const QList<double> p0 = placeOf(firstID);
        keep->placeOnShelf(firstID);
        check(waitShelf({firstID}) && workFor(keep, firstID).projectID.isEmpty() && undo->undoText() == QStringLiteral("Place on Shelf"),
              QStringLiteral("§9 Place on Shelf: on the Shelf, off the Keep, one entry"));
        undo->undo();
        check(waitShelf({}) && placeOf(firstID) == p0, QStringLiteral("§9 undo returns it exactly"));
        undo->redo();
        check(waitShelf({firstID}), QStringLiteral("§9 redo shelves it again"));

        // Return to the Keep: where it was, at its old scale, in front.
        keep->returnToKeep(firstID);
        check(waitShelf({}) && placeOf(firstID) == p0 && undo->undoText() == QStringLiteral("Return to the Keep"),
              QStringLiteral("§9 Return to the Keep: where it was, one entry"));

        // By drag: a Folio dragged onto the Shelf lands there; a drag that only passes over it changes nothing.
        surface->activateWindow();
        const auto dragTo = [&](const QString& id, const QPoint& global, bool back) {
            const QPoint from = surface->rectOf(workFor(keep, id)).center().toPoint();
            QTest::mousePress(surface, Qt::LeftButton, {}, from);
            QTest::mouseMove(surface, from + QPoint(20, 0));
            QTest::mouseMove(surface, surface->mapFromGlobal(global));
            if (back) { QTest::mouseMove(surface, from + QPoint(30, 10)); }
            QTest::mouseRelease(surface, Qt::LeftButton, {}, surface->mapFromGlobal(back ? surface->mapToGlobal(from + QPoint(30, 10)) : global));
        };
        const QPoint shelfMiddle = shelf->mapToGlobal(shelf->rect().center());
        dragTo(secondID, shelfMiddle, true);
        QTest::qWait(400);
        check(coreShelf().isEmpty() && !keep->shelfExpanded(), QStringLiteral("§9 a drag that leaves the Shelf again changes nothing, and it closes"));
        dragTo(secondID, shelfMiddle, false);
        check(waitShelf({secondID}), QStringLiteral("§9 a Folio dropped on the Shelf goes onto it (%1)").arg(coreShelf().join(',')));

        // Growth held while shelved (AC-K21): a change while it is there shows on its spine at once, on its Folio only on return.
        const int heldBar = keep->folio(secondID).value("bar").toInt();
        keep->setLiterary(secondID, {{"bar", 9000}});
        check(QTest::qWaitFor([&] { return keep->spine(secondID).value("bar").toInt() == 9000; }, 5000)
                  && keep->folio(secondID).value("bar").toInt() == heldBar,
              QStringLiteral("§9 shelved: the spine shows the change, the Folio waits"));
        keep->returnToKeep(secondID);
        check(QTest::qWaitFor([&] { return keep->folio(secondID).value("bar").toInt() == 9000; }, 5000),
              QStringLiteral("§9 back on the Keep, its Folio catches up"));

        // Reorder and Arrange by… — each one entry.
        keep->placeOnShelf(firstID);
        keep->placeOnShelf(secondID);   // the front: [second, first]
        check(waitShelf({secondID, firstID}), QStringLiteral("§9 the newest at the front"));
        keep->reorderShelf(secondID, 1);
        check(waitShelf({firstID, secondID}) && undo->undoText() == QStringLiteral("Reorder the Shelf"), QStringLiteral("§9 reorder"));
        undo->undo();
        check(waitShelf({secondID, firstID}), QStringLiteral("§9 undo restores the order"));
        keep->arrangeShelf(KeepModel::ShelfOrder::Title, false);   // "Second" < "The First Work"
        check(waitShelf({secondID, firstID}), QStringLiteral("§9 Arrange by Title (already in order: no entry needed)"));
        keep->arrangeShelf(KeepModel::ShelfOrder::Title, true);
        check(waitShelf({firstID, secondID}) && undo->undoText() == QStringLiteral("Arrange the Shelf"),
              QStringLiteral("§9 Arrange by Title, descending: one entry"));

        // A spine's AT-SPI actions.
        QAccessibleInterface* sa = QAccessible::queryAccessibleInterface(shelf);
        QAccessibleInterface* spine = nullptr;
        for (int i = 0; sa != nullptr && i < sa->childCount(); ++i) {
            if (sa->child(i)->text(QAccessible::Name) == QStringLiteral("Second")) { spine = sa->child(i); }
        }
        QAccessibleActionInterface* sact = spine != nullptr ? spine->actionInterface() : nullptr;
        check(sact != nullptr && sact->actionNames().contains(QStringLiteral("Return to the Keep"))
                  && sact->actionNames().contains(QStringLiteral("Move Up")),
              QStringLiteral("§9 a spine offers Return to the Keep and Move Up to AT-SPI"));
        if (sact != nullptr) { sact->doAction(QStringLiteral("Return to the Keep")); }
        check(waitShelf({firstID}), QStringLiteral("§9 AT-SPI's Return to the Keep returns it"));
        keep->returnToKeep(firstID);
        check(waitShelf({}), QStringLiteral("§9 the Shelf empty again"));

        // Ctrl+Shift+S: the Shelf opens with the keyboard there.
        keep->placeOnShelf(firstID);
        (void)waitShelf({firstID});
        keepWindow.activateWindow();
        (void)QTest::qWaitForWindowActive(&keepWindow);
        surface->setFocus();
        QTest::keyClick(surface, Qt::Key_S, Qt::ControlModifier | Qt::ShiftModifier);
        check(keep->shelfExpanded() && shelf->hasFocus() && shelf->selectedID() == firstID,
              QStringLiteral("§9 Ctrl+Shift+S opens the Shelf and focuses its first spine"));
        {   // The selected spine reads: its border is drawn round it, never over it (the Shelf's brush once filled it).
            (void)QTest::qWaitFor([&] { return keep->art(firstID).has_value(); }, 5000);
            QTest::qWait(400);   // the Shelf's opening settles
            const QPoint c = shelf->spineRect(firstID).value_or(QRectF()).center().toPoint();
            const QColor on = shelf->grab().toImage().pixelColor(c);
            shelf->clearFocus();   // the border is drawn only with the keyboard there
            QTest::qWait(50);
            const QColor off = shelf->grab().toImage().pixelColor(c);
            const int diff = std::abs(on.red() - off.red()) + std::abs(on.green() - off.green()) + std::abs(on.blue() - off.blue());
            check(!c.isNull() && diff <= 6, QStringLiteral("§9 a selected spine is not washed out (%1 vs %2)").arg(on.name(), off.name()));
            shelf->setFocus();
        }
        QTest::mouseClick(surface, Qt::LeftButton, {}, QPoint(5, surface->height() - 5));   // a click on the bare Keep
        check(!keep->shelfExpanded(), QStringLiteral("§9 a click on the Keep closes the open Shelf"));
        shelf->focusShelf();
        QTest::keyClick(shelf, Qt::Key_Escape);
        check(!keep->shelfExpanded() && surface->hasFocus(), QStringLiteral("§9 Escape gives the keyboard back to the Keep"));
        keep->returnToKeep(firstID);
        (void)waitShelf({});

        // The side: a preference, not an undo entry.
        const int entries = undo->index();
        keep->setShelfSide(QStringLiteral("left"));
        check(QTest::qWaitFor([&] { return coreKeep().value("shelfSide").toString() == QStringLiteral("left")
                                         && shelf->x() < keepWindow.width() / 2; }, 5000)
                  && undo->index() == entries,
              QStringLiteral("§9 the Shelf on the left; not an undo entry (side %1, x %2 of %3, entries %4→%5)")
                  .arg(coreKeep().value("shelfSide").toString()).arg(shelf->x()).arg(keepWindow.width()).arg(entries).arg(undo->index()));
        keep->setShelfSide(QStringLiteral("right"));

        // Organize…: one entry; its choices remembered; clear of the Shelf's strip.
        KeepModel::OrganizeOptions o;
        o.order = QStringLiteral("title");
        o.spacing = QStringLiteral("spacious");
        const int e0 = undo->index();
        keep->organize(o);
        check(QTest::qWaitFor([&] { return undo->index() == e0 + 1; }, 5000) && undo->undoText() == QStringLiteral("Organize"),
              QStringLiteral("§9 Organize… is one entry"));
        check(keep->organizeOptions().order == QStringLiteral("title") && keep->organizeOptions().spacing == QStringLiteral("spacious"),
              QStringLiteral("§9 Organize's choices are remembered"));
        bool clear = true;
        for (const KeepModel::Work& w : keep->surfaceWorks()) {
            clear = clear && keep->work(w.projectID).x + keep->size(keep->work(w.projectID)).width() <= KeepModel::kSurfaceWidth - KeepModel::kShelfReserve + 1;
        }
        check(clear, QStringLiteral("§9 Organize keeps clear of the Shelf's strip"));
        check(coreShelf().isEmpty(), QStringLiteral("§9 Organize never shelves"));
        // With the Shelf on the left, every Folio lands right of its strip — on a crowded Keep (30 stand-ins), so the strew
        // reaches the edges.
        QVariantList crowd, gone;
        for (int i = 0; i < 30; ++i) {
            const QString id = QStringLiteral("crowd-%1").arg(i);
            crowd.append(QVariantMap{{"op", "admit"}, {"projectID", id}, {"lastPath", scratch + "/none-" + id}, {"x", 10 * i}, {"y", 10 * i}});
            gone.append(QVariantMap{{"op", "remove"}, {"projectID", id}});
        }
        bridge.keepApply(appSupport, {{"op", "batch"}, {"ops", crowd}});
        keep->load();
        (void)QTest::qWaitFor([&] { return keep->surfaceWorks().size() >= 33; }, 5000);
        keep->setShelfSide(QStringLiteral("left"));
        const int e1 = undo->index();
        keep->organize(o);
        (void)QTest::qWaitFor([&] { return undo->index() == e1 + 1; }, 5000);
        bool rightOfStrip = true;
        for (const KeepModel::Work& w : keep->surfaceWorks()) { rightOfStrip = rightOfStrip && keep->work(w.projectID).x >= KeepModel::kShelfReserve - 1; }
        check(rightOfStrip, QStringLiteral("§9 with the Shelf on the left, Organize keeps every Folio right of its strip"));
        keep->setShelfSide(QStringLiteral("right"));
        QTest::qWait(300);
        bridge.keepApply(appSupport, {{"op", "batch"}, {"ops", gone}});
        keep->load();
        (void)QTest::qWaitFor([&] { return keep->surfaceWorks().size() < 33; }, 5000);
    }

    // ── §10 Folio artwork (SP-257) ───────────────────────────────────────────────────────────────────────────────────
    {
        QUndoStack* undo = keep->undoStack();
        const auto entries = [&](const QString& path) { return bridge.artworkHistory(path).value("entries").toList(); };
        const auto artID = [&](const QString& id) { const auto a = keep->art(id); return a ? a->entryID : QString(); };
        check(QTest::qWaitFor([&] { return entries(first).size() >= 1 && !artID(firstID).isEmpty(); }, 15000),
              QStringLiteral("§10 a work on the Keep is given a glyph automatically, and its Folio shows it"));
        check(QTest::qWaitFor([&] { return entries(second).size() >= 1 && !artID(secondID).isEmpty(); }, 15000),
              QStringLiteral("§10 an added work is given one too"));
        check(keep->artworkMode(firstID) == QStringLiteral("glyph"), QStringLiteral("§10 the automatic art is a glyph"));
        check(keep->art(firstID) && keep->art(secondID) && keep->art(firstID)->field != keep->art(secondID)->field,
              QStringLiteral("§10 two works, two colours"));

        // Another Symbol: one History entry at once, the new one drawn in, Edit ▸ Undo untouched (SP-250 Q6).
        const int u0 = undo->count(), u1 = undo->index();
        const qsizetype n0 = entries(first).size();
        const QString was = artID(firstID);
        keep->anotherSymbol(firstID);
        check(QTest::qWaitFor([&] { return keep->drawingIn(firstID).has_value(); }, 10000),
              QStringLiteral("§10 a new glyph draws itself in"));
        check(QTest::qWaitFor([&] { return !keep->drawingIn(firstID).has_value(); }, 2000),
              QStringLiteral("§10 and gives way to its image"));
        check(entries(first).size() == n0 + 1 && artID(firstID) != was && !artID(firstID).isEmpty(),
              QStringLiteral("§10 Another Symbol: exactly one History entry, shown at once (%1 → %2)").arg(n0).arg(entries(first).size()));
        check(undo->count() == u0 && undo->index() == u1, QStringLiteral("§10 Another Symbol is not on Edit ▸ Undo"));

        // Generated Design, then Another Symbol stays in that mode.
        keep->newArtwork(firstID, true);
        check(QTest::qWaitFor([&] { return keep->artworkMode(firstID) == QStringLiteral("design") && entries(first).size() == n0 + 2; }, 10000),
              QStringLiteral("§10 Generated Design: one entry, in that mode"));
        keep->anotherSymbol(firstID);
        check(QTest::qWaitFor([&] { return entries(first).size() == n0 + 3; }, 10000) && entries(first).last().toMap().value("mode") == "design",
              QStringLiteral("§10 Another Symbol keeps the mode it is in"));

        // The style from keep-preferences.json (Q2), the rest of the file kept.
        {
            const QString prefs = QDir(appSupport).filePath(QStringLiteral("keep-preferences.json"));
            QJsonObject all = QJsonDocument::fromJson(readAll(prefs)).object();
            all.insert("artworkStyle", "rune");
            QFile f(prefs);
            f.open(QIODevice::WriteOnly);
            f.write(QJsonDocument(all).toJson());
            f.close();
            keep->newArtwork(firstID, false);
            check(QTest::qWaitFor([&] { return entries(first).size() == n0 + 4; }, 10000)
                      && entries(first).last().toMap().value("design").toMap().value("style") == "rune",
                  QStringLiteral("§10 a new glyph takes the style in keep-preferences.json"));
            check(QTest::qWaitFor([&] { return keep->art(firstID) && keep->art(firstID)->style == QStringLiteral("rune"); }, 5000),
                  QStringLiteral("§10 the Folio knows its glyph's style"));
        }

        // A cover: its average colour the field, its focus kept, one entry.
        {
            QImage cover(1600, 400, QImage::Format_RGB32);
            cover.fill(QColor(200, 40, 40));
            keep->commitCover(firstID, cover, {0.25, 0.5});
            check(QTest::qWaitFor([&] { return keep->artworkMode(firstID) == QStringLiteral("cover") && entries(first).size() == n0 + 5; }, 10000),
                  QStringLiteral("§10 Use This Cover: one entry, a cover"));
            const auto a = keep->art(firstID);
            check(a && a->mode == QStringLiteral("cover") && a->field == QColor(200, 40, 40) && qFuzzyCompare(a->focus.x(), 0.25),
                  QStringLiteral("§10 the cover's field is its average colour and its focus is kept (%1)").arg(a ? a->field.name() : QString()));
            check(KeepModel::averageColour(cover).second == QStringLiteral("#f4f1ea"), QStringLiteral("§10 a light ink on a dark cover"));
        }

        // Use This Design: a new entry copying the first; nothing destroyed.
        const QVariantList h = entries(first);
        const QString firstEntry = h.first().toMap().value("entryID").toString();
        bool restored = false;
        keep->restoreArtwork(firstID, firstEntry, [&] { restored = true; });
        check(QTest::qWaitFor([&] { return restored && keep->artworkMode(firstID) == QStringLiteral("glyph"); }, 10000)
                  && entries(first).size() == h.size() + 1 && entries(first).last().toMap().value("restoredFrom") == firstEntry,
              QStringLiteral("§10 Use This Design adds an entry copying the old one and destroys none"));
        QVariantMap read;
        QHash<QString, QImage> images;
        keep->readArtworkHistory(firstID, [&](QVariantMap hist, QHash<QString, QImage> imgs) { read = hist; images = imgs; });
        check(QTest::qWaitFor([&] { return !read.isEmpty(); }, 5000) && images.size() == read.value("entries").toList().size(),
              QStringLiteral("§10 the History reads every entry with its image"));
        check(undo->count() == u0 && undo->index() == u1, QStringLiteral("§10 none of it is on Edit ▸ Undo"));

        // On screen: the grown cells of a Folio take the art's field (the Second has words since §5b; a work with none shows
        // only its unwritten envelope — the art is revealed as it grows, K24).
        if (keep->shelf().contains(secondID)) { keep->returnToKeep(secondID); }
        (void)QTest::qWaitFor([&] { return !keep->drawingIn(secondID).has_value() && !keep->shelf().contains(secondID); }, 3000);
        surface->update();
        QTest::qWait(100);
        const QImage shot = surface->grab().toImage();
        const QColor field = keep->art(secondID)->field;
        bool seen = false;
        for (int y = 0; y < shot.height() && !seen; y += 2)
            for (int x = 0; x < shot.width() && !seen; x += 2) seen = shot.pixelColor(x, y) == field;
        check(seen, QStringLiteral("§10 the Folio is drawn in its art's field (%1)").arg(field.name()));

        // AT-SPI: the art named; Another Symbol an action.
        QAccessibleInterface* s = QAccessible::queryAccessibleInterface(surface);
        QAccessibleInterface* f = nullptr;
        for (int i = 0; s != nullptr && i < s->childCount(); ++i) {
            if (s->child(i)->text(QAccessible::Name) == QStringLiteral("The First Work")) { f = s->child(i); }
        }
        check(f != nullptr && f->text(QAccessible::Description).endsWith(QStringLiteral("glyph")),
              QStringLiteral("§10 AT-SPI names the art (%1)").arg(f ? f->text(QAccessible::Description) : QString()));
        QAccessibleActionInterface* act = f != nullptr ? f->actionInterface() : nullptr;
        check(act != nullptr && act->actionNames().contains(QStringLiteral("Another Symbol")), QStringLiteral("§10 AT-SPI offers Another Symbol"));
        const qsizetype n1 = entries(first).size();
        if (act != nullptr) { act->doAction(QStringLiteral("Another Symbol")); }
        check(QTest::qWaitFor([&] { return entries(first).size() == n1 + 1; }, 10000), QStringLiteral("§10 AT-SPI's Another Symbol adds one entry"));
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
        keep->placeOnShelf(firstID);
        keep->placeOnShelf(awayID);
        QTest::qWait(600);
        keepWindow.grab().save(QString::fromLocal8Bit(shot));
        keep->setShelfExpanded(true);   // and open: KEEP_SMOKE_SHOT with "-open" before .png
        QTest::qWait(300);
        keepWindow.grab().save(QString::fromLocal8Bit(shot).replace(QStringLiteral(".png"), QStringLiteral("-open.png")));
    }
    if (failures == 0) { std::printf("keep-ok\n"); }
    return failures == 0 ? 0 : 1;
}

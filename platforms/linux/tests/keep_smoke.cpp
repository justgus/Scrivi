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
//   §11 SP-258 (T-0758–T-0761): the Awakening ends on a key; the Ground is the core's for the works on the Keep, recomposes
//       when they change (not on a cancelled drag); Settings ▸ Keep and General, each shown at once and kept, Restore Keep
//       Defaults; the destination and At startup; Reduce Motion; frames only while the Keep is seen and something moves
//   §12 SP-259 (T-0762–T-0765): the Weave is the core's for the works on the Keep, at the Density chosen, and drawn; still only
//       when both it and the Ground are; a selection stirs it, at Rest too, and it settles; a drag holds a touch and lets it
//       go; Responsiveness Off and Reduce Motion stir nothing; Settings ▸ Keep ▸ Weave kept; Restore Keep Defaults clears it
//   §10 SP-257 (T-0754–T-0757): every available work gets a glyph; Another Symbol, a mode change, a cover
//      and Use This Design each add ONE History entry and never touch Edit ▸ Undo; a new glyph draws in; the style from
//      keep-preferences.json; the art on screen; AT-SPI names it and offers Another Symbol
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "AuthorshipDialogs.hpp"
#include "KeepSettings.hpp"
#include "KeepModel.hpp"
#include "KeepShelf.hpp"
#include "KeepSurface.hpp"
#include "HallSurface.hpp"
#include "LandingWindow.hpp"
#include "ScriviBridge.hpp"

#include <QAccessible>
#include <QCheckBox>
#include <QComboBox>
#include <QProcess>
#include <QPushButton>
#include <QRadioButton>
#include <QTabWidget>
#include <QApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileDialog>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QStackedWidget>
#include <QUndoStack>
#include <QWheelEvent>
#include <QTest>
#include <QThread>
#include <QTimer>

#include <atomic>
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
    static std::atomic<int> summaryReads{0};
    static std::atomic<bool> slowShare{false};
    ScriviBridge::workerCoreCallObserver() = [](const ScriviBridge::GuiCoreCall& c) {   // set before any worker runs
        if (c.endpoint == QLatin1String("scrivi_get_project_summary")) {
            ++summaryReads;
            if (slowShare) { QThread::msleep(300); }   // on the worker: a project slow to read
        }
    };
    ScriviBridge bridge;
    bridge.bootstrap(QStringLiteral("Keep Tester"), appSupport);

    const QString first = scratch + QStringLiteral("/first.inkwyn");
    const QString firstID = bridge.createProject(first, appSupport, QStringLiteral("The First Work"), QStringLiteral("first"))
                                .value(QStringLiteral("projectID")).toString();
    const QString away = scratch + QStringLiteral("/away.inkwyn");   // on a drive that is not here
    QFile recents(QDir(appSupport).filePath(QStringLiteral("recents.json")));
    check(recents.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 122)"));
    recents.write(QJsonDocument(QJsonArray{QJsonObject{{"path", first}, {"title", "The First Work"}},
                                           QJsonObject{{"path", away}, {"title", "Away"}}}).toJson());
    recents.close();

    // ── §1 the first launch ────────────────────────────────────────────────────────────────────────────────────────────
    AppEnvironment env(appSupport);
    LandingWindow keepWindow(&env, scratch);
    // SP-277: the Hall asks once where it is kept — answered "this device", so no dialog waits offscreen.
    keepWindow.hall()->askFolder = [h = keepWindow.hall()] { h->chooseFolder(QString()); };
    env.setLandingWindow(&keepWindow);
    keepWindow.show();
    KeepModel* keep = keepWindow.keep();
    {   // §11 (SP-258 R2-Q1): the Keep's first sight in this launch plays the Awakening; a key ends it there.
        keepWindow.activateWindow();
        (void)QTest::qWaitForWindowActive(&keepWindow);
        const bool played = QTest::qWaitFor([&] { return keep->awakeningMs().has_value(); }, 15000);
        const bool arriving = played && keep->arrival(keep->surfaceWorks().value(0).projectID) < 1;
        QTest::keyClick(&keepWindow, Qt::Key_Shift);
        check(played && arriving, QStringLiteral("§11 the Awakening plays at the first sight, the Folios arriving"));
        check(!keep->awakeningMs() && keep->arrival(keep->surfaceWorks().value(0).projectID) == 1,
              QStringLiteral("§11 a key ends the Awakening at once"));
    }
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
    // §2's choice brings its Folio to the front, saved in the background: let that land before the file is compared.
    check(QTest::qWaitFor([&] {
        for (const QVariant& v : bridge.keepGet(appSupport).value("keep").toMap().value("works").toList()) {
            if (const QVariantMap w = v.toMap(); w.value("projectID").toString() == firstID) { return w.value("z").toDouble() == workFor(keep, firstID).z; }
        }
        return false;
    }, 5000), QStringLiteral("§4 the choice is saved"));
    QByteArray before = readAll(keepPath);
    const qint64 guiCalls = ScriviBridge::guiThreadCallCount();
    keepWindow.openPath(second, false);   // File ▸ Open: opens, never admits (Q3)
    check(ScriviBridge::guiThreadCallCount() == guiCalls, QStringLiteral("§4 I-0432: opening reads nothing on the UI thread"));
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
    {   // [SP-293] T-0897: a Finder copy keeps the work's projectID; adding it must not repoint the Keep at the copy.
        const QString copy = scratch + QStringLiteral("/second copy.inkwyn");
        check(QProcess::execute(QStringLiteral("cp"), {QStringLiteral("-R"), second, copy}) == 0, QStringLiteral("§4 copy made"));
        QString told;
        const auto c = QObject::connect(keep, &KeepModel::errorRaised, [&](const QString& m) { told = m; });
        keep->admit(secondID, copy);
        QTest::qWait(500);
        QObject::disconnect(c);
        check(readAll(keepPath) == before && workFor(keep, secondID).lastPath == second,
              QStringLiteral("§4 a copy of a work in the Keep does not take its place"));
        check(told.contains(QStringLiteral("is another version of")), QStringLiteral("§4 the writer is told why: %1").arg(told));
        bool asked = false;   // Add a Work… of the copy asks first; Cancel opens nothing and leaves the Keep alone
        QTimer poll;   // the question comes once the copy's ID is read, off the UI thread
        QObject::connect(&poll, &QTimer::timeout, [&] {
            if (auto* q = qobject_cast<QMessageBox*>(QApplication::activeModalWidget());
                q != nullptr && q->objectName() == QStringLiteral("copyQuestion")) {
                asked = true;
                poll.stop();
                q->button(QMessageBox::Cancel)->click();
            }
        });
        poll.start(50);
        const qint64 calls = ScriviBridge::guiThreadCallCount();
        keepWindow.openPath(copy, true);
        check(ScriviBridge::guiThreadCallCount() == calls, QStringLiteral("§4 I-0432: nor does asking whether it is a copy"));
        (void)QTest::qWaitFor([&] { return asked; }, 10000);
        QTest::qWait(500);
        check(asked, QStringLiteral("§4 opening a copy of a work in the Keep asks first"));
        check(readAll(keepPath) == before, QStringLiteral("§4 Cancel leaves the Keep alone"));
        QDir(copy).removeRecursively();
    }
    {   // I-0432: the Keep asked for again and again while it reads: one read of the works at a time, and at most one waiting
        QTest::qWait(500);
        slowShare = true;
        const int reads = summaryReads;
        for (int i = 0; i < 8; ++i) { keep->load(); }
        QTest::qWait(3000);
        slowShare = false;
        check(summaryReads - reads == 4,   // two readable works, twice
              QStringLiteral("§4 I-0432: eight showings while the works are read: one more read, not eight (%1 summaries)").arg(summaryReads - reads));
    }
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

    // ── §6b I-0433: over a moving Ground an unchanged Folio is a kept picture, drawn again when anything it shows changes ─────
    {
        QTest::qWait(300);
        const auto afresh = [&] {   // how many the next frame draws
            surface->grab();
            surface->grab();
            const int was = surface->drawnAfresh();
            surface->grab();
            return surface->drawnAfresh() - was;
        };
        const auto changed = [&](const std::function<void()>& change) {
            surface->grab();
            const int was = surface->drawnAfresh();
            change();
            QTest::qWait(600);   // a size glides
            surface->grab();
            return surface->drawnAfresh() > was;
        };
        check(afresh() == 0, QStringLiteral("§6b an unchanged Keep draws no Folio afresh"));
        const QString chosen = keep->selectedID();
        check(changed([&] { keep->select(chosen == awayID ? secondID : awayID); }), QStringLiteral("§6b choosing one draws it"));
        check(changed([&] { keep->setScale(awayID, workFor(keep, awayID).scale * 1.1); }), QStringLiteral("§6b so does its size"));
        const QPalette was = surface->palette();
        QPalette other = was;
        other.setColor(QPalette::Highlight, Qt::magenta);
        check(changed([&] { surface->setPalette(other); }), QStringLiteral("§6b and the palette"));
        surface->setPalette(was);
        keep->undoStack()->undo();
        keep->select(chosen);
        // The picture is what drawing it gives, wherever it lies between two pixels.
        const KeepModel::Work w = workFor(keep, secondID);
        const auto shown = [&](bool kept) {
            QImage img(700, 700, QImage::Format_ARGB32_Premultiplied);
            img.fill(QColor("#dad3c9"));
            QPainter g(&img);
            g.setRenderHint(QPainter::Antialiasing);
            const double k = surface->scale();
            const QPointF shift = QPointF(60.37, 70.81) - surface->rectOf(w).topLeft();
            KeptPictures pictures;
            const auto draw = [&](QPainter& p) { surface->paintWork(p, w, shift); };
            if (kept) { pictures.paint(g, w.projectID, {1}, KeepSurface::folioExtent(w, surface->rectOf(w).translated(shift), k), draw); } else { draw(g); }
            return img;
        };
        const QImage direct = shown(false), picture = shown(true);
        int worst = 0;
        for (int y = 0; y < direct.height(); ++y) {
            for (int x = 0; x < direct.width(); ++x) {
                const QColor a = direct.pixelColor(x, y), b = picture.pixelColor(x, y);
                worst = std::max({worst, std::abs(a.red() - b.red()), std::abs(a.green() - b.green()), std::abs(a.blue() - b.blue())});
            }
        }
        check(worst <= 4, QStringLiteral("§6b the picture is the drawing itself (furthest %1 of 255)").arg(worst));
    }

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
        check(surface->commandsFor(firstID).contains(QStringLiteral("Remove from the Keep")),
              QStringLiteral("§7 an available Folio offers Remove from the Keep too (SP-276 live pass)"));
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
            // the core's, and the model's: that comes back a moment after the write, and until then it refuses the next act (CI, 2026-12-25)
            return QTest::qWaitFor([&] { return coreShelf() == want && keep->shelf() == want; }, 5000);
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
            keep->select(id);   // in front: where the other Folio lies is chance, and it may cover this one (CI, 2026-12-25)
            const QPoint from = surface->rectOf(workFor(keep, id)).center().toPoint();
            QTest::mousePress(surface, Qt::LeftButton, {}, from);
            QTest::mouseMove(surface, from + QPoint(20, 0));
            QTest::mouseMove(surface, surface->mapFromGlobal(global));
            if (back) { QTest::mouseMove(surface, from + QPoint(30, 10)); }
            QPoint drop = global;
            if (!back) {   // CI (Qt 6.4) flake: released the instant the Shelf began to open. Pause as a hand does, then drop on it as laid out now.
                check(QTest::qWaitFor([&] { return keep->shelfExpanded(); }, 2000), QStringLiteral("waited in vain (line 444)"));
                QTest::qWait(300);
                drop = shelf->mapToGlobal(shelf->rect().center());
                QTest::mouseMove(surface, surface->mapFromGlobal(drop));
            }
            QTest::mouseRelease(surface, Qt::LeftButton, {}, surface->mapFromGlobal(back ? surface->mapToGlobal(from + QPoint(30, 10)) : drop));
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
            check(f.open(QIODevice::WriteOnly), QStringLiteral("could not open a file (line 617)"));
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

    // ── §11 SP-258: the Ground, Settings ▸ Keep and General, At startup, Reduce Motion, frames only while seen ────────────────
    {
        keepWindow.activateWindow();
        (void)QTest::qWaitForWindowActive(&keepWindow);
        auto* surface = keepWindow.findChild<KeepSurface*>();
        auto* shelf = keepWindow.findChild<KeepShelf*>();
        const QString prefsPath = QDir(appSupport).filePath(QStringLiteral("keep-preferences.json"));
        const auto prefs = [&] {
            QFile f(prefsPath);
            return f.open(QIODevice::ReadOnly) ? QJsonDocument::fromJson(f.readAll()).object() : QJsonObject{};
        };
        const auto members = [&] {
            QStringList m;
            for (const KeepModel::Work& w : keep->surfaceWorks()) { m.append(w.projectID); }
            m.sort();
            return m;
        };
        const auto expected = [&](const QString& complexity) {
            return bridge.keepGround({{"membership", members()}, {"complexity", complexity}});
        };
        if (keep->shelf().contains(secondID)) {
            keep->returnToKeep(secondID);
            (void)QTest::qWaitFor([&] { return !keep->shelf().contains(secondID); }, 5000);
        }
        check(QTest::qWaitFor([&] { return !keep->ground().isEmpty() && keep->ground() == expected(QStringLiteral("balanced")); }, 5000),
              QStringLiteral("§11 the Ground is the core's for the works on the Keep (Balanced)"));
        check(QTest::qWaitFor([&] { return surface->groundRunning(); }, 3000),
              QStringLiteral("§11 the Ground draws while the Keep is seen and it moves (Calm)"));

        // A change to the works on the Keep recomposes it; a drag that only passes over the Shelf does not.
        (void)QTest::qWaitFor([&] { return !keep->groundChange(); }, 3000);   // any earlier change finished
        const QVariantMap before = keep->ground();
        surface->activateWindow();
        const QPoint from = surface->rectOf(workFor(keep, secondID)).center().toPoint();
        QTest::mousePress(surface, Qt::LeftButton, {}, from);
        QTest::mouseMove(surface, from + QPoint(20, 0));
        QTest::mouseMove(surface, surface->mapFromGlobal(shelf->mapToGlobal(shelf->rect().center())));
        const QPoint away(surface->width() / 5, surface->height() / 2);   // well clear of the open Shelf, which is wider
        QTest::mouseMove(surface, away);
        QTest::mouseRelease(surface, Qt::LeftButton, {}, away);
        QTest::qWait(300);
        check(keep->ground() == before && !keep->groundChange(),
              QStringLiteral("§11 a drag that leaves the Shelf again changes no Ground (same %1, changing %2, shelf %3)")
                  .arg(keep->ground() == before).arg(keep->groundChange().has_value()).arg(keep->shelf().join(',')));
        keep->placeOnShelf(secondID);
        check(QTest::qWaitFor([&] { return keep->groundChange().has_value(); }, 5000), QStringLiteral("§11 shelving a work recomposes the Ground"));
        check(QTest::qWaitFor([&] { return !members().contains(secondID) && keep->ground() == expected(QStringLiteral("balanced")); }, 5000),
              QStringLiteral("§11 … into the Ground of the works left on the Keep"));
        check(QTest::qWaitFor([&] { return !keep->groundChange(); }, 3000), QStringLiteral("§11 the recomposition ends (1.2 s)"));
        keep->returnToKeep(secondID);
        check(QTest::qWaitFor([&] { return members().contains(secondID) && keep->ground() == expected(QStringLiteral("balanced")); }, 5000),
              QStringLiteral("§11 returning it recomposes it again"));

        // Settings…: General, Pen Names, Keep — each change kept and shown at once.
        SettingsDialog dlg(&keepWindow);
        KeepSettings::addTabs(dlg.tabs(), keep);
        check(dlg.tabs()->count() == 3 && dlg.tabs()->tabText(0) == QStringLiteral("General") && dlg.tabs()->tabText(2) == QStringLiteral("Keep"),
              QStringLiteral("§11 Settings…: General, Pen Names, Keep"));
        auto* pane = dlg.findChild<QWidget*>(QStringLiteral("keepSettings"));
        const auto combo = [&](const QString& value) -> QComboBox* {
            for (QComboBox* c : pane->findChildren<QComboBox*>()) {
                if (c->findData(value) >= 0) { return c; }
            }
            return nullptr;
        };
        const auto tick = [&](const QString& text) -> QCheckBox* {
            for (QCheckBox* c : pane->findChildren<QCheckBox*>()) {
                if (c->text() == text) { return c; }
            }
            return nullptr;
        };
        QComboBox* activity = combo(QStringLiteral("lively"));
        QComboBox* prominence = combo(QStringLiteral("strong"));
        QComboBox* complexity = combo(QStringLiteral("rich"));
        QComboBox* side = combo(QStringLiteral("left"));
        QComboBox* glyph = combo(QStringLiteral("kanji"));
        QCheckBox* rest = tick(QStringLiteral("Rest"));
        QCheckBox* reduce = tick(QStringLiteral("Reduce Motion"));
        check(activity && prominence && complexity && side && glyph && rest && reduce, QStringLiteral("§11 the Keep tab has every control"));
        if (activity && prominence && complexity && side && glyph && rest && reduce) {
            keep->setPreference(QStringLiteral("weaveActivity"), QStringLiteral("still"));   // SP-259: still only when both are
            (void)QTest::qWaitFor([&] { return keep->weaveTouches().isEmpty(); }, 3000);   // and no touch still settling
            activity->setCurrentIndex(activity->findData(QStringLiteral("still")));
            check(QTest::qWaitFor([&] { return !surface->groundRunning(); }, 2000) && prefs().value("groundActivity").toString() == QStringLiteral("still"),
                  QStringLiteral("§11 Activity Still: kept, and no frames"));
            const auto shot = [&] { QCoreApplication::processEvents(); return surface->grab().toImage(); };
            const QImage still1 = shot(), still2 = shot();
            prominence->setCurrentIndex(prominence->findData(QStringLiteral("strong")));
            const QImage strong = shot();
            check(still1 == still2 && strong != still1 && prefs().value("groundProminence").toString() == QStringLiteral("strong"),
                  QStringLiteral("§11 the Ground is drawn, still when Still, and Prominence shows at once"));
            activity->setCurrentIndex(activity->findData(QStringLiteral("calm")));
            keep->setPreference(QStringLiteral("weaveActivity"), {});
            check(QTest::qWaitFor([&] { return surface->groundRunning(); }, 2000), QStringLiteral("§11 Calm again: it moves"));
            complexity->setCurrentIndex(complexity->findData(QStringLiteral("rich")));
            check(QTest::qWaitFor([&] { return keep->ground() == expected(QStringLiteral("rich")); }, 5000)
                      && prefs().value("groundComplexity").toString() == QStringLiteral("rich"),
                  QStringLiteral("§11 Complexity Rich: kept, and the core's Rich Ground shown"));
            rest->setChecked(true);
            check(QTest::qWaitFor([&] { return !surface->groundRunning(); }, 2000) && prefs().value("rest").toBool(),
                  QStringLiteral("§11 Rest: kept, and no frames"));
            rest->setChecked(false);
            reduce->setChecked(true);
            check(QTest::qWaitFor([&] { return !surface->groundRunning(); }, 2000) && keep->reduceMotion(),
                  QStringLiteral("§11 Reduce Motion: kept, and no frames"));

            // Reduce Motion: a glide, a drawn-in, a growth — each its final state at once.
            const double x0 = keep->work(firstID).x;
            keep->moveBy(firstID, 40, 0);
            bool between = false;
            QElapsedTimer clock;
            clock.start();
            while (clock.elapsed() < 600) {
                const double x = workFor(keep, firstID).x;
                between = between || (x != x0 && x != x0 + 40);
                QTest::qWait(5);
            }
            check(!between && keep->work(firstID).x == x0 + 40, QStringLiteral("§11 Reduce Motion: a move lands without gliding"));
            const QString art0 = keep->art(firstID) ? keep->art(firstID)->entryID : QString();
            keep->anotherSymbol(firstID);
            bool drew = false;
            clock.restart();
            while (clock.elapsed() < 8000 && (keep->art(firstID) ? keep->art(firstID)->entryID : QString()) == art0) {
                drew = drew || keep->drawingIn(firstID).has_value();
                QTest::qWait(5);
            }
            drew = drew || keep->drawingIn(firstID).has_value();   // set in the same step as the new art
            check(!drew && keep->art(firstID) && keep->art(firstID)->entryID != art0,
                  QStringLiteral("§11 Reduce Motion: a new glyph simply appears"));
            const QVariantMap folio0 = keep->folio(secondID);
            const int bar0 = folio0.value(QStringLiteral("bar")).toInt();
            keep->setLiterary(secondID, {{QStringLiteral("bar"), bar0 == 3000 ? 9000 : 3000}});
            QList<QVariantMap> seenFolios{folio0};
            clock.restart();
            while (clock.elapsed() < 4000) {
                if (keep->folio(secondID) != seenFolios.last()) { seenFolios.append(keep->folio(secondID)); }
                QTest::qWait(5);
            }
            check(seenFolios.size() == 2, QStringLiteral("§11 Reduce Motion: growth shows its final state at once (%1 states)").arg(seenFolios.size()));
            reduce->setChecked(false);
            check(QTest::qWaitFor([&] { return surface->groundRunning(); }, 2000), QStringLiteral("§11 Reduce Motion off: it moves again"));

            // Restore Keep Defaults: this tab only.
            glyph->setCurrentIndex(glyph->findData(QStringLiteral("kanji")));
            side->setCurrentIndex(side->findData(QStringLiteral("left")));
            check(QTest::qWaitFor([&] { return keep->shelfSide() == QStringLiteral("left"); }, 5000) && keep->preference("artworkStyle").toString() == QStringLiteral("kanji"),
                  QStringLiteral("§11 the Shelf's side and Glyph Style from the Keep tab"));
            keep->setPreference(QStringLiteral("startup"), QStringLiteral("previousDestination"));
            const QJsonObject organize = prefs().value("organize").toObject();
            pane->findChild<QPushButton*>(QStringLiteral("restoreKeepDefaults"))->click();
            const QJsonObject after = prefs();
            bool cleared = true;
            for (const char* k : {"groundActivity", "groundProminence", "groundComplexity", "rest", "reduceMotion", "artworkStyle"}) {
                cleared = cleared && !after.contains(QLatin1String(k));
            }
            check(cleared && after.value("startup").toString() == QStringLiteral("previousDestination") && after.value("organize").toObject() == organize,
                  QStringLiteral("§11 Restore Keep Defaults resets only the Keep tab"));
            check(QTest::qWaitFor([&] { return keep->shelfSide() == QStringLiteral("right"); }, 5000)
                      && complexity->currentData().toString() == QStringLiteral("balanced") && glyph->currentData().toString() == QStringLiteral("any")
                      && QTest::qWaitFor([&] { return keep->ground() == expected(QStringLiteral("balanced")); }, 5000),
                  QStringLiteral("§11 … and the tab and the Keep show the defaults"));
        }

        // ── §12 SP-259: the Weave ─────────────────────────────────────────────────────────────────────────────────────────
        {
            const auto expectedWeave = [&](const QString& density) {
                return bridge.keepWeave({{"membership", members()}, {"density", density}});
            };
            check(QTest::qWaitFor([&] { return !keep->weave().isEmpty() && keep->weave() == expectedWeave(QStringLiteral("normal")); }, 5000),
                  QStringLiteral("§12 the Weave is the core's for the works on the Keep (Normal)"));
            auto* weavePane = dlg.findChild<QWidget*>(QStringLiteral("weaveSettings"));
            const auto weaveCombo = [&](const QString& value) -> QComboBox* {
                for (QComboBox* c : weavePane ? weavePane->findChildren<QComboBox*>() : QList<QComboBox*>{}) {
                    if (c->findData(value) >= 0) { return c; }
                }
                return nullptr;
            };
            QComboBox* wActivity = weaveCombo(QStringLiteral("lively"));
            QComboBox* density = weaveCombo(QStringLiteral("dense"));
            QComboBox* responds = weaveCombo(QStringLiteral("off"));
            check(wActivity && density && responds, QStringLiteral("§12 the Keep tab has the Weave's Activity, Density and Responsiveness"));
            if (wActivity && density && responds) {
                // Still only when both are; the Weave alone keeps it moving.
                keep->setPreference(QStringLiteral("groundActivity"), QStringLiteral("still"));
                wActivity->setCurrentIndex(wActivity->findData(QStringLiteral("still")));
                (void)QTest::qWaitFor([&] { return keep->weaveTouches().isEmpty(); }, 3000);
                check(QTest::qWaitFor([&] { return !surface->groundRunning(); }, 2000) && prefs().value("weaveActivity").toString() == QStringLiteral("still"),
                      QStringLiteral("§12 Ground and Weave Still: kept, and no frames"));
                const auto shot = [&] { QCoreApplication::processEvents(); return surface->grab().toImage(); };
                const QImage normal = shot();
                density->setCurrentIndex(density->findData(QStringLiteral("dense")));
                check(QTest::qWaitFor([&] { return keep->weave() == expectedWeave(QStringLiteral("dense")); }, 5000)
                          && prefs().value("weaveDensity").toString() == QStringLiteral("dense") && shot() != normal,
                      QStringLiteral("§12 Density Dense: kept, the core asked again, and drawn at once"));
                wActivity->setCurrentIndex(wActivity->findData(QStringLiteral("calm")));
                check(QTest::qWaitFor([&] { return surface->groundRunning(); }, 2000), QStringLiteral("§12 the Weave at Calm moves with the Ground Still"));
                wActivity->setCurrentIndex(wActivity->findData(QStringLiteral("still")));
                (void)QTest::qWaitFor([&] { return !surface->groundRunning(); }, 2000);

                // The hand (Q6): a selection stirs it — at Rest too — and it settles by itself.
                keep->setPreference(QStringLiteral("rest"), true);
                keep->select(firstID);
                check(!keep->weaveTouches().isEmpty() && QTest::qWaitFor([&] { return surface->groundRunning(); }, 1000),
                      QStringLiteral("§12 a selection stirs the Weave, at Rest too, and it draws"));
                check(QTest::qWaitFor([&] { return keep->weaveTouches().isEmpty() && !surface->groundRunning(); }, 3000),
                      QStringLiteral("§12 … and it settles by itself (1.6 s), the frames stopping"));
                // A drag holds a touch that travels with the Folio, let go on release.
                surface->activateWindow();
                const QPoint at = surface->rectOf(workFor(keep, firstID)).center().toPoint();
                QTest::mousePress(surface, Qt::LeftButton, {}, at);
                QTest::mouseMove(surface, at + QPoint(20, 0));
                QTest::mouseMove(surface, at + QPoint(40, 10));
                const bool held = keep->weaveTouches().size() == 1 && surface->groundRunning();
                QTest::qWait(400);
                const bool stays = !keep->weaveTouches().isEmpty();   // held: no fading while the hand is on it
                QTest::mouseRelease(surface, Qt::LeftButton, {}, at + QPoint(40, 10));
                check(held && stays && QTest::qWaitFor([&] { return keep->weaveTouches().isEmpty(); }, 2000),
                      QStringLiteral("§12 a drag holds a touch under the Folio, let go on release"));
                keep->undoStack()->undo();   // the drag's move
                // Off, and Reduce Motion: nothing stirs.
                responds->setCurrentIndex(responds->findData(QStringLiteral("off")));
                keep->select(secondID);
                check(keep->weaveTouches().isEmpty() && prefs().value("weaveResponsiveness").toString() == QStringLiteral("off"),
                      QStringLiteral("§12 Responsiveness Off: kept, and a selection stirs nothing"));
                responds->setCurrentIndex(responds->findData(QStringLiteral("lively")));
                keep->setPreference(QStringLiteral("reduceMotion"), true);
                keep->select(firstID);
                check(keep->weaveTouches().isEmpty(), QStringLiteral("§12 Reduce Motion: a selection stirs nothing"));
                keep->setPreference(QStringLiteral("reduceMotion"), {});
                keep->setPreference(QStringLiteral("rest"), {});

                pane->findChild<QPushButton*>(QStringLiteral("restoreKeepDefaults"))->click();
                const QJsonObject after = prefs();
                check(!after.contains("weaveActivity") && !after.contains("weaveDensity") && !after.contains("weaveResponsiveness")
                          && density->currentData().toString() == QStringLiteral("normal")
                          && responds->currentData().toString() == QStringLiteral("gentle")
                          && QTest::qWaitFor([&] { return keep->weave() == expectedWeave(QStringLiteral("normal")); }, 5000),
                      QStringLiteral("§12 Restore Keep Defaults clears the Weave's settings, and the Keep shows them"));
            }
        }

        // Frames only while seen: another destination, a hidden window.
        keepWindow.setDestination(LandingWindow::Destination::Hall);
        check(QTest::qWaitFor([&] { return !surface->groundRunning(); }, 2000) && prefs().value("destination").toString() == QStringLiteral("hall"),
              QStringLiteral("§11 on the Hall: no Ground frames, and the destination is remembered"));
        keepWindow.setDestination(LandingWindow::Destination::Keep);
        check(QTest::qWaitFor([&] { return surface->groundRunning(); }, 2000), QStringLiteral("§11 back on the Keep: it moves"));
        keepWindow.hide();
        check(QTest::qWaitFor([&] { return !surface->groundRunning(); }, 2000), QStringLiteral("§11 a hidden window draws nothing"));
        keepWindow.show();
        keepWindow.activateWindow();
        (void)QTest::qWaitForWindowActive(&keepWindow);
        check(QTest::qWaitFor([&] { return surface->groundRunning(); }, 3000), QStringLiteral("§11 shown again: it moves"));
        {   // SP-315 E1: the system's file dialog repaints only when Inkwyn is idle, so no background draws behind it.
            struct Paints : QObject {
                int n = 0;
                bool eventFilter(QObject*, QEvent* e) override { n += e->type() == QEvent::Paint ? 1 : 0; return false; }
            } paints;
            const auto inHalfASecond = [&] { paints.n = 0; QTest::qWait(500); return paints.n; };
            surface->installEventFilter(&paints);
            const int moving = inHalfASecond();
            QFileDialog files(&keepWindow);
            files.setOption(QFileDialog::DontUseNativeDialog);
            files.open();
            QTest::qWait(200);
            const int behind = inHalfASecond();
            files.reject();
            const int after = inHalfASecond();
            surface->removeEventFilter(&paints);
            check(moving > 3 && behind == 0 && after > 3,
                  QStringLiteral("§11 no frames behind a file dialog, and frames again after it (%1, %2, %3)").arg(moving).arg(behind).arg(after));
        }

        // At startup (the General tab).
        auto* general = dlg.findChild<QWidget*>(QStringLiteral("generalSettings"));
        auto* onlyKeep = general ? general->findChild<QRadioButton*>(QStringLiteral("keep")) : nullptr;
        auto* previous = general ? general->findChild<QRadioButton*>(QStringLiteral("previousDestination")) : nullptr;
        auto* resume = general ? general->findChild<QRadioButton*>(QStringLiteral("resumeWorkspace")) : nullptr;
        check(onlyKeep && previous && resume && resume->isChecked(), QStringLiteral("§11 the General tab shows At startup's choice (Resume, when it was opened)"));
        if (onlyKeep && previous && resume) {
            keep->setPreference(QStringLiteral("destination"), QStringLiteral("arcade"));
            {
                LandingWindow again(&env, scratch);
                check(again.destination() == LandingWindow::Destination::Arcade,
                      QStringLiteral("§11 Return to previous destination opens where the writer left off"));
            }
            keep->setPreference(QStringLiteral("destination"), QStringLiteral("arcade"));
            onlyKeep->click();
            check(keep->startupBehavior() == QStringLiteral("keep") && prefs().value("startup").toString() == QStringLiteral("keep"),
                  QStringLiteral("§11 Always begin in the Keep: kept"));
            {
                LandingWindow again(&env, scratch);
                check(again.destination() == LandingWindow::Destination::Keep, QStringLiteral("§11 … and the Keep it is"));
            }
            resume->click();
            check(keep->startupBehavior() == QStringLiteral("resumeWorkspace"), QStringLiteral("§11 Resume previous workspace: kept"));
        }
        keep->setPreference(QStringLiteral("destination"), QStringLiteral("keep"));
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

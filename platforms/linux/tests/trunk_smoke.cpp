// trunk_smoke — EP-070 S1 (SP-304, T-0940–T-0942): Set Aside and the Trunk on Linux, offscreen, through the real LandingWindow.
//
//   §1 the empty Trunk; Set Aside… offered on a Folio, a spine and a Hall edition; Cancel changes nothing
//   §2 a work set aside from the Keep and from the Shelf: gone from both, in the Trunk; the package untouched (AC2)
//   §3 its edition withdrawn with it, back with Undo, withdrawn by Redo, back with Resume; kept shown when so chosen (AC3)
//   §4 Resume: the same place, size and artwork (AC4); one edition's own Set Aside undone in the Hall
//   §5 the surface: rows newest first, the three details, the camera by keys, wheel, drag and commands; remembered (AC6, Q5)
//   §6 the menus and AT-SPI names (AC7); a work whose file is gone says why
//   §7 the Ground: the core's for what rests here, fixed while the surface moves, gliding on a change; Rest, Still, Reduce
//      Motion; no frames while hidden; Settings ▸ Trunk and its Restore (AC5, Q7)
//   §8 a restart: still set aside, the camera where it was (AC2, AC6)
//
//   argv[1] = scratch dir. $XDG_DATA_HOME drives appSupportRoot; offscreen (set by the script).

#include "AppEnvironment.hpp"
#include "AppSupport.hpp"
#include "HallSurface.hpp"
#include "KeepModel.hpp"
#include "KeepSettings.hpp"
#include "KeepShelf.hpp"
#include "KeepSurface.hpp"
#include "LandingWindow.hpp"
#include "ScriviBridge.hpp"
#include "TrunkPage.hpp"
#include "TrunkSurface.hpp"

#include <QAccessible>
#include <QApplication>
#include <QComboBox>
#include <QCryptographicHash>
#include <QDir>
#include <QDirIterator>
#include <QMenu>
#include <QPushButton>
#include <QStackedWidget>
#include <QTest>
#include <QUndoStack>
#include <QWheelEvent>

#include <cmath>
#include <cstdio>
#include <memory>

namespace {

int failures = 0;

void check(bool cond, const QString& what)
{
    if (!cond) {
        std::printf("FAIL: %s\n", qUtf8Printable(what));
        ++failures;
    }
}

template <class F> bool soon(F f, int ms = 10000) { return QTest::qWaitFor(f, ms); }

// Every file of a package and its bytes.
QByteArray digest(const QString& package)
{
    QStringList files;
    for (QDirIterator it(package, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories); it.hasNext();) { files.append(it.next()); }
    files.sort();
    QCryptographicHash h(QCryptographicHash::Sha256);
    for (const QString& p : files) {
        QFile f(p);
        h.addData(p.toUtf8());
        if (f.open(QIODevice::ReadOnly)) { h.addData(f.readAll()); }
    }
    return h.result();
}

QStringList names(const QMenu& m)
{
    QStringList out;
    for (const QAction* a : m.actions()) { if (!a->isSeparator()) { out.append(a->text()); } }
    return out;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("CaposoftTrunkSmoke"));
    std::setvbuf(stdout, nullptr, _IONBF, 0);
    if (argc < 2) { std::fprintf(stderr, "usage: trunk_smoke <scratchDir>\n"); return 2; }
    const QString scratch = QString::fromUtf8(argv[1]);
    QDir().mkpath(scratch);
    const QString root = scrivi::linux_app::appSupportRoot();
    QDir().mkpath(root);
    ScriviBridge b;
    b.bootstrap(QStringLiteral("Trunk Tester"), root);
    const auto make = [&](const QString& slug, const QString& title) {
        return b.createProject(scratch + u'/' + slug + QStringLiteral(".inkwyn"), root, title, slug).value(QStringLiteral("projectID")).toString();
    };
    const auto pathOf = [&](const QString& slug) { return scratch + u'/' + slug + QStringLiteral(".inkwyn"); };
    const QString one = make(QStringLiteral("one"), QStringLiteral("The First Work")), two = make(QStringLiteral("two"), QStringLiteral("The Second Work"));

    AppEnvironment env(root);
    auto w = std::make_unique<LandingWindow>(&env, scratch);
    env.setLandingWindow(w.get());
    w->resize(1000, 700);
    w->show();
    KeepModel* keep = w->keep();
    keep->admit(one, pathOf(QStringLiteral("one")));
    keep->admit(two, pathOf(QStringLiteral("two")));
    check(soon([&] { return keep->card(one).state == KeepModel::CardState::Ready && keep->card(two).state == KeepModel::CardState::Ready; }, 15000),
          QStringLiteral("two works in the Keep"));
    b.bibliographyTell(root, pathOf(QStringLiteral("one")));   // told once
    HallSurface* hall = w->hall();
    hall->askFolder = [&] { hall->chooseFolder(QString()); };
    TrunkSurface* trunk = w->trunk();
    trunk->setOrganization(TrunkSurface::Organization::Chronological);   // S1's order; Discovery's is trunk_search_smoke's
    auto* stack = w->findChild<QStackedWidget*>();
    auto* surface = w->findChild<KeepSurface*>();
    auto* shelf = w->findChild<KeepShelf*>();
    const auto withdrawn = [&] { return b.hallGet(root).value(QStringLiteral("withdrawn")).toList().size(); };
    const auto inKeep = [&](const QString& id) {
        for (const KeepModel::Work& k : keep->surfaceWorks()) { if (k.projectID == id) { return true; } }
        return keep->shelf().contains(id);
    };

    // ── §1 ────────────────────────────────────────────────────────────────────────────────────────────────────────────
    w->setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return trunk->isLoaded() && stack->currentWidget() == w->trunkPage() && trunk->isVisible(); }) && trunk->objects().isEmpty(),
          QStringLiteral("§1 the Trunk is its own page, empty"));
    check(w->shownUndoStack() == nullptr, QStringLiteral("§1 no Undo of the Trunk's own (Q3)"));
    w->setDestination(LandingWindow::Destination::Keep);
    const QString aside = QStringLiteral("Set Aside…");
    int asked = 0;
    bool wasTold = false;
    std::optional<bool> answer;   // Cancel
    w->askSetAside = [&](const QString&, bool told) { ++asked; wasTold = told; return answer; };
    check(surface->commandsFor(one).contains(aside) && surface->perform(one, aside) && soon([&] { return asked == 1; }) && wasTold,
          QStringLiteral("§1 Set Aside… on a Folio asks, and knows the work was told"));
    QTest::qWait(200);
    check(inKeep(one) && keep->setAsideWorks().isEmpty(), QStringLiteral("§1 Cancel changes nothing"));

    // ── §2, §3 ────────────────────────────────────────────────────────────────────────────────────────────────────────
    const QByteArray before = digest(pathOf(QStringLiteral("one")));
    keep->setScale(one, 1.2);
    keep->moveBy(one, 40, 30);
    check(soon([&] { return keep->art(one).has_value(); }, 15000), QStringLiteral("§2 the work has its artwork"));
    QTest::qWait(400);
    const KeepModel::Work was = keep->work(one);
    const QString art = keep->art(one)->entryID;
    answer = true;
    surface->perform(one, aside);
    check(soon([&] { return !inKeep(one) && keep->setAsideWorks().size() == 1; }), QStringLiteral("§2 set aside: off the Keep"));
    check(soon([&] { return withdrawn() == 1; }), QStringLiteral("§3 its edition withdrawn with it"));
    keep->undoStack()->undo();
    check(soon([&] { return inKeep(one) && withdrawn() == 0; }), QStringLiteral("§3 Undo: back, and its edition shown again"));
    keep->undoStack()->redo();
    check(soon([&] { return !inKeep(one) && withdrawn() == 1; }), QStringLiteral("§3 Redo: both go again"));

    keep->placeOnShelf(two);
    check(soon([&] { return keep->shelf().contains(two); }), QStringLiteral("§2 the second work on the Shelf"));
    QTest::qWait(1100);   // a second of its own
    answer = false;
    check(shelf->commandsFor(two).contains(aside) && shelf->perform(two, aside)
              && soon([&] { return !inKeep(two) && keep->setAsideWorks().size() == 2; }) && !wasTold,
          QStringLiteral("§2 set aside from the Shelf; never told, so nothing about the Hall is asked"));
    check(digest(pathOf(QStringLiteral("one"))) == before, QStringLiteral("§2 the package is untouched"));

    // ── §5 the surface ────────────────────────────────────────────────────────────────────────────────────────────────
    const auto admit = [&](const QString& text, const QString& chapter, int scenes) {
        QVariantMap e{{"mode", "copy"}, {"projectID", one}, {"workTitle", "The First Work"}, {"eventID", "event_x"}, {"sceneID", "scene_x"},
                      {"offsetUtf8", 0}, {"length", int(text.toUtf8().size())}, {"text", text}, {"chapterTitle", chapter}, {"sceneTitle", "Arrival"}};
        if (scenes > 1) {
            QVariantList spans{QVariantMap{{"sceneID", "scene_x"}, {"offsetUtf8", 0}, {"length", int(text.toUtf8().size())}}};
            for (int i = 1; i < scenes; ++i) { spans.append(QVariantMap{{"sceneID", QStringLiteral("scene_%1").arg(i)}, {"offsetUtf8", 0}, {"length", 1}}); }
            spans.append(QVariantMap{{"sceneID", "scene_beside"}, {"offsetUtf8", 0}, {"length", 0}});   // a whole scene's cut: not counted
            e.insert(QStringLiteral("scenes"), spans);
        }
        QTest::qWait(1100);   // the core's dates are to the second: each its own
        return b.trunkAdmit(root, e).value(QStringLiteral("entry")).toMap().value(QStringLiteral("entryID")).toString();
    };
    const QString fragment = admit(QStringLiteral("## Heading\n\nThe lantern swung."), QStringLiteral("Chapter One"), 3);
    const QString gathering = admit(QStringLiteral("word ").repeated(200), QStringLiteral("Chapter Two"), 1);
    check(!fragment.isEmpty() && !gathering.isEmpty(), QStringLiteral("§5 two passages admitted"));
    w->setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return trunk->objects().size() == 4; }), QStringLiteral("§5 two works and two passages (%1)").arg(trunk->objects().size()));
    const auto obj = [&](const QString& id) {
        for (const auto& o : trunk->objects()) { if (o.id == id) { return o; } }
        return TrunkSurface::Object{};
    };
    const auto key = [&](const QString& id) { return keep->work(id).id; };   // SP-314: a work's own name in the Trunk
    QStringList order;
    double right = -1, top = 0;
    bool packed = true;
    for (const auto& o : trunk->objects()) {
        order.append(o.id);
        packed = packed && o.frame.right() <= TrunkSurface::kRowWidth + 1 && (o.frame.top() > top || o.frame.left() > right);
        right = o.frame.right();
        top = o.frame.top();
    }
    check(order == QStringList({gathering, fragment, key(two), key(one)}) && packed, QStringLiteral("§5 rows, newest first"));
    check(obj(fragment).frame.size() == QSizeF(200, 130) && obj(gathering).frame.size() == QSizeF(220, 260)
              && obj(key(one)).frame.size() == keep->size(keep->work(one)), QStringLiteral("§5 a Fragment, a Gathering, the Folio its own size"));
    trunk->setFocus();
    trunk->actualSize();
    check(trunk->detailOf(obj(gathering)) == TrunkSurface::Detail::Full && trunk->detailOf(obj(fragment)) == TrunkSurface::Detail::Title,
          QStringLiteral("§5 details at Actual Size"));
    trunk->zoomBy(0.3);
    check(trunk->detailOf(obj(gathering)) == TrunkSurface::Detail::Mark, QStringLiteral("§5 far away, a mark"));
    trunk->fitAll();
    bool all = true;
    for (const auto& o : trunk->objects()) { all = all && QRectF(trunk->rect()).contains(trunk->rectOf(o)); }
    check(all, QStringLiteral("§5 Fit All shows everything"));
    trunk->select(key(one));
    trunk->focusSelection();
    check(std::abs(trunk->rectOf(obj(key(one))).center().x() - trunk->view().center().x()) < 1 && trunk->rectOf(obj(key(one))).height() <= trunk->height() * 0.61,
          QStringLiteral("§5 Focus Selection: centred, in its share of the view"));

    const QPointF at(300, 200);
    const auto under = [&] { return QPointF(trunk->camera().x, trunk->camera().y) + (at - trunk->view().center()) / trunk->camera().zoom; };
    const auto wheel = [&](QPoint angle, Qt::KeyboardModifiers m) {
        QWheelEvent e(at, trunk->mapToGlobal(at), QPoint(), angle, Qt::NoButton, m, Qt::NoScrollPhase, false);
        QApplication::sendEvent(trunk, &e);
    };
    trunk->actualSize();
    const QPointF held = under();
    wheel({0, 120}, Qt::ControlModifier);
    check(trunk->camera().zoom > 1 && (under() - held).manhattanLength() < 0.01, QStringLiteral("§5 Ctrl+wheel zooms about the pointer"));
    for (int i = 0; i < 40; ++i) { wheel({0, 120}, Qt::ControlModifier); }
    check(trunk->camera().zoom == TrunkSurface::kMaxZoom, QStringLiteral("§5 never past 400%"));
    QTest::keyClick(trunk, Qt::Key_0, Qt::ControlModifier);
    check(trunk->camera().zoom == 1, QStringLiteral("§5 Ctrl+0"));
    QTest::keyClick(trunk, Qt::Key_Plus, Qt::ControlModifier);
    const double in = trunk->camera().zoom;
    QTest::keyClick(trunk, Qt::Key_Minus, Qt::ControlModifier);
    check(in > 1 && std::abs(trunk->camera().zoom - 1) < 1e-9, QStringLiteral("§5 Ctrl + and −"));
    const auto c0 = trunk->camera();
    wheel({0, -120}, Qt::NoModifier);
    const auto c1 = trunk->camera();
    wheel({0, -120}, Qt::ShiftModifier);
    const auto c2 = trunk->camera();
    check(c1.y > c0.y && c1.x == c0.x && c2.x > c1.x && c2.y == c1.y, QStringLiteral("§5 the wheel moves it, with Shift sideways"));
    trunk->fitAll();
    trunk->zoomBy(0.5);
    const auto d0 = trunk->camera();
    QTest::mousePress(trunk, Qt::LeftButton, {}, {5, trunk->height() - 5});
    QMouseEvent drag(QEvent::MouseMove, QPointF(105, trunk->height() - 45), trunk->mapToGlobal(QPointF(105, trunk->height() - 45)), Qt::NoButton,
                     Qt::LeftButton, Qt::NoModifier);
    QApplication::sendEvent(trunk, &drag);
    QTest::mouseRelease(trunk, Qt::LeftButton, {}, {105, trunk->height() - 45});
    check(std::abs(trunk->camera().x - (d0.x - 100 / d0.zoom)) < 0.01 && std::abs(trunk->camera().y - (d0.y + 40 / d0.zoom)) < 0.01,
          QStringLiteral("§5 a drag on the empty Ground moves it"));
    trunk->actualSize();
    QTest::keyClick(trunk, Qt::Key_Right);
    check(trunk->selectedID() == gathering, QStringLiteral("§5 an arrow chooses the first"));
    bool seen = true;
    for (const QString& next : {fragment, key(two), key(one)}) {
        QTest::keyClick(trunk, Qt::Key_Right);
        seen = seen && trunk->selectedID() == next && QRectF(trunk->rect()).contains(trunk->rectOf(obj(next)).center());
    }
    check(seen, QStringLiteral("§5 arrows go on, each brought into view"));

    // ── §6 menus, names, an unavailable work ──────────────────────────────────────────────────────────────────────────
    QMenu m1, m2, m3;
    trunk->addCommands(&m1, key(one));
    trunk->addCommands(&m2, fragment);
    trunk->addDestinationCommands(&m3);
    check(names(m1).contains(QStringLiteral("Resume Production")) && names(m2).contains(QStringLiteral("Remove from the Trunk")),
          QStringLiteral("§6 an object's menu"));
    for (const char* c : {"Resume Production", "Fit All", "Focus Selection", "Actual Size", "Zoom In", "Zoom Out"}) {
        check(names(m3).contains(QString::fromLatin1(c)), QStringLiteral("§6 the Trunk's menu: %1").arg(QLatin1String(c)));
    }
    check(!names(m3).join(u' ').contains(QStringLiteral("Undo")), QStringLiteral("§6 and no Undo"));
    QAccessibleInterface* a = QAccessible::queryAccessibleInterface(trunk);
    QStringList spoken;
    for (int i = 0; a != nullptr && i < a->childCount(); ++i) { spoken.append(a->child(i)->text(QAccessible::Name)); }
    check(spoken.size() == 4 && spoken.contains(QStringLiteral("The First Work, set aside"))
              && spoken.contains(QStringLiteral("A fragment from The First Work, Chapter One · Arrival and 2 more scenes: The lantern swung.")),
          QStringLiteral("§6 AT-SPI names (%1)").arg(spoken.join(QStringLiteral(" | "))));
    QDir().rename(pathOf(QStringLiteral("two")), pathOf(QStringLiteral("away")));
    w->setDestination(LandingWindow::Destination::Keep);   // as a writer would: to the Keep and back, no reload by hand
    w->setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return !trunk->reasonFor(obj(key(two))).isEmpty(); }, 15000), QStringLiteral("§6 a work whose file is gone says why"));
    QDir().rename(pathOf(QStringLiteral("away")), pathOf(QStringLiteral("two")));
    w->setDestination(LandingWindow::Destination::Keep);   // as a writer would: to the Keep and back, no reload by hand
    w->setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return trunk->reasonFor(obj(key(two))).isEmpty(); }, 15000), QStringLiteral("§6 and is itself again when it returns"));
    trunk->grab();

    // ── §7 the Ground ─────────────────────────────────────────────────────────────────────────────────────────────────
    const auto expected = [&](const QString& complexity) {
        QStringList held;
        for (const auto& o : trunk->objects()) { held.append(o.id); }
        held.sort();
        return b.trunkGround({{"seed", QStringLiteral("the Trunk\n") + held.join(u'\n')}, {"complexity", complexity}});
    };
    check(trunk->ground() == expected(QStringLiteral("balanced")), QStringLiteral("§7 the core's Ground for what rests here"));
    check(soon([&] { return trunk->groundRunning(); }, 3000), QStringLiteral("§7 it moves"));
    std::unique_ptr<QWidget> pane(KeepSettings::trunkPane(keep, nullptr));
    const auto set = [&](const char* key, const QVariant& v) { keep->setPreference(QString::fromLatin1(key), v); };
    set(KeepSettings::kTrunkRest, true);
    check(soon([&] { return !trunk->groundRunning(); }, 3000), QStringLiteral("§7 Rest: no frames"));
    // The Ground stays while the surface moves: a corner with no object in it.
    trunk->fitAll();
    trunk->zoomBy(0.4);
    const auto corner = [&] { return trunk->grab(QRect(0, 0, trunk->width(), trunk->height() / 4)).toImage(); };
    const QImage g0 = corner();
    trunk->pan({30, 20});
    check(corner() == g0, QStringLiteral("§7 fixed while the surface moves"));
    const QImage normal = trunk->grab().toImage();
    set(KeepSettings::kTrunkProminence, QStringLiteral("strong"));
    check(trunk->grab().toImage() != normal, QStringLiteral("§7 Prominence shows at once"));
    set(KeepSettings::kTrunkRest, {});
    set(KeepSettings::kTrunkActivity, QStringLiteral("still"));
    check(soon([&] { return !trunk->groundRunning(); }, 3000), QStringLiteral("§7 Still: no frames"));
    set(KeepSettings::kTrunkComplexity, QStringLiteral("rich"));
    check(trunk->ground() == expected(QStringLiteral("rich")) && trunk->groundChange().has_value() && trunk->groundRunning(),
          QStringLiteral("§7 Complexity: the old turns into the new, even when Still"));
    check(soon([&] { return !trunk->groundRunning() && !trunk->groundChange(); }, 4000), QStringLiteral("§7 and then it is still"));
    pane->findChild<QPushButton*>(QStringLiteral("restoreTrunkDefaults"))->click();
    check(!keep->preference(QString::fromLatin1(KeepSettings::kTrunkComplexity)).isValid() && trunk->ground() == expected(QStringLiteral("balanced"))
              && trunk->objects().size() == 4, QStringLiteral("§7 Restore Trunk Defaults: the settings only"));
    keep->setPreference(QStringLiteral("reduceMotion"), true);
    check(!trunk->groundChange() && soon([&] { return !trunk->groundRunning(); }, 3000), QStringLiteral("§7 Reduce Motion: at once, and still"));
    keep->setPreference(QStringLiteral("reduceMotion"), {});
    check(soon([&] { return trunk->groundRunning(); }, 3000), QStringLiteral("§7 it moves again"));
    w->setDestination(LandingWindow::Destination::Keep);
    check(!trunk->groundRunning(), QStringLiteral("§7 no frames in another destination"));
    w->setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return trunk->groundRunning(); }, 3000), QStringLiteral("§7 back, it moves"));
    w->hide();
    check(!trunk->groundRunning(), QStringLiteral("§7 none while the window is hidden"));
    w->show();

    // ── §4 Remove, Resume, one edition ────────────────────────────────────────────────────────────────────────────────
    QMenu m4;
    trunk->addCommands(&m4, fragment);
    m4.actions().last()->trigger();
    check(soon([&] { return trunk->objects().size() == 3; }), QStringLiteral("§4 Remove from the Trunk"));
    QMenu m5;
    trunk->addCommands(&m5, key(one));
    for (QAction* c : m5.actions()) { if (c->text() == QStringLiteral("Resume Production")) { c->trigger(); break; } }
    check(soon([&] { return inKeep(one) && withdrawn() == 0 && trunk->objects().size() == 2; }),
          QStringLiteral("§4 Resume Production: in the Keep, its edition shown, out of the Trunk"));
    const KeepModel::Work back = keep->work(one);
    check(back.x == was.x && back.y == was.y && back.scale == was.scale && keep->art(one) && keep->art(one)->entryID == art,
          QStringLiteral("§4 the same place, size and artwork"));
    answer = false;
    surface->perform(one, aside);
    check(soon([&] { return !inKeep(one); }), QStringLiteral("§3 set aside, kept in the Hall"));
    QTest::qWait(500);
    check(withdrawn() == 0, QStringLiteral("§3 its edition stays shown"));
    w->setDestination(LandingWindow::Destination::Hall);
    const QString edition = b.bibliographyListEditions(root).value(QStringLiteral("editions")).toList().value(0).toMap()
                                .value(QStringLiteral("editionID")).toString();
    check(soon([&] { return hall->isLoaded() && !hall->isEmpty() && hall->settled(); }), QStringLiteral("§4 the Hall shows it"));
    QMenu m6;
    hall->addEditionCommands(&m6, edition);
    check(names(m6).contains(aside), QStringLiteral("§1 Set Aside… on an edition"));
    hall->confirmSetAside = [](const QString&) { return true; };
    hall->setAsideEdition(edition);
    check(soon([&] { return withdrawn() == 1 && hall->settled(); }), QStringLiteral("§4 one edition set aside in the Hall"));
    hall->undoStack()->undo();
    check(soon([&] { return withdrawn() == 0 && hall->settled(); }), QStringLiteral("§4 and undone there"));

    // ── §8 a restart ──────────────────────────────────────────────────────────────────────────────────────────────────
    w->setDestination(LandingWindow::Destination::Trunk);
    trunk->fitAll();
    trunk->zoomBy(0.7);
    const auto left = trunk->camera();
    w->hide();   // closing keeps the camera at once
    env.setLandingWindow(nullptr);
    w.reset();
    LandingWindow again(&env, scratch);
    env.setLandingWindow(&again);
    again.show();
    again.setDestination(LandingWindow::Destination::Trunk);
    check(soon([&] { return again.trunk()->objects().size() == 3 && again.keep()->setAsideWorks().size() == 2; }, 15000),
          QStringLiteral("§8 a restart: two works still rest there, and the passage"));
    const auto now = again.trunk()->camera();
    check(std::abs(now.zoom - left.zoom) < 1e-9 && std::abs(now.x - left.x) < 1e-6 && std::abs(now.y - left.y) < 1e-6,
          QStringLiteral("§8 the camera where it was"));
    if (const QString dir = qEnvironmentVariable("TRUNK_RENDER_DIR"); !dir.isEmpty()) {
        QDir().mkpath(dir);
        QTest::qWait(1500);
        again.trunk()->fitAll();
        again.grab().save(dir + QStringLiteral("/trunk-fit.png"));
        again.trunk()->select(gathering);
        again.trunk()->actualSize();
        again.grab().save(dir + QStringLiteral("/trunk-actual.png"));
    }
    env.setLandingWindow(nullptr);

    if (failures == 0) { std::printf("trunk-ok\n"); }
    return failures == 0 ? 0 : 1;
}
